"""Strict, byte-preserving TypeTree codec for offline native-write experiments.

Schema comes from the current source SerializedFile, not a guessed Unity class.
All bytes must be consumed; unchanged scalars and alignment bytes retain their
original representation. Unsupported schema is a hard error, not a fallback.
"""
from __future__ import annotations

from dataclasses import dataclass, field
import struct


PRIMITIVES = {
    "SInt8": "b", "UInt8": "B", "char": "B", "bool": "B",
    "short": "h", "SInt16": "h", "UInt16": "H", "unsigned short": "H",
    "int": "i", "SInt32": "i", "UInt32": "I", "unsigned int": "I", "Type*": "I",
    "long long": "q", "SInt64": "q", "UInt64": "Q", "unsigned long long": "Q", "FileSize": "Q",
    "float": "f", "double": "d",
}
_PRIMITIVE_SIZES = {k: struct.calcsize("<" + v) for k, v in PRIMITIVES.items()}


@dataclass(frozen=True)
class RawArray:
    """Pre-packed fixed-stride element bytes for an Array schema node."""
    count: int
    payload: bytes


def _fixed_stride_info(schema: "Schema") -> tuple[int, bool] | None:
    """Return `(stride, has_align)` if `schema` is a fixed-size record without
    dynamic strings/arrays or internal cross-element alignment ambiguity."""
    if schema.type in _PRIMITIVE_SIZES:
        size = _PRIMITIVE_SIZES[schema.type]
        if schema.align:
            size = (size + 3) & ~3
        return size, bool(schema.align)
    if schema.type in ("string", "TypelessData", "Array") or not schema.children:
        return None
    total = 0
    has_align = bool(schema.align)
    for child in schema.children:
        info = _fixed_stride_info(child)
        if info is None:
            return None
        cs, child_align = info
        if child_align and (total % 4 != 0):
            return None
        has_align = has_align or child_align
        total += cs
    if schema.align and (total % 4 != 0):
        total = (total + 3) & ~3
    return total, has_align


def fixed_stride(schema: "Schema") -> int | None:
    """Return exact wire byte stride if `schema` is a fixed-size record without
    dynamic strings/arrays or any alignment padding (Unity `align` pads relative
    to the object stream origin, which may not be 4-byte aligned at Array start)."""
    info = _fixed_stride_info(schema)
    if info is None:
        return None
    total, has_align = info
    if has_align:
        return None
    return total


def require(condition, message):
    if not condition:
        raise ValueError(message)


@dataclass
class Schema:
    type: str
    name: str
    align: bool
    children: list["Schema"] = field(default_factory=list)

    @classmethod
    def compile(cls, nodes):
        require(nodes and nodes[0]["level"] == 0, "TypeTree missing root")
        stack = []
        root = None
        for row in nodes:
            node = cls(row["type"], row["name"], bool(row["metaFlag"] & 0x4000))
            level = row["level"]
            require(level <= len(stack), "TypeTree skips a level")
            stack = stack[:level]
            if level:
                stack[-1].children.append(node)
            else:
                require(root is None, "multiple TypeTree roots")
                root = node
            stack.append(node)
        return root


@dataclass
class Value:
    schema: Schema
    data: object
    atom_bytes: bytes | None = None
    padding: bytes = b""

    def __getitem__(self, key):
        require(isinstance(self.data, dict) and key in self.data, f"absent schema field: {self.schema.name}/{key}")
        return self.data[key]

    def set(self, key, data):
        child = self[key]
        self.data[key] = from_data(child.schema, data)

    def array_node(self):
        if self.schema.type == "Array":
            return self
        require(isinstance(self.data, dict) and list(self.data) == ["Array"], "not a schema array: " + self.schema.name)
        return self.data["Array"]

    def items(self):
        array = self.array_node()
        if isinstance(array.data, RawArray):
            element = array.schema.children[1]
            reader = Reader(array.data.payload)
            decoded = [reader.read(element) for _ in range(array.data.count)]
            require(reader.pos == len(array.data.payload), "RawArray element extent differs")
            array.data = decoded
        return array.data

    def set_items(self, items):
        array = self.array_node()
        element = array.schema.children[1]
        if isinstance(items, bytes):
            require(element.type in ("UInt8", "char") and not element.align, "not a raw byte array")
            array.data = items
        elif isinstance(items, RawArray):
            stride = fixed_stride(element)
            require(stride is not None and items.count >= 0 and len(items.payload) == items.count * stride,
                    "RawArray schema/byte stride mismatch")
            array.data = items
        else:
            array.data = [item if isinstance(item, Value) else from_data(element, item) for item in items]

    def plain(self):
        if isinstance(self.data, RawArray):
            return [v.plain() for v in self.items()]
        if isinstance(self.data, dict):
            return {key: value.plain() for key, value in self.data.items()}
        if isinstance(self.data, list):
            return [v.plain() for v in self.data]
        return self.data


def from_data(schema, data):
    """Construct a complete new value; missing/extra struct fields are errors."""
    if schema.type in PRIMITIVES or schema.type in ("string", "TypelessData"):
        return Value(schema, data)
    if schema.type == "Array":
        require(len(schema.children) == 2 and schema.children[0].name == "size", "array schema")
        if isinstance(data, bytes):
            require(schema.children[1].type in ("UInt8", "char"), "byte array schema")
            return Value(schema, data)
        if isinstance(data, RawArray):
            stride = fixed_stride(schema.children[1])
            require(stride is not None and data.count >= 0 and len(data.payload) == data.count * stride,
                    "RawArray schema/byte stride mismatch")
            return Value(schema, data)
        return Value(schema, [x if isinstance(x, Value) else from_data(schema.children[1], x) for x in data])
    if len(schema.children) == 1 and schema.children[0].type == "Array":
        return Value(schema, {schema.children[0].name: from_data(schema.children[0], data)})
    require(isinstance(data, dict) and set(data) == {c.name for c in schema.children}, "incomplete new struct: " + schema.name)
    return Value(schema, {c.name: from_data(c, data[c.name]) for c in schema.children})


class Reader:
    def __init__(self, data):
        self.data, self.pos = data, 0

    def take(self, size):
        require(0 <= size <= len(self.data)-self.pos, "truncated native object")
        result = self.data[self.pos:self.pos+size]
        self.pos += size
        return result

    def count(self):
        count = struct.unpack("<i", self.take(4))[0]
        require(0 <= count <= 100_000_000, "native array count")
        return count

    def read(self, schema):
        code = PRIMITIVES.get(schema.type)
        atom = None
        if code:
            atom = self.take(struct.calcsize(code))
            data = struct.unpack("<" + code, atom)[0]
        elif schema.type in ("string", "TypelessData"):
            data = self.take(self.count())
            if schema.type == "string":
                data = data.decode("utf-8", errors="strict")
        elif schema.type == "Array":
            require(len(schema.children) == 2 and schema.children[0].name == "size", "array schema")
            count = self.count()
            element = schema.children[1]
            if element.type in ("UInt8", "char") and not element.align:
                data = self.take(count)
            else:
                require(count <= len(self.data)-self.pos or count == 0, "array exceeds object")
                data = [self.read(element) for _ in range(count)]
        else:
            require(schema.children, "unknown native leaf: " + schema.type)
            require(len({c.name for c in schema.children}) == len(schema.children), "duplicate struct fields")
            data = {c.name: self.read(c) for c in schema.children}
        aligned = schema.align or schema.type == "string"
        padding = self.take((-self.pos) % 4) if aligned else b""
        return Value(schema, data, atom, padding)


def decode(schema, data):
    reader = Reader(data)
    result = reader.read(schema)
    require(reader.pos == len(data), f"TypeTree consumed {reader.pos}/{len(data)} bytes")
    return result


def encode(value):
    output = bytearray()

    def write(node):
        schema, data = node.schema, node.data
        code = PRIMITIVES.get(schema.type)
        if code:
            output.extend(node.atom_bytes if node.atom_bytes is not None else struct.pack("<"+code, data))
        elif schema.type in ("string", "TypelessData"):
            raw = data.encode("utf-8") if schema.type == "string" else data
            output.extend(struct.pack("<i", len(raw)))
            output.extend(raw)
        elif schema.type == "Array":
            if isinstance(data, RawArray):
                output.extend(struct.pack("<i", data.count))
                output.extend(data.payload)
            else:
                output.extend(struct.pack("<i", len(data)))
                if isinstance(data, bytes):
                    output.extend(data)
                else:
                    for child in data:
                        write(child)
        else:
            for child in schema.children:
                write(node[child.name])
        if schema.align or schema.type == "string":
            length = (-len(output)) % 4
            output.extend(node.padding if len(node.padding) == length else bytes(length))

    write(value)
    return bytes(output)

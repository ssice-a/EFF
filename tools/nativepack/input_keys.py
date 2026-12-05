"""INI shortcut names shared by the author tools and runtime."""

from functools import lru_cache
from pathlib import Path
import re


MODIFIERS = {"CTRL": 2, "SHIFT": 4, "ALT": 1, "WIN": 8}
DIRECTIONS = ("UP", "RIGHT", "DOWN", "LEFT")


@lru_cache(maxsize=1)
def _catalog():
    codes, aliases = {}, {}
    for line in Path(__file__).with_suffix(".def").read_text(encoding="ascii").splitlines():
        match = re.fullmatch(r'EFF_KEY\("([^"]+)", (0x[\dA-F]+)\)', line)
        if match:
            codes[match[1]] = int(match[2], 16)
        else:
            match = re.fullmatch(r'EFF_KEY_ALIAS\("([^"]+)", "([^"]+)"\)', line)
            aliases[match[1]] = match[2]
    codes.update({name: ord(name) for name in "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"})
    codes.update({f"F{i + 1}": 0x70 + i for i in range(24)})
    codes.update({f"NUMPAD{i}": 0x60 + i for i in range(10)})
    return codes, aliases, {code: name for name, code in codes.items()}


def _code(name, codes):
    if name in codes:
        return codes[name]
    if match := re.fullmatch(r"VK(0X[0-9A-F]+|[0-9]+)", name):
        value = match[1]
        number = int(value[2:], 16) if value.startswith("0X") else int(value)
        return number if 1 <= number <= 0xFE else 0
    if match := re.fullmatch(r"F([0-9]+)", name):
        number = int(match[1])
        return 0x6F + number if 1 <= number <= 24 else 0
    if match := re.fullmatch(r"JOY_BUTTON([0-9]+)", name):
        number = int(match[1])
        return 0x1FF + number if 1 <= number <= 256 else 0
    if match := re.fullmatch(r"JOY_AXIS([0-9]+)_(NEG|POS)", name):
        number = int(match[1])
        return 0x300 + 2 * (number - 1) + (match[2] == "POS") if 1 <= number <= 32 else 0
    if match := re.fullmatch(r"JOY_HAT([0-9]+)_(UP|RIGHT|DOWN|LEFT)", name):
        number = int(match[1])
        return 0x340 + 4 * (number - 1) + DIRECTIONS.index(match[2]) if 1 <= number <= 16 else 0
    return 0


def key_chord(value):
    codes, aliases, _ = _catalog()
    code = modifiers = 0
    for token in str(value).split("+"):
        name = token.strip().upper()
        name = aliases.get(name, name)
        modifier = MODIFIERS.get(name, 0)
        if modifier and not modifiers & modifier:
            modifiers |= modifier
        elif not modifier and not code and (primary := _code(name, codes)):
            code = primary
        else:
            raise ValueError("Invalid runtime key chord: " + str(value))
    if not code:
        raise ValueError("Invalid runtime key chord: " + str(value))
    return code, modifiers


def chord_text(code, modifiers):
    _, _, names = _catalog()
    if code in names:
        key = names[code]
    elif 1 <= code <= 0xFE:
        key = f"VK{code}"
    elif 0x200 <= code < 0x300:
        key = f"JOY_BUTTON{code - 0x200 + 1}"
    elif 0x300 <= code < 0x340:
        direction = "POS" if code % 2 else "NEG"
        key = f"JOY_AXIS{(code - 0x300) // 2 + 1}_{direction}"
    elif 0x340 <= code < 0x380:
        key = f"JOY_HAT{(code - 0x340) // 4 + 1}_{DIRECTIONS[code % 4]}"
    else:
        raise ValueError("INI key chord cannot represent input code: " + str(code))
    return "+".join([name for name, bit in MODIFIERS.items() if modifiers & bit] + [key])


def canonical_key(value):
    return chord_text(*key_chord(value))

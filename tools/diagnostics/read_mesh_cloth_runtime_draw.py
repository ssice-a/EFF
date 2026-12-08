"""Compare a real MeshCloth renderer's sampled positions and RenderDoc vertex input."""
import csv
import hashlib
import json
import math
import os
import struct
from collections import defaultdict
from pathlib import Path

import renderdoc as rd


def load_samples(directory):
    samples = defaultdict(dict)
    for path in directory.glob("*.csv"):
        frame, route, renderer, _ = path.stem.split("_")
        key = f"{route}_{renderer}"
        with path.open(newline="") as file:
            rows = list(csv.DictReader(file))
        for prefix in ("rest", "written", "baked", "base"):
            samples[key][(int(frame), prefix)] = [
                tuple(float(row[prefix + axis]) for axis in "XYZ")
                if all(row[prefix + axis] for axis in "XYZ") else None
                for row in rows
            ]
    return samples


def walk(nodes):
    for action in nodes:
        yield action
        yield from walk(action.children)


def compare(points, reference, indices):
    errors = [sum((a - b) ** 2 for a, b in zip(points[i], reference[i]))
              for i in indices if reference[i] is not None]
    return math.sqrt(sum(errors) / len(errors)) if errors else None


def inspect(replay, candidates, samples, position_streams):
    report = []
    actions = list(walk(replay.GetRootActions()))
    draw_count = sum(bool(action.flags & rd.ActionFlags.Drawcall) for action in actions)
    for action in actions:
        if not action.flags & rd.ActionFlags.Drawcall or action.numIndices not in candidates:
            continue
        replay.SetFrameEvent(action.eventId, False)
        pipe = replay.GetPipelineState()
        ib = pipe.GetIBuffer()
        if ib.byteStride not in (2, 4) or ib.resourceId == rd.ResourceId.Null():
            continue
        width = ib.byteStride
        length = width * action.numIndices
        raw = bytes(replay.GetBufferData(ib.resourceId, ib.byteOffset + width * action.indexOffset, length))
        if len(raw) != length:
            continue
        actual = struct.unpack("<" + (("H" if width == 2 else "I") * action.numIndices), raw)
        matches = [key for key, expected in candidates[action.numIndices] if actual == expected]
        if not matches:
            continue
        position = next((attr for attr in pipe.GetVertexInputs() if attr.used and attr.name == "_input0"), None)
        if position is None or position.format.Name() != "R32G32B32_FLOAT":
            report.append(dict(event=action.eventId, topology=matches, positionFormat=position.format.Name() if position else None))
            continue
        stream = pipe.GetVBuffers()[position.vertexBuffer]
        start = stream.byteOffset + position.byteOffset + stream.byteStride * action.baseVertex
        count = max(actual) + 1
        length = (count - 1) * stream.byteStride + 12
        vertices = bytes(replay.GetBufferData(stream.resourceId, start, length))
        if len(vertices) != length:
            continue
        points = [struct.unpack_from("<3f", vertices, i * stream.byteStride) for i in range(count)]
        position_streams[action.eventId] = points
        indices = sorted(set(actual))
        scores = {}
        for key in matches:
            score = [(frame, label, compare(points, data, indices)) for (frame, label), data in samples[key].items()]
            scores[key] = sorted((row for row in score if row[2] is not None and math.isfinite(row[2])), key=lambda row: row[2])
        flags = []
        reflection = pipe.GetShaderReflection(rd.ShaderStage.Vertex)
        if reflection:
            for binding in pipe.GetConstantBlocks(rd.ShaderStage.Vertex, True):
                block = reflection.constantBlocks[binding.access.index]
                if block.variables and block.variables[0].type.arrayByteStride == 256:
                    descriptor = binding.descriptor
                    at = descriptor.byteOffset + action.instanceOffset * 256 + 76
                    raw_flags = bytes(replay.GetBufferData(descriptor.resource, at, 4))
                    if len(raw_flags) == 4:
                        flags.append(dict(block=block.name, value=hex(struct.unpack("<I", raw_flags)[0])))
        color = sum(target.resource != rd.ResourceId.Null() for target in pipe.GetOutputTargets())
        report.append(dict(event=action.eventId, topology=matches, colors=color, instanceFlags=flags,
                           resource=str(stream.resourceId), offset=start, stride=stream.byteStride,
                           positionSHA256=hashlib.sha256(vertices).hexdigest(), rms=scores))
    return draw_count, report


def main(directory):
    samples = load_samples(directory)
    candidates = defaultdict(list)
    for path in directory.glob("*.indices"):
        indices = tuple(int(value) for value in path.read_text().split())
        if path.stem in samples and indices:
            candidates[len(indices)].append((path.stem, indices))
    if not candidates:
        raise ValueError("No complete CPU vertex and topology samples")
    reports = []
    for path in sorted(directory.glob("*.rdc")):
        replay = None
        capture = rd.OpenCaptureFile()
        try:
            status = capture.OpenFile(str(path), "", None)
            if status != rd.ResultCode.Succeeded:
                raise RuntimeError(f"{path}: {status}")
            status, replay = capture.OpenCapture(rd.ReplayOptions(), None)
            if status != rd.ResultCode.Succeeded:
                raise RuntimeError(f"{path}: {status}")
            position_streams = {}
            count, draws = inspect(replay, candidates, samples, position_streams)
            (directory / (path.stem + "-positions.json")).write_text(
                json.dumps(position_streams, separators=(",", ":")), encoding="utf-8")
            reports.append(dict(capture=path.name, api=str(replay.GetAPIProperties().pipelineType), drawCount=count,
                                debugMessages=len(replay.GetDebugMessages()), matches=draws))
            (directory / "replay-report.json").write_text(json.dumps(reports, indent=2), encoding="utf-8")
        finally:
            if replay is not None:
                replay.Shutdown()
            capture.Shutdown()
    if not reports:
        raise ValueError("No RenderDoc captures found")


if __name__ == "__main__":
    main(Path(os.environ["EFF_CLOTH_RUNTIME_DRAW_RUN"]))

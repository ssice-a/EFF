"""Read the probe's captures with the RenderDoc Python API.

Run in a RenderDoc replay session with EFF_CLOTH_DRAW_RUN set to one probe run
directory containing topology.txt, vertices.csv, and the .rdc files.
"""

import collections
import csv
import hashlib
import json
import math
import os
import pathlib
import struct

import renderdoc as rd


def actions(nodes, parents=()):
    for node in nodes:
        path = parents + (node.customName,) if node.customName else parents
        if node.flags & rd.ActionFlags.Drawcall:
            yield node, path
        yield from actions(node.children, path)


def read_exact(replay, resource, offset, size):
    data = bytes(replay.GetBufferData(resource, offset, size))
    if len(data) != size:
        raise ValueError("Draw buffer range is incomplete")
    return data


def vertex_error(left, right, vertices):
    return max(math.sqrt(sum((a - b) ** 2 for a, b in zip(left[i], right[i]))) for i in vertices)


def capture_stage(path):
    stage, separator, frame = path.stem.rpartition("_frame")
    if not separator or not frame.isdecimal():
        raise ValueError("Missing RenderDoc frame number: {}".format(path.name))
    return stage, int(frame)


def inspect_draw(replay, action, markers, indices, samples):
    replay.SetFrameEvent(action.eventId, False)
    pipeline = replay.GetPipelineState()
    index = pipeline.GetIBuffer()
    if index.byteStride not in (2, 4) or index.resourceId == rd.ResourceId.Null():
        return None
    width = index.byteStride
    offset = index.byteOffset + width * action.indexOffset
    expected = struct.pack("<" + ("H" if width == 2 else "I") * len(indices), *indices)
    if read_exact(replay, index.resourceId, offset, len(expected)) != expected:
        return None

    targets = [str(target.resource) for target in pipeline.GetOutputTargets()
               if target.resource != rd.ResourceId.Null()]
    report = {
        "event": action.eventId,
        "markers": markers,
        "colorTargets": targets,
        "pixelShader": str(pipeline.GetShader(rd.ShaderStage.Pixel)),
        "hasColorOutput": bool(targets) and pipeline.GetShader(rd.ShaderStage.Pixel) != rd.ResourceId.Null(),
        "baseVertex": action.baseVertex,
        "indexHash": hashlib.sha256(expected).hexdigest(),
        "float3Inputs": [],
    }
    count = max(indices) + 1
    base = samples[("baseline", next(frame for stage, frame in samples if stage == "baseline"))]
    # All five grid rows precede a separate three-vertex ordinary skin sample.
    fixed, active, ordinary = range(4), range(4, count - 3), range(count - 3, count)
    for attr in pipeline.GetVertexInputs():
        if not attr.used or attr.format.Name() != "R32G32B32_FLOAT":
            continue
        binding = pipeline.GetVBuffers()[attr.vertexBuffer]
        start = binding.byteOffset + attr.byteOffset + binding.byteStride * action.baseVertex
        positions = read_exact(replay, binding.resourceId, start, (count - 1) * binding.byteStride + 12)
        points = [struct.unpack_from("<3f", positions, i * binding.byteStride) for i in range(count)]
        if not all(math.isfinite(value) for point in points for value in point):
            continue
        comparisons = []
        rebind = None
        for (stage, frame), cpu in samples.items():
            if stage == "baseline":
                continue
            comparison = {
                "stage": stage, "unityFrame": frame,
                "activeMaxError": vertex_error(points, cpu, active),
                "fixedMaxError": vertex_error(points, cpu, fixed),
                "ordinaryMaxError": vertex_error(points, cpu, ordinary),
            }
            if stage == "rebind-output":
                rebind = comparison
            comparisons.append(comparison)
        report["float3Inputs"].append({
            "name": attr.name,
            "resource": str(binding.resourceId),
            "offset": start,
            "stride": binding.byteStride,
            "positionHash": hashlib.sha256(b"".join(struct.pack("<3f", *p) for p in points)).hexdigest(),
            "activeMaxRestError": vertex_error(points, base, active),
            "fixedMaxRestError": vertex_error(points, base, fixed),
            "ordinaryMaxRestError": vertex_error(points, base, ordinary),
            "rebindSnapshot": rebind,
            "matches": sorted(comparisons, key=lambda match: match["activeMaxError"])[:4],
            "writeMatches": {
                stage: sorted((match for match in comparisons if match["stage"] == stage),
                              key=lambda match: match["activeMaxError"])[:2]
                for stage in ("native-write", "rebound-write")
            },
            "usage": dict(collections.Counter(str(item.usage) for item in replay.GetUsage(binding.resourceId))),
        })
    return report


def inspect_capture(path, indices, samples):
    stage, frame = capture_stage(path)
    capture = rd.OpenCaptureFile()
    replay = None
    try:
        status = capture.OpenFile(str(path), "", None)
        if status != rd.ResultCode.Succeeded:
            raise RuntimeError("{}: {}".format(path, status))
        status, replay = capture.OpenCapture(rd.ReplayOptions(), None)
        if status != rd.ResultCode.Succeeded:
            raise RuntimeError("{}: {}".format(path, status))
        matches = []
        draw_count = 0
        for action, markers in actions(replay.GetRootActions()):
            draw_count += 1
            if action.numIndices == len(indices):
                draw = inspect_draw(replay, action, markers, indices, samples)
                if draw:
                    matches.append(draw)
        return {"capture": path.name, "stage": stage, "renderDocFrame": frame,
                "graphicsAPI": str(replay.GetAPIProperties().pipelineType), "drawCount": draw_count,
                "matchingDraws": matches}
    finally:
        if replay is not None:
            replay.Shutdown()
        capture.Shutdown()


def main(directory):
    indices = [int(index) for index in (directory / "topology.txt").read_text().split()]
    count = max(indices) + 1
    samples = {}
    with (directory / "vertices.csv").open(newline="") as stream:
        for stage, frame, vertex, *point in csv.reader(stream):
            row = samples.setdefault((stage, int(frame)), [None] * count)
            row[int(vertex)] = tuple(float(value) for value in point)
    if not any(stage == "baseline" for stage, _ in samples) or any(None in row for row in samples.values()):
        raise ValueError("Incomplete CPU vertex reference")
    captures = collections.defaultdict(list)
    for path in directory.glob("*.rdc"):
        stage, frame = capture_stage(path)
        captures[stage].append((frame, path))
    expected = {"baseline": 1, "native": 2}
    if any(stage == "rebind-output" for stage, _ in samples) or "rebound" in captures:
        expected["rebound"] = 2
    if {stage: len(paths) for stage, paths in captures.items()} != expected:
        raise ValueError("Capture stages or counts differ from {}".format(expected))
    report = []
    for stage in expected:
        group = sorted(captures[stage])
        if len(group) == 2 and group[1][0] != group[0][0] + 1:
            raise ValueError("{} frames are not consecutive".format(stage))
        report.extend(inspect_capture(path, indices, samples) for _, path in group)
    (directory / "draw-report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    missing = [item["capture"] for item in report
               if not any(draw["hasColorOutput"] for draw in item["matchingDraws"])]
    if missing:
        raise RuntimeError("No matching color draw: {}".format(", ".join(missing)))


if __name__ == "__main__":
    main(pathlib.Path(os.environ["EFF_CLOTH_DRAW_RUN"]))

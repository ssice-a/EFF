"""Replay a shape-draw run against one exact exported Mesh topology.

Run in the RenderDoc Python environment. Set EFF_SHAPE_DRAW_RUN to the capture
directory and EFF_SHAPE_DRAW_SPEC to a JSON fixture with indices, vertexCount,
and the indices of vertices with nonzero position deltas in movedVertices.
"""

import hashlib
import json
import math
import os
from pathlib import Path
import struct

import renderdoc as rd


def walk(actions, markers=()):
    for action in actions:
        yield action, markers
        label = (action.customName,) if action.customName else ()
        yield from walk(action.children, markers + label)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def color_targets(pipe):
    return [str(target.resource) for target in pipe.GetOutputTargets()
            if target.resource != rd.ResourceId.Null()]


def descriptor_ranges(descriptors, buffers):
    return [
        (str(item.descriptor.resource), item.descriptor.byteOffset, item.descriptor.byteSize)
        for item in descriptors if item.descriptor.resource in buffers
    ]


def draw_detail(replay, pipe, action, markers, topology, vertex_count, lengths):
    index = pipe.GetIBuffer()
    if index.byteStride not in topology:
        return None
    index_offset = index.byteOffset + action.indexOffset * index.byteStride
    expected = topology[index.byteStride]
    if bytes(replay.GetBufferData(index.resourceId, index_offset, len(expected))) != expected:
        return None
    streams = pipe.GetVBuffers()
    inputs = []
    positions = {}
    watched = {}
    for attr in pipe.GetVertexInputs():
        if not attr.used or attr.perInstance:
            continue
        stream = streams[attr.vertexBuffer]
        width = attr.format.ElementSize()
        offset = stream.byteOffset + attr.byteOffset + action.baseVertex * stream.byteStride
        extent = (vertex_count - 1) * stream.byteStride + width
        if not width or offset < 0 or offset + extent > lengths.get(stream.resourceId, 0):
            continue
        data = bytes(replay.GetBufferData(stream.resourceId, offset, extent))
        if len(data) != extent:
            continue
        packed = b"".join(data[i * stream.byteStride:i * stream.byteStride + width] for i in range(vertex_count))
        watched[stream.resourceId] = replay.GetUsage(stream.resourceId)
        fmt = attr.format.Name()
        inputs.append(dict(name=attr.name, format=fmt, resource=str(stream.resourceId), offset=offset,
                           size=extent, stride=stream.byteStride, hash=digest(packed)))
        if fmt in ("R32G32B32_FLOAT", "R32G32B32A32_FLOAT"):
            components = [struct.unpack_from("<3f", packed, i) for i in range(0, len(packed), width)]
            if all(math.isfinite(n) for point in components for n in point):
                positions[attr.name] = components
    vertex_shader = pipe.GetShaderReflection(rd.ShaderStage.Vertex)
    stage_buffers = descriptor_ranges(pipe.GetReadOnlyResources(rd.ShaderStage.Vertex, True)
                                      + pipe.GetReadWriteResources(rd.ShaderStage.Vertex, True), lengths)
    return dict(event=action.eventId, markers=markers, colorTargets=color_targets(pipe),
                colorSlots=len(pipe.GetOutputTargets()), depthTarget=str(pipe.GetDepthTarget().resource),
                pixelShader=str(pipe.GetShader(rd.ShaderStage.Pixel)), inputs=inputs,
                index=dict(resource=str(index.resourceId), offset=index_offset, stride=index.byteStride),
                instanceCount=action.numInstances, baseVertex=action.baseVertex,
                vertexOutputs=[(sig.varName, str(sig.systemValue)) for sig in vertex_shader.outputSignature]
                if vertex_shader else [], vertexShaderBuffers=stage_buffers,
                bufferUsage={str(res): [(r.eventId, str(r.usage)) for r in usage]
                             for res, usage in watched.items()}), positions


def inspect(path, indices, vertex_count):
    capture = rd.OpenCaptureFile()
    replay = None
    try:
        status = capture.OpenFile(str(path), "", None)
        if status != rd.ResultCode.Succeeded:
            raise RuntimeError(f"{path}: {status}")
        status, replay = capture.OpenCapture(rd.ReplayOptions(), None)
        if status != rd.ResultCode.Succeeded:
            raise RuntimeError(f"{path}: {status}")
        entries = list(walk(replay.GetRootActions()))
        lengths = {buffer.resourceId: buffer.length for buffer in replay.GetBuffers()}
        topology = {4: struct.pack(f"<{len(indices)}I", *indices)}
        if max(indices) <= 0xffff:
            topology[2] = struct.pack(f"<{len(indices)}H", *indices)
        draws, positions = [], {}
        for action, markers in entries:
            if not action.flags & rd.ActionFlags.Indexed or action.numIndices != len(indices):
                continue
            replay.SetFrameEvent(action.eventId, False)
            match = draw_detail(replay, replay.GetPipelineState(), action, markers, topology, vertex_count, lengths)
            if match:
                row, points = match
                draws.append(row)
                positions[row["event"]] = points

        watched = {attr["resource"] for draw in draws for attr in draw["inputs"]}
        dispatches = []
        for action, markers in entries:
            if not watched or not action.flags & rd.ActionFlags.Dispatch:
                continue
            replay.SetFrameEvent(action.eventId, False)
            pipe = replay.GetPipelineState()
            outputs = descriptor_ranges(pipe.GetReadWriteResources(rd.ShaderStage.Compute, True), lengths)
            if any(resource in watched for resource, _, _ in outputs):
                inputs = descriptor_ranges(pipe.GetReadOnlyResources(rd.ShaderStage.Compute, True), lengths)
                dispatches.append(dict(event=action.eventId, markers=markers, dims=tuple(action.dispatchDimension),
                                       shader=str(pipe.GetShader(rd.ShaderStage.Compute)), inputs=inputs, outputs=outputs))
        return dict(file=path.name, draws=draws, candidateDispatches=dispatches), positions
    finally:
        if replay is not None:
            replay.Shutdown()
        capture.Shutdown()


def compare(samples, baseline, moved):
    reports = []
    for attr, points in samples.items():
        if attr not in baseline:
            continue
        distances = [math.sqrt(sum((a - b) ** 2 for a, b in zip(left, right)))
                     for left, right in zip(points, baseline[attr])]
        reports.append(dict(input=attr, changed=sum(delta > 1e-6 for delta in distances),
                            movedVertexMax=max((d for i, d in enumerate(distances) if i in moved), default=0),
                            otherVertexMax=max((d for i, d in enumerate(distances) if i not in moved), default=0)))
    return reports


def main():
    directory = Path(os.environ["EFF_SHAPE_DRAW_RUN"])
    spec = json.loads(Path(os.environ["EFF_SHAPE_DRAW_SPEC"]).read_text(encoding="utf-8-sig"))
    captures = sorted(directory.glob("zero_frame*.rdc")) + sorted(directory.glob("active_frame*.rdc"))
    captures += sorted(directory.glob("restored_frame*.rdc"))
    if not captures or not captures[0].name.startswith("zero_"):
        raise ValueError("The zero-weight capture is required")
    records = [inspect(path, spec["indices"], spec["vertexCount"]) for path in captures]
    baseline_report, baseline_points = records[0]
    moved = set(spec["movedVertices"])
    for report, points in records[1:]:
        for draw in report["draws"]:
            compatible = [row for row in baseline_report["draws"]
                          if len(row["colorTargets"]) == len(draw["colorTargets"]) and row["markers"] == draw["markers"]]
            draw["comparisons"] = [
                dict(zeroEvent=row["event"], inputs=compare(points[draw["event"]], baseline_points[row["event"]], moved))
                for row in compatible
            ]
    (directory / "shape-draw-report.json").write_text(
        json.dumps([report for report, _ in records], indent=2), encoding="utf-8")


if __name__ == "__main__":
    main()

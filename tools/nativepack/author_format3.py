"""Build exact author template tables and validate format-3 directories."""
from __future__ import annotations

import configparser
from collections import Counter
import hashlib
import json
import math
from pathlib import Path
import re
import struct
import zlib

from .input_keys import chord_text as _chord_text, key_chord as _key_chord
from .type_tree import require

HEADER = struct.Struct("<16sIIQQ32s")
MAGIC = b"EFF_AUTHOR_FILE3"
METADATA_STRUCTURE = "EFF_AUTHOR_RESOURCE_METADATA/3"
CONTROLS_METADATA_STRUCTURE = "EFF_AUTHOR_RESOURCE_METADATA/4"


class _MetadataWriter:
    def __init__(self):
        self.data = bytearray()

    def integer(self, value):
        require(isinstance(value, int) and 0 <= value <= 0xFFFFFFFFFFFFFFFF,
                "format-3 metadata integer is out of range")
        self.data.extend(value.to_bytes(8, "little"))

    def string(self, value):
        require(isinstance(value, str) and "\0" not in value,
                "format-3 metadata string is invalid")
        encoded = value.encode("utf-8", "strict")
        self.integer(len(encoded))
        self.data.extend(encoded)

    def finish(self):
        return bytes(self.data)


def encode_resource_file(kind, metadata, payload):
    """Encode one final Format 3 resource file, without a package intermediate."""
    require(isinstance(kind, int) and 1 <= kind <= 8,
            "format-3 resource kind is invalid")
    metadata, payload = bytes(metadata), bytes(payload)
    require(bool(metadata) or kind == 3,
            "format-3 resource metadata is required")
    require(not metadata or kind != 3,
            "Texture resource metadata belongs in mod.ini, not the scaffold")
    return HEADER.pack(MAGIC, 3, kind, len(metadata), len(payload),
                       hashlib.sha256(metadata).digest()) + metadata + payload


def encode_material_resource(material_id, resource_file, source_path,
                             source_asset, author_data):
    author_data = bytes(author_data)
    writer = _MetadataWriter()
    for value in ("EFF_AUTHOR_MATERIAL_EDITS/1", material_id, resource_file,
                  source_path, source_asset):
        writer.string(value)
    writer.integer(len(author_data))
    writer.string(hashlib.sha256(author_data).hexdigest().upper())
    return encode_resource_file(2, writer.finish(), author_data)


def encode_physics_resource(resource_id, resource_file, native_data,
                            author_data, targets):
    native_data, author_data = bytes(native_data), bytes(author_data)
    targets = sorted(set((str(path), str(asset)) for path, asset in targets))
    require(native_data and author_data and targets,
            "format-3 Physics resource requires native data, author data, and targets")
    writer = _MetadataWriter()
    writer.string(METADATA_STRUCTURE)
    writer.integer(4)
    writer.string(resource_id)
    writer.string(resource_file)
    writer.string(hashlib.sha256(native_data).hexdigest().upper())
    writer.integer(5)
    writer.integer(len(native_data))
    writer.integer(len(targets))
    for path, asset in targets:
        writer.string(path)
        writer.string(asset)
    writer.integer(len(author_data))
    writer.string(hashlib.sha256(author_data).hexdigest().upper())
    return encode_resource_file(4, writer.finish(), native_data + author_data)


def encode_effect_resource(resource_id, resource_file, native_data, layout=None):
    native_data = bytes(native_data)
    require(native_data, "format-3 Effect resource is empty")
    writer = _MetadataWriter()
    writer.string(METADATA_STRUCTURE)
    writer.integer(5)
    writer.string(resource_id)
    writer.string(resource_file)
    writer.string(hashlib.sha256(native_data).hexdigest().upper())
    writer.integer(len(native_data))
    if layout is not None:
        from .effect_assembly import write_layout
        write_layout(writer, layout)
    return encode_resource_file(5, writer.finish(), native_data)


def read_effect_metadata(root, relative):
    metadata, payload_bytes = _validate_effres(Path(root) / relative, 5)
    reader = _MetadataReader(metadata)
    require((reader.string(), reader.integer()) == (METADATA_STRUCTURE, 5),
            'effect resource metadata structure differs: ' + relative)
    result = dict(id=reader.string(), file=reader.string(), hash=reader.string(),
                  bytes=reader.integer())
    require(result['bytes'] == payload_bytes and len(result['hash']) == 64 and
            all(c in '0123456789abcdefABCDEF' for c in result['hash']),
            'effect resource extent/checksum declaration differs: ' + relative)
    if reader.offset < len(metadata):
        from .effect_assembly import read_layout
        result['layout'] = read_layout(reader)
    reader.end()
    return result


def encode_effect_author_resource(resource_id, resource_file, author_data):
    author_data = bytes(author_data)
    require(author_data, "format-3 Effect author data is empty")
    writer = _MetadataWriter()
    writer.string(METADATA_STRUCTURE)
    writer.integer(7)
    writer.string(resource_id)
    writer.string(resource_file)
    writer.integer(len(author_data))
    writer.string(hashlib.sha256(author_data).hexdigest().upper())
    return encode_resource_file(7, writer.finish(), author_data)


def encode_standalone_mesh(resource, relative):
    """Use the ordinary Mesh envelope for an independently reusable FX Mesh."""
    native = resource['native']
    data, author = bytes(native['data']), bytes(resource['authorData'])
    writer = _MetadataWriter()
    writer.string(METADATA_STRUCTURE); writer.integer(1)
    for value in (resource['id'], relative, native['path'], native['asset'],
                  hashlib.sha256(data).hexdigest().upper(), ''):
        writer.string(value)
    writer.integer(resource['vertices']); writer.integer(resource['indices'])
    for rows in (resource.get('bonePaths', ()), resource.get('shapeNames', ())):
        writer.integer(len(rows))
        for row in rows: writer.string(row)
    # Particle meshes are static snapshots; no skeleton binding is invented.
    require(not resource.get('bonePaths'), 'particle Mesh snapshot must be static')
    writer.integer(0); writer.integer(0)
    fields = sorted(resource['fieldData'])
    writer.integer(len(fields))
    for field in fields: writer.string(field)
    writer.integer(len(data)); writer.integer(len(author))
    writer.string(hashlib.sha256(author).hexdigest().upper())
    return encode_resource_file(1, writer.finish(), data + author)


def encode_skeleton_resource(resource_id, resource_file, skeleton_data):
    """Wrap a standalone author Skeleton payload for Format 3."""
    skeleton_data = bytes(skeleton_data)
    require(skeleton_data, "format-3 Skeleton data is empty")
    writer = _MetadataWriter()
    writer.string(METADATA_STRUCTURE)
    writer.integer(8)
    writer.string(resource_id)
    writer.string(resource_file)
    writer.integer(len(skeleton_data))
    writer.string(hashlib.sha256(skeleton_data).hexdigest().upper())
    return encode_resource_file(8, writer.finish(), skeleton_data)


class _ControlWriter(_MetadataWriter):
    def expression(self, node):
        if node is None:
            self.integer(0)
            return
        op, number, variable, left, right = node
        self.integer(1)
        self.integer(op)
        self.data.extend(struct.pack("<d", float(number)))
        self.string(variable)
        self.expression(left)
        self.expression(right)


_OPS = {"number": 0, "variable": 1, "not": 2, "negative": 3,
        "equal": 4, "not_equal": 5, "less": 6, "less_equal": 7,
        "greater": 8, "greater_equal": 9, "and": 10, "or": 11,
        "add": 12, "subtract": 13, "multiply": 14, "divide": 15, "modulo": 16}


def _write_expr(writer, node):
    if node is None:
        writer.integer(0)
        return
    op, number, variable, left, right = node
    writer.integer(1)
    writer.integer(_OPS[op])
    writer.data.extend(struct.pack("<d", float(number)))
    writer.string(variable)
    _write_expr(writer, left)
    _write_expr(writer, right)


def _expression_for_bindings(bindings):
    expression = None
    for binding in bindings:
        variable = binding["variable"]
        choices = None
        for value in binding["visible"]:
            term = ("equal", 0.0, "", ("variable", 0.0, variable, None, None),
                    ("number", float(value), "", None, None))
            choices = term if choices is None else ("or", 0.0, "", choices, term)
        if choices is None:
            choices = ("number", 0.0, "", None, None)
        expression = choices if expression is None else ("and", 0.0, "", expression, choices)
    return expression or ("number", 1.0, "", None, None)


def _part_visibility(part):
    expression = part.get("visibilityExpression")
    bindings = part.get("visibilityBindings", ())
    authored = _expression_for_bindings(bindings)
    if expression and bindings:
        return ("and", 0.0, "", expression, authored)
    return expression or authored


def _effect_runtime_part(effect, parts):
    source_part = effect.get("part", "")
    if not source_part:
        return ""
    declared = {_part_id(part["partId"]) for part in parts}
    if source_part in declared:
        return source_part
    runtime_part = _part_id(source_part)
    require(runtime_part in declared,
            "Format 3 Effect attachment Part is not declared: " + source_part)
    return runtime_part


def _decode_bone_animation_payload(payload, label):
    payload = bytes(payload)
    require(len(payload) >= 12 and payload[:8] == b"EFFBAN1\0",
            "invalid sampled Bone tracks: " + label)
    offset = 8
    version, = struct.unpack_from("<I", payload, offset); offset += 4
    require(version == 1, "unsupported sampled Bone tracks: " + label)

    def string16():
        nonlocal offset
        require(offset + 2 <= len(payload), "truncated sampled Bone track string: " + label)
        size, = struct.unpack_from("<H", payload, offset); offset += 2
        require(size and offset + size <= len(payload), "invalid sampled Bone track string: " + label)
        value = payload[offset:offset + size].decode("utf-8", "strict"); offset += size
        require("\0" not in value, "invalid sampled Bone track string: " + label)
        return value

    identity, skeleton = string16(), string16()
    require(offset + 13 <= len(payload), "truncated sampled Bone animation header: " + label)
    duration, sample_rate, loop, count = struct.unpack_from("<fIBI", payload, offset); offset += 13
    require(math.isfinite(duration) and duration > 0 and sample_rate > 0 and loop <= 1 and
            0 < count <= 16384, "invalid sampled Bone animation timing: " + label)
    tracks = []
    seen = set()
    for _ in range(count):
        path = string16()
        samples, = struct.unpack_from("<I", payload, offset) if offset + 4 <= len(payload) else (0,)
        require(offset + 4 <= len(payload), "truncated sampled Bone track: " + label)
        offset += 4
        require(_valid_bone_path(path) and path not in seen and 2 <= samples <= 1_000_000 and
                samples <= (len(payload) - offset) // 40,
                "invalid sampled Bone track extent or path: " + label + "/" + path)
        values = [struct.unpack_from("<10f", payload, offset + index * 40) for index in range(samples)]
        offset += samples * 40
        for sample in values:
            require(all(math.isfinite(value) for value in sample) and
                    abs(sum(value * value for value in sample[3:7]) - 1.0) <= .001 and
                    all(value > 0 for value in sample[7:]),
                    "invalid sampled Bone TRS: " + label + "/" + path)
        seen.add(path)
        tracks.append(dict(skeleton=skeleton, path=path, samples=values))
    require(offset == len(payload), "sampled Bone animation has trailing bytes: " + label)
    return dict(id=identity, skeleton=skeleton, duration=duration, sample_rate=sample_rate,
                loop=bool(loop), tracks=tracks)


def _default_shape_variable(part_object, control):
    token = re.sub(r"[^A-Za-z0-9_]", "_", part_object)
    slug = re.sub(r"[^A-Za-z0-9_]+", "_", str(control["shape"])).strip("_")
    slug = re.sub(r"(?:^|_)[0-9a-fA-F]{12,}(?=_|$)", "", slug).strip("_")
    if slug:
        slug = slug[:32].rstrip("_")
    else:
        slug = "k" + hashlib.sha256(str(control["shape"]).encode("utf-8")).hexdigest()[:8]
    return "$shape_" + token + "_" + slug + "_" + _identifier(control["identity"])


def _controls_resource(mod_id, parts, switches, material_clips, effects,
                       state_defaults=None, persistent_states=None,
                       key_bindings=None, bone_animations=(), return_state=False,
                       preserved_controls=None, preserved_bindings=None, effect_bundle_paths=None,
                       camera_animations=(), audio_tracks=()):
    preserve_state = state_defaults is not None
    defaults = {key: float(value) for key, value in (state_defaults or {}).items()}
    persistent = set(persistent_states or ()) if preserve_state else set()
    controls, bindings = {}, []
    controls.update({key: (value['label'], value['minimum'], value['maximum'])
                     for key, value in (preserved_controls or {}).items()})
    runtime_parts, animations, material_ids, material_tracks = {}, {}, set(), {}
    authored_defaults = set()
    authored_controls = set()
    switch_values = {}

    animation_groups = {}
    def merge_animation(identity, label, key, duration, speed, loop, autoplay,
                        sample_count=None, speed_variable=None, sample_rate=None, group_identity=None):
        """Return one typed-track clip, enforcing one shared playback clock."""
        if group_identity is not None:
            require(identity not in animation_groups or animation_groups[identity] == group_identity,
                    "independent Animation groups share one export ID: " + identity)
            animation_groups[identity] = group_identity
        animation = animations.get(identity)
        if animation is None:
            variable = speed_variable or ("$anim_speed_" + _identifier(identity))
            default(variable, speed)
            animation = dict(id=identity, label=label, speedVariable=variable,
                key=key or "", duration=duration, speed=speed, loop=loop,
                autoplay=autoplay, tracks={}, boneTracks=[], transformTracks=[],
                nativeOutputs=[], sampleCount=sample_count,
                sampleRate=sample_rate)
            animations[identity] = animation
            return animation
        require(abs(float(animation["duration"]) - float(duration)) <= 1e-5 and
                animation["speed"] == speed and
                animation["loop"] == loop and animation["autoplay"] == autoplay and
                animation["key"] == (key or ""),
                "mixed Animation tracks must share playback settings: " + identity)
        if speed_variable:
            require(animation["speedVariable"] == speed_variable,
                    "mixed Animation tracks must share one playback speed control: " + identity)
        if sample_count is not None:
            require(animation["sampleCount"] in (None, sample_count),
                    "mixed Animation tracks must share one sample timeline: " + identity)
            animation["sampleCount"] = sample_count
        if sample_rate is not None:
            require(animation["sampleRate"] in (None, sample_rate),
                    "mixed Animation tracks must share one sample rate: " + identity)
            animation["sampleRate"] = sample_rate
        return animation

    def default(variable, value):
        value = float(value)
        require(math.isfinite(value), "invalid runtime default: " + variable)
        if variable in authored_defaults:
            require(math.isclose(defaults[variable], value, rel_tol=1e-6, abs_tol=1e-6),
                    "runtime default differs from preserved state: " + variable)
            return
        existed = variable in defaults
        defaults[variable] = value
        authored_defaults.add(variable)
        if not existed:
            persistent.add(variable)

    if key_bindings is None:
        for index, switch in enumerate(switches, 1):
            variable = switch["variable"]
            default(variable, switch["default"])
            values = switch.get("stateValues", list(range(switch["stateCount"])))
            switch_values[variable] = list(map(float, values))
            if not switch["key"]:
                continue
            bindings.append(("KeySwitch" + str(index), variable, "cycle",
                             *_key_chord(switch["key"]), 1.0, switch.get("label", ""),
                             list(map(float, values)) or [0.0, 1.0]))
    else:
        for binding in key_bindings:
            variable = binding["variable"]
            require(variable in defaults, "key binding state is undeclared: " + variable)
            bindings.append((binding["id"], variable, binding["type"],
                             *_key_chord(binding["key"]), float(binding["speed"]),
                             binding.get("label", ""), list(map(float, binding["values"]))))

    shape_bindings = {}
    shape_rows = []
    for part in parts:
        part_id = _part_id(part["partId"])
        shape_variables = {}
        for control in part.get("shapeControls", ()):
            if not control["enabled"]:
                continue
            token = re.sub(r"[^A-Za-z0-9_]", "_", part["object"])
            key = (token, control["identity"])
            variable = shape_bindings.get(key)
            if variable is None:
                variable = control.get("variable") or _default_shape_variable(part["object"], control)
                shape_bindings[key] = variable
                default(variable, control["default"])
                controls[variable] = (control["label"], float(control["minimum"]),
                                      float(control["maximum"]))
                authored_controls.add(variable)
                shape_rows.append((variable, control))
                for direction, chord, target, suffix in (
                    ("Increase", control["hotkey_increase"], control["maximum"], "Increase"),
                    ("Decrease", control["hotkey_decrease"], control["minimum"], "Decrease")):
                    if chord:
                        binding_key = "\0".join((token, control["identity"], variable))
                        binding_id = hashlib.sha256(binding_key.encode("utf-8")).hexdigest()[:16]
                        key_stem = re.sub(r"[^A-Za-z0-9_]+", "_", variable.lstrip("$")).strip("_")
                        key_stem = re.sub(r"(?:^|_)[0-9a-fA-F]{12,}(?=_|$)", "", key_stem).strip("_")
                        key_prefix = f"KeyShape_{key_stem}_" if key_stem else "KeyShape"
                        key_tail = f"_{suffix}" if key_stem else suffix
                        bindings.append((key_prefix + binding_id + key_tail,
                                         variable, "hold", *_key_chord(chord),
                                         float(control["hotkey_speed"]), control["label"],
                                         [float(target)]))
            elif control.get("variable"):
                require(variable == control["variable"],
                        "shared shape identity maps to multiple state variables")
            shape_variables[control["shape"]] = variable
        runtime_parts[part_id] = dict(visible=_part_visibility(part),
                                      shapes=shape_variables)

    for part in parts:
        part_id = _part_id(part["partId"])
        for clip in part.get("shapeAnimations", ()):
            identity = clip["id"]
            variable = clip.get("speedVariable") or ("$anim_speed_" + _identifier(identity))
            sample_counts = {len(values) for values in clip["channels"].values()}
            require(len(sample_counts) <= 1,
                    "Animation tracks must share one sample timeline: " + identity)
            animation = merge_animation(identity, clip["label"], clip.get("key", ""),
                clip["duration"], clip["speed"], clip["loop"], clip["autoplay"],
                next(iter(sample_counts), None), variable, clip.get("sample_rate"), clip.get('_groupIdentity'))
            if clip.get('clock') == 'clip':
                animation['clock'] = 'clip'
            for shape, samples in clip["channels"].items():
                state = runtime_parts[part_id]["shapes"].get(shape)
                require(state is not None, "animated shape lacks a Format 3 control: " + shape)
                require(state not in animation["tracks"] or
                        (len(animation["tracks"][state]) == len(samples) and
                         all(math.isclose(a, b, rel_tol=1e-6, abs_tol=1e-6)
                             for a, b in zip(animation["tracks"][state], samples))),
                        "conflicting shared Animation target: " + identity + "/" + state)
                animation["tracks"][state] = samples

    for clip in material_clips:
        identity = clip["id"]
        speed = clip.get("speedVariable") or ("$mat_speed_" + _identifier(identity))
        sample_counts = {len(target["samples"]) for target in clip["targets"]}
        require(len(sample_counts) <= 1,
                "Animation tracks must share one sample timeline: " + identity)
        animation = merge_animation(identity, clip["label"], clip.get("key", ""),
            clip["duration"], clip["speed"], clip["loop"], clip["autoplay"],
            next(iter(sample_counts), None), speed if identity not in animations else clip.get("speedVariable"),
            clip.get("sample_rate"), clip.get('_groupIdentity'))
        for target in clip["targets"]:
            variable = target["variable"]
            samples = target["samples"]
            require(samples, "material animation track has no samples")
            low, high = min(samples), max(samples)
            if low == high:
                high = low + max(1.0, abs(low) * 0.01)
            default(variable, samples[0])
            controls[variable] = (clip["label"] + " " + target["property"], low, high)
            authored_controls.add(variable)
            require(variable not in animation["tracks"],
                    "duplicate mixed Animation target: " + identity + "/" + variable)
            animation["tracks"][variable] = samples
            material_tracks[variable] = dict(material=target["material"],
                property=target["property"], kind=target["kind"], component=target["component"])
        material_ids.add(identity)

    for source in bone_animations:
        identity = _identifier(source["id"])
        skeleton = _identifier(source["skeleton"])
        pre_acl = source.get('preencoded_acl')
        if pre_acl is not None:
            speed = float(source.get("speed", 1.0))
            key = source.get("key", "")
            autoplay = bool(source.get("autoplay", False))
            sample_count = int(pre_acl['sample_count'])
            bone_paths = list(pre_acl.get('bone_paths', ()))
            face_ctrls = list(pre_acl.get('face_controls', ()))
            require(bone_paths or face_ctrls, 'Animation has no bone or facial channels: ' + identity)
            require(identity not in animations, 'preencoded ACL clip cannot merge mixed tracks: ' + identity)
            animation = merge_animation(identity, source.get("label", identity), key,
                float(source["duration"]), speed, bool(source["loop"]), autoplay,
                sample_count, source.get("speedVariable"),
                int(source["sample_rate"]), source.get('_groupIdentity'))
            clock = source.get('clock', 'eff')
            require(clock in ('eff', 'game', 'clip'), 'invalid playback clock: ' + identity)
            animation['clock'] = clock
            animation['preencodedAcl'] = bytes(pre_acl['acl_bytes'])
            animation['boneTracks'] = [dict(skeleton=skeleton, path=bp) for bp in bone_paths]
            if face_ctrls:
                require(len(face_ctrls) <= 128, 'Too many facial channels: ' + identity)
                animation['faceTracks'] = [dict(skeleton=skeleton, control=ctrl) for ctrl in face_ctrls]
            if source.get('parent_bones'):
                animation['parentBones'] = [(float(t), str(b)) for t, b in source['parent_bones']]
            continue
        face = source.get('face_tracks', {})
        decoded = (_decode_bone_animation_payload(source["data"], source["id"]) if source.get("data")
                   else dict(id=identity, skeleton=skeleton, tracks=[], duration=source['duration'],
                             loop=source['loop'], sample_rate=source['sample_rate']))
        require(decoded["id"] == identity and decoded["skeleton"] == skeleton,
                "sampled Bone animation identity differs: " + identity)
        speed = float(source.get("speed", 1.0))
        key = source.get("key", "")
        autoplay = bool(source.get("autoplay", False))
        require(decoded['tracks'] or face, 'Animation has no bone or facial channels: ' + identity)
        sample_count = len(decoded["tracks"][0]["samples"] if decoded['tracks'] else next(iter(face.values())))
        animation = merge_animation(identity, source.get("label", identity), key,
            decoded["duration"], speed, decoded["loop"], autoplay,
            sample_count, source.get("speedVariable") if identity not in animations else None,
            decoded["sample_rate"], source.get('_groupIdentity'))
        clock = source.get('clock', 'eff')
        require(clock in ('eff', 'game', 'clip') and animation.get('clock', clock) == clock,
                'mixed Bone animation tracks must share one playback clock: ' + identity)
        animation['clock'] = clock
        require(all(len(values) == sample_count
                    for values in animation["tracks"].values()) and
                all(len(track["samples"]) == sample_count
                    for track in animation["boneTracks"]),
                "mixed Animation tracks must share one sample timeline: " + identity)
        existing_bones = {(track["skeleton"], track["path"]) for track in animation["boneTracks"]}
        for track in decoded["tracks"]:
            key = (track["skeleton"], track["path"])
            require(key not in existing_bones, "duplicate mixed Animation Bone target: " + identity)
            existing_bones.add(key)
            animation["boneTracks"].append(track)
        if face:
            targets = animation.setdefault('faceTracks', [])
            existing = {(track['skeleton'], track['control']) for track in targets}
            for control, values in sorted(face.items()):
                require(_face_control(control) and (skeleton, control) not in existing and
                        len(values) == sample_count >= 2 and all(0 <= v <= 1 for v in values),
                        'Invalid facial channel: ' + control)
                targets.append(dict(skeleton=skeleton, control=control, samples=values))
            require(len(targets) <= 128, 'Too many facial channels: ' + identity)
        if source.get('parent_bones'):
            animation['parentBones'] = [(float(t), str(b)) for t, b in source['parent_bones']]

    author_mounts = {}
    for effect in effects:
        graph = effect.get('authorHierarchy')
        if graph:
            validate_author_hierarchy(graph)
        for source in effect.get('_mount_tracks', ()):
            require(graph and source['hierarchy'] == graph['id'],
                    'author mount Animation hierarchy unresolved')
            key = (source['id'], source['hierarchy'])
            if key in author_mounts:
                require(author_mounts[key] == source,
                        'shared author mount Animation differs')
                continue
            author_mounts[key] = source
            clip = merge_animation(source['id'], source['label'], source.get('key', ''),
                source['duration'], source['speed'], source['loop'], source['autoplay'],
                source['sample_count'], source.get('speedVariable'), source['sample_rate'],
                source.get('_groupIdentity'))
            targets = {(track['hierarchy'], track['path'])
                       for track in clip['transformTracks']}
            for track in source['tracks']:
                target = (source['hierarchy'], track['path'])
                require(target not in targets,
                        'duplicate mixed Animation Transform target: ' + source['id'])
                require(len(track['samples']) == source['sample_count'] and
                        all(len(sample) == 10 for sample in track['samples']) and
                        all(math.isfinite(value) for sample in track['samples'] for value in sample),
                        'author mount Transform timeline differs: ' + source['id'])
                targets.add(target)
                clip['transformTracks'].append(dict(
                    hierarchy=source['hierarchy'], path=track['path'],
                    samples=track['samples']))

    # Keep reading and exporting pre-unification author resources. New Blender
    # exports use transformTracks above and do not create AnimationClip bundles.
    native_mounts = {}
    for effect in effects:
        graph = effect.get('authorHierarchy')
        for source in effect.get('_mount_native', ()):
            require(graph and source['hierarchy'] == graph['id'], 'native mount hierarchy unresolved')
            key = (source['id'], source['hierarchy'])
            if key in native_mounts:
                require(native_mounts[key] == source, 'shared native mount animation differs')
                continue
            native_mounts[key] = source
            clip = merge_animation(source['id'], source['label'], source.get('key', ''),
                source['duration'], source['speed'], source['loop'], source['autoplay'],
                source['sample_count'], source.get('speedVariable'), source['sample_rate'], source.get('_groupIdentity'))
            clip['nativeOutputs'].append(source)

    for clip in animations.values():
        if clip.get('clock') == 'game':
            require(not clip['nativeOutputs'] and not clip['transformTracks'] and
                    not (clip['tracks'].keys() & material_tracks.keys()),
                    'game rig Animation supports sampled bone, facial, and Part shape tracks: ' + clip['id'])

    for source in camera_animations:
        identity = _identifier(source['id'])
        space = source.get('space', 'stage')
        height_ref = float(source.get('height_ref', 0.0))
        height_scale_mode = source.get('height_scale_mode', 'uniform')
        require((space in ('stage', 'actor') or (isinstance(space, str) and space.startswith('ActorSlot') and len(space) > 9)) and
                math.isfinite(height_ref) and (height_ref == 0.0 or 0.0 < height_ref < 10.0) and
                height_scale_mode in ('uniform', 'y_only'),
                'Camera animation space/height_ref/height_scale_mode invalid: ' + identity)
        curve = source.get('curve')
        if curve is not None:
            keys = curve['keys']
            require(len(keys) >= 1 and curve['fps'] >= 1.0 and curve['scale'] > 0.0 and
                    curve['end_frame'] >= curve['start_frame'],
                    'Camera curve metadata invalid: ' + identity)
            for idx, k in enumerate(keys):
                require(math.isfinite(k['frame']) and len(k['target']) == 3 and len(k['rot']) == 3 and
                        math.isfinite(k['distance']) and 1.0 <= k['fov'] <= 179.0 and
                        len(k['bezier']) == 24 and (idx == 0 or k['frame'] > keys[idx - 1]['frame']),
                        'Camera curve keyframe invalid: ' + identity)
            animation = merge_animation(
                identity, source.get('label', identity), source.get('key', ''),
                float(source['duration']), float(source.get('speed', 1.0)),
                bool(source.get('loop', True)), bool(source.get('autoplay', False)),
                max(2, len(keys)),
                source.get('speedVariable') if identity not in animations else None,
                source.get('sample_rate') or 60, source.get('_groupIdentity'))
            require('camera' not in animation, 'duplicate Camera track on Animation: ' + identity)
            animation['camera'] = dict(curve=curve, space=space, height_ref=height_ref,
                                       height_scale_mode=height_scale_mode)
            continue
        transforms = source['transforms']
        fovs = source['fovs']
        nears = source.get('nears')
        cuts = [int(c) for c in source.get('cuts', ())]
        require(len(transforms) >= 2 and len(fovs) == len(transforms) and
                (nears is None or len(nears) == len(transforms)),
                'Camera animation sample counts differ: ' + identity)
        for sample in transforms:
            require(len(sample) == 10 and all(math.isfinite(v) for v in sample) and
                    abs(sum(v * v for v in sample[3:7]) - 1.0) <= 0.001,
                    'Camera animation transform sample invalid: ' + identity)
        require(all(math.isfinite(v) and 1.0 <= v <= 179.0 for v in fovs),
                'Camera animation FOV outside [1, 179]: ' + identity)
        if nears is not None:
            require(all(math.isfinite(v) and v > 0.0 for v in nears),
                    'Camera animation near clip must be positive: ' + identity)
        for i, cut in enumerate(cuts):
            require(0 <= cut < len(transforms) - 1 and (i == 0 or cut > cuts[i - 1]),
                    'Camera animation cut frames must be strictly increasing within segment count: ' + identity)
        animation = merge_animation(
            identity, source.get('label', identity), source.get('key', ''),
            float(source['duration']), float(source.get('speed', 1.0)),
            bool(source.get('loop', True)), bool(source.get('autoplay', False)),
            len(transforms),
            source.get('speedVariable') if identity not in animations else None,
            source.get('sample_rate'), source.get('_groupIdentity'))
        require('camera' not in animation, 'duplicate Camera track on Animation: ' + identity)
        animation['camera'] = dict(transforms=transforms, fovs=fovs, nears=nears,
                                   space=space, height_ref=height_ref,
                                   height_scale_mode=height_scale_mode, cuts=cuts)

    audio_entries = {}
    for source in audio_tracks:
        raw_id = _identifier(source['id'])
        section_id = raw_id if raw_id.startswith('Audio') else 'Audio' + raw_id
        require(len(section_id) > 5 and section_id not in audio_entries,
                'Audio section ID invalid or duplicated: ' + section_id)
        src_path = Path(source['sourcePath'])
        require(src_path.is_file(), 'Audio source file missing: ' + str(src_path))
        size = src_path.stat().st_size
        require(0 < size <= 256 * 1024 * 1024, 'Audio file empty or exceeds 256 MiB: ' + str(src_path))
        duration = float(source['duration'])
        volume = float(source.get('volume', 1.0))
        offset = float(source.get('offset', 0.0))
        require(math.isfinite(duration) and duration > 0.0 and
                math.isfinite(volume) and 0.0 <= volume <= 2.0 and
                math.isfinite(offset) and abs(offset) <= 3600.0, 'Audio timing/volume invalid: ' + section_id)
        key_text = source.get('key', '')
        if key_text:
            _key_chord(key_text)
        audio_entries[section_id] = dict(
            id=section_id, sourcePath=str(src_path), label=source.get('label') or section_id,
            duration=duration, volume=volume, offset=offset,
            loop=bool(source.get('loop', False)), autoplay=bool(source.get('autoplay', False)),
            mute_game_bgm=bool(source.get('mute_game_bgm', False)), key=key_text,
            bind_clip=source.get('bind_clip', ''), master=bool(source.get('master', True)))

    effect_state = {}
    effect_bundle_labels = {}
    for effect in effects:
        native = effect["native"]
        label = effect.get("label") or effect.get("id") or native["key"]
        for index, _bundle in enumerate(native["bundles"]):
            effect_bundle_labels.setdefault((native["key"], index), []).append(label)
    if effect_bundle_paths is None:
        effect_bundle_paths = named_resource_paths(
            [(key + "_" + str(index), sorted(labels, key=str.casefold)[0] + "_" + str(index))
             for (key, index), labels in effect_bundle_labels.items()], "effects", ".effres")

    for effect in effects:
        prefab = effect.get("targetPrefab", "")
        renderer_path = effect.get("rendererPath", "")
        target_path = effect.get("targetPath", "")
        target_asset = effect.get("targetAsset", "")
        target_bones = effect.get("bones", [])
        replacement = effect.get("mode") == "replace_game_prefab"
        valid_prefab = (prefab.startswith("assets/") and prefab.endswith(".prefab") and
                        "\\" not in prefab and all(part not in ("", ".", "..")
                                                    for part in prefab.split("/")))
        if replacement:
            require(valid_prefab and not renderer_path and not target_path and not target_asset and
                    not effect.get("part") and not effect.get("bone") and not target_bones,
                    "Format 3 Effect replacement requires one exact game Prefab logical path")
        else:
            require(valid_prefab and not renderer_path.startswith("/") and "\\" not in renderer_path and ".." not in renderer_path and "//" not in renderer_path and
                    target_path.startswith("assets/") and ".." not in target_path and target_asset,
                    "Format 3 Effect requires exact Prefab/Renderer/Mesh source proof")
            require(not effect.get("bone") or target_bones,
                    "Format 3 bone-mounted Effect requires a source bone palette")
        identity = effect["id"]
        control_identity = effect.get('authorMounts', {}).get('root', identity)
        variable = "$fx_" + _identifier(control_identity)
        default(variable, int(effect.get("autoplay", True)))
        controls[variable] = (effect["label"], 0.0, 1.0)
        keys = effect.get("keys") or ([effect["key"]] if effect.get("key") else [])
        if identity == control_identity:
            for index, chord in enumerate(keys):
                bindings.append(("KeyRuntime" + _identifier(identity) + ("" if index == 0 else "_K" + str(index + 1)),
                    variable, "cycle", *_key_chord(chord), 1.0, "", [0.0, 1.0]))
        native = effect["native"]
        runtime_part = _effect_runtime_part(effect, parts)
        row = dict(id=identity, controlIdentity=control_identity, label=effect["label"], part=runtime_part,
                   bone=effect.get("bone", ""), variable=variable,
                   autoplay=bool(effect.get("autoplay", True)),
                   position=effect["position"], rotation=effect["rotation"], scale=effect["scale"],
                   targetPrefab=effect.get("targetPrefab", ""),
                   rendererPath=effect.get("rendererPath", ""),
                   targetPath=effect.get("targetPath", ""), targetAsset=effect.get("targetAsset", ""),
                   targetBones=target_bones, authorHierarchy=effect.get("authorHierarchy"), mountNode=effect.get("mountNode", ""),
                   lodTargets=effect.get('lodTargets', []),lodCoverage=effect.get('lodCoverage','all'),lodAnchor=effect.get('lodAnchor'),
                   native=dict(key=native["key"], prefab=native["prefab"], rootName=native["rootName"],
                       root=native["root"], particles=native["particles"], bundles=[],
                       gameResources=native.get('gameResources', []), authorResources=native.get('authorResources', [])))
        for index, bundle in enumerate(native["bundles"]):
            file = effect_bundle_paths[native["key"] + "_" + str(index)]
            row["native"]["bundles"].append(dict(file=file, hash=bundle["hash"],
                                                  size=len(bundle["data"]),
                                                  dependencies=bundle["dependencies"]))
        effect_state[identity] = row

    unique_bindings = {}
    for row in bindings:
        # Shared variables may be used by several imported Meshes. One key
        # updates that variable once, irrespective of the number of users.
        semantic = (row[1], row[2], row[3], row[4], row[5], tuple(row[7]))
        unique_bindings.setdefault(semantic, row)
    bindings = list(unique_bindings.values())
    existing_bindings = {row[0] for row in bindings}
    for binding in preserved_bindings or ():
        if binding['id'] in existing_bindings:
            continue
        variable = binding['variable']
        require(variable in defaults, 'preserved INI binding state is undeclared: ' + variable)
        semantic = (variable, binding['type'], _key_chord(binding['key']), float(binding['speed']),
                    tuple(float(value) for value in binding['values']))
        if any((row[1], row[2], (row[3], row[4]), row[5],
                tuple(float(value) for value in row[7])) == semantic for row in bindings):
            continue
        bindings.append((binding['id'], variable, binding['type'],
                         *_key_chord(binding['key']), float(binding['speed']),
                         binding.get('label', ''), list(map(float, binding['values']))))
        existing_bindings.add(binding['id'])

    if return_state:
        return dict(defaults=defaults, persistent=persistent, controls=controls,
                    bindings=bindings, parts=runtime_parts, animations=animations,
                    animation_groups=animation_groups, switch_values=switch_values,
                    material_ids=material_ids, material_tracks=material_tracks,
                    effects=effect_state, audio=audio_entries, authored_defaults=authored_defaults,
                    authored_controls=authored_controls)

    require(not any(c.get('nativeOutputs') or c.get('faceTracks') or c.get('camera') for c in animations.values()) and
            not audio_entries and not any(e.get('authorHierarchy') for e in effect_state.values()),
            'author Transform/native/camera/audio animations require controls=ini')
    writer = _ControlWriter()
    writer.string(CONTROLS_METADATA_STRUCTURE)
    writer.integer(6)
    writer.integer(1)
    writer.integer(len(defaults))
    for key in sorted(defaults):
        writer.string(key); writer.data.extend(struct.pack("<d", defaults[key]))
    writer.integer(len(persistent))
    for key in sorted(persistent): writer.string(key)
    writer.integer(len(controls))
    for key in sorted(controls):
        label, low, high = controls[key]
        writer.string(key); writer.string(label)
        writer.data.extend(struct.pack("<dd", low, high))
    writer.integer(len(bindings))
    for identity, variable, kind, vk, modifiers, speed, label, values in bindings:
        for value in (identity, variable, kind): writer.string(value)
        writer.integer(vk); writer.integer(modifiers)
        writer.data.extend(struct.pack("<d", speed)); writer.string(label)
        writer.integer(len(values))
        for value in values: writer.data.extend(struct.pack("<d", value))
    writer.integer(len(runtime_parts))
    for part in sorted(runtime_parts):
        state = runtime_parts[part]; writer.string(part); _write_expr(writer, state["visible"])
        writer.integer(len(state["shapes"]))
        for shape in sorted(state["shapes"]): writer.string(shape); writer.string(state["shapes"][shape])
    writer.integer(len(animations))
    for identity in sorted(animations):
        animation = animations[identity]
        writer.string(identity); writer.string(animation["label"]); writer.string(animation["speedVariable"])
        writer.integer(_key_chord(animation["key"])[0] if animation["key"] else 0)
        writer.integer(_key_chord(animation["key"])[1] if animation["key"] else 0)
        writer.data.extend(struct.pack("<dd", animation["duration"], animation["speed"]))
        writer.integer(int(animation["loop"])); writer.integer(int(animation["autoplay"]))
        writer.integer(len(animation["tracks"]))
        for variable in sorted(animation["tracks"]):
            writer.string(variable); values = animation["tracks"][variable]
            writer.integer(len(values))
            for value in values: writer.data.extend(struct.pack("<d", value))
        writer.integer(len(animation.get("boneTracks", ())))
        for track in animation.get("boneTracks", ()):
            writer.string(track["skeleton"]); writer.string(track["path"])
            writer.integer(len(track["samples"]))
            for sample in track["samples"]: writer.data.extend(struct.pack("<10d", *sample))
    writer.integer(len(material_ids))
    for identity in sorted(material_ids): writer.string(identity)
    writer.integer(len(material_tracks))
    for variable in sorted(material_tracks):
        track = material_tracks[variable]
        writer.string(variable); writer.string(track["material"]); writer.string(track["property"])
        writer.string(track["kind"]); writer.integer(track["component"])
    writer.integer(len(effect_state))
    for identity in sorted(effect_state):
        effect = effect_state[identity]
        for value in (effect["id"], effect["label"], effect["part"], effect["bone"], effect["variable"]): writer.string(value)
        writer.integer(int(effect["autoplay"]))
        for value in effect["position"] + effect["rotation"] + effect["scale"]:
            writer.data.extend(struct.pack("<d", value))
        for value in (effect["targetPrefab"], effect["rendererPath"], effect["targetPath"], effect["targetAsset"]): writer.string(value)
        writer.integer(len(effect["targetBones"]))
        for value in effect["targetBones"]: writer.string(value)
        native = effect["native"]
        for value in (native["key"], native["prefab"], native["rootName"]): writer.string(value)
        writer.integer(native["root"]); writer.integer(native["particles"]); writer.integer(len(native["bundles"]))
        for bundle in native["bundles"]:
            writer.string(bundle["file"]); writer.string(bundle["hash"]); writer.integer(bundle["size"])
            writer.integer(len(bundle["dependencies"]))
            for dependency in bundle["dependencies"]: writer.integer(dependency)
    return encode_resource_file(6, writer.finish(), b""), runtime_parts


def _identifier(value):
    value = str(value)
    require(re.fullmatch(r"[A-Za-z0-9_.-]+", value) is not None,
            "Format 3 identifier is invalid: " + value)
    return value


def _part_id(part_id):
    value = _identifier(part_id)
    return _identifier("Part" + value.removeprefix("Mesh"))


def part_resource_id(part_id):
    return _part_id(part_id)


def identifier(value):
    return _identifier(value)


def _resource_stem(label, identity):
    label = str(label or "").strip()
    if not label:
        label = re.sub(r"_[0-9a-fA-F]{12,}$", "", str(identity))
    label = re.sub(r'(?:_[0-9a-fA-F]{12,})+$', '', label)
    # Keep author names, including CJK, readable on disk. Only characters that
    # Windows paths cannot represent are replaced; IDs have a separate grammar.
    stem = re.sub(r'[<>:"/\\|?*\s\x00-\x1f]+', "_", label).strip(" ._-")
    if not stem:
        stem = "Resource"
    reserved = {"CON", "PRN", "AUX", "NUL"}
    reserved.update("COM" + str(i) for i in range(1, 10))
    reserved.update("LPT" + str(i) for i in range(1, 10))
    if stem.split(".", 1)[0].upper() in reserved:
        stem = "_" + stem
    return stem[:96].rstrip(" .") or "Resource"


def named_resource_paths(rows, directory, extension, *, existing=None, reserved=()):
    """Allocate readable, deterministic filenames independently of resource IDs."""
    allocated = {}
    existing = existing or {}
    used = {path.casefold() for path in reserved} | {path.casefold() for path in existing.values()}
    normalized = [(str(identity), _resource_stem(label, identity))
                  for identity, label in rows]
    for identity, stem in sorted(normalized, key=lambda row: (row[1].casefold(), row[0])):
        if identity in existing:
            allocated[identity] = existing[identity]
            used.add(existing[identity].casefold())
            continue
        candidate, suffix = stem, 2
        while (directory + "/" + candidate + extension).casefold() in used:
            tail = "_" + str(suffix)
            candidate = stem[:96-len(tail)].rstrip(" .") + tail
            suffix += 1
        path = directory + "/" + candidate + extension
        used.add(path.casefold())
        allocated[identity] = path
    return allocated


def named_resource_ids(rows, prefix):
    """Allocate short public IDs without leaking internal UUIDs or hashes."""
    result, used = {}, set()
    for number, (identity, label) in enumerate(rows, 1):
        stem = re.sub(r'[^A-Za-z0-9_.-]+', '_', str(label)).strip('._-')
        stem = re.sub(r'(?:^|_)[0-9a-fA-F]{12,}(?=_|$)', '', stem).strip('._-')
        candidate = (prefix + '_' if prefix and stem else prefix) + (stem or str(number))
        base, suffix = candidate[:96], 2
        candidate = base
        while candidate.casefold() in used:
            candidate = base + '_' + str(suffix)
            suffix += 1
        used.add(candidate.casefold())
        result[str(identity)] = candidate
    return result


def _retain_resource_ids(generated, existing, reserved):
    used = set(reserved)
    result = {}
    for identity, name in generated.items():
        if identity in existing:
            result[identity] = existing[identity]
            used.add(result[identity])
            continue
        base, suffix = name, 2
        while name in used:
            name = base + '_' + str(suffix)
            suffix += 1
        result[identity] = name
        used.add(name)
    return result


def _readable_public_ini(root, ini, stable_variables=(), published_ids=None, reserved_ids=(),
                         reserved_variables=()):
    """Hide generated identity suffixes without changing logical game paths."""
    aliases = {}
    occupied = set(ini.sections()) | set(reserved_ids)
    claimed = set()
    for section, public in (published_ids or {}).items():
        if section in ini and public != section:
            require(public not in ini and public not in claimed, 'Published resource ID collides: ' + public)
            aliases[section] = public
            claimed.add(public)
            occupied.add(public)
    for section in ini.sections():
        if section in aliases or (published_ids or {}).get(section) == section:
            continue
        # Skeleton and ResourceEffect IDs are also stored inside their .effres
        # resource envelopes before public INI shortening runs.
        if section.startswith(('Skeleton', 'ResourceEffect')):
            continue
        if section.startswith('Parameter_') and ini[section].get('variable') in stable_variables:
            continue
        if not re.search(r'[0-9a-fA-F]{12,}', section):
            continue
        base = re.sub(r'(?:_?[0-9a-fA-F]{12,})+', '', section).rstrip('_.-') or 'Resource'
        bare_prefixes = {
            'Animation', 'Audio', 'SourceSlots', 'Timeline', 'AttachEffect', 'ReplaceEffect',
            'Bone', 'Rule', 'Transition', 'ClothProfile', 'Material', 'Texture',
            'Mesh', 'Part', 'Replace', 'Resource', 'ResourceEffect', 'ResourceEffectAuthor',
        }
        candidate, suffix = ((base + '_1') if base in bare_prefixes else base), 2
        while candidate in occupied:
            candidate = base + '_' + str(suffix);suffix += 1
        aliases[section] = candidate;occupied.add(candidate)
    variables = {token for section in ini.sections() for key, value in ini[section].items()
                 for token in re.findall(r'\$[A-Za-z_][A-Za-z0-9_]*', key + ' ' + value)}
    used = set(variables) | set(reserved_variables)
    for variable in sorted(variables):
        if variable in stable_variables:continue
        if not re.search(r'[0-9a-fA-F]{12,}', variable):continue
        base = re.sub(r'(?:_?[0-9a-fA-F]{12,})+', '', variable).rstrip('_')
        if base in ('', '$'):base = '$value'
        candidate, suffix = base, 2
        while candidate in used:
            candidate = base + '_' + str(suffix);suffix += 1
        aliases[variable] = candidate;used.add(candidate)
    def variables_in(value):
        return re.sub(r'\$[A-Za-z_][A-Za-z0-9_]*', lambda m: aliases.get(m[0], m[0]), value)
    def clip_token(tok):
        if tok in aliases:return aliases[tok]
        anim = 'Animation' + tok
        if anim in aliases:return aliases[anim][len('Animation'):]
        return tok
    def key_ref(section, key):
        if section.startswith('Timeline') and key.startswith('slot.'):
            slot = key[5:]
            return 'slot.' + aliases.get(slot, slot)
        return variables_in(key)
    def reference(section, key, value):
        # Exact scalar/list references only; never rewrite file paths or labels.
        if section.startswith('Timeline') and (key == 'clips' or key == 'master' or key.startswith('slot.')):
            return ','.join(clip_token(v.strip()) for v in value.split(','))
        if section.startswith('Variant') and (key == 'default' or key.startswith('profile.')):
            return clip_token(value.strip())
        if value in aliases:return aliases[value]
        return ','.join(aliases.get(v, v) for v in value.split(',')) if ',' in value else variables_in(value)
    rows = [(aliases.get(section, section), {key_ref(section, k): reference(section, k, v) for k, v in ini[section].items()})
            for section in ini.sections()]
    for old, new in list(aliases.items()):
        if old not in ini or not old.startswith('Material') or old.startswith(('MaterialTrack', 'MaterialAnimation')):continue
        declaration = ini[old];path = root / declaration['path'];data = path.read_bytes()
        header = HEADER.unpack_from(data);payload = data[HEADER.size + header[3]:]
        path.write_bytes(encode_material_resource(new, declaration['path'], declaration['source.path'],
                                                  declaration['source.asset'], payload))
    ini.clear()
    for section, values in rows:ini[section] = values
    def text_references(text):
        def rewrite_clip(command):
            name = 'Animation' + command[2]
            return command[1] + aliases.get(name, name)[len('Animation'):]

        def rewrite(token):
            name, separator, suffix = token[0].rpartition('.material_slots')
            if separator and not suffix:
                return aliases.get(name, name) + separator
            return aliases.get(token[0], token[0])

        def rewrite_clips(match):
            items = []
            for part in match[2].split(','):
                token = part.strip()
                name = 'Animation' + token
                items.append(aliases.get(name, name)[len('Animation'):])
            return match[1] + ', '.join(items)

        rewritten = re.sub(r'(?m)^[ \t]*[;#][^\n]*|"(?:\\.|[^"\\])*"|\$?[A-Za-z0-9_.-]+',
                           lambda token: token[0] if token[0].lstrip().startswith(('#', ';', '"')) else rewrite(token), text)
        rewritten = re.sub(r'(?m)^([ \t]*clips[ \t]*=[ \t]*)([^\r\n]+)', rewrite_clips, rewritten)
        return re.sub(r'(?m)^([ \t]*(?:(?:do|code)[ \t]*=[ \t]*)?(?:play|pause|stop)[ \t]+)([A-Za-z0-9_.-]+)(?=[ \t\r]*$)',
                      rewrite_clip, rewritten)
    return text_references, aliases


def _dds_header(width, height, mips, format_id, linear):
    require(format_id in (4, 25, 27), "DDS Texture format is unsupported")
    header = bytearray(148)
    header[:4] = b"DDS "
    def put(offset, value):
        struct.pack_into("<I", header, offset, int(value))
    flags = 0x1007 | (8 if format_id == 4 else 0x80000) | (0x20000 if mips > 1 else 0)
    put(4, 124); put(8, flags); put(12, height); put(16, width)
    put(20, width * 4 if format_id == 4 else max(1, (width + 3) // 4) * 16)
    put(28, mips); put(76, 32); put(80, 4); put(84, int.from_bytes(b"DX10", "little"))
    put(108, 0x1000 | (0x400008 if mips > 1 else 0))
    put(128, 28 if format_id == 4 and linear else 29 if format_id == 4 else
         83 if format_id == 27 else 98 if linear else 99)
    put(132, 3); put(140, 1)
    return bytes(header)


def _write_ini(root, ini):
    import io
    output = io.StringIO()
    ini.write(output, space_around_delimiters=False)
    (Path(root) / "mod.ini").write_text(output.getvalue(), encoding="utf-8", newline="\n")


def _number(value):
    value = float(value)
    require(math.isfinite(value), "INI number is nonfinite")
    return format(value, '.17g')


def _widget_control_program_source(text, declarations, state):
    """Update widget-owned fields without rewriting imported actions or UI."""
    updates = {}
    for section in declarations.sections():
        if not section.startswith('Parameter'):
            continue
        row = declarations[section]
        variable = row.get('variable')
        if variable not in state['authored_defaults']:
            continue
        require('value' not in row,
                'Blender control cannot edit a computed Parameter: ' + section)
        fields = {'default': _number(state['defaults'][variable])}
        if variable in state['authored_controls']:
            label, low, high = state['controls'][variable]
            fields.update(label=label, min=_number(low), max=_number(high))
            # Blender exposes one editable range, not a separate soft range.
            for key, value in (('ui.min', low), ('ui.max', high)):
                if key in row:
                    fields[key] = _number(value)
        updates[section] = fields
    if not updates:
        return text

    headers = list(re.finditer(r'(?m)^[ \t]*\[([^\]\r\n]+)\][^\r\n]*(?:\r?\n|$)', text))
    chunks = [text[:headers[0].start()]]
    for index, header in enumerate(headers):
        block = text[header.start():headers[index + 1].start() if index + 1 < len(headers) else len(text)]
        for key, value in updates.get(header.group(1), {}).items():
            pattern = r'(?m)^([ \t]*' + re.escape(key) + r'[ \t]*=[ \t]*)[^\r\n]*'
            block, count = re.subn(pattern, lambda match: match[1] + value, block, count=1)
            if not count:
                block = block.rstrip('\r\n') + '\n' + key + '=' + value + '\n'
        chunks.append(block)
    return ''.join(chunks)


def _logical_source_path(value):
    return (isinstance(value, str) and value.startswith(('assets/', 'packages/')) and
            not any(c in value for c in '\\:\0') and
            all(part not in ('', '.', '..') for part in value.split('/')))


def _material_bindings(values, section, prefix):
    bindings = {}
    for key, value in values.items():
        if key.startswith(prefix):
            index, _, field = key[len(prefix):].partition(".")
            require(index.isascii() and index.isdecimal() and len(index) <= 10 and
                    int(index) <= 0xFFFFFFFF and index == str(int(index)),
                    "invalid Part Material binding index: " + section)
            bindings.setdefault(int(index), {})[field] = value
    require(sorted(bindings) == list(range(len(bindings))), "Part Material binding indices are not contiguous: " + section)
    fields = ("mesh.path", "mesh.asset", "material.path", "material.asset")
    seen = set()
    for row in bindings.values():
        require(set(row) == set(fields) and _logical_source_path(row["mesh.path"]) and
                _logical_source_path(row["material.path"]) and row["mesh.asset"] and row["material.asset"],
                "invalid Part Material binding: " + section)
        identity = (row["mesh.path"].lower(), row["mesh.asset"],
                    row["material.path"].lower(), row["material.asset"])
        require(identity not in seen, "duplicate Part Material binding: " + section)
        seen.add(identity)
    return tuple(sorted(seen))


def _source_slots(ini):
    slots = {}
    for section in ini.sections():
        if not section.startswith('SourceSlots'):
            continue
        row = ini[section]
        require(section != 'SourceSlots' and _identifier(section) == section and
                all(field == 'scope' or field.startswith('binding.') for field in row),
                "invalid SourceSlots declaration: " + section)
        scope = row.get('scope')
        bindings = _material_bindings(row, section, 'binding.')
        require(scope in ('visible', 'shadows') and bindings,
                "SourceSlots requires visible or shadows scope and at least one binding: " + section)
        slots[section] = scope, bindings
    return slots


def _part_material_scope(values, section, source_slots, visible_by_default=False):
    scope = values.get("material_scope")
    bindings = _material_bindings(values, section, "material_binding.")
    if scope is None:
        require(not bindings, "Part Material bindings require a scope: " + section)
        return None, bindings
    require(values.get("material"), "Part material_scope requires material: " + section)
    if scope.startswith('SourceSlots'):
        require(scope in source_slots, "Part SourceSlots reference is unresolved: " + section + "/" + scope)
        require(not bindings, "Part cannot mix SourceSlots and inline material bindings: " + section)
        return source_slots[scope]
    require(scope in ("legacy", "visible", "shadows", "all"), "invalid Part Material scope: " + section)
    require(scope in ("visible", "shadows") or not bindings,
            "Part Material scope cannot restrict its bindings: " + section)
    return scope, bindings


def _share_part_material_bindings(ini):
    source_slots = _source_slots(ini)
    shared = {binding: section for section, binding in source_slots.items()}
    ordinal = 1
    for section in ini.sections():
        if not section.startswith('Part'):
            continue
        values = ini[section]
        scope, bindings = _part_material_scope(values, section, source_slots)
        inline = [key for key in values if key.startswith('material_binding.')]
        if not inline:
            continue
        group = scope, bindings
        if group not in shared:
            while f'SourceSlots{ordinal}' in ini:
                ordinal += 1
            source = f'SourceSlots{ordinal}'
            slots = {'scope': scope}
            fields = ('mesh.path', 'mesh.asset', 'material.path', 'material.asset')
            for index, identities in enumerate(bindings):
                for field, identity in zip(fields, identities):
                    slots[f'binding.{index}.{field}'] = identity
            ini[source] = slots
            shared[group] = source
        values['material_scope'] = shared[group]
        for key in inline:
            del values[key]


_ANIMATION_BINDING_MAGIC = b'EFFANM2\0'
_ANIMATION_BINDING_LIMIT = 4 * 1024 * 1024


def _animation_bindings(data):
    if not data.startswith(_ANIMATION_BINDING_MAGIC):
        return {}, data
    require(len(data) >= 12, 'animation binding header truncated')
    size = struct.unpack_from('<I', data, 8)[0]
    require(size <= _ANIMATION_BINDING_LIMIT and 12 + size < len(data),
            'animation binding extent differs')
    reader = _MetadataReader(data[12:12 + size])
    count = reader.integer()
    require(count <= 16384, 'animation binding count exceeds limit')
    bindings = {}
    targets = set()
    for _ in range(count):
        channel, node = reader.integer(), reader.integer()
        skeleton, path = reader.string(), reader.string()
        require(channel not in bindings and node < 16384 and skeleton and
                _valid_bone_path(path) and (skeleton, path) not in targets,
                'animation bone binding differs')
        bindings[channel] = (skeleton, path, node)
        targets.add((skeleton, path))
    reader.end()
    return bindings, data[12 + size:]


def decode_camera_curve_samples(data):
    _, data = _animation_bindings(data)
    reader = _MetadataReader(data)
    require(reader.string() == 'EFF_CAMERA_VMD_CURVES/1', 'camera curve structure differs')
    require(len(data) - reader.offset >= 32, 'camera curve header truncated')
    fps, scale, start_frame, end_frame = struct.unpack_from('<4d', data, reader.offset)
    reader.offset += 32
    require(math.isfinite(fps) and fps > 0 and math.isfinite(scale) and scale > 0 and
            math.isfinite(start_frame) and math.isfinite(end_frame) and end_frame >= start_frame,
            'camera curve timing parameters invalid')
    count = reader.integer()
    require(1 <= count <= 1_000_000 and count <= (len(data) - reader.offset) // 61,
            'camera curve keyframe extent differs')
    keys = []
    for _ in range(count):
        vals = struct.unpack_from('<9f24sB', data, reader.offset)
        reader.offset += 61
        require(all(math.isfinite(v) for v in vals[:9]), 'camera curve float is nonfinite')
        keys.append(dict(
            frame=vals[0],
            target=list(vals[1:4]),
            rot=list(vals[4:7]),
            distance=vals[7],
            fov=vals[8],
            bezier=vals[9],
            flags=vals[10],
        ))
    reader.end()
    return dict(fps=fps, scale=scale, start_frame=start_frame, end_frame=end_frame, keys=keys)


def decode_animation_samples(data, native_library=None, *, _as_numpy=False):
    _, data = _animation_bindings(data)
    reader = _MetadataReader(data)
    structure = reader.string()
    if structure == 'EFF_CAMERA_VMD_CURVES/1':
        # Curve payload has no dense scalar/bone channels; validate its layout cleanly.
        decode_camera_curve_samples(data)
        return [], []
    number, width_bytes = 'd', 8
    if structure == 'EFF_ANIMATION_ACL/1':
        from . import animation_acl
        data = animation_acl.decode(data, native_library)
        reader = _MetadataReader(data)
        require(reader.string() == 'EFF_ANIMATION_FLOAT32/1', 'ACL decoder output structure differs')
        number, width_bytes = 'f', 4
    else:
        require(structure == 'EFF_ANIMATION_SAMPLES/1', 'animation samples structure differs')
    try:
        import numpy as np
    except Exception:
        np = None
    result = []
    for width in (1, 10):
        channels = []
        count = reader.integer()
        require(count <= (len(data) - reader.offset) // 8, 'animation channel extent differs')
        for _ in range(count):
            size = reader.integer()
            require(2 <= size <= (len(data) - reader.offset) // (width_bytes * width),
                    'animation sample extent differs')
            byte_len = width_bytes * size * width
            if np is not None:
                arr = np.frombuffer(data, dtype='<' + number,
                                    count=size * width, offset=reader.offset)
                reader.offset += byte_len
                require(bool(np.all(np.isfinite(arr)) and np.all(np.abs(arr) <= 3.402823466e38)),
                        'animation sample is nonfinite or exceeds float')
                if width == 10:
                    arr = arr.reshape(size, 10)
                channels.append(arr if _as_numpy else arr.tolist())
            else:
                values = struct.unpack_from('<' + str(size * width) + number, data, reader.offset)
                reader.offset += byte_len
                require(all(math.isfinite(v) and abs(v) <= 3.402823466e38 for v in values),
                        'animation sample is nonfinite or exceeds float')
                channels.append(list(values) if width == 1 else
                                [list(values[i:i+10]) for i in range(0, len(values), 10)])
        result.append(channels)
    reader.end()
    return result


def _face_control(name):
    return re.fullmatch(r'(?:eye|brow|mouth)_[A-Za-z0-9_]{1,122}', name) is not None


def read_controls_ini(root, ini, native_library=None):
    """Read editable assembly independently of immutable resource payloads."""
    root = Path(root).resolve()
    from .effect_assembly import expand
    ini = expand(root, ini)
    def file(relative):
        require(relative and not any(c in relative for c in '\\:\0') and
                all(p not in ('', '.', '..') for p in relative.split('/')), 'unsafe INI resource path')
        path = (root / relative).resolve()
        require(root in path.parents and path.is_file(), 'INI resource is missing: ' + relative)
        return path
    def number(value):
        result = float(value)
        require(math.isfinite(result), 'INI number is nonfinite')
        return result
    def boolean(value):
        require(str(value).lower() in ('0', '1', 'false', 'true'), 'INI boolean differs')
        return str(value).lower() in ('1', 'true')
    defaults, persistent, controls, bindings = {}, set(), {}, []
    animations, material_tracks, effects, parts, audio_tracks = {}, {}, {}, {}, {}
    skeleton_paths = {}
    hierarchies=read_hierarchies(ini)
    script_version = ini.get('Mod', 'script_version', fallback='')
    script_version_int = int(script_version or '0')
    program = None
    for name, value in ini['Constants'].items() if 'Constants' in ini else ():
        persist = name.startswith('persist ')
        variable = name[8:] if persist else name
        require(re.fullmatch(r'\$[A-Za-z_][A-Za-z0-9_]*', variable) and variable not in defaults,
                'invalid/duplicate INI variable: ' + variable)
        defaults[variable] = number(value)
        if persist:
            persistent.add(variable)
    if script_version or any(s.startswith(('Parameter', 'Action', 'Event', 'Binding', 'UI',
                         'Dissolve', 'CharacterSurface', 'Rule', 'Transition', 'ClothProfile',
                         'Bone', 'Timeline', 'Audio', 'RigProfile', 'Variant',
                         'Stage', 'ActorSlot', 'ActorPrefab', 'ActorPool', 'Contact',
                         'Anchor', 'Collider', 'ChainDriver')) for s in ini.sections()):
        from .control_program import describe
        source = (root / 'mod.ini').read_text(encoding='utf-8-sig')
        program = describe(source, native_library)
        defaults.update(program['defaults'])
        speeds = {ini[s]['speed_variable'] for s in ini.sections() if s.startswith('Animation') and 'speed_variable' in ini[s]}
        for item in program['parameters']:
            if item['persist']:
                persistent.add(item['variable'])
            if item['variable'] not in speeds:
                controls[item['variable']] = dict(label=item['label'], minimum=item['min'], maximum=item['max'])
        for binding in program['bindings']:
            if not binding.get('sampled'):
                controls[binding['variable']] = dict(label=binding['id'], minimum=-1.7976931348623157e308, maximum=1.7976931348623157e308)
    for section in ini.sections():
        row = ini[section]
        if section.startswith(('Control', 'ShapeControl')):
            variable = row['variable']; low, high = number(row['min']), number(row['max'])
            require(variable in defaults and
                    low <= defaults[variable] <= high, 'INI control/default differs: ' + section)
            controls[variable] = dict(label=row['label'], minimum=low, maximum=high)
        elif section.startswith('Key'):
            _key_chord(row['key'])
            variables = [key for key in row if key.startswith('$')]
            require(len(variables) == 1 and variables[0] in defaults,
                    'INI key requires one declared state assignment: ' + section)
            variable = variables[0]; values = [number(v.strip()) for v in row[variable].split(',')]
            kind = row['type']; speed = number(row.get('speed', '1'))
            require(kind in ('cycle', 'press', 'hold') and speed > 0 and
                    (len(set(values)) == len(values) >= 2 and defaults[variable] in values
                     if kind == 'cycle' else len(values) == 1), 'INI key domain differs: ' + section)
            bindings.append(dict(id=section, variable=variable, type=kind, key=row['key'],
                                 speed=speed, label=row.get('label', ''), values=values))
    for binding in program['bindings'] if program else ():
        if binding.get('sampled'):
            require(binding['variable'] in controls,
                    'INI sampled channel requires a control range: ' + binding['id'])
    for section in ini.sections():
        row = ini[section]
        if section.startswith('MaterialTrack'):
            variable = row['variable']; material = row['material']; kind = row['kind']; component = int(row['component'])
            require(variable in controls and variable not in material_tracks and material in ini and
                    kind in ('FLOAT', 'COLOR', 'VECTOR') and 0 <= component < (1 if kind == 'FLOAT' else 4),
                    'INI material track differs: ' + section)
            material_tracks[variable] = dict(material=material, property=row['property'], kind=kind, component=component)
    for section in ini.sections():
        row = ini[section]
        if section.startswith('Part'):
            visible = row.get('visible', '1')
            visible_variables = set(re.findall(r'\$[A-Za-z_][A-Za-z0-9_]*', visible))
            require(visible_variables <= defaults.keys(), 'INI visibility variable is unresolved: ' + section)
            parts[section] = dict(mesh=row.get('mesh', ''), material=row.get('material', ''),
                                  slot=int(row.get('material_slot', '0')),
                                  visible=visible, shapes={}, source_shapes={})
            for key, variable in row.items():
                if key.startswith('shape.'):
                    require(key[6:] and variable in controls, 'INI shape control is unresolved: ' + section)
                    parts[section]['shapes'][key[6:]] = variable
                elif key.startswith('source_shape.'):
                    require(key[13:] and variable in controls, 'INI source shape control is unresolved: ' + section)
                    parts[section]['source_shapes'][key[13:]] = variable
        elif section.startswith('Animation'):
            identity = _identifier(section[len('Animation'):])
            source=row.get('samples')
            sample_data=None
            if source:
                require(source in ini and ini[source].get('type') == 'animation-samples', 'animation sample resource is unresolved')
                sample_data = file(ini[source]['path']).read_bytes()
                resource_bindings, _ = _animation_bindings(sample_data)
                scalar_raw,bone_raw=decode_animation_samples(sample_data, native_library, _as_numpy=True)
            else:scalar_raw,bone_raw,resource_bindings=[],[],{}
            scalar = scalar_raw
            bone = bone_raw
            outputs=[]
            indices={int(k.split('.')[1]) for k in row if k.startswith('native.')}
            require(indices==set(range(len(indices))), 'native Animation indices differ')
            for i in range(len(indices)):
                prefix='native.'+str(i)+'.';h=row[prefix+'hierarchy'];r=row[prefix+'resource'];a=row[prefix+'asset']
                require(h in hierarchies and r in ini and ini[r].get('type')=='animation-clip' and _logical_source_path(a), 'native Animation output unresolved')
                file(ini[r]['path']);outputs.append(dict(hierarchy=h,resource=r,asset=a))
            camera_keys = {k for k in row if k.startswith('camera.')}
            is_camera_curve = boolean(row['camera.curve']) if 'camera.curve' in row else False
            require(scalar or bone or outputs or is_camera_curve,'Animation has no outputs')
            duration, speed = number(row['duration']), number(row['speed'])
            variable = row['speed_variable']
            require(duration > 0 and speed > 0 and variable not in controls and variable in persistent and
                    defaults[variable] == speed, 'INI animation timing/control differs')
            if row.get('key'):
                _key_chord(row['key'])
            camera_data = None
            camera_scalar_indices = set()
            camera_bone_indices = set()
            if camera_keys:
                require(script_version_int >= 3, 'Camera animation requires script_version=3')
                allowed_cam = {'camera.transform', 'camera.fov', 'camera.near', 'camera.space',
                               'camera.height_ref', 'camera.height_scale_mode', 'camera.cuts', 'camera.curve'}
                require(camera_keys <= allowed_cam, 'INI camera fields invalid: ' + section)
                cam_space = row.get('camera.space', 'stage')
                cam_height_ref = number(row['camera.height_ref']) if 'camera.height_ref' in row else 0.0
                cam_height_scale_mode = row.get('camera.height_scale_mode', 'uniform')
                require((cam_space in ('stage', 'actor') or (cam_space.startswith('ActorSlot') and len(cam_space) > 9)) and
                        (('camera.height_ref' not in row) or (0.0 < cam_height_ref < 10.0)) and
                        (cam_height_scale_mode in ('uniform', 'y_only')),
                        'INI camera space, height_ref, or height_scale_mode invalid: ' + section)
                if is_camera_curve:
                    require(sample_data is not None and 'camera.transform' not in row and
                            'camera.fov' not in row and 'camera.near' not in row,
                            'INI camera.curve=1 uses native VMD curve payload without sampled channels: ' + section)
                    curve = decode_camera_curve_samples(sample_data)
                    camera_data = dict(curve=curve, space=cam_space, height_ref=cam_height_ref,
                                       height_scale_mode=cam_height_scale_mode, cuts=[])
                else:
                    require('camera.transform' in row and 'camera.fov' in row,
                            'INI camera fields invalid or incomplete: ' + section)
                    cam_tr = int(row['camera.transform'])
                    cam_fov = int(row['camera.fov'])
                    cam_near = int(row['camera.near']) if 'camera.near' in row else None
                    require(0 <= cam_tr < len(bone) and 0 <= cam_fov < len(scalar) and
                            (cam_near is None or (0 <= cam_near < len(scalar) and cam_near != cam_fov)),
                            'INI camera channel index out of range: ' + section)
                    camera_bone_indices.add(cam_tr)
                    camera_scalar_indices.add(cam_fov)
                    if cam_near is not None:
                        camera_scalar_indices.add(cam_near)
                    cam_cuts = []
                    if row.get('camera.cuts'):
                        for token in row['camera.cuts'].split(','):
                            token = token.strip()
                            require(token.isdecimal(), 'INI camera.cuts invalid: ' + section)
                            cam_cuts.append(int(token))
                    tr_vals = bone[cam_tr]
                    fov_vals = scalar[cam_fov]
                    near_vals = scalar[cam_near] if cam_near is not None else None
                    if hasattr(tr_vals, 'ndim'):
                        import numpy as _np
                        q2 = _np.sum(tr_vals[:, 3:7].astype(_np.float64) ** 2, axis=1)
                        require(bool(_np.all(_np.abs(q2 - 1.0) <= 0.001)),
                                'INI camera transform rotation differs: ' + section)
                        require(bool(_np.all((fov_vals >= 1.0) & (fov_vals <= 179.0))),
                                'INI camera FOV outside [1, 179]: ' + section)
                        if near_vals is not None:
                            require(bool(_np.all(near_vals > 0.0)), 'INI camera near clip must be positive: ' + section)
                        tr_list = tr_vals.tolist()
                        fov_list = fov_vals.tolist()
                        near_list = near_vals.tolist() if near_vals is not None else None
                    else:
                        require(all(abs(sum(v * v for v in s[3:7]) - 1) <= .001 for s in tr_vals),
                                'INI camera transform rotation differs: ' + section)
                        require(all(1.0 <= v <= 179.0 for v in fov_vals), 'INI camera FOV outside [1, 179]: ' + section)
                        if near_vals is not None:
                            require(all(v > 0.0 for v in near_vals), 'INI camera near clip must be positive: ' + section)
                        tr_list, fov_list, near_list = tr_vals, fov_vals, near_vals
                    for idx, cut in enumerate(cam_cuts):
                        require(0 <= cut < len(tr_list) - 1 and (idx == 0 or cut > cam_cuts[idx - 1]),
                                'INI camera cut frame invalid: ' + section)
                    camera_data = dict(transforms=tr_list, fovs=fov_list, nears=near_list,
                                       space=cam_space, height_ref=cam_height_ref,
                                       height_scale_mode=cam_height_scale_mode, cuts=cam_cuts)
            face_indices = {int(k.split('.')[1]) for k in row if k.startswith('face.')}
            require(not (face_indices & camera_scalar_indices) and
                    len(face_indices) <= 128 and face_indices <= set(range(len(scalar))) and
                    {k for k in row if k.startswith('face.')} ==
                    {'face.' + str(i) + '.' + f for i in face_indices for f in ('skeleton','control')},
                    'INI facial channel indices differ')
            faces = []
            seen_faces = set()
            for i in sorted(face_indices):
                prefix='face.'+str(i)+'.'
                skeleton, control = row[prefix+'skeleton'],row[prefix+'control']
                vals = scalar[i]
                if hasattr(vals, 'ndim'):
                    import numpy as _np
                    ok_face = bool(_np.all((vals >= 0.0) & (vals <= 1.0)))
                    vals_list = vals.tolist()
                else:
                    ok_face = all(0 <= v <= 1 for v in vals)
                    vals_list = vals
                require('Skeleton'+skeleton in ini and _face_control(control) and
                        (skeleton, control) not in seen_faces and ok_face,
                        'INI facial channel target or weight differs')
                seen_faces.add((skeleton, control))
                faces.append(dict(skeleton=skeleton, control=control, samples=vals_list))
            other_indices = set(range(len(scalar))) - face_indices - camera_scalar_indices
            tracks_raw = {row['track.' + str(i)]: scalar[i] for i in sorted(other_indices)}
            require({k for k in row if k.startswith('track.')} ==
                    {'track.' + str(i) for i in other_indices}, 'INI animation scalar index is absent')
            require(len(tracks_raw) == len(other_indices) and set(tracks_raw) <= controls.keys(), 'INI animation track binding differs')
            tracks = {}
            for name, values in tracks_raw.items():
                control = controls[name]
                lo_c, hi_c = control['minimum'] - 1e-6, control['maximum'] + 1e-6
                if hasattr(values, 'ndim'):
                    import numpy as _np
                    require(bool(_np.all((values >= lo_c) & (values <= hi_c))),
                            'INI animation exceeds channel range')
                    tracks[name] = values.tolist()
                else:
                    require(all(lo_c <= v <= hi_c for v in values),
                            'INI animation exceeds channel range')
                    tracks[name] = values
            bones = []
            bone_targets = set()
            transforms = []
            bone_indices = {int(k.split('.')[1]) for k in row if k.startswith('bone.')} | set(resource_bindings)
            transform_indices = {int(k.split('.')[1]) for k in row if k.startswith('transform.')}
            require(not (bone_indices & transform_indices) and
                    not (bone_indices & camera_bone_indices) and
                    not (transform_indices & camera_bone_indices) and
                    bone_indices | transform_indices | camera_bone_indices == set(range(len(bone))),
                    'INI animation transform channel indices differ')
            require({k for k in row if k.startswith('bone.')} ==
                    {'bone.' + str(i) + '.' + field for i in bone_indices - set(resource_bindings) for field in ('skeleton', 'path')},
                    'INI animation bone binding fields differ')
            require({k for k in row if k.startswith('transform.')} ==
                    {'transform.' + str(i) + '.' + field for i in transform_indices for field in ('hierarchy', 'path')},
                    'INI animation Transform binding fields differ')
            for i, values in enumerate(bone):
                if i in camera_bone_indices:
                    continue
                if i in bone_indices:
                    prefix = 'bone.' + str(i) + '.'
                    if i in resource_bindings:
                        require(prefix + 'skeleton' not in row and prefix + 'path' not in row,
                                'animation bone binding declared twice')
                        skeleton, path, node = resource_bindings[i]
                        skeleton_section = 'Skeleton' + skeleton
                        require(skeleton_section in ini, 'animation Skeleton is unresolved: ' + skeleton)
                        if skeleton not in skeleton_paths:
                            skeleton_paths[skeleton] = list(_decode_author_skeleton(read_skeleton_resource(
                                root, ini[skeleton_section]['path'], skeleton_section), skeleton_section))
                        paths = skeleton_paths[skeleton]
                        require(node < len(paths) and paths[node] == path,
                                'animation Skeleton node identity differs: ' + skeleton + '/' + path)
                    else:
                        skeleton, path = row[prefix + 'skeleton'], row[prefix + 'path']
                    require('Skeleton' + skeleton in ini and _valid_bone_path(path) and
                            (skeleton, path) not in bone_targets, 'INI bone track Skeleton/path is unresolved or duplicated')
                    bone_targets.add((skeleton, path))
                    if hasattr(values, 'ndim'):
                        import numpy as _np
                        q2 = _np.sum(values[:, 3:7].astype(_np.float64) ** 2, axis=1)
                        require(bool(_np.all(_np.abs(q2 - 1.0) <= 0.001) and _np.all(values[:, 7:] > 0.0)),
                                'INI bone sample transform differs')
                        bones.append(dict(skeleton=skeleton, path=path, samples=values.tolist()))
                    else:
                        require(all(abs(sum(v*v for v in sample[3:7])-1) <= .001 and
                                    all(v > 0 for v in sample[7:]) for sample in values), 'INI bone sample transform differs')
                        bones.append(dict(skeleton=skeleton, path=path, samples=values))
                else:
                    prefix = 'transform.' + str(i) + '.'
                    hierarchy, path = row[prefix + 'hierarchy'], row[prefix + 'path']
                    graph = hierarchies.get(hierarchy)
                    require(graph and path in {node['path'] for node in graph['nodes']} and
                            (hierarchy, path) not in bone_targets,
                            'INI author Transform hierarchy/path is unresolved or duplicated')
                    bone_targets.add((hierarchy, path))
                    if hasattr(values, 'ndim'):
                        import numpy as _np
                        q2 = _np.sum(values[:, 3:7].astype(_np.float64) ** 2, axis=1)
                        require(bool(_np.all(_np.abs(q2 - 1.0) <= 0.001) and _np.all(values[:, 7:] > 0.0)),
                                'INI author Transform sample differs')
                        transforms.append(dict(hierarchy=hierarchy, path=path, samples=values.tolist()))
                    else:
                        require(all(abs(sum(v*v for v in sample[3:7])-1) <= .001 and
                                    all(v > 0 for v in sample[7:]) for sample in values), 'INI author Transform sample differs')
                        transforms.append(dict(hierarchy=hierarchy, path=path, samples=values))
            counts = {len(v) for v in scalar + bone}
            require(len(counts)<=1 and bool(scalar or bone or outputs or is_camera_curve), 'animation channels do not share a timeline')
            require(not ({o['hierarchy'] for o in outputs} &
                         {track['hierarchy'] for track in transforms}),
                    'Animation hierarchy cannot mix native Clip and sampled Transform outputs')
            sample_count = next(iter(counts)) if counts else 2
            sample_rate = int(row.get('sample_rate', max(1, round((sample_count - 1) / duration))))
            require(sample_rate > 0, 'INI animation sample rate differs')
            clock = row.get('clock', 'eff')
            require(clock in ('eff', 'game', 'clip') and
                    (clock != 'game' or not outputs and not transforms),
                    'game rig Animation clock or native output differs: ' + identity)
            animations[identity] = dict(id=identity, label=row.get('label', section),
                duration=duration, speed=speed, speedVariable=variable, loop=boolean(row['loop']),
                autoplay=boolean(row['autoplay']), key=row.get('key', ''), sampleRate=sample_rate,
                tracks=tracks, boneTracks=bones, transformTracks=transforms,
                nativeOutputs=outputs)
            if faces:
                animations[identity]['faceTracks'] = faces
            pb_keys = {k for k in row if k.startswith('parent_bone.')}
            if pb_keys:
                require(script_version_int >= 3, 'Animation parent_bone requires script_version=3: ' + section)
                pb_indices = {int(k.split('.', 1)[1]) for k in pb_keys}
                require(pb_indices == set(range(len(pb_indices))), 'INI animation parent_bone indices differ: ' + section)
                parent_bones = []
                for i in range(len(pb_indices)):
                    raw_pb = row['parent_bone.' + str(i)]
                    require(':' in raw_pb, 'INI animation parent_bone value invalid: ' + raw_pb)
                    t_str, b_name = raw_pb.split(':', 1)
                    pb_t = number(t_str)
                    b_name = b_name.strip()
                    require(0.0 <= pb_t <= duration + 1e-3 and len(b_name) <= 256 and
                            (not parent_bones or pb_t > parent_bones[-1][0] + 1e-6),
                            'INI animation parent_bone schedule invalid: ' + raw_pb)
                    parent_bones.append((pb_t, b_name))
                animations[identity]['parentBones'] = parent_bones
            if camera_data is not None:
                animations[identity]['camera'] = camera_data
            if clock != 'eff':
                animations[identity]['clock'] = clock
        elif section.startswith('Audio'):
            require(script_version_int >= 3 and len(section) > 5,
                    'Audio requires script_version=3 and a named section: ' + section)
            allowed_audio = {'resource', 'duration', 'label', 'volume', 'offset', 'loop', 'autoplay', 'mute_game_bgm', 'key'}
            require(set(row) <= allowed_audio and 'resource' in row and 'duration' in row,
                    'INI Audio fields invalid or incomplete: ' + section)
            res = row['resource']
            require(res in ini and ini[res].get('type') == 'audio', 'INI Audio resource unresolved: ' + res)
            audio_file = file(ini[res]['path'])
            require(0 < audio_file.stat().st_size <= 256 * 1024 * 1024, 'INI Audio file empty or exceeds 256 MiB: ' + section)
            duration = number(row['duration'])
            volume = number(row.get('volume', '1'))
            offset = number(row.get('offset', '0'))
            require(duration > 0.0 and 0.0 <= volume <= 2.0 and abs(offset) <= 3600.0, 'INI Audio timing/volume invalid: ' + section)
            if row.get('key'):
                _key_chord(row['key'])
            audio_tracks[section] = dict(
                id=section, resource=res, path=ini[res]['path'],
                label=row.get('label', section), duration=duration, volume=volume, offset=offset,
                loop=boolean(row.get('loop', '0')), autoplay=boolean(row.get('autoplay', '0')),
                mute_game_bgm=boolean(row.get('mute_game_bgm', '0')), key=row.get('key', ''))
        elif section.startswith('EffectAttachment') and not row.get('path'):
            variable = row['variable']
            require(variable in controls and controls[variable]['minimum'] == 0 and
                    controls[variable]['maximum'] == 1 and defaults[variable] in (0, 1), 'INI effect control differs')
            mode = row['mode']
            require(mode in ('attach_mesh', 'replace_game_prefab') and
                    _logical_source_path(row['target.prefab']) and row['target.prefab'].endswith('.prefab'),
                    'INI effect mode/Prefab differs')
            if mode == 'attach_mesh':
                require(_logical_source_path(row['target.path']) and row['target.asset'] and
                        (not row.get('part') or row['part'] in ini), 'INI effect mesh target differs')
            else:
                require(not any(row.get(k) for k in ('part', 'bone', 'target_bones', 'target.path', 'target.asset', 'renderer')),
                        'INI game effect replacement cannot declare a Mesh mount')
            bundles = [s.strip() for s in row['bundles'].split(',')]
            require(len(set(bundles)) == len(bundles) and 0 <= int(row['root']) < len(bundles) and
                    int(row['particles']) >= 0 and row['root_name'] and _logical_source_path(row['prefab']),
                    'INI effect native declaration differs')
            visit = set(); active = set()
            def walk(resource):
                require(resource in ini and ini[resource].get('type') == 'effect' and resource not in active,
                        'INI effect Bundle resource/dependency differs')
                if resource in visit:
                    return
                active.add(resource)
                for dep in ini[resource].get('dependencies', '').split(','):
                    if dep:
                        require(dep.strip() in bundles and dep.strip() != resource, 'INI effect dependency is unresolved')
                        walk(dep.strip())
                active.remove(resource); visit.add(resource)
            for resource in bundles:
                walk(resource)
            for prefix in ('game.', 'author.'):
                indices = {int(k.split('.')[1]) for k in row if k.startswith(prefix)}
                require(indices == set(range(len(indices))), 'effect resource binding indices differ')
                for i in sorted(indices):
                    key = prefix + str(i) + '.'
                    if prefix == 'author.':
                        target, kind = row[key+'resource'], row[key+'type']
                        require(target in ini and kind in ('Material', 'Mesh', 'Texture2D') and
                                target.startswith({'Material':'Material','Mesh':'Mesh','Texture2D':'Texture'}[kind]),
                                'effect author resource/type is unresolved')
                    else:
                        require(_logical_source_path(row[key+'path']) and row[key+'type'],
                                'effect game resource identity is invalid')
                    sites = {int(k[len(key+'patch.'):].split('.')[0]) for k in row if k.startswith(key+'patch.')}
                    require(sites == set(range(len(sites))), 'effect relocation indices differ')
                    if row.get(key+'relocation_cab'):
                        require(sites, 'effect relocation sites absent')
                    for j in sites:
                        at = key+'patch.'+str(j)+'.'
                        bundle, offset, kind = (int(row[at+field]) for field in ('bundle','offset','kind'))
                        require(0<=bundle<len(bundles) and offset>=0 and kind in (0,1), 'effect relocation target differs')
                        metadata = read_effect_metadata(root, ini[bundles[bundle]]['path'])
                        require(offset+(8 if kind else 36)<=metadata['bytes'], 'effect relocation exceeds native bundle')
            transform = {}
            for key, default, size in (('position', '0,0,0', 3), ('rotation', '0,0,0,1', 4), ('scale', '1,1,1', 3)):
                values = [number(v.strip()) for v in row.get(key, default).split(',')]
                require(len(values) == size, 'INI effect transform dimension differs')
                transform[key] = values
            require(abs(sum(v*v for v in transform['rotation'])-1) < 1e-3, 'INI effect quaternion differs')
            if row.get('hierarchy'):
                require(mode=='attach_mesh' and row['hierarchy'] in hierarchies and row.get('node') in {n['path'] for n in hierarchies[row['hierarchy']]['nodes']},'effect author hierarchy/node unresolved')
            lod_indices={int(k.split('.')[1]) for k in row if k.startswith('lod.')}
            require(lod_indices==set(range(1,len(lod_indices)+1)), 'effect LOD indices differ')
            require(row.get('lod_coverage','all') in ('all','source') and
                    (row.get('lod_coverage','all')=='all' or not lod_indices), 'effect LOD coverage differs')
            seen_renderers={row.get('renderer','')}
            for i in sorted(lod_indices):
                prefix='lod.'+str(i)+'.'; renderer=row[prefix+'renderer']
                require(mode=='attach_mesh' and renderer and renderer not in seen_renderers and
                        not renderer.startswith('/') and '\\' not in renderer and '..' not in renderer and
                        _logical_source_path(row[prefix+'path']) and row[prefix+'asset'], 'effect LOD target differs')
                seen_renderers.add(renderer)
            anchor_indices={int(k.split('.')[1]) for k in row if k.startswith('lod_anchor.')}
            require(not lod_indices or row.get('bone') or 'lod_anchor' in row,
                    'static effect LOD targets require a stable LOD anchor')
            if anchor_indices or 'lod_anchor' in row:
                parent='' if row['lod_anchor']=='.' else row['lod_anchor']
                require(mode=='attach_mesh' and not row.get('bone') and
                        anchor_indices==set(range(len(anchor_indices))) and 0<len(anchor_indices)<=64 and
                        '\\' not in parent and not parent.startswith('/') and '..' not in parent and
                        all(not parent or r.startswith(parent+'/') for r in seen_renderers), 'effect LOD anchor path differs')
                for i in sorted(anchor_indices):
                    for field,size in (('position',3),('rotation',4),('scale',3)):
                        data=[float(v) for v in row['lod_anchor.'+str(i)+'.'+field].split(',')]
                        require(len(data)==size and all(math.isfinite(v) for v in data), 'effect LOD anchor transform differs')
                        if field=='rotation':require(abs(sum(v*v for v in data)-1)<1e-3, 'effect LOD anchor quaternion differs')
                        if field=='scale':require(all(v!=0 for v in data), 'effect LOD anchor scale differs')
            effects[section[len('EffectAttachment'):]] = dict(row, **transform)
    if program:
        for binding in program['bindings']:
            if binding['target'].startswith('material.'):
                material = binding['material']
                require(material in ini and material.startswith('Material') and
                        not material.startswith(('MaterialTrack', 'MaterialAnimation')) and binding['property'],
                        'INI material binding unresolved')
                kind, channels = {
                    'material.float': ('FLOAT', ''),
                    'material.color': ('COLOR', 'rgba'),
                    'material.vector': ('VECTOR', 'xyzw'),
                }[binding['target']]
                component = channels.index(binding['channel']) if channels else 0
                part = binding['part']
                sampled = bool(binding.get('sampled'))
                driver = binding['variable']
                if sampled and driver in material_tracks:
                    driver = '$binding_' + binding['id']
                sample_variable = binding['variable'] if sampled else ''
                require(driver not in material_tracks and
                        not any(t['material'] == material and t['property'] == binding['property'] and
                                (not t.get('part') or not part or t['part'] == part) and
                                (t['kind'] != kind or t['component'] == component)
                                for t in material_tracks.values()), 'duplicate or incompatible material channel driver')
                track_entry = dict(material=material, property=binding['property'],
                                   kind=kind, component=component, part=part)
                if sample_variable:
                    track_entry['sample_variable'] = sample_variable
                material_tracks[driver] = track_entry
            else:
                require(binding['part'] in parts, 'INI binding Part unresolved')
                if binding['target'] == 'shape.weight':
                    require(binding['channel'] and binding['channel'] not in parts[binding['part']]['shapes'], 'duplicate/empty shape binding')
                    parts[binding['part']]['shapes'][binding['channel']] = binding['variable']
    shape_variables = {variable for part in parts.values() for group in ('shapes', 'source_shapes')
                       for variable in part[group].values()}
    sampled_variables = set()
    material_variables = {t.get('sample_variable') or key for key, t in material_tracks.items()}
    for clip in animations.values():
        sampled_variables.update(clip['tracks'])
        if clip.get('clock') in ('game', 'clip'):
            for variable in clip['tracks']:
                require(variable in shape_variables or clip['clock'] == 'clip' and variable in material_variables,
                        'game rig Animation scalar must bind to a Part shape or a clip-clock material: ' + variable)
    program_bindings = [b for b in program['bindings'] if not b.get('sampled')] if program else []
    for binding in program['bindings'] if program else ():
        if binding.get('sampled'):
            require(binding['variable'] in sampled_variables, binding['id'] + ': no Animation samples ' + binding['variable'])
    speeds = [clip['speedVariable'] for clip in animations.values()]
    require(len(set(speeds)) == len(speeds), 'INI animation speed variables alias another group')
    return dict(defaults=defaults, persistent=persistent, controls=controls, bindings=bindings,
                parts=parts, animations=animations, audio=audio_tracks, material_tracks=material_tracks, effects=effects,hierarchies=hierarchies,
                program_source=program['source'] if program else {},
                material_sample_rules={b['id']: b['variable'] for b in program['bindings'] if b.get('sampled')}
                if program else {},
                script_version=int(script_version or '0'),
                program_parameters=[p['variable'] for p in program['parameters']] if program else [],
                program_bindings=[b['variable'] for b in program_bindings],
                program_rule_bindings=[b for b in program_bindings if b['id'].startswith('Rule')])


def validate_author_hierarchy(graph):
    require(identifier(graph['id']) == graph['id'] and 0 < len(graph['nodes']) <= 1024,
            'invalid author hierarchy identity or size')
    paths = set()
    for node in graph['nodes']:
        path = node['path']
        require(path and not any(c in path for c in '\\:\0') and
                all(p not in ('', '.', '..') for p in path.split('/')) and path not in paths and
                ('/' not in path or path.rsplit('/', 1)[0] in paths), 'invalid author hierarchy path/order')
        paths.add(path)
        for field, size in (('position', 3), ('rotation', 4), ('scale', 3)):
            require(len(node[field]) == size and all(math.isfinite(v) for v in node[field]),
                    'invalid author hierarchy transform')
        require(abs(sum(v*v for v in node['rotation'])-1) < .001,
                'invalid author hierarchy quaternion')


def read_hierarchies(ini):
    result = {}
    for section in ini.sections():
        if not section.startswith('Hierarchy'): continue
        row = ini[section]; nodes = []
        fields = {int(k.split('.')[1]) for k in row if k.startswith('node.')}
        require(fields == set(range(len(fields))), 'author hierarchy node indices differ')
        for i in range(len(fields)):
            prefix = 'node.' + str(i) + '.'
            node = dict(path=row[prefix+'path'], label=row.get(prefix+'label', row[prefix+'path']))
            for field, fallback in (('position', '0,0,0'), ('rotation', '0,0,0,1'), ('scale', '1,1,1')):
                node[field] = list(map(float, row.get(prefix+field, fallback).split(',')))
            nodes.append(node)
        graph = dict(id=section[9:], nodes=nodes)
        validate_author_hierarchy(graph); result[graph['id']] = graph
    return result


def material_rule(material, target, prop, channel, variable):
    field = 'target.' + target.removeprefix('material.') + '.' + prop
    if channel:
        field += '.' + channel
    return dict(target=material, do=field + ' = ' + variable)


def _write_controls_ini(root, ini, state, effect_resources, effect_ids=None, animation_library=None,
                        declared_samples=()):
    # UUIDs stay author provenance. Public switches use the same readable
    # relationship name as the attachment rather than the internal scene ID.
    aliases = {effect['variable']: '$fx_' + (effect_ids or {}).get(effect['controlIdentity'], effect['controlIdentity'])
               for identity, effect in state['effects'].items()}
    if any(key != value for key, value in aliases.items()):
        import copy
        state = copy.deepcopy(state)
        for field in ('defaults', 'controls'):
            state[field] = {aliases.get(k, k): v for k, v in state[field].items()}
        state['persistent'] = {aliases.get(k, k) for k in state['persistent']}
        state['bindings'] = [tuple(aliases.get(v, v) if i == 1 else v
                                   for i, v in enumerate(row)) for row in state['bindings']]
        for effect in state['effects'].values():
            effect['variable'] = aliases.get(effect['variable'], effect['variable'])
    ini['Constants'] = {('persist ' if key in state['persistent'] else '') + key: _number(value)
                        for key, value in sorted(state['defaults'].items())}
    for index, (variable, (label, low, high)) in enumerate(sorted(state['controls'].items()), 1):
        ini['Control' + str(index)] = dict(variable=variable, label=label or variable,
                                               min=_number(low), max=_number(high))
    for identity, variable, kind, vk, modifiers, speed, label, values in state['bindings']:
        require(identity.startswith('Key') and identity not in ini,
                'INI key binding ID collides: ' + identity)
        ini[identity] = {'key': _chord_text(vk, modifiers), 'type': kind,
                         variable: ','.join(_number(v) for v in values)}
        if label:
            ini[identity]['label'] = label
        if speed != 1:
            ini[identity]['speed'] = _number(speed)
    for index, (variable, track) in enumerate(sorted(state['material_tracks'].items()), 1):
        if variable in declared_samples:
            continue
        if ini.getint('Mod', 'script_version', fallback=0) >= 2:
            kind = track['kind']
            channels = {'FLOAT': '', 'COLOR': 'rgba', 'VECTOR': 'xyzw'}[kind]
            channel = channels[track['component']] if channels else ''
            section = 'RuleMaterialSample_' + variable[1:]
            row = material_rule(track['material'], kind.lower(), track['property'], channel, variable)
            ini[section] = dict(target=row['target'], when=f'animation.sampled({variable})', do=row['do'])
        else:
            ini['MaterialTrack' + str(index)] = {
                'variable': variable, 'material': track['material'], 'property': track['property'],
                'kind': track['kind'], 'component': str(track['component'])}
    paths = named_resource_paths([(identity, clip['label'] or identity)
                                 for identity, clip in state['animations'].items()],
                                'animations', '.effanim')
    hierarchy_labels={e['authorHierarchy']['id']:e['authorHierarchy']['nodes'][0]['label']
                      for e in state['effects'].values() if e.get('authorHierarchy')}
    native_paths=named_resource_paths([
        ('ResourceNativeAnimation_'+_identifier(identity)+'_'+_identifier(output['hierarchy']),
         (clip['label'] or identity)+'_'+hierarchy_labels[output['hierarchy']])
        for identity,clip in state['animations'].items() for output in clip.get('nativeOutputs',())],
        'animations','.ab')
    skeleton_nodes = {}
    for identity, clip in sorted(state['animations'].items()):
        faces = clip.get('faceTracks', ())
        cam = clip.get('camera')
        values = dict(label=clip['label'] or identity, duration=_number(clip['duration']),
                      speed_variable=clip['speedVariable'], speed=_number(clip['speed']),
                      loop=str(int(clip['loop'])), autoplay=str(int(clip['autoplay'])),
                      sample_rate=str(int(clip.get('sampleRate') or max(
                          1, round((clip['sampleCount'] - 1) / clip['duration'])))))
        if clip['key']:
            values['key'] = clip['key']
        if clip.get('clock') in ('game', 'clip'):
            values['clock'] = clip['clock']
        for pb_idx, (pb_t, pb_name) in enumerate(clip.get('parentBones', ())):
            values['parent_bone.' + str(pb_idx)] = _number(pb_t) + ':' + str(pb_name)
        if clip.get('preencodedAcl') is not None:
            for index, track in enumerate(faces):
                prefix = 'face.' + str(index) + '.'
                values[prefix + 'skeleton'] = track['skeleton']
                values[prefix + 'control'] = track['control']
            relative = paths[identity]
            sample_id = 'ResourceSamples_' + _identifier(identity)
            path = Path(root) / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            sample_bytes = clip['preencodedAcl']
        elif cam and cam.get('curve') is not None:
            curve = cam['curve']
            writer = _ControlWriter()
            writer.string('EFF_CAMERA_VMD_CURVES/1')
            writer.data.extend(struct.pack('<4d', float(curve['fps']), float(curve['scale']),
                                           float(curve['start_frame']), float(curve['end_frame'])))
            keys = curve['keys']
            writer.integer(len(keys))
            for k in keys:
                tx, ty, tz = k['target']
                rx, ry, rz = k['rot']
                bz = bytes(k['bezier'])
                require(len(bz) == 24, 'camera curve bezier must be 24 bytes')
                writer.data.extend(struct.pack('<9f24sB',
                    float(k['frame']), float(tx), float(ty), float(tz),
                    float(rx), float(ry), float(rz), float(k['distance']), float(k['fov']),
                    bz, int(k['flags']) & 0xFF))
            values['camera.curve'] = '1'
            values['camera.space'] = cam['space']
            if cam.get('height_ref', 0.0) > 0.0:
                values['camera.height_ref'] = _number(cam['height_ref'])
            if cam.get('height_scale_mode', 'uniform') != 'uniform':
                values['camera.height_scale_mode'] = cam['height_scale_mode']
            relative = paths[identity]
            sample_id = 'ResourceSamples_' + _identifier(identity)
            path = Path(root) / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            sample_bytes = writer.finish()
        else:
            try:
                import numpy as _np_pack
            except Exception:
                _np_pack = None
            def _pack_f64_1d(vals):
                n = len(vals)
                if _np_pack is not None:
                    arr = _np_pack.asarray(vals, dtype='<f8')
                    require(arr.shape == (n,), 'scalar sample stream shape differs')
                    return arr.tobytes()
                return struct.pack(f'<{n}d', *vals)
            def _pack_f64_10d(vals):
                n = len(vals)
                if _np_pack is not None:
                    if n == 0:
                        return b''
                    arr = _np_pack.asarray(vals, dtype='<f8')
                    require(arr.shape == (n, 10), 'transform sample stream shape differs')
                    return arr.tobytes()
                out = bytearray()
                pk = struct.Struct('<10d').pack
                for s in vals:
                    require(len(s) == 10, 'transform sample width differs')
                    out.extend(pk(*s))
                return bytes(out)
            writer = _ControlWriter()
            writer.string('EFF_ANIMATION_SAMPLES/1')
            cam_scalars = (1 + (1 if cam.get('nears') is not None else 0)) if cam else 0
            writer.integer(len(clip['tracks']) + len(faces) + cam_scalars)
            for index, (variable, samples) in enumerate(sorted(clip['tracks'].items())):
                values['track.' + str(index)] = variable
                writer.integer(len(samples))
                writer.data.extend(_pack_f64_1d(samples))
            for index, track in enumerate(faces, len(clip['tracks'])):
                prefix = 'face.' + str(index) + '.'
                values[prefix+'skeleton'] = track['skeleton']
                values[prefix+'control'] = track['control']
                writer.integer(len(track['samples']))
                writer.data.extend(_pack_f64_1d(track['samples']))
            if cam:
                fov_channel = len(clip['tracks']) + len(faces)
                values['camera.fov'] = str(fov_channel)
                writer.integer(len(cam['fovs']))
                writer.data.extend(_pack_f64_1d(cam['fovs']))
                if cam.get('nears') is not None:
                    near_channel = fov_channel + 1
                    values['camera.near'] = str(near_channel)
                    writer.integer(len(cam['nears']))
                    writer.data.extend(_pack_f64_1d(cam['nears']))
            writer.integer(len(clip['boneTracks']) + len(clip.get('transformTracks', ())) + (1 if cam else 0))
            for index, track in enumerate(clip['boneTracks']):
                writer.integer(len(track['samples']))
                writer.data.extend(_pack_f64_10d(track['samples']))
            transform_offset = len(clip['boneTracks'])
            for index, track in enumerate(clip.get('transformTracks', ())):
                channel = transform_offset + index
                values['transform.' + str(channel) + '.hierarchy'] = track['hierarchy']
                values['transform.' + str(channel) + '.path'] = track['path']
                writer.integer(len(track['samples']))
                writer.data.extend(_pack_f64_10d(track['samples']))
            if cam:
                cam_channel = transform_offset + len(clip.get('transformTracks', ()))
                values['camera.transform'] = str(cam_channel)
                values['camera.space'] = cam['space']
                if cam.get('height_ref', 0.0) > 0.0:
                    values['camera.height_ref'] = _number(cam['height_ref'])
                if cam.get('height_scale_mode', 'uniform') != 'uniform':
                    values['camera.height_scale_mode'] = cam['height_scale_mode']
                if cam.get('cuts'):
                    values['camera.cuts'] = ','.join(str(int(c)) for c in cam['cuts'])
                writer.integer(len(cam['transforms']))
                writer.data.extend(_pack_f64_10d(cam['transforms']))
            for index, output in enumerate(clip.get('nativeOutputs', ())):
                prefix='native.'+str(index)+'.'
                resource='ResourceNativeAnimation_'+_identifier(identity)+'_'+_identifier(output['hierarchy'])
                relative=native_paths[resource]
                target=Path(root)/relative;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(output['data'])
                ini[resource]={'type':'animation-clip','path':relative}
                values.update({prefix+'hierarchy':output['hierarchy'],prefix+'resource':resource,prefix+'asset':output['asset']})
            if not clip['tracks'] and not clip['boneTracks'] and not clip.get('transformTracks') and not faces and not cam:
                ini['Animation'+_identifier(identity)]=values
                continue
            relative = paths[identity]
            sample_id = 'ResourceSamples_' + _identifier(identity)
            path = Path(root) / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            sample_bytes = writer.finish()
            # Keep camera animations lossless (ACL's small shell_distance causes 5-16px telephoto jitter
            # and hard-cut segment bleed!).
            if animation_library and not cam:
                from . import animation_acl
                # Sampling is uniform over the exact INI duration. The requested
                # UI rate may have been rounded up to an integer number of intervals.
                rate = max(1.0, (clip['sampleCount'] - 1) / clip['duration'])
                sample_bytes = animation_acl.encode(sample_bytes, rate, animation_library)
        if clip['boneTracks']:
            bindings = _ControlWriter()
            bindings.integer(len(clip['boneTracks']))
            for index, track in enumerate(clip['boneTracks']):
                skeleton = track['skeleton']
                section = 'Skeleton' + skeleton
                require(section in ini, 'animation Skeleton is unresolved: ' + skeleton)
                if skeleton not in skeleton_nodes:
                    node_paths = _decode_author_skeleton(read_skeleton_resource(
                        Path(root), ini[section]['path'], section), section)
                    skeleton_nodes[skeleton] = {path: node for node, path in enumerate(node_paths)}
                require(track['path'] in skeleton_nodes[skeleton],
                        'animation bone is absent from Skeleton: ' + skeleton + '/' + track['path'])
                bindings.integer(index)
                bindings.integer(skeleton_nodes[skeleton][track['path']])
                bindings.string(skeleton)
                bindings.string(track['path'])
            metadata = bindings.finish()
            require(len(metadata) <= _ANIMATION_BINDING_LIMIT, 'animation binding metadata exceeds limit')
            sample_bytes = _ANIMATION_BINDING_MAGIC + struct.pack('<I', len(metadata)) + metadata + sample_bytes
        require(len(sample_bytes) <= 64*1024*1024,
                'Animation samples exceed 64 MiB; reduce the sample rate or frame range: ' + clip['label'])
        path.write_bytes(sample_bytes)
        ini[sample_id] = {'type': 'animation-samples', 'path': relative}
        values['samples'] = sample_id
        ini['Animation' + _identifier(identity)] = values
    audio_map = state.get('audio', {})
    if audio_map:
        used_audio = set()
        for section_id, entry in sorted(audio_map.items()):
            src = Path(entry['sourcePath'])
            ext = src.suffix.lower() or '.wav'
            stem = _resource_stem(entry['label'], section_id)
            candidate, suffix = stem, 2
            while ('audio/' + candidate + ext).casefold() in used_audio:
                candidate = f'{stem}_{suffix}'; suffix += 1
            relative = 'audio/' + candidate + ext
            used_audio.add(relative.casefold())
            dest = Path(root) / relative
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(src.read_bytes())
            res_id = 'Resource' + section_id
            ini[res_id] = {'type': 'audio', 'path': relative}
            values = dict(resource=res_id, label=entry['label'], duration=_number(entry['duration']),
                          volume=_number(entry['volume']), loop=str(int(entry['loop'])),
                          autoplay=str(int(entry['autoplay'])),
                          mute_game_bgm=str(int(entry['mute_game_bgm'])))
            if entry['offset'] != 0.0:
                values['offset'] = _number(entry['offset'])
            if entry['key']:
                values['key'] = entry['key']
            ini[section_id] = values
            bind_clip = entry.get('bind_clip', '')
            if bind_clip and bind_clip in state['animations']:
                tl_id = 'Timeline_' + _identifier(bind_clip)
                if tl_id not in ini:
                    tl_values = {'clips': f'{_identifier(bind_clip)},{section_id}',
                                 'loop': str(int(state['animations'][bind_clip]['loop']))}
                    if entry.get('master', True):
                        tl_values['master'] = section_id
                    ini[tl_id] = tl_values
    for identity, effect in sorted(state['effects'].items()):
        public_id = (effect_ids or {}).get(identity, _identifier(identity))
        section = ('ReplaceEffect' if not effect['targetPath'] else 'AttachEffect') + public_id
        values = ini[section]
        values.update(label=effect['label'] or identity, variable=effect['variable'],
                      autoplay=str(int(effect['autoplay'])))
        for key, value in (('target.prefab', effect['targetPrefab']), ('renderer', effect['rendererPath']),
                           ('target.path', effect['targetPath']), ('target.asset', effect['targetAsset']),
                           ('part', effect['part']), ('bone', effect['bone'])):
            if value:
                values[key] = value
        if not effect['targetPath']:
            values['target.path'] = values.pop('target.prefab')
        for key in ('position', 'rotation', 'scale'):
            values[key] = ','.join(_number(v) for v in effect[key])
        if effect['targetBones']:
            values['target_bones'] = ','.join(effect['targetBones'])
        values['lod_coverage'] = effect.get('lodCoverage', 'all')
        for i, target in enumerate(effect.get('lodTargets', []), 1):
            for field in ('renderer', 'path', 'asset'):
                values['lod.'+str(i)+'.'+field] = target[field]
            if target.get('bones'):
                values['lod.'+str(i)+'.bones'] = ','.join(target['bones'])
        anchor=effect.get('lodAnchor')
        if anchor:
            values['lod_anchor']=anchor['path'] or '.'
            for i,node in enumerate(anchor['nodes']):
                for field in ('position','rotation','scale'):
                    values['lod_anchor.'+str(i)+'.'+field]=','.join(_number(v) for v in node[field])
        graph=effect.get('authorHierarchy')
        if graph:
            section='Hierarchy'+graph['id'];declared={}
            for index,node in enumerate(graph['nodes']):
                prefix='node.'+str(index)+'.'
                declared[prefix+'path']=node['path'];declared[prefix+'label']=node['label']
                for field in ('position','rotation','scale'):declared[prefix+field]=','.join(_number(v) for v in node[field])
            require(section not in ini or dict(ini[section])==declared, 'shared author hierarchy differs')
            ini[section]=declared;values['hierarchy']=graph['id'];values['node']=effect['mountNode']
        native = effect['native']
        resource = effect_resources[native['bundles'][native['root']]['file']]
        values['effect'] = resource
        declared = ini[resource]
        declared['bundles'] = ','.join(effect_resources[b['file']] for b in native['bundles'])
        for index, resource in enumerate(native.get('gameResources', [])):
            for key in ('path', 'type', 'asset'):
                if resource[key]:declared['game.' + str(index) + '.' + key] = resource[key]
            if resource.get('sourcePrefab'):
                declared['game.' + str(index) + '.source_prefab'] = resource['sourcePrefab']
                if resource.get('sourceRoot'):
                    declared['game.' + str(index) + '.source_root'] = resource['sourceRoot']
        for index, resource in enumerate(native.get('authorResources', ())):
            for key in ('resource', 'type'):
                declared['author.' + str(index) + '.' + key] = resource[key]
        for bundle in native['bundles']:
            resource_id = effect_resources[bundle['file']]
            dependencies = ','.join(effect_resources[native['bundles'][i]['file']]
                                    for i in bundle['dependencies'])
            require(not ini[resource_id].get('dependencies') or
                    ini[resource_id]['dependencies'] == dependencies,
                    'shared Effect bundle dependencies differ')
            if dependencies:
                ini[resource_id]['dependencies'] = dependencies


def _shortcut_program_source(actions, state, effect_ids, occupied, script_version=0):
    clips = {group: _identifier(clip) for clip, group in state['animation_groups'].items()}
    effects = {identity: '$fx_' + effect_ids[row['controlIdentity']]
               for identity, row in state['effects'].items() if row['targetPath']}
    events = {}
    for key, trigger, verb, target, scope, *owner in actions:
        variable = owner[0] if owner else ''
        state_value = owner[1] if len(owner) > 1 else None
        label = owner[2] if len(owner) > 2 else ''
        require(trigger in ('press', 'release'), 'Invalid shortcut trigger: ' + trigger)
        if verb in ('play', 'pause', 'stop'):
            command = verb + ' ' + clips[target] if target in clips else None
        elif verb == 'cycle':
            material = '$material_' + target
            values = state['switch_values'].get(material)
            require(not values or values == list(range(len(values))),
                    'Material variants must be ordered from zero: ' + material)
            command = f'{material} = ({material} + 1) % {len(values)}' if values else None
        else:
            require(verb in ('show', 'hide'), 'Invalid shortcut operation: ' + verb)
            command = effects[target] + (' = 1' if verb == 'show' else ' = 0') if target in effects else None
        if command is not None and state_value is not None:
            require(state_value in state['switch_values'].get(variable, ()),
                    'Shortcut operation refers to an undeclared switch state: ' + variable)
            guard = 'event.new' if script_version and trigger == 'press' else variable
            command = f'if {guard} == {state_value}\n        {command}\n    endif'
        events.setdefault((_chord_text(*_key_chord(key)), trigger, variable, bool(owner), label), []).append((scope, command))

    sections = []
    index = 1
    for (key, trigger, variable, owned, label), rows in events.items():
        included = {scope for scope, command in rows if command is not None}
        if not included and not owned:
            continue
        require(not any((owned or scope in included) and command is None for scope, command in rows),
                f'按键 {key}（{trigger}）的操作目标未全部导出，请一并选择对应资源')
        while ('ActionShortcut' + str(index) in occupied or
               'EventShortcut' + str(index) in occupied or
               'RuleShortcut' + str(index) in occupied or
               'EventSwitch' + str(index) in occupied):
            index += 1
        action = 'ActionShortcut' + str(index)
        if variable and trigger == 'press':
            require(variable in state['defaults'], 'Switch operation requires its exported state: ' + variable)
            if script_version:
                rule = 'RuleShortcut_' + variable[1:]
                require(rule not in occupied, 'Shortcut Rule ID collides: ' + rule)
                occupied.add(rule)
                sections.append(f'[{rule}]\non=parameter.changed({variable})\ndo=\n' +
                                ''.join('    ' + command + '\n' for _, command in rows if command is not None))
                continue
            binding = f'[RuleShortcut{index}]\non=parameter.changed({variable})\ndo=call {action}'
        else:
            event = ('EventSwitch' if variable else 'EventShortcut') + str(index)
            binding = f'[{event}]\nkey={key}\ntrigger={trigger}\naction={action}'
        public = 'public=true\n' if owned and not variable and trigger == 'press' else ''
        require('\n' not in label and '\r' not in label, 'Invalid shortcut group label')
        label_line = f'label={label}\n' if label else ''
        sections.append(f'[{action}]\n{label_line}{public}code=\n' +
                        ''.join('    ' + command + '\n' for _, command in rows if command is not None) +
                        '\n' + binding + '\n')
        index += 1
    return '\n'.join(sections)


def write_format3_directory(root, mod_id, parts, materials, textures, rules,
                            switches, material_clips, effects, physics=(),
                            author_files=None, state_defaults=None,
                            persistent_states=None, key_bindings=None,
                            key_switch_enabled=True, target_bundles=None,
                            preserved_controls=None, preserved_bindings=None,
                            skeletons=(), bone_animations=(), mod_type="", texture_template=None,
                            control_program_source=None, extra_resources=None, animation_library=None,
                            shortcut_actions=(), script_version=0, existing_paths=None,
                            published_ids=None, reserved_ids=(), existing_effects=None,
                            part_mesh_ids=None, camera_animations=(), audio_tracks=()):
    """Write one final Format 3 author directory from typed Blender records."""
    import hashlib
    import os
    import re
    root = Path(root).resolve()
    require(root.is_dir(), "Format 3 output directory must exist")
    part_ids = [_part_id(part['partId']) for part in parts]
    require(len(set(part_ids)) == len(part_ids),
            'Duplicate Part identity; duplicated imported objects need distinct Part IDs')
    mod_id = _identifier(mod_id)
    author_files = dict(author_files or {})
    target_bundles = dict(target_bundles or {})
    extra_resources = extra_resources or {}
    existing_paths = existing_paths or {}
    reserved = {path for paths in existing_paths.values() for path in paths.values()}
    materials = dict(materials)
    for identity, row in extra_resources.get('materials', {}).items():
        require(identity not in materials, 'duplicate public Material: ' + identity)
        materials[identity] = row
    textures = list(textures) + list(extra_resources.get('textures', ()))
    ini = configparser.ConfigParser(interpolation=None, delimiters=("=",), strict=True)
    ini.optionxform = str
    ini["Mod"] = {"format": "3", "id": mod_id, "controls": "ini", "assembly_version": "1",
                   "key_switch_enabled": "1" if key_switch_enabled else "0"}
    if (camera_animations or audio_tracks) and script_version < 3:
        script_version = 3
    if script_version:
        from .control_program import script_version as supported_script_version
        require(script_version in (1, 2, 3) and supported_script_version(animation_library) >= script_version,
                f'INI v{script_version} requires the current EFF shared author tools')
        ini['Mod']['script_version'] = str(script_version)
    require(mod_type in ("", "effect", "logic"), "Format 3 Mod type is invalid")
    if mod_type:
        ini["Mod"]["type"] = mod_type
    ini["Constants"] = {}
    texture_ids = {}
    texture_paths = named_resource_paths(
        [(texture["id"], texture.get("pixelLabel", texture["id"]))
         for texture in textures], "textures", ".dds",
        existing=existing_paths.get('textures'), reserved=reserved)
    for texture in textures:
        identity = _identifier(texture["id"])
        dds = texture_paths[texture["id"]]
        texture_ids[identity] = identity
        template = dict(path=texture.get("sourcePath", ""), asset=texture.get("sourceAsset", ""))
        if texture.get('gameOnly') or not any(k in texture for k in ('pixels', 'ddsSourcePath')):
            require(_logical_source_path(template['path']), 'game Texture needs a logical path')
            ini[identity] = {'source.path': template['path'], 'source.asset': template['asset']}
            continue
        if not template["path"] or not template["asset"]:
            template = texture_template or template
        require(template.get("path") and template.get("asset"),
                "DDS Texture requires a logical source template: " + identity)
        values = {"dds": dds, "source.path": template["path"],
                  "source.asset": template["asset"]}
        for key, value, default in (("linear", texture["colorSpace"] == 0, False),
                                    ("filter", texture["filter"], 1), ("wrap", texture["wrap"], 0),
                                    ("aniso", texture["aniso"], 1), ("mip_bias", texture["mipBias"], 0.0)):
            if key == 'linear' or value != default:
                values[key] = str(value).lower() if isinstance(value, bool) else str(value)
        ini[identity] = values
        relative = (root / dds).resolve()
        require(root in relative.parents, "Format 3 DDS path escapes Mod")
        relative.parent.mkdir(parents=True, exist_ok=True)
        source_path = texture.get("ddsSourcePath")
        if source_path:
            source = Path(source_path)
            data = source.read_bytes()
            require(hashlib.sha256(data).hexdigest().upper() == texture.get("ddsHash"),
                    "DDS input changed during export: " + str(source))
        else:
            data = _dds_header(texture["width"], texture["height"], texture["mipCount"],
                               texture["formatId"], texture["colorSpace"] == 0) + bytes(texture["pixels"])
        relative.write_bytes(data)

    material_ids = {}
    material_paths = named_resource_paths(
        [(material["id"], material.get("label", material.get("sourceAsset", material["id"])))
         for material in materials.values()], "materials", ".effres",
        existing=existing_paths.get('materials'), reserved=reserved)
    for material in materials.values():
        identity = _identifier(material["id"]); file = material_paths[material["id"]]
        material_ids[identity] = identity
        bindings = {row["property"]: row["texture"] for row in material["textureEdits"]}
        ini[identity] = {"path": file, "source.path": material["sourcePath"],
                         "source.asset": material["sourceAsset"]}
        if material.get("sourcePrefab"):
            ini[identity]["source.prefab"] = material["sourcePrefab"]
        for prop, texture in bindings.items():
            require(texture in texture_ids, "Format 3 Material references missing Texture: " + texture)
            ini[identity]["texture." + prop] = texture
        data = bytes(material["authorData"])
        text = data.decode("utf-8-sig", "strict")
        data = ("\n".join(line for line in text.splitlines()
                           if not line.strip().lower().startswith("texture.")) + "\n").encode("utf-8")
        (root / file).parent.mkdir(parents=True, exist_ok=True)
        (root / file).write_bytes(encode_material_resource(identity, file,
            material["sourcePath"], material["sourceAsset"], data))

    ids_by_part = {}
    shape_variables = {}
    part_mesh_ids = part_mesh_ids or {}
    mesh_labels = {}
    for part in parts:
        if part.get("animationOnly"):
            continue
        part_id = part["partId"]
        mesh_id = part_mesh_ids.get(part_id, "Mesh_" + _part_id(part_id))
        mesh_labels.setdefault(mesh_id, part.get("object", part_id))
    mesh_paths = named_resource_paths(mesh_labels.items(), "meshes", ".effres",
                                      existing=existing_paths.get('meshes'), reserved=reserved)
    for part in parts:
        section = _part_id(part["partId"])
        ids_by_part[part["partId"]] = section
        shape_variables[section] = {}
        if part.get("shapeBindings") is not None:
            shape_variables[section].update(part["shapeBindings"])
            continue
        for control in part.get("shapeControls", ()):
            if control["enabled"]:
                shape_variables[section][control["shape"]] = control.get("variable") or _default_shape_variable(
                    part["object"], control)
    for part in parts:
        section = ids_by_part[part["partId"]]
        if part.get("animationOnly"):
            skeleton = _identifier(part["gameSkeleton"])
            values = {"additive": "true", "game_skeleton": skeleton}
            for shape, variable in shape_variables[section].items():
                values["source_shape." + shape] = variable
            ini[section] = values
            continue
        mesh_id = _identifier(part_mesh_ids.get(part["partId"], "Mesh_" + section))
        mesh_file = mesh_paths[mesh_id]
        mesh_values = {"path": mesh_file}
        skeleton_id = part.get("skeleton", "")
        if skeleton_id:
            mesh_values["skeleton"] = _identifier(skeleton_id)
        require(mesh_id not in ini or dict(ini[mesh_id]) == mesh_values,
                "Format 3 shared Mesh has different Skeleton declarations: " + mesh_id)
        ini[mesh_id] = mesh_values
        visible = _part_visibility(part)
        # Format 3 retains the same small expression grammar in mod.ini.
        def show(node):
            op, number, variable, left, right = node
            if op == "number": return _number(number)
            if op == "variable": return variable
            if op == "not": return "!(" + show(left) + ")"
            if op == "negative": return "-(" + show(left) + ")"
            operators = {"equal": "==", "not_equal": "!=", "less": "<",
                         "less_equal": "<=", "greater": ">",
                         "greater_equal": ">=", "or": "||", "and": "&&",
                         "add": "+", "subtract": "-", "multiply": "*", "divide": "/", "modulo": "%"}
            if op in operators:
                rendered = show(left) + " " + operators[op] + " " + show(right)
                return "(" + rendered + ")"
            raise ValueError("unsupported visibility expression")
        material_id = part.get("material", "")
        values = {"mesh": mesh_id}
        visibility = show(visible)
        if visibility != "1":
            values["visible"] = visibility
        material_slot = part.get("materialSlot", 0)
        require(isinstance(material_slot, int) and not isinstance(material_slot, bool) and
                0 <= material_slot <= 0xFFFFFFFF,
                "Format 3 Part source Material slot is invalid: " + section)
        if material_slot:
            values["material_slot"] = str(material_slot)
        afterimage = part.get("afterimage", True)
        require(isinstance(afterimage, bool), "Format 3 Part afterimage setting is invalid: " + section)
        if not afterimage:
            values["afterimage"] = "false"
        additive = part.get("additive", False)
        require(isinstance(additive, bool), "Format 3 Part additive setting is invalid: " + section)
        if additive:
            values["additive"] = "true"
        if part.get("gameSkeleton"):
            game_skeleton = part["gameSkeleton"]
            require(additive and identifier(game_skeleton) == game_skeleton,
                    "Format 3 Part game_skeleton requires an additive Part and a Skeleton ID: " + section)
            values["game_skeleton"] = game_skeleton
        if material_id:
            material_id = _identifier(material_id)
            require(material_id in material_ids,
                    "Format 3 Part Material is not declared: " + section)
            values["material"] = material_id
        material_bindings = part.get("materialBindings", ())
        scope = part.get("materialScope")
        if scope and (scope != "legacy" or material_bindings):
            values["material_scope"] = scope
        for index, identities in enumerate(material_bindings):
            for field, identity in zip(("mesh.path", "mesh.asset", "material.path", "material.asset"), identities):
                values[f"material_binding.{index}.{field}"] = identity
        for shape, variable in shape_variables[section].items(): values["shape." + shape] = variable
        for shape, variable in part.get("sourceShapes", {}).items():
            require(additive and shape, "Format 3 source shape requires an additive Part and a channel name: " + section)
            values["source_shape." + shape] = variable
        ini[section] = values

    _share_part_material_bindings(ini)

    independent_meshes = list(extra_resources.get('meshes', ()))
    part_files = {v['path'] for k, v in ini.items() if k.startswith('Mesh')}
    independent_paths = named_resource_paths([(m['id'], m['label']) for m in independent_meshes],
                                             'meshes', '.effres',
                                             existing=existing_paths.get('independent'),
                                             reserved=reserved | part_files)
    for mesh in independent_meshes:
        identity = _identifier(mesh['id'])
        require(identity not in ini, 'duplicate public Mesh: ' + identity)
        relative = independent_paths[identity]
        target = root / relative;target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(encode_standalone_mesh(mesh, relative))
        ini[identity] = {'path': relative}

    rule_base_ids = {}
    base_counts = {}
    target_identities = set()
    for rule in rules:
        base = min(rule["targets"], key=lambda row: row["level"])
        section = _identifier("Replace" + re.sub(r"[^A-Za-z0-9_.-]+", "_", str(base["sourceAsset"])))
        rule_base_ids[id(rule)] = (section, base)
        base_counts[section] = base_counts.get(section, 0) + 1
        for target in rule["targets"]:
            identity = (target["sourcePath"], target["sourceAsset"])
            require(identity not in target_identities,
                    "Format 3 Replace target is duplicated: " + repr(identity))
            target_identities.add(identity)
    rule_sections = {}
    used_sections = set(ini)
    for rule in rules:
        preferred, base = rule_base_ids[id(rule)]
        section = preferred
        if base_counts[preferred] > 1 or section in used_sections:
            seed = (base["sourcePath"] + "\n" + base["sourceAsset"]).encode("utf-8")
            section = preferred
        suffix = 2
        candidate = section
        while candidate in used_sections:
            candidate = section + "_" + str(suffix)
            suffix += 1
        section = candidate
        used_sections.add(section)
        rule_sections[id(rule)] = section

    for rule in rules:
        base = min(rule["targets"], key=lambda row: row["level"])
        section = rule_sections[id(rule)]
        values = {"target.path": base["sourcePath"], "target.asset": base["sourceAsset"]}
        bundle = target_bundles.get((base["sourcePath"], base["sourceAsset"]))
        if bundle: values["target.bundle"] = bundle
        if rule["hidden"]: values["handling"] = "skip"
        else: values["parts"] = ",".join(ids_by_part[row] for row in rule["parts"])
        paths = Counter(target["sourcePath"] for target in rule["targets"] if target["level"])
        shared_path = next((path for path in sorted(paths, key=lambda path: (-paths[path], path))
                            if paths[path] > 1), None)
        if shared_path:
            values["lod.path"] = shared_path
        levels = set()
        for target in rule["targets"]:
            level = target["level"]
            require(level not in levels, "duplicate Replace LOD target")
            levels.add(level)
            if level:
                if target["sourcePath"] != shared_path:
                    values["lod." + str(level) + ".path"] = target["sourcePath"]
                values["lod." + str(level) + ".asset"] = target["sourceAsset"]
                bundle = target_bundles.get((target["sourcePath"], target["sourceAsset"]))
                if bundle: values["lod." + str(level) + ".bundle"] = bundle
        require(0 in levels, "Format 3 Replace target lacks LOD0")
        ini[section] = values

    skeleton_ids = set()
    retargets_by_skeleton = {}
    skeleton_paths = named_resource_paths(
        [(skeleton["id"], skeleton.get("label", skeleton["id"])) for skeleton in skeletons],
        "skeletons", ".effres", existing=existing_paths.get('skeletons'), reserved=reserved)
    for skeleton in skeletons:
        resource_id = _identifier(skeleton["id"])
        require(resource_id not in skeleton_ids, "duplicate Format 3 Skeleton: " + resource_id)
        section_id = "Skeleton" + resource_id
        require(section_id not in ini, "Format 3 Skeleton section collides: " + section_id)
        skeleton_ids.add(resource_id)
        relative = skeleton_paths[skeleton["id"]]
        payload = bytes(skeleton["data"])
        retargets = skeleton.get("retargets", {})
        if retargets:
            _validate_skeleton_retargets(retargets, _decode_author_skeleton(payload, section_id))
            retargets_by_skeleton[resource_id] = retargets
        (root / relative).parent.mkdir(parents=True, exist_ok=True)
        (root / relative).write_bytes(encode_skeleton_resource(resource_id, relative, payload))
        ini[section_id] = {"type": "skeleton", "path": relative}
        for index, (target, source) in enumerate(sorted(retargets.items()), 1):
            ini[section_id].update({f"retarget.{index}.source": source, f"retarget.{index}.target": target})

    referenced_skeletons = {
        values["skeleton"] for section, values in ini.items()
        if section.startswith("Mesh") and values.get("skeleton")
    }
    game_skeletons = {
        values["game_skeleton"] for section, values in ini.items()
        if section.startswith("Part") and values.get("game_skeleton")
    }
    require(referenced_skeletons <= skeleton_ids,
            "Format 3 Mesh references an undeclared Skeleton: " +
            repr(sorted(referenced_skeletons - skeleton_ids)))
    require(retargets_by_skeleton.keys() <= referenced_skeletons,
            "Format 3 retarget Skeleton is not used by any Mesh")
    if mod_type != "logic" and script_version < 3:
        require({_identifier(animation["skeleton"]) for animation in bone_animations}
                <= referenced_skeletons | game_skeletons,
                "Format 3 Animation Skeleton is not used by any Mesh or Part")

    animation_ids = set()
    for animation in bone_animations:
        resource_id = _identifier(animation["id"])
        skeleton_id = _identifier(animation["skeleton"])
        contribution = (resource_id, skeleton_id)
        require(contribution not in animation_ids,
                "duplicate Format 3 Animation Bone contribution: " + resource_id + "/" + skeleton_id)
        require(skeleton_id in skeleton_ids,
                "Format 3 Animation references an undeclared Skeleton: " + skeleton_id)
        animation_ids.add(contribution)

    physics_paths = named_resource_paths(
        [(resource["id"], resource.get("label", resource["id"])) for resource in physics],
        "physics", ".effres")
    physics_files = []
    for resource in physics:
        resource_id = _identifier(resource["id"])
        relative = physics_paths[resource["id"]]
        require(resource_id not in ini, "Format 3 Physics section collides: " + resource_id)
        physics_files.append((resource_id, relative, resource))
        wanted_targets = {tuple(target) for target in resource["targets"]}
        require(wanted_targets, "Format 3 Physics has no declared Mesh targets: " + resource_id)
        ini[resource_id] = {"type": "physics", "path": relative}
        if resource.get("skeleton"):
            skeleton_id = _identifier(resource["skeleton"])
            require(skeleton_id in skeleton_ids, "Physics references an undeclared Skeleton")
            ini[resource_id]["skeleton"] = skeleton_id
        bindings = []
        for rule in rules:
            for target in rule["targets"]:
                identity = target["sourcePath"], target["sourceAsset"]
                if identity in wanted_targets:
                    bindings.append((identity, rule_sections[id(rule)], target["level"]))
        require({row[0] for row in bindings} == wanted_targets,
                "Physics source target has no Replace rule binding")
        for index, (_, rule_id, level) in enumerate(sorted(bindings)):
            prefix = "bind." + str(index) + "."
            ini[resource_id].update({prefix + "rule": rule_id, prefix + "lod": str(level)})

    existing_effects = existing_effects or {}
    effect_bundle_labels, existing_bundles, claimed_bundles = {}, {}, set()
    for effect in effects:
        source = effect["native"]
        label = effect.get("label") or effect.get("id") or source["key"]
        for index, _bundle in enumerate(source["bundles"]):
            key = source["key"] + "_" + str(index)
            effect_bundle_labels.setdefault(key, []).append(label + "_" + str(index))
            previous = existing_effects.get(effect['id'], {}).get('bundles', ())
            if index < len(previous):
                identity, relative = previous[index]
                if key not in existing_bundles and relative not in claimed_bundles:
                    existing_bundles[key] = (identity, relative)
                    claimed_bundles.add(relative)
    effect_bundle_paths = named_resource_paths(
        [(key, min(labels, key=str.casefold)) for key, labels in effect_bundle_labels.items()],
        "effects", ".effres", existing={key: row[1] for key, row in existing_bundles.items()},
        reserved=reserved)
    effect_resources, effect_rules = {}, {}
    def author_identity(effect):
        return effect.get('authorMounts', {}).get('root', effect['id']) if '_authorMount' in effect else effect['id']

    authors = {author_identity(effect): effect.get('label') or effect['id']
               for effect in effects}
    # The public attachment ID also forms an INI variable name.
    effect_ids = named_resource_ids([
        (effect['id'], re.sub(r'[^A-Za-z0-9_]+', '_',
            (effect.get('label') or 'Effect') if effect.get('authorMounts') or re.fullmatch(r'[0-9a-fA-F]{12,}', effect['id'])
            else effect['id']))
        for effect in effects], '')
    effect_ids = _retain_resource_ids(effect_ids, {key: row['attachment'] for key, row in existing_effects.items()},
                                     [s.removeprefix('AttachEffect').removeprefix('ReplaceEffect') for s in reserved_ids
                                      if s.startswith(('AttachEffect', 'ReplaceEffect'))])
    bundle_ids = _retain_resource_ids(named_resource_ids(
        [(relative, Path(relative).stem) for relative in effect_bundle_paths.values()], 'ResourceEffect'),
        {relative: identity for identity, relative in existing_bundles.values()}, reserved_ids)
    for effect in effects:
        source = effect["native"]
        for index, bundle in enumerate(source["bundles"]):
            relative = effect_bundle_paths[source["key"] + "_" + str(index)]
            file_id = bundle_ids[relative]
            if relative not in effect_resources:
                data = bytes(bundle["data"]); digest = hashlib.sha256(data).hexdigest().upper()
                (root / relative).parent.mkdir(parents=True, exist_ok=True)
                (root / relative).write_bytes(encode_effect_resource(file_id, relative, data,
                    layout=source if index == source['root'] else None))
                effect_resources[relative] = file_id
            if effect.get("mode") == "replace_game_prefab":
                pass
            elif effect.get("part"):
                for rule in rules:
                    if any(effect["part"] in (part_id, _part_id(part_id), ids_by_part.get(part_id))
                           for part_id in rule["parts"]):
                        effect_rules.setdefault(relative, set()).add(rule_sections[id(rule)])
            else:
                for rule in rules:
                    if any((target["sourcePath"], target["sourceAsset"]) ==
                           (effect.get("targetPath"), effect.get("targetAsset")) for target in rule["targets"]):
                        effect_rules.setdefault(relative, set()).add(rule_sections[id(rule)])

    owned_effects = {row[3] for row in shortcut_actions
                     if len(row) >= 6 and row[2] in ('show', 'hide')}
    control_effects = [dict(effect, keys=[], key='') if effect['id'] in owned_effects else effect
                       for effect in effects]
    state = _controls_resource(
        mod_id, parts, switches, material_clips, control_effects,
        state_defaults=state_defaults, persistent_states=persistent_states,
        key_bindings=key_bindings, bone_animations=bone_animations, return_state=True,
        preserved_controls=preserved_controls, preserved_bindings=preserved_bindings,
        effect_bundle_paths=effect_bundle_paths,
        camera_animations=camera_animations, audio_tracks=audio_tracks)
    if shortcut_actions:
        owned_animations = {row[3] for row in shortcut_actions
                            if len(row) >= 6 and row[2] in ('play', 'pause', 'stop')}
        for clip_id, identity in state['animation_groups'].items():
            if identity in owned_animations:
                state['animations'][clip_id]['key'] = ''
    _validate_retarget_animation_ownership(retargets_by_skeleton, state["animations"])
    for relative, identity in effect_resources.items():
        values = {"type": "effect", "path": relative}
        targets = sorted(effect_rules.get(relative, ()))
        if targets: values["targets"] = ",".join(targets)
        ini[identity] = values
    effect_author_paths = named_resource_paths(
        list(authors.items()),
        "effects/author", ".effres", existing={k: row['author'][1] for k, row in existing_effects.items()},
        reserved=reserved)
    author_ids = named_resource_ids(list(authors.items()), 'ResourceEffectAuthor')
    author_ids = _retain_resource_ids(author_ids, {k: row['author'][0] for k, row in existing_effects.items()},
                                     reserved_ids)
    for key, relative in effect_author_paths.items():
        author_name = _identifier(key) + '.effeffect'
        require(author_name in author_files, "Format 3 Effect author snapshot is absent: " + author_name)
        identity = author_ids[key]
        (root / relative).parent.mkdir(parents=True, exist_ok=True)
        (root / relative).write_bytes(encode_effect_author_resource(identity, relative, author_files[author_name]))
        ini[identity] = {"type": "effect-author", "path": relative}
    for effect in effects:
        prefix = 'ReplaceEffect' if effect.get('mode') == 'replace_game_prefab' else 'AttachEffect'
        values = {'author': author_ids[author_identity(effect)]}
        if effect.get('_authorMount'):
            values['author_mount'] = str(effect['_authorMount'])
        ini[prefix + effect_ids[effect['id']]] = values
    text = ''
    owned = set()
    declared_samples = set()
    occupied = set(ini.sections())
    if control_program_source:
        text = ''.join(v if v.endswith('\n') else v + '\n' for v in control_program_source.values()) if isinstance(control_program_source, dict) else str(control_program_source)
        extra = configparser.ConfigParser(interpolation=None, delimiters=('=',), strict=True)
        extra.optionxform = str
        extra.read_string(text)
        has_actor_prefab_decl = any(s.startswith('ActorPrefab') for s in extra.sections())
        require(all(s.startswith(('Parameter', 'Action', 'Event', 'Binding', 'UI', 'Rule', 'Transition', 'ClothProfile', 'Bone', 'Timeline', 'Audio', 'RigProfile', 'Variant', 'Stage', 'ActorSlot', 'ActorPrefab', 'ActorPool', 'Contact', 'Anchor', 'Collider', 'ChainDriver'))
                    or (s.startswith('Resource') and extra[s].get('type') == 'actor-prefab')
                    or (has_actor_prefab_decl and s.startswith(('Texture', 'Material', 'Mesh', 'Part')))
                    for s in extra.sections()),
                'Control program text may only declare Parameter/Action/Event/Binding/UI/Rule/Transition/ClothProfile/Bone/Timeline/Audio/RigProfile/Variant/Stage/ActorSlot/ActorPrefab/ActorPool/Contact/Anchor/Collider/ChainDriver or actor-prefab Resource/Mesh/Material/Texture/Part sections')
        require(not set(extra.sections()) & set(ini.sections()), 'Control program section ID collision')
        occupied.update(extra.sections())
        text = _widget_control_program_source(text, extra, state)
        owned = {extra[s]['variable'] for s in extra.sections() if s.startswith('Parameter')}
        declared_samples = {match[1] for s in extra.sections() if s.startswith('Rule')
                            if (match := re.fullmatch(r'animation\.sampled\(\s*(\$[A-Za-z_][A-Za-z0-9_]*)\s*\)',
                                                      extra[s].get('when', '')))}
        generated = {'$binding_' + s for s in extra.sections() if s.startswith('Binding') or
                     (s.startswith('Rule') and not extra[s].get('on') and
                      not extra[s].get('source') and extra[s].get('scope', 'mod') == 'mod')}
        for variable in generated:
            state['defaults'].pop(variable, None)
            state['controls'].pop(variable, None)
            state['persistent'].discard(variable)
        # These channels are recreated by the shared compiler, never serialized
        # as a second source of author declarations.
    if shortcut_actions:
        shortcut_text = _shortcut_program_source(shortcut_actions, state, effect_ids, occupied, script_version)
        if shortcut_text:
            text = (text.rstrip() + '\n\n' if text else '') + shortcut_text
    declared_resources = set(ini.sections())
    _write_controls_ini(root, ini, state, effect_resources, effect_ids, animation_library, declared_samples)
    collision = (set(ini.sections()) - declared_resources) & occupied
    require(not collision, 'Generated control section ID collision: ' + ', '.join(sorted(collision)))
    stable_variables = set(state_defaults or ()) | owned
    constants = ini['Constants']
    if script_version:
        for variable, values in state['switch_values'].items():
            if not variable.startswith('$switch'):
                continue
            stable_variables.add(variable)
            if variable in owned or not values or any(not value.is_integer() for value in values):
                continue
            name = 'Parameter_' + variable[1:]
            require(name not in occupied and name not in ini, 'Switch Parameter ID collides: ' + name)
            saved = variable in state['persistent']
            ini[name] = dict(variable=variable, type='int', default=_number(state['defaults'][variable]),
                             min=_number(min(values)), max=_number(max(values)), persist=str(saved).lower())
            constants.pop(('persist ' if saved else '') + variable, None)
    effect_variables = {ini[s]['variable'] for s in ini.sections()
                        if s.startswith(('AttachEffect', 'ReplaceEffect')) and 'variable' in ini[s]}
    material_variables = state['material_tracks'].keys()
    for section in list(ini.sections()):
        if not section.startswith(('Control', 'ShapeControl')):
            continue
        row = ini[section]
        variable = row['variable']
        persisted = 'persist ' + variable
        saved = persisted in constants
        default_key = persisted if saved else variable
        if variable not in owned and script_version:
            name = 'Parameter_' + variable[1:]
            if name not in ini:
                require(name not in occupied, 'Control Parameter ID collides: ' + name)
                ini[name] = dict(variable=variable, default=constants[default_key],
                                 label=row['label'], min=row['min'], max=row['max'])
                if saved:
                    ini[name]['persist'] = 'true'
            if variable not in effect_variables and variable not in material_variables:
                ini[name]['public'] = 'true'
        if script_version or variable in owned:
            constants.pop(default_key, None)
            del ini[section]
    for key in list(constants):
        if (key[8:] if key.startswith('persist ') else key) in owned:
            del constants[key]
    if not constants:
        del ini['Constants']
    resource_locations = {s: {'id': s, 'path': v.get('dds') or v.get('path', '')}
                          for s, v in ini.items() if s.startswith(('Mesh', 'Material', 'Texture'))
                          and not s.startswith(('MaterialTrack', 'MaterialAnimation'))}
    text_sections = set()
    text_variables = set()
    if text:
        text_parser = configparser.ConfigParser(interpolation=None, delimiters=('=',), strict=True)
        text_parser.optionxform = str
        text_parser.read_string(text)
        text_sections = set(text_parser.sections())
        text_variables = set(re.findall(r'\$[A-Za-z_][A-Za-z0-9_]*', text))
    combined_reserved_ids = set(reserved_ids) | text_sections
    translate, aliases = _readable_public_ini(
        root, ini, stable_variables, published_ids, combined_reserved_ids,
        reserved_variables=text_variables)
    for identity in material_ids:
        row = ini[aliases.get(identity, identity)]
        del row['source.path'], row['source.asset']
    for old, row in resource_locations.items():row['id'] = aliases.get(old, old)
    # The Physics envelope must use the final INI section ID.
    for identity, relative, resource in physics_files:
        path = root / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(encode_physics_resource(aliases.get(identity, identity), relative,
            resource["native"], resource["author"], resource["targets"]))
    _write_ini(root, ini)
    if text:
        text = translate(text)
        appended = configparser.ConfigParser(interpolation=None, delimiters=('=',), strict=True)
        appended.optionxform = str
        appended.read_string(text)
        overlap = set(ini.sections()) & set(appended.sections())
        require(not overlap,
                'Control program section collides after INI formatting: ' + ', '.join(sorted(overlap)))
        with (root / 'mod.ini').open('a', encoding='utf-8', newline='\n') as stream:
            stream.write('\n' + text.rstrip('\r\n') + '\n')
        ini.read_string(text)
    return dict(format=3, modId=mod_id, _ini=ini, _resourceLocations=resource_locations,
                _partIds={section: aliases.get(section, section) for section in part_ids})


def _controls_animation_ids(parts, material_clips, bone_animations=()):
    result = {clip["id"]: clip for part in parts for clip in part.get("shapeAnimations", ())}
    result.update({clip["id"]: clip for clip in material_clips})
    result.update({clip["id"]: clip for clip in bone_animations})
    return result
def _digest(path):
    value = hashlib.sha256()
    with Path(path).open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            value.update(block)
    return value.hexdigest().upper()


def _template(source, kind, path, asset, resource, verified_snapshots):
    package = Path(source.package).resolve()
    files = source.rows
    require((resource.get("type"), resource.get("logicalPath"), resource.get("name")) ==
            (kind, path, asset), "selected EFFSOURCE template identity differs")
    native = resource["native"]
    file = files.get(native["cab"])
    require(file is not None, "EFFSOURCE native CAB is absent: " + native["cab"])
    snapshot = (package / file["snapshot"]["file"]).resolve()
    require(package in snapshot.parents and snapshot.is_file(), "EFFSOURCE snapshot path is invalid")
    key = snapshot, file["snapshot"]["sha256"]
    if key not in verified_snapshots:
        verify_snapshot = getattr(source, 'verify_snapshot', None)
        if verify_snapshot is not None:
            require(verify_snapshot(native['cab'])[0] == snapshot, "EFFSOURCE snapshot path changed")
        else:
            require(_digest(snapshot) == key[1], "EFFSOURCE snapshot checksum differs: " + native["cab"])
        verified_snapshots.add(key)
    return [kind, path, asset, native["cab"], str(native["pathId"]), str(snapshot), file["snapshot"]["sha256"]], file


def resolve_target_bundles(sources, rules):
    """Route exact Mesh identities, including dependency-only static meshes."""
    wanted = {(target["sourcePath"], target["sourceAsset"])
              for rule in rules for target in rule["targets"]}
    result = {}
    for source in sources:
        for resource in source.manifest["resources"]:
            identity = resource.get("logicalPath"), resource.get("name")
            if resource.get("type") != "Mesh" or identity not in wanted:
                continue
            bundle = str(resource.get("sourceBundle", "")).replace("\\", "/").lower()
            require(bundle.startswith("bundles/windows/") and bundle.endswith(".ab") and
                    all(part not in (".", "..") for part in bundle.split("/")),
                    "Mesh source lacks a valid logical Bundle route: " + repr(identity))
            prior = result.setdefault(identity, bundle)
            require(prior == bundle, "conflicting logical Mesh Bundle routes: " + repr(identity))
    return result


def _texture_template_identity_is_valid(source, resource):
    """Check that a Texture2D manifest row points at a real bundle texture.

    Some extracted source packages expose a prefab logical path for the first
    texture binding.  Its native PathID is a Texture2D, but the AssetBundle
    container entry points at the prefab object instead.  The native typed
    writer rejects that template, so do the same check while choosing the
    shared texture scaffold.

    Lightweight test doubles do not expose serialized files; retain their
    previous behavior and let the writer validate the real source later.
    """
    if not hasattr(source, "file"):
        return True
    try:
        native = resource.get("native", {})
        if int(native.get("classId", 0)) != 28:
            return False
        expected_path = str(resource.get("logicalPath", "")).replace("\\", "/").casefold()
        expected_asset = str(resource.get("name", ""))
        expected_id = int(native["pathId"])
        serialized = source.file(resource)
        target = serialized.objects.get(expected_id)
        if target is None or int(target.get("classId", 0)) != 28:
            return False
        target_tree = serialized.tree(expected_id)
        actual_asset = str(target_tree.data["m_Name"].data)
        if actual_asset != expected_asset:
            return False
        for path_id, row in serialized.objects.items():
            if int(row.get("classId", 0)) != 142:
                continue
            bundle = serialized.tree(path_id)
            container = bundle.data["m_Container"].data["Array"].data
            for pair in container:
                fields = pair.data
                path = str(fields["first"].data).replace("\\", "/").casefold()
                pointer = fields["second"].data["asset"].data
                if (int(pointer["m_FileID"].data) == 0 and
                        int(pointer["m_PathID"].data) == expected_id and
                        path == expected_path):
                    return True
        return False
    except (KeyError, TypeError, ValueError, AttributeError):
        return False


def _texture_template_candidates(source):
    """Return all indexed Texture2D rows without scanning unrelated resources."""
    indexed = getattr(source, "_resources_by_type", None)
    if isinstance(indexed, dict):
        return tuple(indexed.get("Texture2D", ()))
    first = source.first_of_type("Texture2D")
    return (first,) if first is not None else ()


def resolve_templates(sources, rules, *, include_texture=False, additional=()):
    """Resolve templates for the explicitly selected Format 3 Mesh targets."""
    packages = {Path(source.package).resolve(): source for source in sources}
    packages = sorted(packages.items(), key=lambda row: str(row[0]).casefold())
    wanted = {
        ("Mesh", target["sourcePath"], target["sourceAsset"])
        for rule in rules if not rule["hidden"]
        for target in rule["targets"]
    }
    wanted.update(tuple(row) for row in additional)

    texture_template = None
    rows_by_identity = {}
    verified_snapshots = set()
    for _package, source in packages:
        wanted_rows = {}
        for identity in wanted:
            matches = source.find_all(*identity)
            require(len(matches) <= 1,
                    "duplicate exact EFFSOURCE template: " + repr(identity))
            if matches:
                wanted_rows[identity] = matches[0]
        if include_texture and texture_template is None:
            for resource in _texture_template_candidates(source):
                if not _texture_template_identity_is_valid(source, resource):
                    continue
                texture_template, _ = _template(
                    source, "Texture2D", resource["logicalPath"], resource["name"],
                    resource, verified_snapshots)
                break
        for identity, resource in wanted_rows.items():
            kind, path, asset = identity
            if resource is None:
                continue
            row, _ = _template(source, kind, path, asset, resource,
                               verified_snapshots)
            identity = kind, path, asset
            prior = rows_by_identity.get(identity)
            if prior is None:
                rows_by_identity[identity] = row
            else:
                same_native_snapshot = prior[:5] == row[:5] and prior[6] == row[6]
                require(same_native_snapshot,
                        f"ambiguous exact {kind} template across selected source packages: {path} / {asset}")

    missing = wanted - rows_by_identity.keys()
    require(not missing, "selected EFFSOURCE packages lack exact author templates: " + repr(sorted(missing)))
    rows = [rows_by_identity[key] for key in sorted(rows_by_identity)]
    if include_texture:
        require(texture_template is not None, "Texture2D author template is absent from EFFSOURCE")
        rows.append(texture_template)
    return [dict(kind=row[0], path=row[1], asset=row[2], cab=row[3],
                 pathId=int(row[4]), file=row[5], sha256=row[6]) for row in rows]


class _MetadataReader:
    def __init__(self, data):
        self.data = data
        self.offset = 0

    def integer(self):
        require(self.offset + 8 <= len(self.data), "format-3 metadata is truncated")
        value = int.from_bytes(self.data[self.offset:self.offset + 8], "little")
        self.offset += 8
        return value

    def string(self):
        size = self.integer()
        require(size <= len(self.data) - self.offset, "format-3 metadata string extent differs")
        value = self.data[self.offset:self.offset + size].decode("utf-8", "strict")
        self.offset += size
        return value

    def end(self):
        require(self.offset == len(self.data), "format-3 metadata has trailing bytes")


class _AuthorPayloadReader:
    def __init__(self, data, label):
        self.data = bytes(data)
        self.offset = 0
        self.label = label

    def take(self, size):
        require(0 <= size <= len(self.data) - self.offset,
                self.label + " payload is truncated")
        value = self.data[self.offset:self.offset + size]
        self.offset += size
        return value

    def u8(self):
        return self.take(1)[0]

    def u16(self):
        return struct.unpack("<H", self.take(2))[0]

    def u32(self):
        return struct.unpack("<I", self.take(4))[0]

    def i32(self):
        return struct.unpack("<i", self.take(4))[0]

    def f32(self):
        value = struct.unpack("<f", self.take(4))[0]
        require(math.isfinite(value), self.label + " contains a non-finite value")
        return value

    def string16(self, allow_empty=False):
        size = self.u16()
        value = self.take(size).decode("utf-8", "strict")
        require((value or allow_empty) and "\0" not in value, self.label + " contains an empty or invalid string")
        return value

    def end(self):
        require(self.offset == len(self.data), self.label + " payload has trailing bytes")


def _valid_bone_path(path):
    return (bool(path) and not path.startswith("/") and not path.endswith("/") and
            "\\" not in path and "\0" not in path and "//" not in path and
            all(part not in ("", ".", "..") for part in path.split("/")))


def _validate_skeleton_retargets(retargets, ownership):
    for target, source in retargets.items():
        require(_valid_bone_path(source) and _valid_bone_path(target) and
                ownership.get(source) is True and ownership.get(target) is False,
                f"骨骼重定向需要游戏源骨与新增目标骨：{source} → {target}")
        ancestor = target.rpartition("/")[0]
        while ancestor and ancestor != source and not source.startswith(ancestor + "/"):
            ancestor = ancestor.rpartition("/")[0]
        require(ownership.get(ancestor) is True,
                f"重定向骨骼缺少共同的游戏骨骼祖先：{source} → {target}")


def read_skeleton_retargets(values, ownership):
    rows = {}
    for key, value in values.items():
        if not key.startswith("retarget."):
            continue
        match = re.fullmatch(r"retarget\.([A-Za-z0-9_.-]+)\.(source|target)", key)
        require(match is not None, "Invalid Skeleton retarget key: " + key)
        identity, field = match.groups()
        rows.setdefault(identity, {})[field] = value
    retargets = {}
    for identity, row in rows.items():
        require(row.keys() == {"source", "target"} and row["target"] not in retargets,
                "Incomplete or duplicate Skeleton retarget: " + identity)
        retargets[row["target"]] = row["source"]
    _validate_skeleton_retargets(retargets, ownership)
    return retargets


def _validate_retarget_animation_ownership(retargets_by_skeleton, animations):
    if retargets_by_skeleton:
        for animation in animations.values():
            for track in animation["boneTracks"]:
                require(track["path"] not in retargets_by_skeleton.get(track["skeleton"], {}),
                        "同一骨骼不能同时由重定向和 EFF 动画驱动：" + track["path"])


def _validate_bone_pose_routes(ini, skeleton_ownership, retargets_by_skeleton):
    for section in ini.sections():
        rule = ini[section]
        if not section.startswith("Rule") or "source" not in rule:
            continue
        source, target = ini[rule["source"]], ini[rule["target"]]
        skeleton = source["skeleton"]
        ownership = skeleton_ownership[skeleton.removeprefix("Skeleton")]
        for alias in (source, target):
            require(alias["path"] in ownership,
                    f"[{section}] 的骨骼不在 [{skeleton}] 中：{alias['path']}")
        source_path, target_path = source["path"], target["path"]
        retargets = retargets_by_skeleton.setdefault(skeleton.removeprefix("Skeleton"), {})
        require(target_path not in retargets,
                f"[{section}] 的目标骨已有重定向：{target_path}")
        _validate_skeleton_retargets({target_path: source_path}, ownership)
        retargets[target_path] = source_path


def _decode_author_skeleton(data, label):
    reader = _AuthorPayloadReader(data, label)
    require(reader.take(8) == b"EFFSKA1\0", label + " signature differs")
    version = reader.u32()
    require(version in (1, 2), label + " version differs")
    count = reader.u32()
    require(0 < count <= 16384, label + " node count is invalid")
    require(reader.string16() == "unity-y-up-left-handed",
            label + " coordinate space differs")
    nodes = []
    paths = {}
    for index in range(count):
        path = reader.string16(allow_empty=index == 0)
        parent = reader.i32()
        position = tuple(reader.f32() for _ in range(3))
        rotation = tuple(reader.f32() for _ in range(4))
        scale = tuple(reader.f32() for _ in range(3))
        source = reader.u8() if version == 2 else 1
        require(source in (0, 1), label + " source flag differs")
        require((_valid_bone_path(path) or (index == 0 and not path and source)) and path not in paths,
                label + " path is invalid or duplicated: " + path)
        paths[path] = bool(source)
        if index == 0:
            require(parent == -1 and "/" not in path,
                    label + " root node is invalid")
        else:
            require(0 <= parent < index and path.rpartition("/")[0] == nodes[parent][0],
                    label + " node path/parent differs: " + path)
        require(abs(sum(value * value for value in rotation) - 1.0) <= .001 and
                all(value != 0 for value in scale),
                label + " node transform is invalid: " + path)
        nodes.append((path, parent, position, rotation, scale))
    reader.end()
    return paths


def _decode_author_bone_animation(data, label, skeleton_paths):
    reader = _AuthorPayloadReader(data, label)
    require(reader.take(8) == b"EFFBAN1\0", label + " signature differs")
    require(reader.u32() == 1, label + " version differs")
    identity, skeleton = reader.string16(), reader.string16()
    duration, sample_rate, loop, count = reader.f32(), reader.u32(), reader.u8(), reader.u32()
    require(duration > 0 and sample_rate > 0 and loop <= 1 and 0 < count <= 16384,
            label + " timing or track count is invalid")
    tracks = set()
    for _ in range(count):
        path, sample_count = reader.string16(), reader.u32()
        require(_valid_bone_path(path) and path in skeleton_paths and path not in tracks,
                label + " track references an unknown or duplicate bone: " + path)
        require(2 <= sample_count <= 1000000,
                label + " sample count is invalid: " + path)
        for _ in range(sample_count):
            sample = tuple(reader.f32() for _ in range(10))
            require(abs(sum(value * value for value in sample[3:7]) - 1.0) <= .001 and
                    all(value > 0 for value in sample[7:]),
                    label + " TRS sample is invalid: " + path)
        tracks.add(path)
    reader.end()
    return identity, skeleton


def _read_author_resource(root, relative, expected_kind, payload_bytes, label):
    path = root / relative
    with path.open("rb") as stream:
        header = stream.read(HEADER.size)
        require(len(header) == HEADER.size, label + " header is truncated")
        magic, version, kind, metadata_bytes, declared_payload, digest = HEADER.unpack(header)
        require(magic == MAGIC and version == 3 and kind == expected_kind and
                (payload_bytes is None or declared_payload == payload_bytes) and
                HEADER.size + metadata_bytes + declared_payload == path.stat().st_size,
                label + " envelope differs")
        payload_bytes = declared_payload
        metadata = stream.read(metadata_bytes)
        payload = stream.read(payload_bytes)
    require(len(metadata) == metadata_bytes and hashlib.sha256(metadata).digest() == digest and
            len(payload) == payload_bytes,
            label + " metadata or payload is truncated")
    return _MetadataReader(metadata), payload


def read_skeleton_resource(root, relative, section, payload_bytes=None):
    metadata, payload = _read_author_resource(root, relative, 8, payload_bytes, section)
    require((metadata.string(), metadata.integer()) == (METADATA_STRUCTURE, 8),
            "format-3 Skeleton metadata structure differs: " + relative)
    resource_id, resource_file = metadata.string(), metadata.string()
    author_bytes, author_hash = metadata.integer(), metadata.string()
    metadata.end()
    require(section == "Skeleton" + resource_id and resource_file == relative and
            author_bytes == len(payload) and len(author_hash) == 64 and
            author_hash.upper() == author_hash and
            hashlib.sha256(payload).hexdigest().upper() == author_hash,
            "format-3 Skeleton identity, extent, or checksum differs: " + section)
    return payload


def _validate_skeleton_resource(root, relative, section, payload_bytes):
    return set(_decode_author_skeleton(
        read_skeleton_resource(root, relative, section, payload_bytes), section))


def _effmat_values(data, label):
    try:
        text = data.decode("utf-8-sig", "strict")
    except UnicodeDecodeError as error:
        raise ValueError("Material author snapshot is not UTF-8: " + label) from error
    values = {}
    for line in text.splitlines():
        line = line.strip()
        if not line or line.startswith((";", "#")):
            continue
        require("=" in line, "Material author snapshot line is invalid: " + label)
        key, value = line.split("=", 1)
        key, value = key.strip(), value.strip()
        require(key and key not in values, "Material author snapshot key is empty or duplicated: " + label)
        values[key] = value
    require(values.get("format") == "EFFMAT" and values.get("version") == "1" and
            values.get("overrides", "").lower() == "true" and values.get("source", "").strip(),
            "Material author snapshot header differs: " + label)
    return values


def is_logical_resource_path(path):
    if (not isinstance(path, str) or "\0" in path or "\\" in path or ":" in path or
            not path.lower().startswith(("assets/", "packages/"))):
        return False
    return all(part not in ("", ".", "..") for part in path.split("/"))


def mesh_lod_targets(values, rule):
    result = {0: (values.get('target.path', ''), values.get('target.asset', ''))}
    lods = {}
    for key, value in values.items():
        if not key.startswith('lod.') or key == 'lod.path':
            continue
        match = re.fullmatch(r'lod\.([1-9][0-9]*)\.(path|asset|bundle)', key)
        require(match, 'invalid Mesh LOD field: ' + rule + '/' + key)
        lods.setdefault(int(match[1]), {})[match[2]] = value
    require('lod.path' not in values or lods, 'shared Mesh LOD path has no targets: ' + rule)
    for level, fields in lods.items():
        result[level] = fields.get('path', values.get('lod.path', '')), fields.get('asset', '')
    require(all(path and asset for path, asset in result.values()), 'incomplete Mesh target: ' + rule)
    return result


def physics_target_bindings(ini, section, original):
    row = ini[section]
    routes = {}
    for key, value in row.items():
        if not key.startswith('bind.'):
            continue
        match = re.fullmatch(r'bind\.([^.]+)\.(rule|lod|source\.path|source\.asset)', key)
        require(match, 'invalid Physics binding field: ' + section + '/' + key)
        routes.setdefault(match[1], {})[match[2]] = value
    rule_ids = {v.strip() for v in row.get('targets', '').split(',') if v.strip()}
    if 'targets' not in row:
        rule_ids = {fields.get('rule', '') for fields in routes.values()}
    require(all(rule in ini and rule.startswith('Replace') and not rule.startswith('ReplaceEffect')
                for rule in rule_ids), 'unresolved Physics Replace rule: ' + section)
    targets = {rule: mesh_lod_targets(ini[rule], rule) for rule in rule_ids}
    if not routes:
        current = {identity for lods in targets.values() for identity in lods.values()}
        require(original == current or len(rule_ids) == 1,
                'Physics Mesh targets require explicit source bindings after multi-rule retarget: ' + section)
        return rule_ids, {}
    bindings = {}
    for fields in routes.values():
        rule, level = fields.get('rule'), fields.get('lod', '')
        require(rule in targets and level.isascii() and level.isdecimal() and int(level) in targets[rule]
                and ('source.path' in fields) == ('source.asset' in fields),
                'Physics source binding is incomplete or unresolved: ' + section)
        current = targets[rule][int(level)]
        source = (fields['source.path'], fields['source.asset']) if 'source.path' in fields else current
        require(source in original and source not in bindings, 'Physics source binding differs: ' + section)
        bindings[source] = current
    require(bindings.keys() == original, 'Physics source binding coverage differs: ' + section)
    return rule_ids, bindings


def _validate_material_resource(root, relative, section, ini, payload_bytes):
    path = root / relative
    with path.open("rb") as stream:
        header = stream.read(HEADER.size)
        _, _, _, metadata_bytes, _, _ = HEADER.unpack(header)
        metadata = stream.read(metadata_bytes)
        reader = _MetadataReader(metadata)
        require(reader.string() == "EFF_AUTHOR_MATERIAL_EDITS/1",
                "format-3 Material metadata structure differs: " + relative)
        material_id, resource_file, source_path, source_asset = (
            reader.string() for _ in range(4))
        author_bytes, author_hash = reader.integer(), reader.string()
        reader.end()
        declaration = ini[section]
        legacy_source = (declaration.get("source.path"), declaration.get("source.asset"))
        require(material_id == section and resource_file and is_logical_resource_path(source_path) and
                source_asset and legacy_source in ((None, None), (source_path, source_asset)) and
                len(author_hash) == 64 and author_hash.upper() == author_hash and
                author_bytes > 0 and author_bytes == payload_bytes,
                "format-3 Material identity/extents differ from mod.ini: " + section)
        author_data = stream.read(author_bytes)
    require(len(author_data) == author_bytes and hashlib.sha256(author_data).hexdigest().upper() == author_hash,
            "format-3 Material edit checksum differs: " + section)
    values = _effmat_values(author_data, section)
    require(values["source"] == source_path, "format-3 Material author source differs: " + section)
    manifest_textures = {key: value for key, value in ini[section].items() if key.startswith("texture.")}
    declared_textures = {name for name in ini.sections() if name.startswith("Texture")}
    require(all(value in declared_textures for value in manifest_textures.values()),
            "format-3 Material author references an undeclared Texture: " + section)
    inline_controls = ini.get("Mod", "controls", fallback=(
        "resource" if "ResourceControls" in ini else "ini")) == "ini"
    snapshot_textures = {key: value for key, value in values.items()
                         if key.startswith("texture.")}
    if inline_controls:
        require(not snapshot_textures,
                "INI-owned Material Texture bindings are duplicated in author snapshot: " + section)
    else:
        require(snapshot_textures == manifest_textures,
                "author Material texture bindings differ from mod.ini: " + section)


def _validate_physics_resource(root, relative, section, ini, payload_bytes):
    path = root / relative
    with path.open("rb") as stream:
        header = stream.read(HEADER.size)
        _, _, _, metadata_bytes, _, _ = HEADER.unpack(header)
        metadata = stream.read(metadata_bytes)
        reader = _MetadataReader(metadata)
        require((reader.string(), reader.integer()) == (METADATA_STRUCTURE, 4),
                "format-3 Physics metadata structure differs: " + relative)
        resource_id, resource_file, native_hash = (reader.string() for _ in range(3))
        native_kind, native_bytes = reader.integer(), reader.integer()
        target_count = reader.integer()
        require(target_count <= (len(metadata) - reader.offset) // 16,
                "format-3 Physics target metadata is truncated: " + relative)
        targets = {(reader.string(), reader.string()) for _ in range(target_count)}
        author_bytes, author_hash = reader.integer(), reader.string()
        reader.end()
        require(resource_id == section and resource_file and native_kind == 5 and
                len(native_hash) == len(author_hash) == 64 and
                native_hash.upper() == native_hash and author_hash.upper() == author_hash and
                native_bytes > 0 and author_bytes > 0 and native_bytes + author_bytes == payload_bytes and
                targets,
                "format-3 Physics identity/extents differ from mod.ini: " + section)
        native_digest = hashlib.sha256()
        remaining = native_bytes
        while remaining:
            block = stream.read(min(1024 * 1024, remaining))
            require(block, "format-3 Physics native payload is truncated: " + section)
            native_digest.update(block)
            remaining -= len(block)
        author = stream.read(author_bytes)
    require(native_digest.hexdigest().upper() == native_hash and len(author) == author_bytes and
            hashlib.sha256(author).hexdigest().upper() == author_hash,
            "format-3 Physics native/author checksum differs: " + section)
    require(len(author) >= 28 and author[:8] == b"EFFPHS3\0",
            "format-3 Physics author snapshot header differs: " + section)
    version, document_bytes, skeleton_bytes = struct.unpack_from("<IQQ", author, 8)
    require(version == 1 and document_bytes > 0 and skeleton_bytes > 0 and
            28 + document_bytes + skeleton_bytes == len(author) and
            author[28:36] == b"EFFPHYS\0" and
            author[28 + document_bytes:36 + document_bytes] == b"EFFSKEL\0",
            "format-3 Physics author snapshot dependencies/extents differ: " + section)
    physics_target_bindings(ini, section, targets)


def _parse_dds(path):
    size = path.stat().st_size
    with path.open("rb") as stream:
        header = stream.read(148)
    require(len(header) >= 128 and size >= 128 and header[:4] == b"DDS " and
            struct.unpack_from("<I", header, 4)[0] == 124 and
            struct.unpack_from("<I", header, 76)[0] == 32,
            "DDS header is invalid: " + str(path))
    flags = struct.unpack_from("<I", header, 8)[0]
    # Photoshop writes depth=1 for ordinary 2D DDS without DDSD_DEPTH.
    require(flags & 0x1007 == 0x1007 and not flags & 0x800000 and
            struct.unpack_from("<I", header, 112)[0] == 0 and
            struct.unpack_from("<I", header, 24)[0] <= 1,
            "DDS must be one ordinary 2D texture: " + str(path))
    height, width = struct.unpack_from("<II", header, 12)
    mips = struct.unpack_from("<I", header, 28)[0] or 1
    pixel_flags, fourcc = struct.unpack_from("<II", header, 80)
    offset = 128
    fmt = 0
    if pixel_flags & 4 and fourcc == int.from_bytes(b"DX10", "little"):
        require(len(header) >= 148 and size >= 148,
                "DDS DX10 array/cube/dimension/alpha mode is invalid: " + str(path))
        dimension, misc_flag, array_size, alpha_mode = struct.unpack_from("<4I", header, 132)
        require((dimension, misc_flag, array_size) == (3, 0, 1) and alpha_mode <= 4,
                "DDS DX10 array/cube/dimension/alpha mode is invalid: " + str(path))
        dxgi = struct.unpack_from("<I", header, 128)[0]
        fmt = 4 if dxgi in (28, 29) else 27 if dxgi == 83 else 25 if dxgi in (98, 99) else 0
        offset = 148
    elif pixel_flags & 4 and fourcc in (int.from_bytes(b"ATI2", "little"), int.from_bytes(b"BC5U", "little")):
        fmt = 27
    elif pixel_flags & 0x41 == 0x41 and struct.unpack_from("<5I", header, 88) == (
            32, 0xff, 0xff00, 0xff0000, 0xff000000):
        fmt = 4
    require(fmt in (4, 25, 27), "DDS format is unsupported: " + str(path))
    require(0 < width <= 16384 and 0 < height <= 16384,
            "DDS dimensions are invalid: " + str(path))
    max_mips = max(width, height).bit_length()
    require(0 < mips <= max_mips, "DDS mip count is invalid: " + str(path))
    total = 0
    mip_width, mip_height = width, height
    for _ in range(mips):
        total += (mip_width * mip_height * 4 if fmt == 4 else
                  max(1, (mip_width + 3) // 4) * max(1, (mip_height + 3) // 4) * 16)
        mip_width, mip_height = max(1, mip_width // 2), max(1, mip_height // 2)
    require(offset + total == size, "DDS mip data extent differs: " + str(path))
    return width, height, mips, fmt, offset, total


def _validate_effres(path, expected_kind):
    with path.open("rb") as stream:
        header = stream.read(HEADER.size)
        require(len(header) == HEADER.size, "format-3 resource header is truncated: " + str(path))
        magic, version, kind, metadata_bytes, payload_bytes, digest = HEADER.unpack(header)
        require(magic == MAGIC and version == 3 and kind == expected_kind and
                (metadata_bytes > 0 or expected_kind == 3),
                "format-3 resource envelope differs: " + str(path))
        require(HEADER.size + metadata_bytes + payload_bytes == path.stat().st_size,
                "format-3 resource extent differs: " + str(path))
        metadata = stream.read(metadata_bytes)
    require(len(metadata) == metadata_bytes and hashlib.sha256(metadata).digest() == digest,
            "format-3 resource metadata checksum differs: " + str(path))
    return metadata, payload_bytes


def read_format3_directory(root, native_library=None):
    """Return publication metadata after checking relationships, DDS and envelopes."""
    root = Path(root).resolve()
    ini = configparser.ConfigParser(interpolation=None, delimiters=("=",), strict=True)
    ini.optionxform = str
    with (root / "mod.ini").open(encoding="utf-8-sig") as stream:
        ini.read_file(stream)
    require(ini.get("Mod", "format", fallback="") == "3", "format-3 manifest is absent")
    assembly_version = ini.get("Mod", "assembly_version", fallback=None)
    require(assembly_version in (None, "0", "1"), "unsupported Format 3 assembly version")
    require(ini.has_option("Mod", "id") and ini.get("Mod", "id").strip(), "format-3 Mod id is absent")
    mod_type = ini.get("Mod", "type", fallback="")
    require(mod_type in ("", "effect", "logic"), "format-3 Mod type is invalid")
    for field in ('lua_script', 'lua_enabled', 'lua_scope', 'lua_priority'):
        require(field not in ini['Mod'], 'Lua logic has been replaced by INI controls: ' + field)
    referenced = {"mod.ini"}
    resources = {}
    dds_rows = {}
    source_slots = _source_slots(ini)
    require(mod_type == '' or not source_slots, 'standalone Mod cannot declare SourceSlots')
    for section in ini.sections():
        if section in source_slots:
            continue
        if section.startswith('Replace') and not section.startswith('ReplaceEffect'):
            mesh_lod_targets(ini[section], section)
        if section.startswith("Part"):
            _part_material_scope(ini[section], section, source_slots, assembly_version == "1")
            require(ini[section].get("afterimage", "true") in ("true", "false", "1", "0"),
                    "Format 3 Part afterimage setting is invalid: " + section)
            additive = ini[section].get("additive", "false")
            require(additive in ("true", "false", "1", "0"),
                    "Format 3 Part additive setting is invalid: " + section)
            require(additive in ("true", "1") or not any(k.startswith("source_shape.") for k in ini[section]),
                    "Format 3 Part source shapes require an additive Part: " + section)
            game_skeleton = ini[section].get("game_skeleton")
            if "mesh" not in ini[section]:
                require(ini[section].get("visible", "1") == "1" and game_skeleton and
                        all(key in ("visible", "additive", "game_skeleton") or key.startswith("source_shape.")
                            for key in ini[section]),
                        "invalid Format 3 animation-only Part: " + section)
            if game_skeleton is not None:
                mesh = ini[section].get("mesh", "")
                require(additive in ("true", "1") and identifier(game_skeleton) == game_skeleton and
                        "Skeleton" + game_skeleton in ini and
                        (mesh not in ini or game_skeleton != ini[mesh].get("skeleton")),
                        "Format 3 Part game_skeleton requires an additive Part and a distinct Skeleton: " + section)
        require(not section.startswith(('LuaScript', 'LuaKey')),
                'Lua logic has been replaced by INI controls: ' + section)
        if section.startswith(('Dissolve', 'CharacterSurface')):
            require(mod_type == 'logic', 'global render rules require a functional Mod: ' + section)
            continue
        if section.startswith(('Rule', 'Transition', 'ClothProfile', 'Bone', 'Timeline', 'Collider', 'ChainDriver')):
            require(ini['Mod'].get('controls', 'ini') == 'ini', 'Rules require controls=ini: ' + section)
            continue
        if section.startswith(('Audio', 'RigProfile', 'Variant', 'Stage', 'ActorSlot', 'ActorPrefab', 'ActorPool', 'Contact', 'Anchor')):
            require(ini['Mod'].get('controls', 'ini') == 'ini' and
                    int(ini.get('Mod', 'script_version', fallback='0') or '0') >= 3,
                    'v3 section requires controls=ini and script_version=3: ' + section)
            continue
        if section in ("Mod", "Constants") or section.startswith(("Part", "Replace", "AttachEffect", "Key", "Control", "ShapeControl", "Animation", "MaterialTrack", "Parameter", "Action", "Event", "Binding", "UI", "Hierarchy")):
            continue
        expected_kind = None
        if section.startswith("Mesh"):
            expected_kind = 1
        elif section.startswith(("ShapeAnimation", "MaterialAnimation", "EffectAttachment")):
            if section.startswith("EffectAttachment") and not ini[section].get("path"):
                continue
            expected_kind = 6
        elif section.startswith("Skeleton"):
            expected_kind = 8
        elif section.startswith("Material"):
            expected_kind = 2
        elif section.startswith("Texture"):
            expected_kind = 3
        elif section.startswith("Resource"):
            resource_type = ini[section].get("type", "")
            expected_kind = {"physics": 4, "effect": 5, "controls": 6,
                             "effect-author": 7, "skeleton": 8, "animation-samples": 9,
                             "animation-clip": 10, "audio": 11, "actor-prefab": 12}.get(resource_type)
            if resource_type in ("audio", "actor-prefab"):
                require(int(ini.get('Mod', 'script_version', fallback='0') or '0') >= 3,
                        'Audio/actor-prefab resource requires script_version=3: ' + section)
            require(expected_kind is not None, "format-3 Resource type is invalid: " + section)
        require(expected_kind is not None, "unknown format-3 resource section: " + section)
        path = ini[section].get("path")
        has_prefab_decl = mod_type == 'logic' and any(s.startswith('ActorPrefab') for s in ini.sections())
        if expected_kind == 2 and not path and has_prefab_decl:
            # Standalone Format 3 ActorPrefab Material with texture bindings only (no game template path).
            continue
        if expected_kind == 3 and not path:
            values = ini[section]
            if not has_prefab_decl:
                require(_logical_source_path(values.get("source.path", "")),
                        "DDS Texture requires a logical source template: " + section)
            dds = values.get("dds", "")
            if not dds:
                continue
            candidate = (root / dds).resolve()
            require(dds and root in candidate.parents and candidate.is_file(),
                    "format-3 DDS is missing or escapes Mod: " + dds)
            referenced.add(candidate.relative_to(root).as_posix())
            _parse_dds(candidate)
            continue
        require(path, "format-3 resource path is absent: " + section)
        candidate = (root / path).resolve()
        require(root in candidate.parents and candidate.is_file(), "format-3 resource is missing or escapes Mod: " + path)
        relative = candidate.relative_to(root).as_posix()
        prior = resources.setdefault(relative, expected_kind)
        require(prior == expected_kind, "format-3 resource path has conflicting kinds: " + relative)
        referenced.add(relative)
        dds = ini[section].get("dds")
        if dds:
            candidate = (root / dds).resolve()
            require(root in candidate.parents and candidate.is_file(), "format-3 DDS is missing or escapes Mod: " + dds)
            dds_relative = candidate.relative_to(root).as_posix()
            referenced.add(dds_relative)
            dds_rows[relative] = (dds_relative, section)
    resource_metadata = {}
    texture_semantics = {}
    for relative, kind in resources.items():
        if kind == 10:
            require((root/relative).stat().st_size>=48, "native Animation resource truncated")
            continue
        if kind == 9:
            continue
        if kind == 11:
            size = (root / relative).stat().st_size
            require(0 < size <= 256 * 1024 * 1024, "format-3 Audio file empty or exceeds 256 MiB: " + relative)
            continue
        if kind == 12:
            size = (root / relative).stat().st_size
            require(48 <= size <= 256 * 1024 * 1024, "format-3 ActorPrefab bundle invalid size: " + relative)
            continue
        metadata, payload_bytes = _validate_effres(root / relative, kind)
        resource_metadata[relative] = (metadata, payload_bytes)
    for section in ini.sections():
        if section.startswith("Mesh"):
            skeleton_id = ini[section].get("skeleton", "")
            if skeleton_id:
                require("Skeleton" + skeleton_id in ini and
                        ini["Skeleton" + skeleton_id].get("type") == "skeleton",
                        "format-3 Mesh Skeleton is unresolved: " + section)
        if not section.startswith("Texture"):
            continue
        values = ini[section]
        if not values.get('path') and not values.get('dds'):
            continue  # Pure logical game references have no author pixel input.
        relative = values.get("path", section)
        linear = values.get("linear", "false").lower()
        require(linear in ("true", "false", "1", "0"),
                "format-3 Texture linear setting is invalid: " + section)
        try:
            settings = (values["dds"], linear in ("true", "1"),
                        int(values.get("filter", "1")), int(values.get("wrap", "0")),
                        int(values.get("aniso", "1")), float(values.get("mip_bias", "0")))
        except ValueError as error:
            raise ValueError("format-3 Texture sampling settings are invalid: " + section) from error
        require(0 <= settings[2] <= 2 and 0 <= settings[3] <= 3 and 0 <= settings[4] <= 16 and
                math.isfinite(settings[5]), "format-3 Texture sampling settings are out of range: " + section)
        prior = texture_semantics.setdefault(relative, settings)
        require(prior == settings,
                "format-3 Texture path has conflicting DDS or sampling semantics: " + relative)
    for relative, (dds_relative, section) in dds_rows.items():
        metadata, _ = resource_metadata[relative]
        require(not metadata and resource_metadata[relative][1] > 0,
                "format-3 Texture must contain only a native Texture2D scaffold: " + relative)
        _parse_dds(root / dds_relative)
    skeleton_ownership = {}
    retargets_by_skeleton = {}
    effect_authors = {}
    for section in ini.sections():
        if section.startswith("Material") and not section.startswith(("MaterialTrack", "MaterialAnimation")):
            mat_path = ini[section].get("path", "")
            if mat_path:
                _validate_material_resource(root, mat_path, section, ini,
                                            resource_metadata[mat_path][1])
        elif section.startswith("Resource") and ini[section].get("type") == "physics":
            _validate_physics_resource(root, ini[section]["path"], section, ini,
                                       resource_metadata[ini[section]["path"]][1])
        elif section.startswith("Resource") and ini[section].get("type") == "effect-author":
            effect_authors[section] = _validate_effect_author_resource(
                root, ini[section]["path"], section, resource_metadata[ini[section]["path"]][1])
        elif section.startswith("Skeleton"):
            skeleton_id = section[len("Skeleton"):]
            require(skeleton_id and skeleton_id not in skeleton_ownership,
                    "format-3 Skeleton id is empty or duplicated: " + section)
            relative = ini[section]["path"]
            ownership = _decode_author_skeleton(read_skeleton_resource(
                root, relative, section, resource_metadata[relative][1]), section)
            skeleton_ownership[skeleton_id] = ownership
            retargets = read_skeleton_retargets(ini[section], ownership)
            if retargets:
                retargets_by_skeleton[skeleton_id] = retargets
    for section in ini.sections():
        if section.startswith(("EffectAttachment", "AttachEffect", "ReplaceEffect")):
            author_id = ini[section].get("author", "")
            if ini[section].get('effect'):
                resource = ini[section]['effect']
                require(resource in ini and ini[resource].get('type') == 'effect',
                        'effect resource is unresolved: ' + section)
                author_id = author_id or ini[resource].get('author', '')
            require(author_id in effect_authors,
                    "format-3 EffectAttachment author resource is unresolved: " + section)
            index = ini[section].get('author_mount', '0')
            require(index.isdecimal() and len(index) <= 10 and int(index) < effect_authors[author_id],
                    "format-3 EffectAttachment author mount is unresolved: " + section)

    control_mode = ini.get('Mod', 'controls', fallback='resource' if 'ResourceControls' in ini else 'ini')
    require(control_mode in ('ini', 'resource') and (control_mode == 'ini' or 'ResourceControls' in ini),
            'format-3 controls mode or ResourceControls is invalid')
    if mod_type == 'logic':
        script_v = int(ini.get('Mod', 'script_version', fallback='0') or '0')
        prefab_parts = set()
        has_actor_prefabs = False
        for s in ini.sections():
            if s.startswith('ActorPrefab'):
                has_actor_prefabs = True
                if ini[s].get('parts'):
                    prefab_parts.update(p.strip() for p in ini[s]['parts'].split(',') if p.strip())
        allowed_kinds = {8, 9, 11, 12} | ({1, 2, 3} if has_actor_prefabs else set())
        only_logic_resources = script_v >= 3 and all(kind in allowed_kinds for kind in resources.values())
        non_prefab_parts = [s for s in ini.sections() if s.startswith('Part') and s not in prefab_parts]
        disallowed_sections = any(
            section.startswith(('Replace', 'EffectAttachment', 'AttachEffect')) or
            (section.startswith('Texture') and not has_actor_prefabs)
            for section in ini.sections())
        require(control_mode == 'ini' and (not resources or only_logic_resources) and
                not non_prefab_parts and not disallowed_sections,
                'logic Mod requires inline controls and cannot declare replacement resources')
    if control_mode == 'ini':
        controls = read_controls_ini(root, ini, native_library)
        _validate_bone_pose_routes(ini, skeleton_ownership, retargets_by_skeleton)
        _validate_retarget_animation_ownership(retargets_by_skeleton, controls["animations"])
    files = {path.relative_to(root).as_posix() for path in root.rglob("*") if path.is_file()}
    if mod_type == "effect":
        effect_sections = [section for section in ini.sections()
                           if section.startswith(("EffectAttachment", "AttachEffect", "ReplaceEffect"))]
        forbidden = [section for section in ini.sections()
                     if section.startswith(("Part", "Replace", "ShapeAnimation", "MaterialAnimation", "Skeleton"))
                     and not section.startswith('ReplaceEffect')]
        forbidden.extend(section for section in ini.sections()
                         if section.startswith("Resource") and
                         ini[section].get("type", "") not in
                          {"controls", "effect", "effect-author", "animation-samples", "animation-clip", "audio"})
        require(effect_sections and not forbidden,
                "standalone Format 3 Effect Mod contains character resources or no effects")
    return dict(format=3, modId=ini["Mod"]["id"], modType=mod_type, _files=files)


def _validate_effect_author_resource(root, relative, section, payload_bytes):
    path = root / relative
    with path.open("rb") as stream:
        header = stream.read(HEADER.size)
        _, _, _, metadata_bytes, _, _ = HEADER.unpack(header)
        metadata = stream.read(metadata_bytes)
        reader = _MetadataReader(metadata)
        require((reader.string(), reader.integer()) == (METADATA_STRUCTURE, 7),
                "format-3 Effect author metadata structure differs: " + relative)
        resource_id, resource_file = reader.string(), reader.string()
        author_bytes, author_hash = reader.integer(), reader.string()
        reader.end()
        require(resource_id == section and resource_file and
                author_bytes == payload_bytes and len(author_hash) == 64 and
                author_hash.upper() == author_hash,
                "format-3 Effect author identity/extents differ: " + section)
        author = stream.read(author_bytes)
    require(len(author) == author_bytes and hashlib.sha256(author).hexdigest().upper() == author_hash,
            "format-3 Effect author checksum differs: " + section)
    require(len(author) >= 92 and author[:8] == b"EFFFXA3\0",
            "format-3 Effect author snapshot header differs: " + section)
    version, archive_bytes, state_bytes = struct.unpack_from("<IQQ", author, 8)
    archive_hash, state_hash = author[28:60], author[60:92]
    require(version in (1, 2) and archive_bytes > 0 and state_bytes > 0 and
            archive_bytes + state_bytes == len(author) - 92 and
            hashlib.sha256(author[92:92 + archive_bytes]).digest() == archive_hash and
            hashlib.sha256(author[92 + archive_bytes:]).digest() == state_hash,
            "format-3 Effect author snapshot extents/checksum differ: " + section)
    try:
        state = author[92 + archive_bytes:]
        if version == 2:
            inflater = zlib.decompressobj()
            state = inflater.decompress(state, 256 * 1024 * 1024 + 1)
            require(inflater.eof and not inflater.unused_data and len(state) <= 256 * 1024 * 1024,
                    "format-3 Effect compressed author extent differs: " + section)
        value = json.loads(state.decode("utf-8", "strict"))
    except (UnicodeDecodeError, json.JSONDecodeError, zlib.error) as error:
        raise ValueError("format-3 Effect author document is invalid: " + section) from error
    require(isinstance(value, dict) and value.get("format") == "EFF_EFFECT_AUTHOR3" and
            value.get("version") == version and isinstance(value.get("attachment"), dict) and
            (version == 2 or isinstance(value.get("workspace"), dict)) and
            isinstance(value.get('mounts', []), list) and
            all(isinstance(row, dict) for row in value.get('mounts', [])),
            "format-3 Effect author document structure differs: " + section)
    return 1 + len(value.get('mounts', []))

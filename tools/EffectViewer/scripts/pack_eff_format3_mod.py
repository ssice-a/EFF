#!/usr/bin/env python3
"""Package an EffectViewer native build (--build-eff-effects output) into a standalone EFF Format 3 Mod."""
from __future__ import annotations

import hashlib
import json
from pathlib import Path
import re
import shutil
import sys
import types


def _safe_id(name: str) -> str:
    cleaned = re.sub(r"[^A-Za-z0-9_]+", "_", name).strip("_")
    if not cleaned:
        cleaned = "EffectMod"
    if cleaned[0].isdigit():
        cleaned = "FX_" + cleaned
    return cleaned


def main(argv: list[str]) -> int:
    if len(argv) < 5:
        print("Usage: pack_eff_format3_mod.py <source_efffx> <edits_json> <built_dir> <out_mod_dir> [replacement_prefab]", file=sys.stderr)
        return 2

    source_dir = Path(argv[1]).resolve()
    edits_path = Path(argv[2]).resolve()
    built_dir = Path(argv[3]).resolve()
    out_mod_dir = Path(argv[4]).resolve()
    prefab_arg = argv[5].strip() if len(argv) > 5 else ""

    tools_root = Path(__file__).resolve().parents[2]
    blender_dir = tools_root / "Blender"
    sys.path.insert(0, str(tools_root))
    sys.path.insert(0, str(blender_dir))

    # Mount a lightweight package pointing at Blender + tools so relative imports resolve without bpy
    pkg = types.ModuleType("eff_blender")
    pkg.__path__ = [str(blender_dir), str(tools_root)]
    pkg.__package__ = "eff_blender"
    sys.modules["eff_blender"] = pkg

    import eff_blender.eiem_effect_export as eiem_effect_export
    import eff_blender.eiem_format as eiem_format
    import nativepack.effect_native as effect_native

    effect_meta = json.loads((source_dir / "effect.json").read_text(encoding="utf-8-sig"))
    edits_doc = json.loads(edits_path.read_text(encoding="utf-8-sig"))

    native_build = effect_native.read_native_build(built_dir)
    prefab_path = (prefab_arg or effect_meta.get("prefab") or native_build.get("prefab") or "").replace("\\", "/")
    if not (prefab_path.startswith("assets/") and prefab_path.endswith(".prefab")):
        raise ValueError(f"Invalid replacement prefab path: {prefab_path!r}")

    stem = source_dir.name
    if stem.lower().endswith(".efffx"):
        stem = stem[:-6]
    fx_id = _safe_id(stem)

    attachment = {
        "id": fx_id,
        "label": stem,
        "mode": "replace_game_prefab",
        "replacementPrefab": prefab_path,
        "part": "",
        "bone": "",
        "autoplay": True,
        "keys": [],
        "position": [0, 0, 0],
        "rotation": [0, 0, 0, 1],
        "scale": [1, 1, 1],
        "targetPrefab": prefab_path,
        "rendererPath": "",
        "targetPath": "",
        "targetAsset": "",
        "bones": [],
    }
    workspace = {
        "format": "EFF_EFFECT_WORKSPACE",
        "version": 1,
        "sourceManifestSha256": edits_doc["sourceManifestSha256"],
        "sourceEffectSha256": edits_doc["sourceEffectSha256"],
        "catalog": {},
        "schemas": {},
        "values": {},
    }
    author_data = eiem_format.encode_format3_effect_author(
        source_dir, workspace, attachment, edits_doc
    )

    effect_record = dict(
        attachment,
        build=str(built_dir),
        _native=native_build,
        _source=str(source_dir),
        _authorData=author_data,
    )

    # Clear existing output directory before clean republish so mod ID / files stay consistent
    if out_mod_dir.exists():
        shutil.rmtree(out_mod_dir, ignore_errors=True)
    out_mod_dir.mkdir(parents=True, exist_ok=True)

    eiem_effect_export.publish(out_mod_dir, [effect_record])
    print(f"FORMAT3_MOD_OK: {out_mod_dir}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))

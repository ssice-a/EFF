"""Author-side access to the runtime's control parser; no second interpreter."""
from __future__ import annotations
import ctypes
import io
import json
import os
from pathlib import Path

_libraries = {}
_configured = None


def configure(path):
    global _configured
    _configured = Path(path).resolve()


def _library(library):
    candidates = [library, _configured, os.environ.get('EFF_AUTHOR_ASSETS_DLL'),
                  Path(__file__).with_name('eff_author_assets.dll'),
                  Path(__file__).resolve().parents[2] / 'bin/author-assets/eff_author_assets_format3.dll',
                  Path(__file__).resolve().parents[2] / 'bin/author-assets/eff_author_assets.dll']
    path = next((Path(p).resolve() for p in candidates if p and Path(p).is_file()), None)
    if path is None:
        raise ValueError('Unified INI controls require the current shared eff_author_assets.dll')
    key = str(path)
    if key not in _libraries:
        _libraries[key] = ctypes.CDLL(key)
    return _libraries[key]


def script_version(library=None):
    fn = getattr(_library(library), 'EFF_ControlProgram_ScriptVersion', None)
    if fn is None:
        return 0
    fn.argtypes = []
    fn.restype = ctypes.c_uint
    return fn()


def describe(ini, library=None):
    dll = _library(library)
    fn = getattr(dll, 'EFF_ControlProgram_Describe', None)
    if fn is None:
        raise ValueError('Shared author tools do not support unified INI controls; update local tools')
    fn.argtypes = [ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_size_t]
    fn.restype = ctypes.c_int
    if isinstance(ini, str):
        source = ini.encode('utf-8')
    else:
        stream = io.StringIO()
        ini.write(stream)
        source = stream.getvalue().encode('utf-8')
    capacity = max(65536, len(source) * 4)
    while True:
        response = ctypes.create_string_buffer(capacity)
        status = fn(ctypes.c_char_p(source), len(source), response, capacity)
        if status == 2:
            capacity *= 2
            continue
        text = response.value.decode('utf-8')
        if status:
            raise ValueError(text)
        return json.loads(text)

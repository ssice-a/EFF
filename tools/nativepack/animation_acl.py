"""Bindings for the shared author DLL's ACL codec."""
import ctypes
from functools import lru_cache
import os
from pathlib import Path


@lru_cache(maxsize=8)
def _codec(path):
    library = ctypes.CDLL(str(path))
    try:
        convert = library.EFF_AnimationAcl_Convert
        free = library.EFF_AnimationAcl_Free
    except AttributeError as error:
        raise ValueError('ACL 动画需要新版 EFF 共享作者工具') from error
    convert.argtypes = (ctypes.c_char_p, ctypes.c_size_t, ctypes.c_float,
                        ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(ctypes.c_size_t),
                        ctypes.c_void_p, ctypes.c_size_t)
    convert.restype = ctypes.c_int
    free.argtypes = (ctypes.c_void_p,)
    free.restype = None
    return convert, free


def _convert(data, rate, library):
    repo = Path(__file__).resolve().parents[2]
    candidates = (library, os.environ.get('EFF_AUTHOR_ASSETS_DLL'),
                  repo / 'bin/author-assets/eff_author_assets_format3.dll')
    path = next((Path(p).resolve() for p in candidates if p and Path(p).is_file()), None)
    if path is None:
        raise ValueError('ACL 动画需要 EFF 共享作者工具 eff_author_assets.dll')
    convert, free = _codec(path)
    output, size, error = ctypes.c_void_p(), ctypes.c_size_t(), ctypes.create_string_buffer(1024)
    if convert(data, len(data), rate, ctypes.byref(output), ctypes.byref(size), error, len(error)):
        raise ValueError(error.value.decode('utf-8', 'replace'))
    try:
        return ctypes.string_at(output, size.value)
    finally:
        free(output)


def encode(samples, sample_rate, library):
    return _convert(samples, sample_rate, library)


def decode(samples, library=None):
    return _convert(samples, 0, library)

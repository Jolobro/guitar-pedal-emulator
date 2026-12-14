import ctypes, os, numpy as np, scipy.signal as ss
_lib = ctypes.CDLL(os.path.join(os.path.dirname(os.path.abspath(__file__)), os.environ.get("OXD_LIB", "liboxd.dylib")))
_lib.oxd_param_names.restype = ctypes.c_char_p
NAMES = _lib.oxd_param_names().decode().split(",")
_dp = ctypes.POINTER(ctypes.c_double)
_lib.oxd_run.argtypes = [_dp, _dp, _dp, ctypes.c_int, ctypes.c_double, ctypes.c_int, ctypes.c_int] + [ctypes.c_double]*4
def defaults():
    a = np.zeros(len(NAMES)); _lib.oxd_defaults(a.ctypes.data_as(_dp)); return dict(zip(NAMES, a))
def run(x, sr, clip, voice, g, b, c, t, p, os_=4):
    """knobs on the 0..10 dial scale"""
    arr = np.array([p[n] for n in NAMES], float)
    u = np.ascontiguousarray(ss.resample_poly(x, os_, 1) if os_ > 1 else x, float); y = np.empty_like(u)
    _lib.oxd_run(arr.ctypes.data_as(_dp), u.ctypes.data_as(_dp), y.ctypes.data_as(_dp), len(u), float(sr*os_), clip, voice, g/10, b/10, c/10, t/10)
    return ss.resample_poly(y, 1, os_) if os_ > 1 else y

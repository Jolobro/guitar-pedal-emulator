import ctypes, os, numpy as np, scipy.signal as ss
_lib = ctypes.CDLL(os.path.join(os.path.dirname(__file__), "libtf.dylib"))
_lib.tf_param_names.restype = ctypes.c_char_p
NAMES = _lib.tf_param_names().decode().split(",")
_dp = ctypes.POINTER(ctypes.c_double)
_lib.tf_run.argtypes = [_dp, _dp, _dp, ctypes.c_int, ctypes.c_double, ctypes.c_double, ctypes.c_double, ctypes.c_int]
def defaults():
    a = np.zeros(len(NAMES)); _lib.tf_defaults(a.ctypes.data_as(_dp)); return dict(zip(NAMES, a))
def run(x, sr, drive, voicing, factor, p, os_=4):
    arr = np.array([p[n] for n in NAMES], float)
    u = np.ascontiguousarray(ss.resample_poly(x, os_, 1), float); y = np.empty_like(u)
    _lib.tf_run(arr.ctypes.data_as(_dp), u.ctypes.data_as(_dp), y.ctypes.data_as(_dp), len(u), float(sr*os_), drive, voicing, int(factor))
    return ss.resample_poly(y, 1, os_)

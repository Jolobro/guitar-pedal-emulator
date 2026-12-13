import numpy as np, soundfile as sf, os, glob, re
DIR = "/Users/jonah/Music/Logic/Bounces/Pedal Tests"
TFDIR = os.path.join(DIR, "Tube Factor")
def load(path):
    x, sr = sf.read(path if os.path.isabs(path) else os.path.join(DIR, path), dtype='float64'); return x, sr
def mono(x): return x.mean(axis=1) if x.ndim > 1 else x
def settings():
    out = {}
    for f in sorted(glob.glob(os.path.join(TFDIR, "*.wav"))):
        m = re.search(r"D(\d+) V(\d+) Factor (On|Off)", f)
        out[(int(m[1]), int(m[2]), 1 if m[3] == "On" else 0)] = f
    return out
def db(x): return 20*np.log10(np.maximum(np.abs(x), 1e-12))
def rms(x): return np.sqrt(np.mean(x**2))

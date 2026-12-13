import numpy as np, soundfile as sf, os, glob
DIR = "/Users/jonah/Music/Logic/Bounces/Pedal Tests"
def load(name):
    x, sr = sf.read(name if os.path.isabs(name) else os.path.join(DIR, name), dtype='float64')
    return x, sr
def mono(x): return x.mean(axis=1) if x.ndim > 1 else x
def settings():
    out = {}
    for f in sorted(glob.glob(os.path.join(DIR, "Tech 21 XXL", "Tech 21 XXL *.wav")) + glob.glob(os.path.join(DIR, "Tech 21 XXL *.wav"))):
        tag = os.path.basename(f)[len("Tech 21 XXL "):-4]
        t, w, d = tag.split()
        out[(int(t[1:]), int(w[1:]), int(d[1:]))] = f
    return out
def db(x): return 20*np.log10(np.maximum(np.abs(x), 1e-12))
def rms(x): return np.sqrt(np.mean(x**2))

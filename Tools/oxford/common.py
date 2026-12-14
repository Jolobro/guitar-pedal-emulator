import numpy as np, soundfile as sf, os, glob, re
DIR = "/Users/jonah/Music/Logic/Bounces/Pedal Tests"
REC = "/Users/jonah/Music/Logic/Test Osc Sweeps.logicx/Media/Audio Files"
SKIP = {"Oxford Drive Clip SI Voice 91 B5 C5 T5 G5#01.aif", "Oxford Drive Clip asy Voice 01 B5 C5 T5 G0#01.aif",
        "Oxford Drive Clip Si Voice 88 B5 C5 T10 G10#02.aif",
        "Oxford Drive Clip Si Voice 88 B5 C5 T10 G10#01.aif"}  # #01 duplicates the '01 T10 take
CLIPS = {"si": 0, "led": 1, "asy": 2}
VOICES = {"91": 0, "01": 1, "88": 2}
def load(path):
    x, sr = sf.read(path if os.path.isabs(path) else os.path.join(DIR, path), dtype='float64')
    return (x.mean(axis=1) if x.ndim > 1 else x), sr
def settings():
    """(clip, voice, B, C, T, G) -> path; clip 0 Si 1 LED 2 asy, voice 0 '91 1 '01 2 '88"""
    out = {}
    for f in sorted(glob.glob(os.path.join(REC, "Oxford Drive Clip *.aif"))):
        if os.path.basename(f) in SKIP: continue
        m = re.search(r"Clip (\w+) Voice (\d+) B(\d+) C(\d+) T(\d+) G(\d+)#", f)
        out[(CLIPS[m[1].lower()], VOICES[m[2]], int(m[3]), int(m[4]), int(m[5]), int(m[6]))] = f
    return out
def db(x): return 20*np.log10(np.maximum(np.abs(x), 1e-12))
def rms(x): return np.sqrt(np.mean(x**2))

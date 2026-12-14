"""Fit OxfordDriveCircuit params to the recordings.
usage: fit.py STAGE start.json out.json maxfev"""
import json, sys, time, os, numpy as np, scipy.signal as ss, scipy.optimize as so
from multiprocessing import Pool
from common import *; import oxd_py
sr = 44100; D = 11; OS = int(os.environ.get("OXD_OS", "2"))
c, _ = load("Clean Test Audio.wav")
S = settings()
CH_SWEEP = [(0.0, 0.6), (1.35, 1.55), (2.9, 3.05), (4.9, 5.05)]
CHUNKS = [(a + o, b + o, 's') for o in (0.0, 22.0) for a, b in CH_SWEEP] + \
         [(34.0, 35.0, 'g'), (71.5, 72.5, 'g'), (95.0, 96.0, 'g'), (121.0, 121.2, 't')]
WARM = 0.08
EDGES = 50 * 2 ** (np.arange(0, 28) / 3)
def bands(x):
    f, t, Z = ss.stft(x, sr, nperseg=1024, noverlap=512, boundary=None)
    P = np.abs(Z) ** 2
    return 10 * np.log10(np.array([P[(f >= lo) & (f < hi)].sum(axis=0) for lo, hi in zip(EDGES[:-1], EDGES[1:])]) + 1e-12)
YC = {}
def real_chunks(k):
    if k not in YC:
        y, _ = load(S[k]); YC[k] = [y[int(a*sr):int(b*sr)] for a, b, _ in CHUNKS]
    return YC[k]
def sim_chunks(k, p):
    out = []
    for a, b, kind in CHUNKS:
        w = 0.0 if a == 0.0 else WARM
        i0 = int((a - w)*sr) - D; i1 = int(b*sr) - D
        x = c[max(i0, 0):i1]
        if i0 < 0: x = np.concatenate([np.zeros(-i0), x])
        m = oxd_py.run(x, sr, k[0], k[1], k[5], k[2], k[3], k[4], p, os_=OS)
        out.append(m[int(w*sr):][:int(b*sr) - int(a*sr)])
    return out
def take_err(args):
    k, p = args
    R = real_chunks(k); M = sim_chunks(k, p)
    diffs, waves = [], []
    for (a, b, kind), y, m in zip(CHUNKS, R, M):
        B = bands(y); A = bands(m)
        mask = B > B.max() - 50
        diffs.append((A - B)[mask].ravel())
        if kind in 'gt':
            g = np.dot(m, y) / max(np.dot(m, m), 1e-20)
            waves.append(np.sum((y - g*m)**2) / np.sum(y**2))
    return k, np.concatenate(diffs), float(np.mean(waves))
SPACE = {}  # name: (log10 start factor or value, lo, hi); filled per stage
LOGS = set()
def to_p(v, base):
    p = dict(base)
    for n, x in zip(SPACE, v):
        p[n] = 10**x if n in LOGS else x
    return p
POOL = None; KEYS = []
def evaluate(p, verbose=False):
    res = POOL.map(take_err, [(k, p) for k in KEYS])
    allD = np.concatenate([d for _, d, _ in res]); off = np.median(allD)
    spec = np.mean([np.mean(np.abs(d - off)) for _, d, _ in res])
    wave = np.mean([w for _, _, w in res])
    if verbose:
        for k, d, w in res: print(k, f"spec {np.mean(np.abs(d-off)):.2f} dB  bias {np.mean(d-off):+.2f} dB  wave {w:.3f}")
    return spec + 4*wave, spec, wave, off
STAGES = {
 # name: (param list (log-scaled unless in LIN), take filter)
 'core': (["inputVolts", "C1", "C2", "C3", "R5", "gainTaper", "C5v91", "siIs", "siN", "R8", "C7", "C8", "C9", "bassPot",
           "treblePot", "R10", "C10", "C11", "R11", "C12", "C13", "C14", "contourTaper", "C16v91", "swing"],
          lambda k: k[0] == 0 and k[1] == 0),
 'voice': (["C5v01", "C5v88", "C1v88", "C16v01", "C16v88"], lambda k: k[0] == 0 and k[1] != 0),
 'clip': (["ledIs", "ledN"], lambda k: k[0] != 0),
 'all': (["inputVolts", "C1", "C2", "C3", "R5", "gainTaper", "C5v91", "C5v01", "C5v88", "C1v88", "siIs", "siN", "ledIs", "ledN",
          "R8", "C7", "C8", "C9", "bassPot", "treblePot", "R10", "C10", "C11", "R11", "C12", "C13", "C14", "contourTaper",
          "C16v91", "C16v01", "C16v88", "swing"], lambda k: True),
 'eval': ([], lambda k: True),
}
LIN = {"siN": (1.5, 2.1), "ledN": (1.5, 3.2), "swing": (3.0, 4.2)}
ORIGIN = json.load(open("shred.json"))  # the original Shredmaster values (Aion/Solstice)
# parts with no schematic value to stay near (voice caps, diode saturation currents, levels)
WIDE = {"inputVolts": 30.0, "siIs": 30.0, "ledIs": 1e5, "C5v01": 10.0, "C5v88": 10.0, "C1v88": 10.0,
        "C16v01": 10.0, "C16v88": 10.0}
if __name__ == "__main__":
    stage = sys.argv[1]; names, filt = STAGES[stage]
    base = oxd_py.defaults()
    if len(sys.argv) > 2 and sys.argv[2] and os.path.exists(sys.argv[2]): base.update(json.load(open(sys.argv[2])))
    OUT = sys.argv[3] if len(sys.argv) > 3 else f"fit_{stage}.json"
    maxfev = int(sys.argv[4]) if len(sys.argv) > 4 else 1500
    KEYS = [k for k in sorted(S) if filt(k)]
    for n in names:
        LOGS.add(n) if n not in LIN else None
        v = base[n]
        if n in LIN: SPACE[n] = (v,) + LIN[n]
        elif n in ("gainTaper", "contourTaper"): SPACE[n] = (np.log10(max(v, 1.0)), 0.0, 1.3)
        else:
            # stay near the Shredmaster's real parts: within x/÷ SPAN of the starting (schematic) value
            span = np.log10(WIDE.get(n, 2.2)); o = np.log10(ORIGIN.get(n, v))
            SPACE[n] = (np.clip(np.log10(v), o - span, o + span), o - span, o + span)
    POOL = Pool(11)
    x0 = np.array([s[0] for s in SPACE.values()])
    best = [1e9]; t0 = time.time()
    def save(v, off):
        p = to_p(v, base); p['outputScale'] = base['outputScale'] * 10**(-off/20)
        json.dump({k: float(x) for k, x in p.items()}, open(OUT, "w"), indent=1)
    L, Sp, W, off = evaluate(to_p(x0, base), verbose=True); print(f"start loss {L:.4f} spec {Sp:.2f} dB wave {W:.3f}", flush=True)
    save(x0, off)
    if not names: sys.exit()
    def f(v):
        L, Sp, W, off = evaluate(to_p(v, base))
        if L < best[0]:
            best[0] = L; save(v, off)
            print(f"[{time.time()-t0:6.0f}s] loss {L:.4f} spec {Sp:.2f} dB wave {W:.3f}", flush=True)
        return L
    r = so.minimize(f, x0, method='Powell', bounds=[(s[1], s[2]) for s in SPACE.values()],
                    options=dict(maxfev=maxfev, xtol=1e-3, ftol=1e-4))
    print("done", r.fun)
    base = json.load(open(OUT)); evaluate(base, verbose=True)

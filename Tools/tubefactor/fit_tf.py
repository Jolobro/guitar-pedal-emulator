import json, sys, time, numpy as np, scipy.signal as ss, scipy.optimize as so
from multiprocessing import Pool
from common import *; import tf_py
import os
sr = 44100; DELAY = int(os.environ.get("TF_DELAY", "13")); PAD = int(0.5*sr)
c = np.concatenate([np.zeros(PAD), mono(load("Clean Test Audio.wav")[0])])
S = settings(); Y = {k: mono(load(v)[0]) for k, v in S.items()}
EXW = [(121.0, 0.15), (0.2, 0.3), (1.0, 0.3), (3.0, 0.3), (11.2, 0.3), (12.0, 0.3), (22.5, 0.3)]
EXS = [(34.0, 2.0), (50.0, 2.0), (66.0, 2.0), (80.0, 2.0), (95.0, 2.0), (110.0, 2.0)]
def stft_db(x):
    f, t, Z = ss.stft(x, sr, nperseg=2048, noverlap=1024)
    edges = 60*2**(np.arange(0, 24)/3)
    B = np.array([np.sum(np.abs(Z[(f>=lo)&(f<hi)])**2, axis=0) for lo, hi in zip(edges[:-1], edges[1:])])
    return 10*np.log10(B + 1e-10)
# 'l' prefix = log10 of value, 'f' prefix = log10 factor on default
SPACE = dict(linputVolts=(0.08, -1.5, 1.5), lfactorR=(2.6, 1.5, 3.8), rail1=(10.5, 6.0, 11.5), lknee1=(-1.0, -3.0, 0.5),
             ldriveTaperBase=(1.9, 0.3, 3.0), zenerV=(5.3, 2.0, 9.0), lzenerKnee=(-0.5, -2.5, 0.5),
             fsupply=(0.0, -0.4, 0.3), lgridScale=(-3.7, -6.0, -2.0), gridOnset=(0.0, -1.0, 1.0), fmu=(0.0, -0.2, 0.2),
             loutLowpassHz=(4.3, 3.3, 4.6), fR2=(0.0, -1.0, 1.0), fC15=(0.0, -1.0, 1.0), fC16=(0.0, -1.0, 1.0),
             fC21=(0.0, -1.0, 1.0), fC8=(0.0, -1.0, 1.0), fvoiceSourceR=(0.0, -1.0, 1.0), fRk1=(0.0, -0.7, 0.7), fplateOut1=(0.0, -1.0, 1.0), lfactorC8Extra=(-6.5, -8.0, -3.5))
BASE = tf_py.defaults(); BASE.update(voiceFlipA=1.0, voiceFlipB=0.0)
def to_p(v):
    p = dict(BASE)
    for k, x in zip(SPACE, v):
        if k[0] == 'l' and k[1:] in BASE: p[k[1:]] = 10**x
        elif k[0] == 'f' and k[1:] in BASE: p[k[1:]] = BASE[k[1:]] * 10**x
        else: p[k] = x
    assert all(k in BASE for k in p)
    return p
def sim(k, p, t0, L):
    a = int(t0*sr); n = int(L*sr)
    m = tf_py.run(c[a:a+PAD+n+64], sr, k[0]/10, k[1]/10, k[2], p)[PAD-DELAY:PAD-DELAY+n]
    return m, Y[k][a:a+n]
def loss_one(args):
    k, p = args; lw = []
    for (t0, L) in EXW:
        m, y = sim(k, p, t0, L); g = np.dot(m, y)/max(np.dot(m, m), 1e-20)
        lw.append(('w', np.sum((y-g*m)**2)/np.sum(y**2)))
    for (t0, L) in EXS:
        m, y = sim(k, p, t0, L); A, B = stft_db(m), stft_db(y)
        lw.append(('s', spec_err(A, B)))
    return k, lw
def spec_err(A, B):
    # only bands/frames where the real recording is well above its noise floor (about -85 dB)
    mask = B > (np.max(B) - 45)
    if mask.sum() < 10: return 0.0
    d = (B - A)[mask]
    return float(np.mean(np.abs(d - np.median(d))))
POOL = None
def total(v, verbose=False):
    p = to_p(v); res = POOL.map(loss_one, [(k, p) for k in S])
    W = np.mean([x for _, l in res for (kd, x) in l if kd == 'w'])
    Sp = np.mean([x for _, l in res for (kd, x) in l if kd == 's'])
    if verbose:
        for k, l in res: print(k, " ".join(f"{x:.2f}" for _, x in l))
    return W + Sp/10.0, W, Sp
if __name__ == "__main__":
    POOL = Pool(11)
    OUT = sys.argv[3] if len(sys.argv) > 3 else "fit_tf.json"
    x0 = np.array([s[0] for s in SPACE.values()])
    if len(sys.argv) > 1 and sys.argv[1]:
        saved = json.load(open(sys.argv[1])); x0 = np.array([saved.get(k, SPACE[k][0]) for k in SPACE])
    for a in sys.argv[4:]: kk, vv = a.split('='); x0[list(SPACE).index(kk)] = float(vv)
    bounds = [(s[1], s[2]) for s in SPACE.values()]
    best = [1e9]; t0 = time.time()
    def f(v):
        L, W, Sp = total(v)
        if L < best[0]:
            best[0] = L; json.dump(dict(zip(SPACE, map(float, v))), open(OUT, "w"), indent=1)
            print(f"[{time.time()-t0:6.0f}s] loss {L:.4f}  wave {W:.3f}  spec {Sp:.2f} dB", flush=True)
        return L
    print("start", total(x0, verbose=True), flush=True)
    r = so.minimize(f, x0, method='Powell', bounds=bounds, options=dict(maxfev=int(sys.argv[2]) if len(sys.argv) > 2 else 1500, xtol=1e-3, ftol=1e-5))
    print("done", r.fun); total(r.x, verbose=True)

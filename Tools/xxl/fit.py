import json, sys, time, numpy as np, scipy.signal as ss, scipy.optimize as so
from multiprocessing import Pool
from common import *; import model
sr = 44100; DELAY = 10
TONE = json.load(open('tone_fit.json'))
c = mono(load("Clean Test Audio.wav")[0])
S = settings(); Y = {k: mono(load(v)[0]) for k, v in S.items()}
EXW = [(121.0, 0.15), (0.2, 0.3), (1.0, 0.3), (3.0, 0.3), (11.2, 0.3), (12.0, 0.3), (22.5, 0.3)]   # waveform-matched
EXS = [(34.0, 2.0), (50.0, 2.0), (66.0, 2.0), (80.0, 2.0), (95.0, 2.0), (110.0, 2.0)]                 # spectral-matched (guitar)
def stft_db(x):
    f, t, Z = ss.stft(x, sr, nperseg=2048, noverlap=1024)
    # ~1/3 octave bands 80..12k
    edges = 80*2**(np.arange(0, 22)/3)
    B = np.array([np.sum(np.abs(Z[(f>=lo)&(f<hi)])**2, axis=0) for lo, hi in zip(edges[:-1], edges[1:])])
    return 10*np.log10(B + 1e-10)
# space of fitted params: name -> (init, lo, hi)
SPACE = dict(lg_in=(0.5, -3.0, 2.5), hi1=(3.2, 1.5, 4.4), lo1=(-3.0, -4.4, -0.2), k1=(0.05, 0.005, 2.0),
             hi2=(4.3, 2.5, 4.49), lo2=(-4.3, -4.49, -2.5), k2=(0.05, 0.005, 2.0),
             w_lo=(2.503, 1.0, 4.5), w_hi=(7.83, 4.5, 9.0), w_taper=(1.0, 0.3, 3.0), d_taper=(1.0, 0.2, 8.0),
             fC10=(0.0, -1.0, 1.0), fR9=(0.0, -1.0, 1.0), fR6=(0.0, -1.0, 1.0), fC9=(0.0, -1.0, 1.0), fC6=(0.0, -1.0, 1.0))
def to_p(v):
    p = dict(model.DEFAULT); p.update({k_: v_ for k_, v_ in TONE.items() if k_ != 't5pos'}); p['t_taper'] = 1.0; q = dict(zip(SPACE, v))
    for k, x in q.items():
        if k == 'lg_in': p['g_in'] = 10**x
        elif k == 'lt_res': p['t_res'] = 10**x
        elif k[0] == 'f': p[k[1:]] = model.DEFAULT[k[1:]] * 10**x
        else: p[k] = x
    return p
def loss_one(args):
    k, p = args
    t, w, d = (v/10 for v in k)
    lw = []
    for (t0, L) in EXW + EXS:
        a = int(t0*sr); n = int(L*sr); pad = 4096
        m = model.run(c[a-pad:a+n+pad], sr, t, w, d, p)[pad-DELAY:pad-DELAY+n]; y = Y[k][a:a+n]
        if (t0, L) in EXW:
            g = np.dot(m, y)/max(np.dot(m, m), 1e-20); lw.append(('w', np.sum((y-g*m)**2)/np.sum(y**2)))
        else:
            A, B = stft_db(m), stft_db(y)
            off = np.median(B - A)   # gain-invariant
            lw.append(('s', np.mean(np.abs(B - A - off))))
    return k, lw
POOL = None
def total(v, verbose=False):
    p = to_p(v)
    res = POOL.map(loss_one, [(k, p) for k in S])
    W = np.mean([x for _, l in res for (kind, x) in l if kind == 'w'])
    Sp = np.mean([x for _, l in res for (kind, x) in l if kind == 's'])
    if verbose:
        for k, l in res: print(k, " ".join(f"{x:.2f}" for _, x in l))
    return W + Sp/10.0, W, Sp   # spectral in dB, ~10 dB ~ weight 1
if __name__ == "__main__":
    POOL = Pool(11); OUT = sys.argv[3] if len(sys.argv) > 3 else 'fit_params.json'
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
    print("start", total(x0, verbose=True))
    r = so.minimize(f, x0, method='Powell', bounds=bounds, options=dict(maxfev=int(sys.argv[2]) if len(sys.argv)>2 else 600, xtol=1e-3, ftol=1e-4))
    print(r.x, r.fun); total(r.x, verbose=True)

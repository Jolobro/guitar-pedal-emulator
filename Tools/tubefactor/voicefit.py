import json, itertools, numpy as np, scipy.signal as ss, scipy.optimize as so
from common import *; import tf_py
sr = 44100
S = settings(); Y = {k: mono(load(v)[0]) for k, v in S.items()}
def ratio(x, y, n=4096):
    f, Pxy = ss.csd(x, y, sr, nperseg=n); _, Pxx = ss.welch(x, sr, nperseg=n); return f, Pxy/Pxx
meas = {}
for v in [0, 10]:
    hs = []
    for F in [0, 1]:
        f, h = ratio(Y[(10,5,F)], Y[(10,v,F)]); hs.append(h)
    meas[v] = np.mean(hs, 0)
F = f; sel = (F > 40) & (F < 16000); w = 1/np.sqrt(F[sel])
rng = np.random.default_rng(1); noise = rng.standard_normal(int(1.5*sr)) * 1e-4
NAMES = ['C20','C22','C23','C24','R36','R37','R29','R38','voiceSourceR','outputLoad','R28','R26','C19']
base = tf_py.defaults()
def model_ratio(p):
    out = {}
    y5 = tf_py.run(noise, sr, 0.05, 0.5, 0, p, os_=2)
    for v in [0, 10]:
        yv = tf_py.run(noise, sr, 0.05, v/10, 0, p, os_=2)
        _, h = ratio(y5[sr//4:], yv[sr//4:]); out[v] = h
    return out
def unpack(x, flips):
    p = dict(base); p['voiceFlipA'], p['voiceFlipB'] = flips
    for n, v in zip(NAMES, x): p[n] = base[n]*10**v
    return p
def resid(x, flips):
    m = model_ratio(unpack(x, flips)); r = []
    for v in [0, 10]:
        lr = np.log(meas[v][sel]/m[v][sel]); lr = lr - np.average(lr.real, weights=w)  # remove gain only
        r += [lr.real*w*30, lr.imag*w*30]
    return np.concatenate(r)
best = None
for flips in itertools.product([0, 1], [0, 1]):
    x0 = np.zeros(len(NAMES))
    r = so.least_squares(resid, x0, args=(flips,), bounds=(-1, 1), diff_step=1e-3, max_nfev=200)
    print(flips, "cost", round(r.cost, 3), dict(zip(NAMES, np.round(r.x, 2))), flush=True)
    if best is None or r.cost < best[0].cost: best = (r, flips)
r, flips = best; p = unpack(r.x, flips); m = model_ratio(p)
idx = [np.argmin(abs(F-q)) for q in [50,100,200,300,500,700,1000,2000,3000,5000,10000,15000]]
for v in [0, 10]:
    g = np.exp(np.average(np.log(np.abs(meas[v][sel]/m[v][sel])), weights=w))
    print(f"V{v}/V5 meas ", np.round(db(meas[v][idx]/g), 1)); print(f"       model", np.round(db(m[v][idx]), 1))
    print("  phase meas ", np.round(np.angle(meas[v][idx], deg=True))); print("  phase model", np.round(np.angle(m[v][idx], deg=True)))
json.dump({**{n: float(p[n]) for n in NAMES}, 'voiceFlipA': flips[0], 'voiceFlipB': flips[1]}, open("voice_fit.json", "w"), indent=1)

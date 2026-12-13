import json, numpy as np, scipy.signal as ss, scipy.optimize as so
from common import *; import model, fit
sr = 44100
# measured complex ratios Hx/H10 averaged over all D settings at W5
F = None; meas = {}
for t in [0, 5]:
    acc = []
    for d in [0, 10]:
        ref, x = fit.Y[(10,5,d)], fit.Y[(t,5,d)]
        f, Pxy = ss.csd(ref, x, sr, nperseg=8192); _, Pxx = ss.welch(ref, sr, nperseg=8192)
        acc.append(Pxy/Pxx)
    meas[t] = np.mean(acc, 0); F = f
sel = (F > 40) & (F < 14000)
w = 1/np.sqrt(F[sel])  # roughly log-frequency weighting
def H(p, t, f):
    n, d = model.tone_tf(t, p); s = 2j*np.pi*f
    return np.polyval(n[::-1], s)/np.polyval(d[::-1], s)
NAMES = ['R1','C3','R2','C4','Rtone','Rlevel','t_res','t5pos']
x0 = np.log10([22e3, 4.7e-9, 10e3, 47e-9, 100e3, 100e3, 100, 0.5])
def unpack(x):
    p = dict(model.DEFAULT); v = 10**np.array(x)
    for n_, val in zip(NAMES[:-1], v[:-1]): p[n_] = val
    p['t_taper'] = 1.0
    return p, min(v[-1], 1.0)
def resid(x, verbose=False):
    p, t5 = unpack(x); r = []
    for t, tpos in [(0, 0.0), (5, t5)]:
        model_ratio = H(p, tpos, F[sel]) / H(p, 1.0, F[sel])
        ratio = meas[t][sel] / model_ratio   # should be constant (unknown normalisation gain) 
        lr = np.log(ratio); lr -= np.average(lr, weights=w)   # remove gain + constant phase? phase should be 0 -> keep imag
        lr = lr.real + 1j*np.log(ratio).imag
        r += [lr.real*w*30, lr.imag*w*30]
    return np.concatenate(r)
best = None
for t5 in [0.05, 0.15, 0.3, 0.5, 0.7, 0.85, 0.95]:
    x = x0.copy(); x[-1] = np.log10(t5)
    lb = x0 - 1.0; ub = x0 + 1.0; lb[-1] = -3; ub[-1] = 0; lb[6] = -1; ub[6] = 4
    x[6] = 2
    r = so.least_squares(resid, x, bounds=(lb, ub))
    print(f"t5 start {t5}: cost {r.cost:.4f}  ", dict(zip(NAMES, np.round(10**r.x, 12))))
    if best is None or r.cost < best.cost: best = r
p, t5 = unpack(best.x)
print("BEST", dict(zip(NAMES, 10**best.x)))
for t, tp in [(0, 0.0), (5, t5)]:
    mr = H(p, tp, F)/H(p, 1.0, F)
    i = [np.argmin(abs(F-q)) for q in [50,100,200,500,1000,2000,5000,10000]]
    g = np.median(np.abs(meas[t][sel]/mr[sel]))
    print(f"T{t}: meas", np.round(db(meas[t][i]/g),1), " model", np.round(db(mr[i]),1))
    print("     phase meas", np.round(np.angle(meas[t][i],deg=True)), " model", np.round(np.angle(mr[i],deg=True)))
json.dump(dict(zip(NAMES, map(float, 10**best.x))), open("tone_fit.json","w"), indent=1)

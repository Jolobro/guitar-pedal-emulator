import sys, json, numpy as np, matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
from common import *; import model
sr = 44100; DELAY = 10
c = mono(load("Clean Test Audio.wav")[0])
S = settings(); Y = {k: mono(load(v)[0]) for k, v in S.items()}
# excerpts: (start s, len s)
EX = [(121.0, 0.25), (1.0, 0.5), (12.0, 0.5), (36.0, 3.0), (60.0, 3.0), (95.0, 3.0)]
def excerpt_pairs(p, keys=None):
    res = {}
    for k in (keys or S):
        t, w, d = (v/10 for v in k)
        out = []
        for (t0, L) in EX:
            a = int(t0*sr); n = int(L*sr); pad = 4096
            m = model.run(c[a-pad:a+n+pad], sr, t, w, d, p)[pad-DELAY:pad-DELAY+n]
            out.append((m, Y[k][a:a+n]))
        res[k] = out
    return res
def fit_gain(m, y):
    g = np.dot(m, y)/np.dot(m, m); return g
def esr(m, y):
    g = fit_gain(m, y); return np.sum((y-g*m)**2)/np.sum(y**2)
if __name__ == "__main__":
    p = dict(model.DEFAULT)
    if len(sys.argv) > 1: p.update(json.load(open(sys.argv[1])))
    R = excerpt_pairs(p)
    fig, axes = plt.subplots(len(R), 3, figsize=(16, 2.0*len(R)))
    for ax, (k, pairs) in zip(axes, R.items()):
        e = [esr(m, y) for m, y in pairs]
        print(f"T{k[0]:2d} W{k[1]:2d} D{k[2]:2d} ESR per excerpt:", " ".join(f"{v:5.2f}" for v in e))
        for j, idx in enumerate([0, 1, 3]):
            m, y = pairs[idx]; g = fit_gain(m, y)
            s = slice(2000, 2300) if idx != 3 else slice(20000, 21500)
            ax[j].plot(y[s], 'k', lw=1); ax[j].plot(g*m[s], 'r', lw=1); ax[j].set_title(f"T{k[0]} W{k[1]} D{k[2]} ex{idx}", fontsize=8)
    plt.tight_layout(); plt.savefig("/private/tmp/claude-501/s/939073078348/scratchpad/cmp.png", dpi=55)

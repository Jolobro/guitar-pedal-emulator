import sys, json, numpy as np, matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
from common import *; import model, fit
sr = 44100; c = fit.c
p = fit.to_p([json.load(open("fit_params.json"))[k] for k in fit.SPACE])
a, n = int(40*sr), int(20*sr)
def env(x, w=441): return 20*np.log10(np.sqrt(np.convolve(x**2, np.ones(w)/w, 'same')[::w])+1e-9)
fig, axes = plt.subplots(4, 1, figsize=(16, 12))
axes[0].plot(env(c[a:a+n]), 'b'); axes[0].set_title("clean input env (dBFS)"); axes[0].grid(1)
for ax, k in zip(axes[1:], [(10,5,0), (10,5,10), (5,0,0)]):
    m = model.run(c[a-4096:a+n], sr, *(v/10 for v in k), p)[4096-10:4096-10+n]; y = fit.Y[k][a:a+n]
    g = np.sqrt(np.mean(y**2)/np.mean(m**2))
    ax.plot(env(y), 'k'); ax.plot(env(g*m), 'r'); ax.set_title(str(k)); ax.grid(1)
plt.tight_layout(); plt.savefig("/private/tmp/claude-501/s/939073078348/scratchpad/env.png", dpi=50)

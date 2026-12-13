import sys, json, numpy as np, matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
import fit_tf
from common import *
v = json.load(open(sys.argv[1])) if len(sys.argv) > 1 else {}
p = fit_tf.to_p([v.get(k, s[0]) for k, s in fit_tf.SPACE.items()])
fig, axes = plt.subplots(len(fit_tf.S), 3, figsize=(16, 2.0*len(fit_tf.S)))
for ax, k in zip(axes, fit_tf.S):
    for j, (t0, L, sl) in enumerate([(121.0, .15, slice(2000, 2300)), (1.0, .3, slice(2000, 2300)), (60.0, 3.0, slice(20000, 22000))]):
        m, y = fit_tf.sim(k, p, t0, L); g = np.dot(m, y)/np.dot(m, m)
        ax[j].plot(y[sl], 'k', lw=1); ax[j].plot(g*m[sl], 'r', lw=1); ax[j].set_title(f"D{k[0]} V{k[1]} F{k[2]} t{t0}", fontsize=8)
plt.tight_layout(); plt.savefig("/private/tmp/claude-501/s/939073078348/scratchpad/tfcmp.png", dpi=50)

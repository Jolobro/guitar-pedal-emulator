import numpy as np, matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
from common import *; import fit
sr = 44100; f0, k = 20.0, 1998.0
def t_of(f, start): return start + (f - f0)/k
fig, axes = plt.subplots(4, 3, figsize=(16, 11))
for row, key in enumerate([(10,5,0), (10,5,10), (5,0,0), (5,10,0)]):
    y = fit.Y[key]
    for col, f in enumerate([300, 2000]):
        ax = axes[row, col]
        for start, colr in zip([0, 11, 22], 'brk'):
            a = int(t_of(f, start)*sr); n = int(3*sr/f)
            ax.plot(y[a:a+n], colr, lw=1)
        ax.set_title(f"{key} sweep @{f}Hz  b=-24 r=-12 k=-6"); ax.grid(1)
    ax = axes[row, 2]; a = int(40*sr)
    ax.plot(y[a:a+1500], 'k', lw=1); ax.plot(fit.c[a-10:a+1490]*3, 'g', lw=.7); ax.set_title(f"{key} guitar"); ax.grid(1)
plt.tight_layout(); plt.savefig("/private/tmp/claude-501/s/939073078348/scratchpad/look.png", dpi=50)

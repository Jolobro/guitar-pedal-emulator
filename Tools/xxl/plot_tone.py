import numpy as np, matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
from common import *
S = settings()
fig, axes = plt.subplots(len(S), 2, figsize=(14, 2.0*len(S)))
for ax, (k, v) in zip(axes, S.items()):
    y, sr = load(v); y = mono(y)
    s = y[int(122*sr):int(122*sr)+sr//1]
    ax[0].plot(s[:300]); ax[0].set_title(f"T{k[0]} W{k[1]} D{k[2]} 1kHz -12dBFS"); ax[0].grid(1)
    sp = np.abs(np.fft.rfft(s*np.blackman(len(s)))); sp = db(sp/sp.max())
    h = [sp[1000*i] for i in range(1, 21)]
    ax[1].bar(range(1,21), np.array(h)+100, bottom=-100); ax[1].set_ylim(-100,0); ax[1].grid(1)
    print(f"T{k[0]:2d} W{k[1]:2d} D{k[2]:2d} harmonics dB:", " ".join(f"{x:5.0f}" for x in h[:12]))
plt.tight_layout(); plt.savefig("/private/tmp/claude-501/s/939073078348/scratchpad/tone.png", dpi=60)

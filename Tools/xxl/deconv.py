import json, numpy as np, scipy.signal as ss, matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
from common import *; import fit, model
sr = 44100; f0, k = 20.0, 1998.0
p = fit.to_p([json.load(open("fitA.json"))[q] for q in fit.SPACE])
def Htone(t, f):
    n, d = model.tone_tf(t, p); s = 2j*np.pi*f
    return np.polyval(n[::-1], s)/np.polyval(d[::-1], s)
# validate tone model ratio vs measured
f = np.array([100, 300, 1000, 3000, 10000.])
print("model T5/T10 dB:", np.round(db(Htone(.5,f)/Htone(1,f)),1), " T0/T10:", np.round(db(Htone(0,f)/Htone(1,f)),1))
def undo(y, t):
    N = len(y); F = np.fft.rfftfreq(N, 1/sr); Yf = np.fft.rfft(y)
    H = Htone(t, np.maximum(F, 1)); H[0] = H[1]
    lp = 1/(1+(F/12000)**8)
    return np.fft.irfft(Yf/H*lp, N)
fig, axes = plt.subplots(4, 2, figsize=(14, 10))
for row, key in enumerate([(5,0,0), (5,0,10), (5,10,0), (5,5,0)]):
    v = undo(fit.Y[key][:int(33*sr)], key[0]/10)
    for col, fq in enumerate([300, 2000]):
        ax = axes[row, col]
        for start, colr in zip([0, 11, 22], 'brk'):
            a = int((start + (fq - f0)/k)*sr); n = int(3*sr/fq)
            ax.plot(v[a:a+n], colr, lw=1)
        ax.set_title(f"pre-tone estimate {key} @{fq}"); ax.grid(1)
plt.tight_layout(); plt.savefig("/private/tmp/claude-501/s/939073078348/scratchpad/deconv.png", dpi=50)

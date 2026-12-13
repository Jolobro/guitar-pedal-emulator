import numpy as np, scipy.signal as ss
from common import *
c, sr = load("Clean Test Audio.wav"); c = mono(c)
r, _ = load("Clean Test Audio ReAmped.wav"); r = mono(r)
for name, y in [("reamped", r)] + [(k, mono(load(v)[0])) for k, v in settings().items()]:
    pk = np.max(np.abs(y)); n = np.sum(np.abs(y) > pk*0.999)
    print(name, "samples within 0.1% of peak:", n, " DC:", f"{np.mean(y):.2e}")
# clean->reamped transfer
f, Pxy = ss.csd(c[:-11], r[11:], sr, nperseg=8192)
_, Pxx = ss.welch(c[:-11], sr, nperseg=8192)
_, Cxy = ss.coherence(c[:-11], r[11:], sr, nperseg=8192)
H = Pxy/Pxx
for fq in [20, 30, 50, 80, 100, 200, 500, 1000, 2000, 5000, 10000, 15000, 18000, 20000]:
    i = np.argmin(abs(f-fq)); print(f"{fq:6d} Hz  |H| {db(abs(H[i])):6.2f} dB  phase {np.angle(H[i],deg=True):7.1f}  coh {Cxy[i]:.4f}")

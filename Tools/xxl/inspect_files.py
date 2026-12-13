import numpy as np, scipy.signal as ss
from common import *
clean, sr = load("Clean Test Audio.wav")
print("clean ch diff max:", np.max(np.abs(clean[:,0]-clean[:,1])))
c = mono(clean)
files = ["Clean Test Audio ReAmped.wav"] + list(settings().values())
seg = slice(int(10*sr), int(40*sr))
for f in files:
    y, _ = load(f)
    chd = np.max(np.abs(y[:,0]-y[:,1]))
    y = mono(y)
    # latency via xcorr on a segment
    a = c[seg]; b = y[seg]
    n = 1 << 21
    xc = np.fft.irfft(np.fft.rfft(b, n) * np.conj(np.fft.rfft(a, n)), n)
    lag = int(np.argmax(np.abs(xc[:2000]))) if np.argmax(np.abs(np.r_[xc[:2000], xc[-2000:]]))<2000 else -(4000-int(np.argmax(np.abs(np.r_[xc[:2000], xc[-2000:]]))))
    sign = np.sign(xc[lag])
    print(f"{f:40s} peak {db(np.max(np.abs(y))):6.1f} dBFS  rms {db(rms(y)):6.1f}  lag {lag:4d} sign {sign:+.0f} chdiff {chd:.3g}")
print("clean peak", db(np.max(np.abs(c))), "rms", db(rms(c)))
# activity map of clean (1s blocks)
blk = [db(rms(c[i:i+sr])) for i in range(0, len(c)-sr, sr)]
print("clean 1s-block rms:", " ".join(f"{v:.0f}" for v in blk))

import numpy as np
from common import *
c, sr = load("Clean Test Audio.wav"); c = mono(c); print("sr", sr, "len", len(c)/sr)
seg = slice(int(40*sr), int(70*sr))
for k, f in settings().items():
    y, s2 = load(f); y = mono(y)
    a, b = c[seg], y[seg]; n = 1 << 22
    xc = np.fft.irfft(np.fft.rfft(b, n)*np.conj(np.fft.rfft(a, n)), n)
    w = np.r_[xc[-200:], xc[:200]]; i = np.argmax(np.abs(w)); lag = i-200
    pk = np.max(np.abs(y))
    # 1k tone harmonics
    t = y[int(121*sr):int(122*sr)]; S = np.abs(np.fft.rfft(t*np.blackman(len(t)))); h = db(S[[1000*i for i in range(1,8)]]/S[1000])
    print(f"D{k[0]:2d} V{k[1]:2d} F{k[2]} sr{s2} peak {db(pk):5.1f} rms {db(rms(y)):6.1f} lag {lag:4d} sign {np.sign(w[i]):+.0f}  1k harm: " + " ".join(f"{v:4.0f}" for v in h[1:]))

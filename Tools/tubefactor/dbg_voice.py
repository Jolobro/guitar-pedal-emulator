import numpy as np, scipy.signal as ss
from common import *; import tf_py
sr = 44100; p = tf_py.defaults(); p['voiceFlipA'] = 1; p['voiceFlipB'] = 0
rng = np.random.default_rng(1); noise = rng.standard_normal(4*sr)*1e-4
f0 = [50,100,200,300,500,700,1000,2000,3000,5000,10000,15000]
def ratio(x, y):
    f, Pxy = ss.csd(x, y, sr, nperseg=4096); _, Pxx = ss.welch(x, sr, nperseg=4096); return f, Pxy/Pxx
y5 = tf_py.run(noise, sr, 0.05, 0.5, 0, p)
for v in [0, 1]:
    yv = tf_py.run(noise, sr, 0.05, v, 0, p); f, h = ratio(y5[sr:], yv[sr:])
    i = [np.argmin(abs(f-q)) for q in f0]; h = h/abs(h[i[6]])
    print(f"C++ V{int(v*10)}/V5:", " ".join(f"{x:5.1f}" for x in db(h[i])))
f, h = ratio(noise[sr:], y5[sr:]); i = [np.argmin(abs(f-q)) for q in f0]
print("C++ abs V5 (whole chain):", " ".join(f"{x:5.1f}" for x in db(h[i]/abs(h[i[6]]))))

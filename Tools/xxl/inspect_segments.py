import numpy as np
from common import *
c, sr = load("Clean Test Audio.wav"); c = mono(c)
for t0 in [0.5, 5, 9.5, 11.5, 16, 22.5, 27, 31.5, 33, 121.5, 124]:
    s = c[int(t0*sr):int(t0*sr)+8192]
    S = np.abs(np.fft.rfft(s*np.hanning(len(s))))
    f = np.fft.rfftfreq(len(s), 1/sr)
    top = np.argsort(S)[-3:][::-1]
    cf = np.sum(f*S**2)/np.sum(S**2)
    print(f"t={t0:6.1f} rms {db(rms(s)):6.1f} peak {db(np.max(np.abs(s))):6.1f} crest {db(np.max(np.abs(s))/rms(s)):5.1f} topf {f[top].round(0)} centroid {cf:7.0f}")
# find exact segment boundaries
env = np.abs(c)
nz = np.where(env > 1e-4)[0]
d = np.diff(nz); gaps = np.where(d > sr*0.2)[0]
print("active start", nz[0]/sr, "gaps at:", [(nz[g]/sr, nz[g+1]/sr) for g in gaps])

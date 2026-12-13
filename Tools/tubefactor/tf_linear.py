import numpy as np, scipy.signal as ss
from common import *
sr = 44100
c = mono(load("Clean Test Audio.wav")[0]); S = settings(); Y = {k: mono(load(v)[0]) for k, v in S.items()}
FR = [30,50,80,100,150,200,300,500,700,1000,1500,2000,3000,4000,5000,7000,10000,15000]
def tf(x, y, n=8192):
    f, Pxy = ss.csd(x, y, sr, nperseg=n); _, Pxx = ss.welch(x, sr, nperseg=n); _, C = ss.coherence(x, y, sr, nperseg=n)
    return f, Pxy/Pxx, C
def show(label, f, H, C, ref=1000):
    g = np.abs(H[np.argmin(abs(f-ref))])
    print(f"{label:22s}" + " ".join(f"{q}:{db(abs(H[np.argmin(abs(f-q))])/g):5.1f}({C[np.argmin(abs(f-q))]:.2f})" for q in FR))
# clean-ish: D1 V5 F0 vs input, using guitar + low-level sweep
for k in [(1,5,0),(1,5,1)]:
    f, H, C = tf(c, Y[k]); show(f"in->D1V5F{k[2]}", f, H, C)
    ph = np.angle(H[[np.argmin(abs(f-q)) for q in FR]] * np.exp(2j*np.pi*np.array(FR)*12/sr), deg=True)
    print("   phase (after 12-sample delay):", " ".join(f"{p:5.0f}" for p in ph))
for F in [0, 1]:
    for v in [0, 10]:
        f, H, C = tf(Y[(10,5,F)], Y[(10,v,F)]); show(f"V{v}/V5 D10 F{F}", f, H, C)
f, H, C = tf(Y[(10,5,0)], Y[(10,5,1)]); show("F1/F0 D10 V5", f, H, C)

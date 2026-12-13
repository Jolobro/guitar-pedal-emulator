import numpy as np, scipy.signal as ss
from common import *
S = settings(); sr = 44100
Y = {k: mono(load(v)[0]) for k, v in S.items()}
fr = [50,100,200,300,500,700,1000,1500,2000,3000,4000,5000,7000,10000,15000]
for d in [0, 10]:
    ref = Y[(10,5,d)]
    for t in [0, 5]:
        x = Y[(t,5,d)]
        f, Pxy = ss.csd(ref, x, sr, nperseg=4096); _, Pxx = ss.welch(ref, sr, nperseg=4096)
        _, C = ss.coherence(ref, x, sr, nperseg=4096)
        H = Pxy/Pxx
        print(f"D{d} T{t}/T10:", " ".join(f"{fq}:{db(abs(H[np.argmin(abs(f-fq))])):.1f}({C[np.argmin(abs(f-fq))]:.2f})" for fq in fr))

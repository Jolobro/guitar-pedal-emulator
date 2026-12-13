import numpy as np, scipy.signal as ss
import fit_tf, tf_py
from common import *
sr = 44100; c = fit_tf.c[fit_tf.PAD:]
p = fit_tf.to_p([s[0] for s in fit_tf.SPACE.values()])
FR = [50,80,100,150,200,300,500,700,1000,1500,2000,3000,5000,7000,10000,15000]
def tf(x, y):
    f, Pxy = ss.csd(x, y, sr, nperseg=8192); _, Pxx = ss.welch(x, sr, nperseg=8192); return f, Pxy/Pxx
seg = slice(int(33*sr), int(119*sr))
m = tf_py.run(c[seg]*0.05, sr, 0.1, 0.5, 0, p)  # small level -> linear
f, Hm = tf(c[seg], m); f, Hr = tf(c[seg], fit_tf.Y[(1,5,0)][seg])
i = [np.argmin(abs(f-q)) for q in FR]
Hr = Hr*np.exp(2j*np.pi*f*10/sr)
for name, H in [("real", Hr), ("model", Hm)]:
    g = abs(H[i[8]])
    print(f"{name:6s} mag", " ".join(f"{db(abs(H[j])/g):5.1f}" for j in i))
    print(f"{name:6s} ph ", " ".join(f"{np.angle(H[j]/H[i[8]]*abs(H[i[8]])/H[i[8]]*H[i[8]]/abs(H[i[8]]), deg=True):5.0f}" for j in i))

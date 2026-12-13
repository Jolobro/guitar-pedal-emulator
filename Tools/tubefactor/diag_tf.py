import sys, json, numpy as np
import fit_tf, tf_py
from common import *
sr = 44100; c = fit_tf.c[fit_tf.PAD:]
v = json.load(open(sys.argv[1])); p = fit_tf.to_p([v.get(k, s[0]) for k, s in fit_tf.SPACE.items()])
a, n = int(33*sr), int(86*sr)
edges = 60*2**(np.arange(0, 24)/3)
print("band Hz:        " + " ".join(f"{e:5.0f}" for e in edges[:-1:2]))
for k in fit_tf.S:
    m = tf_py.run(c[a-4096:a+n], sr, k[0]/10, k[1]/10, k[2], p)[4096-fit_tf.DELAY:4096-fit_tf.DELAY+n]; y = fit_tf.Y[k][a:a+n]
    A, B = fit_tf.stft_db(m), fit_tf.stft_db(y); d = B - A; mask = B > np.max(B) - 45; d -= np.median(d[mask]); d = np.where(mask, d, np.nan)
    la, lb = 10*np.log10(np.mean(10**(A/10),0)), 10*np.log10(np.mean(10**(B/10),0)); act = lb > lb.max()-40
    print(f"D{k[0]:2d}V{k[1]:2d}F{k[2]} diff: " + " ".join(f"{x:5.1f}" for x in np.nanmean(d,1)[::2]) + f"  dyn slope {np.polyfit(la[act], lb[act], 1)[0]:.2f}")

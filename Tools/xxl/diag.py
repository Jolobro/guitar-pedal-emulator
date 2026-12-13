import sys, json, numpy as np
from common import *; import model, fit
sr = 44100; c = fit.c
p = fit.to_p([json.load(open(sys.argv[1]))[k] for k in fit.SPACE]) if len(sys.argv) > 1 else fit.to_p([s[0] for s in fit.SPACE.values()])
a, n = int(33*sr), int(86*sr)
edges = 80*2**(np.arange(0, 22)/3)
print("band Hz:      " + " ".join(f"{e:5.0f}" for e in edges[:-1:2]))
for k in fit.S:
    t, w, d = (v/10 for v in k)
    m = model.run(c[a-4096:a+n], sr, t, w, d, p)[4096-10:4096-10+n]; y = fit.Y[k][a:a+n]
    A, B = fit.stft_db(m), fit.stft_db(y)
    diff = B - A; diff -= np.median(diff)
    # level-dependence: correlation of real frame loudness vs model frame loudness
    la, lb = 10*np.log10(np.mean(10**(A/10),0)), 10*np.log10(np.mean(10**(B/10),0))
    act = lb > lb.max()-40
    slope = np.polyfit(la[act], lb[act], 1)[0]
    print(f"T{k[0]:2d}W{k[1]:2d}D{k[2]:2d} diff: " + " ".join(f"{v:5.1f}" for v in np.mean(diff,1)[::2]) + f"  dyn slope real/model {slope:.2f}")

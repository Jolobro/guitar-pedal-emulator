import sys, time, json
from multiprocessing import Pool
from common import *; import oxd_py, sweep
sr = 44100; c = sweep.c; D = sweep.DELAY
p = oxd_py.defaults()
if len(sys.argv) > 1 and sys.argv[1]: p.update(json.load(open(sys.argv[1])))
S = settings()
sel = sys.argv[2] if len(sys.argv) > 2 else "all"
keys = [k for k in sorted(S) if sel == "all" or eval(sel)]
xin = np.concatenate([np.zeros(D), c[:int(33*sr)]])
def one(k):
    m = oxd_py.run(xin, sr, k[0], k[1], k[5], k[2], k[3], k[4], p, os_=2)
    y, _ = load(S[k]); out = []
    for lv in [0, 2]:
        r = sweep.resp(y, lv); rm = sweep.resp(m, lv)
        out.append(f"{str(k):20s}{lv} " + " ".join(f"{v:6.1f}" for v in r))
        out.append(f"{'  model-real':20s}{lv} " + " ".join(f"{v:6.1f}" for v in rm - r))
    return "\n".join(out)
if __name__ == "__main__":
    print(" "*22 + " ".join(f"{f:>6d}" for f in sweep.FREQS))
    with Pool(11) as P:
        for s in P.map(one, keys): print(s)

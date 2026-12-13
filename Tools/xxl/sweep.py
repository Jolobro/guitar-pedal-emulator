import sys, json, numpy as np, scipy.signal as ss
from common import *; import model, fit
sr = 44100; c = fit.c
STARTS = [0.0, 11.0, 22.0]; LEN = 10.0
seg = c[int(0*sr):int(10*sr)]
ph = np.unwrap(np.angle(ss.hilbert(seg))); fi = np.diff(ph)*sr/(2*np.pi)
t = np.arange(len(fi))/sr; k, f0 = np.polyfit(t[sr:-sr], fi[sr:-sr], 1)
print("sweep f(t) = %.2f + %.2f t" % (f0, k))
def fund_env(y, start):
    """Demodulate fundamental of sweep: multiply by conj exp of sweep phase, lowpass."""
    n = int(LEN*sr); tt = np.arange(n)/sr
    phase = 2*np.pi*(f0*tt + 0.5*k*tt**2)
    seg = y[int(start*sr)+10:int(start*sr)+10+n]
    out = []
    for h in [1, 2, 3]:
        z = seg*np.exp(-1j*h*phase)
        b = ss.firwin(2001, 60, fs=sr); z = ss.filtfilt(b, [1], z)
        out.append(2*np.abs(z))
    return np.array(out)
FREQS = [300, 500, 800, 1200, 2000, 3000, 5000, 8000]
def idx(f): return int((f - f0)/k*sr)
def report(name, y):
    E = [fund_env(y, s) for s in STARTS]
    row = []
    for f in FREQS:
        i = idx(f)
        comp = [20*np.log10(E[j][0][i]/E[2][0][i]) for j in range(2)]  # rel to -6 dBFS level
        row.append(f"{f}:{comp[0]:5.1f}/{comp[1]:4.1f} h2 {20*np.log10(E[1][1][i]/E[1][0][i]):4.0f}")
    print(f"{name:14s}", " | ".join(row))
if __name__ == "__main__":
    print("columns: freq: fund(-24 sweep) re -6 sweep / fund(-12) re -6 ; h2 re fund at -12")
    report("clean", c)
    for kk in fit.S: report(f"real {kk}", fit.Y[kk])
    p = fit.to_p([json.load(open("fit_params.json"))[q] for q in fit.SPACE])
    for kk in [(10,5,0),(10,5,10),(5,0,0),(5,10,10)]:
        for lg in [-1.5, -1.0, -0.5, 0.0, 1.0]:
            p['g_in'] = 10**lg
            y = np.zeros_like(c[:int(33*sr)]); y[10:] = model.run(c[:int(33*sr)], sr, *(v/10 for v in kk), p)[:-10]
            report(f"m{kk} {lg}", y)

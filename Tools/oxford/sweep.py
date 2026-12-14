import numpy as np, scipy.signal as ss
from common import *
sr = 44100; DELAY = 11
c, _ = load('Clean Test Audio.wav')
seg = c[:int(10*sr)]
ph = np.unwrap(np.angle(ss.hilbert(seg))); fi = np.diff(ph)*sr/(2*np.pi)
t = np.arange(len(fi))/sr; K, F0 = np.polyfit(t[sr:-sr], fi[sr:-sr], 1)
STARTS = [0.0, 11.0, 22.0]; LEN = 10.0
def env(y, start, h=1, delay=DELAY):
    n = int(LEN*sr); tt = np.arange(n)/sr
    phase = 2*np.pi*(F0*tt + 0.5*K*tt**2)
    s = y[int(start*sr)+delay:int(start*sr)+delay+n]
    z = s*np.exp(-1j*h*phase)
    b = ss.firwin(2001, 40, fs=sr); z = ss.filtfilt(b, [1], z)
    return 2*np.abs(z)
FREQS = [40, 60, 80, 100, 150, 200, 300, 500, 700, 1000, 1500, 2000, 3000, 4000, 5000, 7000, 10000]
def idx(f): return int((f - F0)/K*sr)
def resp(y, level=0, h=1):
    """dB gain of harmonic h relative to the clean input at each FREQS (sweep 'level' 0/1/2)."""
    E = env(y, STARTS[level], h); C = env(c, STARTS[level], 1, 0)
    return np.array([20*np.log10(E[idx(f)]/C[idx(f)]) for f in FREQS])
if __name__ == "__main__":
    S = settings()
    print("F0 K", F0, K)
    print(" "*22 + " ".join(f"{f:>6d}" for f in FREQS))
    for k in sorted(S):
        y, _ = load(S[k])
        for lv in [0, 2]:
            r = resp(y, lv)
            print(f"{str(k):20s}{lv} " + " ".join(f"{v:6.1f}" for v in r))

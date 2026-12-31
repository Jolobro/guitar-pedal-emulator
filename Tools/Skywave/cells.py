# Averages over the paper's grid (64 speeds up to 7.6 Hz x 10 intensities) against table 1, for all four cells.
import numpy as np
from scipy.optimize import brentq
vb, ampMax, tau, q, kR1, rMin1, _ = np.load('lampfit.npy'); tau*=1e-3
speeds = np.linspace(.12, 7.6, 32); ints = np.linspace(1, 10, 10)
S, I = np.meshgrid(speeds, ints)
def grid(kR, rMin, rDark, n=600, cycles=3):
    dt = 1/(S*n); a = 1-np.exp(-dt/tau); T = np.full(S.shape, vb); G = np.full(S.shape, 1/3e5)
    tot = 0; lo = 1e12; hi = 0; cnt = 0
    for c in range(cycles):
        for i in range(n):
            v = np.clip(vb+ampMax*(I/10)*np.sin(2*np.pi*i/n), 0, 1)
            T = T+a*(v-T); Gss = T**q/rMin+1/rDark
            G = (G+dt*kR*Gss*Gss)/(1+dt*kR*G)
            if c == cycles-1:
                R = 1/G; tot += R.mean(); cnt += 1; lo = min(lo, R.min()); hi = max(hi, R.max())
    return tot/cnt, lo, hi
table = [(405e3,12.7e3,2.79e6),(233e3,6.86e3,2.59e6),(290e3,7.69e3,3.32e6),(240e3,6.22e3,4.16e6)]
print('cell 1 as fitted (speeds and depths it never saw):', [f'{v/1e3:.1f}k' for v in grid(kR1*1e6, rMin1*1e3, 3.0e6)], ' paper', [f'{v/1e3:.1f}k' for v in table[0]])
for n,(avg,lo,hi) in enumerate(table):
    rDark = hi*1.06
    rMin = rMin1*1e3*lo/12.7e3
    f = lambda lk: grid(np.exp(lk), rMin, rDark)[0]-avg
    try: k = np.exp(brentq(f, np.log(5e5), np.log(6e7), xtol=.01))
    except ValueError as e: k = np.nan; print('no root', f(np.log(5e5)), f(np.log(6e7)))
    a,l,h = grid(k, rMin, rDark)
    for _ in range(4):          # let the brightest value land on the measured minimum
        rMin *= lo/l; k = np.exp(brentq(lambda lk: grid(np.exp(lk), rMin, rDark)[0]-avg, np.log(5e5), np.log(6e7), xtol=.01)); a,l,h = grid(k, rMin, rDark)
    print(f'cell {n+1}: kR {k/1e6:6.2f}M/s  rMin {rMin/1e3:6.3f}k  rDark {rDark/1e6:5.2f}M  ->  avg {a/1e3:5.0f}k (paper {avg/1e3:.0f}k)  min {l/1e3:5.2f}k ({lo/1e3:.2f}k)  max {h/1e6:4.2f}M ({hi/1e6:.2f}M)')

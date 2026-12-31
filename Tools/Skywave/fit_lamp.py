# Fits a small lamp + photocell model to LDR 1 at 4 Hz, read off figure 8 of the DAFx-19 paper.
import numpy as np
from scipy.optimize import least_squares
smp = np.array([0,2,3.3,4.2,5.25,6.1,7.2,8.2, 34.5,36.7,39.7,43.9,48,54,58.5,62,64])
res = np.array([1.162,1.07,.89,.65,.41,.21,.096,.045, .114,.20,.31,.476,.67,.99,1.144,1.21,1.2])*1e6
F, N = 4.0, 1024
def sim(vb, amp, tau, q, kR, rMin, rDark, f=F, cycles=5, n=N):
    dt = 1/(f*n); T = vb; G = 1/3e5; out = np.zeros(n); lamp = np.zeros(n)
    a = 1-np.exp(-dt/tau)
    for c in range(cycles):
        for i in range(n):
            v = min(max(vb+amp*np.sin(2*np.pi*i/n), 0), 1.0)
            T += a*(v-T)
            Gss = T**q/rMin + 1/rDark
            G = (G+dt*kR*Gss*Gss)/(1+dt*kR*G)
            out[i] = 1/G; lamp[i] = T
    return out, lamp
def align(R):                       # the paper starts each cycle at the highest resistance
    return np.roll(R, -int(np.argmax(R)))
def unpack(p): return dict(vb=p[0], amp=p[1], tau=p[2]*1e-3, q=p[3], kR=p[4]*1e6, rMin=p[5]*1e3, rDark=p[6]*1e6)
def err(p):
    d = unpack(p); R, _ = sim(**d, cycles=3, n=512)
    R = align(R); i = np.arange(len(R))/len(R)*64
    # the figure's peak sits near sample 62..64
    best = None
    for sh in (-2,-1,0,1,2):
        m = np.interp((smp+sh)%64, i, R, period=64)
        e = np.r_[(m-res)/2e5, 1.2*np.log(m/res)]
        if best is None or (e**2).sum() < (best**2).sum(): best = e
    d1 = dict(d); d1['amp'] = d['amp']*.1
    R1,_ = sim(**d1, cycles=3, n=512)
    return np.r_[best, 6*np.log(np.exp(np.log(R1).mean())/2.84e5), 3*np.log(R.min()/14e3)]
best = None
for x0 in ([.35,.6,15,2.5,11,12,4],[.3,.7,25,3,11,10,5],[.45,.55,30,4,9,12,6],[.25,.5,10,2,12,12,4]):
    r = least_squares(err, x0, bounds=([.05,.1,2,.8,3,4,2.5],[.7,1.2,80,8,30,25,30]), diff_step=1e-3)
    print(round(r.cost,3), np.round(r.x,3))
    if best is None or r.cost < best.cost: best = r
d = unpack(best.x); print(d)
R,_ = sim(**d); R = align(R); i = np.arange(N)/N*64
for s,v in zip(smp,res): print(f'{s:5.1f}  paper {v/1e3:7.0f}k   model {np.interp(s,i,R,period=64)/1e3:7.0f}k')
print('min', R.min(), 'max', R.max())
np.save('lampfit.npy', best.x)  # cells.py goes on from here

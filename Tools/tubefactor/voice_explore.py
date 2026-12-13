import numpy as np
from common import db
f = np.array([50,100,200,300,500,700,1000,2000,3000,5000,10000,15000.])
def solve(elems, nn, inp, Rs, out, s):
    Y = np.zeros((nn, nn), complex); I = np.zeros(nn, complex)
    def st(a, b, y):
        if a: Y[a-1,a-1] += y
        if b: Y[b-1,b-1] += y
        if a and b: Y[a-1,b-1] -= y; Y[b-1,a-1] -= y
    for (a, b, kind, v) in elems: st(a, b, 1/v if kind == 'R' else s*v)
    st(inp, 0, 1/Rs); I[inp-1] = 1/Rs
    return np.linalg.solve(Y, I)[out-1]
def voicing(a, b, Rs=60e3, c=None):
    c = c or {}
    g = lambda n, d: c.get(n, d)
    S,A,B,T,M,N,L,W,Q,Z = range(1, 11)
    P = 50e3
    E = [(S,A,'C',g('C19',47e-9)),(A,B,'R',g('R36',47e3)),(A,T,'C',g('C20',680e-12)),(T,M,'R',120e3),(M,N,'R',120e3),
         (B,N,'C',g('C22',22e-9)),(B,W,'C',g('C23',22e-9)),(N,L,'R',470e3),(L,W,'R',P*(1-a)+1),(W,0,'R',P*a+1),(L,0,'R',68e3),
         (M,0,'R',250e3),(M,Q,'C',g('C24',3.3e-9)),(Q,0,'R',P*b+1),(Z,0,'R',P*(1-b)+1),(Z,Q,'R',22e3)]
    return np.array([solve(E, 10, S, Rs, M, 2j*np.pi*q) for q in f])
print("meas V0/V5 :  -1.9 -1.8 -1.2 -0.4  0.3  0.3  0.0 -1.1 -2.3 -4.9 -9.9 -13.2")
print("meas V10/V5:   5.6  5.8  5.3  3.6 -0.6 -1.4  0.0  1.9  2.1  2.2  2.4  2.4")
for fa in [0, 1]:
    for fb in [0, 1]:
        h = {v: voicing(abs(fa - v), abs(fb - v)) for v in [0, .5, 1]}
        i1k = 6
        for v in [0, 1]:
            r = h[v]/h[.5]; r = r/abs(r[i1k])
            print(f"flip{fa}{fb} V{int(v*10)}/V5:", " ".join(f"{x:5.1f}" for x in db(r)))
h = voicing(.5,.5); print("abs V5 response:", " ".join(f"{x:5.1f}" for x in db(h/abs(h[6]))))

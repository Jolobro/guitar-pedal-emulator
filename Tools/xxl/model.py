"""Tech 21 XXL circuit model (schematic: J. Luja 2005). Voltages are relative to VB (4.5 V)."""
import numpy as np, scipy.signal as ss
P = np.polynomial.polynomial  # ascending-power coefficients in s

class Z:  # rational impedance num/den in s (ascending powers)
    def __init__(s, n, d=(1.0,)): s.n = np.atleast_1d(np.array(n, float)); s.d = np.atleast_1d(np.array(d, float))
    @staticmethod
    def R(r): return Z([r])
    @staticmethod
    def C(c): return Z([1.0], [0.0, c])
    def __add__(a, b): return Z(P.polyadd(P.polymul(a.n, b.d), P.polymul(b.n, a.d)), P.polymul(a.d, b.d))
    def __or__(a, b):  # parallel
        return Z(P.polymul(a.n, b.n), P.polyadd(P.polymul(a.n, b.d), P.polymul(b.n, a.d)))

def tf_div(zs, zp):  # Vout/Vin for series zs then shunt zp: zp/(zs+zp)
    tot = zs + zp
    return P.polymul(zp.n, tot.d), P.polymul(zp.d, tot.n)

def noninv(zf, zg):  # 1 + zf/zg
    return P.polyadd(P.polymul(zf.d, zg.n), P.polymul(zf.n, zg.d)), P.polymul(zf.d, zg.n)

def digital(num, den, fs):
    # ascending -> descending for scipy, bilinear w/o prewarp (fs is oversampled)
    b, a = ss.bilinear(num[::-1], den[::-1], fs)
    return b / a[0], a / a[0]

def hpf(fc_R, fc_C):
    return Z.C(fc_C), Z.R(fc_R)  # series C, shunt R

DEFAULT = dict(
    g_in=1.0,          # volts at pedal input per digital full scale
    hi1=3.2, lo1=-3.0, k1=0.05,   # TL072 output swing (rel VB)
    hi2=4.3, lo2=-4.3, k2=0.05,   # TLC2262 swing
    w_lo=2.503, w_hi=7.830,       # warp wiper voltage range (abs volts)
    w_taper=1.0,                  # wiper = lo + (hi-lo)*w**taper
    d_taper=1.0,                  # Rd = 100k*(1-d)**taper
    d_min=0.0,                    # residual drive pot resistance
    t_taper=1.0, t_res=0.0,       # tone pot taper & end resistance
    R1=22e3, C3=4.7e-9, R2=10e3, C4=47e-9, Rtone=100e3, Rlevel=100e3,
    R9=330e3, C7=100e-12, R8=3.3e3, C10=47e-9,
    R6=1e6, C5=22e-12, R5=3.3e3, C9=47e-9, C6=47e-9, R7=47e3, R16=100e3,
)

def softclip(u, lo, hi, k):
    return u - k*np.logaddexp(0, (u-hi)/k) + k*np.logaddexp(0, (lo-u)/k)

def tone_tf(t, p):
    pos = np.clip(t, 0, 1) ** p['t_taper']
    Ra = p['Rtone']*pos + p['t_res']; Rb = p['Rtone']*(1-pos) + p['t_res']
    zb = (Z.R(p['R2']) | Z.R(Ra)) + (Z.R(Rb) | Z.C(p['C4']))
    zp = Z.C(p['C3']) | Z.R(p['Rlevel']) | zb
    return tf_div(Z.R(p['R1']), zp)

def run(x, sr, tone, warp, drive, p=DEFAULT, os=4, stages=False):
    """x: input in digital FS. tone/warp/drive in 0..1. Returns output (arbitrary scale) at sr."""
    fs = sr*os
    u = ss.resample_poly(x, os, 1) * p['g_in']
    # input coupling (C12/R20) and C11/R10
    for c, r in [(27e-9, 1e6), (27e-9, 1e6)]:
        u = ss.lfilter(*digital(*tf_div(Z.C(c), Z.R(r)), fs), u)
    # stage 1: non-inverting, DC gain 1, bias = warp voltage
    n1, d1 = noninv(Z.R(p['R9']) | Z.C(p['C7']), Z.R(p['R8']) + Z.C(p['C10']))
    bias = p['w_lo'] + (p['w_hi'] - p['w_lo']) * warp**p['w_taper'] - 4.5
    v1 = softclip(ss.lfilter(*digital(n1, d1, fs), u) + bias, p['lo1'], p['hi1'], p['k1'])
    # C6 coupling into stage 2 (+ in biased at VB by R16, R7 in series)
    v1c = ss.lfilter(*digital(*tf_div(Z.C(p['C6']), Z.R(p['R7'] + p['R16'])), fs), v1 - v1[0])
    Rd = 100e3 * (1 - drive)**p['d_taper'] + p['d_min']
    n2, d2 = noninv(Z.R(p['R6']) | Z.C(p['C5']), Z.R(p['R5'] + Rd) + Z.C(p['C9']))
    v2 = softclip(ss.lfilter(*digital(n2, d2, fs), v1c), p['lo2'], p['hi2'], p['k2'])
    y = ss.lfilter(*digital(*tone_tf(tone, p), fs), v2)
    out = ss.resample_poly(y, 1, os)
    if stages:
        return out, dict(v1=ss.resample_poly(v1, 1, os), v2=ss.resample_poly(v2, 1, os))
    return out

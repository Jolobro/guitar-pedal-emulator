"""Render the clean file through the real plugin code (PedalTests --render) at every recorded
setting, score it against the recordings, and write level-matched A/B files."""
import os, subprocess, numpy as np, soundfile as sf, scipy.signal as ss
import fit_tf
from common import *
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "../.."))
EXE = os.path.join(ROOT, "build/PedalTests_artefacts/Release/PedalTests")
AB = os.path.join(ROOT, "Tube Factor Comparison"); os.makedirs(AB, exist_ok=True)
TMP = "/private/tmp/claude-501/s/939073078348/scratchpad"
sr = 44100; c = fit_tf.c[fit_tf.PAD:]
mono_in = os.path.join(TMP, "clean_mono.wav"); sf.write(mono_in, c, sr, subtype="FLOAT")
print(f"{'setting':14s} {'tone ESR':>9s} {'sweep ESR':>9s} {'guitar spec dB':>15s}")
allspec = []
for k in fit_tf.S:
    out = os.path.join(TMP, f"tf_render_{k[0]}_{k[1]}_{k[2]}.wav")
    # knobs: drive, voicing, output, factor, input (0..10)
    subprocess.run([EXE, "--render", mono_in, out, "hktubefactor", str(k[0]), str(k[1]), "5", str(10*k[2]), "5"], check=True)
    m = sf.read(out)[0]; y = fit_tf.Y[k]
    a, b = m[int(40*sr):int(60*sr)], y[int(40*sr):int(60*sr)]
    xc = ss.correlate(b, a, mode="full", method="fft"); mid = len(a) - 1
    lag = int(np.argmax(xc[mid-50:mid+50])) - 50; m = np.roll(m, lag)
    def esr(a0, a1):
        s = slice(int(a0*sr), int(a1*sr)); g = np.dot(m[s], y[s])/np.dot(m[s], m[s]); return np.sum((y[s]-g*m[s])**2)/np.sum(y[s]**2)
    spec = fit_tf.spec_err(fit_tf.stft_db(m[int(33*sr):int(119*sr)]), fit_tf.stft_db(y[int(33*sr):int(119*sr)])); allspec.append(spec)
    print(f"D{k[0]:<2d} V{k[1]:<2d} F{'On ' if k[2] else 'Off'}  {esr(120.2,124.8):9.3f} {esr(0.5,10):9.3f} {spec:15.2f}   (lag {lag})")
    g = rms(y[int(33*sr):int(119*sr)]) / rms(m[int(33*sr):int(119*sr)])
    tag = f"D{k[0]} V{k[1]} Factor {'On' if k[2] else 'Off'}"
    sf.write(os.path.join(AB, f"{tag} - A real pedal.wav"), y[int(32*sr):int(119.5*sr)], sr, subtype="PCM_24")
    sf.write(os.path.join(AB, f"{tag} - B plugin.wav"), np.clip(g*m[int(32*sr):int(119.5*sr)], -1, 1), sr, subtype="PCM_24")
print(f"mean guitar spectral error over the full 86 s guitar section: {np.mean(allspec):.2f} dB")

"""Render the clean file through the real plugin code (PedalTests --render, JUCE oversampling
included) at every recorded setting, score it against the recordings, and write A/B files."""
import os, subprocess, numpy as np, soundfile as sf, scipy.signal as ss
from common import *; import fit2
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "../.."))
EXE = os.path.join(ROOT, "build/PedalTests_artefacts/Release/PedalTests")
AB = os.path.join(ROOT, "XXL Comparison"); os.makedirs(AB, exist_ok=True)
TMP = "/private/tmp/claude-501/s/939073078348/scratchpad"
sr = 44100
clean_path = os.path.join(DIR, "Clean Test Audio.wav")
c = mono(load("Clean Test Audio.wav")[0])
mono_in = os.path.join(TMP, "clean_mono.wav"); sf.write(mono_in, c, sr, subtype="FLOAT")
def best_lag(m, y):
    a, b = m[int(40*sr):int(60*sr)], y[int(40*sr):int(60*sr)]
    xc = ss.correlate(b, a, mode="full", method="fft"); mid = len(a) - 1
    return int(np.argmax(xc[mid-50:mid+50])) - 50
print(f"{'setting':12s} {'tone ESR':>9s} {'sweep ESR':>9s} {'guitar spec dB':>15s}")
allspec = []
for k, name in fit2.S.items():
    out = os.path.join(TMP, f"render_{k[0]}_{k[1]}_{k[2]}.wav")
    subprocess.run([EXE, "--render", mono_in, out, "tech21xxl", "5", *(str(v) for v in k)], check=True)
    m = sf.read(out)[0]; y = fit2.Y[k]
    lag = best_lag(m, y); m = np.roll(m, lag)
    def esr(a0, a1):
        s = slice(int(a0*sr), int(a1*sr)); g = np.dot(m[s], y[s])/np.dot(m[s], m[s])
        return np.sum((y[s]-g*m[s])**2)/np.sum(y[s]**2)
    A, B = fit2.stft_db(m[int(33*sr):int(119*sr)]), fit2.stft_db(y[int(33*sr):int(119*sr)])
    spec = np.mean(np.abs(B - A - np.median(B - A))); allspec.append(spec)
    print(f"T{k[0]:<2d} W{k[1]:<2d} D{k[2]:<2d}  {esr(120.2,124.8):9.3f} {esr(0.5,32):9.3f} {spec:15.2f}   (lag {lag})")
    # A/B pair, guitar section, RMS-matched
    g = rms(y[int(33*sr):int(119*sr)]) / rms(m[int(33*sr):int(119*sr)])
    tag = f"T{k[0]} W{k[1]} D{k[2]}"
    sf.write(os.path.join(AB, f"{tag} - A real pedal.wav"), y[int(32*sr):int(119.5*sr)], sr, subtype="PCM_24")
    sf.write(os.path.join(AB, f"{tag} - B plugin.wav"), np.clip(g*m[int(32*sr):int(119.5*sr)], -1, 1), sr, subtype="PCM_24")
print(f"mean guitar spectral error over full 86 s guitar section: {np.mean(allspec):.2f} dB")

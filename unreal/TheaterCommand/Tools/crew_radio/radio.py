"""
The radio chain: a voice take as a crewman hears it over a wartime set (render.py). Nothing here is synthesised: the
voice is the voice model's, the hiss is the battle pack's own wind recording (Sounds/Real/wind_loop.wav, a real
recording) band-limited the way a set's own noise is, and laid only while the button is pressed.

- intercom: a bomber's interphone (throat or hand microphone, the interphone amplifier, a headset): 300 to 3,300 Hz,
  a presence lift about 1.7 kHz, driven into soft clipping as a carbon microphone and a valve amplifier are.
- vhf: a fighter's VHF set (SCR-522, TR 1143, FuG 16 and the like): narrower (380 to 2,900 Hz), harder driven, and its
  hiss louder.
"""
import numpy as np, soundfile as sf
from scipy import signal

SR = 16000

def load_mono(path):
    x, sr = sf.read(path, dtype='float32', always_2d=True)
    return x.mean(axis=1), sr

def resample(x, sr, to=SR):
    if sr == to: return x
    from math import gcd
    g = gcd(sr, to)
    return signal.resample_poly(x, to // g, sr // g).astype(np.float32)

def peaking(f0, gain_db, q, sr):
    A = 10 ** (gain_db / 40); w = 2 * np.pi * f0 / sr; al = np.sin(w) / (2 * q)
    b = [1 + al * A, -2 * np.cos(w), 1 - al * A]; a = [1 + al / A, -2 * np.cos(w), 1 - al / A]
    return np.array(b) / a[0], np.array(a) / a[0]

_bed = None
def hiss_bed(n, sr, wind_path):
    """A hiss from a real recording (the pack's wind_loop), band-limited the way a set's own noise is."""
    global _bed
    if _bed is None:
        w, wsr = load_mono(wind_path)
        w = resample(w, wsr, sr)
        sos = signal.butter(4, [900, 3200], btype='band', fs=sr, output='sos')
        w = signal.sosfilt(sos, w)
        _bed = (w / (np.abs(w).max() + 1e-9)).astype(np.float32)
    start = np.random.randint(0, max(1, len(_bed) - n - 1))
    seg = _bed[start:start + n]
    if len(seg) < n: seg = np.pad(seg, (0, n - len(seg)))
    return seg

def radio(x, sr, kind='intercom', drive=3.0, hiss_db=-34.0, wind_path=None, pitch=1.0, seed=0):
    np.random.seed(seed)
    x = resample(x, sr, SR).astype(np.float64)
    if pitch != 1.0:
        # (a small pitch/tempo shift for variety: resample by the factor, played back at SR)
        from math import gcd
        up = int(round(1000 / pitch)); g = gcd(up, 1000)
        x = signal.resample_poly(x, up // g, 1000 // g)
    x /= (np.abs(x).max() + 1e-9)
    lo, hi = (300, 3300) if kind == 'intercom' else (380, 2900)
    sos = signal.butter(4, [lo, hi], btype='band', fs=SR, output='sos')
    x = signal.sosfilt(sos, x)
    b, a = peaking(1700 if kind == 'intercom' else 1400, 6.0, 1.1, SR)
    x = signal.lfilter(b, a, x)
    x /= (np.abs(x).max() + 1e-9)
    # the carbon or throat microphone and the set's valves driven hard: soft clipping
    x = np.tanh(drive * x) / np.tanh(drive)
    x = signal.sosfilt(signal.butter(4, hi + 300, btype='low', fs=SR, output='sos'), x)
    pad = int(0.08 * SR)
    x = np.concatenate([np.zeros(pad), x, np.zeros(int(0.12 * SR))])
    if wind_path:
        bed = hiss_bed(len(x), SR, wind_path) * (10 ** (hiss_db / 20))
        # (keyed: the set's noise is there only while the button is pressed)
        env = np.ones(len(x)); r = int(0.015 * SR)
        env[:r] = np.linspace(0, 1, r); env[-r:] = np.linspace(1, 0, r)
        x = x + bed * env
    x *= 0.89 / (np.abs(x).max() + 1e-9)
    return x.astype(np.float32)

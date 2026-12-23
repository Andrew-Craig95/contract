"""Remaster the existing CC0 shot recordings; see CREDITS.md.
Usage: python tools/remaster_audio.py (requires numpy + scipy).
"""
from pathlib import Path
from math import gcd

import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, resample_poly, sosfilt

ROOT = Path(__file__).resolve().parents[1] / "assets" / "sounds"
RATE = 24000
for name, duration, body in [
    ("light", .28, .22),
    ("medium", .36, .34),
    ("heavy", .42, .44),
    ("sniper", .62, .48),
]:
    rate, data = wavfile.read(ROOT / f"shot_{name}.wav")
    signal = data.astype(np.float64)
    if signal.ndim == 2:
        signal = signal.mean(axis=1)
    signal /= max(1, np.max(np.abs(signal)))
    divisor = gcd(rate, RATE)
    signal = resample_poly(signal, RATE // divisor, rate // divisor)
    # Cut DC/rumble; strengthen the short low-mid report, preserve the original attack.
    signal = sosfilt(butter(2, 65, fs=RATE, btype="highpass", output="sos"), signal)
    warmth = sosfilt(butter(2, [95, 260], fs=RATE, btype="bandpass", output="sos"), signal)
    signal = signal[: round(RATE * duration)]
    warmth = warmth[: len(signal)]
    t = np.arange(len(signal)) / RATE
    signal = signal * (1 + .35 * np.exp(-t / .025)) + body * warmth * np.exp(-t / .14)
    signal *= np.exp(-t / (duration * 1.4))
    tail = min(round(RATE * .035), len(signal))
    signal[-tail:] *= np.linspace(1, 0, tail)
    signal = np.tanh(signal * 1.3)
    signal *= .92 / max(1e-8, np.max(np.abs(signal)))
    wavfile.write(ROOT / f"v18_shot_{name}.wav", RATE, np.int16(signal * 32767))

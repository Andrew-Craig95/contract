"""Original, short and quiet banking/contract notifications; no external samples."""
import math
import struct
import wave
from pathlib import Path

OUT = Path(__file__).resolve().parents[1] / "assets/sounds"
RATE = 22050
for name, notes in {"bank": (523.25, 783.99), "contract": (392, 523.25, 659.25)}.items():
    duration = 0.26 if name == "bank" else 0.37
    samples = []
    for i in range(int(RATE * duration)):
        t = i / RATE
        value = 0.0
        for j, f in enumerate(notes):
            local = t - j * .075
            if 0 <= local < .19:
                env = min(1, local / .012) * math.exp(-local * 22) * min(1, (.19-local)/.035)
                value += .25 * env * (math.sin(math.tau*f*local) + .17*math.sin(math.tau*f*2*local))
        samples.append(int(32767 * max(-1, min(1, value))))
    with wave.open(str(OUT / f"v21_{name}.wav"), "wb") as file:
        file.setparams((1, 2, RATE, len(samples), "NONE", "not compressed"))
        file.writeframes(struct.pack(f"<{len(samples)}h", *samples))

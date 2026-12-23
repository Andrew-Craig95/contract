"""Builds one distinct shot per gun, with an outdoor and an indoor tail, plus the kill sound.

Layers, all cut from the CC0 recordings already in assets/sounds (see CREDITS.md):
  crack      the first milliseconds of a shot recording, high-passed
  body       the same or another recording, band-passed around the note that belongs to the gun
  mechanism  bolt and magazine recordings: the action cycling just behind the shot
The tails are the shot itself smeared by seeded noise: streets answer late and long, rooms at once and short.

    python tools/build_gun_audio.py            write assets/sounds/guns/*.wav and assets/sounds/kill_new.wav
    python tools/build_gun_audio.py --check    only measure what is there (exit 1 if a limit is broken)
Needs numpy and scipy. The result is the same every time.
"""
from itertools import combinations
from pathlib import Path
import sys

import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, fftconvolve, resample, sosfilt

ROOT = Path(__file__).resolve().parents[1] / "assets" / "sounds"
OUT = ROOT / "guns"
RATE = 44100

# crack: [recording, pitch, high-pass Hz, decay s, level]      body: [recording, pitch, low Hz, high Hz, decay s, level]
# mech: [recording, pitch, from s, length s, delay s, level]   tail: how big the gun sounds, 0 to 1
GUNS = {
    "Pistol": dict(crack=["light", 1.30, 1500, .014, 1.0], body=["light", 1.70, 330, 1100, .045, .75], mech=["bolt", 1.35, .150, .07, .040, .20], tail=.35),
    "Deagle": dict(crack=["medium", .85, 700, .030, .90], body=["heavy", 1.05, 150, 480, .120, 1.0], mech=["bolt", .85, .150, .10, .075, .16], tail=.75),
    "SMG":    dict(crack=["light", 1.05, 2400, .010, .70], body=["medium", 1.45, 520, 1900, .030, 1.0], mech=["mag_in", 1.30, .100, .06, .026, .34], tail=.25),
    "AK":     dict(crack=["heavy", 1.00, 900, .024, .85], body=["heavy", 1.15, 190, 780, .085, 1.0], mech=["mag_out", .75, .000, .09, .052, .22], tail=.65),
    "M4":     dict(crack=["medium", 1.25, 2600, .020, 1.0], body=["heavy", 1.60, 360, 1300, .050, .62], mech=["bolt", 1.10, .000, .08, .034, .26], tail=.50),
    "LMG":    dict(crack=["heavy", .80, 1200, .018, .60], body=["heavy", .82, 130, 420, .095, 1.0], mech=["mag_in", .90, .100, .10, .040, .36], tail=.60),
    "Sniper": dict(crack=["sniper", .95, 1100, .055, 1.0], body=["sniper", 1.05, 140, 700, .170, .85], mech=["bolt", .80, .000, .06, .110, .06], tail=1.0),
}
FLOOR = 95.0          # nothing below this survives: a bang, not a boom


def load(name):
    rate, data = wavfile.read(ROOT / f"{name}.wav")
    x = data.astype(np.float64) / 32768.0
    if x.ndim == 2:
        x = x.mean(axis=1)
    return resample(x, round(len(x) * RATE / rate)) if rate != RATE else x


def pitched(x, by):
    return resample(x, max(8, round(len(x) / by)))


def band(x, low=None, high=None, order=3):
    if low and high:
        return sosfilt(butter(order, [low, high], fs=RATE, btype="bandpass", output="sos"), x)
    if low:
        return sosfilt(butter(order, low, fs=RATE, btype="highpass", output="sos"), x)
    return sosfilt(butter(order, high, fs=RATE, btype="lowpass", output="sos"), x)


def peak(x):
    return x / max(1e-9, np.max(np.abs(x)))


def attack(x):
    """Starts at the bang itself, so every gun answers the click at once"""
    first = int(np.argmax(np.abs(x) > .25 * np.max(np.abs(x))))
    return x[max(0, first - 40):]


def fade(x, seconds):
    n = min(len(x), int(seconds * RATE))
    x = x.copy()
    x[-n:] *= np.cos(np.linspace(0, np.pi / 2, n)) ** 2
    return x


def put(into, x, at=0.0, level=1.0):
    i = int(at * RATE)
    n = min(len(x), len(into) - i)
    if n > 0:
        into[i:i + n] += level * x[:n]


def dry(spec, length):
    out = np.zeros(int(length * RATE))
    src, pitch, cut, decay, level = spec["crack"]
    x = peak(band(attack(pitched(load(f"shot_{src}"), pitch)), cut))
    put(out, x * np.exp(-np.arange(len(x)) / RATE / decay), 0.0, level)
    src, pitch, low, high, decay, level = spec["body"]
    x = peak(band(attack(pitched(load(f"shot_{src}"), pitch)), low, high, 2))
    x = peak(np.tanh(2.2 * x)) * np.exp(-np.arange(len(x)) / RATE / decay)
    put(out, x, 0.001, level)
    src, pitch, start, long, delay, level = spec["mech"]
    x = pitched(load(src)[int(start * RATE):int((start + long) * RATE)], pitch)
    put(out, fade(peak(band(x, 1100)), .02), delay, level)
    return out


def smear(shot, seed, decay, low, high, rise, long):
    """The shot thrown back by many surfaces at once"""
    rng = np.random.default_rng(seed)
    t = np.arange(int(long * RATE)) / RATE
    cloud = rng.standard_normal(len(t)) * np.exp(-t / decay) * (1.0 - np.exp(-t / rise))
    return peak(band(fftconvolve(shot, cloud), low, high, 2))


def build(name, spec, index):
    size = spec["tail"]
    base = dry(spec, .32)
    out = {}
    # Streets: slaps off the far walls, then a long low murmur
    long = .55 + .75 * size
    x = np.zeros(int(long * RATE))
    put(x, base)
    for k, (at, level) in enumerate([(.085, .13), (.140, .09), (.215, .06)]):
        put(x, band(base, 300, 2600, 1), at * (.85 + .3 * size), level * (.6 + .6 * size))
    put(x, smear(base[:4000], 100 + index, .10 + .20 * size, 240, 2400, .030, long), .02, .08 + .13 * size)
    out["out"] = x
    # Rooms: everything comes back at once, brighter, and is gone
    long = .34 + .22 * size
    x = np.zeros(int(long * RATE))
    put(x, base)
    for at, level in [(.007, .30), (.012, .24), (.019, .20), (.028, .14)]:
        put(x, band(base, 260, 5200, 1), at, level)
    put(x, smear(base[:4000], 200 + index, .045 + .055 * size, 280, 5200, .003, long), .004, .30 + .16 * size)
    out["in"] = x
    for where in out:
        x = band(out[where], FLOOR, None, 4)
        x = np.tanh(1.25 * peak(x))
        out[where] = fade(.89 * peak(x), .06)
    return out


def kill():
    """Two bright steps up, over in a fifth of a second: nothing else in the game sounds like it"""
    t = np.arange(int(.24 * RATE)) / RATE
    x = np.zeros(len(t))
    for at, hz, level in [(0.0, 1480.0, .8), (.055, 2220.0, 1.0)]:
        u = t - at
        on = u >= 0
        for part, share, decay in [(1.0, 1.0, .045), (2.0, .35, .022), (3.01, .16, .012)]:
            x += np.where(on, level * share * np.sin(2 * np.pi * hz * part * u) * np.exp(-np.maximum(u, 0) / decay) * (1 - np.exp(-np.maximum(u, 0) / .0006)), 0)
    click = peak(band(load("hit_body")[:1500], 1800))
    put(x, click * np.exp(-np.arange(len(click)) / RATE / .006), 0, .5)
    return fade(.8 * peak(x), .03)


def bands(x):
    """Loudness in third-octaves, dB, over three slices of time: what a gun sounds like, as numbers"""
    cuts = 100.0 * 2 ** (np.arange(0, 22) / 3.0)
    rows = []
    for a, b in [(0, .02), (.02, .08), (.08, .3)]:
        part = x[int(a * RATE):int(b * RATE)]
        power = np.abs(np.fft.rfft(part, 1 << 15)) ** 2
        hz = np.fft.rfftfreq(1 << 15, 1 / RATE)
        rows.append([10 * np.log10(power[(hz >= l) & (hz < h)].sum() + 1e-6) for l, h in zip(cuts[:-1], cuts[1:])])
    rows = np.array(rows)
    return np.maximum(rows - rows.max(), -50.0)


def measure(x):
    power = np.abs(np.fft.rfft(x)) ** 2
    hz = np.fft.rfftfreq(len(x), 1 / RATE)
    env = np.cumsum(x ** 2) / np.sum(x ** 2)
    return dict(centroid=(power * hz).sum() / power.sum(), low=power[hz < 120].sum() / power.sum(), peak=np.max(np.abs(x)),
                flat=int(np.sum(np.abs(x) > .999)), rms=20 * np.log10(np.sqrt(np.mean(x[:int(.1 * RATE)] ** 2))), t90=np.argmax(env > .9) / RATE, long=len(x) / RATE)


def check():
    bad = []
    shots = {}
    print(f"{'':12}{'centroid':>9}{'<120 Hz':>9}{'peak':>7}{'clipped':>8}{'rms 0.1s':>10}{'90% in':>9}{'length':>8}")
    for f in sorted(OUT.glob("*.wav")):
        rate, data = wavfile.read(f)
        x = data / 32768.0
        shots[f.stem] = x
        m = measure(x)
        print(f"{f.stem:12}{m['centroid']:7.0f}Hz{m['low'] * 100:8.1f}%{m['peak']:7.2f}{m['flat']:8d}{m['rms']:8.1f}dB{m['t90'] * 1000:7.0f}ms{m['long']:7.2f}s")
        if m["low"] > .06 or m["flat"] or m["peak"] > .95 or len(data) == 0:
            bad.append(f.stem)
    print("\nDifference between guns, mean dB over third-octaves and time (outdoor)")
    names = list(GUNS)
    print(" " * 8 + "".join(f"{n:>8}" for n in names))
    far = {}
    for a, b in combinations(names, 2):
        far[a, b] = far[b, a] = float(np.mean(np.abs(bands(shots[a.lower() + "_out"]) - bands(shots[b.lower() + "_out"]))))
    for a in names:
        print(f"{a:8}" + "".join(f"{far.get((a, b), 0):8.1f}" for b in names))
    least = min(far, key=far.get)
    print(f"closest pair: {least[0]} and {least[1]}, {far[least]:.1f} dB")
    if far[least] < 4.0:
        bad.append("too alike: %s and %s" % least)
    for n in names:
        a, b = shots[n.lower() + "_out"], shots[n.lower() + "_in"]
        def late(x):
            return np.sum(x[int(.25 * RATE):] ** 2) / np.sum(x ** 2)
        d = float(np.mean(np.abs(bands(a) - bands(b))))
        print(f"{n:8} indoor against outdoor {d:4.1f} dB, energy after 0.25 s: {late(a) * 100:.2f}% outdoors, {late(b) * 100:.2f}% indoors")
        if late(a) <= late(b):
            bad.append(n + " tails")
    print("PROBLEMS: " + ", ".join(bad) if bad else "GUN AUDIO: within limits")
    return not bad


if __name__ == "__main__":
    if "--check" not in sys.argv:
        OUT.mkdir(exist_ok=True)
        for i, (gun, spec) in enumerate(GUNS.items()):
            for where, x in build(gun, spec, i).items():
                wavfile.write(OUT / f"{gun.lower()}_{where}.wav", RATE, np.int16(x * 32767))
        wavfile.write(ROOT / "kill_new.wav", RATE, np.int16(kill() * 32767))
    sys.exit(0 if check() else 1)

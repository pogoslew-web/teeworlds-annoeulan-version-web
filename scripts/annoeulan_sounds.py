#!/usr/bin/env python3
"""Makes the sounds of the classes, the zone mode and the awards (datasrc/audio/ae_*.wv).

Everything is synthesised here, no recordings are used. Needs numpy and ffmpeg.
Usage: python3 scripts/annoeulan_sounds.py [name ...]
"""
import os
import subprocess
import sys

import numpy as np

RATE = 48000
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "datasrc", "audio")


def t(seconds):
    return np.arange(int(seconds * RATE)) / RATE


def env(x, attack, decay):
    """fast attack, exponential decay (time constant)"""
    return np.minimum(x / attack, 1.0) * np.exp(-np.maximum(x - attack, 0) / decay)


def sweep(x, start, end, time):
    """sine that glides from one frequency to another"""
    freq = end + (start - end) * np.exp(-x / time)
    return np.sin(2 * np.pi * np.cumsum(freq) / RATE)


def band(signal, low, high):
    """soft band pass"""
    spectrum = np.fft.rfft(signal)
    freq = np.fft.rfftfreq(len(signal), 1.0 / RATE)
    shape = 1.0 / (1.0 + (freq / high) ** 4)
    if low > 0:
        shape *= 1.0 - 1.0 / (1.0 + (freq / low) ** 4)
    return np.fft.irfft(spectrum * shape, len(signal))


def noise(rng, x, low, high):
    n = band(rng.standard_normal(len(x)), low, high)
    return n / (np.abs(n).max() + 1e-9)


def at(length, start, signal):
    out = np.zeros(int(length * RATE))
    a = int(start * RATE)
    n = min(len(signal), len(out) - a)
    out[a:a + n] = signal[:n]
    return out


def tone(seconds, freq, partials, decay, attack=0.004):
    x = t(seconds)
    out = sum(amp * np.sin(2 * np.pi * freq * ratio * x) * np.exp(-x / (decay / (1 + 0.6 * i)))
              for i, (ratio, amp) in enumerate(partials))
    return out * np.minimum(x / attack, 1.0)


BELL = [(1, 1.0), (2.0, 0.35), (3.01, 0.15)]
METAL = [(1, 1.0), (1.47, 0.7), (2.09, 0.55), (2.56, 0.4), (3.9, 0.25)]
BRASS = [(1, 1.0), (2, 0.6), (3, 0.4), (4, 0.22), (5, 0.1)]


def sniper_fire(rng, v):
    x = t(0.95)
    crack = noise(rng, x, 1500, 11000) * env(x, 0.0008, 0.022)
    body = sweep(x, 260 + 20 * v, 46, 0.035) * env(x, 0.001, 0.10)
    tail = noise(rng, x, 120, 1500) * env(x, 0.02, 0.20) * 0.35
    bolt = at(0.95, 0.42, tone(0.12, 1350 + 60 * v, METAL, 0.018)) * 0.10
    bolt += at(0.95, 0.53, tone(0.12, 980 + 40 * v, METAL, 0.022)) * 0.12
    return np.tanh(1.8 * (crack * 0.9 + body)) + tail + bolt


def heal(rng, v):
    base = [784.0, 880.0, 988.0][v]
    out = at(0.42, 0.0, tone(0.3, base, BELL, 0.07))
    out += at(0.42, 0.055, tone(0.34, base * 1.5, BELL, 0.09)) * 0.8
    return out


def heal_empty(rng, v):
    x = t(0.16)
    return sweep(x, 430, 250, 0.05) * env(x, 0.004, 0.035)


def turret_build(rng, v):
    length = 0.85
    out = np.zeros(int(length * RATE))
    for i in range(5):
        out += at(length, i * 0.065, tone(0.06, 1500 + 130 * i, METAL, 0.010)) * 0.5
    x = t(0.30)
    servo = np.sign(np.sin(2 * np.pi * np.cumsum(140 + 700 * x) / RATE)) * np.minimum(x / 0.03, 1) * np.minimum((0.30 - x) / 0.04, 1)
    out += at(length, 0.30, band(servo, 150, 1800)) * 0.35
    out += at(length, 0.60, tone(0.25, 420, METAL, 0.05)) * 0.9
    x = t(0.2)
    out += at(length, 0.60, noise(rng, x, 200, 2500) * env(x, 0.001, 0.02)) * 0.6
    return out


def turret_fire(rng, v):
    x = t(0.17)
    pulse = np.sign(sweep(x, 1150 + 90 * v, 260, 0.03))
    return band(pulse, 150, 5000) * env(x, 0.001, 0.035) + noise(rng, x, 1500, 9000) * env(x, 0.0008, 0.010) * 0.7


def turret_break(rng, v):
    x = t(1.0)
    boom = noise(rng, x, 40, 900) * env(x, 0.003, 0.16) + sweep(x, 170, 40, 0.06) * env(x, 0.002, 0.14)
    whine = sweep(x, 1900, 180, 0.22) * (0.5 + 0.5 * np.sign(np.sin(2 * np.pi * 31 * x))) * env(x, 0.01, 0.22)
    parts = sum(at(1.0, s, tone(0.2, f, METAL, 0.03)) for s, f in ((0.16, 1700), (0.27, 1250), (0.36, 2050), (0.5, 1500)))
    return np.tanh(1.6 * boom) + whine * 0.28 + parts * 0.16


def mine_throw(rng, v):
    x = t(0.26)
    whoosh = noise(rng, x, 350, 2200) * np.sin(np.pi * x / 0.26) ** 2
    return whoosh * 0.8 + sweep(x, 190, 90, 0.05) * env(x, 0.002, 0.04) * 0.7


def mine_land(rng, v):
    x = t(0.22)
    return tone(0.22, 330, METAL, 0.035) + noise(rng, x, 300, 4000) * env(x, 0.0008, 0.010) * 0.8


def mine_arm(rng, v):
    out = np.zeros(int(0.34 * RATE))
    for start, freq in ((0.0, 1480), (0.13, 1976)):
        x = t(0.10)
        out += at(0.34, start, band(np.sign(np.sin(2 * np.pi * freq * x)), 300, 6000) * np.minimum(x / 0.003, 1) * np.minimum((0.10 - x) / 0.02, 1))
    return out


def mine_explode(rng, v):
    x = t(1.1)
    boom = sweep(x, 150 - 15 * v, 34, 0.07) * env(x, 0.002, 0.24)
    blast = noise(rng, x, 60, 2600) * env(x, 0.001, 0.09)
    gravel = noise(rng, x, 700, 5000) * (rng.random(len(x)) > 0.985) * env(x, 0.05, 0.25)
    gravel = band(gravel, 400, 6000)
    return np.tanh(2.0 * (boom + blast * 0.9)) + gravel / (np.abs(gravel).max() + 1e-9) * 0.2


def bubble(freq, length, rise=2.2):
    x = t(length)
    return np.sin(2 * np.pi * np.cumsum(freq * (1 + rise * x / length)) / RATE) * np.sin(np.pi * x / length) ** 0.7


def toxic_fire(rng, v):
    out = at(0.34, 0.0, bubble(210 + 30 * v, 0.13, 2.4))
    out += at(0.34, 0.10, bubble(330 + 40 * v, 0.09, 1.8)) * 0.6
    x = t(0.2)
    return out + at(0.34, 0.0, noise(rng, x, 900, 4500) * env(x, 0.006, 0.035)) * 0.45


def toxic_splash(rng, v):
    length = 0.95
    x = t(length)
    splat = noise(rng, x, 250, 3200) * env(x, 0.002, 0.045) + sweep(x, 240, 80, 0.03) * env(x, 0.002, 0.05)
    fizz = noise(rng, x, 3500, 12000) * env(x, 0.05, 0.28) * 0.28
    out = splat + fizz
    for i in range(9):
        out += at(length, 0.06 + rng.random() * 0.6, bubble(260 + rng.random() * 520, 0.04 + rng.random() * 0.05)) * 0.30 * (1 - i / 14)
    return out


def wave(rng, v):
    x = t(0.75)
    push = sweep(x, 380 + 25 * v, 48, 0.09) * env(x, 0.004, 0.17)
    air = noise(rng, x, 250, 2400) * env(x, 0.03, 0.13)
    ring = np.sin(2 * np.pi * 96 * x) * np.sin(2 * np.pi * 7 * x) * env(x, 0.05, 0.2) * 0.4
    return np.tanh(1.7 * push) + air * 0.6 + ring


def notes(length, sequence, partials, decay):
    out = np.zeros(int(length * RATE))
    for start, freq, amp in sequence:
        out += at(length, start, tone(length - start, freq, partials, decay, 0.012)) * amp
    return out


def zone_ours(rng, v):
    return notes(0.75, ((0, 523.3, 0.8), (0.13, 784.0, 1.0)), BRASS, 0.20)


def zone_theirs(rng, v):
    return notes(0.75, ((0, 440.0, 0.9), (0.15, 311.1, 1.0)), BRASS, 0.20)


def zone_move(rng, v):
    return notes(1.0, ((0, 659.3, 0.8), (0.12, 987.8, 0.8), (0.24, 659.3, 0.8), (0.36, 1318.5, 1.0)), BELL, 0.20)


def award(rng, v):
    seq = ((0, 523.3, 0.7), (0.12, 659.3, 0.7), (0.24, 784.0, 0.7), (0.40, 1046.5, 1.0), (0.40, 784.0, 0.5), (0.40, 659.3, 0.4))
    return notes(1.7, seq, BRASS, 0.42)


# name: (function, variants, peak level); the levels follow the sounds of the original game
SOUNDS = {
    "sniper_fire": (sniper_fire, 2, 0.70),
    "heal": (heal, 3, 0.34),
    "heal_empty": (heal_empty, 0, 0.25),
    "turret_build": (turret_build, 0, 0.60),
    "turret_fire": (turret_fire, 3, 0.45),
    "turret_break": (turret_break, 0, 0.70),
    "mine_throw": (mine_throw, 0, 0.50),
    "mine_land": (mine_land, 0, 0.50),
    "mine_arm": (mine_arm, 0, 0.30),
    "mine_explode": (mine_explode, 2, 0.70),
    "toxic_fire": (toxic_fire, 2, 0.45),
    "toxic_splash": (toxic_splash, 2, 0.70),
    "wave": (wave, 2, 0.70),
    "zone_ours": (zone_ours, 0, 0.42),
    "zone_theirs": (zone_theirs, 0, 0.42),
    "zone_move": (zone_move, 0, 0.42),
    "award": (award, 0, 0.45),
}


def main():
    for index, (name, (function, variants, level)) in enumerate(SOUNDS.items()):
        if len(sys.argv) > 1 and name not in sys.argv[1:]:
            continue
        for v in range(max(1, variants)):
            signal = function(np.random.default_rng(1000 + index * 10 + v), v)
            signal = signal - signal.mean()
            fade = min(len(signal), int(0.02 * RATE))
            signal[-fade:] *= np.linspace(1, 0, fade)
            signal = np.round(signal / np.abs(signal).max() * level * 32767).astype("<i2")
            path = os.path.join(OUT, "ae_%s%s.wv" % (name, "-%02d" % (v + 1) if variants else ""))
            subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "s16le", "-ar", str(RATE), "-ac", "1", "-i", "-",
                            "-map_metadata", "-1", "-fflags", "+bitexact", "-c:a", "wavpack", "-compression_level", "3", path],
                           input=signal.tobytes(), check=True)


if __name__ == "__main__":
    main()

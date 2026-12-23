#!/usr/bin/env python3
"""The sound of rain on a stadium (media/sounds/rain.wav), made from noise: a loop without a seam.

A broad hiss of a million drops on grass, a lower drumming on the roofs, and single near drops.
Needs numpy. usage: make_rain.py <rain.wav>"""
import sys
import wave

import numpy as np

RATE, SECONDS = 44100, 9
n = RATE * SECONDS
rng = np.random.default_rng(2027)
freq = np.fft.rfftfreq(n, 1 / RATE)


def band(low, high, tilt):
    """Noise with soft edges between two frequencies; built in the spectrum, so it loops."""
    f = np.maximum(freq, 1.0)
    shape = 1 / (1 + (low / f) ** 4) / (1 + (f / high) ** 4) * (f / 1000.0) ** tilt
    spectrum = shape * np.exp(2j * np.pi * rng.random(len(freq)))
    x = np.fft.irfft(spectrum, n)
    return x / x.std()


def swell(depth, *cycles):
    t = np.arange(n) / n
    return 1 + depth * sum(np.sin(2 * np.pi * (c * t + rng.random())) for c in cycles) / len(cycles)


rain = .55 * band(900, 8500, -.45) * swell(.10, 2, 5) + .38 * band(180, 1100, -.3) * swell(.16, 1, 3)
drops = np.zeros(n)
for _ in range(1500):
    length = int(RATE * rng.uniform(.002, .009))
    t = np.arange(length) / RATE
    drop = np.sin(2 * np.pi * rng.uniform(1400, 5200) * t) * np.exp(-t * rng.uniform(500, 1400))
    at = rng.integers(n)
    drops[(at + np.arange(length)) % n] += drop * rng.uniform(.15, 1) ** 2
rain += 1.1 * drops
rain *= .30 / rain.std()
out = (np.tanh(rain) * .55 * 32767).astype('<i2')
with wave.open(sys.argv[1], 'wb') as f:
    f.setnchannels(1)
    f.setsampwidth(2)
    f.setframerate(RATE)
    f.writeframes(out.tobytes())
print(sys.argv[1], len(out) * 2 // 1024, 'KB, peak', abs(out).max(), 'rms', int((out.astype(float) ** 2).mean() ** .5))

#!/usr/bin/env python3
"""The call of the stand at the landing of the leap: "siiii-uuuu!" from thousands of throats (2027.58).

    python3 tools/audio/make_stand_call.py project/app/src/main/assets

writes media/sounds/stand_call.wav (the match plays it when the scorer of the leap comes down,
src/onthepitch/match.cpp); make_trailer_music.py takes the same call for the film. Synthesised here
voice by voice (harmonics through the resonances of a mouth that goes from "i" to "u", breath and
the hiss of the "s"), no recording. The feet touch the turf LANDS seconds after the first sound.
Needs numpy.
"""
import os
import sys
import wave

import numpy as np

RATE = 44100
LANDS = .55
LENGTH = 3.1


def band(noise, low, high):
    spectrum = np.fft.rfft(noise)
    f = np.fft.rfftfreq(len(noise), 1 / RATE)
    spectrum *= 1 / (1 + (low / np.maximum(f, 1)) ** 4) / (1 + (f / high) ** 4)
    return np.fft.irfft(spectrum, len(noise))


def ease(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


def mouth(f, k):
    """How much of frequency `f` leaves the mouth: k = 0 an open "i", k = 1 a round "u"."""
    out = .015
    for (i, u), wide, (gi, gu) in (((390., 420.), 95., (1., 1.)), ((2150., 860.), 170., (.62, .55)),
                                   ((2950., 2350.), 260., (.40, .07)), ((3700., 3300.), 340., (.16, .03))):
        centre = i * (u / i) ** k
        out = out + (gi + (gu - gi) * k) / (1 + ((f - centre) / wide) ** 2)
    return out


def voices(count, rng):
    n = int(LENGTH * RATE)
    t = np.arange(n) / RATE
    out = np.zeros((n, 2))
    for _ in range(count):
        late = abs(rng.normal(0, .075)) + rng.uniform(0, .03)
        x = t - late
        base = rng.choice([rng.uniform(150, 215), rng.uniform(200, 285)])  # shouted, chest or head
        hold = rng.uniform(1.15, 1.75)
        glide = 1 + .10 * ease(x / .22) - .24 * ease((x - LANDS - .25) / hold)
        wobble = rng.uniform(4.5, 6.5)
        f0 = base * glide * (1 + .011 * np.sin(2 * np.pi * wobble * t + rng.uniform(0, 6)))
        phase = 2 * np.pi * np.cumsum(f0) / RATE
        change = ease((x - LANDS + .12) / .20)  # the vowel turns as he lands
        loud = ease((x - .05) / .12) * (.62 + .38 * ease((x - LANDS + .10) / .14)) * ease((LANDS + hold + .35 - x) / .75)
        tone = np.zeros(n)
        for h in range(1, int(4300 / base) + 1):
            tone += np.sin(h * phase + rng.uniform(0, 6)) * mouth(h * f0, change) * h ** -.42
        rough = 1 + .28 * band(rng.normal(size=n), 25, 90) / .035  # a throat that gives all it has
        hiss = band(rng.normal(size=n), 4800, 9500) * ease(x / .03) * ease((.17 - x) / .06) * 1.5
        pan = rng.uniform(.12, .88)
        out += ((tone * np.clip(rough, .2, 1.9) * loud * .30 + hiss) * rng.uniform(.5, 1.))[:, None] * np.sqrt([1 - pan, pan])
    return out / np.sqrt(count)


def bowl(x, rng, seconds=1.5):
    """The stadium: the other stands answer a little later and duller."""
    t = np.arange(int(seconds * RATE)) / RATE
    size = 1 << int(np.ceil(np.log2(len(x) + len(t))))
    out = np.zeros_like(x)
    for c in range(2):
        tail = band(rng.normal(size=len(t)), 200, 3000) * np.exp(-t * 6.9 / seconds)
        tail[:int(.03 * RATE)] *= .15
        tail /= np.sqrt((tail ** 2).sum())
        out[:, c] = np.fft.irfft(np.fft.rfft(x[:, c], size) * np.fft.rfft(tail, size), size)[:len(x)]
    return out


def call(count=110, seed=7):
    """[n, 2], loudest sample 1."""
    rng = np.random.default_rng(seed)
    x = voices(count, rng)
    x = x * .75 + bowl(x, rng) * .85
    x *= ease((LENGTH - np.arange(len(x)) / RATE) / .35)[:, None]
    x /= np.percentile(np.abs(x), 99.8)
    x = np.tanh(x * 1.1)
    return x / np.abs(x).max()


if __name__ == '__main__':
    x = call().mean(1)
    x = x / np.abs(x).max() * .92
    path = os.path.join(sys.argv[1], 'media/sounds/stand_call.wav')
    with wave.open(path, 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes((x * 32767).astype('<i2').tobytes())
    print('%s %.2f s, rms %.3f' % (path, len(x) / RATE, np.sqrt(np.mean(x ** 2))))

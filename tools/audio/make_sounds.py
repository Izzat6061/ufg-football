#!/usr/bin/env python3
"""UFG Football 2027 match sounds: whistles synthesized from scratch (no recording), crowd loops
thickened from the game's CC BY 4.0 Gregor Quendel loops (docs/history/THIRD_PARTY_ASSETS.md).

whistle2.wav  short referee whistle (fouls, restarts), whistle3.wav  long whistle (kick-off,
half/full time). A pea whistle is a ~3 kHz tone whose pitch and level flutter 25-35 times a
second as the pea spins, plus band-passed breath noise around the tone, a hard attack and the
stadium's echo. Crowd: the game's own crowd01/02 loops are thickened (four detuned, time-shifted
layers = more voices), given a short stadium reverb and a seamless loop point.
Usage: make_sounds.py <assets/media/sounds> <project/audio_sources (the crowd loops before 2027.16)>
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-06.
"""
import sys
import wave
from pathlib import Path

import numpy as np

RATE = 44100
rng = np.random.default_rng(2027)


def write(path, signal):
    signal = signal / max(1e-9, np.abs(signal).max()) * .89
    data = (signal * 32767).astype('<i2').tobytes()
    with wave.open(str(path), 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(data)


def read(path):
    with wave.open(str(path), 'rb') as w:
        return np.frombuffer(w.readframes(w.getnframes()), '<i2').astype(float) / 32768


def bandpass(x, low, high):
    spectrum = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1 / RATE)
    spectrum *= np.exp(-.5 * ((f - (low + high) / 2) / ((high - low) / 2)) ** 2)
    return np.fft.irfft(spectrum, len(x))


def reverb(x, seconds=1.1, wet=.22):
    n = int(seconds * RATE)
    t = np.arange(n) / RATE
    ir = rng.normal(0, 1, n) * np.exp(-t * 6.9 / seconds)
    ir[:int(.012 * RATE)] = 0  # pre-delay: the stands are tens of metres away
    size = len(x) + n
    tail = np.fft.irfft(np.fft.rfft(x, size) * np.fft.rfft(ir, size), size)
    tail /= max(1e-9, np.abs(tail).max())
    out = np.concatenate([x, np.zeros(n)]) + tail * wet * np.abs(x).max()
    return out


def blast(seconds, pitch=3150., trill=31., accent=1.):
    n = int(seconds * RATE)
    t = np.arange(n) / RATE
    # Pea flutter: pitch wobble of +-2.5 % and level wobble, slightly irregular.
    flutter = np.sin(2 * np.pi * trill * t + .6 * np.sin(2 * np.pi * 3.1 * t))
    freq = pitch * (1 + .025 * flutter) * (1 + .03 * np.exp(-t / .04))  # small rise on the attack
    phase = 2 * np.pi * np.cumsum(freq) / RATE
    tone = np.sin(phase) + .32 * np.sin(2 * phase + .4) + .12 * np.sin(3 * phase + 1.1)
    level = .78 + .22 * (flutter * .5 + .5)
    envelope = np.minimum(1, t / .012) * np.minimum(1, (seconds - t) / .06).clip(0, 1)
    breath = bandpass(rng.normal(0, 1, n), pitch * .7, pitch * 1.4)
    breath /= max(1e-9, np.abs(breath).max())
    return (tone * level * .85 + breath * .22) * envelope * accent


def whistles(out):
    gap = lambda s: np.zeros(int(s * RATE))
    short = np.concatenate([blast(.42, 3150, 31), gap(.05)])
    write(out / 'whistle2.wav', reverb(short, .9, .18))
    long = np.concatenate([blast(.20, 3120, 33, .9), gap(.09), blast(.85, 3170, 30)])
    write(out / 'whistle3.wav', reverb(long, 1.1, .2))


def crowd(out, name, originals):
    source = read(originals / name)  # the untouched earlier loop (project/audio_sources, not shipped)
    n = len(source)
    layers = np.zeros(n)
    for k, (shift, detune, gain) in enumerate(((0, 1., 1.), (.37, 1.03, .7), (.61, .97, .7),
                                               (.83, 1.015, .55))):
        idx = (np.arange(n) * detune + shift * n) % n
        layer = np.interp(idx, np.arange(n), source, period=n)
        layers += layer * gain
    # Warm the low end a little (big stands), tame harsh 4-8 kHz hiss.
    spectrum = np.fft.rfft(layers)
    f = np.fft.rfftfreq(n, 1 / RATE)
    spectrum *= 1 + .35 * np.exp(-((f - 220) / 160) ** 2) - .35 * np.exp(-((f - 6000) / 2500) ** 2)
    thick = np.fft.irfft(spectrum, n)
    wet = reverb(thick, .9, .25)
    tail = len(wet) - n
    looped = wet[:n].copy()
    looped[:tail] += wet[n:]  # the reverb tail wraps round
    # Detuned layers do not end where they start: crossfade the last 0.4 s into the first.
    m = int(.4 * RATE)
    fade = np.linspace(0, 1, m)
    seamless = looped[m:].copy()
    seamless[-m:] = seamless[-m:] * (1 - fade) + looped[:m] * fade
    write(out / name, seamless)


def main(out, originals):
    out, originals = Path(out), Path(originals)
    whistles(out)
    for name in ('crowd01.wav', 'crowd02.wav'):
        crowd(out, name, originals)
    print('OK: whistle2.wav, whistle3.wav synthesised; crowd01/02 thickened')


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])

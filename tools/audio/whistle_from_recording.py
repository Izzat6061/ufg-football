#!/usr/bin/env python3
"""UFG Football 2027.28: referee whistles from a real recording instead of the synthesized tone.

Source: "218318_splicesound_referee-whistle-blow-gymnasium.wav" by splicesound (Freesound
#218318, mirrored on Wikimedia Commons), CC0 1.0 - one referee whistle blow in a gym, 48 kHz,
24 bit. The synthesized whistles of 2027.16 sounded like a test tone.

whistle2.wav  short whistle (fouls, offside, restarts): the blow as recorded, trimmed, with its
              own room tail faded out.
whistle3.wav  long whistle (kick-off, half and full time): the steady middle of the blow is
              looped with 40 ms equal-power crossfades to ~1.1 s, then the recorded release.

Usage: whistle_from_recording.py <recording.wav> <assets/media/sounds>
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-15.
"""
import sys
import wave
from pathlib import Path

import numpy as np

RATE = 44100


def read_any(path):
    with wave.open(str(path), 'rb') as w:
        sr, ch, sw, n = w.getframerate(), w.getnchannels(), w.getsampwidth(), w.getnframes()
        raw = np.frombuffer(w.readframes(n), np.uint8).reshape(-1, sw)
    if sw == 3:
        v = raw[:, 0].astype(np.int32) | (raw[:, 1].astype(np.int32) << 8) | (raw[:, 2].astype(np.int32) << 16)
        v = np.where(v >= 1 << 23, v - (1 << 24), v) / float(1 << 23)
    elif sw == 2:
        v = raw.view('<i2').reshape(-1).astype(float) / 32768
    else:
        raise SystemExit(f'unsupported sample width {sw}')
    v = v.reshape(-1, ch).mean(1)
    # Resample to the game's 44.1 kHz (band-limited: FFT resampling of the whole clip).
    if sr != RATE:
        m = int(round(len(v) * RATE / sr))
        spectrum = np.fft.rfft(v)
        out = np.fft.irfft(spectrum[:m // 2 + 1] if m < len(v) else np.pad(spectrum, (0, m // 2 + 1 - len(spectrum))), m)
        v = out * m / len(v)
    return v


def write(path, signal):
    signal = signal / max(1e-9, np.abs(signal).max()) * .89
    with wave.open(str(path), 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes((signal * 32767).astype('<i2').tobytes())


def envelope(x, win=441):
    return np.sqrt(np.convolve(x * x, np.ones(win) / win, 'same'))


def main():
    source, out = Path(sys.argv[1]), Path(sys.argv[2])
    x = read_any(source)
    env = envelope(x)
    loud = np.nonzero(env > env.max() * .25)[0]
    start, stop = int(loud[0]), int(loud[-1])
    attack = max(0, start - int(.015 * RATE))
    tail = min(len(x), stop + int(.45 * RATE))
    fade = np.ones(tail - attack)
    n_in, n_out = int(.004 * RATE), int(.25 * RATE)
    fade[:n_in] = np.linspace(0, 1, n_in)
    fade[-n_out:] = np.linspace(1, 0, n_out) ** 2
    short = x[attack:tail] * fade
    write(out / 'whistle2.wav', short)

    # Long whistle: loop the steady middle of the blow.
    mid_a = start + int((stop - start) * .30)
    mid_b = start + int((stop - start) * .70)
    seg = x[mid_a:mid_b]
    cross = int(.04 * RATE)
    t = np.linspace(0, np.pi / 2, cross)
    head = x[attack:mid_b]
    body = head.copy()
    target = int(1.1 * RATE)
    while len(body) < target:
        a, b = body[-cross:], seg[:cross]
        body = np.concatenate([body[:-cross], a * np.cos(t) + b * np.sin(t), seg[cross:]])
    release = x[stop - int(.05 * RATE):tail]
    a, b = body[-cross:], release[:cross]
    long = np.concatenate([body[:-cross], a * np.cos(t) + b * np.sin(t), release[cross:]])
    f = np.ones(len(long))
    f[:n_in] = np.linspace(0, 1, n_in)
    f[-n_out:] = np.linspace(1, 0, n_out) ** 2
    write(out / 'whistle3.wav', long * f)
    print(f'OK: whistle2.wav {len(short) / RATE:.2f} s, whistle3.wav {len(long) / RATE:.2f} s from {source.name}')


if __name__ == '__main__':
    main()

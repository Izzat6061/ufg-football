#!/usr/bin/env python3
"""UFG Football 2027.28: crowd loops from a real football match recording.

Source: "WWS FootballAustriavs.Sweden.ogg", Work With Sounds / Torsten Nilsson, CC BY 4.0
(Wikimedia Commons; recorded 2014-09-08 in the neutral section of the Ernst Happel Stadium,
Vienna, Austria - Sweden, EURO 2016 qualifier, 1-1): 3:47 of a real stadium - murmur, chants,
the roar of chances. The loops of 2027.16 (Gregor Quendel, CC BY 4.0, thickened by
make_sounds.py) were a uniform hiss; they stay underneath as the far stands.

crowd01.wav  ambient loop (played all match, louder with excitement): 140-178 s of the
             recording + the old ambient loop at half level.
crowd02.wav  reaction loop (faded in on chances and goals): the roar at 46-62 s and the chant
             at 74-96 s + the old reaction loop at 40%.
Both: mono 44.1 kHz, seamless (1.5 s equal-power loop crossfade), RMS matched to the loops
they replace so the engine's crowd mix (Match crowd gains) keeps its balance.

Usage: crowd_from_recording.py <recording.ogg> <old crowd01.wav> <old crowd02.wav> <assets/media/sounds>
Needs ffmpeg to decode the Ogg Vorbis file.
UFG_MODIFIED_NOTICE: UFG Football 2027, 2026-12-15.
"""
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

import numpy as np

RATE = 44100


def read(path):
    with wave.open(str(path), 'rb') as w:
        assert w.getframerate() == RATE and w.getsampwidth() == 2
        x = np.frombuffer(w.readframes(w.getnframes()), '<i2').astype(float) / 32768
        return x.reshape(-1, w.getnchannels()).mean(1)


def write(path, x):
    peak = np.abs(x).max()
    if peak > .95:
        x = x * (.95 / peak)
    with wave.open(str(path), 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes((x * 32767).astype('<i2').tobytes())


def rms(x):
    return float(np.sqrt(np.mean(x * x)))


def cut(x, a, b):
    return x[int(a * RATE):int(b * RATE)]


def join(a, b, seconds=.8):
    n = int(seconds * RATE)
    t = np.linspace(0, np.pi / 2, n)
    return np.concatenate([a[:-n], a[-n:] * np.cos(t) + b[:n] * np.sin(t), b[n:]])


def loop(x, seconds=1.5):
    """The end crossfades into the start; the result repeats without a seam."""
    n = int(seconds * RATE)
    t = np.linspace(0, np.pi / 2, n)
    head = x[:n] * np.sin(t) + x[-n:] * np.cos(t)
    return np.concatenate([head, x[n:-n]])


def bed(old, length):
    reps = int(np.ceil(length / len(old)))
    return np.tile(old, reps)[:length]


def main():
    recording, old1, old2, out = map(Path, sys.argv[1:5])
    with tempfile.TemporaryDirectory() as tmp:
        wav = Path(tmp) / 'crowd.wav'
        subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', str(recording), '-ac', '1',
                        '-ar', str(RATE), str(wav)], check=True)
        x = read(wav)
    a1, a2 = read(old1), read(old2)

    ambient = loop(cut(x, 140, 178))
    ambient = ambient / rms(ambient) * rms(a1)
    ambient = ambient + .5 * bed(a1, len(ambient))
    ambient = ambient / rms(ambient) * rms(a1)

    reaction = loop(join(cut(x, 46, 62), cut(x, 74, 96)))
    reaction = reaction / rms(reaction) * rms(a2)
    reaction = reaction + .4 * bed(a2, len(reaction))
    reaction = reaction / rms(reaction) * rms(a2)

    write(out / 'crowd01.wav', ambient)
    write(out / 'crowd02.wav', reaction)
    print(f'OK: crowd01.wav {len(ambient) / RATE:.1f} s, crowd02.wav {len(reaction) / RATE:.1f} s')


if __name__ == '__main__':
    main()

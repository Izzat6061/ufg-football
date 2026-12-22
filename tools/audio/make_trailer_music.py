#!/usr/bin/env python3
"""Music of the UFG Football 2027 trailer (2027.56): composed and synthesised here, note by note.

No samples and no third-party recordings: every sound is a sum of oscillators and filtered noise.

    python3 tools/audio/make_trailer_music.py project/app/src/main/assets/media/trailer

  trailer_opening.ogg  the title, the stadium, the fan clubs, the walk-out, five close-ups
  trailer_attack.ogg   the move: a string ostinato that never stops rising
  trailer_goal.ogg     the ball in the net and the celebration

The beat is .425 s: four beats are one close-up of the opening (ufg::trailer::StarShot, 1.7 s), so
every cut to a star falls on a drum. Needs numpy and ffmpeg (libvorbis).
"""
import os
import subprocess
import sys
import wave

import numpy as np

RATE = 44100
BEAT = .425
rng = np.random.default_rng(2756)


def hz(note):
    """'D3', 'Bb2', 'F#4' -> Hz."""
    names = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}
    step = names[note[0]] + note.count('#') - note[1:].count('b')
    return 440. * 2 ** ((step + 12 * (int(note[-1]) + 1) - 69) / 12)


class Track:
    def __init__(self, seconds):
        self.n = int(seconds * RATE)
        self.dry = np.zeros((self.n, 2))
        self.wet = np.zeros((self.n, 2))

    def add(self, at, sound, gain=1., pan=0., room=.3):
        """`pan` -1 left .. 1 right, `room`: how much of it goes to the hall."""
        i = int(at * RATE)
        if i < 0:
            sound, i = sound[-i:], 0
        sound = sound[:max(0, self.n - i)]
        if not len(sound):
            return
        if sound.ndim == 1:
            angle = (pan + 1) * np.pi / 4
            sound = sound[:, None] * np.array([np.cos(angle), np.sin(angle)]) * 1.2
        self.dry[i:i + len(sound)] += sound * gain * (1 - .5 * room)
        self.wet[i:i + len(sound)] += sound * gain * room


def times(seconds):
    return np.arange(int(seconds * RATE)) / RATE


def swell(t, seconds, attack, release):
    return np.minimum(1, t / attack) ** 1.4 * np.clip((seconds + release - t) / release, 0, 1) ** 1.5


def band(noise, low, high):
    """Noise between two frequencies (soft edges)."""
    spectrum = np.fft.rfft(noise)
    f = np.fft.rfftfreq(len(noise), 1 / RATE)
    spectrum *= 1 / (1 + (low / np.maximum(f, 1)) ** 4) / (1 + (f / high) ** 4)
    return np.fft.irfft(spectrum, len(noise))


def strings(note, seconds, bright=9., attack=.5, release=.9, voices=6):
    """A section: detuned bowed voices, each with its own vibrato and place on the stage."""
    t = times(seconds + release)
    f0 = hz(note)
    out = np.zeros((len(t), 2))
    for v in range(voices):
        cents = rng.normal(0, 7)
        rate, depth = rng.uniform(4.6, 5.8), rng.uniform(.0018, .0036)
        f = f0 * 2 ** (cents / 1200)
        phase = 2 * np.pi * f * t + depth * f / rate * np.sin(2 * np.pi * rate * t + rng.uniform(0, 6))
        tone = np.zeros_like(t)
        for k in range(1, int(min(26, 9000 / f0)) + 1):
            tone += np.sin(k * phase + rng.uniform(0, 6)) / k * np.exp(-k / bright)
        pan = rng.uniform(.25, .75)
        out += tone[:, None] * np.array([1 - pan, pan])
    return out * (swell(t, seconds, attack, release) / voices)[:, None]


def spiccato(note, accent=1., bright=11.):
    """One short bow stroke."""
    t = times(.34)
    f0 = hz(note)
    tone = np.zeros_like(t)
    for d in (-5, 0, 6):
        f = f0 * 2 ** (d / 1200)
        for k in range(1, int(min(22, 9000 / f0)) + 1):
            tone += np.sin(2 * np.pi * k * f * t + k * d) / k * np.exp(-k / bright - t * (5 + 1.6 * k))
    scratch = band(rng.normal(size=len(t)), 1800, 5200) * np.exp(-t * 60) * .25
    return (tone / 3 + scratch) * np.minimum(1, t / .006) * np.exp(-t * 4) * np.clip((.34 - t) / .05, 0, 1) * accent


def brass(note, seconds, force=1., attack=.07, release=.35):
    """Horns and trombones: the louder, the brighter."""
    t = times(seconds + release)
    f0 = hz(note)
    env = swell(t, seconds, attack, release) * (.82 + .18 * np.exp(-t * 3))
    out = np.zeros_like(t)
    for cents in (-6, 1, 7):
        f = f0 * 2 ** (cents / 1200)
        phase = 2 * np.pi * f * t + .012 * np.sin(2 * np.pi * 5.1 * t) * np.minimum(1, t / .6)
        for k in range(1, int(min(20, 8000 / f0)) + 1):
            out += np.sin(k * phase) * k ** -.7 * env ** (1 + .16 * k) * np.exp(-k / (3.2 + 4.8 * force))
    return out / 3 * env * force


def choir(note, seconds, attack=.6, release=1.1):
    """An open "ah": voices through the resonances of a mouth."""
    t = times(seconds + release)
    f0 = hz(note)
    formants = ((750, 130, 1.), (1180, 160, .55), (2700, 260, .20), (3400, 300, .10))
    out = np.zeros((len(t), 2))
    for v in range(7):
        f = f0 * 2 ** (rng.normal(0, 9) / 1200)
        rate = rng.uniform(4.8, 6.2)
        phase = 2 * np.pi * f * t + rng.uniform(.4, .9) * .006 * f / rate * np.sin(2 * np.pi * rate * t + v)
        tone = np.zeros_like(t)
        for k in range(1, int(4200 / f0) + 1):
            at = k * f0
            gain = sum(g / (1 + ((at - c) / w) ** 2) for c, w, g in formants) + .05 / k
            tone += np.sin(k * phase + rng.uniform(0, 6)) * gain
        pan = rng.uniform(.2, .8)
        out += tone[:, None] * np.array([1 - pan, pan])
    return out * (swell(t, seconds, attack, release) / 5)[:, None]


def drum(force=1., low=46., long=1.1):
    """A big drum: the skin falls in pitch, the stick clicks."""
    t = times(long * 1.6)
    f = low + low * 1.3 * np.exp(-t * 22)
    skin = np.sin(2 * np.pi * np.cumsum(f) / RATE) * np.exp(-t * 4.2 / long)
    over = np.sin(2 * np.pi * np.cumsum(f * 1.59) / RATE) * np.exp(-t * 9 / long) * .4
    stick = band(rng.normal(size=len(t)), 300, 3200) * np.exp(-t * 55) * .9
    return np.tanh((skin + over + stick) * 1.5 * force) * np.minimum(1, t / .002)


def boom():
    """The hit of a cinema trailer: a very low fall with a long tail."""
    t = times(4.2)
    f = 31 + 46 * np.exp(-t * 5)
    low = np.sin(2 * np.pi * np.cumsum(f) / RATE) * np.exp(-t * 1.25)
    crack = band(rng.normal(size=len(t)), 90, 2600) * np.exp(-t * 9) * 1.1
    return np.tanh((low * 1.6 + crack) * 1.3) * np.minimum(1, t / .002)


def cymbal(seconds=3.2):
    t = times(seconds)
    left, right = (band(rng.normal(size=len(t)), 5200, 15000) for _ in range(2))
    return np.stack([left, right], 1) * (np.exp(-t * 2.1) * np.minimum(1, t / .003))[:, None]


def riser(seconds, low=300., high=9000.):
    """Air that comes closer and stops dead."""
    t = times(seconds)
    k = t / seconds
    steps = 10
    out = np.zeros_like(t)
    noise = rng.normal(size=len(t))
    for i in range(steps):
        centre = low * (high / low) ** (i / (steps - 1))
        weight = np.exp(-((k * (steps - 1) - i) / 1.3) ** 2)
        out += band(noise, centre * .7, centre * 1.4) * weight
    return out * k ** 2.4 * np.clip((seconds - t) / .02, 0, 1) * 2.2


def heart(force=1.):
    t = times(.7)
    beat = np.sin(2 * np.pi * np.cumsum(42 + 30 * np.exp(-t * 30)) / RATE) * np.exp(-t * 11)
    out = beat.copy()
    late = int(.23 * RATE)
    out[late:] += beat[:-late] * .7
    return out * force


def hall(x, seconds=2.6, damp=3400.):
    """A concert hall: the decaying noise of two different walls."""
    t = times(seconds)
    out = np.zeros_like(x)
    size = 1 << int(np.ceil(np.log2(len(x) + len(t))))
    for c in range(2):
        tail = band(rng.normal(size=len(t)), 160, damp) * np.exp(-t * 6.9 / seconds)
        tail[:int(.018 * RATE)] *= .2
        tail /= np.sqrt((tail ** 2).sum())
        out[:, c] = np.fft.irfft(np.fft.rfft(x[:, c], size) * np.fft.rfft(tail, size), size)[:len(x)]
    return out


def chord(track, at, seconds, low, notes, gain=.3, **kw):
    for n in low:
        track.add(at, strings(n, seconds, bright=6., **kw), gain * 1.25, room=.45)
    for n in notes:
        track.add(at, strings(n, seconds, **kw), gain, room=.55)


def opening():
    t = Track(32.6)
    # the title: a low D, a heart, one bell of light
    chord(t, .2, 3.0, ['D1', 'D2'], ['A2'], .26, attack=1.6, release=1.6)
    for k in range(3):
        t.add(.55 + k * 1.02, heart(), .55, room=.25)
    t.add(.9, choir('A3', 1.9, attack=1.2), .10, room=.8)
    t.add(1.2, riser(2.2), .28, room=.4)
    # the stadium wakes up
    at = 3.4
    t.add(at, boom(), .95, room=.35)
    t.add(at, cymbal(), .16, room=.5)
    bars = [(at, 2.7, ['D2', 'D3'], ['F3', 'A3', 'D4']), (at + 2.7, 2.7, ['Bb1', 'Bb2'], ['F3', 'Bb3', 'D4'])]
    for a, d, low, up in bars:
        chord(t, a, d, low, up, .24, attack=.35)
    t.add(at + .2, brass('D3', 2.2, .55, attack=.5), .30, room=.55)
    t.add(at + 2.7, brass('F3', 1.2, .6, attack=.3), .30, room=.55)
    t.add(at + 4.0, brass('G3', 1.2, .65, attack=.2), .30, room=.55)
    # the fan clubs: drums of the stands under a horn call
    for a, d, low, up in [(8.8, 3.0, ['F1', 'F2'], ['C3', 'A3', 'F4']), (11.8, 2.2, ['C2', 'C3'], ['G3', 'C4', 'E4'])]:
        t.add(a, boom(), .6, room=.35)
        chord(t, a, d, low, up, .25, attack=.18)
    for k in range(12):
        a = 8.8 + k * BEAT
        t.add(a, drum(.9 if k % 4 == 0 else .55, 58, .6), .42, pan=(-.3, .3)[k % 2], room=.3)
    for a, n, d in [(8.9, 'A3', .7), (9.7, 'C4', .7), (10.5, 'F4', 1.2), (11.9, 'E4', .8), (12.8, 'D4', .5), (13.35, 'C4', .6)]:
        t.add(a, brass(n, d, .75), .27, room=.55)
    # the banner goes up: one held breath
    t.add(14.0, boom(), .7, room=.4)
    chord(t, 14.0, 4.0, ['Bb1', 'Bb2'], ['F3', 'D4', 'F4'], .24, attack=1.0)
    for i, n in enumerate(['D4', 'F4']):
        t.add(14.2 + i * .1, choir(n, 3.5, attack=1.6), .12, room=.8)
    t.add(15.4, riser(2.6), .42, room=.4)
    # the walk-out and the five stars: every cut on a drum
    ostinato = {'D': ['D3', 'A3', 'D4', 'A3'], 'Bb': ['D3', 'Bb3', 'D4', 'Bb3'], 'F': ['C3', 'A3', 'C4', 'A3'],
                'C': ['C3', 'G3', 'C4', 'G3'], 'G': ['D3', 'G3', 'Bb3', 'G3'], 'A': ['C#3', 'A3', 'C#4', 'A3']}
    plan = [(18.0, 3.0, 'D', ['D1', 'D2'], ['A3', 'D4', 'F4'], 'D4'),
            (21.0, 1.7, 'Bb', ['Bb1', 'Bb2'], ['F3', 'Bb3', 'D4'], 'F4'),
            (22.7, 1.7, 'F', ['F1', 'F2'], ['A3', 'C4', 'F4'], 'A4'),
            (24.4, 1.7, 'C', ['C2', 'C3'], ['G3', 'C4', 'E4'], 'G4'),
            (26.1, 1.7, 'G', ['G1', 'G2'], ['G3', 'Bb3', 'D4'], 'Bb4'),
            (27.8, 1.9, 'A', ['A1', 'A2'], ['A3', 'C#4', 'E4'], 'A4')]
    for k, (a, d, name, low, up, top) in enumerate(plan):
        t.add(a, boom(), .75, room=.35)
        t.add(a, cymbal(2.2), .10, room=.5)
        chord(t, a, d, low, up, .22 + .012 * k, attack=.08, release=.5)
        t.add(a, brass(top, d * .8, .6 + .07 * k), .22, room=.55)
        t.add(a, brass(low[1], d * .8, .8 + .05 * k), .24, room=.5)
        if k > 1:
            t.add(a, choir(up[2], d, attack=.15, release=.5), .10 + .01 * k, room=.8)
        for i in range(int(round(d / (BEAT / 2)))):
            note = ostinato[name][i % 4]
            t.add(a + i * BEAT / 2, spiccato(note, 1. if i % 4 == 0 else .7), .30, pan=-.25, room=.35)
        for i in range(1, int(d / BEAT)):
            t.add(a + i * BEAT, drum(.6, 62, .5), .36, pan=(.35, -.35)[i % 2], room=.3)
    # cut to black: only the air is left, the heart starts again
    t.add(29.5, boom(), 1.0, room=.6)
    t.add(29.9, choir('D4', 1.4, attack=.8), .07, room=.9)
    for k in range(2):
        t.add(30.35 + k * .95, heart(), .6, room=.2)
    return t, 2.2


def attack():
    # As long as the move may take: the goal cue cuts it off, wherever it is.
    t = Track(27.)
    steps = [('D', ['D1', 'D2'], ['D3', 'A3', 'D4', 'F4', 'D4', 'A3']), ('F', ['F1', 'F2'], ['F3', 'A3', 'C4', 'F4', 'C4', 'A3']),
             ('G', ['G1', 'G2'], ['G3', 'Bb3', 'D4', 'G4', 'D4', 'Bb3']), ('Bb', ['Bb1', 'Bb2'], ['Bb3', 'D4', 'F4', 'Bb4', 'F4', 'D4']),
             ('C', ['C2', 'C3'], ['C4', 'E4', 'G4', 'C5', 'G4', 'E4']), ('A', ['A1', 'A2'], ['A3', 'C#4', 'E4', 'A4', 'E4', 'C#4'])]
    bar = BEAT * 6
    t.add(0, boom(), .55, room=.4)
    for b in range(10):
        name, low, run = steps[min(b, 5)]
        a, force = b * bar, min(1., .34 + .12 * b)
        chord(t, a, bar, low, [run[1], run[3]] if b > 1 else [run[1]], .13 + .10 * force, attack=.25, release=.4)
        for i in range(12):
            t.add(a + i * BEAT / 2, spiccato(run[i % 6], 1. if i % 3 == 0 else .72, 7 + 6 * force), .20 + .18 * force,
                  pan=-.3, room=.35)
            if b > 1:
                t.add(a + i * BEAT / 2, spiccato(run[(i + 2) % 6], .7, 6 + 6 * force), .10 + .12 * force, pan=.4, room=.4)
        for i in range(6):
            strong = i in (0, 3)
            if b or strong:
                t.add(a + i * BEAT, drum(.5 + .5 * force if strong else .4 + .2 * force, 52 if strong else 66, .6),
                      .22 + .30 * force, pan=(0, .3, -.3)[i % 3], room=.3)
        if b > 2:
            t.add(a, brass(low[1], bar * .85, force), .22 * force, room=.5)
        if b > 3:
            t.add(a, choir(run[3], bar, attack=.3, release=.4), .13 * force, room=.8)
            for i in range(12):
                t.add(a + i * BEAT / 2, drum(.35 + .02 * i, 78, .3), .20, pan=.2 * (-1) ** i, room=.3)
    t.add(0, riser(5 * bar), .30, room=.3)
    return t, 1.6


def goal():
    t = Track(26.)
    # the ball hits the net
    t.add(0, boom(), 1.05, room=.35)
    t.add(0, cymbal(4.), .28, room=.5)
    # out of the roar: D major, wide open
    plan = [(.0, 2.55, ['D1', 'D2'], ['F#3', 'A3', 'D4', 'F#4'], [('A4', 1.6), ('B4', .4), ('C#5', .4)]),
            (2.55, 2.55, ['A1', 'A2'], ['E3', 'A3', 'C#4', 'E4'], [('D5', 1.6), ('C#5', .4), ('A4', .4)]),
            (5.1, 2.55, ['B1', 'B2'], ['F#3', 'B3', 'D4', 'F#4'], [('B4', 1.6), ('A4', .4), ('F#4', .4)]),
            (7.65, 2.55, ['G1', 'G2'], ['G3', 'B3', 'D4', 'G4'], [('G4', 1.2), ('A4', .6), ('B4', .6)]),
            (10.2, 2.55, ['D1', 'D2'], ['F#3', 'A3', 'D4', 'F#4'], [('A4', 1.6), ('B4', .4), ('C#5', .4)]),
            (12.75, 2.55, ['Bb1', 'Bb2'], ['F3', 'Bb3', 'D4', 'F4'], [('D5', 2.4)]),
            (15.3, 2.55, ['C2', 'C3'], ['G3', 'C4', 'E4', 'G4'], [('E5', 2.4)])]
    for k, (a, d, low, up, tune) in enumerate(plan):
        if k:
            t.add(a, boom(), .6, room=.35)
            t.add(a, cymbal(2.2), .12, room=.5)
        chord(t, a, d, low, up, .20, attack=.06, release=.45)
        t.add(a, brass(low[1], d * .9, .9), .26, room=.5)
        for n in up[1:3]:
            t.add(a, choir(n, d, attack=.12, release=.5), .10, room=.8)
        b = a
        for n, long in tune:
            t.add(b, brass(n, long * .95, .95), .27, pan=.1, room=.55)
            t.add(b, strings(n, long, bright=12, attack=.06, release=.3), .26, pan=-.1, room=.55)
            b += long * d / 2.55
        for i in range(12):
            t.add(a + i * d / 12, spiccato(up[(0, 2, 3, 2)[i % 4]], 1. if i % 3 == 0 else .7, 12), .24, pan=-.3, room=.35)
        for i in range(6):
            t.add(a + i * d / 6, drum(.95 if i in (0, 3) else .55, 54 if i in (0, 3) else 68, .6), .42,
                  pan=(0, .3, -.3)[i % 3], room=.3)
    # the last chord stays under the end card
    a = 17.85
    t.add(a, boom(), 1., room=.5)
    t.add(a, cymbal(4.), .22, room=.6)
    chord(t, a, 4.2, ['D1', 'D2'], ['F#3', 'A3', 'D4', 'F#4', 'A4'], .24, attack=.05, release=3.)
    for n, g in (('D3', .3), ('A3', .24), ('D4', .24), ('F#4', .2)):
        t.add(a, brass(n, 3.4, .95, release=1.6), g, room=.55)
    for n in ('D4', 'A4'):
        t.add(a, choir(n, 4.2, release=3.), .12, room=.85)
    return t, 3.0


def master(track, seconds, level):
    x = track.dry + hall(track.wet, seconds) * 1.15
    x = x - np.mean(x, 0)
    x = x / np.percentile(np.abs(x), 99.7) * .78
    x = np.tanh(x * 1.1) / np.tanh(1.1)
    fade = int(.35 * RATE)
    x[-fade:] *= np.linspace(1, 0, fade)[:, None] ** 1.5
    return np.clip(x * level, -.97, .97)


def save(path, x):
    tmp = path + '.wav'
    with wave.open(tmp, 'wb') as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes((x * 32767).astype('<i2').tobytes())
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-i', tmp, '-c:a', 'libvorbis', '-q:a', '5', '-map_metadata', '-1', '-fflags', '+bitexact', '-flags:a', '+bitexact',
                    path], check=True)
    os.remove(tmp)


if __name__ == '__main__':
    out = sys.argv[1]
    only = sys.argv[2:] or ['opening', 'attack', 'goal']
    for name, make, level in (('opening', opening, .74), ('attack', attack, .66), ('goal', goal, .80)):
        if name in only:
            save(os.path.join(out, 'trailer_%s.ogg' % name), master(*make(), level))
            print(name, 'ok')

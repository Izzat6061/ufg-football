#!/usr/bin/env python3
"""The sound of the UFG Football 2027 trailer: one track for the whole film (2027.57, 2027.58).

    python3 tools/audio/make_trailer_music.py project/app/src/main/assets

writes media/trailer/trailer_film.m4a, second for second what the film shows
(src/onthepitch/mobiletrailer.hpp): the music, composed and synthesised here note by note (every
sound a sum of oscillators and filtered noise, no samples), and over it the stadium - the kicks, the
net and the stands of the game itself (media/sounds), and the call of the stand at the landing of
the leap (make_stand_call.py). tools/film/finish.sh puts it into the video; the live trailer plays
this file beside its picture.

The beat is .425 s: four beats are one close-up of the opening (ufg::trailer::StarShot, 1.7 s), so
every cut to a star falls on a drum. The moments of the move come from the recording of the scene
(media/film/trailer.ufm, track "marks"). Needs numpy and ffmpeg.
"""
import os
import struct
import subprocess
import sys
import tempfile
import wave

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_stand_call  # noqa: E402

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


# --- the film (seconds): ufg::trailer of mobiletrailer.hpp
ATTACK = 32.0
WALK = 18.0
STARS = 23.1
# seconds of the recorded scene (tools/mocap/film_scenes.py)
RAINBOW, SLALOM, STEPOVERS, LANDING = 8.55, 14.6, 17.2, 30.74


def tracks_of(path):
    """The plain tracks of a recorded scene: {name: (first second, rate, [n, values])}."""
    with open(path, 'rb') as f:
        data = f.read()
    at, out = 8, {}
    for _ in range(struct.unpack('<H', data[6:8])[0]):
        name = data[at:at + 16].split(b'\0')[0].decode()
        start, rate, count, bones, values = struct.unpack('<f4H', data[at + 16:at + 28])
        at += 52
        if values:
            out[name] = (start, rate, np.frombuffer(data[at:at + 4 * count * values], '<f4').reshape(count, values))
        at += 4 * count * values if values else 2 * count * (3 + 4 * bones)
    return out


def marks(path):
    """The moments of the recorded scene, seconds from the start of the move. The camera runs slowly
    at the great ones: every lens says which second of the scene (its last value) it shows when."""
    plain = tracks_of(path)
    v = plain['marks'][2][0]

    def film(scene, after=0.):
        for name in sorted(n for n in plain if n.startswith('cam')):
            start, rate, lens = plain[name]
            if lens[0, -1] <= scene <= lens[-1, -1] and start >= after:
                return start + float(np.interp(scene, lens[:, -1], np.arange(len(lens)))) / rate
        raise SystemExit('nobody films second %.2f of the scene' % scene)
    return dict(strike=v[0], net=v[1], fans=v[2], joy=v[3], last=v[4], passes=v[5:9],
                rainbow=film(RAINBOW), slalom=film(SLALOM), stepovers=film(STEPOVERS), landing=film(LANDING))


def opening(t):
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
    plan = [(WALK, 2.55, 'D', ['D1', 'D2'], ['A3', 'D4', 'F4'], 'D4'),
            (WALK + 2.55, 2.55, 'D', ['D1', 'D2'], ['F3', 'A3', 'D4'], 'F4')]
    for k, bar in enumerate([('Bb', ['Bb1', 'Bb2'], ['F3', 'Bb3', 'D4'], 'F4'), ('F', ['F1', 'F2'], ['A3', 'C4', 'F4'], 'A4'),
                             ('C', ['C2', 'C3'], ['G3', 'C4', 'E4'], 'G4'), ('G', ['G1', 'G2'], ['G3', 'Bb3', 'D4'], 'Bb4'),
                             ('A', ['A1', 'A2'], ['A3', 'C#4', 'E4'], 'A4')]):
        plan.append((STARS + 1.7 * k, 1.7 if k < 4 else ATTACK - STARS - 6.8) + bar)
    for k, (a, d, name, low, up, top) in enumerate(plan):
        t.add(a, boom(), .75 if k != 1 else .45, room=.35)
        t.add(a, cymbal(2.2), .10, room=.5)
        chord(t, a, d, low, up, .22 + .010 * k, attack=.08, release=.5)
        t.add(a, brass(top, d * .8, .6 + .06 * k), .22, room=.55)
        t.add(a, brass(low[1], d * .8, .8 + .04 * k), .24, room=.5)
        if k > 2:
            t.add(a, choir(up[2], d, attack=.15, release=.5), .10 + .01 * k, room=.8)
        for i in range(int(round(d / (BEAT / 2)))):
            note = ostinato[name][i % 4]
            t.add(a + i * BEAT / 2, spiccato(note, 1. if i % 4 == 0 else .7), .30, pan=-.25, room=.35)
        for i in range(1, int(round(d / BEAT))):
            t.add(a + i * BEAT, drum(.6, 62, .5), .36, pan=(.35, -.35)[i % 2], room=.3)
    # the last of them stays longer: a roll of drums into the kick-off
    for i in range(8):
        t.add(ATTACK - (8 - i) * BEAT / 4, drum(.35 + .07 * i, 70, .35), .20 + .03 * i, pan=.25 * (-1) ** i, room=.3)
    t.add(ATTACK - 1.5, riser(1.5), .36, room=.4)


def attack(t, m):
    """The move: a string ostinato that never stops rising, up to the strike; then only the ball flies."""
    steps = [('D', ['D1', 'D2'], ['D3', 'A3', 'D4', 'F4', 'D4', 'A3']), ('F', ['F1', 'F2'], ['F3', 'A3', 'C4', 'F4', 'C4', 'A3']),
             ('G', ['G1', 'G2'], ['G3', 'Bb3', 'D4', 'G4', 'D4', 'Bb3']), ('Bb', ['Bb1', 'Bb2'], ['Bb3', 'D4', 'F4', 'Bb4', 'F4', 'D4']),
             ('C', ['C2', 'C3'], ['C4', 'E4', 'G4', 'C5', 'G4', 'E4']), ('A', ['A1', 'A2'], ['A3', 'C#4', 'E4', 'A4', 'E4', 'C#4'])]
    bar = BEAT * 6
    t.add(ATTACK, boom(), .85, room=.4)
    t.add(ATTACK, cymbal(2.6), .14, room=.5)
    # ten bars: it rises through the passes, holds its breath for the ball over two heads, and climbs
    # again through the slalom and the last man
    bars = int(np.ceil(m['strike'] / bar))
    order = [0, 0, 1, 2, 3, 0, 1, 2, 3, 5]
    for b in range(bars):
        name, low, run = steps[order[max(0, min(len(order) - 1, b + len(order) - bars))]]
        a, k = ATTACK + b * bar, b / max(1, bars - 1)
        force = min(1., .48 + .52 * k ** .85)
        bar_now = min(bar, ATTACK + m['strike'] - a)
        chord(t, a, bar_now, low, [run[1], run[3]] if k > .2 else [run[1]], .13 + .10 * force, attack=.25, release=.4)
        for i in range(int(round(bar_now / (BEAT / 2)))):
            t.add(a + i * BEAT / 2, spiccato(run[i % 6], 1. if i % 3 == 0 else .72, 7 + 6 * force), .20 + .18 * force,
                  pan=-.3, room=.35)
            if k > .2:
                t.add(a + i * BEAT / 2, spiccato(run[(i + 2) % 6], .7, 6 + 6 * force), .10 + .12 * force, pan=.4, room=.4)
        for i in range(int(np.ceil(bar_now / BEAT - .05))):
            strong = i in (0, 3)
            if b or strong:
                t.add(a + i * BEAT, drum(.5 + .5 * force if strong else .4 + .2 * force, 52 if strong else 66, .6),
                      .22 + .30 * force, pan=(0, .3, -.3)[i % 3], room=.3)
        if k > .4:
            t.add(a, brass(low[1], bar_now * .85, force), .22 * force, room=.5)
        if k > .6:
            t.add(a, choir(run[3], bar_now, attack=.3, release=.4), .13 * force, room=.8)
            for i in range(int(round(bar_now / (BEAT / 2)))):
                t.add(a + i * BEAT / 2, drum(.35 + .02 * i, 78, .3), .20, pan=.2 * (-1) ** i, room=.3)
    t.add(ATTACK + m['strike'] - 5 * bar, riser(5 * bar), .26, room=.3)
    # what makes the stadium gasp: the heel flicks the ball up, the second man slides past, the feet
    # begin to fly over the ball
    for at, chord_of, size in ((m['rainbow'], ('D4', 'A4', 'D5'), .85), (m['slalom'], ('Bb3', 'F4', 'D5'), .6),
                               (m['stepovers'], ('A3', 'E4', 'C#5'), .6)):
        a = ATTACK + at
        t.add(a - 1.1, riser(1.1), .26 * size, room=.4)
        t.add(a, boom(), .7 * size, room=.5)
        t.add(a, cymbal(3.), .20 * size, room=.7)
        for n in chord_of:
            t.add(a, choir(n, 1.3, attack=.12, release=1.2), .13 * size, room=.85)
    # the strike, and the flight: the whole stadium holds its breath
    a, flight = ATTACK + m['strike'], m['net'] - m['strike']
    t.add(a, boom(), 1.1, room=.5)
    chord(t, a, flight - .1, ['D1', 'D2'], [], .30, attack=.05, release=.15)
    for n, g in (('A4', .15), ('D5', .12), ('E5', .08)):
        t.add(a, strings(n, flight - .1, bright=5, attack=flight * .6, release=.12), g, room=.6)
    for k in range(int(flight / 1.02)):
        t.add(a + .75 + k * 1.02, heart(), .75, room=.15)
    t.add(a, riser(flight), .62, room=.35)


def goal(t, m):
    zero = ATTACK + m['net']
    # the ball hits the net
    t.add(zero, boom(), 1.05, room=.35)
    t.add(zero, cymbal(4.), .28, room=.5)
    # out of the roar: D major, wide open
    plan = [(.0, 2.55, ['D1', 'D2'], ['F#3', 'A3', 'D4', 'F#4'], [('A4', 1.6), ('B4', .4), ('C#5', .4)]),
            (2.55, 2.55, ['A1', 'A2'], ['E3', 'A3', 'C#4', 'E4'], [('D5', 1.6), ('C#5', .4), ('A4', .4)]),
            (5.1, 2.55, ['B1', 'B2'], ['F#3', 'B3', 'D4', 'F#4'], [('B4', 1.6), ('A4', .4), ('F#4', .4)]),
            (7.65, 2.55, ['G1', 'G2'], ['G3', 'B3', 'D4', 'G4'], [('G4', 1.2), ('A4', .6), ('B4', .6)]),
            (10.2, 2.55, ['D1', 'D2'], ['F#3', 'A3', 'D4', 'F#4'], [('A4', 1.6), ('B4', .4), ('C#5', .4)])]
    # five bars, the last two through Bb and C, end where the emblem comes
    plan[3:] = [(7.65, 2.55, ['Bb1', 'Bb2'], ['F3', 'Bb3', 'D4', 'F4'], [('D5', 2.4)]),
                (10.2, 2.55, ['C2', 'C3'], ['G3', 'C4', 'E4', 'G4'], [('E5', 2.4)])]
    for k, (a, d, low, up, tune) in enumerate(plan):
        a += zero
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
    a = ATTACK + m['last']
    t.add(a, boom(), 1., room=.5)
    t.add(a, cymbal(4.), .22, room=.6)
    chord(t, a, 4.2, ['D1', 'D2'], ['F#3', 'A3', 'D4', 'F#4', 'A4'], .24, attack=.05, release=3.)
    for n, g in (('D3', .3), ('A3', .24), ('D4', .24), ('F#4', .2)):
        t.add(a, brass(n, 3.4, .95, release=1.6), g, room=.55)
    for n in ('D4', 'A4'):
        t.add(a, choir(n, 4.2, release=3.), .12, room=.85)


def master(track, seconds, level):
    x = track.dry + hall(track.wet, seconds) * 1.15
    x = x - np.mean(x, 0)
    x = x / np.percentile(np.abs(x), 99.7) * .78
    return np.tanh(x * 1.1) / np.tanh(1.1) * level


# --- the stadium ---------------------------------------------------------------------------------
def recording(path, speed=1.):
    """A sound of the game, stereo; `speed` below 1: as slow and as deep as the picture."""
    raw = subprocess.run(['ffmpeg', '-loglevel', 'error', '-i', path, '-ac', '2', '-ar', str(int(RATE / speed)), '-f', 's16le', '-'],
                         check=True, capture_output=True).stdout
    return np.frombuffer(raw, '<i2').reshape(-1, 2) / 32768.


def endless(x, seconds, cross=1.5):
    """The recording again and again, one run fading into the next."""
    n, c = int(seconds * RATE), int(cross * RATE)
    c = min(c, len(x) // 3)
    out = np.zeros((n + len(x), 2))
    fade = np.sin(np.linspace(0, np.pi / 2, c))[:, None]
    piece = x.copy()
    piece[:c] *= fade
    piece[-c:] *= fade[::-1]
    at = 0
    while at < n:
        out[at:at + len(piece)] += piece
        at += len(piece) - c
    return out[:n]


def envelope(points, n):
    t = np.arange(n) / RATE
    return np.interp(t, [p[0] for p in points], [p[1] for p in points])[:, None]


def stadium(sounds, m, seconds):
    n = int(seconds * RATE)
    out = np.zeros((n, 2))
    A, S, N, L = ATTACK, ATTACK + m['strike'], ATTACK + m['net'], ATTACK + m['last']
    B, M, F = A + m['rainbow'], A + m['slalom'], A + m['stepovers']
    calm = endless(recording(os.path.join(sounds, 'crowd01.wav')), seconds + 7)
    loud = endless(recording(os.path.join(sounds, 'crowd02.wav')), seconds + 7)
    calm /= np.sqrt(np.mean(calm ** 2)) + 1e-9
    loud /= np.sqrt(np.mean(loud ** 2)) + 1e-9
    out += calm[:n] * .055 * envelope([(0, 0), (2.4, .10), (3.6, .8), (8.8, 1.), (14, 1.), (18, .8), (A, .7),
                                       (S - 1, 1.), (S + .15, .35), (N - .1, .3), (N + .1, 1.), (L, 1.), (seconds - .4, 0)], n)
    out += loud[:n] * .070 * envelope([(0, 0), (3.4, 0), (8.6, .25), (9.1, .9), (13.7, .9), (14.3, .35), (17.8, .5), (18.3, .75),
                                       (A - .3, .7), (A + 1., .16), (B - .5, .20), (B + .5, .85), (B + 2.4, .28), (M - .3, .30),
                                       (M + .5, .75), (M + 2., .35), (F - .2, .40), (F + .5, .75), (S - .3, .9), (S + .2, .12), (N - .1, .12),
                                       (N + .12, 1.9), (N + 5, 1.5), (L, 1.1), (seconds - .4, 0)], n)
    # the roar of the goal: three crowds at once
    for k, delay in enumerate((.0, .11, .23)):
        at = int((N + delay) * RATE)
        roar = loud[int(RATE * (2.1 + 1.7 * k)):][:max(0, n - at)]
        out[at:at + len(roar)] += roar[:, ::(-1) ** k] * .05 * envelope([(0, 0), (.12, 1.), (2.5, .8), (7, 0)], len(roar))
    def put(at, x, gain):
        i = int(at * RATE)
        x = x[:max(0, n - i)]
        out[i:i + len(x)] += x / (np.abs(x).max() + 1e-9) * gain
    # the call: he comes down and the whole stand comes down with him
    put(A + m['landing'] - make_stand_call.LANDS, make_stand_call.call(), .62)
    kicks = [os.path.join(sounds, 'kick_0%d.wav' % k) for k in (2, 3, 4, 5)]
    for at, path in zip(m['passes'], kicks):
        put(A + at, recording(path), .34)
    put(S, recording(kicks[3]), .60)
    put(S, recording(kicks[1], .5), .55)
    # the net: a rush of cord
    t = times(.9)
    rush = band(rng.normal(size=len(t)), 900, 7000) * np.minimum(1, t / .015) * np.exp(-t * 6.5)
    put(N, np.stack([rush, np.roll(rush, 90)], 1), .34)
    return out


def save(path, x):
    with tempfile.TemporaryDirectory() as tmp:
        raw = os.path.join(tmp, 'film.wav')
        with wave.open(raw, 'wb') as w:
            w.setnchannels(2)
            w.setsampwidth(2)
            w.setframerate(RATE)
            w.writeframes((np.clip(x, -1, 1) * 32767).astype('<i2').tobytes())
        subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-i', raw, '-c:a', 'aac', '-b:a', '192k', '-map_metadata', '-1',
                        '-fflags', '+bitexact', '-flags:a', '+bitexact', '-movflags', '+faststart', path], check=True)


if __name__ == '__main__':
    assets = sys.argv[1]
    m = marks(os.path.join(assets, 'media/film/trailer.ufm'))
    length = ATTACK + m['last'] + 5.6
    tracks = [Track(length + .1) for _ in range(3)]
    opening(tracks[0])
    attack(tracks[1], m)
    goal(tracks[2], m)
    music = sum(master(t, hall_s, level) for t, hall_s, level in zip(tracks, (2.2, 1.6, 3.0), (.70, .68, .74)))
    x = music + stadium(os.path.join(assets, 'media/sounds'), m, len(music) / RATE)
    # nothing clips: a soft knee for the loudest moments
    x = np.where(np.abs(x) > .7, np.sign(x) * (.7 + .27 * np.tanh((np.abs(x) - .7) / .27)), x)
    end = int(.9 * RATE)
    x[-end:] *= np.linspace(1, 0, end)[:, None] ** 1.5
    save(os.path.join(assets, 'media/trailer/trailer_film.m4a'), x)
    print('%.2f s, peak %.2f' % (len(x) / RATE, np.abs(x).max()))

"""2027.52 referee whistles, cut from the two CC0 recordings already in the game
(whistle2.wav: one firm blast, whistle3.wav: one long blast; "Referee whistle blow
(gymnasium)" by splicesound, Freesound #218318, CC0 1.0 - see licenses/audio_sources.json).

    python3 make_whistles.py <media/sounds>

whistle_go.wav    short "pip" for kick-offs, free kicks and penalties
fouls and offside keep whistle2.wav itself (one firm blast)
whistle_half.wav  two blasts: half time
whistle_full.wav  three blasts, the last long: full time
"""
import sys, os, wave
import numpy as np

d = sys.argv[1]


def load(name):
    w = wave.open(os.path.join(d, name))
    assert w.getnchannels() == 1 and w.getsampwidth() == 2
    rate = w.getframerate()
    x = np.frombuffer(w.readframes(w.getnframes()), dtype='<i2').astype(np.float32) / 32768.0
    return x, rate


def blast(src, rate, length, attack=.012, release=.06):
    n = int(length * rate)
    seg = src[:n].copy()
    a, r = int(attack * rate), int(release * rate)
    seg[:a] *= np.linspace(0, 1, a)
    seg[-r:] *= np.linspace(1, 0, r) ** 1.5
    return seg


def tail(src, rate, start):
    """The natural decay after a blast, to end the last one in the room."""
    return src[int(start * rate):]


def resample(x, factor):
    # factor > 1 raises the pitch (shorter); simple linear interpolation is enough here
    idx = np.arange(0, len(x) - 1, factor)
    return np.interp(idx, np.arange(len(x)), x).astype(np.float32)


def silence(rate, s):
    return np.zeros(int(s * rate), np.float32)


def save(name, x, rate):
    x = np.clip(x, -1, 1)
    w = wave.open(os.path.join(d, name), 'wb')
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(rate)
    w.writeframes((x * 32767).astype('<i2').tobytes())
    w.close()
    print(name, round(len(x) / rate, 2), 's')


short, rate = load('whistle2.wav')   # ~0.45 s blast + decay
long_, rate3 = load('whistle3.wav')  # ~1.1 s blast + decay
assert rate == rate3
room = tail(short, rate, .45) * .9    # reverb tail of the short blast

go = np.concatenate([blast(resample(short, 1.03), rate, .22, release=.05), room[: int(.25 * rate)] * .5])
save('whistle_go.wav', go, rate)
half = np.concatenate([blast(short, rate, .40), silence(rate, .16),
                       blast(long_, rate, .75, release=.08), room])
save('whistle_half.wav', half, rate)
full = np.concatenate([blast(short, rate, .34), silence(rate, .14),
                       blast(resample(short, .99), rate, .34), silence(rate, .14),
                       blast(long_, rate, 1.05, release=.10), room])
save('whistle_full.wav', full * .95, rate)

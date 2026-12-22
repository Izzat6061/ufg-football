#!/usr/bin/env python3
"""UFG Football 2027 (2027.53, 2027.56): the officials' special clips - our own hand-made key frames.

  001_linesman_offside.anim  (specialvar1 4) the assistant referee signals offside: straight legs
      and back, eyes on the pitch, the flag arm straight up from the very first frame (the camera
      cuts to him with the flag already raised); frame 149 = frame 0, so the clip loops.
  002_linesman_offside_near.anim, 003_..._middle.anim, 004_..._far.anim  (specialvar1 14, 15, 16)
      the whole signal of an assistant (IFAB Laws, practical guidelines): the flag straight up until
      the whistle, then the stretched arm shows where the offence was - 45 degrees down for the near
      side of the pitch, level for the middle, 45 degrees up for the far side.
  000_showcard.anim          (specialvar1 3) the referee shows a card. Only the stance is rewritten:
      the knees were bent and the body 7-8 cm lower to match, which on the officials' body put the
      soles under the grass. Straight legs need no lowering, so the feet stand on the pitch.

The arm and trunk tracks of 000_showcard.anim are kept as they are.
Usage: make_official_anims.py <assets/media/animations/special dir>
"""
import math
import sys
from pathlib import Path

LAST = 149


def quat(x, y, z, w):
    n = math.sqrt(x * x + y * y + z * z + w * w)
    return tuple(v / n for v in (x, y, z, w))


def track(name, keys):
    return name + "," + ",".join(f"{f}," + ",".join(f"{v:.6f}" for v in values) for f, values in keys)


def hold(name, values):
    return track(name, [(0, values), (LAST, values)])


def stance():
    """Upright on straight legs, feet a little apart and turned out; root on the ground."""
    rows = [hold("player", (0.0, 0.0, 0.0))]
    for side, s in (("left", -1.0), ("right", 1.0)):
        rows += [hold(f"{side}_thigh", quat(-0.030, 0.100 * s, -0.036 * s, 1.0)),
                 hold(f"{side}_knee", quat(0.058, 0.0, 0.0, 1.0)),
                 hold(f"{side}_ankle", quat(-0.028, 0.0, 0.0, 1.0))]
    return rows


def footer(var):
    return ["<specialvar1>", f"\t{var}", "</specialvar1>", "<type>", "\tspecial", "</type>"]


def linesman():
    up, sway = quat(-0.985, 0.060, 0.0, 0.160), quat(-0.985, 0.072, 0.006, 0.148)
    rows = stance()
    rows[1:1] = [
        hold("body", (0.0, 0.0, 0.0, 1.0)), hold("middle", (0.0, 0.0, 0.0, 1.0)),
        hold("neck", quat(0.020, 0.0, 0.0, 1.0)),
        hold("left_shoulder", quat(0.030, -0.100, -0.110, 1.0)),
        hold("left_elbow", quat(-0.110, 0.0, 0.0, 1.0)),
        track("right_shoulder", [(0, up), (75, sway), (LAST, up)]),
        track("right_elbow", [(0, quat(-0.090, 0, 0, 1)), (75, quat(-0.075, 0, 0, 1)),
                              (LAST, quat(-0.090, 0, 0, 1))]),
    ]
    return rows + footer(4)


SIGNAL_LAST = 639          # 6.4 s: longer than the flag is up (Referee::BallTouched)
SIGNAL_DOWN = (185, 232)   # frames in which the arm goes from "up" to the direction


def arm(degrees, inward=0.0):
    """The right arm raised forward by so many degrees (0 = hanging, 90 = level, 180 = up)."""
    a, b = math.radians(-degrees) / 2, math.radians(inward) / 2
    # about x (forward and up), then a little about y towards the middle line of the body
    return quat(math.sin(a) * math.cos(b), math.cos(a) * math.sin(b), -math.sin(a) * math.sin(b),
                math.cos(a) * math.cos(b))


def signal(raise_deg, var):
    first, last = SIGNAL_DOWN
    up = 161.0
    shoulder = [(0, arm(up, 7)), (60, arm(up + 1.5, 8)), (120, arm(up - 1.0, 7)), (first, arm(up, 7))]
    elbow = [(0, quat(-0.090, 0, 0, 1)), (first, quat(-0.085, 0, 0, 1))]
    steps = 8
    for i in range(1, steps + 1):  # eased, a little past the mark and back: a sharp, trained move
        t = i / steps
        e = t * t * (3 - 2 * t)
        shoulder.append((round(first + (last - first) * t), arm(up + (raise_deg - 4.5 - up) * e, 7 - 5 * e)))
    shoulder.append((last + 16, arm(raise_deg, 2)))
    elbow += [((first + last) // 2, quat(-0.140, 0, 0, 1)), (last, quat(-0.020, 0, 0, 1))]
    for k, f in enumerate(range(last + 80, SIGNAL_LAST, 90)):
        shoulder.append((f, arm(raise_deg + (1.1 if k % 2 else -0.9), 2 + (0.6 if k % 2 else -0.4))))
    shoulder.append((SIGNAL_LAST, arm(raise_deg, 2)))
    elbow.append((SIGNAL_LAST, quat(-0.030, 0, 0, 1)))
    keep = lambda name, values: track(name, [(0, values), (SIGNAL_LAST, values)])
    rows = [row.replace(f",{LAST},", f",{SIGNAL_LAST},") for row in stance()]
    breathe = [(f, quat(0.010 + (0.006 if k % 2 else 0.0), 0.0, 0.0, 1.0))
               for k, f in enumerate(range(0, SIGNAL_LAST, 130))]
    rows[1:1] = [
        keep("body", (0.0, 0.0, 0.0, 1.0)),
        track("middle", breathe + [(SIGNAL_LAST, quat(0.010, 0.0, 0.0, 1.0))]),
        # he watches the pitch, a glance to the referee, then along the flag
        track("neck", [(0, quat(0.020, 0.0, 0.0, 1.0)), (70, quat(0.020, 0.0, 0.0, 1.0)),
                       (95, quat(0.020, 0.0, 0.130, 1.0)), (160, quat(0.020, 0.0, 0.120, 1.0)),
                       (200, quat(0.020, 0.0, 0.0, 1.0)),
                       (SIGNAL_LAST, quat(0.030 if raise_deg < 80 else 0.010, 0.0, -0.030, 1.0))]),
        keep("left_shoulder", quat(0.030, -0.100, -0.110, 1.0)),
        keep("left_elbow", quat(-0.110, 0.0, 0.0, 1.0)),
        track("right_shoulder", shoulder), track("right_elbow", elbow),
    ]
    return rows + footer(var)


def showcard(path):
    lines = path.read_text().splitlines()
    new = {row.split(",", 1)[0]: row for row in stance()}
    return [new.get(line.split(",", 1)[0], line) for line in lines]


def main():
    out = Path(sys.argv[1])
    card = out / "000_showcard.anim"
    card.write_text("\n".join(showcard(card)) + "\n")
    (out / "001_linesman_offside.anim").write_text("\n".join(linesman()) + "\n")
    for name, degrees, var in (("002_linesman_offside_near", 48.0, 14),
                               ("003_linesman_offside_middle", 90.0, 15),
                               ("004_linesman_offside_far", 134.0, 16)):
        (out / f"{name}.anim").write_text("\n".join(signal(degrees, var)) + "\n")
    print("wrote", card, "and the assistant's signals")


if __name__ == "__main__":
    main()

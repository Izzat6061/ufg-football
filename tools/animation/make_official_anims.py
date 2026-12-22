#!/usr/bin/env python3
"""UFG Football 2027 (2027.53): the officials' special clips - our own hand-made key frames.

  001_linesman_offside.anim  (specialvar1 4) the assistant referee signals offside: straight legs
      and back, eyes on the pitch, the flag arm straight up from the very first frame (the camera
      cuts to him with the flag already raised); frame 149 = frame 0, so the clip loops.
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


def showcard(path):
    lines = path.read_text().splitlines()
    new = {row.split(",", 1)[0]: row for row in stance()}
    return [new.get(line.split(",", 1)[0], line) for line in lines]


def main():
    out = Path(sys.argv[1])
    card = out / "000_showcard.anim"
    card.write_text("\n".join(showcard(card)) + "\n")
    (out / "001_linesman_offside.anim").write_text("\n".join(linesman()) + "\n")
    print("wrote", card, out / "001_linesman_offside.anim")


if __name__ == "__main__":
    main()

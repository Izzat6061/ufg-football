#!/usr/bin/env bash
# Screenshots of the mobile preview: tools/mobile_preview/shoot.sh <work-dir> <out-dir> <count>
# <interval-s> [command, default "trailer"]. The harness sends the command from the home screen.
set -uo pipefail
work="$1"; out="$2"; n="$3"; iv="$4"; act="${5:-trailer}"
mkdir -p "$out"
Xvfb :77 -screen 0 1280x720x24 >/dev/null 2>&1 & xp=$!
sleep 2
(cd "$work/run" && DISPLAY=:77 SDL_AUDIODRIVER=dummy SDL_VIDEO_X11_FORCE_EGL=1 \
  UFG_HOST_ACTION="$act" "$work/mobprev" >"$out/run.log" 2>&1) & gp=$!
for i in $(seq 1 "$n"); do DISPLAY=:77 import -window root "$out/s$(printf %03d "$i").png"; sleep "$iv"; done
kill $gp 2>/dev/null; pkill -f "$work/mobprev"; kill $xp 2>/dev/null

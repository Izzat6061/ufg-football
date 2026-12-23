#!/usr/bin/env bash
# The trailer is shot (2027.57.1): the game's own director (mobiletrailer_director.inc) and renderer
# run on the PC, one frame at a time, so every one of the 60 frames of a second is there however
# long it takes to draw. The picture is the one of the game on a 20 : 9 phone on its usual
# setting - the same light and the same colours - only drawn in more than twice as many pixels and
# scaled down, so no edge crawls. About 0.7 s a frame on four cores.
#
#   tools/mobile_preview/build.sh <work>                       # once
#   tools/film/shoot.sh <work> <frames> [processes] [from] [to]
#   tools/film/finish.sh <work> <frames> <the mp4>
#
# <frames>/c00198/f0001.jpg ... : pieces of 178 frames, c<first frame>. A piece that is complete has
# a file "done"; run it again after a break and it goes on with the pieces that are missing. The
# frames before 198 and after 3930 lie behind the title and the last emblem. Needs Xvfb, Mesa
# (llvmpipe) and ffmpeg.
set -euo pipefail
work="$(cd "$1" && pwd)"; mkdir -p "$2"; out="$(cd "$2" && pwd)"
workers=${3:-4}; from=${4:-198}; to=${5:-3932}; piece=178; size=${SIZE:-2880x1296}
worker() {
  local d=$((60 + $1)) run="$out/run$1" a b c
  rm -rf "$run"; cp -a "$work/run" "$run"
  sed -i '/"context_[xy]"/d' "$run/football.config"
  printf '"context_x" "%s"\n"context_y" "%s"\n' "${size%x*}" "${size#*x}" >>"$run/football.config"
  Xvfb :$d -screen 0 ${size}x24 >/dev/null 2>&1 & local x=$!; sleep 1
  for ((a = from; a < to; a += piece)); do
    b=$((a + piece < to ? a + piece : to)); c="$out/c$(printf %05d $a)"
    [ -f "$c/done" ] && continue
    mkdir "$c.lock" 2>/dev/null || continue  # another process has it
    rm -rf "$c"; mkdir "$c"
    (cd "$run" && nice -n 8 env DISPLAY=:$d SDL_AUDIODRIVER=dummy SDL_VIDEO_X11_FORCE_EGL=1 LP_NUM_THREADS=1 \
      UFG_HOST_QUALITY=1 UFG_HOST_ACTION=trailer=record UFG_FILM_FRAMES="$a:$b:1" \
      UFG_FILM_PIPE="ffmpeg -loglevel error -f rawvideo -pix_fmt rgba -s $size -r 10 -i - -fps_mode passthrough -vf scale=1920:864:flags=area -pix_fmt yuvj444p -q:v 2 $c/f%04d.jpg" \
      "$work/mobprev" >"$c/run.log" 2>&1) || true
    [ "$(ls "$c" | grep -c jpg)" -ge $((b - a)) ] && touch "$c/done"
    rmdir "$c.lock"; echo "$a..$b $(ls "$c" | grep -c jpg) frames"
  done
  kill $x; rm -rf "$run"
}
rm -rf "$out"/*.lock
for ((w = 0; w < workers; w++)); do worker $w & sleep 2; done; wait
missing=0
for ((a = from; a < to; a += piece)); do [ -f "$out/c$(printf %05d $a)/done" ] || missing=$((missing + 1)); done
echo "$missing pieces missing"; [ $missing = 0 ]

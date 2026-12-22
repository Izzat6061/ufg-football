#!/usr/bin/env bash
# The trailer is shot (2027.58): the game's own director (mobiletrailer_director.inc) and renderer
# run on the PC, one frame at a time, with the film studio switched on (project/jni/mobile_studio.cpp,
# tools/mobile_preview/studio): shadows, depth of field, an open shutter, bloom and grade that no
# phone could draw 60 times a second.
#
#   tools/mobile_preview/build.sh <work>                       # once
#   tools/film/shoot.sh <work> <frames> [processes] [from] [to]
#   tools/film/finish.sh <work> <frames> <the mp4>
#
# <frames>/c00198/f0001.jpg ... : pieces of 178 frames, c<first frame>. A piece that is complete has
# a file "done"; run it again after a break and it goes on with the pieces that are missing. The
# frames before 198 and after 4470 lie behind the title and the last emblem. About 1.3 s a frame on
# four cores (an hour and a half), 2 GB of memory a process. Needs Xvfb, Mesa (llvmpipe) and ffmpeg.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
work="$(cd "$1" && pwd)"; mkdir -p "$2"; out="$(cd "$2" && pwd)"
workers=${3:-4}; from=${4:-198}; to=${5:-4470}; piece=178; size=1920x804
worker() {
  local d=$((60 + $1)) run="$out/run$1" a b c
  rm -rf "$run"; cp -a "$work/run" "$run"
  Xvfb :$d -screen 0 ${size}x24 >/dev/null 2>&1 & local x=$!; sleep 1
  for ((a = from; a < to; a += piece)); do
    b=$((a + piece < to ? a + piece : to)); c="$out/c$(printf %05d $a)"
    [ -f "$c/done" ] && continue
    mkdir "$c.lock" 2>/dev/null || continue  # another process has it
    rm -rf "$c"; mkdir "$c"
    (cd "$run" && nice -n 8 env DISPLAY=:$d SDL_AUDIODRIVER=dummy SDL_VIDEO_X11_FORCE_EGL=1 LP_NUM_THREADS=1 \
      UFG_HOST_ACTION=trailer=record UFG_FILM_FRAMES="$a:$b:1" UFG_FILM_SUBFRAMES=4 \
      UFG_FILM_STUDIO="$here/../mobile_preview/studio" \
      UFG_FILM_PIPE="ffmpeg -loglevel error -f rawvideo -pix_fmt rgba -s $size -r 10 -i - -fps_mode passthrough -pix_fmt yuvj444p -q:v 2 $c/f%04d.jpg" \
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

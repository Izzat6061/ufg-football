#!/usr/bin/env bash
# The film is finished: titles over the frames of tools/film/shoot.sh, the sound of
# tools/audio/make_trailer_music.py, H.264 High 4.2, 1920 x 800, 60 frames a second, AAC.
#
#   tools/film/finish.sh <work> <frames> [the mp4] [Mbit/s]
#
# Every phone with Android 7 and later decodes this in its own chip. The file goes into the APK as
# it is (not compressed) and must stay below 100 MB (GitHub). Needs a JDK, android.jar and ffmpeg.
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
work="$(cd "$1" && pwd)"; frames="$(cd "$2" && pwd)"; assets="$root/project/app/src/main/assets"
film="${3:-$assets/media/trailer/ufg_trailer.mp4}"; rate="${4:-8.6}"
jar="$(ls -d "${ANDROID_HOME:-/opt/android-sdk}"/platforms/android-*/android.jar | tail -1)"
java="$root/project/app/src/main/java/org/libsdl/app"
mkdir -p "$work/titles"
javac -nowarn -encoding UTF-8 -cp "$jar" -d "$work/titles" "$java"/*.java \
  "$root/project/tests/UFGMobilePreview.java" "$root/tools/film/UFGFilmTitles.java" 2>"$work/titles.log"
# The colour, over the grade of develop.frag: darker, the kits and the grass less loud (the titles
# are laid over the frames first, so they calm down with them).
calm="eq=brightness=-0.035:contrast=1.07:saturation=0.86,curves=r='0/0 0.25/0.22 0.6/0.57 1/0.97':g='0/0 0.25/0.23 0.6/0.57 1/0.97':b='0/0.01 0.25/0.245 0.6/0.57 1/0.95'"
raw=(-f rawvideo -pix_fmt rgb24 -s 1920x800 -r 60)
# First a copy without loss that both passes read. A little denoising in time: the lens and the
# shutter are samples of a few dozen rays, what is out of focus would tremble.
if [ ! -f "$work/cut.mkv" ] || [ -n "${RECUT:-}" ]; then
  java -Xmx2g -Djava.awt.headless=true -cp "$work/titles:$jar" org.libsdl.app.UFGFilmTitles "$assets" "$frames" |
    ffmpeg -y -loglevel error "${raw[@]}" -i - -vf "hqdn3d=1.0:1.0:2.5:2.5,$calm,scale=out_color_matrix=bt709:out_range=tv,format=yuv420p" \
      -c:v libx264 -preset ultrafast -crf 6 "$work/cut.tmp.mkv"
  mv "$work/cut.tmp.mkv" "$work/cut.mkv"
fi
h264=(-c:v libx264 -preset slow -profile:v high -level 4.2 -pix_fmt yuv420p -b:v "${rate}M" -maxrate 20M -bufsize 24M
  -g 120 -bf 3 -aq-mode 3 -aq-strength .9 -color_primaries bt709 -color_trc bt709 -colorspace bt709)
cd "$work"
ffmpeg -y -loglevel error -i cut.mkv "${h264[@]}" -pass 1 -an -f null /dev/null
ffmpeg -y -loglevel error -i cut.mkv -i "$assets/media/trailer/trailer_film.m4a" -map 0:v -map 1:a "${h264[@]}" -pass 2 \
  -c:a copy -t 79.6 -map_metadata -1 -metadata title="UFG Football 27" -movflags +faststart film.tmp.mp4
mv film.tmp.mp4 "$film"
ls -l "$film"; ffprobe -v error -show_entries stream=codec_name,profile,level,width,height,avg_frame_rate,nb_frames,duration -of compact "$film"

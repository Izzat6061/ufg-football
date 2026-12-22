#!/usr/bin/env bash
# Mobile renderer preview on Linux: the Android native code (built with __ANDROID__, as in
# tools/android_host_check) linked with a small host harness, rendering through Mesa GLES/EGL.
# Shows exactly what the phone draws (mobile.frag, crowd, donors, trailer), without a device.
#
#   tools/mobile_preview/build.sh <work-dir>          # compile + link <work-dir>/mobprev
#   tools/mobile_preview/shoot.sh <work-dir> <out> <count> <interval-s> [command]
#
# Needs: deps/ (tools/restore_assets.sh), cmake, ninja, g++, JDK (jni.h), libSDL2(-image,-ttf),
# libGLESv2, libEGL, libsqlite3, Xvfb and ImageMagick (import) for screenshots.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
work="${1:?work dir}"; mkdir -p "$work"
jdk="$(dirname "$(dirname "$(readlink -f "$(command -v javac)")")")"
inc="$root/tools/android_host_check/include"
flags="-D__ANDROID__ -D__ANDROID_API__=24 -DSDL_VIDEO_DRIVER_ANDROID=1 -DUFG_NO_SWAPPY=1 -I$inc -I$jdk/include -I$jdk/include/linux"
cmake -S "$root/project/jni" -B "$work/native" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DANDROID_ABI=arm64-v8a "-DCMAKE_C_FLAGS=$flags" "-DCMAKE_CXX_FLAGS=$flags" >"$work/configure.log"
libs='main|baselib|systemscommonlib|systemsgraphicslib|systemsaudiolib|loaderslib|typeslib|frameworklib|scenelib|managerslib|utilslib|gui2lib|blunted2|leaguelib|gamelib|hidlib|menulib|datalib|gf_mathlib|gf_ballphysicslib'
# One object per source file (several libraries share sources).
(cd "$work/native" && ninja -t targets all | grep -oE "^CMakeFiles/($libs)\.dir/[^:]+\.o" | sort -u |
  awk -F'.dir/' '!seen[$2]++') >"$work/objs.txt"
(cd "$work/native" && ninja -k 0 $(cat "$work/objs.txt") >"$work/native.log" 2>&1) || {
  grep -E "error:" "$work/native.log" | sort -u >&2; exit 1; }
g++ -std=c++17 -O1 $flags -I"$root/upstream/League-Soccer-master/src" -c "$here/harness.cpp" -o "$work/harness.o"
gcc -O2 -c "$root/deps/SDL2_gfx/SDL2_rotozoom.c" -I/usr/include/SDL2 -o "$work/rotozoom.o"
(cd "$work/native" && g++ -o "$work/mobprev" "$work/harness.o" "$work/rotozoom.o" $(cat "$work/objs.txt") \
  -lSDL2 -lSDL2_image -lSDL2_ttf -lGLESv2 -lEGL -lsqlite3 -lpthread -ldl)
# Run directory: read-only assets linked, writable copies of what the game updates in place
# (it upgrades the database and saves the config, as on the phone's internal storage).
mkdir -p "$work/run" && cd "$work/run"
for f in "$root/project/app/src/main/assets"/*; do
  case "$(basename "$f")" in databases|football.config) ;; *) ln -sfn "$f" . ;; esac
done
rm -rf databases && cp -r "$root/project/app/src/main/assets/databases" databases
cp "$root/project/app/src/main/assets/football.config" football.config
echo "OK: $work/mobprev"

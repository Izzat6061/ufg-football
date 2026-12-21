#!/usr/bin/env bash
# Android build check without the Android NDK/SDK (no access to Google servers needed).
#
#   1. Compiles every native source of the APK (project/jni/CMakeLists.txt) on the
#      desktop with __ANDROID__ defined, so all Android-only code paths are
#      type-checked. NDK-only headers are replaced by declarations in include/.
#   2. Fails if any project symbol is referenced but defined nowhere (link check;
#      only libc/libm/libstdc++/SDL/GL/EGL/sqlite/swappy may stay unresolved).
#   3. Compiles all Android Java sources against the Android 14 (API 34)
#      framework jar from Maven Central (org.robolectric:android-all).
#   4. Checks every UFG Java `native` method has a matching JNI export.
#
# It does NOT produce an APK: that still needs the real NDK (bionic libc).
# Needs: restored deps/ (tools/restore_assets.sh), cmake, ninja, g++, JDK 17+.
#
#   tools/android_host_check/check.sh [work-dir]
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
work="${1:-$root/build-android-check}"
mkdir -p "$work"
[ -d "$root/deps/SDL2" ] || { echo "deps/ missing: run tools/restore_assets.sh first" >&2; exit 1; }

jdk="$(dirname "$(dirname "$(readlink -f "$(command -v javac)")")")"
flags="-D__ANDROID__ -D__ANDROID_API__=24 -DSDL_VIDEO_DRIVER_ANDROID=1 -I$here/include -I$jdk/include -I$jdk/include/linux"

echo "== 1/4 native sources with __ANDROID__"
cmake -S "$root/project/jni" -B "$work/native" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DANDROID_ABI=arm64-v8a "-DCMAKE_C_FLAGS=$flags" "-DCMAKE_CXX_FLAGS=$flags" >"$work/configure.log"
libs='main|baselib|systemscommonlib|systemsgraphicslib|systemsaudiolib|loaderslib|typeslib|frameworklib|scenelib|managerslib|utilslib|gui2lib|blunted2|leaguelib|gamelib|hidlib|menulib|datalib|gf_mathlib|gf_ballphysicslib'
mapfile -t objs < <(cd "$work/native" && ninja -t targets all |
  grep -oE "^CMakeFiles/($libs)\.dir/[^:]+\.o" | sort -u)
(cd "$work/native" && ninja -k 0 "${objs[@]}" >"$work/native.log" 2>&1) || {
  grep -E "error:" "$work/native.log" | sort -u >&2; exit 1; }
echo "   ${#objs[@]} object files compiled"

echo "== 2/4 unresolved project symbols"
(cd "$work/native" && nm -C --defined-only "${objs[@]}" 2>/dev/null |
  awk 'NF>=3{$1="";$2="";sub(/^  /,"");print}' | sort -u) >"$work/defined.txt"
(cd "$work/native" && nm -C -u "${objs[@]}" 2>/dev/null |
  awk '/ U /{sub(/^ *U /,"");print}' | sort -u) >"$work/undefined.txt"
comm -23 "$work/undefined.txt" "$work/defined.txt" |
  grep -E "^(ufg::|blunted::|GameplayTuning::)" >"$work/missing.txt" || true
if [ -s "$work/missing.txt" ]; then cat "$work/missing.txt" >&2; exit 1; fi
echo "   none"

echo "== 3/4 Java against Android 14 (API 34)"
jar="$work/android-all-14.jar"
[ -s "$jar" ] || curl -fsSL -o "$jar" \
  https://repo1.maven.org/maven2/org/robolectric/android-all/14-robolectric-10818077/android-all-14-robolectric-10818077.jar
rm -rf "$work/classes" && mkdir -p "$work/classes"
mapfile -t java < <(find "$root/project/app/src/main/java" -name '*.java')
javac -nowarn -encoding UTF-8 --release 17 -cp "$jar" -d "$work/classes" "${java[@]}" 2>&1 |
  grep -v '^Picked up\|^Note:' || true
[ -n "$(find "$work/classes" -name '*.class' | head -1)" ] || { echo "Java compile failed" >&2; exit 1; }
echo "   ${#java[@]} Java files compiled"

echo "== 4/4 JNI natives"
(cd "$work/native" && nm --defined-only "${objs[@]}" 2>/dev/null | grep -o 'Java_[A-Za-z0-9_]*' | sort -u) >"$work/jni.txt"
missing=0 total=0
while IFS= read -r cls; do
  while IFS= read -r method; do
    total=$((total + 1))
    sym="Java_$(echo "$cls" | sed 's/_/_1/g; s/\./_/g; s/\$/_00024/g')_$(echo "$method" | sed 's/_/_1/g')"
    grep -qx "$sym" "$work/jni.txt" || { echo "   missing $sym" >&2; missing=$((missing + 1)); }
  done < <(javap -cp "$work/classes" -p "$cls" 2>/dev/null | grep ' native ' | grep -oE '[A-Za-z0-9_]+\(' | tr -d '(')
done < <(cd "$work/classes" && find . -name 'UFG*.class' | sed 's#^\./##; s#\.class$##; s#/#.#g')
[ "$missing" -eq 0 ] || exit 1
echo "   $total UFG native methods all exported"
echo "OK: Android sources compile and link-check cleanly"

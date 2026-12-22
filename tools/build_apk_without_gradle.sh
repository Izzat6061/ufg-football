#!/usr/bin/env bash
# Builds the UFG Football APK directly with Android SDK tools, without Gradle.
# Useful where Gradle cannot download its own dependencies (for example when
# Maven Central rate-limits the machine). The game uses no third-party Java
# libraries, so only the SDK/NDK are needed:
#   platforms;android-34  build-tools;35.0.0  ndk;23.1.7779620  cmake;3.22.1
#
# Mirrors app/build.gradle (debug variant): same applicationId, version, min/
# target SDK, ABIs, C++ flags (CMake Debug = -O2 with assertions, c++_static),
# uncompressed page-aligned native libs, noCompress asset types, stripped .so.
#
#   ANDROID_HOME=/opt/android-sdk tools/build_apk_without_gradle.sh [out-dir]
#   SKIP_NATIVE=1 ...      reuse native libraries already built in out-dir
#   KEYSTORE=... KS_PASS=... KEY_ALIAS=...   sign with your own key (recommended:
#   the key of the APK already installed, otherwise Android refuses the update)
#   PERF_OVERLAY=ON        diagnostic build: FPS/GPU/CPU timings shown in game
#   ABIS="arm64-v8a"       build only 64-bit ARM (default: arm64-v8a armeabi-v7a)
#   COMPACT=1              smaller APK: deflate every asset except the music that
#                          Java opens with openFd (ogg/mp3), and pngquant (quality
#                          70-95) the PNGs only the Java UI decodes (media/avatars,
#                          ufg_*.png). Engine-loaded PNGs stay untouched because
#                          SDL_image would return palette surfaces for them.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
project="$root/project"
out="$(mkdir -p "${1:-$root/build-apk}" && cd "${1:-$root/build-apk}" && pwd)"
sdk="${ANDROID_HOME:-/opt/android-sdk}"
bt="${BUILD_TOOLS:-$(ls -d "$sdk"/build-tools/* 2>/dev/null | sort -V | tail -1)}"
jar="${ANDROID_JAR:-$sdk/platforms/android-34/android.jar}"
ndk="${ANDROID_NDK:-$(ls -d "$sdk"/ndk/* 2>/dev/null | sort -V | tail -1)}"
cmake_bin="${CMAKE_BIN:-$(ls -d "$sdk"/cmake/*/bin 2>/dev/null | sort -V | tail -1)}"
build_type="${BUILD_TYPE:-RelWithDebInfo}"
main="$project/app/src/main"
gradle_file="$project/app/build.gradle"

version_code="$(grep -oE 'versionCode [0-9]+' "$gradle_file" | awk '{print $2}')"
version_name="$(grep -oE "versionName '[^']+'" "$gradle_file" | cut -d"'" -f2)"
package="$(grep -oE "applicationId '[^']+'" "$gradle_file" | head -1 | cut -d"'" -f2)"
echo "UFG $version_name ($version_code) $package -> $out"
[ -d "$main/assets/media" ] || { echo "assets missing: run tools/restore_assets.sh" >&2; exit 1; }

read -r -a abis <<<"${ABIS:-arm64-v8a armeabi-v7a}"
if [ "${SKIP_NATIVE:-0}" != 1 ]; then
  for abi in "${abis[@]}"; do
    echo "== native $abi"
    "$cmake_bin/cmake" -S "$project/jni" -B "$out/native-$abi" -G Ninja \
      -DCMAKE_MAKE_PROGRAM="$cmake_bin/ninja" \
      -DCMAKE_TOOLCHAIN_FILE="$ndk/build/cmake/android.toolchain.cmake" \
      -DANDROID_ABI="$abi" -DANDROID_PLATFORM=android-24 -DANDROID_STL=c++_static \
      -DCMAKE_BUILD_TYPE="$build_type" -DUFG_PERF_OVERLAY="${PERF_OVERLAY:-OFF}" \
      >"$out/native-$abi.configure.log"
    "$cmake_bin/ninja" -C "$out/native-$abi" main SDL2 >"$out/native-$abi.build.log"
  done
fi

echo "== manifest and resources"
rm -rf "$out/stage" && mkdir -p "$out/stage/gen" "$out/stage/classes" "$out/stage/dex"
sed -e 's/\${ufgAppLabel}/@string\/app_name/g' -e 's/\${ufgTestUi}/false/g' \
    -e "s#<manifest xmlns:android=\"http://schemas.android.com/apk/res/android\"#<manifest xmlns:android=\"http://schemas.android.com/apk/res/android\" package=\"$package\"#" \
    -e 's#<application#<application android:extractNativeLibs="false"#' \
    "$main/AndroidManifest.xml" >"$out/stage/AndroidManifest.xml"
# Same as the Gradle task generateUfgAssetList.
(cd "$main/assets" && find . -type f ! -name asset_list.txt | sed 's#^\./##' | LC_ALL=C sort &&
  echo asset_list.txt) >"$main/assets/asset_list.txt"
assets="$main/assets"
store=(-0 sqlite -0 anim -0 ase -0 wav -0 mp3 -0 ogg -0 m4a -0 mp4)  # app/build.gradle noCompress
if [ "${COMPACT:-0}" = 1 ]; then
  echo "== compact assets"
  assets="$out/stage/assets"
  cp -r "$main/assets" "$assets"
  mapfile -t java_pngs < <(find "$assets" -maxdepth 1 -name '*.png'; \
                           find "$assets/media/avatars" -name '*.png')
  # UFGCanvasSurface never shows a portrait larger than 512 px (crestBucket
  # cap), so larger sources are only wasted bytes.
  find "$assets/media/avatars" -name '*.png' -exec mogrify -filter Lanczos -resize '512x512>' {} +
  for png in "${java_pngs[@]}"; do
    # Exit code 98/99: already small or quality floor not reachable -> keep original.
    pngquant --quality=70-95 --speed 1 --skip-if-larger --force --output "$png" "$png" || true
  done
  store=(-0 mp3 -0 ogg -0 m4a -0 mp4)  # the players read these straight from the APK
fi
"$bt/aapt2" compile --dir "$main/res" -o "$out/stage/res.zip"
"$bt/aapt2" link -I "$jar" --manifest "$out/stage/AndroidManifest.xml" \
  --min-sdk-version 24 --target-sdk-version 34 \
  --version-code "$version_code" --version-name "$version_name" \
  --java "$out/stage/gen" -A "$assets" "${store[@]}" \
  -o "$out/stage/base.apk" "$out/stage/res.zip"

echo "== java"
mapfile -t sources < <(find "$main/java" "$out/stage/gen" -name '*.java')
javac -nowarn -encoding UTF-8 --release 8 -cp "$jar" -d "$out/stage/classes" "${sources[@]}" 2>&1 |
  grep -v '^Picked up\|^Note:\|^warning: \[options\]\|^[0-9]* warning' || true
mapfile -t classes < <(find "$out/stage/classes" -name '*.class')
"$bt/d8" --release --min-api 24 --lib "$jar" --output "$out/stage/dex" "${classes[@]}"

echo "== package"
cp "$out/stage/base.apk" "$out/stage/unsigned.apk"
(cd "$out/stage/dex" && zip -q -9 "$out/stage/unsigned.apk" classes*.dex)
strip="$ndk/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip"
for abi in "${abis[@]}"; do
  mkdir -p "$out/stage/lib/$abi"
  for so in libmain.so libSDL2.so; do
    "$strip" --strip-unneeded -o "$out/stage/lib/$abi/$so" "$(find "$out/native-$abi" -name "$so" | head -1)"
  done
done
(cd "$out/stage" && zip -q -0 -r "$out/stage/unsigned.apk" lib)
"$bt/zipalign" -f -P 16 4 "$out/stage/unsigned.apk" "$out/stage/aligned.apk"

echo "== sign"
keystore="${KEYSTORE:-$out/debug.keystore}"
if [ ! -f "$keystore" ]; then
  keytool -genkeypair -keystore "$keystore" -storepass android -keypass android \
    -alias androiddebugkey -dname "CN=Android Debug,O=Android,C=US" \
    -keyalg RSA -keysize 2048 -validity 10000 >/dev/null 2>&1
fi
apk="$out/UFG_Football_${version_name}_${version_code}.apk"
"$bt/apksigner" sign --ks "$keystore" --ks-pass "pass:${KS_PASS:-android}" \
  --ks-key-alias "${KEY_ALIAS:-androiddebugkey}" --out "$apk" "$out/stage/aligned.apk"
"$bt/apksigner" verify "$apk"
"$bt/zipalign" -c -P 16 4 "$apk"
echo "OK: $apk ($(du -h "$apk" | cut -f1))"

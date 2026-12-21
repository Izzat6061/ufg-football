# Android Frame Pacing / Swappy 2.1.3

Unmodified binary distribution from Google Maven:
https://dl.google.com/dl/android/maven2/androidx/games/games-frame-pacing/2.1.3/games-frame-pacing-2.1.3.aar

AAR SHA-256: `a9f83e0cf47d694ed2cea0ae995d5cf7411060d9d4b680610430d03d6b20ea27`.

Extracted only the original `prefab/modules/swappy_static/include` headers and
the ARM64/ARM32 static libraries, including ABI metadata. Not patched or rebuilt.
Linked into libmain; no separate shared Swappy library required. NDK 23 matches
the existing project toolchain. Static archive resolves against the game's C++
runtime; no second shared C++ runtime is packaged.

Copyright 2018 The Android Open Source Project (retained in supplied headers).
Apache License 2.0, included as LICENSE and in APK licenses/Swappy-Apache-2.0.txt.
The LICENSE text was downloaded unchanged from the Android games-samples
repository's Apache-2.0 LICENSE; no source copyright notices are replaced.
Maven licence declaration: https://dl.google.com/dl/android/maven2/androidx/games/games-frame-pacing/2.1.3/games-frame-pacing-2.1.3.pom

Integration wrapper and changes are recorded in the project's MODIFICATIONS.md.

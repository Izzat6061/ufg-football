# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$Zig)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$out=Join-Path $root 'project\verification\host'
New-Item -ItemType Directory -Force -Path $out | Out-Null
Push-Location $root
try {
    & $Zig c++ -std=c++17 -O2 -I 'upstream\League-Soccer-master\src' 'project\tests\UFGMobileAudioMixerTest.cpp' -o "$out\audio_test.exe"
    if($LASTEXITCODE){throw 'Audio test compile failed'}
    & "$out\audio_test.exe"
    if($LASTEXITCODE){throw 'Audio test failed'}
    $math=(Get-ChildItem 'upstream\League-Soccer-master\src\base\math' -Filter '*.cpp').FullName
    & $Zig c++ -std=c++17 -O2 -DSDL_MAIN_HANDLED -DWIN32 -Wno-ignored-attributes -include 'project\tests\WindowsPosixTimeShim.hpp' -I 'deps\include' -I 'deps\boost' -I 'deps\SDL2\include' -I 'upstream\League-Soccer-master\src' 'project\tests\UFGNativeInputTest.cpp' 'upstream\League-Soccer-master\src\hid\touchgamepad.cpp' 'upstream\League-Soccer-master\src\base\log.cpp' @math -o "$out\input_test.exe"
    if($LASTEXITCODE){throw 'Native input test compile failed'}
    & "$out\input_test.exe"
    if($LASTEXITCODE){throw 'Native input test failed'}
    & $Zig cc -O2 -DSQLITE_THREADSAFE=1 -DSQLITE_OMIT_LOAD_EXTENSION=1 -I 'deps\sqlite3' -c 'deps\sqlite3\sqlite3.c' -o "$out\sqlite.obj"
    if($LASTEXITCODE){throw 'SQLite compile failed'}
    & $Zig c++ -std=c++17 -O2 -I 'deps\sqlite3' 'project\tests\UFGAssetsTest.cpp' "$out\sqlite.obj" -o "$out\assets_test.exe"
    if($LASTEXITCODE){throw 'Asset test compile failed'}
    & "$out\assets_test.exe" 'project\app\src\main\assets'
    if($LASTEXITCODE){throw 'Asset tests failed'}
    & $Zig c++ -std=c++17 -O2 -I 'upstream\League-Soccer-master\src' 'project\tests\UFGMixerEquivalenceTest.cpp' -o "$out\audio_equiv.exe"
    if($LASTEXITCODE){throw 'Audio equivalence compile failed'}
    & "$out\audio_equiv.exe"
    if($LASTEXITCODE){throw 'Audio equivalence failed'}
    & $Zig c++ -std=c++17 -O2 -DSDL_MAIN_HANDLED -DWIN32 -Wno-ignored-attributes -include 'project\tests\WindowsPosixTimeShim.hpp' -I 'deps\include' -I 'deps\boost' -I 'deps\SDL2\include' -I 'upstream\League-Soccer-master\src' 'project\tests\UFGSkinRotationTest.cpp' 'upstream\League-Soccer-master\src\base\log.cpp' @math -o "$out\skin_test.exe"
    if($LASTEXITCODE){throw 'Skin equivalence compile failed'}
    & "$out\skin_test.exe"
    if($LASTEXITCODE){throw 'Skin equivalence failed'}
    & $Zig c++ -std=c++17 -O2 -DSDL_MAIN_HANDLED -DWIN32 -Wno-ignored-attributes -include 'project\tests\WindowsPosixTimeShim.hpp' -I 'deps\include' -I 'deps\boost' -I 'deps\SDL2\include' -I 'upstream\League-Soccer-master\src' 'project\tests\UFGCompletionTest.cpp' 'upstream\League-Soccer-master\src\types\command.cpp' 'upstream\League-Soccer-master\src\types\iusertask.cpp' 'upstream\League-Soccer-master\src\types\refcounted.cpp' -o "$out\completion_test.exe"
    if($LASTEXITCODE){throw 'Completion test compile failed'}
    & "$out\completion_test.exe"
    if($LASTEXITCODE){throw 'Completion ordering failed'}
    & (Join-Path $PSScriptRoot 'verify_crowd_load.ps1') -Zig $Zig
    & $Zig c++ -std=c++17 -O2 -I 'upstream/League-Soccer-master/src' -I 'deps/SDL2_image/src' 'project/tests/UFGPitchAppearanceTest.cpp' -o "$out/pitch_appearance_test.exe"
    if($LASTEXITCODE){throw 'Native turf test compile failed'}
    & "$out/pitch_appearance_test.exe"
    if($LASTEXITCODE){throw 'Native turf test failed'}
} finally { Pop-Location }

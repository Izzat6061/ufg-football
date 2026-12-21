# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$Zig)
$ErrorActionPreference='Stop'
& (Join-Path $PSScriptRoot 'verify_v14.ps1') -Zig $Zig
& (Join-Path $PSScriptRoot 'verify_clubs.ps1') -Zig $Zig
Push-Location (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent)
try {
 node project/tests/verify_v15_assets.js
 if($LASTEXITCODE){throw 'V15 assets/license audit failed'}
 $math=(Get-ChildItem 'upstream/League-Soccer-master/src/base/math/*.cpp').FullName
 & $Zig c++ -std=c++17 -O2 -DSDL_MAIN_HANDLED -DWIN32 -Wno-ignored-attributes -include project/tests/WindowsPosixTimeShim.hpp -Ideps/include -Ideps/boost -Ideps/SDL2/include -Iupstream/League-Soccer-master/src project/tests/UFGNativeInputTest.cpp upstream/League-Soccer-master/src/hid/touchgamepad.cpp upstream/League-Soccer-master/src/base/log.cpp @math -o project/verification/host/v15_native_input.exe
 if($LASTEXITCODE){throw 'Native touch adapter compile failed'}
 & project/verification/host/v15_native_input.exe
 if($LASTEXITCODE){throw 'Native touch intent flags/multitouch failed'}
}finally{Pop-Location}

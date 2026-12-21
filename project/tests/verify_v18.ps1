# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$Zig,[switch]$CameraOnly)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
Push-Location $root
try{
 if(!$CameraOnly){& (Join-Path $PSScriptRoot 'verify_v17.ps1') -Zig $Zig}
 node project/tests/verify_v18_scope.js $Zig
 if($LASTEXITCODE){throw 'V18 independent scope/sampling check failed'}
 $math=(Get-ChildItem 'upstream/League-Soccer-master/src/base/math/*.cpp').FullName
 & $Zig c++ -std=c++17 -O2 -include project/tests/UFGHostCompat.hpp -Iupstream/League-Soccer-master/src -Iproject/jni -Ideps/boost -Ideps/include -Ideps/SDL2/include project/tests/UFGBroadcastCameraTest.cpp @math -o project/verification/host/broadcast_v18.exe
 if($LASTEXITCODE){throw 'Broadcast camera test compile failed'}
 & project/verification/host/broadcast_v18.exe
 if($LASTEXITCODE){throw 'Broadcast camera projection/damping failed'}
 node project/tests/pitch_detail_probe.js
 if($LASTEXITCODE){throw 'Actual photographic pitch shader/camera probe failed'}
}finally{Pop-Location}

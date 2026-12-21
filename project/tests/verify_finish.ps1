# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$Zig,[switch]$SkipRegressions,[switch]$SkipShaders)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
Push-Location $root
try{
 node project/tests/verify_finish_scope.js
 if($LASTEXITCODE){throw 'Finish scope failed'}
 node project/tests/verify_vector_scope.js
 if($LASTEXITCODE){throw 'Protected baseline failed'}
 node project/tests/verify_finish_behavior.js $Zig
 if($LASTEXITCODE){throw 'Finish behavior failed'}
 & $Zig c++ -std=c++17 -O2 -Iupstream/League-Soccer-master/src project/tests/UFGMobileIntentTest.cpp -o project/verification/host/mobile_intent.exe
 if($LASTEXITCODE){throw 'Mobile intent compile failed'}
 & project/verification/host/mobile_intent.exe
 if($LASTEXITCODE){throw 'Mobile intent failed'}
 if(!$SkipRegressions){
  $math=(Get-ChildItem upstream/League-Soccer-master/src/base/math -Filter '*.cpp').FullName
  & $Zig c++ -std=c++17 -O2 -Wno-ignored-attributes -include project/tests/UFGHostCompat.hpp -Iupstream/League-Soccer-master/src -Ideps/boost -Ideps/include -Ideps/SDL2/include project/tests/UFGMobileVectorsTest.cpp upstream/League-Soccer-master/src/onthepitch/ballphysics.cpp @math -o project/verification/host/mobile_vectors.exe
  if($LASTEXITCODE){throw 'Legacy vector helper compile failed'}
  & project/verification/host/mobile_vectors.exe
  if($LASTEXITCODE){throw 'Legacy vector helper regression failed'}
  & ./project/tests/verify_repair.ps1 -Zig $Zig -HostOnly
  & ./project/tests/verify_camera_perf.ps1 -Zig $Zig -SkipShaders
  & ./project/tests/verify_dribble_press.ps1 -Zig $Zig -SkipShaders
  & ./project/verify_mobile.ps1 -SkipNative
 }
 if(!$SkipShaders){& ./project/tests/verify_shaders.ps1}
 Write-Output 'PASS V20.4 finish verification. Build both native ABIs and the APK only after these checks.'
}finally{Pop-Location}

# UFG_MODIFIED_NOTICE: Imported motion/visual scale checks for current 20.10, 2026-10-18.
param([Parameter(Mandatory=$true)][string]$Zig,[switch]$SkipShaders,[switch]$SkipRegressions)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
Push-Location $root
try{
 node project/tests/verify_match_assets.js
 if($LASTEXITCODE){throw 'Current production scope failed'}
 $math=(Get-ChildItem upstream/League-Soccer-master/src/base/math -Filter '*.cpp').FullName
 & $Zig c++ -std=c++17 -O2 -Wno-ignored-attributes -include project/tests/UFGHostCompat.hpp -Iupstream/League-Soccer-master/src -Iproject/jni -Ideps/boost -Ideps/include -Ideps/SDL2/include project/tests/UFGImportedGoalTest.cpp @math -o project/verification/host/imported_goal.exe
 if($LASTEXITCODE){throw 'Imported celebration compile failed'}
 & project/verification/host/imported_goal.exe
 if($LASTEXITCODE){throw 'Imported celebration constraints/transition failed'}
 node project/tests/render_imported_goal_test.js
 if($LASTEXITCODE){throw 'Existing player fixture failed'}
 & ./project/tests/run_render_fixture.ps1 project/verification/imported_goal_preview
 if(!$SkipRegressions){& ./project/tests/verify_camera_perf.ps1 -Zig $Zig -SkipShaders}
 if(!$SkipShaders){& ./project/tests/verify_shaders.ps1}
 Write-Output 'PASS current imported celebration, anatomical constraints, mesh/shaders, full-clip replay handoff.'
}finally{Pop-Location}

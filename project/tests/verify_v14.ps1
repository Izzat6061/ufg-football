# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$Zig)
$ErrorActionPreference='Stop'
$project=Split-Path $PSScriptRoot -Parent
$root=Split-Path $project -Parent
Push-Location $root
try{
 & (Join-Path $PSScriptRoot 'verify_v13.ps1') -Zig $Zig
 & (Join-Path $PSScriptRoot 'verify_mobile_vectors.ps1') -Zig $Zig
 & (Join-Path $PSScriptRoot 'verify_through_pass.ps1') -Zig $Zig
 node project/tests/verify_ronaldo.js $Zig
 if($LASTEXITCODE){throw 'Ronaldo provenance/face/club binding failed'}
 node project/tests/verify_camera_presentation.js $Zig
 if($LASTEXITCODE){throw 'Camera presentation continuity failed'}
 $javaOut=Join-Path $project 'verification/java-v14';New-Item -ItemType Directory -Force -Path $javaOut | Out-Null
 javac -encoding UTF-8 -d $javaOut project/app/src/main/java/org/libsdl/app/UFGGestureState.java project/app/src/main/java/org/libsdl/app/UFGControlLayout.java project/app/src/main/java/org/libsdl/app/UFGRenderBudget.java project/tests/UFGGestureStateTest.java project/tests/UFGRenderBudgetTest.java
 if($LASTEXITCODE){throw 'Java UX tests compile failed'}
 java -cp $javaOut org.libsdl.app.UFGGestureStateTest
 if($LASTEXITCODE){throw 'Multi-touch/input UX failed'}
 java -cp $javaOut org.libsdl.app.UFGRenderBudgetTest
 if($LASTEXITCODE){throw 'Native-resolution budget failed'}
 & $Zig c++ -std=c++17 -O2 -Iupstream/League-Soccer-master/src -Ideps/SDL2_image/src project/tests/UFGPitchAppearanceTest.cpp -o project/verification/host/pitch_appearance_test.exe
 if($LASTEXITCODE){throw 'Pitch grade test compile failed'}
 & project/verification/host/pitch_appearance_test.exe project/app/src/main/assets/media/textures/pitch/seamlessgrass08.png project/verification/host/pitch_v14.bmp
 if($LASTEXITCODE){throw 'Pitch grade failed'}
 & (Join-Path $PSScriptRoot 'verify_crowd_scale.ps1')
 node project/tests/verify_stadium_ao.js
 if($LASTEXITCODE){throw 'Static stadium AO or original geometry check failed'}
 & (Join-Path $PSScriptRoot 'verify_crowd_load.ps1') -Zig $Zig
 & (Join-Path $PSScriptRoot 'verify_shaders.ps1')
 node project/tests/gpu_skinning_test.js
 if($LASTEXITCODE){throw 'Production GPU skinning equivalence failed'}
}finally{Pop-Location}

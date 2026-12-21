# UFG_MODIFIED_NOTICE: Current rig, broadcast, lineup and reduced portrait catalogue verification.
param([Parameter(Mandatory=$true)][string]$Zig,[string]$Python='python',[string]$Sdk=$env:ANDROID_HOME,[switch]$RenderRig)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if(!$Sdk){$Sdk=Join-Path $env:LOCALAPPDATA 'Android/Sdk'}
function Checked([string]$Exe,[string[]]$Arguments){& $Exe @Arguments;if($LASTEXITCODE){throw "$Exe failed ($LASTEXITCODE)"}}
Push-Location $root
try {
 Checked node @('project/tests/verify_rig_scope.js')
 Checked $Python @('project/tests/verify_market_facts.py')
 & ./project/verify_mobile.ps1 -SkipNative -Sdk $Sdk
 $classes='project/verification/java'
 Checked javac @('-encoding','UTF-8','-cp',$classes,'-d',$classes,'project/tests/UFGPlayerDetailsTest.java')
 Checked java @('-Djava.awt.headless=true','-cp',$classes,'org.libsdl.app.UFGPlayerDetailsTest','project/app/src/main/assets','project/verification/player_details')
 Checked $Python @('project/tests/verify_market_native.py','--zig',$Zig)
 Checked $Python @('project/tests/verify_held_controls.py')
 Checked node @('project/tests/verify_room_controller.js')
 $out='project/verification/donor_rig';New-Item -ItemType Directory -Force $out | Out-Null
 $math=(Get-ChildItem 'upstream/League-Soccer-master/src/base/math' -Filter '*.cpp').FullName
 Checked $Zig (@('c++','-std=c++17','-O2','-Wno-ignored-attributes','-include','project/tests/UFGHostCompat.hpp','-Iupstream/League-Soccer-master/src','-Ideps/boost','-Ideps/include','-Ideps/SDL2/include','project/tests/UFGDonorVisualRigTest.cpp')+$math+@('-o',"$out/rig_test.exe"))
 Checked "$out/rig_test.exe" @('project/app/src/main/assets',$out)
 if($RenderRig){foreach($model in @('hammaga','ronaldo','izzat')){Checked node @('project/tests/render_donor_rig_test.js',$model);& ./project/tests/run_render_fixture.ps1 "$out/$model"}}
 Checked node @('project/tests/verify_modification_inventory.js')
 Write-Output 'PASS 20.12 rig/goal HUD/lineup detail, twelve-club portraits, exact FC26 card attributes, paid transfer preservation and unpaid custom-default cleanup. Phone performance requires a physical device.'
} finally {Pop-Location}

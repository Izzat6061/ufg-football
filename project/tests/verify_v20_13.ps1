# UFG_MODIFIED_NOTICE: 20.13 personal media players, kits and goal presentation verification.
param([Parameter(Mandatory=$true)][string]$Zig,[string]$Python='python',[string]$Sdk=$env:ANDROID_HOME,[switch]$RenderRig)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if(!$Sdk){$Sdk=Join-Path $env:LOCALAPPDATA 'Android/Sdk'}
function Checked([string]$Exe,[string[]]$Arguments){& $Exe @Arguments;if($LASTEXITCODE){throw "$Exe failed ($LASTEXITCODE)"}}
Push-Location $root
try {
 Checked node @('project/tests/verify_media_scope.js')
 Checked $Python @('project/tests/verify_market_facts.py')
 Checked $Python @('project/tests/verify_media_assets.py')
 Checked $Python @('project/tests/verify_media_geometry.py')
 Checked $Python @('project/tests/verify_media_goals.py','--zig',$Zig)
 & ./project/verify_mobile.ps1 -SkipNative -Sdk $Sdk
 $classes='project/verification/java'
 Checked javac @('-encoding','UTF-8','-cp',$classes,'-d',$classes,'project/tests/UFGPlayerDetailsTest.java','project/tests/UFGMediaPlayersTest.java')
 Checked java @('-Djava.awt.headless=true','-cp',$classes,'org.libsdl.app.UFGMediaPlayersTest','project/app/src/main/assets','project/verification/media_ui')
 Checked java @('-Djava.awt.headless=true','-cp',$classes,'org.libsdl.app.UFGPlayerDetailsTest','project/app/src/main/assets','project/verification/player_details')
 Checked $Python @('project/tests/verify_market_native.py','--zig',$Zig)
 Checked $Python @('project/tests/verify_held_controls.py')
 Checked node @('project/tests/verify_room_controller.js')
 $out='project/verification/donor_rig';New-Item -ItemType Directory -Force $out | Out-Null
 $math=(Get-ChildItem 'upstream/League-Soccer-master/src/base/math' -Filter '*.cpp').FullName
 Checked $Zig (@('c++','-std=c++17','-O2','-Wno-ignored-attributes','-include','project/tests/UFGHostCompat.hpp','-Iupstream/League-Soccer-master/src','-Ideps/boost','-Ideps/include','-Ideps/SDL2/include','project/tests/UFGDonorVisualRigTest.cpp')+$math+@('-o',"$out/rig_test.exe"))
 Checked "$out/rig_test.exe" @('project/app/src/main/assets',$out)
 if($RenderRig){foreach($model in @('farrukh','abdujabborov','israilov')){Checked node @('project/tests/render_donor_rig_test.js',$model);& ./project/tests/run_render_fixture.ps1 "$out/$model";Checked node @('project/tests/render_donor_rig_test.js',$model,'kit');& ./project/tests/run_render_fixture.ps1 "$out/${model}_kit"}}
 Checked node @('project/tests/verify_modification_inventory.js')
 Write-Output 'PASS 20.13 media models/portraits/club kit/personal goal clips, preserved default goal/physics/input and saved purchases. Physical phone performance remains unmeasured.'
} finally {Pop-Location}

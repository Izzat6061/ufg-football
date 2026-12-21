# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-18.
param([Parameter(Mandatory=$true)][string]$Zig,[switch]$SkipVisuals)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
function Checked([string]$Exe,[string[]]$Arguments){& $Exe @Arguments;if($LASTEXITCODE){throw "$Exe failed ($LASTEXITCODE)"}}
Push-Location $root
try{
 New-Item -ItemType Directory -Force project/verification/host | Out-Null
 Checked node @('project/tests/verify_match_assets.js')
 Checked node @('project/tests/verify_match_control.js',$Zig)
 Checked node @('project/tests/verify_dribble_press_behavior.js',$Zig)
 Checked node @('project/tests/verify_finish_behavior.js',$Zig)
 $math=(Get-ChildItem upstream/League-Soccer-master/src/base/math -Filter '*.cpp').FullName
 foreach($pair in @(@('UFGMatchCameraTest','match_camera'),@('UFGImportedGoalTest','imported_goal'))){
  Checked $Zig (@('c++','-std=c++17','-O2','-Wno-ignored-attributes','-include','project/tests/UFGHostCompat.hpp','-Iupstream/League-Soccer-master/src','-Iproject/jni','-Ideps/boost','-Ideps/include','-Ideps/SDL2/include',"project/tests/$($pair[0]).cpp")+$math+@('-o',"project/verification/host/$($pair[1]).exe"))
  Checked "project/verification/host/$($pair[1]).exe" @()
 }
 Checked node @('project/tests/verify_camera_geometry.js','project/verification/host/match_camera.exe')
 Checked node @('project/tests/verify_room_controller.js')
 & ./project/tests/verify_crowd_load.ps1 -Zig $Zig -Asset media/objects/stadiums/test/mobile_stadium.ase
 if(!$SkipVisuals){
  & ./project/tests/verify_shaders.ps1
  Checked node @('project/tests/render_match_crowd_test.js')
  & ./project/tests/run_render_fixture.ps1 project/verification/match_crowd
  Checked node @('project/tests/render_imported_goal_test.js')
  & ./project/tests/run_render_fixture.ps1 project/verification/imported_goal_preview
 }
 Write-Output 'PASS V20.9 gameplay, camera, motion, source protection, menu/LAN and rendering checks. Phone frame-time measurements remain separate.'
}finally{Pop-Location}

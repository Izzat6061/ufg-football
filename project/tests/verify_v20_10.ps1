# UFG_MODIFIED_NOTICE: Current repair verification entry point, 2026-10-18.
param([Parameter(Mandatory=$true)][string]$Zig,[string]$Python='python')
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
function Checked([string]$Exe,[string[]]$Arguments){& $Exe @Arguments;if($LASTEXITCODE){throw "$Exe failed ($LASTEXITCODE)"}}
Push-Location $root
try {
 Checked node @('project/tests/verify_match_assets.js')
 Checked node @('project/tests/verify_match_control.js',$Zig)
 Checked node @('project/tests/verify_dribble_press_behavior.js',$Zig)
 Checked node @('project/tests/verify_finish_behavior.js',$Zig)
 & ./project/tests/verify_camera_perf.ps1 -Zig $Zig -SkipShaders
 & ./project/tests/verify_cinema.ps1 -Zig $Zig -SkipRegressions -SkipShaders
 & ./project/verify_mobile.ps1 -SkipNative
 Checked $Python @('project/tests/verify_held_controls.py')
 Checked node @('project/tests/verify_room_controller.js')
 & ./project/tests/verify_crowd_load.ps1 -Zig $Zig -Asset media/objects/stadiums/test/mobile_stadium.ase
 & ./project/tests/verify_shaders.ps1
 foreach($name in @('match_crowd','crowd_equivalence','match_camera')){
  Checked node @("project/tests/render_${name}_test.js")
  $folder=if($name -eq 'match_camera'){'match_camera_preview'}else{$name}
  & ./project/tests/run_render_fixture.ps1 "project/verification/$folder"
 }
 Checked node @('project/tests/verify_modification_inventory.js')
 Write-Output 'PASS current 20.10 source, joystick, gameplay, camera, motion, UI and rendering host checks. Phone frame-time and heat measurements require a physical device.'
} finally {Pop-Location}

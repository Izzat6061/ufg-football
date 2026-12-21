# UFG_MODIFIED_NOTICE: 20.14 isolated 3D card opening verification.
param([string]$Python='python',[string]$Sdk=$env:ANDROID_HOME,[string]$Zig='zig',[switch]$RenderStage,[switch]$SkipInventory)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if(!$Sdk){$Sdk=Join-Path $env:LOCALAPPDATA 'Android/Sdk'}
function Checked([string]$Exe,[string[]]$Arguments){& $Exe @Arguments;if($LASTEXITCODE){throw "$Exe failed ($LASTEXITCODE)"}}
Push-Location $root
try {
 Checked node @('project/tests/verify_reveal_scope.js')
 & ./project/verify_mobile.ps1 -SkipNative -Sdk $Sdk
 $classes='project/verification/java'
 Checked javac @('-encoding','UTF-8','-cp',$classes,'-d',$classes,'project/tests/UFGPlayerDetailsTest.java','project/tests/UFGMediaPlayersTest.java','project/tests/UFGRevealTest.java','project/tests/UFGTrainingTest.java','project/tests/UFGTrainingFrameExport.java')
 Checked java @('-Djava.awt.headless=true','-cp',$classes,'org.libsdl.app.UFGRevealTest','project/app/src/main/assets','project/verification/reveal')
 Checked java @('-Djava.awt.headless=true','-cp',$classes,'org.libsdl.app.UFGMediaPlayersTest','project/app/src/main/assets','project/verification/media_ui')
 Checked java @('-Djava.awt.headless=true','-cp',$classes,'org.libsdl.app.UFGTrainingTest','project/app/src/main/assets','project/verification/training')
 Checked java @('-Djava.awt.headless=true','-cp',$classes,'org.libsdl.app.UFGPlayerDetailsTest','project/app/src/main/assets','project/verification/player_details')
 Checked $Python @('project/tests/verify_full_reveal.py')
 Checked $Python @('project/tests/verify_fullgoal_native.py','--zig',$Zig)
 Checked $Python @('project/tests/verify_reveal_motion.py')
 Checked $Python @('project/tests/verify_market_facts.py')
 Checked $Python @('project/tests/verify_held_controls.py')
 Checked node @('project/tests/verify_room_controller.js')
 if($RenderStage){
  Checked java @('-Djava.awt.headless=true','-cp',$classes,'org.libsdl.app.UFGTrainingFrameExport','project/app/src/main/assets','project/verification/training')
  foreach($model in @('farrukh','abdujabborov','israilov','ronaldo')){
   Checked node @('project/tests/render_reveal.js',$model);& ./project/tests/run_reveal_fixture.ps1 "project/verification/reveal/gpu/$model"
   Checked node @('project/tests/render_reveal.js',$model,'--training');& ./project/tests/run_reveal_fixture.ps1 "project/verification/training/gpu/$model"
  }
 }
 if(!$SkipInventory){Checked node @('project/tests/verify_modification_inventory.js')}
 Write-Output 'PASS 20.14 full 52-joint personal clips in stage/native goal renderer, balanced gait, solo practice, rating layout, caption-free opening crest, centered card/club name, no skip, lifecycle and preserved match simulation.'
} finally {Pop-Location}

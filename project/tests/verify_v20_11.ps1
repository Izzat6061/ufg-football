# UFG_MODIFIED_NOTICE: Current 20.11 market verification, 2026-10-18.
param([Parameter(Mandatory=$true)][string]$Zig,[string]$Python='python',[string]$Sdk=$env:ANDROID_HOME)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if(!$Sdk){$Sdk=Join-Path $env:LOCALAPPDATA 'Android/Sdk'}
function Checked([string]$Exe,[string[]]$Arguments){& $Exe @Arguments;if($LASTEXITCODE){throw "$Exe failed ($LASTEXITCODE)"}}
Push-Location $root
try {
 Checked node @('project/tests/verify_market_scope.js')
 Checked $Python @('project/tests/verify_market_facts.py')
 $classes='project/verification/market_java'
 New-Item -ItemType Directory -Force $classes | Out-Null
 $all=(Get-ChildItem -LiteralPath 'project/app/src/main/java' -Filter '*.java' -Recurse).FullName
 Checked javac (@('-encoding','UTF-8','-source','8','-target','8','-Xlint:-options','-cp',"$Sdk/platforms/android-34/android.jar",'-d',$classes)+$all)
 Checked javac @('-encoding','UTF-8','-cp',$classes,'-d',$classes,'project/tests/UFGMobilePreview.java','project/tests/UFGMarket2026UiTest.java')
 Checked java @('-Djava.awt.headless=true','-cp',$classes,'org.libsdl.app.UFGMarket2026UiTest','project/app/src/main/assets','project/verification/market_preview')
 Checked $Python @('project/tests/verify_market_native.py','--zig',$Zig)
 Checked $Python @('project/tests/verify_held_controls.py')
 Checked node @('project/tests/verify_room_controller.js')
 Checked node @('project/tests/verify_modification_inventory.js')
 Write-Output 'PASS 20.11 catalogue, native saved-state upgrade, transfer ownership/crest, Russian positions and production UI host checks. Phone frame-time requires a physical device.'
} finally {Pop-Location}

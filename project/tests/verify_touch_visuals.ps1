# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
param([string]$Jdk='C:/Program Files/Eclipse Adoptium/jdk-17.0.20.101-hotspot',[string]$Sdk='C:/Users/Sobirjon/AppData/Local/Android/Sdk')
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$classes=Join-Path $root 'project/verification/touch_visuals_java'
$oldClasses=Join-Path $root 'project/verification/java'
$jar=Join-Path $Sdk 'platforms/android-34/android.jar'
New-Item -ItemType Directory -Force -Path $classes | Out-Null
function Checked([string]$Executable,[string[]]$Arguments){& $Executable @Arguments;if($LASTEXITCODE){throw "$Executable failed ($LASTEXITCODE)"}}
Push-Location $root
try{
 $sources=@('UFGControlScene','UFGControlLayout','UFGGameCanvas','UFGControlFrameState','UFGGestureState','UFGMobileScene','UFGMobileModel','UFGRussian','UFGIntroState','UFGUiRefresh')|ForEach-Object {"project/app/src/main/java/org/libsdl/app/$_.java"}
 Checked "$Jdk/bin/javac.exe" (@('-encoding','UTF-8','-source','8','-target','8','-Xlint:-options','-cp',"$jar;$oldClasses",'-d',$classes)+$sources+@('project/tests/UFGMobilePreview.java','project/tests/UFGTouchVisualTest.java','project/tests/UFGClassicUiTest.java','project/tests/UFGV12PresentationTest.java','project/tests/UFGFrameRefreshTest.java','project/tests/UFGGestureStateTest.java'))
 foreach($test in @('UFGTouchVisualTest','UFGClassicUiTest','UFGV12PresentationTest')){Checked "$Jdk/bin/java.exe" @('-Djava.awt.headless=true','-cp',"$classes;$oldClasses;$jar","org.libsdl.app.$test",'project/app/src/main/assets',"project/verification/touch_visuals/$test")}
 foreach($test in @('UFGFrameRefreshTest','UFGGestureStateTest')){Checked "$Jdk/bin/java.exe" @('-cp',"$classes;$oldClasses;$jar","org.libsdl.app.$test")}
 Checked node @('project/tests/verify_control_font.js')
}finally{Pop-Location}

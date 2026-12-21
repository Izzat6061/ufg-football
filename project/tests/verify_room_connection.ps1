# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
param([string]$Sdk="$env:LOCALAPPDATA/Android/Sdk")
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
function Checked([string]$Exe,[string[]]$Arguments){& $Exe @Arguments;if($LASTEXITCODE){throw "$Exe failed ($LASTEXITCODE)"}}
Push-Location $root
try{
 $java='C:/Program Files/Eclipse Adoptium/jdk-17.0.20.101-hotspot/bin'
 $classes='project/verification/room_connection_java';New-Item -ItemType Directory -Force $classes | Out-Null
 $sources=(Get-ChildItem project/app/src/main/java -Filter '*.java' -Recurse).FullName
 Checked "$java/javac.exe" (@('-encoding','UTF-8','-source','8','-target','8','-Xlint:-options','-cp',"$Sdk/platforms/android-34/android.jar",'-d',$classes)+$sources)
 Checked "$java/javac.exe" @('-encoding','UTF-8','-cp',$classes,'-d',$classes,'project/tests/UFGLanTransportTest.java','project/tests/UFGRoomConnectionTest.java')
 Checked "$java/java.exe" @('-cp',$classes,'org.libsdl.app.UFGLanTransportTest')
 Checked "$java/java.exe" @('-cp',$classes,'org.libsdl.app.UFGRoomConnectionTest')
}finally{Pop-Location}

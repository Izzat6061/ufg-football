# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$Zig,[string]$Sdk="$env:LOCALAPPDATA/Android/Sdk")
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
function Checked([string]$Exe,[string[]]$Arguments){& $Exe @Arguments;if($LASTEXITCODE){throw "$Exe failed ($LASTEXITCODE)"}}
Push-Location $root
try{
 $out='project/verification/host';New-Item -ItemType Directory -Force $out | Out-Null
 Checked node @('project/tests/verify_room_scope.js')
 Checked $Zig @('cc','-O2','-DSQLITE_THREADSAFE=1','-DSQLITE_OMIT_LOAD_EXTENSION=1','-c','deps/sqlite3/sqlite3.c','-o',"$out/room_sqlite.o")
 Checked $Zig @('c++','-std=c++17','-O2','-Iproject/jni','-Ideps/sqlite3','project/tests/UFGClubRoomTest.cpp',"$out/room_sqlite.o",'-o',"$out/club_room.exe")
 Checked "$out/club_room.exe" @("$out/personal_club_$([DateTime]::UtcNow.Ticks).sqlite")
 foreach($pair in @(@('UFGRoomRuntimeTest','room_runtime'),@('UFGTouchKnockOnTest','touch_knock'))){
  Checked $Zig @('c++','-std=c++17','-O2','-Iproject/jni','-Iupstream/League-Soccer-master/src',"project/tests/$($pair[0]).cpp",'-o',"$out/$($pair[1]).exe")
  Checked "$out/$($pair[1]).exe" @()
 }
 $math=(Get-ChildItem upstream/League-Soccer-master/src/base/math -Filter '*.cpp').FullName
 Checked $Zig (@('c++','-std=c++17','-O2','-DSDL_MAIN_HANDLED','-DWIN32','-Wno-ignored-attributes','-include','project/tests/UFGHostCompat.hpp','-Iupstream/League-Soccer-master/src','-Iproject/jni','-Ideps/boost','-Ideps/include','-Ideps/SDL2/include','project/tests/UFGRoomInputTest.cpp','upstream/League-Soccer-master/src/hid/touchgamepad.cpp','upstream/League-Soccer-master/src/base/log.cpp')+$math+@('-o',"$out/room_input.exe"))
 Checked "$out/room_input.exe" @()
 Checked node @('project/tests/verify_room_integration.js',$Zig)
 Checked node @('project/tests/verify_room_sprint.js',$Zig)
 $java=if($env:JAVA_HOME){Join-Path $env:JAVA_HOME 'bin'}else{'C:/Program Files/Eclipse Adoptium/jdk-17.0.20.101-hotspot/bin'}
 $classes='project/verification/java';$sources=(Get-ChildItem project/app/src/main/java -Filter '*.java' -Recurse).FullName
 Checked "$java/javac.exe" (@('-encoding','UTF-8','-source','8','-target','8','-Xlint:-options','-cp',"$Sdk/platforms/android-34/android.jar",'-d',$classes)+$sources)
 Checked "$java/javac.exe" @('-encoding','UTF-8','-cp',$classes,'-d',$classes,'project/tests/UFGLanTransportTest.java','project/tests/UFGMobilePreview.java','project/tests/UFGRoomUiTest.java')
 Checked "$java/java.exe" @('-cp',$classes,'org.libsdl.app.UFGLanTransportTest')
 Checked "$java/java.exe" @('-Djava.awt.headless=true','-cp',$classes,'org.libsdl.app.UFGRoomUiTest','project/app/src/main/assets','project/verification/previews/room_v20_7')
 Checked $Zig @('c++','-std=c++17','-O2','-Iupstream/League-Soccer-master/src','project/tests/UFGSkinningTest.cpp','-o',"$out/room_skinning.exe")
 Checked "$out/room_skinning.exe" @('project/app/src/main/assets/media/objects/players/donor')
 Write-Output 'PASS V20.7 room, club, input, sprint, transport, UI and CPU skin regressions. Desktop verification; no two-phone Wi-Fi/FPS measurement.'
}finally{Pop-Location}

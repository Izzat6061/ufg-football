# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$Zig)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
Push-Location $root
try{
 node project/tests/verify_v20_scope.js
 if($LASTEXITCODE){throw 'V20 frozen scope failed'}
 $out='project/verification/host';New-Item -ItemType Directory -Force -Path $out | Out-Null
 $math=(Get-ChildItem 'upstream/League-Soccer-master/src/base/math/*.cpp').FullName
 & $Zig c++ -std=c++17 -O2 -include project/tests/UFGHostCompat.hpp -Iproject/jni -Iupstream/League-Soccer-master/src -Ideps/boost -Ideps/include -Ideps/SDL2/include -Ideps/sqlite3 project/tests/UFGV20Test.cpp project/jni/mobile_competitions.cpp "$out/sqlite3_v17.o" @math -o "$out/v20.exe"
 if($LASTEXITCODE){throw 'V20 regression compile failed'}
 & "$out/v20.exe" $out
 if($LASTEXITCODE){throw 'V20 regression failed'}
 & $Zig c++ -std=c++17 -O2 -Iupstream/League-Soccer-master/src project/tests/UFGMobileAudioMixerTest.cpp -o "$out/audio_v20.exe"
 if($LASTEXITCODE){throw 'Audio compile failed'}
 & "$out/audio_v20.exe"
 if($LASTEXITCODE){throw 'Audio regression failed'}
 & $Zig c++ -std=c++17 -O2 -Iproject/jni -Iupstream/League-Soccer-master/src -Ideps/sqlite3 project/tests/UFGCompetitionTest.cpp project/jni/mobile_competitions.cpp "$out/sqlite3_v17.o" -o "$out/competition_v20.exe"
 if($LASTEXITCODE){throw 'Competition compile failed'}
 & "$out/competition_v20.exe" $out
 if($LASTEXITCODE){throw 'Competition regression failed'}
 node project/tests/verify_v17_integration.js $Zig
 if($LASTEXITCODE){throw 'Replay/stats/pacing integration failed'}
 $j='project/verification/java-v20';New-Item -ItemType Directory -Force -Path $j | Out-Null
 javac -encoding UTF-8 -d $j project/app/src/main/java/org/libsdl/app/UFGMobileScene.java project/app/src/main/java/org/libsdl/app/UFGMobileModel.java project/app/src/main/java/org/libsdl/app/UFGRussian.java project/app/src/main/java/org/libsdl/app/UFGIntroState.java project/app/src/main/java/org/libsdl/app/UFGControlLayout.java project/app/src/main/java/org/libsdl/app/UFGControlScene.java project/app/src/main/java/org/libsdl/app/UFGGestureState.java project/app/src/main/java/org/libsdl/app/UFGMenuMusicState.java project/tests/UFGMobilePreview.java project/tests/UFGV20UiTest.java project/tests/UFGV19UiTest.java project/tests/UFGV17UiTest.java project/tests/UFGGestureStateTest.java
 if($LASTEXITCODE){throw 'V20 Canvas compile failed'}
 foreach($test in @('UFGV20UiTest','UFGV19UiTest','UFGV17UiTest')){java '-Djava.awt.headless=true' -cp $j "org.libsdl.app.$test" project/app/src/main/assets "evidence/v20/ui/$test";if($LASTEXITCODE){throw "Canvas $test failed"}}
 java -cp $j org.libsdl.app.UFGGestureStateTest
 if($LASTEXITCODE){throw 'Gesture regressions failed'}
 $audio='project/verification/java-v20audio';New-Item -ItemType Directory -Force -Path $audio | Out-Null
 $stubs=(Get-ChildItem project/tests/v20audio -Recurse -File -Filter '*.java').FullName
 javac -encoding UTF-8 -d $audio @stubs project/app/src/main/java/org/libsdl/app/UFGMenuMusic.java project/app/src/main/java/org/libsdl/app/UFGMenuMusicState.java
 if($LASTEXITCODE){throw 'Production music adapter host compile failed'}
 java -cp $audio org.libsdl.app.UFGV20MusicAdapterTest
 if($LASTEXITCODE){throw 'Production music adapter regression failed'}
}finally{Pop-Location}

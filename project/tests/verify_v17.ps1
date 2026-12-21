# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$Zig,[switch]$FixesOnly)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
Push-Location $root
try{
 if(!$FixesOnly){& (Join-Path $PSScriptRoot 'verify_v16.ps1') -Zig $Zig}
 node project/tests/verify_v17_integration.js $Zig
 if($LASTEXITCODE){throw 'V17 production integration failed'}
 $out='project/verification/host';New-Item -ItemType Directory -Force -Path $out | Out-Null
 & $Zig cc -O2 -DSQLITE_THREADSAFE=1 -DSQLITE_OMIT_LOAD_EXTENSION=1 -c deps/sqlite3/sqlite3.c -o "$out/sqlite3_v17.o"
 if($LASTEXITCODE){throw 'SQLite host build failed'}
 & $Zig c++ -std=c++17 -O2 -Iproject/jni -Iupstream/League-Soccer-master/src -Ideps/sqlite3 project/tests/UFGMatchFixesTest.cpp project/jni/mobile_competitions.cpp "$out/sqlite3_v17.o" -o "$out/match_fixes_v17.exe"
 if($LASTEXITCODE){throw 'V17 regression compile failed'}
 & "$out/match_fixes_v17.exe" $out
 if($LASTEXITCODE){throw 'V17 regression failed'}
 $javaOut='project/verification/java-v17';New-Item -ItemType Directory -Force -Path $javaOut | Out-Null
 javac -encoding UTF-8 -d $javaOut project/app/src/main/java/org/libsdl/app/UFGMobileScene.java project/app/src/main/java/org/libsdl/app/UFGMobileModel.java project/app/src/main/java/org/libsdl/app/UFGRussian.java project/app/src/main/java/org/libsdl/app/UFGIntroState.java project/app/src/main/java/org/libsdl/app/UFGControlLayout.java project/app/src/main/java/org/libsdl/app/UFGControlScene.java project/app/src/main/java/org/libsdl/app/UFGGestureState.java project/tests/UFGMobilePreview.java project/tests/UFGV17UiTest.java
 if($LASTEXITCODE){throw 'V17 Canvas test compile failed'}
 java '-Djava.awt.headless=true' -cp $javaOut org.libsdl.app.UFGV17UiTest project/app/src/main/assets evidence/v17/ui
 if($LASTEXITCODE){throw 'V17 Canvas picker/replay test failed'}
}finally{Pop-Location}

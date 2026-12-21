# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$Zig,[switch]$NewOnly)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
Push-Location $root
try{
 if(!$NewOnly){& (Join-Path $PSScriptRoot 'verify_v17.ps1') -Zig $Zig}
 node project/tests/verify_v19_scope.js
 if($LASTEXITCODE){throw 'V19 independent scope audit failed'}
 $out='project/verification/host';New-Item -ItemType Directory -Force -Path $out | Out-Null
 $math=(Get-ChildItem 'upstream/League-Soccer-master/src/base/math/*.cpp').FullName
 & $Zig c++ -std=c++17 -O2 -include project/tests/UFGHostCompat.hpp -Iupstream/League-Soccer-master/src -Ideps/boost -Ideps/include -Ideps/SDL2/include project/tests/UFGMobileAdaptationTest.cpp upstream/League-Soccer-master/src/onthepitch/ballphysics.cpp @math -o "$out/mobile_v19.exe"
 if($LASTEXITCODE){throw 'V19 adaptation host compile failed'}
 & "$out/mobile_v19.exe"
 if($LASTEXITCODE){throw 'V19 adaptation regression failed'}
 & $Zig c++ -std=c++17 -O2 -include project/tests/UFGHostCompat.hpp -Iupstream/League-Soccer-master/src -Iproject/jni -Ideps/boost -Ideps/include -Ideps/SDL2/include project/tests/UFGBroadcastCameraTest.cpp @math -o "$out/broadcast_v18.exe"
 if($LASTEXITCODE){throw 'Camera test compile failed'}
 & "$out/broadcast_v18.exe"
 if($LASTEXITCODE){throw 'Camera projection/damping failed'}
 $javaOut='project/verification/java-v19';New-Item -ItemType Directory -Force -Path $javaOut | Out-Null
 javac -encoding UTF-8 -d $javaOut project/app/src/main/java/org/libsdl/app/UFGMobileScene.java project/app/src/main/java/org/libsdl/app/UFGMobileModel.java project/app/src/main/java/org/libsdl/app/UFGRussian.java project/app/src/main/java/org/libsdl/app/UFGIntroState.java project/app/src/main/java/org/libsdl/app/UFGControlLayout.java project/app/src/main/java/org/libsdl/app/UFGControlScene.java project/app/src/main/java/org/libsdl/app/UFGGestureState.java project/tests/UFGMobilePreview.java project/tests/UFGV19UiTest.java project/tests/UFGGestureStateTest.java
 if($LASTEXITCODE){throw 'V19 Canvas compile failed'}
 java '-Djava.awt.headless=true' -cp $javaOut org.libsdl.app.UFGV19UiTest project/app/src/main/assets evidence/v19/ui
 if($LASTEXITCODE){throw 'V19 Canvas captions/gesture failed'}
 java -cp $javaOut org.libsdl.app.UFGGestureStateTest
 if($LASTEXITCODE){throw 'V19 gesture regressions failed'}
 node project/tests/crowd_instancing_probe.js
 if($LASTEXITCODE){throw 'Real crowd VAT instancing/shading probe failed'}
 node project/tests/pitch_detail_probe.js v19
 if($LASTEXITCODE){throw 'V19 real-photo pitch/rim probe failed'}
 node project/tests/player_material_probe.js v19
 if($LASTEXITCODE){throw 'V19 original face/model probe failed'}
}finally{Pop-Location}

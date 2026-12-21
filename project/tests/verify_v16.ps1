# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$Zig,[switch]$StatesOnly)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
Push-Location $root
try{
 node project/tests/verify_v16_scope.js
 if($LASTEXITCODE){throw 'V16 native integration/scope failed'}
 if(!$StatesOnly){& (Join-Path $PSScriptRoot 'verify_v15.ps1') -Zig $Zig}
 $math=(Get-ChildItem 'upstream/League-Soccer-master/src/base/math/*.cpp').FullName
 & $Zig c++ -std=c++17 -O2 -include project/tests/UFGHostCompat.hpp -Iupstream/League-Soccer-master/src -Ideps/boost -Ideps/include -Ideps/SDL2/include project/tests/UFGMobileStatesTest.cpp upstream/League-Soccer-master/src/onthepitch/ballphysics.cpp @math -o project/verification/host/v16_mobile_states.exe
 if($LASTEXITCODE){throw 'V16 mobile states compile failed'}
 & project/verification/host/v16_mobile_states.exe
 if($LASTEXITCODE){throw 'V16 mobile states failed'}
}finally{Pop-Location}

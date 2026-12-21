# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$Zig)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
Push-Location $root
try {
  $math=(Get-ChildItem 'upstream/League-Soccer-master/src/base/math/*.cpp').FullName
  $out='project/verification/host/through_pass_test.exe'
  & $Zig c++ -std=c++17 -O2 -Wno-ignored-attributes -include project/tests/UFGHostCompat.hpp -I upstream/League-Soccer-master/src -I deps/boost -I deps/include -I deps/SDL2/include project/tests/UFGThroughPassTest.cpp @math -o $out
  if($LASTEXITCODE){throw 'Through pass test compile failed'}
  & $out
  if($LASTEXITCODE){throw 'Through pass selection failed'}
}finally{Pop-Location}

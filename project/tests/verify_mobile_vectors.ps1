# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$Zig)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
Push-Location $root
try {
  node project/tests/verify_vector_scope.js check
  if($LASTEXITCODE){throw 'Animation/root-motion scope check failed'}
  $math=(Get-ChildItem 'upstream/League-Soccer-master/src/base/math/*.cpp').FullName
  $out='project/verification/host/mobile_vectors_test.exe'
  New-Item -ItemType Directory -Force (Split-Path $out -Parent) | Out-Null
  $ErrorActionPreference='Continue'
  & $Zig c++ -std=c++17 -O2 -include project/tests/UFGHostCompat.hpp -I upstream/League-Soccer-master/src -I deps/boost -I deps/include -I deps/SDL2/include project/tests/UFGMobileVectorsTest.cpp upstream/League-Soccer-master/src/onthepitch/ballphysics.cpp @math -o $out
  if($LASTEXITCODE){throw 'Native vector test compile failed'}
  & $out
  if($LASTEXITCODE){throw 'Native vector behavior test failed'}
}finally{Pop-Location}

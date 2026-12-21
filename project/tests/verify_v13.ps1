# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$Zig)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
Push-Location $root
try {
  $out='project/verification/host';New-Item -ItemType Directory -Force -Path $out | Out-Null
  function Checked([string[]]$Arguments){$ErrorActionPreference='Continue'; & $Zig @Arguments;if($LASTEXITCODE){throw 'V13 test build failed'}}
  Checked @('cc','-O2','-DSQLITE_THREADSAFE=1','-DSQLITE_OMIT_LOAD_EXTENSION=1','-c','deps/sqlite3/sqlite3.c','-o',"$out/sqlite3_v13.o")
  Checked @('c++','-std=c++17','-O2','-Iproject/jni','-Iupstream/League-Soccer-master/src','-Ideps/sqlite3','project/tests/UFGCompetitionTest.cpp','project/jni/mobile_competitions.cpp',"$out/sqlite3_v13.o",'-o',"$out/competition_v13.exe")
  & "$out/competition_v13.exe" $out;if($LASTEXITCODE){throw 'SQL competition/clock behavior failed'}
  node project/tests/verify_new_models.js;if($LASTEXITCODE){throw 'Supplied GLB fidelity/owner test failed'}
  node project/tests/verify_vector_scope.js check;if($LASTEXITCODE){throw 'Protected scope changed'}
}finally{Pop-Location}

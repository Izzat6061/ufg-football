# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$Zig)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
Push-Location $root
try{
 $out='project/verification/host';$assets=(Resolve-Path 'project/app/src/main/assets').Path
 & $Zig cc -O2 -DSQLITE_THREADSAFE=1 -DSQLITE_OMIT_LOAD_EXTENSION=1 -c deps/sqlite3/sqlite3.c -o "$out/sqlite3_clubs.o"
 if($LASTEXITCODE){throw 'SQLite harness failed'}
 $math=(Get-ChildItem 'upstream/League-Soccer-master/src/base/math/*.cpp').FullName
 & $Zig c++ -std=c++17 -O2 -Wno-ignored-attributes -include project/tests/UFGHostCompat.hpp -Iupstream/League-Soccer-master/src -Ideps/boost -Ideps/include -Ideps/SDL2/include -Ideps/sqlite3 project/tests/UFGClubsTest.cpp upstream/League-Soccer-master/src/data/donorclubs.cpp upstream/League-Soccer-master/src/utils/database.cpp @math "$out/sqlite3_clubs.o" -o "$out/clubs_test.exe"
 if($LASTEXITCODE){throw 'Club harness compile failed'}
 $scratch=Join-Path (Resolve-Path $out) ('clubs-'+[Guid]::NewGuid().ToString('N')+'.sqlite')
 Copy-Item -LiteralPath "$assets/databases/default/database.sqlite" -Destination $scratch
 # The probe table is empty on a v14/v7 installation; adding it lets the same
 # preservation query inspect both pre-migration and post-upgrade databases.
 node project/tests/prepare_club_probe.js $scratch
 if($LASTEXITCODE){throw 'Club probe preparation failed'}
 foreach($run in 1..2){& "$out/clubs_test.exe" $assets "$assets/databases/default/database.sqlite" $scratch;if($LASTEXITCODE){throw 'Club migration/reload failed'}}
 & $Zig c++ -std=c++17 -O2 -Iproject/jni -Ideps/sqlite3 project/tests/UFGLeagueExpansionTest.cpp project/jni/mobile_competitions.cpp "$out/sqlite3_clubs.o" -o "$out/league_expansion.exe"
 if($LASTEXITCODE){throw 'League expansion compile failed'}
 & "$out/league_expansion.exe" $out
 if($LASTEXITCODE){throw 'Safe league expansion failed'}
}finally{Pop-Location}

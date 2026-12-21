# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$Zig)
$ErrorActionPreference='Stop'
$project=Split-Path $PSScriptRoot -Parent
$root=Split-Path $project -Parent
Push-Location $root
try {
  $out=Join-Path $project 'verification/host';New-Item -ItemType Directory -Force $out | Out-Null
  function Checked([string[]]$Arguments){$ErrorActionPreference='Continue';& $Zig @Arguments;if($LASTEXITCODE){throw 'Donor native compilation failed'}}
  Checked -Arguments @('cc','-O2','-DSQLITE_THREADSAFE=1','-DSQLITE_OMIT_LOAD_EXTENSION=1','-c','deps/sqlite3/sqlite3.c','-o',"$out/sqlite3_test.o")
  Checked -Arguments @('c++','-std=c++17','-O2','-I','upstream/League-Soccer-master/src','project/tests/UFGDonorAssetTest.cpp','-o',"$out/donor_asset_test.exe")
  & "$out/donor_asset_test.exe" "$project/app/src/main/assets/media/objects/players/donor";if($LASTEXITCODE){throw 'Donor asset test failed'}
  Checked -Arguments @('c++','-std=c++17','-O2','-I','upstream/League-Soccer-master/src','-I','deps/sqlite3','project/tests/UFGDonorTradeTest.cpp','upstream/League-Soccer-master/src/menu/career/career_persistence.cpp','upstream/League-Soccer-master/src/menu/career/career_common.cpp',"$out/sqlite3_test.o",'-o',"$out/donor_trade_test.exe")
  & "$out/donor_trade_test.exe" "$out/donor_career_test.save";if($LASTEXITCODE){throw 'Donor trade/save test failed'}
  $arguments=@('c++','-std=c++17','-O1','-include','project/tests/UFGHostCompat.hpp','-I','upstream/League-Soccer-master/src','-I','deps/boost','-I','deps/include','-I','deps/SDL2/include','-I','deps/sqlite3','project/tests/UFGDonorCatalogTest.cpp','upstream/League-Soccer-master/src/data/donorcatalog.cpp','upstream/League-Soccer-master/src/utils/database.cpp')
  $arguments+=(Get-ChildItem 'upstream/League-Soccer-master/src/base/math/*.cpp').FullName
  $arguments+=@("$out/sqlite3_test.o",'-o',"$out/donor_catalog_test.exe");Checked -Arguments $arguments
  $assets=Join-Path $project 'app/src/main/assets'
  foreach($run in 1..2){& "$out/donor_catalog_test.exe" $assets "$assets/databases/default/database.sqlite" "$out/donor_migration_final.sqlite";if($LASTEXITCODE){throw 'Donor DB migration/reload test failed'}}
}finally{Pop-Location}

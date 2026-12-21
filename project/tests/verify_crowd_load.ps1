# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$Zig, [string]$Asset)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$out=Join-Path $root 'project/verification/host'
$testExe=Join-Path $out 'crowd_load_v10_test.exe'
New-Item -ItemType Directory -Force -Path $out | Out-Null
Push-Location $root
try {
    $src='upstream/League-Soccer-master/src'
    $math=(Get-ChildItem "$src/base/math" -Filter '*.cpp').FullName
    $sources=@('project/tests/UFGCrowdLoadTest.cpp',"$src/loaders/aseloader.cpp",
        "$src/base/utils.cpp","$src/base/log.cpp","$src/base/geometry/triangle.cpp",
        "$src/base/geometry/trianglemeshutils.cpp","$src/base/geometry/aabb.cpp",
        "$src/scene/resources/geometrydata.cpp","$src/managers/resourcemanagerpool.cpp",
        "$src/types/refcounted.cpp")
    & $Zig c++ -std=c++17 -O2 -DSDL_MAIN_HANDLED -DWIN32 -Wno-ignored-attributes -include 'project/tests/WindowsPosixTimeShim.hpp' -I 'deps/include' -I 'deps/boost' -I 'deps/SDL2/include' -I $src @sources @math -o $testExe
    if($LASTEXITCODE){throw 'Production crowd loader test compile failed'}
    Push-Location 'project/app/src/main/assets'
    try {
        if($Asset) { & $testExe $Asset }
        else {
            & $testExe
            if($LASTEXITCODE){throw 'Production supporter load failed'}
            & $testExe 'media/objects/stadiums/test/mobile_stadium.ase'
        }
        if($LASTEXITCODE){throw 'Production ASE load failed'}
    } finally { Pop-Location }
} finally { Pop-Location }

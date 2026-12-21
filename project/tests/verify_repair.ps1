# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$Zig,[switch]$HostOnly,[switch]$BuildApk)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
function Checked([string]$Executable,[string[]]$Arguments){
    $ErrorActionPreference='Continue'
    & $Executable @Arguments 2>&1 | ForEach-Object {Write-Host $_.ToString()}
    if($LASTEXITCODE){throw "$Executable failed ($LASTEXITCODE)"}
}
Push-Location $root
try {
    $out='project/verification/host';New-Item -ItemType Directory -Force -Path $out | Out-Null
    Checked node @('project/tests/verify_repair_scope.js')
    Checked node @('project/tests/verify_vector_scope.js')
    Checked node @('project/tests/verify_repair_behavior.js',$Zig)
    $math=(Get-ChildItem 'upstream/League-Soccer-master/src/base/math' -Filter '*.cpp').FullName
    $common=@('c++','-std=c++17','-O2','-Wno-ignored-attributes','-include','project/tests/UFGHostCompat.hpp','-Iupstream/League-Soccer-master/src','-Iproject/jni','-Ideps/boost','-Ideps/include','-Ideps/SDL2/include','-Ideps/sqlite3')
    Checked $Zig ($common+@('project/tests/UFGMobileStatesTest.cpp','upstream/League-Soccer-master/src/onthepitch/ballphysics.cpp')+$math+@('-o',"$out/repair_states.exe"))
    Checked "$out/repair_states.exe" @()
    Checked $Zig ($common+@('project/tests/UFGThroughPassTest.cpp')+$math+@('-o',"$out/repair_through.exe"))
    Checked "$out/repair_through.exe" @()
    Checked $Zig ($common+@('-DSDL_MAIN_HANDLED','-DWIN32','project/tests/UFGNativeInputTest.cpp','upstream/League-Soccer-master/src/hid/touchgamepad.cpp','upstream/League-Soccer-master/src/base/log.cpp')+$math+@('-o',"$out/repair_input.exe"))
    Checked "$out/repair_input.exe" @()
    Checked $Zig @('cc','-O2','-DSQLITE_THREADSAFE=1','-DSQLITE_OMIT_LOAD_EXTENSION=1','-c','deps/sqlite3/sqlite3.c','-o',"$out/repair_sqlite.o")
    foreach($test in @('UFGCompetitionTest','UFGV20Test','UFGMatchFixesTest')){
        $support=if($test -eq 'UFGV20Test'){$math}else{@()}
        Checked $Zig ($common+@("project/tests/$test.cpp",'project/jni/mobile_competitions.cpp',"$out/repair_sqlite.o")+$support+@('-o',"$out/$test.exe"))
        Checked "$out/$test.exe" @($out)
    }
    if(!$HostOnly){
        foreach($abi in @('arm64-v8a','armeabi-v7a')){& ./project/verify_mobile.ps1 -Abi $abi}
        if($BuildApk){& ./project/build_verified_apk.ps1;& ./project/tests/verify_apk.ps1}
    }
    Write-Output 'PASS repair verification: production input methods, native state/through passes, tournament persistence, match counters and protected V20 resources.'
} finally {Pop-Location}

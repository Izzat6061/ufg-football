# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$Zig,[switch]$SkipShaders)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
function Checked([string]$Executable,[string[]]$Arguments){
 & $Executable @Arguments
 if($LASTEXITCODE){throw "$Executable failed ($LASTEXITCODE)"}
}
Push-Location $root
try{
 $out='project/verification/host';New-Item -ItemType Directory -Force -Path $out | Out-Null
 Checked node @('project/tests/verify_camera_perf_scope.js')
 $math=(Get-ChildItem 'upstream/League-Soccer-master/src/base/math' -Filter '*.cpp').FullName
 Checked $Zig (@('c++','-std=c++17','-O2','-Wno-ignored-attributes','-include','project/tests/UFGHostCompat.hpp','-Iupstream/League-Soccer-master/src','-Iproject/jni','-Ideps/boost','-Ideps/include','-Ideps/SDL2/include','project/tests/UFGMatchCameraTest.cpp')+$math+@('-o',"$out/camera_v20_10_verified.exe"))
 Checked "$out/camera_v20_10_verified.exe" @()
 Checked node @('project/tests/verify_camera_geometry.js',"$out/camera_v20_10_verified.exe")
 Checked node @('project/tests/verify_canvas_cache.js',$Zig)
 if(!$SkipShaders){& ./project/tests/verify_shaders.ps1}
 Write-Output 'PASS camera/performance verification.'
}finally{Pop-Location}

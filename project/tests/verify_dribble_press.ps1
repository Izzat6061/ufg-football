# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$Zig,[switch]$SkipShaders)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
Push-Location $root
try{
 node project/tests/verify_dribble_press_scope.js
 if($LASTEXITCODE){throw 'Dribble/pressure scope failed'}
 node project/tests/verify_vector_scope.js
 if($LASTEXITCODE){throw 'Protected vector baseline failed'}
 node project/tests/verify_dribble_press_behavior.js $Zig
 if($LASTEXITCODE){throw 'Production dribble/pressure behavior failed'}
 if(!$SkipShaders){& ./project/tests/verify_shaders.ps1}
 Write-Output 'PASS dribble/pressure production methods, marker geometry and shader verification.'
}finally{Pop-Location}

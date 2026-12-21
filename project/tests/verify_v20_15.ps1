param([Parameter(Mandatory=$true)][string]$Zig,[Parameter(Mandatory=$true)][string]$Python,[string]$Sdk=$env:ANDROID_HOME,[switch]$SkipInventory)
$ErrorActionPreference='Stop'
$env:UFG_ZIG=$Zig
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
function Checked([string]$Exe,[string[]]$Arguments){& $Exe @Arguments;if($LASTEXITCODE){throw "$Exe failed ($LASTEXITCODE)"}}
Push-Location $root
try{
 Checked node @('project/tests/verify_pressshot_scope.js')
 & ./project/tests/verify_dribble_press.ps1 -Zig $Zig -SkipShaders
 & ./project/tests/verify_finish.ps1 -Zig $Zig -SkipRegressions -SkipShaders
 Checked node @('project/tests/verify_powerplay_behavior.js',$Zig)
 & ./project/tests/verify_cinema.ps1 -Zig $Zig -SkipRegressions -SkipShaders
 & ./project/tests/verify_camera_perf.ps1 -Zig $Zig -SkipShaders
 & ./project/tests/verify_shaders.ps1
 # Includes verify_mobile.ps1 -SkipNative, all real Java card/practice tests,
 # full source finger-clip checks, native goal skin oracle and portrait/market rules.
 & ./project/tests/verify_v20_14.ps1 -Zig $Zig -Python $Python -Sdk $Sdk -SkipInventory
 if(!$SkipInventory){Checked node @('project/tests/verify_modification_inventory.js')}
 Write-Output 'PASS 20.15 real press input/commands, actual-force long-shot flights and provenance/keeper/reach guards; finish, cinema, camera/performance, shaders, mobile and all 20.14 presentation/practice/player-data regressions.'
}finally{Pop-Location}

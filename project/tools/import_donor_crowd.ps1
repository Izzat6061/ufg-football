# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([Parameter(Mandatory=$true)][string]$DonorRoot)
$ErrorActionPreference='Stop'
$projectRoot=Split-Path $PSScriptRoot -Parent
$media=Join-Path $projectRoot 'app\src\main\assets\media'
Add-Type -AssemblyName System.Drawing
if($PSVersionTable.PSVersion.Major -ge 6){
    throw 'Use Windows PowerShell 5.1 for the System.Drawing conversion helper.'
}
Add-Type -Path (Join-Path $PSScriptRoot 'ExportNativeCrowd.cs') -ReferencedAssemblies @('System.dll','System.Core.dll','System.Drawing.dll')
Add-Type -Path (Join-Path $PSScriptRoot 'FixCrowdRows.cs') -ReferencedAssemblies @('System.dll','System.Core.dll')
[ExportNativeCrowd]::Run((Resolve-Path -LiteralPath $DonorRoot).Path,(Join-Path $media 'objects\crowd'))
[FixCrowdRows]::Run((Join-Path $media 'objects\stadiums\test\test.ase'),(Join-Path $media 'objects\stadiums\test\mobile_stadium.ase'))
& (Join-Path $PSScriptRoot 'build_crowd_atlas.ps1') -DonorRoot $DonorRoot -OutputPath (Join-Path $media 'textures\stadium\crowd01.png')

# Restores the parts of UFG Football that are not stored in git (game assets,
# vendored native dependencies, model sources, market data) from an extracted
# UFG_Fotball_2026_v20_17 source folder.
#
#   powershell -File tools\restore_assets.ps1 C:\path\to\UFG_Fotball_2026_v20_17
param([Parameter(Mandatory = $true)][string]$Source)
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent

foreach ($need in 'project\app\src\main\assets\media', 'deps\SDL2', 'upstream\League-Soccer-master\src') {
    if (-not (Test-Path (Join-Path $Source $need))) { throw "Not a UFG source folder (missing $need): $Source" }
}

function Copy-Tree([string]$rel) {
    Write-Host "  $rel"
    $dst = Join-Path $repo $rel
    New-Item -ItemType Directory -Force -Path $dst | Out-Null
    Copy-Item -Path (Join-Path (Join-Path $Source $rel) '*') -Destination $dst -Recurse -Force
}

Write-Host "Restoring into ${repo}:"
Copy-Tree 'deps'
Copy-Tree 'project\model_sources'
$assets = 'project\app\src\main\assets'
New-Item -ItemType Directory -Force -Path (Join-Path $repo $assets) | Out-Null
# Tracked in git and never overwritten: football.config, locale\, media\shaders\
Get-ChildItem (Join-Path $Source $assets) | Where-Object { $_.Name -notin 'football.config', 'locale', 'media' } | ForEach-Object {
    if ($_.PSIsContainer) { Copy-Tree (Join-Path $assets $_.Name) }
    else { Copy-Item $_.FullName (Join-Path $repo $assets) -Force }
}
$media = Join-Path $assets 'media'
New-Item -ItemType Directory -Force -Path (Join-Path $repo $media) | Out-Null
Get-ChildItem (Join-Path $Source $media) | Where-Object { $_.Name -ne 'shaders' } | ForEach-Object {
    if ($_.PSIsContainer) { Copy-Tree (Join-Path $media $_.Name) }
    else { Copy-Item $_.FullName (Join-Path $repo $media) -Force }
}
Copy-Item (Join-Path $Source 'project\data\market_2026_facts.json') (Join-Path $repo 'project\data') -Force
# Assets modified in git (e.g. the referee kit) win over the archive copy.
git -C $repo checkout -- project/app/src/main/assets/media/objects 2>$null
Write-Host 'Done. These files are git-ignored; see docs\ENGINEERING.md.'

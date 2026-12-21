param([Parameter(Mandatory=$true)][string]$OriginalRoot)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$groups=@('upstream\League-Soccer-master\src\onthepitch','upstream\League-Soccer-master\src\data','upstream\League-Soccer-master\src\league','upstream\League-Soccer-master\src\base\math','upstream\League-Soccer-master\src\menu\career','upstream\League-Soccer-master\src\menu\league','project\app\src\main\assets\databases')
$files=@()
foreach($group in $groups){$files+=(Get-ChildItem -LiteralPath (Join-Path $OriginalRoot $group) -File -Recurse).FullName}
$media=Join-Path $OriginalRoot 'project\app\src\main\assets\media'
$files+=(Get-ChildItem -LiteralPath $media -File -Recurse | Where-Object {$_.FullName -notmatch '\\shaders\\'}).FullName
$files+=(Get-ChildItem -LiteralPath (Join-Path $OriginalRoot 'upstream\League-Soccer-master\src\systems\graphics\objects') -Filter 'graphics_camera.*' -File).FullName
$files+=(Join-Path $OriginalRoot 'upstream\League-Soccer-master\src\hid\touchgamepad.cpp')
$records=@()
foreach($before in ($files | Sort-Object -Unique)){
    $relative=$before.Substring($OriginalRoot.TrimEnd('\').Length+1)
    $after=Join-Path $root $relative
    if(!(Test-Path -LiteralPath $after)){throw "Protected file missing: $relative"}
    $beforeHash=(Get-FileHash -LiteralPath $before -Algorithm SHA256).Hash
    $afterHash=(Get-FileHash -LiteralPath $after -Algorithm SHA256).Hash
    if($beforeHash -ne $afterHash){throw "Protected file changed: $relative"}
    $records+=@{file=$relative.Replace('\','/');sha256=$afterHash.ToLowerInvariant()}
}
$out=Join-Path $root 'project\verification\protected_files.json'
$records | ConvertTo-Json -Depth 3 | Set-Content -LiteralPath $out -Encoding UTF8
Write-Output "PASS: $($records.Count) protected gameplay, AI, camera, animation, model, geometry, texture, sound and database files are byte-identical."

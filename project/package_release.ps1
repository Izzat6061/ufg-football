param([Parameter(Mandatory=$true)][string]$OriginalZip,[Parameter(Mandatory=$true)][string]$OutputZip)
$ErrorActionPreference='Stop'
$root=(Resolve-Path -LiteralPath (Split-Path $PSScriptRoot -Parent)).Path
$sourceFiles=@(Get-ChildItem -LiteralPath $root -File -Force)
foreach($directory in @('project','upstream','previews','history','branding','evidence')){
    $path=Join-Path $root $directory
    if(Test-Path -LiteralPath $path){$sourceFiles+=Get-ChildItem -LiteralPath $path -File -Recurse -Force}
}
$relative=@($sourceFiles | ForEach-Object {$_.FullName.Substring($root.Length+1).Replace('\','/')} | Where-Object {
    $_ -notmatch '^project/(?:\.gradle/|build/|verification/|app/build/|app/\.cxx/|\.cxx/)' -and
    $_ -notmatch '^project/verification[^/]*\.log$' -and $_ -ne 'project/local.properties' -and
    $_ -ne 'release_packaging.log' -and $_ -notmatch '\.apk$'
} | Sort-Object -Unique)
foreach($required in @('project/gradlew.bat','project/jni/CMakeLists.txt','project/app/src/main/assets/locale/uz.ini','project/app/src/main/res/drawable-nodpi/ufg_icon_art.png','TEKSHIRUV.md','CHANGED_FILES.md')){
    if($relative -notcontains $required){throw "Release file missing: $required"}
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
if($PSVersionTable.PSVersion.Major -ge 6){
    Add-Type -Path (Join-Path $PSScriptRoot 'tests\UFGArchivePackager.cs')
}else{
    Add-Type -Path (Join-Path $PSScriptRoot 'tests\UFGArchivePackager.cs') -ReferencedAssemblies @('System.dll','System.Core.dll','System.IO.Compression.dll','System.IO.Compression.FileSystem.dll')
}
[UFGArchivePackager]::Pack((Resolve-Path -LiteralPath $OriginalZip).Path,$root,[IO.Path]::GetFullPath($OutputZip),'UFG_Fotball_2026_Mobile_v6/','UFG_Fotball_2026_Mobile_v7/',$relative)

# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([string]$OriginalZip='C:/Users/Sobirjon/Desktop/ai/UFG_Fotball_2026_Mobile_v7_Source.zip')
$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$output=Join-Path (Split-Path (Split-Path $root -Parent) -Parent) 'outputs/UFG_Fotball_2026_v19_Mobile_Overhaul_Source.zip'
if(Test-Path -LiteralPath $output){throw 'Refusing to overwrite a previously delivered source archive'}
$sourceFiles=@(Get-ChildItem -LiteralPath $root -File -Force)
foreach($dir in @('project','upstream','previews','history','branding','evidence','deps/swappy-2.1.3')){
 $path=Join-Path $root $dir
 if(Test-Path -LiteralPath $path){$sourceFiles+=Get-ChildItem -LiteralPath $path -Recurse -File -Force}
}
$relative=@($sourceFiles | ForEach-Object {$_.FullName.Substring($root.Length+1).Replace('\','/')} | Where-Object {
 $_ -notmatch '^project/(?:\.gradle/|build/|verification/|app/build/|app/\.cxx/|\.cxx/)' -and
 $_ -notmatch '^project/verification[^/]*\.log$' -and
 $_ -notin @('project/local.properties','release_packaging.log') -and $_ -notmatch '\.apk$'
} | Sort-Object -Unique)
foreach($required in @('MODIFICATIONS.md','NOTICE-UFG.md','THIRD_PARTY_ASSETS.md','project/app/src/main/assets/licenses/modified_files.json','project/tests/verify_v19.ps1','evidence/v19/VALIDATION.md','deps/swappy-2.1.3/LICENSE','deps/swappy-2.1.3/games-frame-pacing-2.1.3.aar','deps/swappy-2.1.3/prefab/modules/swappy_static/libs/android.arm64-v8a/libswappy_static.a','deps/swappy-2.1.3/prefab/modules/swappy_static/libs/android.armeabi-v7a/libswappy_static.a')){
 if($relative -notcontains $required){throw "Missing release input: $required"}
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
Add-Type -Path (Join-Path $root 'project/tests/UFGArchivePackager.cs') -ReferencedAssemblies @('System.dll','System.Core.dll','System.IO.Compression.dll','System.IO.Compression.FileSystem.dll')
[UFGArchivePackager]::Pack($OriginalZip,$root,$output,'UFG_Fotball_2026_Mobile_v7/','UFG_Fotball_2026_v19_Mobile_Overhaul/',$relative)

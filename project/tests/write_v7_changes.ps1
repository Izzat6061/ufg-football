param([Parameter(Mandatory=$true)][string]$OriginalZip)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip=[IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $OriginalZip).Path)
$old=@{};$prefix='UFG_Fotball_2026_Mobile_v6/'
foreach($entry in $zip.Entries){if($entry.FullName.StartsWith($prefix)){$old[$entry.FullName.Substring($prefix.Length)]=$entry}}
$files=@(Get-ChildItem -LiteralPath $root -File | Where-Object Name -ne 'CHANGED_FILES.md')
foreach($dir in @('project','upstream')){$files+=Get-ChildItem -LiteralPath (Join-Path $root $dir) -File -Recurse}
$changes=@();$lines=@('# UFG v7 — o''zgartirilgan fayllar','','Solishtirish manbasi: foydalanuvchi yuborgan asl v6 ZIP. Build keshi, APK va tarixiy hujjatlar ro''yxatga kiritilmagan.','','| Holat | Fayl |','|---|---|')
try{
 foreach($file in $files){
  $p=$file.FullName.Substring($root.Length+1).Replace('\','/')
  if($p -match '^project/(\.gradle/|build/|verification/|app/build/|app/\.cxx/|\.cxx/)' -or $p -eq 'project/local.properties' -or $p -match '\.apk$'){continue}
  $current=(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant();$status='Yangi'
  if($old.ContainsKey($p)){
    $stream=$old[$p].Open();$sha=[Security.Cryptography.SHA256]::Create()
    try{$before=[BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','').ToLowerInvariant()}finally{$sha.Dispose();$stream.Dispose()}
    if($before -eq $current){continue};$status='Tahrirlangan'
  }
  $changes+=@{file=$p;status=$status;sha256=$current};$lines+='| '+$status+' | `'+$p+'` |'
 }
}finally{$zip.Dispose()}
$lines+=@('',"Jami: $($changes.Count) kod, tekshiruv va hujjat fayli.",'','`previews/` — ishlab turgan UI rendereridan olingan ko''rinishlar. `evidence/` — joriy build va telefon tekshiruvi. `history/previous-delivery/` — oldingi versiyadan kelgan tarixiy dalillar; ular v7 testi hisoblanmaydi. `deps/` final ZIP ichida to''liq saqlangan. APK ZIPga kiritilmagan.','')
[IO.File]::WriteAllLines((Join-Path $root 'CHANGED_FILES.md'),$lines,[Text.UTF8Encoding]::new($false))
$changes | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $root 'evidence/changed_files.json') -Encoding utf8
Write-Output "PASS: $($changes.Count) changed/new files compared against original v6 ZIP."

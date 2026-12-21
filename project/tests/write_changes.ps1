param([Parameter(Mandatory=$true)][string]$OriginalRoot)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$files=@(Get-ChildItem -LiteralPath $root -File -Force | Where-Object {$_.Name -ne 'CHANGED_FILES.md'})
foreach($directory in @('project','upstream','branding')){if(Test-Path -LiteralPath (Join-Path $root $directory)){$files+=Get-ChildItem -LiteralPath (Join-Path $root $directory) -File -Recurse -Force}}
$changes=@();$lines=@('# UFG v4 - o''zgartirilgan kod va konfiguratsiya fayllari','','Asl v3 manba bilan SHA256 orqali solishtirilgan. Build keshi, APK, preview va tekshiruv natijalari bu kod ro''yxatiga kiritilmagan.','','| Holat | Fayl |','|---|---|')
foreach($file in ($files | Sort-Object FullName)){
    $relative=$file.FullName.Substring($root.TrimEnd('\').Length+1).Replace('\','/')
    if($relative -match '^project/(?:\.gradle/|build/|verification/|app/build/|app/\.cxx/|\.cxx/)' -or $relative -match '^project/verification[^/]*\.log$' -or $relative -eq 'project/local.properties' -or $relative -eq 'release_packaging.log'){continue}
    $old=Join-Path $OriginalRoot $relative
    $hash=(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
    $status='Yangi'
    if(Test-Path -LiteralPath $old){if((Get-FileHash -LiteralPath $old -Algorithm SHA256).Hash.ToLowerInvariant() -eq $hash){continue};$status='Tahrirlangan'}
    $changes+=@{file=$relative;status=$status;sha256=$hash}
    $lines+='| '+$status+' | `'+$relative+'` |'
}
$lines+=@('',('Jami: '+$changes.Count+' fayl.'),'','`previews` yangilangan Canvas ko''rinishlari, `branding` yangi ikonka va promptni, `evidence` joriy tekshiruv dalillarini saqlaydi. APK ZIPdan alohida taqdim etiladi. Asl hujjatlar, eski patchlar va telefon rasmlari `history/v3` ga ko''chirilgan. `deps` mazmuni o''zgarmagan va ZIP ichida to''liq saqlangan.','')
[IO.File]::WriteAllLines((Join-Path $root 'CHANGED_FILES.md'),$lines,[Text.UTF8Encoding]::new($false))
$changes | ConvertTo-Json -Depth 3 | Set-Content -LiteralPath (Join-Path $root 'evidence\changed_files.json') -Encoding UTF8
Write-Output "PASS: $($changes.Count) changed/new source and documentation files listed."

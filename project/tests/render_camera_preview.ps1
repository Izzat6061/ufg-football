# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
param([string]$Browser='C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe')
$ErrorActionPreference='Stop'
node (Join-Path $PSScriptRoot 'render_goal_preview.js') --camera
if($LASTEXITCODE){throw 'Goal preview preparation failed'}
$previewDir=Join-Path (Split-Path $PSScriptRoot -Parent) 'verification/camera_preview_v20_8'
$url=[Uri]::new((Join-Path $previewDir 'preview.html')).AbsoluteUri
$process=Start-Process -FilePath $Browser -WindowStyle Hidden -PassThru -Wait -ArgumentList @('--headless=new','--no-first-run','--disable-background-networking','--use-angle=swiftshader','--enable-unsafe-swiftshader','--virtual-time-budget=15000',('--user-data-dir="'+(Join-Path $previewDir 'profile')+'"'),'--dump-dom',('"'+$url+'"')) -RedirectStandardOutput (Join-Path $previewDir 'result.html') -RedirectStandardError (Join-Path $previewDir 'browser.log')
$result=Get-Content -Raw (Join-Path $previewDir 'result.html')
$report=[Net.WebUtility]::HtmlDecode([regex]::Match($result,'<pre id="result">([\s\S]*?)</pre>').Groups[1].Value)
$report | Set-Content (Join-Path $previewDir 'RESULT.txt') -Encoding utf8
$picture=[regex]::Match($result,'<img id="preview" src="data:image/png;base64,([^"]+)"')
if(!$report.StartsWith('PASS')||!$picture.Success){throw "Goal preview failed: $report"}
[IO.File]::WriteAllBytes((Join-Path $previewDir 'camera_comparison.png'),[Convert]::FromBase64String($picture.Groups[1].Value))
Write-Output $report

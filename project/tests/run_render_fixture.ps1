# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-18.
param([Parameter(Mandatory=$true)][string]$Directory)
$ErrorActionPreference='Stop'
$folder=(Resolve-Path -LiteralPath $Directory).Path
$page=[Uri]::new((Join-Path $folder 'preview.html')).AbsoluteUri
$profile=Join-Path $folder 'profile'
Start-Process -FilePath 'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe' -WindowStyle Hidden -Wait -ArgumentList @('--headless=new','--no-first-run','--disable-extensions','--disable-background-networking','--enable-webgl','--use-angle=swiftshader','--enable-unsafe-swiftshader','--virtual-time-budget=15000',('--user-data-dir="'+$profile+'"'),'--dump-dom',('"'+$page+'"')) -RedirectStandardOutput (Join-Path $folder 'result.html') -RedirectStandardError (Join-Path $folder 'browser.log')
$result=Get-Content -Raw -LiteralPath (Join-Path $folder 'result.html')
$report=[Net.WebUtility]::HtmlDecode([regex]::Match($result,'<pre id="result">([\s\S]*?)</pre>').Groups[1].Value)
$report | Set-Content -LiteralPath (Join-Path $folder 'RESULT.txt')
$picture=[regex]::Match($result,'<img id="preview" src="data:image/png;base64,([^"]+)"')
if($picture.Success){[IO.File]::WriteAllBytes((Join-Path $folder 'comparison.png'),[Convert]::FromBase64String($picture.Groups[1].Value))}
$report
if(-not $report.StartsWith('PASS')){throw 'Render fixture failed'}

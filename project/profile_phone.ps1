param([string]$Package='com.gameplayfootball.game',[string]$Sdk=$env:ANDROID_HOME)
$ErrorActionPreference='Stop'
if(!$Sdk){$Sdk=Join-Path $env:LOCALAPPDATA 'Android\Sdk'}
$adb=Join-Path $Sdk 'platform-tools\adb.exe'
$out=Join-Path $PSScriptRoot ('verification\phone-profile-'+(Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Force -Path $out | Out-Null
$devices=& $adb devices
if(!($devices -match '\sdevice$')){throw 'No authorized phone connected. Start a match on the phone, then retry.'}
$memory=& $adb shell dumpsys meminfo $Package
$memory | Set-Content -LiteralPath (Join-Path $out 'memory.txt') -Encoding UTF8
$layers=& $adb shell dumpsys SurfaceFlinger --list
$layers | Set-Content -LiteralPath (Join-Path $out 'layers.txt') -Encoding UTF8
$layer=$layers | Where-Object {$_ -match [regex]::Escape($Package) -and $_ -match 'SurfaceView' -and $_ -match 'BLAST'} | Select-Object -First 1
if(!$layer){$layer=$layers | Where-Object {$_ -match [regex]::Escape($Package) -and $_ -match '^SurfaceView'} | Select-Object -First 1}
if(!$layer){throw 'Game SurfaceView not found. Open an actual match before profiling.'}
$quotedLayer="'"+$layer.Replace("'","'\''")+"'"
$timing=& $adb shell dumpsys SurfaceFlinger --latency $quotedLayer
$timing | Set-Content -LiteralPath (Join-Path $out 'frame_timestamps.txt') -Encoding UTF8
$present=@()
foreach($line in $timing){
    if($line -match '^\s*\d+\s+(\d+)\s+\d+\s*$'){
        $stamp=[double]$matches[1]
        if($stamp -gt 0 -and $stamp -lt 9e18){$present+=$stamp}
    }
}
$present=@($present | Sort-Object -Unique)
if($present.Count -lt 3){throw 'The device did not expose enough frame timestamps. Raw evidence was saved; no FPS result is claimed.'}
$intervals=@();for($i=1;$i -lt $present.Count;$i++){$intervals+=($present[$i]-$present[$i-1])/1e6}
$sorted=@($intervals | Sort-Object)
$summary=@{package=$Package;frames=$present.Count;fps=1e9*($present.Count-1)/($present[-1]-$present[0]);p95FrameMs=$sorted[[Math]::Min($sorted.Count-1,[Math]::Floor($sorted.Count*.95))];over50ms=@($intervals | Where-Object {$_ -gt 50}).Count;source='SurfaceFlinger actual presentation timestamps'}
$summary | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $out 'summary.json') -Encoding UTF8
$summary | ConvertTo-Json
Write-Output "Raw frame and memory evidence: $out"

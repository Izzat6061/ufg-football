# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([string]$Sdk=$env:ANDROID_HOME,[switch]$UseCheckedNative)
$ErrorActionPreference='Stop'
if(!$Sdk){$Sdk=Join-Path $env:LOCALAPPDATA 'Android\Sdk'}
$cmake=Join-Path $Sdk 'cmake\3.22.1\bin\cmake.exe'
# Rebuild first: a stale verification library must never be packaged as current code.
foreach($abi in @('arm64-v8a','armeabi-v7a')){
    $build=Join-Path $PSScriptRoot "verification\20_17\$abi"
    if(!(Test-Path -LiteralPath (Join-Path $build 'build.ninja'))){throw "Run verify_mobile.ps1 -Abi $abi first."}
    if($UseCheckedNative){
        $proof=Get-Content -Raw -Encoding utf8 -LiteralPath (Join-Path $build 'checked_build.json') | ConvertFrom-Json
        $version=[regex]::Match((Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot 'app/build.gradle')),"versionName '([^']+)'").Groups[1].Value
        if($proof.version -ne $version -or !$proof.source_frozen_during_final_compile -or !$proof.all_changed_header_owners_recompiled){throw "Unverified native proof: $abi"}
        $sourceRoot=Split-Path $PSScriptRoot -Parent
        foreach($entry in $proof.current_source_hashes.PSObject.Properties){
            if((Get-FileHash -LiteralPath (Join-Path $sourceRoot $entry.Name)).Hash.ToLowerInvariant() -ne $entry.Value){throw "Native source changed after audited compile: $($entry.Name)"}
        }
        if((Get-FileHash -LiteralPath (Join-Path $build 'libmain.so')).Hash.ToLowerInvariant() -ne $proof.libmain_sha256 -or
           (Get-FileHash -LiteralPath (Join-Path $build 'deps_sdl2/libSDL2.so')).Hash.ToLowerInvariant() -ne $proof.libSDL2_sha256){throw "Native binary changed after audited compile: $abi"}
        Write-Output "PASS current source/binary/dependency-owner proof: $abi"
    }else{
        & $cmake --build $build --target main SDL2 -j 4
        if($LASTEXITCODE){throw "Native build failed: $abi"}
    }
    $destination=Join-Path $PSScriptRoot "verification\package\jniLibs\$abi"
    New-Item -ItemType Directory -Force -Path $destination | Out-Null
    Copy-Item -LiteralPath (Join-Path $build 'libmain.so') -Destination $destination
    Copy-Item -LiteralPath (Join-Path $build 'deps_sdl2\libSDL2.so') -Destination $destination
}
$previousSdk=$env:ANDROID_HOME
try {
    $env:ANDROID_HOME=$Sdk
    $wrapper=Join-Path $PSScriptRoot 'gradlew.bat'
    $stdout=Join-Path $PSScriptRoot 'verification\apk_build.log'
    $stderr=Join-Path $PSScriptRoot 'verification\apk_build_stderr.log'
    $commandLine='""'+$wrapper+'" -PufgPrebuiltNative=true :app:assembleDebug --console=plain"'
    $process=Start-Process -FilePath $env:ComSpec -WindowStyle Hidden -WorkingDirectory $PSScriptRoot -ArgumentList @('/d','/s','/c',$commandLine) -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
    # Wait for the wrapper itself, not a newly spawned persistent Gradle daemon.
    $process.WaitForExit()
    if($process.ExitCode){throw "APK build failed ($($process.ExitCode)); see verification/apk_build.log."}
    $apk=Join-Path $PSScriptRoot 'app\build\outputs\apk\debug\app-debug.apk'
    if(!(Test-Path -LiteralPath $apk)){throw 'Gradle returned success without an APK.'}
    Write-Output "PASS: $apk"
} finally { $env:ANDROID_HOME=$previousSdk }

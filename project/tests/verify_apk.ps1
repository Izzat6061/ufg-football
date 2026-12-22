# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([string]$Sdk=$env:ANDROID_HOME,[string]$Apk=(Join-Path (Split-Path $PSScriptRoot -Parent) 'app\build\outputs\apk\debug\app-debug.apk'))
$ErrorActionPreference='Stop'
if(!$Sdk){$Sdk=Join-Path $env:LOCALAPPDATA 'Android\Sdk'}
$tools=Join-Path $Sdk 'build-tools\34.0.0'
& (Join-Path $tools 'apksigner.bat') verify --verbose $Apk
if($LASTEXITCODE){throw 'APK signature invalid'}
& (Join-Path $tools 'zipalign.exe') -c -v 4 $Apk | Select-Object -Last 1
if($LASTEXITCODE){throw 'APK alignment invalid'}
$badging=& (Join-Path $tools 'aapt.exe') dump badging $Apk
if($LASTEXITCODE){throw 'APK metadata invalid'}
$badging | Where-Object {$_ -match '^(package:|sdkVersion:|targetSdkVersion:|native-code:|uses-feature:|application-label:)'} | Write-Output
if(!($badging -match "package: name='com.gameplayfootball.game' ")){throw 'Production APK required, not the isolated phone-test application'}
if(!($badging -match "versionName='2026.20.17'") -or !($badging -match "versionCode='40'") -or !($badging -match "native-code:.*'arm64-v8a'.*'armeabi-v7a'")){throw 'Expected repaired version and both ARM ABIs missing'}
foreach($permission in @('android.permission.INTERNET','android.permission.ACCESS_NETWORK_STATE')){if(!($badging -match [regex]::Escape($permission))){throw "Room permission missing: $permission"}}
Add-Type -AssemblyName System.IO.Compression.FileSystem
Add-Type -AssemblyName System.Drawing
$zip=[IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $Apk).Path)
try {
    foreach($abi in @('arm64-v8a','armeabi-v7a')){foreach($lib in @('libmain.so','libSDL2.so')){
        $entry=$zip.GetEntry("lib/$abi/$lib")
        if(!$entry -or $entry.Length -lt 100000){throw "Native library missing: $abi/$lib"}
        $stream=$entry.Open();$sha=[Security.Cryptography.SHA256]::Create()
        try{$binaryHash=[BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','')}finally{$stream.Dispose();$sha.Dispose()}
        $nativeBuild=Join-Path (Split-Path $PSScriptRoot -Parent) "verification/20_17/$abi"
        $currentLibrary=if($lib -eq 'libmain.so'){Join-Path $nativeBuild $lib}else{Join-Path $nativeBuild "deps_sdl2/$lib"}
        $projectRoot=Split-Path $PSScriptRoot -Parent
        $currentHash=(Get-FileHash -LiteralPath $currentLibrary).Hash
        $prebuilt=Join-Path $projectRoot "verification/package/jniLibs/$abi/$lib"
        $merged=Join-Path $projectRoot "app/build/intermediates/merged_native_libs/debug/mergeDebugNativeLibs/out/lib/$abi/$lib"
        foreach($path in @($prebuilt,$merged)){
            if((Get-FileHash -LiteralPath $path).Hash -ne $currentHash){throw "Stale native build input: $path"}
        }
        # Gradle strips debug symbols before packaging. Reproduce that operation
        # from the current CMake output rather than comparing stripped/raw files.
        $strip=Join-Path $Sdk 'ndk/23.1.7779620/toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-strip.exe'
        $proof=Join-Path $nativeBuild ('verify-stripped-'+[Guid]::NewGuid().ToString('N')+'.so')
        try {
            & $strip --strip-unneeded -o $proof $currentLibrary
            if($LASTEXITCODE){throw "Native strip verification failed: $abi/$lib"}
            $stripped=Join-Path $projectRoot "app/build/intermediates/stripped_native_libs/debug/stripDebugDebugSymbols/out/lib/$abi/$lib"
            $proofHash=(Get-FileHash -LiteralPath $proof).Hash
            if($binaryHash -ne $proofHash -or (Get-FileHash -LiteralPath $stripped).Hash -ne $proofHash){throw "Packaged native library is stale: $abi/$lib"}
        } finally {if(Test-Path -LiteralPath $proof){Remove-Item -LiteralPath $proof}}
    }}
    $root=Split-Path $PSScriptRoot -Parent
    foreach($name in @('01_Hot_for_a_Min.ogg','02_INJI_The_One.ogg')){
        $music=$zip.GetEntry('assets/media/music/'+$name)
        if(!$music -or $music.CompressedLength -ne $music.Length){throw 'Menu OGG must be stored for streaming AssetFileDescriptor'}
    }
    $checks=@('football.config','locale/uz.ini','locale/ru.ini','media/fonts/ubuntu/Ubuntu-B.ttf','media/fonts/ubuntu/LICENCE.txt','asset_list.txt','ufg_splash.png','ufg_ronaldo.png','ufg_menu_player.png','ufg_electric.mp3')
    $checks+=(Get-ChildItem -LiteralPath (Join-Path $root 'app\src\main\assets\media\shaders') -File | ForEach-Object {'media/shaders/'+$_.Name})
    $checks+=@('media/textures/stadium/crowd01.png','media/objects/crowd/fan_amir.ase','media/objects/crowd/crowd_vat_amir.png','media/objects/crowd/crowd_donor_amir.png','media/objects/stadiums/test/mobile_stadium.ase')
    $checks+=@('media/donor/players.tsv','media/donor/catalog.json')
    $checks+=@('media/donor/clubs.tsv','media/donor/club_players.tsv','media/donor/clubs.json')
    $checks+=@('media/menu/selection_dot.png','media/menu/press_helper.png')
    $checks+=@('media/textures/pitch/seamlessgrass08.png')
    foreach($folder in @('licenses','databases/default/images_teams/ufg15','media/sounds','media/music','media/reveal')){
      $checks+=(Get-ChildItem -LiteralPath (Join-Path $root ('app/src/main/assets/'+$folder)) -File | ForEach-Object {$folder+'/'+$_.Name})
    }
    $checks+=(Get-ChildItem -LiteralPath (Join-Path $root 'app\src\main\assets\media\objects\players\donor') -File | ForEach-Object {'media/objects/players/donor/'+$_.Name})
    $checks+=(Get-ChildItem -LiteralPath (Join-Path $root 'app\src\main\assets\media\avatars') -File | ForEach-Object {'media/avatars/'+$_.Name})
    foreach($path in $checks){
        $entry=$zip.GetEntry('assets/'+$path)
        if(!$entry){throw "Packaged asset missing: $path"}
        $stream=$entry.Open();$sha=[Security.Cryptography.SHA256]::Create()
        try{$hash=[BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','')}finally{$stream.Dispose();$sha.Dispose()}
        $expected=(Get-FileHash -LiteralPath (Join-Path $root ('app\src\main\assets\'+$path)) -Algorithm SHA256).Hash
        if($hash -ne $expected){throw "APK asset stale: $path"}
    }
    $iconEntry=@($zip.Entries | Where-Object {$_.FullName -match '^res/drawable-nodpi[^/]*/ufg_icon_art\.png$'})
    if($iconEntry.Count -ne 1){throw 'APK launcher artwork missing'}
    $stream=$iconEntry[0].Open();$memory=[IO.MemoryStream]::new()
    try{
        $stream.CopyTo($memory);$memory.Position=0
        $actual=[Drawing.Bitmap]::new($memory)
        $expected=[Drawing.Bitmap]::new((Join-Path $root 'app\src\main\res\drawable-nodpi\ufg_icon_art.png'))
        try{
            if($actual.Width -ne $expected.Width -or $actual.Height -ne $expected.Height){throw 'Packaged icon resolution differs'}
            # aapt may recompress PNG; compare decoded pixels instead of file bytes.
            for($y=0;$y -lt $actual.Height;$y+=31){for($x=0;$x -lt $actual.Width;$x+=31){
                if($actual.GetPixel($x,$y).ToArgb() -ne $expected.GetPixel($x,$y).ToArgb()){throw 'APK contains a stale/changed icon'}
            }}
        }finally{$actual.Dispose();$expected.Dispose()}
    }finally{$memory.Dispose();$stream.Dispose()}
    if(!($zip.Entries.FullName -match '^res/mipmap-anydpi-v26/ic_launcher\.xml$')){throw 'Adaptive launcher definition missing from APK'}
}finally{$zip.Dispose()}
Write-Output 'PASS: signed APK, alignment, version, ARM64/ARM32, current shader/locale/asset-list hashes and actual new launcher pixels/adaptive resource.'
Write-Output ('SHA256 '+(Get-FileHash -LiteralPath $Apk -Algorithm SHA256).Hash)

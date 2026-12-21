param([string]$Sdk=$env:ANDROID_HOME)
$ErrorActionPreference='Stop'
if(!$Sdk){$Sdk=Join-Path $env:LOCALAPPDATA 'Android\Sdk'}
$cmake=Join-Path $Sdk 'cmake\3.22.1\bin\cmake.exe'
$ninja=Join-Path $Sdk 'cmake\3.22.1\bin\ninja.exe'
$toolchain=Join-Path $Sdk 'ndk\23.1.7779620\build\cmake\android.toolchain.cmake'
foreach($file in @($cmake,$ninja,$toolchain)){if(!(Test-Path -LiteralPath $file)){throw "Required Android SDK component missing: $file"}}
if(!$env:JAVA_HOME -or !(Test-Path -LiteralPath (Join-Path $env:JAVA_HOME 'bin\java.exe'))){throw 'Set JAVA_HOME to an installed JDK 17 directory.'}
Push-Location $PSScriptRoot
try {
    foreach($abi in @('arm64-v8a','armeabi-v7a')){
        $build=Join-Path $PSScriptRoot "project/verification/20_17/$abi"
        & $cmake -S (Join-Path $PSScriptRoot 'project/jni') -B $build -G Ninja "-DCMAKE_MAKE_PROGRAM=$ninja" "-DCMAKE_TOOLCHAIN_FILE=$toolchain" "-DANDROID_ABI=$abi" -DANDROID_PLATFORM=android-24 -DANDROID_STL=c++_static -DCMAKE_BUILD_TYPE=RelWithDebInfo
        if($LASTEXITCODE){throw "CMake configure failed: $abi"}
    }
    & (Join-Path $PSScriptRoot 'project/build_verified_apk.ps1') -Sdk $Sdk
} finally {Pop-Location}

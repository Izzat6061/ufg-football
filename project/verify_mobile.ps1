# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param([string]$Sdk = $env:ANDROID_HOME, [string]$Abi = 'arm64-v8a', [switch]$SkipNative, [switch]$Shaders)
$ErrorActionPreference = 'Stop'
function Invoke-Checked([string]$Executable,[string[]]$NativeArgs) {
    $ErrorActionPreference = 'Continue' # javac writes informational notes to stderr with exit code 0.
    & $Executable @NativeArgs 2>&1 | ForEach-Object { Write-Host $_.ToString() }
    $nativeExit = $LASTEXITCODE
    if ($nativeExit) { throw "$Executable failed with exit code $nativeExit" }
}
Invoke-Checked 'node' @("$PSScriptRoot\tests\verify_repair_scope.js")
Invoke-Checked 'node' @("$PSScriptRoot\tests\verify_vector_scope.js")
Invoke-Checked 'node' @("$PSScriptRoot\tests\verify_camera_perf_scope.js")
Invoke-Checked 'node' @("$PSScriptRoot\tests\verify_dribble_press_scope.js")
if (!$Sdk) { $Sdk = Join-Path $env:LOCALAPPDATA 'Android\Sdk' }
$cmake = Join-Path $Sdk 'cmake\3.22.1\bin\cmake.exe'
$ninja = Join-Path $Sdk 'cmake\3.22.1\bin\ninja.exe'
$toolchain = Join-Path $Sdk 'ndk\23.1.7779620\build\cmake\android.toolchain.cmake'
$build = Join-Path $PSScriptRoot "verification\$Abi"
if (!$SkipNative) {
    Invoke-Checked $cmake @('-S',"$PSScriptRoot\jni",'-B',$build,'-G','Ninja',"-DCMAKE_MAKE_PROGRAM=$ninja","-DCMAKE_TOOLCHAIN_FILE=$toolchain","-DANDROID_ABI=$Abi",'-DANDROID_PLATFORM=android-24','-DANDROID_STL=c++_static','-DCMAKE_BUILD_TYPE=RelWithDebInfo')
    Invoke-Checked $cmake @('--build',$build,'--target','main','SDL2','-j','4')
}
$classes = Join-Path $PSScriptRoot 'verification\java'
New-Item -ItemType Directory -Force $classes | Out-Null
$sources = (Get-ChildItem "$PSScriptRoot\app\src\main\java" -Filter '*.java' -Recurse).FullName
Invoke-Checked 'javac' (@('-encoding','UTF-8','-source','8','-target','8','-Xlint:-options','-cp',"$Sdk\platforms\android-34\android.jar",'-d',$classes) + $sources)
Invoke-Checked 'javac' @('-encoding','UTF-8','-cp',$classes,'-d',$classes,"$PSScriptRoot\tests\UFGGestureStateTest.java","$PSScriptRoot\tests\UFGTouchStateTest.java","$PSScriptRoot\tests\UFGMobilePreview.java","$PSScriptRoot\tests\UFGLeagueUiTest.java","$PSScriptRoot\tests\UFGRenderBudgetTest.java","$PSScriptRoot\tests\UFGTrailerUiTest.java")
Invoke-Checked 'javac' @('-encoding','UTF-8','-cp',$classes,'-d',$classes,"$PSScriptRoot\tests\UFGIntroStateTest.java")
Invoke-Checked 'java' @('-cp',$classes,'org.libsdl.app.UFGIntroStateTest')
Invoke-Checked 'java' @('-cp',$classes,'org.libsdl.app.UFGGestureStateTest')
Invoke-Checked 'java' @('-cp',$classes,'org.libsdl.app.UFGTouchStateTest')
Invoke-Checked 'java' @('-cp',$classes,'org.libsdl.app.UFGLeagueUiTest')
Invoke-Checked 'java' @('-cp',$classes,'org.libsdl.app.UFGRenderBudgetTest')
Invoke-Checked 'java' @('-Djava.awt.headless=true','-cp',$classes,'org.libsdl.app.UFGMobilePreview',"$PSScriptRoot\verification\previews","$PSScriptRoot\app\src\main\assets")
Invoke-Checked 'java' @('-Djava.awt.headless=true','-cp',$classes,'org.libsdl.app.UFGTrailerUiTest',"$PSScriptRoot\app\src\main\assets","$PSScriptRoot\verification\trailer")
Invoke-Checked 'javac' @('-encoding','UTF-8','-cp',$classes,'-d',$classes,"$PSScriptRoot\tests\UFGDonorUiTest.java","$PSScriptRoot\tests\UFGMarket2026UiTest.java")
Invoke-Checked 'java' @('-Djava.awt.headless=true','-cp',$classes,'org.libsdl.app.UFGDonorUiTest',"$PSScriptRoot\app\src\main\assets","$PSScriptRoot\verification\previews")
Invoke-Checked 'javac' @('-encoding','UTF-8','-cp',$classes,'-d',$classes,"$PSScriptRoot\tests\UFGClassicUiTest.java")
Invoke-Checked 'java' @('-Djava.awt.headless=true','-cp',$classes,'org.libsdl.app.UFGClassicUiTest',"$PSScriptRoot\app\src\main\assets","$PSScriptRoot\verification\previews")
Invoke-Checked 'javac' @('-encoding','UTF-8','-cp',"$classes;$Sdk\platforms\android-34\android.jar",'-d',$classes,"$PSScriptRoot\tests\UFGV12PresentationTest.java")
Invoke-Checked 'java' @('-Djava.awt.headless=true','-cp',"$classes;$Sdk\platforms\android-34\android.jar",'org.libsdl.app.UFGV12PresentationTest',"$PSScriptRoot\app\src\main\assets","$PSScriptRoot\verification\previews")
if ($Shaders) { & "$PSScriptRoot\tests\verify_shaders.ps1" }
Invoke-Checked 'javac' @('-encoding','UTF-8','-cp',$classes,'-d',$classes,"$PSScriptRoot\tests\UFGV13UiTest.java")
Invoke-Checked 'java' @('-Djava.awt.headless=true','-cp',$classes,'org.libsdl.app.UFGV13UiTest',"$PSScriptRoot\app\src\main\assets","$PSScriptRoot\verification\previews")

Invoke-Checked 'javac' @('-encoding','UTF-8','-cp',$classes,'-d',$classes,"$PSScriptRoot\tests\UFGV19UiTest.java","$PSScriptRoot\tests\UFGV20UiTest.java")
foreach($test in @('UFGV19UiTest','UFGV20UiTest')){Invoke-Checked 'java' @('-Djava.awt.headless=true','-cp',$classes,"org.libsdl.app.$test","$PSScriptRoot\app\src\main\assets","$PSScriptRoot\verification\previews\$test")}
Write-Host 'PASS: compilation, touch gestures, five-level difficulty and production mobile screen layouts.'

Invoke-Checked 'javac' @('-encoding','UTF-8','-cp',$classes,'-d',$classes,"$PSScriptRoot\tests\UFGFrameRefreshTest.java")
Invoke-Checked 'java' @('-cp',$classes,'org.libsdl.app.UFGFrameRefreshTest')
Invoke-Checked 'javac' @('-encoding','UTF-8','-cp',$classes,'-d',$classes,"$PSScriptRoot\tests\UFGRecoveryGestureTest.java")
Invoke-Checked 'java' @('-cp',$classes,'org.libsdl.app.UFGRecoveryGestureTest')
Invoke-Checked 'javac' @('-encoding','UTF-8','-cp',$classes,'-d',$classes,"$PSScriptRoot\tests\UFGStickRecoveryTest.java")
Invoke-Checked 'java' @('-cp',$classes,'org.libsdl.app.UFGStickRecoveryTest')
Invoke-Checked 'javac' @('-encoding','UTF-8','-cp',$classes,'-d',$classes,"$PSScriptRoot\tests\UFGKitDresserTest.java")
Invoke-Checked 'java' @('-cp',$classes,'org.libsdl.app.UFGKitDresserTest',"$PSScriptRoot\app\src\main\assets","$PSScriptRoot\verification\previews\kit_dresser")
Invoke-Checked 'javac' @('-encoding','UTF-8','-cp',$classes,'-d',$classes,"$PSScriptRoot\tests\UFGGoalPresentationTest.java")
Invoke-Checked 'java' @('-Djava.awt.headless=true','-cp',$classes,'org.libsdl.app.UFGGoalPresentationTest',"$PSScriptRoot\app\src\main\assets","$PSScriptRoot\verification\previews\goal_v20_6")

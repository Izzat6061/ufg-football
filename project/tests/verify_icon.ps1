$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$root=Split-Path $PSScriptRoot -Parent
$imagePath=Join-Path $root 'app\src\main\res\drawable-nodpi\ufg_icon_art.png'
$bitmap=[Drawing.Bitmap]::new($imagePath)
try {
    if($bitmap.Width -ne $bitmap.Height -or $bitmap.Width -lt 1024){throw 'Master icon resolution invalid'}
    foreach($point in @(@(0,0),@(($bitmap.Width-1),0),@(0,($bitmap.Height-1)),@(($bitmap.Width-1),($bitmap.Height-1)))){
        $color=$bitmap.GetPixel($point[0],$point[1])
        if($color.A -ne 255 -or ($color.R -gt 240 -and $color.G -gt 240 -and $color.B -gt 240)){throw 'White/transparent external icon corner remains'}
    }
}finally{$bitmap.Dispose()}
foreach($density in @(@('mdpi',48),@('hdpi',72),@('xhdpi',96),@('xxhdpi',144),@('xxxhdpi',192))){
    $bitmap=[Drawing.Bitmap]::new((Join-Path $root ("app\src\main\res\mipmap-"+$density[0]+'\ic_launcher.png')))
    try{if($bitmap.Width -ne $density[1] -or $bitmap.Height -ne $density[1]){throw 'Icon density resolution invalid'}}finally{$bitmap.Dispose()}
}
$foreground=[xml][IO.File]::ReadAllText((Join-Path $root 'app\src\main\res\drawable\ufg_icon_foreground.xml'))
if($foreground.inset.GetAttribute('inset','http://schemas.android.com/apk/res/android') -ne '16.667%'){throw 'Full artwork adaptive viewport mapping missing'}
$manifest=[IO.File]::ReadAllText((Join-Path $root 'app\src\main\AndroidManifest.xml'))
if(!$manifest.Contains('android:icon="@mipmap/ic_launcher"') -or !$manifest.Contains('android:roundIcon="@mipmap/ic_launcher"')){throw 'App does not use new icon'}
Write-Output 'PASS: opaque square master, no white outer corners, five legacy densities, adaptive viewport and actual manifest references.'

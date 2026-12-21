param([Parameter(Mandatory=$true)][string]$Image)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$root=Split-Path $PSScriptRoot -Parent
$source=[Drawing.Image]::FromFile((Resolve-Path -LiteralPath $Image).Path)
try {
    if($source.Width -ne $source.Height){throw 'Launcher master must be square'}
    $densities=@{mdpi=48;hdpi=72;xhdpi=96;xxhdpi=144;xxxhdpi=192}
    foreach($density in $densities.Keys){
        $size=$densities[$density]
        $bitmap=[Drawing.Bitmap]::new($size,$size,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
        $graphics=[Drawing.Graphics]::FromImage($bitmap)
        try {
            $graphics.Clear([Drawing.Color]::FromArgb(255,9,12,16))
            $graphics.CompositingQuality=[Drawing.Drawing2D.CompositingQuality]::HighQuality
            $graphics.InterpolationMode=[Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
            $graphics.PixelOffsetMode=[Drawing.Drawing2D.PixelOffsetMode]::HighQuality
            $graphics.DrawImage($source,[Drawing.Rectangle]::new(0,0,$size,$size),0,0,$source.Width,$source.Height,[Drawing.GraphicsUnit]::Pixel)
            $path=Join-Path $PSScriptRoot "app\src\main\res\mipmap-$density\ic_launcher.png"
            $bitmap.Save($path,[Drawing.Imaging.ImageFormat]::Png)
        } finally {$graphics.Dispose();$bitmap.Dispose()}
    }
    Copy-Item -LiteralPath (Resolve-Path -LiteralPath $Image).Path -Destination (Join-Path $PSScriptRoot 'app\src\main\res\drawable-nodpi\ufg_icon_art.png') -Force
    # Preview common launcher masks using the final master, without a phone.
    foreach($shape in @('square','circle','rounded')){
        $bitmap=[Drawing.Bitmap]::new(512,512,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
        $graphics=[Drawing.Graphics]::FromImage($bitmap);$clip=[Drawing.Drawing2D.GraphicsPath]::new()
        try {
            $graphics.Clear([Drawing.Color]::Transparent)
            $graphics.SmoothingMode=[Drawing.Drawing2D.SmoothingMode]::AntiAlias
            if($shape -eq 'circle'){$clip.AddEllipse(0,0,512,512)}
            elseif($shape -eq 'rounded'){
                $clip.AddArc(0,0,160,160,180,90);$clip.AddArc(352,0,160,160,270,90)
                $clip.AddArc(352,352,160,160,0,90);$clip.AddArc(0,352,160,160,90,90);$clip.CloseFigure()
            }else{$clip.AddRectangle([Drawing.Rectangle]::new(0,0,512,512))}
            $graphics.SetClip($clip)
            $graphics.InterpolationMode=[Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
            $graphics.DrawImage($source,[Drawing.Rectangle]::new(0,0,512,512))
            $bitmap.Save((Join-Path $root "previews\icon-$shape.png"),[Drawing.Imaging.ImageFormat]::Png)
        }finally{$clip.Dispose();$graphics.Dispose();$bitmap.Dispose()}
    }
}finally{$source.Dispose()}
Write-Output 'PASS: five launcher densities, full-bleed adaptive artwork and three desktop mask previews.'

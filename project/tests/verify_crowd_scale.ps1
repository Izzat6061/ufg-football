# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$image=Join-Path (Split-Path $PSScriptRoot -Parent) 'app/src/main/assets/media/textures/stadium/crowd01.png'
$bitmap=[Drawing.Bitmap]::new($image)
try {
    if($bitmap.Width -ne 4096 -or $bitmap.Height -ne 1024){throw 'Unexpected crowd atlas layout'}
    foreach($action in @(0,2,3)) {
        $heights=@()
        foreach($frame in 0..7) {
            $low=256;$high=-1
            for($y=0;$y -lt 256;$y++) { for($x=0;$x -lt 512;$x+=8) {
                if($bitmap.GetPixel($frame*512+$x,$action*256+$y).A -gt 40){$low=[Math]::Min($low,$y);$high=[Math]::Max($high,$y)}
            }}
            $worldHeight=($high-$low+1)/256.0*2.20
            if($action -eq 0 -and ($worldHeight -lt 1.20 -or $worldHeight -gt 1.50)){throw "Seated crowd scale wrong: $worldHeight"}
            if($action -eq 2 -and ($worldHeight -lt 1.65 -or $worldHeight -gt 2.05)){throw "Standing crowd scale differs from native fan: $worldHeight"}
            if($action -eq 3 -and ($worldHeight -lt 1.70 -or $worldHeight -gt 2.20)){throw "Cheering crowd scale wrong: $worldHeight"}
            $heights+=[Math]::Round($worldHeight,3)
        }
        Write-Output ('PASS crowd action '+$action+' physical heights/m: '+($heights -join ', '))
    }
} finally { $bitmap.Dispose() }

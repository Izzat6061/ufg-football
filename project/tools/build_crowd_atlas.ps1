# UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
param(
    [Parameter(Mandatory=$true)][string]$DonorRoot,
    [Parameter(Mandatory=$true)][string]$OutputPath
)

Add-Type -AssemblyName System.Drawing

$sources = @(
    (Join-Path $DonorRoot 'Assets/Resources/UFGRealisticCrowd/LewisCrowdAtlas.png'),
    (Join-Path $DonorRoot 'Assets/Resources/UFGRealisticCrowd/Variants/Ch41_nonPBR/CrowdAtlas.png'),
    (Join-Path $DonorRoot 'Assets/Resources/UFGRealisticCrowd/Variants/Remy/CrowdAtlas.png')
)

$atlases = @()
try {
    foreach ($source in $sources) {
        if (-not (Test-Path -LiteralPath $source)) { throw "Missing donor crowd atlas: $source" }
        $atlases += [System.Drawing.Bitmap]::FromFile($source)
    }

    # The runtime shader expects the donor layout: 8 frames across, 4 actions down.
    # Each output cell contains a small seated/standing group instead of one oversized
    # person, so the existing stadium row geometry keeps realistic human scale.
    $cellWidth = 512
    $cellHeight = 256
    $output = New-Object System.Drawing.Bitmap ($cellWidth * 8), ($cellHeight * 4), ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    try {
        $graphics = [System.Drawing.Graphics]::FromImage($output)
        try {
            $graphics.Clear([System.Drawing.Color]::Transparent)
            $graphics.CompositingMode = [System.Drawing.Drawing2D.CompositingMode]::SourceOver
            $graphics.CompositingQuality = [System.Drawing.Drawing2D.CompositingQuality]::HighQuality
            $graphics.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
            $graphics.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
            $graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::HighQuality

            for ($action = 0; $action -lt 4; $action++) {
                for ($frame = 0; $frame -lt 8; $frame++) {
                    $baseX = $frame * $cellWidth
                    $baseY = $action * $cellHeight
                    $graphics.SetClip((New-Object System.Drawing.Rectangle $baseX, $baseY, $cellWidth, $cellHeight))
                    for ($variant = 0; $variant -lt $atlases.Count; $variant++) {
                        $sourceFrame = $frame
                        # All donor variants share the same capture: standing
                        # body y=136..488. Strip empty framing, not body pixels.
                        # 352/438 * 2.20m = 1.77m, matching the native VAT mesh.
                        $sourceRect = New-Object System.Drawing.Rectangle ($sourceFrame * 256), ($action * 512 + 62), 256, 438
                        $width = 165
                        $height = 256
                        # 24 isolated portrait columns, same 165x256 pixel
                        # detail as before. Runtime gives EACH seat its own
                        # variant, phase, speed and posture without slicing arms.
                        $x = ($variant * 8 + $frame) * 170 + 2
                        $y = $baseY + $cellHeight - $height
                        $destRect = New-Object System.Drawing.Rectangle $x, $y, $width, $height
                        # Periodic silhouettes: an arm crossing a tile edge must
                        # continue on the other side, rather than be chopped off.
                        $graphics.ResetClip()
                        $graphics.DrawImage($atlases[$variant], $destRect, $sourceRect, [System.Drawing.GraphicsUnit]::Pixel)
                    }
                    $graphics.ResetClip()
                }
            }
        }
        finally { $graphics.Dispose() }

        $parent = Split-Path -Parent $OutputPath
        if (-not (Test-Path -LiteralPath $parent)) { New-Item -ItemType Directory -Path $parent | Out-Null }
        $output.Save($OutputPath, [System.Drawing.Imaging.ImageFormat]::Png)
    }
    finally { $output.Dispose() }
}
finally {
    foreach ($atlas in $atlases) { if ($null -ne $atlas) { $atlas.Dispose() } }
}

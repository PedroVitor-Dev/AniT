param([Parameter(Mandatory)][string]$Assets,
      [string]$OutputPath = (Join-Path $PSScriptRoot 'menu.bmp'))
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$canvas = [Drawing.Bitmap]::new(1920, 1080, [Drawing.Imaging.PixelFormat]::Format24bppRgb)
$g = [Drawing.Graphics]::FromImage($canvas)
$g.SmoothingMode = 'AntiAlias'
$g.InterpolationMode = 'HighQualityBicubic'
$g.TextRenderingHint = 'AntiAliasGridFit'

function Color($hex) { [Drawing.ColorTranslator]::FromHtml($hex) }
function Panel($x,$y,$w,$h,$radius,$fill,$outline,$top=$fill) {
    $path = [Drawing.Drawing2D.GraphicsPath]::new()
    $diameter = 2 * $radius
    $path.AddArc($x,$y,$diameter,$diameter,180,90)
    $path.AddArc(($x+$w-$diameter),$y,$diameter,$diameter,270,90)
    $path.AddArc(($x+$w-$diameter),($y+$h-$diameter),$diameter,$diameter,0,90)
    $path.AddArc($x,($y+$h-$diameter),$diameter,$diameter,90,90)
    $path.CloseFigure()
    $brush = [Drawing.Drawing2D.LinearGradientBrush]::new([Drawing.Rectangle]::new($x,$y,$w,$h),(Color $top),(Color $fill),90.0)
    $pen = [Drawing.Pen]::new((Color $outline),2)
    try { $g.FillPath($brush,$path); $g.DrawPath($pen,$path) }
    finally { $brush.Dispose(); $pen.Dispose(); $path.Dispose() }
}
function Label($value,$x,$y,$size,$hex,$style='Regular') {
    $font = [Drawing.Font]::new('Segoe UI',$size,$style,[Drawing.GraphicsUnit]::Pixel)
    $brush = [Drawing.SolidBrush]::new((Color $hex))
    try { $g.DrawString($value,$font,$brush,$x,$y) }
    finally { $font.Dispose(); $brush.Dispose() }
}
function Asset($file,$x,$y,$w,$h) {
    $image = [Drawing.Image]::FromFile((Join-Path $Assets $file))
    try { $g.DrawImage($image,$x,$y,$w,$h) }
    finally { $image.Dispose() }
}

try {
    $bounds = [Drawing.Rectangle]::new(0,0,1920,1080)
    $background = [Drawing.Drawing2D.LinearGradientBrush]::new($bounds,(Color '#020A1A'),(Color '#0A356D'),-26)
    try { $g.FillRectangle($background,$bounds) } finally { $background.Dispose() }

    Panel 76 56 1768 137 26 '#071B38' '#174576'
    Asset 'logo-letter-white.png' 105 35 190 190
    Label 'Início' 330 97 35 '#DCEEFF' 'Bold'

    Label 'Assistir' 76 239 77 '#FFFFFF' 'Bold'
    Label 'Escolha a origem do episódio' 79 342 31 '#B9D4F0'

    $cards = @(
        @{Title='Rede local'; Hint='Episódio do PC'; Icon='⌁'}
        @{Title='Pendrive'; Hint='Vídeos por USB'; Icon='↥'}
        @{Title='Armazenamento'; Hint='Arquivo no PS5'; Icon='▣'}
        @{Title='Demonstração'; Hint='Vídeo incluído'; Icon='▷'}
    )
    for ($i=0; $i -lt $cards.Count; $i++) {
        $x = 76 + 520 * ($i % 2)
        $y = 420 + 222 * [Math]::Floor($i / 2)
        $card = $cards[$i]
        Panel $x $y 484 192 23 '#0B254B' '#336C9F' '#12335F'
        Panel ($x+25) ($y+27) 77 72 15 '#153966' '#347BAD'
        Label $card.Icon ($x+41) ($y+34) 38 '#62D6FF'
        Label $card.Title ($x+122) ($y+49) 35 '#FFFFFF' 'Bold'
        Label $card.Hint ($x+123) ($y+109) 29 '#B9D4F0'
    }

    Panel 1144 239 700 595 35 '#071B38' '#347BAD' '#11386E'
    $haloPath = [Drawing.Drawing2D.GraphicsPath]::new()
    $haloPath.AddEllipse(1190,267,608,533)
    $halo = [Drawing.Drawing2D.PathGradientBrush]::new($haloPath)
    $halo.CenterColor = [Drawing.Color]::FromArgb(160,35,123,191)
    $halo.SurroundColors = @([Drawing.Color]::FromArgb(0,35,123,191))
    try { $g.FillPath($halo,$haloPath) }
    finally { $halo.Dispose(); $haloPath.Dispose() }
    Asset 'player/optimized/ornament-1.png' 1170 608 645 207
    Asset 'baki-pi/normal-sf.png' 1240 279 510 510

    Panel 76 896 1768 112 24 '#071B38' '#24527F'
    Label '↑ ↓ ← →  Navegar' 105 926 31 '#DCEEFF' 'Bold'
    Label 'X  Reproduzir / Pausar' 535 926 31 '#DCEEFF'
    Label '○  Voltar' 955 926 31 '#DCEEFF'
    Label '△  Pular abertura' 1250 926 31 '#DCEEFF'
    $canvas.Save($OutputPath,[Drawing.Imaging.ImageFormat]::Bmp)
} finally { $g.Dispose(); $canvas.Dispose() }

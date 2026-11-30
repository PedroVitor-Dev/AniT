param(
    [Parameter(Mandatory)][string]$Entrada,
    [string]$Saida = (Join-Path (Get-Location) 'episodio.mp4'),
    [string]$FFmpeg = 'ffmpeg'
)
$ErrorActionPreference = 'Stop'
$source = (Resolve-Path -LiteralPath $Entrada).Path
if (Test-Path -LiteralPath $Saida) { throw "O destino já existe: $Saida" }
$destination = [IO.Path]::GetFullPath($Saida)
$temp = Join-Path ([IO.Path]::GetDirectoryName($destination)) ([guid]::NewGuid().ToString() + '.mp4')
try {
    & $FFmpeg -hide_banner -nostdin -n -i $source -map 0:v:0 -an -sn -dn -vf "scale=w='min(960,iw)':h='min(540,ih)':force_original_aspect_ratio=decrease:force_divisible_by=2,setsar=1" -c:v libx264 -profile:v baseline -pix_fmt yuv420p -movflags +faststart $temp
    if ($LASTEXITCODE -ne 0) { throw "O FFmpeg encerrou com código $LASTEXITCODE." }
    [IO.File]::Move($temp, $destination)
} finally {
    if ([IO.File]::Exists($temp)) { [IO.File]::Delete($temp) }
}

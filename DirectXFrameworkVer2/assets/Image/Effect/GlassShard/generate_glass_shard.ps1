param(
    [string]$OutputPath = (Join-Path $PSScriptRoot 'T_GlassShard_Sheet_001.png')
)
# ガラス片のパーティクル用シートを作る。4列×2行の64ピクセルのタイルに、形の違う破片を1つずつ描く。
# 色はパーティクル設定の色で付けるため白で描き、厚みの違いを透明度の濃淡で、割れた縁の光を不透明な線で表す。
Add-Type -AssemblyName System.Drawing

$tileSize = 64
$columns = 4
$rows = 2

# 破片の形。タイルの左上を原点としたピクセル座標で、どの点も縁から6ピクセル以上離す。
# 縮小して描いたときに隣のタイルの色がにじまないよう、余白は透明のままにする。
$shards = @(
    @(@(10, 54), @(30, 8), @(40, 56)),
    @(@(12, 20), @(44, 10), @(54, 40), @(22, 52)),
    @(@(8, 46), @(56, 30), @(24, 14)),
    @(@(27, 6), @(37, 9), @(35, 58), @(26, 55)),
    @(@(16, 14), @(42, 12), @(54, 32), @(38, 54), @(12, 40)),
    @(@(12, 36), @(20, 14), @(48, 12), @(50, 22), @(30, 26), @(22, 48)),
    @(@(20, 40), @(44, 22), @(40, 50)),
    @(@(8, 30), @(30, 10), @(58, 28), @(26, 40))
)

$bitmap = New-Object System.Drawing.Bitmap ($tileSize * $columns), ($tileSize * $rows), ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$graphics = [System.Drawing.Graphics]::FromImage($bitmap)
$graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$graphics.Clear([System.Drawing.Color]::FromArgb(0, 255, 255, 255))

for ($index = 0; $index -lt $shards.Count; $index++) {
    $originX = ($index % $columns) * $tileSize
    $originY = [Math]::Floor($index / $columns) * $tileSize
    $points = foreach ($point in $shards[$index]) {
        New-Object System.Drawing.PointF ($originX + $point[0]), ($originY + $point[1])
    }

    # 破片の中は、厚い側ほど濃く薄い側ほど透けるよう、斜めに透明度を変える。
    $start = New-Object System.Drawing.PointF $originX, $originY
    $end = New-Object System.Drawing.PointF ($originX + $tileSize), ($originY + $tileSize)
    $fill = New-Object System.Drawing.Drawing2D.LinearGradientBrush $start, $end, ([System.Drawing.Color]::FromArgb(235, 255, 255, 255)), ([System.Drawing.Color]::FromArgb(120, 255, 255, 255))
    $graphics.FillPolygon($fill, $points)
    $fill.Dispose()

    # 輪郭は少し濃くし、背景が明るくても破片の形が分かるようにする。
    $outline = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(210, 255, 255, 255)), 1.2
    $graphics.DrawPolygon($outline, $points)
    $outline.Dispose()

    # 最初の辺だけを不透明な太い線にし、割れた縁が光を反射して光る様子を表す。
    $highlight = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(255, 255, 255, 255)), 2.2
    $graphics.DrawLine($highlight, $points[0], $points[1])
    $highlight.Dispose()
}

$graphics.Dispose()
$bitmap.Save($OutputPath, [System.Drawing.Imaging.ImageFormat]::Png)
$bitmap.Dispose()
Write-Output "Saved $OutputPath"

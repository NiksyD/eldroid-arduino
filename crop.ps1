Add-Type -AssemblyName System.Drawing
$img = [System.Drawing.Image]::FromFile("C:\Users\PC\.gemini\antigravity\brain\b88263a9-be26-4e39-9c46-5fc90c4386f1\.user_uploaded\media_1794235142306_7df9352a.jpg")
$cropX = [int]($img.Width * 0.45)
$cropY = [int]($img.Height * 0.35)
$cropW = [int]($img.Width * 0.25)
$cropH = [int]($img.Height * 0.25)
$rect = New-Object System.Drawing.Rectangle $cropX, $cropY, $cropW, $cropH
$bmp = New-Object System.Drawing.Bitmap $cropW, $cropH
$g = [System.Drawing.Graphics]::FromImage($bmp)
$destRect = New-Object System.Drawing.Rectangle 0, 0, $cropW, $cropH
$g.DrawImage($img, $destRect, $rect, [System.Drawing.GraphicsUnit]::Pixel)
$bmp.RotateFlip([System.Drawing.RotateFlipType]::Rotate180FlipNone)
$bmp.Save("C:\Users\PC\.gemini\antigravity\brain\b88263a9-be26-4e39-9c46-5fc90c4386f1\scratch\pins_close.png", [System.Drawing.Imaging.ImageFormat]::Png)
Write-Output "Saved pins_close.png"


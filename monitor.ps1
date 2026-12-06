param(
    [string]$Port = "COM4",
    [int]$Baud = 115200
)

Write-Host "==========================================================" -ForegroundColor Cyan
Write-Host "   THERMAFAN SERIAL MONITOR - Listening on $Port at $Baud " -ForegroundColor Cyan
Write-Host "   Press [Ctrl + C] to stop listening                      " -ForegroundColor Yellow
Write-Host "==========================================================" -ForegroundColor Cyan

$serial = New-Object System.IO.Ports.SerialPort $Port, $Baud
$serial.ReadTimeout = 1000

try {
    $serial.Open()
    Write-Host "Connected! Press the 'EN' button on your ESP32 to reset and view diagnostics.`n" -ForegroundColor Green

    while ($true) {
        try {
            $line = $serial.ReadLine()
            Write-Host $line
        } catch [System.TimeoutException] {
            # normal idle loop
        } catch {
            Write-Host "Disconnected or stopped." -ForegroundColor Yellow
            break
        }
    }
} catch {
    Write-Host "`nCould not open $Port : $($_.Exception.Message)" -ForegroundColor Red
} finally {
    if ($serial -ne $null -and $serial.IsOpen) {
        $serial.Close()
        Write-Host "`nPort $Port closed." -ForegroundColor Gray
    }
}

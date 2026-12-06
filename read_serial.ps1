$port = New-Object System.IO.Ports.SerialPort "COM4", 115200
$port.ReadTimeout = 1000
try {
    $port.Open()
    $port.DtrEnable = $true
    $port.RtsEnable = $true
    Start-Sleep -Milliseconds 100
    $port.DtrEnable = $false
    $port.RtsEnable = $false
    Write-Output "=== COM4 CONNECTED! READING ESP32 OUTPUT ==="
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    while ($sw.ElapsedMilliseconds -lt 8000) {
        try {
            $line = $port.ReadLine()
            Write-Output $line
        } catch [System.TimeoutException] {}
    }
} catch {
    Write-Output "Serial Error: $_"
} finally {
    if ($port.IsOpen) {
        $port.Close()
    }
}

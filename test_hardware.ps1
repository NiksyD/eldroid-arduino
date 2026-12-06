$cli = "D:\Apps\Arduino\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"
$sketch = "c:\Users\PC\Desktop\Khen\Khen\4th Yr 1st Sem\eldroid-arduino\HardwareTest"

# Auto-detect COM port if available, or default to COM4
$port = "COM4"

Write-Output "=========================================================="
Write-Output "   Flashing Hardware Test Diagnostic to ESP32 on $port    "
Write-Output "   NOTE: If it stays on 'Connecting........',            "
Write-Output "   PRESS and HOLD the 'BOOT' button on your ESP32 board! "
Write-Output "=========================================================="

& $cli upload -p $port -b esp32:esp32:esp32 $sketch

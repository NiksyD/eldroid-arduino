$cli = "D:\Apps\Arduino\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"
$sketch = "c:\Users\PC\Desktop\Khen\Khen\4th Yr 1st Sem\eldroid-arduino\ThermaFan"

Write-Output "=========================================================="
Write-Output "   Flashing ThermaFan to ESP32 on COM3                   "
Write-Output "   NOTE: If it stays on 'Connecting........',            "
Write-Output "   PRESS and HOLD the 'BOOT' button on your ESP32 board! "
Write-Output "=========================================================="

& $cli upload -p COM3 -b esp32:esp32:esp32 $sketch

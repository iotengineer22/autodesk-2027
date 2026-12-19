@echo off
set ADB="%LOCALAPPDATA%\Arduino15\packages\arduino\tools\adb\32.0.0\adb.exe"

echo =======================================================
echo  Arduino UNO Q: XIAO-Level BLE & LED MATRIX Receiver
echo =======================================================
echo Press Ctrl+C to exit.
echo.

%ADB% shell "python3 -u /home/arduino/unoq_ble_level_sync.py"
pause

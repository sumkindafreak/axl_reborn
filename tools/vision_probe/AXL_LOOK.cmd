@echo off
cd /d "%~dp0"
echo Join the current private AXL-Bench Wi-Fi and stop any browser preview.
choice /C YN /N /M "Request exactly one camera photo now? [Y/N] " 
if errorlevel 2 exit /b 0
if not errorlevel 1 exit /b 1
py -3 vision_probe.py --camera
pause

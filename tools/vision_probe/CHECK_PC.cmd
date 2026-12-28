@echo off
cd /d "%~dp0"
py -3 vision_probe.py --check
pause

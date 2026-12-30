@echo off
setlocal
cd /d "%~dp0"
py -3 relay\server.py %*
pause

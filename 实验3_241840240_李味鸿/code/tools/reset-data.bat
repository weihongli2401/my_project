@echo off
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0reset-data.ps1" %*
exit /b %ERRORLEVEL%

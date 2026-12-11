@echo off
rem MXB-UI uninstaller
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Install-HtmlUi.ps1" -Uninstall %*
pause

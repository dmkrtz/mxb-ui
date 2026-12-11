@echo off
rem MXB-UI installer
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Install-HtmlUi.ps1" %*
pause

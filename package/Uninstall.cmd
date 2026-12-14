@echo off
rem MXB-UI uninstaller: removes MXB-UI, MXB TrackTalk and MXB Runtime Fixes (your settings stay; add -RemoveSettings to delete them too)
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Install-HtmlUi.ps1" -Uninstall %*
pause

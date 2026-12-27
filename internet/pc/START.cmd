@echo off
title Internet for the Nokia
cd /d "%~dp0"
powershell -NoProfile -ExecutionPolicy Bypass -File "program\browser.ps1"
echo.
pause

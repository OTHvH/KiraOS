@echo off
title Sign in to websites
cd /d "%~dp0"
powershell -NoProfile -ExecutionPolicy Bypass -File "program\browser.ps1" -SignIn
echo.
pause

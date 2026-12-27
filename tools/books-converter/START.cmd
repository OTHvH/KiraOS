@echo off
title Books and manga for the phone
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0program\convert.ps1" %*
echo.
pause

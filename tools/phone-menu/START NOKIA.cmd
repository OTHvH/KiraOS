@echo off
title Nokia
cd /d "%~dp0"
if exist "nokia-tools\tidy.ps1" powershell -NoProfile -ExecutionPolicy Bypass -File "nokia-tools\tidy.ps1" -Root "."
set "MENU=phone-menu"
if not exist "%MENU%\phone-menu.ps1" set "MENU=nokia-tools\phone-menu"
if not exist "%MENU%\phone-menu.ps1" goto missing
:again
powershell -NoProfile -ExecutionPolicy Bypass -File "%MENU%\phone-menu.ps1" -Auto
if not errorlevel 1 goto end
echo.
echo Press a key to try again, or close this window.
pause >nul
goto again
:missing
echo The folder phone-menu was not found next to this file.
:end
echo.
echo You can close this window.
pause >nul

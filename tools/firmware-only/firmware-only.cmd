@echo off
setlocal
set "PY="
py -3 -c "import sys; sys.exit(sys.version_info < (3,8))" >nul 2>&1 && set "PY=py -3"
if not defined PY python -c "import sys; sys.exit(sys.version_info < (3,8))" >nul 2>&1 && set "PY=python"
if not defined PY (
  echo Python 3 was not found. Install it with this command, then open a new window:
  echo   winget install -e --id Python.Python.3.13
  pause
  exit /b 1
)
%PY% -I "%~dp0firmware-only.py" %*
pause

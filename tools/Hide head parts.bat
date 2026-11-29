@echo off
rem Hide head parts: double-click. Runs hide_head.py next to this file (see HEAD-PATCH.txt).
setlocal
cd /d "%~dp0"
set "PY="
py -3 -c "import sys" >nul 2>nul && set "PY=py -3"
if not defined PY python -c "import sys; sys.exit(0 if sys.version_info[0]==3 else 1)" >nul 2>nul && set "PY=python"
if not defined PY goto nopython
%PY% "%~dp0hide_head.py" %*
goto end
:nopython
echo.
echo Python 3 was not found on this PC.
echo Install it from https://www.python.org/downloads/ (tick "Add python.exe to PATH" in the installer),
echo then run this file again.
:end
echo.
pause

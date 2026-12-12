@echo off
setlocal
cd /d "%~dp0"
set "PY=..\..\aster-sim\.venv\Scripts\python.exe"
if not exist "%PY%" set "PY=python"
"%PY%" tools\desktop.py --rivals
if errorlevel 1 pause

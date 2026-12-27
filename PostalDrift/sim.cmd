@echo off
setlocal
cd /d "%~dp0"
set "PY=..\..\aster-sim\.venv\Scripts\python.exe"
if exist "%ASTER_SIM_ROOT%\.venv\Scripts\python.exe" set "PY=%ASTER_SIM_ROOT%\.venv\Scripts\python.exe"
if not exist "%PY%" set "PY=python"
if not exist "dist\riscv\osptek-p4\aster.postaldrift.ast" (
  "%PY%" tools\package.py || (pause & exit /b 1)
)
"%PY%" tools\desktop.py %1
if errorlevel 1 pause

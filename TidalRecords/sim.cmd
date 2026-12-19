@echo off
setlocal
cd /d "%~dp0"
if not exist "dist\riscv\aster.tidalrecords.ast" (
    echo Run .\build.ps1 -DeviceOnly to build Tidal Records first.
    pause
    exit /b 1
)
set "NODE=..\..\aster-sim\.tools\desktop\node.exe"
if not exist "%NODE%" set "NODE=node.exe"
"%NODE%" "..\..\aster-sim\src\cli.js" "dist\riscv\aster.tidalrecords.ast" --resolution 460x460 --scale 1 --state "build\player"
if errorlevel 1 (
    pause
    exit /b 1
)

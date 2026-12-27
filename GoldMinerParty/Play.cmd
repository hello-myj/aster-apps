@echo off
setlocal
chcp 65001 >nul
set "NODE=node.exe"
if not defined ASTER_SIM_ROOT if defined ASTER_SIM_HOME if exist "%ASTER_SIM_HOME%\_internal\.tools\desktop\node.exe" set "NODE=%ASTER_SIM_HOME%\_internal\.tools\desktop\node.exe"
"%NODE%" "%~dp0tools\play.cjs" %*
if errorlevel 1 pause
endlocal

@echo off
setlocal
chcp 65001 >nul
if not defined ASTER_SIM_HOME set "ASTER_SIM_HOME=%LOCALAPPDATA%\Aster\components\simulator-11e899d8a5f1b521\aster-sim"
set "NODE=%ASTER_SIM_HOME%\_internal\.tools\desktop\node.exe"
if not exist "%NODE%" set "NODE=node.exe"
"%NODE%" "%~dp0tools\play.cjs" %*
if errorlevel 1 pause
endlocal

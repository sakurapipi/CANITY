@echo off
setlocal
if not defined LOCALAPPDATA exit /b 1
set "CANITY_DATA_DIR=%LOCALAPPDATA%\CANITY-2.53-Local"
set "CANITY_DATA_DIR_AUTO=0"
set "CANITY_DEPTH_LOCAL=1"
set "CANITY_PLAN20_PROFILE=0"
set "CANITY_DEPTH_MODE=combine"
if not exist "%CANITY_DATA_DIR%\" mkdir "%CANITY_DATA_DIR%"
if not exist "%CANITY_DATA_DIR%\" exit /b 1
start "" /D "%~dp0." "%~dp0canity.exe"

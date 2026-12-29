@echo off
setlocal
if not defined CANITY_MUSIC set "CANITY_MUSIC=files"
set "CANITY_DEPTH_MODE=combine"
start "" /wait /D "%~dp0." "%~dp0canity.exe"
exit /b %errorlevel%

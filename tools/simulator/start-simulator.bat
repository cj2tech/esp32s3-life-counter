@echo off
rem Opens the life counter in a window, from the code in this project.
rem Options go behind it, for example:  start-simulator.bat --boards 2
setlocal
title Life counter simulator
rem PlatformIO brings its own Python; else use one that is installed.
set "PY=%USERPROFILE%\.platformio\penv\Scripts\python.exe"
if exist "%PY%" goto run
set "PY=%USERPROFILE%\.platformio\python3\python.exe"
if exist "%PY%" goto run
where py >nul 2>nul && (set "PY=py" & goto run)
where python >nul 2>nul && (set "PY=python" & goto run)
echo Python was not found. Install PlatformIO, or Python from https://www.python.org/downloads/
pause
exit /b 1
:run
"%PY%" "%~dp0simulator.py" %*
if errorlevel 1 pause

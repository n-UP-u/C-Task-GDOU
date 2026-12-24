@echo off
if "%~1"=="--fullscreen" goto main

wt.exe --fullscreen cmd /c ""%~f0" --fullscreen"
exit /b

:main
:loop
start /b "" tree
color 1a
color 7
goto loop
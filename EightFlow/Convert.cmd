@echo off
setlocal
where py >nul 2>nul
if errorlevel 1 goto python
py -3 "%~dp0convert.py" %*
goto finish
:python
python "%~dp0convert.py" %*
:finish
if errorlevel 1 pause

@echo off
setlocal
set "PYTHONHOME="
set "PYTHONPATH="
"%~dp0app\python\python.exe" -I -X utf8 -B "%~dp0app\core\vk3setup.py" %*
exit /b %errorlevel%

@echo off
setlocal
cd /d "%~dp0"
if exist "%~dp0dist\GripperStudio\GripperStudio.exe" (
    start "" "%~dp0dist\GripperStudio\GripperStudio.exe" %*
    exit /b 0
)
if exist "%~dp0..\.venv\Scripts\pythonw.exe" (
    start "" "%~dp0..\.venv\Scripts\pythonw.exe" "%~dp0run.py" %*
    exit /b 0
)
where pyw >nul 2>nul
if not errorlevel 1 (
    start "" pyw -3 "%~dp0run.py" %*
    exit /b 0
)
echo GripperStudio.exe or Python was not found.
echo Build the application or install the dependencies listed in README.md.
pause
exit /b 1

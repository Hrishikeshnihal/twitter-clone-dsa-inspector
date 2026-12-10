@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0start_exhibition.ps1"
if %ERRORLEVEL% NEQ 0 (
    echo.
    echo Exhibition startup encountered an error.
    pause
)

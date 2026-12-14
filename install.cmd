@echo off
rem Vellum UI Windows installer wrapper for cmd.exe.
rem Prefer PowerShell 7 when present, otherwise use Windows PowerShell 5.1.
setlocal
set "SCRIPT=%~dp0install.ps1"
where pwsh.exe >nul 2>nul
if %ERRORLEVEL%==0 (
    pwsh.exe -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT%" %*
) else (
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT%" %*
)
exit /b %ERRORLEVEL%

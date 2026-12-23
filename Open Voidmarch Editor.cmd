@echo off
setlocal DisableDelayedExpansion
set "VM_PS=pwsh.exe"
where pwsh.exe >nul 2>nul || set "VM_PS=powershell.exe"
"%VM_PS%" -NoProfile -NonInteractive -File "%~dp0Build.ps1" -OpenEditor
if errorlevel 1 (
    echo The editor was not launched. See the message above.
    pause
    exit /b 1
)

@echo off
setlocal DisableDelayedExpansion
set "VM_PS=pwsh.exe"
where pwsh.exe >nul 2>nul || set "VM_PS=powershell.exe"
set "VM_EDITOR="
for /f "delims=" %%E in ('%VM_PS% -NoProfile -NonInteractive -File "%~dp0Tools\FindUnreal.ps1"') do set "VM_EDITOR=%%E"
if not defined VM_EDITOR exit /b 1
start "" "%VM_EDITOR%" "%~dp0Voidmarch.uproject" %* -game -NoSplash

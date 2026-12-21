$ErrorActionPreference = "Stop"
$Builder = & "$PSScriptRoot\Tools\FindUnreal.ps1" -Tool Build
& $Builder VoidmarchEditor Win64 Development "-Project=$PSScriptRoot\Voidmarch.uproject" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=1 -NoXGE -NoUBA
exit $LASTEXITCODE

param([switch]$OpenEditor)
$ErrorActionPreference = "Stop"
if ($OpenEditor) {
    # Never try to replace a loaded module or discard a running editor session.
    $Module = Join-Path $PSScriptRoot 'Binaries\Win64\UnrealEditor-Voidmarch.dll'
    foreach ($Editor in Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue) {
        if ($Editor.Modules.FileName -contains $Module) {
            throw "Save your work and close this project's Unreal Editor before rebuilding Voidmarch."
        }
    }
}
$Builder = & "$PSScriptRoot\Tools\FindUnreal.ps1" -Tool Build
& $Builder VoidmarchEditor Win64 Development "-Project=$PSScriptRoot\Voidmarch.uproject" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=1 -NoXGE -NoUBA
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
if ($OpenEditor) {
    $Executable = & "$PSScriptRoot\Tools\FindUnreal.ps1" -Tool Editor
    Start-Process -FilePath $Executable -ArgumentList """$PSScriptRoot\Voidmarch.uproject""" -WindowStyle Normal
}
exit 0

$ErrorActionPreference='Stop'
$Project = (Get-Item -LiteralPath "$PSScriptRoot\..\Voidmarch.uproject").FullName
$Destination = (Get-Item -LiteralPath "$PSScriptRoot\..").FullName + '\Play'
$UAT = & "$PSScriptRoot\FindUnreal.ps1" -Tool Package
& $UAT BuildCookRun -WaitForUATMutex "-project=$Project" -noP4 -platform=Win64 -clientconfig=Development -nocompileeditor -skipbuildeditor -build -cook -stage -pak -archive "-archivedirectory=$Destination" -nodebuginfo -unattended -utf8output '-ubtargs=-WaitMutex -MaxParallelActions=1 -NoXGE -NoUBA'
exit $LASTEXITCODE

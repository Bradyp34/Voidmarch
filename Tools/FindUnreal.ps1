# Print the selected executable path only. The CMD entry point consumes stdout.
param([ValidateSet('Editor','Commandlet','Build','Package')][string]$Tool='Editor')
$ErrorActionPreference='Stop'
$RelativePath=@{
    Editor='Binaries\Win64\UnrealEditor.exe'
    Commandlet='Binaries\Win64\UnrealEditor-Cmd.exe'
    Build='Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe'
    Package='Build\BatchFiles\RunUAT.bat'
}[$Tool]

# An explicit override takes precedence over every registered install. Fail
# on a typo instead of silently building with a different copy of the engine.
$Override=if($env:UE_5_7_ROOT){$env:UE_5_7_ROOT}else{$env:UE_ROOT}
if($Override){
    $Candidates=@($Override)
} else {
    $Candidates=@()
    $Manifest=Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
    if(Test-Path -LiteralPath $Manifest -PathType Leaf){
        try {
            $Data=Get-Content -LiteralPath $Manifest -Raw -Encoding UTF8 | ConvertFrom-Json
            foreach($Install in $Data.InstallationList){
                if($Install.AppName -eq 'UE_5.7'){$Candidates+=$Install.InstallLocation}
            }
        } catch {
            # A launcher update can leave the manifest temporarily unreadable.
        }
    }
    $Key='HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.7'
    $Candidates+=(Get-ItemProperty -LiteralPath $Key -ErrorAction SilentlyContinue).InstalledDirectory
    $Registered=Get-Item -LiteralPath 'HKCU:\SOFTWARE\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue
    if($Registered){
        foreach($Name in $Registered.GetValueNames()){$Candidates+=$Registered.GetValue($Name)}
    }
    $Candidates+=Join-Path $env:ProgramFiles 'Epic Games\UE_5.7'
}

foreach($Root in $Candidates){
    if([string]::IsNullOrWhiteSpace($Root)){continue}
    try {
        $Engine=Join-Path $Root.Trim('"') 'Engine'
        $Executable=Join-Path $Engine $RelativePath
        if(!(Test-Path -LiteralPath $Executable -PathType Leaf)){continue}
        $Version=Get-Content -LiteralPath "$Engine\Build\Build.version" -Raw -Encoding UTF8 | ConvertFrom-Json
        if($Version.MajorVersion -eq 5 -and $Version.MinorVersion -eq 7){
            return (Get-Item -LiteralPath $Executable).FullName
        }
    } catch {
        # Stale registrations can reference disconnected drives or partial installs.
        continue
    }
}
throw "Cannot find UE 5.7 $RelativePath. Set UE_5_7_ROOT or UE_ROOT to the directory containing Engine."

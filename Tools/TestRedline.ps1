# The review buys a module and saves to an isolated, disposable profile.
param([switch]$Packaged,[switch]$Capture,[switch]$Tour,[int]$Width=1440,[int]$Height=810)
$ErrorActionPreference='Stop'
if($Tour -and $Capture){throw 'Use -Capture for combat or -Tour to check all six practice loadouts.'}
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game=if($Packaged){(Get-Item "$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe").FullName}
      else{& "$PSScriptRoot\FindUnreal.ps1" -Tool Commandlet}
$Out=Join-Path $Root ('Saved\RedlineReview\'+[guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($Out) | Out-Null
$Log="$Out\Review.log"
$ArgsLine=if($Packaged){''}else{"""$Root\Voidmarch.uproject"" "}
$ArgsLine+="-game -nosound -unattended -NoP4 -NoSplash -VMVerify -VMSeed=483404 -UseFixedTimeStep -FPS=60 -UserDir=""$Out"" -abslog=""$Log"""
if($Tour){$ArgsLine+=' -VMPlanetTour -VMRedlineTour'}else{$ArgsLine+=' -VMRedlineReview'}
if($Capture){
    $ArgsLine+=" -RenderOffscreen -ForceRes -windowed -ResX=$Width -ResY=$Height -VMPictures"
}else{$ArgsLine+=" -nullrhi"}
$Player=Start-Process -FilePath $Game -ArgumentList $ArgsLine -WindowStyle Hidden -Wait -PassThru
if($Tour){
    if($Player.ExitCode -or !(Test-Path -LiteralPath $Log) -or
        (Select-String -LiteralPath $Log -Pattern 'VM FAIL|VM TIMEOUT|Fatal error|Error:' -Quiet) -or
        !(Select-String -LiteralPath $Log -SimpleMatch 'VM TOUR COMPLETE errors=0' -Quiet) -or
        @(Select-String -LiteralPath $Log -SimpleMatch 'VM PASS Redline practice deploys the selected module and loadout without a checkpoint').Count -ne 6){
        throw "Redline practice failed. Inspect $Log"
    }
    "All six Redline practice loadouts passed. Log in $Log"
    return
}
if($Player.ExitCode -or !(Test-Path -LiteralPath $Log) -or
    (Select-String -LiteralPath $Log -Pattern 'VM FAIL|VM TIMEOUT|Fatal error|Error:' -Quiet) -or
    !(Select-String -LiteralPath $Log -Pattern 'VM REDLINE FX modules=6 checks=\d+ peak_triangles=\d+ errors=0' -Quiet) -or
    !(Select-String -LiteralPath $Log -SimpleMatch 'VM REDLINE REVIEW modules=63 errors=0' -Quiet)){
    throw "Redline replay failed. Inspect $Log"
}
if($Capture){
    $Dir="$Out\Saved\Review"
    foreach($Name in 'Fabricator','Installed','Hit-1','Hit-2','Hit-3','Hit-4','Hit-5','Hit-6','Pause','Squad'){
        if(!(Get-Item -LiteralPath "$Dir\87-$Name.png").Length){throw "Missing $Name in $Dir"}
    }
    "Captured 10 frames in $Dir"
}
"Redline checks passed. Log in $Log"

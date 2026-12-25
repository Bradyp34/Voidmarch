# Select and trigger all twelve relic powers in an isolated run.
param([switch]$Packaged,[switch]$Capture,[int]$Width=1440,[int]$Height=810)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game=if($Packaged){(Get-Item "$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe").FullName}
      else{& "$PSScriptRoot\FindUnreal.ps1" -Tool Commandlet}
$Out=Join-Path $Root ('Saved\Awaken\'+[guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($Out) | Out-Null
$Log="$Out\Review.log"
$ArgsLine=if($Packaged){''}else{"""$Root\Voidmarch.uproject"" "}
$ArgsLine+="-game -nosound -unattended -NoP4 -NoSplash -VMVerify -VMSeed=100010 -UseFixedTimeStep -FPS=60 -VMAwakeReview -UserDir=""$Out"" -abslog=""$Log"""
if($Capture){
    $ArgsLine+=" -RenderOffscreen -ForceRes -windowed -ResX=$Width -ResY=$Height -VMPictures"
}else{$ArgsLine+=" -nullrhi"}
$Player=Start-Process -FilePath $Game -ArgumentList $ArgsLine -WindowStyle Hidden -Wait -PassThru
if($Player.ExitCode -or !(Test-Path -LiteralPath $Log) -or
    (Select-String -LiteralPath $Log -Pattern 'VM FAIL|VM TIMEOUT|Fatal error|Error:' -Quiet) -or
    !(Select-String -LiteralPath $Log -SimpleMatch 'VM AWAKE REVIEW powers=12 errors=0' -Quiet)){
    throw "Awakening review failed. Inspect $Log"
}
foreach($Id in 0..11){
    if(@(Select-String -LiteralPath $Log -SimpleMatch "VM AWAKE CAST id=$Id ").Count -ne 1){throw "Expected one activation of relic $Id. Inspect $Log"}
}
if($Capture){
    $Dir="$Out\Saved\Review"
    $Frames=foreach($Id in 0..11){foreach($Event in 'Preview','Bound','Combat'){"{0:D2}-$Event" -f $Id}}
    foreach($Frame in $Frames){
        if(!(Get-Item -LiteralPath "$Dir\81-$Frame.png").Length){throw "Empty capture $Frame"}
    }
    "Captured $($Frames.Count) frames in $Dir"
}
"Awakening checks passed. Log in $Log"

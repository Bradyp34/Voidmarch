# Run in a disposable profile. Claim two real boss-cache upgrades and perform
# eight evolved follow-ups through the same input actions the pilot uses.
param([switch]$Packaged,[switch]$Capture,[int]$Width=1440,[int]$Height=810)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game=if($Packaged){(Get-Item "$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe").FullName}
      else{& "$PSScriptRoot\FindUnreal.ps1" -Tool Commandlet}
$Out=Join-Path $Root ('Saved\Evolutions\'+[guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($Out) | Out-Null
$Log="$Out\Review.log"
$ArgsLine=if($Packaged){''}else{"""$Root\Voidmarch.uproject"" "}
$ArgsLine+="-game -nosound -unattended -NoP4 -NoSplash -VMVerify -VMSeed=100010 -UseFixedTimeStep -FPS=60 -VMEvolutionReview -UserDir=""$Out"" -abslog=""$Log"""
if($Capture){
    $ArgsLine+=" -RenderOffscreen -ForceRes -windowed -ResX=$Width -ResY=$Height -VMPictures"
}else{$ArgsLine+=" -nullrhi"}
$Player=Start-Process -FilePath $Game -ArgumentList $ArgsLine -WindowStyle Hidden -Wait -PassThru
if($Player.ExitCode -or !(Test-Path -LiteralPath $Log) -or
    (Select-String -LiteralPath $Log -Pattern 'VM FAIL|VM TIMEOUT|Fatal error|Error:' -Quiet) -or
    !(Select-String -LiteralPath $Log -SimpleMatch 'VM EVOLUTION REVIEW moves=8 errors=0' -Quiet)){
    throw "Evolution review failed. Inspect $Log"
}
if($Capture){
    $Dir="$Out\Saved\Review"
    $Frames='Fork','Control','Kit','Class','Squad','Mastery','Armed','Move-0-1','Move-0-2','Move-2-2','Move-6-1','Move-12-1','Move-15-2','Move-18-1','Move-8-1'
    foreach($Frame in $Frames){
        if(!(Get-Item -LiteralPath "$Dir\79-$Frame.png").Length){throw "Empty capture $Frame"}
    }
    "Captured $($Frames.Count) frames in $Dir"
}
"Evolution checks passed. Log in $Log"

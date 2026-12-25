# Purchase and trigger all three class masteries at both ranks in isolation.
param([switch]$Packaged,[switch]$Capture,[int]$Width=1440,[int]$Height=810)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game=if($Packaged){(Get-Item "$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe").FullName}
      else{& "$PSScriptRoot\FindUnreal.ps1" -Tool Commandlet}
$Out=Join-Path $Root ('Saved\Mastery\'+[guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($Out) | Out-Null
$Log="$Out\Review.log"
$ArgsLine=if($Packaged){''}else{"""$Root\Voidmarch.uproject"" "}
$ArgsLine+="-game -nosound -unattended -NoP4 -NoSplash -VMVerify -VMSeed=483404 -UseFixedTimeStep -FPS=60 -VMMasteryReview -UserDir=""$Out"" -abslog=""$Log"""
if($Capture){
    $ArgsLine+=" -RenderOffscreen -ForceRes -windowed -ResX=$Width -ResY=$Height -VMPictures"
}else{$ArgsLine+=" -nullrhi"}
$Player=Start-Process -FilePath $Game -ArgumentList $ArgsLine -WindowStyle Hidden -Wait -PassThru
if($Player.ExitCode -or !(Test-Path -LiteralPath $Log) -or
    (Select-String -LiteralPath $Log -Pattern 'VM FAIL|VM TIMEOUT|Fatal error|Error:' -Quiet) -or
    !(Select-String -LiteralPath $Log -SimpleMatch 'VM MASTERY REVIEW paths=3 ranks=2 errors=0' -Quiet)){
    throw "Mastery review failed. Inspect $Log"
}
$Dir="$Out\Saved\Review"
$Frames=0
foreach($Path in 1..3){
    foreach($Rank in 1..2){
        $Marker="VM MASTERY CAST path=$Path rank=$Rank "
        if(@(Select-String -LiteralPath $Log -SimpleMatch $Marker).Count -ne 1){
            throw "Expected a single activation of path $Path at rank $Rank. Inspect $Log"
        }
        if(!$Capture){continue}
        foreach($Event in 'Preview','Bound','Combat'){
            $File="$Dir\82-$Path-$Rank-$Event.png"
            if(!(Get-Item -LiteralPath $File).Length){throw "Empty capture $File"}
            ++$Frames
        }
    }
}
if($Capture){"Captured $Frames frames in $Dir"}
"Mastery checks passed. Log in $Log"

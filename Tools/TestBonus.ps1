# Exercise optional races and independent reward tabs at 60 Hz.
param([switch]$Packaged,[switch]$Capture,[int]$Width=1440,[int]$Height=810)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game=if($Packaged){(Get-Item "$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe").FullName}
      else{& "$PSScriptRoot\FindUnreal.ps1" -Tool Commandlet}
$Out=Join-Path $Root ('Saved\Bonus\'+[guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($Out) | Out-Null
$Log="$Out\Review.log"
$ArgsLine=if($Packaged){''}else{"""$Root\Voidmarch.uproject"" "}
$ArgsLine+="-game -nosound -unattended -NoP4 -NoSplash -VMVerify -VMSeed=483404 -UseFixedTimeStep -FPS=60 -VMBonusReview -UserDir=""$Out"" -abslog=""$Log"""
if($Capture){
    $ArgsLine+=" -RenderOffscreen -ForceRes -windowed -ResX=$Width -ResY=$Height -VMPictures"
}else{$ArgsLine+=" -nullrhi"}
$Player=Start-Process -FilePath $Game -ArgumentList $ArgsLine -WindowStyle Hidden -Wait -PassThru
if($Player.ExitCode -or !(Test-Path -LiteralPath $Log) -or
    (Select-String -LiteralPath $Log -Pattern 'VM FAIL|VM TIMEOUT|Fatal error|Error:' -Quiet) -or
    !(Select-String -LiteralPath $Log -SimpleMatch 'VM BONUS REVIEW races=4 errors=0' -Quiet)){
    throw "Objective replay failed. Inspect $Log"
}
$Dir="$Out\Saved\Review"
foreach($Dest in 4,9){
    foreach($Won in 0,1){
        if(@(Select-String -LiteralPath $Log -SimpleMatch "VM BONUS ROUTE dest=$Dest earned=$Won claimed=1").Count -ne 1){
            throw "Missing finish for $Dest, bonus $Won. Check $Log"
        }
    }
}
if($Capture){
    foreach($Name in 'Rod','Sprint','Circuit','Race','LateRod','LateGate','Standard','Normal','Extra','Gamepad'){
        if(!(Get-Item -LiteralPath "$Dir\84-$Name.png").Length){throw "Missing $Name in $Dir"}
    }
    "Captured 10 frames in $Dir"
}
"Bonus checks passed. Log in $Log"

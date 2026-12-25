# Replay a real rail strike, a sideways dash on each operator and four control cases.
param([switch]$Packaged,[switch]$Capture,[int]$Width=1440,[int]$Height=810)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game=if($Packaged){(Get-Item "$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe").FullName}
      else{& "$PSScriptRoot\FindUnreal.ps1" -Tool Commandlet}
$Out=Join-Path $Root ('Saved\Evade\'+[guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($Out) | Out-Null
$Log="$Out\Review.log"
$ArgsLine=if($Packaged){''}else{"""$Root\Voidmarch.uproject"" "}
$ArgsLine+="-game -nosound -unattended -NoP4 -NoSplash -VMVerify -VMSeed=483404 -UseFixedTimeStep -FPS=60 -VMEvadeReview -UserDir=""$Out"" -abslog=""$Log"""
if($Capture){
    $ArgsLine+=" -RenderOffscreen -ForceRes -windowed -ResX=$Width -ResY=$Height -VMPictures"
}else{$ArgsLine+=" -nullrhi"}
$Player=Start-Process -FilePath $Game -ArgumentList $ArgsLine -WindowStyle Hidden -Wait -PassThru
if($Player.ExitCode -or !(Test-Path -LiteralPath $Log) -or
    (Select-String -LiteralPath $Log -Pattern 'VM FAIL|VM TIMEOUT|Fatal error|Error:' -Quiet) -or
    !(Select-String -LiteralPath $Log -SimpleMatch 'VM EVADE REVIEW operators=14 controls=4 errors=0' -Quiet)){
    throw "Dodge replay failed. Inspect $Log"
}
$Dir="$Out\Saved\Review"
foreach($Op in 0..13){
    $Ads=$Op%2
    foreach($Marker in "VM EVADE SAMPLE op=$Op ads=$Ads ","VM EVADE SUCCESS op=$Op "){
        if(@(Select-String -LiteralPath $Log -SimpleMatch $Marker).Count -ne 1){
            throw "Expected exactly one $Marker in $Log"
        }
    }
    if(!$Capture){continue}
    $File=Join-Path $Dir ('83-Counter-{0:D2}.png' -f $Op)
    if(!(Get-Item -LiteralPath $File).Length){throw "Empty capture $File"}
}
foreach($Mode in 'wait','along'){
    if(@(Select-String -LiteralPath $Log -Pattern "VM EVADE CONTROL mode=$Mode .* damage=[1-9]").Count -ne 1){
        throw "Missing failed dodge control $Mode in $Log"
    }
}
foreach($Mode in 'early','cover'){
    if(@(Select-String -LiteralPath $Log -Pattern "VM EVADE CONTROL mode=$Mode .* damage=0").Count -ne 1){
        throw "Missing safe dodge control $Mode in $Log"
    }
}
if($Capture){
    if(!(Get-Item -LiteralPath "$Dir\83-Cue.png").Length){throw "Missing counter cue in $Dir"}
    "Captured 15 frames in $Dir"
}
"Dodge checks passed. Log in $Log"

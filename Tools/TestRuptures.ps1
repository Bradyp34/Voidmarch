# Run both boss rooms at each destination in an isolated practice fixture.
# A stationary pilot takes one attack, then interrupts the second through ADS.
param([switch]$Packaged,[switch]$Capture,[int]$Width=1440,[int]$Height=810)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game=if($Packaged){(Get-Item "$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe").FullName}
      else{& "$PSScriptRoot\FindUnreal.ps1" -Tool Commandlet}
$Out=Join-Path $Root ('Saved\Ruptures\'+[guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($Out) | Out-Null
$Log="$Out\Review.log"
$ArgsLine=if($Packaged){''}else{"""$Root\Voidmarch.uproject"" "}
$ArgsLine+="-game -nosound -unattended -NoP4 -NoSplash -VMVerify -VMSeed=100010 -UseFixedTimeStep -FPS=60 -VMRuptureReview -UserDir=""$Out"" -abslog=""$Log"""
if($Capture){
    $ArgsLine+=" -RenderOffscreen -ForceRes -windowed -ResX=$Width -ResY=$Height -VMPictures"
}else{$ArgsLine+=" -nullrhi"}
$Player=Start-Process -FilePath $Game -ArgumentList $ArgsLine -WindowStyle Hidden -Wait -PassThru
if($Player.ExitCode -or !(Test-Path -LiteralPath $Log) -or
    (Select-String -LiteralPath $Log -Pattern 'VM FAIL|VM TIMEOUT|Fatal error|Error:' -Quiet) -or
    !(Select-String -LiteralPath $Log -SimpleMatch 'VM RUPTURE REVIEW bosses=20 casts=40 errors=0' -Quiet)){
    throw "Rupture review failed. Inspect $Log"
}
foreach($Event in 'CAST','STRIKE','BREAK'){
    $Count=if($Event -eq 'CAST'){40}else{20}
    if(@(Select-String -LiteralPath $Log -SimpleMatch "VM RUPTURE $Event ").Count -ne $Count){throw "Unexpected $Event count. Inspect $Log"}
}
if($Capture){
    $Dir="$Out\Saved\Review"
    $Frames=foreach($Boss in 0..19){foreach($Event in 'Charge','Impact','Eye','Stagger'){"{0:D2}-$Event" -f $Boss}}
    foreach($Frame in $Frames){
        if(!(Get-Item -LiteralPath "$Dir\80-$Frame.png").Length){throw "Empty capture $Frame"}
    }
    "Captured $($Frames.Count) frames in $Dir"
}
"Rupture checks passed. Log in $Log"

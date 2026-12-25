# Each replay has its own disposable account. Capture is optional.
param([switch]$Packaged,[switch]$Capture,[switch]$Tour,[int]$Width=1440,[int]$Height=810)
$ErrorActionPreference='Stop'
if($Tour -and $Capture){throw 'Use -Capture for combat or -Tour to check all six launch options'}
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game=if($Packaged){(Get-Item "$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe").FullName}
      else{& "$PSScriptRoot\FindUnreal.ps1" -Tool Commandlet}
$Out=Join-Path $Root ('Saved\LinkReview\'+[guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($Out) | Out-Null
$Log="$Out\Review.log"
$ArgsLine=if($Packaged){''}else{"""$Root\Voidmarch.uproject"" "}
$ArgsLine+="-game -nosound -unattended -NoP4 -NoSplash -VMVerify -VMSeed=483404 -UseFixedTimeStep -FPS=60 -UserDir=""$Out"" -abslog=""$Log"""
if($Tour){$ArgsLine+=' -VMPlanetTour -VMLinkTour'}else{$ArgsLine+=' -VMLinkReview'}
if($Capture){
    $ArgsLine+=" -RenderOffscreen -ForceRes -windowed -ResX=$Width -ResY=$Height -VMPictures"
}else{$ArgsLine+=" -nullrhi"}
$Player=Start-Process -FilePath $Game -ArgumentList $ArgsLine -WindowStyle Hidden -Wait -PassThru
$Marker=if($Tour){'VM TOUR COMPLETE errors=0'}else{'VM LINK REVIEW elements=63 sources=3 errors=0'}
if($Player.ExitCode -or !(Test-Path -LiteralPath $Log) -or
    (Select-String -LiteralPath $Log -Pattern 'VM FAIL|VM TIMEOUT|Fatal error|Error:' -Quiet) -or
    !(Select-String -LiteralPath $Log -SimpleMatch $Marker -Quiet)){
    throw "Link replay failed. Inspect $Log"
}
if($Tour){
    if(@(Select-String -LiteralPath $Log -SimpleMatch 'VM PASS practice starts with the matching weapon and ordnance').Count -ne 6){
        throw "Missing practice pairing. Inspect $Log"
    }
}else{
    foreach($Element in 0..5){
        $Expected=if($Element -eq 0){3}else{1}
        if(@(Select-String -LiteralPath $Log -SimpleMatch "VM LINK HIT element=$Element ").Count -ne $Expected){
            throw "Incorrect trigger count for element $Element in $Log"
        }
    }
}
if($Capture){
    $Dir="$Out\Saved\Review"
    foreach($Name in 'Ready','Sights','Cache','Bag','Hit-0','Hit-1','Hit-2','Hit-3','Hit-4','Hit-5'){
        if(!(Get-Item -LiteralPath "$Dir\85-$Name.png").Length){throw "Missing $Name in $Dir"}
    }
    "Captured 10 frames in $Dir"
}
"Elemental link checks passed. Log in $Log"

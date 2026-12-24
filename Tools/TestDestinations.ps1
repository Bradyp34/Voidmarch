# Win64 Development. Exercise real itineraries with a disposable save.
param([int]$Width=1440,[int]$Height=810)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game=(Get-Item -LiteralPath "$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe").FullName
$Out=Join-Path $Root ("Saved\Destinations\"+[guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($Out) | Out-Null
$Log="$Out\Capture.log"
$Flags="-game -unattended -NoP4 -NoSplash -nosound -VMVerify -VMSeed=483404 -UseFixedTimeStep -FPS=60"
$Flags+=" -RenderOffscreen -ForceRes -windowed -ResX=$Width -ResY=$Height -VMPictures -VMPlanetPictures -VMDestinationPictures"
$Flags+=" -UserDir=""$Out\Art"" -abslog=""$Log"""
$Player=Start-Process -FilePath $Game -ArgumentList $Flags -WindowStyle Hidden -Wait -PassThru
if($Player.ExitCode -or !(Test-Path -LiteralPath $Log) -or
   (Select-String -LiteralPath $Log -Pattern 'VM FAIL|VM TIMEOUT|Error:|Fatal error' -Quiet) -or
   !(Select-String -LiteralPath $Log -SimpleMatch 'VM DESTINATION PICTURES COMPLETE' -Quiet)){
    throw "Destination review failed. See $Log"
}
$Dir="$Out\Art\Saved\Review"
foreach($Place in 0..9){
    foreach($View in 'Landing','Skyline','Guardian','Finale'){
        $Name="78-$Place-$View.png"
        $Image=Get-Item -LiteralPath "$Dir\$Name"
        if(!$Image.Length -or !(Select-String -LiteralPath $Log -SimpleMatch "VM DESTINATION PICTURE $Name " -Quiet)){
            throw "Missing destination capture $Name. See $Log"
        }
    }
}
"40 destination captures in $Dir"

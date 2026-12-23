# Matched shot geometry, discovery, depot controls and cleanup in a fresh profile.
param([switch]$Capture,[int]$Width=1440,[int]$Height=810)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game="$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe"
$Run="$Root\Saved\Conversions\$([guid]::NewGuid().ToString('N'))"
foreach($Mode in 'Fixture','Art'){
    if($Mode -eq 'Art' -and !$Capture){continue}
    $Dir="$Run\$Mode"
    [IO.Directory]::CreateDirectory($Dir)|Out-Null
    $Log="$Run\$Mode.log"
    $Flags="-game -nosound -unattended -NoP4 -NoSplash -VMVerify -VMSeed=483404 -UseFixedTimeStep -FPS=60 -VMConversionTest"
    if($Mode -eq 'Fixture'){$Flags+=' -nullrhi'}
    else{$Flags+=" -RenderOffscreen -ForceRes -windowed -ResX=$Width -ResY=$Height -VMPictures"}
    $Flags+=" -UserDir=""$Dir"" -abslog=""$Log"""
    $Player=Start-Process -FilePath $Game -ArgumentList $Flags -WindowStyle Hidden -Wait -PassThru
    if($Player.ExitCode -or !(Test-Path -LiteralPath $Log) -or (Select-String -LiteralPath $Log -Pattern 'VM CONVERSION FAIL|Error:|VM TIMEOUT' -Quiet) -or
        !(Select-String -LiteralPath $Log -SimpleMatch 'VM CONVERSION COMPLETE errors=0' -Quiet)){
        throw "$Mode failed. See $Log"
    }
    if($Mode -eq 'Fixture'){
        $Result=Select-String -LiteralPath $Log -Pattern 'VM CONVERSION comparison .*schedules=512 checks=\d+ errors=0'
        if(!$Result){throw "Missing shot results. See $Log"}
        $Result.Line
    }else{
        foreach($Name in 'Depot','Hidden','Archive','Guide','Bank','Fork','Prime','Shock'){
            $File="$Dir\Saved\Review\62-$Name.png"
            if(!(Test-Path -LiteralPath $File -PathType Leaf)){throw "Missing $File"}
        }
        "Eight in-game captures in $Dir\Saved\Review"
    }
}
"Conversion checks passed in $Run"

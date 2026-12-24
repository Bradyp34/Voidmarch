param([string[]]$Sizes=@("1280x720","1280x960","1920x1080","3440x1440","3840x2160"))
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Exe="$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe"
$Batch="$Root\Saved\Controls\$([guid]::NewGuid().ToString('N'))"
foreach($Size in $Sizes) {
    if($Size -notmatch '^(\d{3,4})x(\d{3,4})$'){throw "Invalid resolution $Size"}
    $W=[int]$Matches[1]
    $H=[int]$Matches[2]
    $Dir="$Batch\$Size"
    $null=[IO.Directory]::CreateDirectory($Dir)
    $Log="$Dir\Controls.log"
    $Flags="-game -unattended -NoP4 -NoSplash -nosound -RenderOffscreen -ForceRes -windowed -ResX=$W -ResY=$H -VMVerify -VMSeed=481537 -UseFixedTimeStep -FPS=60 -VMPictures -VMControls"
    $Peer=Start-Process -FilePath $Exe -ArgumentList "$Flags -UserDir=""$Dir"" -abslog=""$Log""" -WindowStyle Hidden -PassThru
    if(!$Peer.WaitForExit(240000)){$Peer.Kill(); throw "Timeout in $Dir"}
    if($Peer.ExitCode -ne 0 -or !(Select-String -LiteralPath $Log -SimpleMatch 'VM CONTROLS COMPLETE errors=0' -Quiet)){
        (Select-String -LiteralPath $Log -Pattern 'VM FAIL|Fatal error|VM TIMEOUT').Line
        throw "Controller route failed in $Dir"
    }
    foreach($Name in 'Controls-Settings','Controls-Music','Controls-Conflict','Controls-BaseMap','Controls-Debrief','47-Gameplay','47-Pause','47-Squad','47-Dash'){
        $Picture="$Dir\Saved\Review\$Name.png"
        $Header=Get-Content -LiteralPath $Picture -AsByteStream -TotalCount 24
        $X=[Net.IPAddress]::NetworkToHostOrder([BitConverter]::ToInt32($Header,16))
        $Y=[Net.IPAddress]::NetworkToHostOrder([BitConverter]::ToInt32($Header,20))
        if($X -ne $W -or $Y -ne $H){throw "Got $X x $Y for $Picture"}
    }
    "$Size passed with $((Select-String -LiteralPath $Log -SimpleMatch 'VM PASS').Count) checks and nine captures in $Dir"
}

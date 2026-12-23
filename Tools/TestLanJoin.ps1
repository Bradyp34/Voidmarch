# VOID-32. Exercise the packaged Development Join LAN menu on loopback.
# The guest never receives a server URL, map travel command or VMNetCheck.
# Run on an isolated test machine. -multihome restricts the gameplay sockets.
# Development builds can also start Unreal's independent TCP trace listener.
param([string]$GameExe="$PSScriptRoot\..\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe")
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$GameExe=(Get-Item -LiteralPath $GameExe).FullName
if($GameExe -notmatch '\\Binaries\\Win64\\Voidmarch\.exe$'){
    throw 'Use the packaged Development Win64 binary directly.'
}
$Network=[System.Net.NetworkInformation.IPGlobalProperties]::GetIPGlobalProperties()
if($Network.GetActiveUdpListeners().Port -contains 7777){
    throw 'UDP port 7777 is already in use. No processes were started.'
}
$Token=[guid]::NewGuid().ToString('N')
$Run="$Root\Saved\LanJoin\$Token"
if(Test-Path -LiteralPath $Run){throw "Unexpected existing run directory $Run"}
$Peers=@{}
function Start-LanPeer([string]$Role,[string]$Arguments){
    $User="$Run\$Role"
    [IO.Directory]::CreateDirectory($User) | Out-Null
    $Flags='-game -nullrhi -nosound -unattended -NoSplash -NoP4 -NoSteam -NoMessaging -NoUdpMessaging -multihome=127.0.0.1'
    $Flags+=" -UserDir=""$User"" -saveddirsuffix=$Token -abslog=""$Run\$Role.log"""
    $Peers[$Role]=Start-Process -FilePath $GameExe -ArgumentList "$Arguments $Flags" -WindowStyle Hidden -PassThru
}
function Read-LanLog([string]$Role){
    $Peer=$Peers[$Role]
    $Log="$Run\$Role.log"
    if(!$Peer.WaitForExit(120000)){throw "Timeout. See $Log"}
    if($Peer.ExitCode -ne 0 -or !(Test-Path -LiteralPath $Log)){
        throw "$Role failed with exit code $($Peer.ExitCode). See $Log"
    }
    $Text=Get-Content -LiteralPath $Log -Raw
    if($Text -match 'Fatal error|Error:|Assertion failed|Unhandled Exception|Command not recognized|TravelFailure|NetworkFailure'){
        throw "Game reported errors. See $Log"
    }
    return $Text
}
try {
    Start-LanPeer 'Host' '/Game/Maps/Relay?listen -port=7777 -seconds=30'
    $Limit=(Get-Date).AddSeconds(90)
    while(!($Network.GetActiveUdpListeners().Port -contains 7777)){
        if($Peers.Host.HasExited -or (Get-Date) -gt $Limit){throw "Host never listened. See $Run\Host.log"}
        Start-Sleep -Milliseconds 200
    }
    $Sockets=@(Get-NetUDPEndpoint -LocalPort 7777)
    if($Sockets.Count -ne 1 -or $Sockets[0].LocalAddress -ne '127.0.0.1' -or
       $Sockets[0].OwningProcess -ne $Peers.Host.Id){
        throw "Expected only our host on 127.0.0.1 UDP 7777. Guest stopped before launch. See $Run"
    }

    # Title shortcut 3 opens Join LAN. Type all four octets, advance to
    # Connect with Enter, then press controller A to initiate travel.
    $Frame=6
    $Commands=foreach($Key in 'Three','One','Two','Seven','Period','Zero','Period','Zero','Period','One','Enter','Gamepad_FaceButton_Bottom'){
        ('defer '*$Frame)+"Input.+key $Key"
        ('defer '*($Frame+1))+"Input.-key $Key"
        $Frame+=3
    }
    Start-LanPeer 'Guest' "-seconds=9 -ExecCmds=""$($Commands -join ',')"""
    $GuestText=Read-LanLog 'Guest'
    $HostText=Read-LanLog 'Host'
    if($HostText -notmatch 'Join succeeded' -or
       $HostText -notmatch 'Created socket for bind address: 127\.0\.0\.1:7777\b'){
        throw "Missing server acceptance. See $Run\Host.log"
    }
    $Maps=[regex]::Matches($GuestText,'Load map complete /Game/Maps/Relay')
    if($Maps.Count -lt 2 -or $GuestText -notmatch 'Welcomed by server' -or
       $GuestText -notmatch 'Created socket for bind address: 127\.0\.0\.1:0\b' -or
       $GuestText -notmatch 'RemoteAddr: 127\.0\.0\.1:7777\b'){
        throw "Missing guest travel or server welcome. See $Run\Guest.log"
    }
    $Settings="$Run\Guest\Saved_$Token\Config\Windows\GameUserSettings.ini"
    if(!(Test-Path -LiteralPath $Settings) -or
       !(Select-String -LiteralPath $Settings -Pattern '^GuestId=[0-9a-f]{32}$' -Quiet)){
        throw "Guest did not establish a local identity after travel. See $Run"
    }
    "Join LAN passed. Guest entered 127.0.0.1, confirmed with controller A and joined the listen host. Logs in $Run"
} finally {
    foreach($Peer in $Peers.Values){if(!$Peer.HasExited){$Peer.Kill();$Peer.WaitForExit()}}
}

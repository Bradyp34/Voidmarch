#requires -Version 7.0
# Run on a trusted test PC. Only use the locally built candidate.
param([string]$Archive)
$ErrorActionPreference='Stop'
. "$PSScriptRoot\Shipping\Manifest.ps1"
if(!$Archive){$Archive="$Destination\$ZipName"}
& "$PSScriptRoot\TestShipping.ps1" -Archive $Archive
$Network=[Net.NetworkInformation.IPGlobalProperties]::GetIPGlobalProperties()
if($Network.GetActiveUdpListeners().Port -contains 7777){throw 'UDP port 7777 is busy.'}
$Token=[guid]::NewGuid().ToString('N')
$Run="$Root\Saved\ShippingChecks\$Token"
[IO.Compression.ZipFile]::ExtractToDirectory((Get-Item -LiteralPath $Archive).FullName,"$Run\Extracted")
$Exe="$Run\Extracted\Voidmarch\$GameBinary"
$Peers=@{}
function Start-ShippingPeer([string]$Name,[string]$Mode){
    $User="$Run\$Name"
    $null=[IO.Directory]::CreateDirectory($User)
    $Flags='-game -NoSplash -unattended -NoSteam -nosound -RenderOffscreen -windowed -ResX=960 -ResY=540 -multihome=127.0.0.1 -VMLobbyLoopback'
    $Params="$Flags $Mode -UserDir=""$User"" -saveddirsuffix=$Token"
    $Peers[$Name]=Start-Process -FilePath $Exe -ArgumentList $Params -WindowStyle Hidden -PassThru
}
try {
    Start-ShippingPeer 'Captain' '-VMHostLAN'
    $Until=(Get-Date).AddSeconds(150)
    while(!($Network.GetActiveUdpListeners().Port -contains 7777)){
        if($Peers.Captain.HasExited -or (Get-Date) -gt $Until){throw 'Shipping host did not listen.'}
        Start-Sleep -Milliseconds 400
    }
    $Sockets=@(Get-NetUDPEndpoint -LocalPort 7777)
    if($Sockets.Count -ne 1 -or $Sockets[0].LocalAddress -ne '127.0.0.1' -or
        $Sockets[0].OwningProcess -ne $Peers.Captain.Id){throw 'Unexpected host binding, stopping.'}
    'Shipping host listening on loopback.'
    Start-ShippingPeer 'Visitor' '-VMJoinLAN=127.0.0.1'
    $Settings="$Run\Visitor\Saved_$Token\Config\Windows\GameUserSettings.ini"
    $Until=(Get-Date).AddSeconds(120)
    while(!(Test-Path -LiteralPath $Settings) -or !(Select-String -LiteralPath $Settings -Pattern '^GuestId=[0-9a-f]{32}$' -Quiet)){
        if($Peers.Visitor.HasExited -or $Peers.Captain.HasExited -or (Get-Date) -gt $Until){throw "Missing guest identity in $Run"}
        Start-Sleep -Milliseconds 500
    }
    Start-Sleep -Seconds 3
    if($Peers.Visitor.HasExited -or $Peers.Captain.HasExited){throw 'Peer exited after travel.'}
    'Shipping guest reached the client pawn and recorded an identity in the disposable profile.'
} finally {
    # Shipping omits the Development -seconds timer. Only stop processes
    # we started in this extracted copy, never an existing game or editor.
    foreach($Name in 'Visitor','Captain'){
        $Peer=$Peers[$Name]
        if($Peer -and !$Peer.HasExited){
            if(!$Peer.CloseMainWindow() -or !$Peer.WaitForExit(5000)) {
                if(!$Peer.HasExited){$Peer.Kill();$Peer.WaitForExit()}
            }
        }
    }
}

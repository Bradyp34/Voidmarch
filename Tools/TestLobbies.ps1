# Windows Development lobby replay. Uses two game processes at a time, all
# traffic on 127.0.0.1, dedicated discovery port 47838 and temporary profiles.
param(
    [string]$Game="$PSScriptRoot\..\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe",
    [ValidateRange(1024,65535)][int]$Port=17996,
    [switch]$Capture,
    [ValidateRange(800,4096)][int]$Width=1440,
    [ValidateRange(600,2160)][int]$Height=810
)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game=(Get-Item -LiteralPath $Game).FullName
$Token=[guid]::NewGuid().ToString('N')
$Run=Join-Path $Root "Saved\Lobbies\$Token"
if(Test-Path -LiteralPath $Run){throw "Occupied test directory $Run"}
$Common="-game -unattended -NoSplash -NoP4 -NoSteam -nosound -multihome=127.0.0.1 -VMLobbyCheck -VMLobbyLoopback -VMHostPort=$Port -saveddirsuffix=$Token"

function Start-LobbyPeer([string]$Role) {
    $User=Join-Path $Dir $Role
    [IO.Directory]::CreateDirectory($User) | Out-Null
    $View='-nullrhi'
    # Never require two graphics contexts on the same machine.
    if($Capture -and $Role -in 'public-guest','private-host'){
        $View="-RenderOffscreen -windowed -ForceRes -ResX=$Width -ResY=$Height -VMPictures"
    }
    $Network=if($Role.EndsWith('-host')){"-port=$Port"}else{''}
    $Flags="$Common $View $Network -VMLobbyTest=$Role -UserDir=""$User"" -abslog=""$User.log"""
    $Peers[$Role]=Start-Process -FilePath $Game -ArgumentList $Flags -WindowStyle Hidden -PassThru
}

function Wait-LobbyPeer([string]$Role,[switch]$Ready) {
    $File=Join-Path $Dir "$Role.log"
    $Deadline=[DateTime]::UtcNow.AddSeconds(165)
    $Peer=$Peers[$Role]
    while(!$Peer.HasExited) {
        if($Ready -and (Test-Path -LiteralPath $File) -and
            (Select-String -LiteralPath $File -SimpleMatch "VM LOBBY READY $Role" -Quiet)){return}
        if($Peers[$Owner].HasExited -and $Peers[$Owner].ExitCode -ne 0){throw "Host failed. See $Dir\$Owner.log"}
        if([DateTime]::UtcNow -gt $Deadline){throw "Lobby replay timed out. See $File"}
        Start-Sleep -Milliseconds 200
    }
    if($Ready -or $Peer.ExitCode -ne 0 -or !(Test-Path -LiteralPath $File) -or
        !(Select-String -LiteralPath $File -SimpleMatch "VM LOBBY PASS $Role" -Quiet) -or
        (Select-String -LiteralPath $File -Pattern 'VM LOBBY FAIL|Fatal error|Assertion failed|Unhandled Exception' -Quiet)){
        throw "Lobby replay failed. See $File"
    }
    (Select-String -LiteralPath $File -Pattern 'VM LOBBY (PASS|offline|private|rejected)').Line
}

foreach($Phase in 'public','private') {
    $Dir=Join-Path $Run $Phase
    $Owner="$Phase-host"
    $Peers=@{}
    try {
        Start-LobbyPeer $Owner
        Wait-LobbyPeer $Owner -Ready
        if($Phase -eq 'private'){
            # An explicit direct connection without a ticket must be denied.
            Start-LobbyPeer 'private-denied'
            Wait-LobbyPeer 'private-denied'
        }
        Start-LobbyPeer "$Phase-guest"
        Wait-LobbyPeer "$Phase-guest"
        Wait-LobbyPeer $Owner
        if($Phase -eq 'private' -and
            !(Select-String -LiteralPath "$Dir\$Owner.log" -SimpleMatch 'VM LOBBY rejected private admission' -Quiet)){
            throw "Missing server-side denial. Check $Dir\$Owner.log"
        }
    } finally {
        foreach($Peer in $Peers.Values){
            if(!$Peer.HasExited){$Peer.Kill(); $Peer.WaitForExit()}
            $Peer.Dispose()
        }
        $Invite=Join-Path $Dir 'Invite.tmp'
        if(Test-Path -LiteralPath $Invite){Remove-Item -LiteralPath $Invite}
    }
}
if($Capture){
    foreach($Photo in 'public\Public-list.png','public\Invite-entry.png','private\Private-host.png'){
        if(!(Test-Path -LiteralPath "$Run\$Photo")){throw "Missing screenshot $Run\$Photo"}
    }
    "Captured browser, keypad and host settings in $Run"
}
"Lobby checks passed on loopback. Profiles and logs in $Run"

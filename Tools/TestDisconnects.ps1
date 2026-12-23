# Development only. Each scenario uses three actual processes and fresh profiles.
param(
    [ValidateSet('Down','Open','Claim','Shop','Gate')][string[]]$Case=@('Down','Open','Claim','Shop','Gate'),
    [ValidateRange(1024,65535)][int]$Port=18018,
    [string]$GameExe="$PSScriptRoot\..\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe"
)
$ErrorActionPreference='Stop'
$Game=(Get-Item -LiteralPath $GameExe).FullName
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Run="$Root\Saved\Disconnects\$([guid]::NewGuid().ToString('N'))"
function Start-DisconnectPeer([string]$Role,[string]$Address){
    $Folder="$Dir\$Role"
    [IO.Directory]::CreateDirectory($Folder) | Out-Null
    $Flags="-game -nullrhi -nosound -unattended -NoSplash -NoP4 -NoSteam -multihome=127.0.0.1 -seconds=180 -VMSeed=481537"
    $Arguments="$Address $Flags -VMDisconnectCheck -VMCase=$Scenario -saveddirsuffix=$Token -UserDir=""$Folder"" -abslog=""$Dir\$Role.log"""
    $Peers[$Role]=Start-Process -FilePath $Game -ArgumentList $Arguments -WindowStyle Hidden -PassThru
}
function Confirm-DisconnectPeer([string]$Role,[string[]]$Checks){
    $Log="$Dir\$Role.log"
    $Peer=$Peers[$Role]
    if(!$Peer.WaitForExit(205000) -or $Peer.ExitCode -ne 0){
        throw "$Role timed out or failed. See $Log"
    }
    # UE 5.7 reports the intentional host quit at Error verbosity. Only accept
    # those notifications after the survivor has verified the next room.
    $Confirmed=Select-String -LiteralPath $Log -SimpleMatch 'VM DISCONNECT PASS survivor leg=' | Select-Object -First 1
    $Loss='LogNet: Error: UEngine::BroadcastNetworkFailure: FailureType = (FailureReceived, ErrorString = Host closed the connection\.|ConnectionLost, ErrorString = Your connection to the host has been lost\.), Driver = Name:GameNetDriver '
    foreach($Issue in Select-String -LiteralPath $Log -Pattern 'Fatal error|Log\w+: Error:|Assertion failed|Unhandled Exception|VM DISCONNECT FAIL'){
        if($Role -eq 'survivor' -and $Confirmed -and $Issue.LineNumber -gt $Confirmed.LineNumber -and $Issue.Line -match $Loss){continue}
        throw "$Role reported an error at line $($Issue.LineNumber). See $Log"
    }
    foreach($Check in $Checks){
        if(@(Select-String -LiteralPath $Log -SimpleMatch $Check).Count -ne 1){
            throw "Expected exactly one '$Check' in $Log"
        }
    }
}

foreach($Scenario in $Case){
    $Token=[guid]::NewGuid().ToString('N')
    $Dir="$Run\$Scenario"
    $Peers=@{}
    try {
        Start-DisconnectPeer host "/Game/Maps/Relay?listen -port=$Port"
        $Limit=(Get-Date).AddSeconds(120)
        while(!(Test-Path -LiteralPath "$Dir\host.log") -or
            !(Select-String -LiteralPath "$Dir\host.log" -Pattern "listening on (port |127\.0\.0\.1:)$Port\b" -Quiet)){
            if($Peers.host.HasExited -or (Get-Date) -gt $Limit){throw "No listener. See $Dir\host.log"}
            Start-Sleep -Milliseconds 250
        }
        Start-DisconnectPeer survivor "127.0.0.1:$Port"
        Start-DisconnectPeer departing "127.0.0.1:$Port -VMDeparting"
        Confirm-DisconnectPeer departing "VM DISCONNECT PASS departing $Scenario"
        $Stage=switch($Scenario){'Down'{1} 'Open'{2} 'Claim'{2} default{3}}
        $Cancelled=[int]($Scenario -eq 'Down')
        Confirm-DisconnectPeer host @(
            'VM GUEST LEFT',
            "VM GUEST LEFT crew=2 stage=$Stage cancelled=$Cancelled",
            "VM DISCONNECT PASS host $Scenario"
        )
        Confirm-DisconnectPeer survivor @(
            'VM DISCONNECT PASS survivor',
            'VM DISCONNECT PASS host lost, title notice, join, back and play'
        )
        if(!(Test-Path -LiteralPath "$Dir\host\Saved_$Token\SaveGames\Voidmarch_1.sav")){
            throw "Host checkpoint missing from isolated directory $Dir"
        }
        foreach($Role in 'departing','survivor'){
            if((Test-Path -LiteralPath "$Dir\$Role\Saved_$Token\SaveGames\Voidmarch_1.sav") -and
                !(Select-String -LiteralPath "$Dir\$Role.log" -SimpleMatch 'VM PERSONAL PASS guest archive without host checkpoint' -Quiet)){
                throw "Unexpected guest checkpoint in $Dir\$Role"
            }
        }
        Select-String -LiteralPath "$Dir\host.log" -SimpleMatch 'VM DISCONNECT PASS host' | ForEach-Object { $_.Line }
    } finally {
        foreach($Peer in $Peers.Values){if(!$Peer.HasExited){$Peer.Kill()}}
    }
}
"Passed $($Case.Count) disconnect case(s), including host quit. Logs and saves in $Run"

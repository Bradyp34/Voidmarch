# The same guest user directory is reused only inside this test.
param([switch]$Packaged,[ValidateRange(1024,65535)][int]$Port=17994)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Dir="$Root\Saved\Finishes\$([guid]::NewGuid().ToString('N'))"
$Game="$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe"
$Project=''
if(!$Packaged){
    $Game=& "$PSScriptRoot\FindUnreal.ps1" -Tool Commandlet
    $Project="""$Root\Voidmarch.uproject"" "
}
$Peers=@{}
function Start-FinishPeer([string]$Role,[string]$Address){
    $Folder=if($Role -eq 'host'){'host'}else{'guest'}
    [IO.Directory]::CreateDirectory("$Dir\$Folder") | Out-Null
    $Flags='-game -nullrhi -nosound -unattended -NoSplash -NoP4 -NoSteam -multihome=127.0.0.1 -VMNetCheck -VMFinishCheck -seconds=210'
    $Arguments="$Project$Address $Flags -UserDir=""$Dir\$Folder"" -abslog=""$Dir\$Role.log"""
    $Peers[$Role]=Start-Process -FilePath $Game -ArgumentList $Arguments -PassThru -WindowStyle Hidden
}
function Confirm-FinishPeer([string]$Role,[string[]]$Checks){
    $Peer=$Peers[$Role]
    $Log="$Dir\$Role.log"
    if(!$Peer.WaitForExit(240000) -or $Peer.ExitCode -ne 0 -or
        (Select-String -LiteralPath $Log -Pattern 'Fatal error|Error:|Assertion failed|Unhandled Exception' -Quiet)){
        throw "$Role failed or timed out. See $Log"
    }
    foreach($Check in $Checks){
        if(!(Select-String -LiteralPath $Log -SimpleMatch "VM FINISH PASS $Check" -Quiet)){
            throw "Missing $Check. See $Log"
        }
    }
}
try {
    Start-FinishPeer host "/Game/Maps/Relay?listen -port=$Port"
    $Limit=(Get-Date).AddSeconds(120)
    while(!(Test-Path -LiteralPath "$Dir\host.log") -or
        !(Select-String -LiteralPath "$Dir\host.log" -Pattern "listening on (port |127\.0\.0\.1:)$Port\b|Load map complete /Game/Maps/Relay" -Quiet)){
        if($Peers.host.HasExited -or (Get-Date) -gt $Limit){throw "Host did not start. See $Dir\host.log"}
        Start-Sleep -Milliseconds 500
    }
    Start-FinishPeer guest "127.0.0.1:$Port"
    Confirm-FinishPeer guest 'guest equipped host=1 guest=2'
    Start-FinishPeer returning "127.0.0.1:$Port -VMReturningGuest"
    Confirm-FinishPeer returning @('guest rejoined host=1 guest=2 wipe=2','guest personal damage and owner-only down report')
    Confirm-FinishPeer host @('host equipped host=1 guest=2','host rejoined host=1 guest=2 wipe=2',
        'host personal damage and owner-only down report')
    foreach($Role in 'host','returning'){
        if(!(Select-String -LiteralPath "$Dir\$Role.log" -SimpleMatch 'VM PERSONAL PASS' -Quiet)){
            throw "Missing personal loadout verification in $Role"
        }
    }
    "Independent operators, guns, abilities, finishes, balances and guest rejoin passed."
    "Both peers confirmed the selected finishes, shared loadouts and personal damage after a wipe."
    "The guest received only their own down report. Logs in $Dir"
} finally {
    foreach($Peer in $Peers.Values){if(!$Peer.HasExited){$Peer.Kill()}}
}

# Packaged Development. Only the per-role directories survive between launches.
param(
    [string]$Game="$PSScriptRoot\..\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe",
    [ValidateRange(1024,65535)][int]$Port=17997
)
$ErrorActionPreference='Stop'
$Game=(Get-Item -LiteralPath $Game).FullName
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Token=[guid]::NewGuid().ToString('N')
$Dir="$Root\Saved\Rejoin\$Token"
$Slot="$Dir\P0\Saved_$Token\SaveGames\Voidmarch_1.sav"
$Ids=@{}
$Flags="-game -nullrhi -nosound -unattended -NoSplash -NoP4 -NoSteam -forcelogflush -multihome=127.0.0.1 -VMRejoin -VMSeed=481537 -saveddirsuffix=$Token -seconds=180"

function Wait-RejoinMarker([string]$Text){
    $Limit=[DateTime]::UtcNow.AddSeconds(75)
    while(!(Test-Path -LiteralPath $ServerLog) -or !(Select-String -LiteralPath $ServerLog -SimpleMatch $Text -Quiet)){
        if([DateTime]::UtcNow -gt $Limit -or ($Peers.Values | Where-Object { $_.HasExited })){
            throw "Missing '$Text'. Inspect $Dir\$Phase-*.log"
        }
        Start-Sleep -Milliseconds 150
    }
}

function Invoke-RejoinSession([string]$Phase,[string]$Order,[switch]$Unchanged){
    $Peers=@{}
    $ServerLog="$Dir\$Phase-0.log"
    if($Unchanged){$Before=(Get-FileHash -LiteralPath $Slot).Hash}
    try {
        $Count=0
        foreach($Role in ('0'+$Order).ToCharArray()){
            $Id=[string]$Role
            $User="$Dir\P$Id"
            [IO.Directory]::CreateDirectory($User) | Out-Null
            $Address=if($Id -eq '0'){"/Game/Maps/Relay?listen -port=$Port"}else{"127.0.0.1:$Port"}
            $Log="$Dir\$Phase-$Id.log"
            $Arguments="$Address $Flags -VMPhase=$Phase -VMOrder=$Order -VMRole=$Id -UserDir=""$User"" -abslog=""$Log"""
            $Peers[$Id]=Start-Process -FilePath $Game -ArgumentList $Arguments -PassThru -WindowStyle Hidden
            if($Id -eq '0'){Wait-RejoinMarker "VM REJOIN READY $Phase role=0"}
            else {
                $Count++
                if($Count -lt $Order.Length){Wait-RejoinMarker "VM REJOIN ARRIVED $Count"}
            }
        }
        $Limit=[DateTime]::UtcNow.AddSeconds(75)
        while($Peers.Values | Where-Object { !$_.HasExited }){
            if([DateTime]::UtcNow -gt $Limit -or ($Peers.Values | Where-Object { $_.HasExited -and $_.ExitCode -ne 0 })){
                throw "Failure or timeout. Inspect $Dir\$Phase-*.log"
            }
            Start-Sleep -Milliseconds 200
        }
        foreach($Id in $Peers.Keys){
            $Log="$Dir\$Phase-$Id.log"
            if($Peers[$Id].ExitCode -ne 0 -or !(Select-String -LiteralPath $Log -SimpleMatch "VM REJOIN PASS $Phase role=$Id" -Quiet) -or
                (Select-String -LiteralPath $Log -Pattern 'VM REJOIN FAIL|Fatal error|Error:|Assertion failed|Unhandled Exception' -Quiet)){
                throw "Failed $Phase role $Id. Inspect $Log"
            }
            if($Id -eq '0'){continue}
            $Config="$Dir\P$Id\Saved_$Token\Config\Windows\GameUserSettings.ini"
            $Entry=Select-String -LiteralPath $Config -Pattern '^GuestId=([a-f0-9]{32})\s*$'
            if(!$Entry){throw "Missing persistent guest identity. Inspect $Config"}
            $Identity=$Entry.Matches[0].Groups[1].Value
            if($Ids.ContainsKey($Id)){
                if($Identity -ne $Ids[$Id]){throw "Profile changed for role $Id"}
            }elseif($Ids.ContainsValue($Identity)){throw "Duplicate identity for role $Id"}
            else{$Ids[$Id]=$Identity}
        }
        if(!(Test-Path -LiteralPath $Slot)){throw "No host checkpoint at $Slot"}
        if($Unchanged -and (Get-FileHash -LiteralPath $Slot).Hash -ne $Before){throw "Host checkpoint changed during $Phase"}
        (Select-String -LiteralPath $ServerLog -Pattern 'VM REJOIN (VERIFIED|PASS)').Line
    } finally {
        foreach($Peer in $Peers.Values){if(!$Peer.HasExited){$Peer.Kill(); $Peer.WaitForExit()}}
    }
}

Invoke-RejoinSession seed 123
Invoke-RejoinSession cancel 31 -Unchanged
Invoke-RejoinSession full 321
Invoke-RejoinSession new 4 -Unchanged
Invoke-RejoinSession subset 13
Invoke-RejoinSession excluded 2 -Unchanged
Invoke-RejoinSession survivors 31
"Rejoin checks passed on one PC. Seven sessions, 21 processes. Logs in $Dir"

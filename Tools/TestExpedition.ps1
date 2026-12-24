# Packaged Windows Development. Each session exits both processes before the next.
param(
    [string]$Game="$PSScriptRoot\..\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe",
    [ValidateRange(1024,65535)][int]$Port=17998
)
$ErrorActionPreference='Stop'
$Game=(Get-Item -LiteralPath $Game).FullName
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Token=[guid]::NewGuid().ToString('N')
$Run="$Root\Saved\Expedition\$Token"
if(Test-Path -LiteralPath $Run){throw "Occupied test directory $Run"}
$Flags="-game -nullrhi -nosound -unattended -NoSplash -NoP4 -NoSteam -multihome=127.0.0.1 -VMExpeditionCheck -VMSeed=481537 -saveddirsuffix=$Token -seconds=180"
foreach($Role in 'host','guest'){
    [IO.Directory]::CreateDirectory("$Run\$Role") | Out-Null
}
function Invoke-ExpeditionSession([string]$Phase,[int]$Decisions,[int]$Pushes){
    $Peers=@{}
    try {
        foreach($Role in 'host','guest'){
            $Log="$Run\$Phase-$Role.log"
            $Address=if($Role -eq 'host'){"/Game/Maps/Relay?listen -port=$Port"}else{"127.0.0.1:$Port"}
            $Options="$Address $Flags -VMPhase=$Phase -UserDir=""$Run\$Role"" -abslog=""$Log"""
            $Peers[$Role]=Start-Process -FilePath $Game -ArgumentList $Options -PassThru -WindowStyle Hidden
            if($Role -eq 'host'){
                $Deadline=[DateTime]::UtcNow.AddSeconds(120)
                while(!(Test-Path -LiteralPath $Log) -or
                    !(Select-String -LiteralPath $Log -SimpleMatch "VM EXPEDITION READY $Phase host" -Quiet)){
                    if($Peers.host.HasExited -or [DateTime]::UtcNow -gt $Deadline){throw "No host. Check $Log"}
                    Start-Sleep -Milliseconds 200
                }
            }
        }
        $Deadline=[DateTime]::UtcNow.AddSeconds(120)
        while($Peers.Values | Where-Object { !$_.HasExited }){
            if([DateTime]::UtcNow -gt $Deadline -or ($Peers.Values | Where-Object { $_.HasExited -and $_.ExitCode -ne 0 })){
                throw "Failure or timeout. Inspect $Run\$Phase-*.log"
            }
            Start-Sleep -Milliseconds 200
        }
        foreach($Role in 'host','guest'){
            $Log="$Run\$Phase-$Role.log"
            if($Peers[$Role].ExitCode -ne 0 -or
                @(Select-String -LiteralPath $Log -SimpleMatch "VM EXPEDITION PASS $Phase $Role").Count -ne 1 -or
                (Select-String -LiteralPath $Log -Pattern 'VM EXPEDITION FAIL|Fatal error|Error:|Assertion failed|Unhandled Exception' -Quiet)){
                throw "Failed $Role. Inspect $Log"
            }
            $Slot="$Run\$Role\Saved_$Token\SaveGames\Voidmarch_1.sav"
            if($Role -eq 'host' -and !(Test-Path -LiteralPath $Slot)){throw "Missing host checkpoint in $Run"}
            if($Role -ne 'host' -and (Test-Path -LiteralPath $Slot) -and
                !(Select-String -LiteralPath $Log -SimpleMatch 'VM PERSONAL PASS guest archive without host checkpoint' -Quiet)){
                throw "Guest save not verified as personal in $Run"
            }
            (Select-String -LiteralPath $Log -Pattern 'VM EXPEDITION (PASS|PUSH|FINAL)').Line
        }
        if(@(Select-String -LiteralPath "$Run\$Phase-host.log" -SimpleMatch 'VM EXPEDITION PUSH').Count -ne $Pushes -or
            @(Select-String -LiteralPath "$Run\$Phase-host.log" -Pattern 'VM EXPEDITION FINAL world=\d+ leg=6 danger=[012]').Count -ne $Decisions -or
            @(Select-String -LiteralPath "$Run\$Phase-guest.log" -SimpleMatch 'VM EXPEDITION GUEST REQUEST').Count -ne $Decisions){
            throw "Unexpected gate count in $Run\$Phase-*.log"
        }
    } finally {
        foreach($Peer in $Peers.Values){
            if(!$Peer.HasExited){$Peer.Kill(); $Peer.WaitForExit()}
            $Peer.Dispose()
        }
    }
}

Invoke-ExpeditionSession push 3 3
Invoke-ExpeditionSession wipe 0 0
Invoke-ExpeditionSession extract 2 1
"Expedition checks passed on loopback. Three sessions and six processes. Private logs and profiles in $Run"

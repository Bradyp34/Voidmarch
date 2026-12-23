# Exercise the packaged serializers in two different Development builds.
# All paths used for game data are generated here, including the old slot.
param(
    [string]$LegacyExe="$PSScriptRoot\..\Play\VOID-28\Voidmarch\Voidmarch\Binaries\Win64\Voidmarch.exe",
    [string]$GameExe="$PSScriptRoot\..\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe",
    [switch]$PrepareOnly
)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$LegacyExe=(Get-Item -LiteralPath $LegacyExe).FullName
if(!$PrepareOnly){$GameExe=(Get-Item -LiteralPath $GameExe).FullName}
$Token=[guid]::NewGuid().ToString('N')
$Run="$Root\Saved\ProfileUpgrade\$Token"
$Old="$Run\Previous"
$New="$Run\Upgrade"
$RelativeSlot="Saved_$Token\SaveGames\Voidmarch_1.sav"
$SourceSlot="$Old\$RelativeSlot"
$TargetSlot="$New\$RelativeSlot"
if(Test-Path -LiteralPath $Run){throw "Unexpected existing working directory $Run"}
[IO.Directory]::CreateDirectory($Old) | Out-Null

function Invoke-ProfileGame([string]$Exe,[string]$Folder,[string]$Name,[string]$Commands,[int]$Seconds){
    $Log="$Run\$Name.log"
    $Flags="-game -nullrhi -nosound -unattended -NoSplash -NoP4 -NoSteam -VMSeed=481537 -benchmark -FPS=60 -seconds=$Seconds"
    $Arguments="$Flags -UserDir=""$Folder"" -saveddirsuffix=$Token -abslog=""$Log"" -ExecCmds=""$Commands"""
    $Peer=Start-Process -FilePath $Exe -ArgumentList $Arguments -WindowStyle Hidden -PassThru
    if(!$Peer.WaitForExit(180000)){$Peer.Kill(); throw "Timed out. See $Log"}
    if($Peer.ExitCode -ne 0 -or !(Test-Path -LiteralPath $Log) -or
        (Select-String -LiteralPath $Log -Pattern 'Fatal error|Error:|Assertion failed|Unhandled Exception' -Quiet)){
        throw "$Name failed with exit code $($Peer.ExitCode). See $Log"
    }
    Get-Content -LiteralPath $Log -Raw
}

function Confirm-ProfileState([string]$Text,[int]$ExpectedKits,[string]$Name){
    $Kits=[regex]::Matches($Text,'(?im)\.Kit = \([^\r\n]*\bCoat=2,')
    if($Kits.Count -ne $ExpectedKits -or $Text -notmatch '\.Run = \([^\r\n]*\bCoatMask=5,[^\r\n]*\bPoints=2,[^\r\n]*\bCanResume=False'){
        throw "Unexpected finish, ownership, points or checkpoint. See $Run\$Name.log"
    }
}

# Seed points only. Buy Ice glass with the normal Archive action, then
# deploy to Earth. Enemies defeat the idle operator in the opening room.
$Inspect='getall VMState Run,getall VMPilot Kit'
$Launch='BugItGo 360 0 92 0 0 0,Walk,ke VMPilot Act 14 0 ()'
$Setup="set VMState Run (Points=3),BugItGo 500 -369 92 0 0 0,Walk,ke VMPilot Act 13 401 (),$Inspect,$Launch"
$Before=Invoke-ProfileGame $LegacyExe $Old 'Previous' $Setup 90
Confirm-ProfileState $Before 1 'Previous'
$Raw=[Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($SourceSlot))
$Summary=[regex]::Match($Raw,'Earth    /    Lost    /    0 kills    /    \d\d:\d\d').Value
if(!$Summary -or !$Raw.StartsWith('GVAS') -or $Raw -notmatch 'History\x00' -or $Raw -match 'Debriefs\x00'){
    throw "Expected an original summary-only save. See $Run\Previous.log"
}
"Previous build recorded '$Summary'. Source preserved at $SourceSlot"
if($PrepareOnly){return}

# Work on a copy only. Attempt to equip locked Orchid, then deploy as Mender.
[IO.Directory]::CreateDirectory((Split-Path -Parent $TargetSlot)) | Out-Null
Copy-Item -LiteralPath $SourceSlot -Destination $TargetSlot
$Read="getall VMState History,$Inspect"
$Actions="BugItGo 8 -782 92 0 0 0,Walk,ke VMPilot Act 11 107 (),getall VMPilot Kit,ke VMPilot Act 11 1 ()"
$After=Invoke-ProfileGame $GameExe $New 'Upgrade' "$Read,$Actions,$Launch" 90
Confirm-ProfileState $After 2 'Upgrade'
$Escaped=[regex]::Escape($Summary)
if($After -notmatch "\s0:\s+\(Summary=.?$Escaped" -or $After -notmatch 'VM DEPLOY planet=0 seed=481537 leg=1'){
    throw "Previous summary missing or deployment failed. See $Run\Upgrade.log"
}

# A new process proves the mixed history and finish were written to disk.
$Again=Invoke-ProfileGame $GameExe $New 'Reload' $Read 2
Confirm-ProfileState $Again 1 'Reload'
$Rows=[regex]::Matches($Again,'(?im)\s\d+:\s+\(Summary=[^\r\n]+')
if($Rows.Count -ne 2 -or $Rows[0].Value -notmatch 'Earth.*Lost.*No gates chosen.*Mender.*Ice glass.*Spore needler' -or
    $Rows[1].Value -notmatch "\s1:\s+\(Summary=.?$Escaped" -or $Rows[1].Value -match 'No gates chosen|Suit=|Gear='){
    throw "Unexpected new or legacy record. See $Run\Reload.log"
}
"Profile upgrade passed. Confirmed Ice glass, locked Orchid, the original summary and the new Mender debrief after restart. Logs in $Run"

# A reproducible legacy fixture from the previous Development executable.
# The two processes use separate fresh folders. The new process runs under
# -VMVerify so it cannot read or write the player's normal profile.
param(
    [Parameter(Mandatory)][string]$LegacyExe,
    [string]$GameExe="$PSScriptRoot\..\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe",
    [switch]$PrepareOnly,
    [switch]$VersionOne,
    [switch]$VersionTwo,
    [switch]$VersionThree,
    [switch]$EchoBuild,
    [switch]$BeforeReports,
    [switch]$BeforeCores,
    [switch]$BeforeBlades,
    [switch]$BeforeDestinations,
    [switch]$BeforeEvolutions,
    [switch]$BeforeAwakening,
    [switch]$BeforeMastery
)
$ErrorActionPreference='Stop'
if(@($VersionOne,$VersionTwo,$VersionThree,$EchoBuild,$BeforeReports,$BeforeCores,$BeforeBlades,$BeforeDestinations,$BeforeEvolutions,$BeforeAwakening,$BeforeMastery).Where({$_}).Count -gt 1){throw 'Select a single previous save version.'}
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Token=[guid]::NewGuid().ToString('N')
$Run="$Root\Saved\CheckpointUpgrade\$Token"
if(Test-Path -LiteralPath $Run){throw "Unexpected existing working directory $Run"}

function Invoke-CheckpointGame([string]$Exe,[string]$Name,[string]$Extra){
    $Log="$Run\$Name.log"
    $Dir="$Run\$Name"
    [IO.Directory]::CreateDirectory($Dir) | Out-Null
    $Flags="-game -nullrhi -nosound -unattended -NoSplash -NoP4 -NoSteam -VMSeed=481537 -benchmark -FPS=60 -seconds=4"
    $ArgsLine="$Flags -UserDir=""$Dir"" -saveddirsuffix=$Token -abslog=""$Log"" $Extra"
    $Peer=Start-Process -FilePath (Get-Item -LiteralPath $Exe).FullName -ArgumentList $ArgsLine -WindowStyle Hidden -PassThru
    if(!$Peer.WaitForExit(120000)){$Peer.Kill(); throw "Timed out. See $Log"}
    if($Peer.ExitCode -ne 0 -or !(Test-Path -LiteralPath $Log) -or
        (Select-String -LiteralPath $Log -Pattern 'Fatal error|Error:|Assertion failed|Unhandled Exception' -Quiet)){
        throw "$Name failed with exit code $($Peer.ExitCode). See $Log"
    }
    Get-Content -LiteralPath $Log -Raw
}

# Start in Reward with the sole pilot's claim complete. The old server
# advances to Gate on its own and snapshots the real participant, timers,
# inventory and floor item. Schema 2 also carries the first Earth push.
# A v3 or v4 profile resuming a pre-v3 expedition legitimately carries VisitVersion=0.
$HasPaths=$BeforeEvolutions -or $BeforeAwakening -or $BeforeMastery
$HasStake=$VersionTwo -or $VersionThree -or $EchoBuild -or $BeforeReports -or $BeforeCores -or $BeforeBlades -or $BeforeDestinations -or $HasPaths
$Progress=if($HasStake){'Furthest=2,ClearMask=1,Stake=3,Pushes=1,PriorKills=118,PriorSeconds=443'}else{'Furthest=1'}
$EchoKit=if($BeforeBlades){',EchoBank=12,Echoes=8,DamageDone=1500,Output=(Gun=740,Melee=160,Ordnance=600,Cores=1,CoreDamage=240)'}elseif($BeforeCores){',EchoBank=12,Echoes=8,DamageDone=1500,Output=(Gun=900,Ordnance=600)'}elseif($BeforeReports){',EchoBank=12,Echoes=8,DamageDone=1500'}elseif($EchoBuild){',EchoBank=12,Echoes=8'}else{''}
if($BeforeDestinations){$Progress+=',VisitVersion=6,ChoiceBits=520'}
if($HasPaths){
    # 481537 takes Earth, Mars, Europa, the Belt, Neptune and the Ruins.
    $Progress+=',VisitVersion=7,Itinerary=5849888,Visited=5,Conquered=1,ChoiceBits=520'
    $EchoKit+=',Path=1,Rank=2'
    if($BeforeAwakening -or $BeforeMastery){$EchoKit+=',Evolution=2'}
    if($BeforeMastery){$EchoKit+=',Awakened=5,Insights=9'}
}
$Route=if($BeforeDestinations -or $HasPaths){1}else{4}
$Commands=@(
    "set VMState Run (Stage=2,Serial=2,Seed=481537,World=1,$Progress,Leg=5,Route=$Route,Kills=17)",
    'set VMState Drops ((Pos=(X=215,Y=0,Z=0),ID=73,Gun=1,Mod=2,Tier=3,Ammo=5))',
    "set VMPilot Kit (Op=1,Gun=2,Ammo=3,Relics=17,Money=137,HP=93,Claimed=True$EchoKit)",
    'set VMPilot Skill 12','set VMPilot Grenade 8','set VMPilot Buff 4'
)
[IO.Directory]::CreateDirectory($Run) | Out-Null
$Commands | Set-Content -Encoding ascii -LiteralPath "$Run\Fixture.txt"
$Binaries=(Get-Item -LiteralPath $LegacyExe).Directory.Parent.FullName
$Fixture=[IO.Path]::GetRelativePath($Binaries,"$Run\Fixture.txt")
if([IO.Path]::IsPathRooted($Fixture) -or $Fixture -match '\s'){
    throw 'Place the archived build under Play in a folder without spaces so Unreal can resolve its relative exec file.'
}
$null=Invoke-CheckpointGame $LegacyExe 'Legacy' "-Exec=""$Fixture"""
$Source="$Run\Legacy\Saved_$Token\SaveGames\Voidmarch_1.sav"
$Bytes=[IO.File]::ReadAllBytes($Source)
$Raw=[Text.Encoding]::ASCII.GetString($Bytes)
if($VersionOne -or $HasStake){
    $Schema=if($BeforeMastery){7}elseif($BeforeAwakening){6}elseif($BeforeEvolutions){5}elseif($EchoBuild -or $BeforeReports -or $BeforeCores -or $BeforeBlades -or $BeforeDestinations){4}elseif($VersionThree){3}elseif($VersionTwo){2}else{1}
    if($Bytes.Length -le 20 -or !$Raw.StartsWith('VMCP') -or [BitConverter]::ToUInt32($Bytes,4) -ne $Schema -or
        $Raw.Substring(16,4) -cne 'GVAS' -or ($Schema -lt 3 -and $Raw -match 'VisitVersion\x00')){
        throw "Expected a version $Schema checkpoint. See $Run\Legacy.log"
    }
    # A default-valued junction is omitted from some saves. Check the kit fields we set.
    if($BeforeMastery -and ($Raw -notmatch 'Awakened\x00' -or $Raw -notmatch 'Insights\x00')){
        throw 'Use the VOID-81 build with an awakened relic and unspent insight.'
    }
    if($BeforeAwakening -and ($Raw -notmatch 'Evolution\x00' -or $Raw -match 'Awakened\x00')){
        throw 'Use the VOID-80 build to generate an expedition with an evolved path and passive relics.'
    }
    if($BeforeEvolutions -and ($Raw -notmatch 'Itinerary\x00' -or $Raw -match 'Evolution\x00')){
        throw 'Use the VOID-78 build to generate an expedition with an unevolved rank 2 path.'
    }
    if($BeforeDestinations -and ($Raw -notmatch 'VisitVersion\x00' -or $Raw -match 'Itinerary\x00')){
        throw 'Use the VOID-77 build to generate a six-room linear expedition.'
    }
    if($BeforeBlades -and ($Raw -notmatch 'CoreDamage\x00' -or $Raw -notmatch 'Melee\x00' -or $Raw -match 'BladeDamage\x00')){
        throw 'Use the VOID-74 package to generate a checkpoint with core and melee damage.'
    }
    if($BeforeCores -and ($Raw -notmatch 'Output\x00' -or $Raw -notmatch 'Ordnance\x00' -or $Raw -match 'CoreDamage\x00')){
        throw 'Use the VOID-72 package to generate a checkpoint with a run report.'
    }
    if($BeforeReports -and ($Raw -notmatch 'EchoBank\x00' -or $Raw -notmatch 'DamageDone\x00' -or $Raw -match 'Output\x00')){
        throw 'Use the VOID-71 package to generate a checkpoint with damage before source tracking.'
    }
    if($EchoBuild -and ($Raw -notmatch 'EchoBank\x00' -or $Raw -notmatch 'Echoes\x00' -or $Raw -match 'Junction\x00')){
        throw 'Use the pre-junction Echo vaults build to generate this fixture.'
    }
}elseif(!$Raw.StartsWith('GVAS') -or $Raw -match '(Path|Rank|Debriefs)\x00'){
    throw "Expected an unversioned v0.1.0 checkpoint. See $Run\Legacy.log"
}
if($Raw -notmatch 'Captain\x00' -or $Raw -notmatch 'Timers\x00' -or $Raw -notmatch 'Field\x00'){
    throw "Expected a complete host checkpoint. See $Run\Legacy.log"
}
"Legacy checkpoint generated at $Source"
if($PrepareOnly){return}

$Target="$Run\Candidate\Saved_$Token\CheckpointTests\Legacy.gvas"
[IO.Directory]::CreateDirectory((Split-Path -Parent $Target)) | Out-Null
Copy-Item -LiteralPath $Source -Destination $Target
$Checks='-VMVerify -VMCheckpointFixture'
if($HasStake){$Checks+=' -VMCheckpointV2'}
if($BeforeDestinations){$Checks+=' -VMCheckpointLinear'}
if($HasPaths){$Checks+=' -VMCheckpointPaths'}
if($BeforeAwakening -or $BeforeMastery){$Checks+=' -VMCheckpointEvolved'}
if($BeforeMastery){$Checks+=' -VMCheckpointAwake'}
$Result=Invoke-CheckpointGame $GameExe 'Candidate' $Checks
if($Result -notmatch 'VM CHECKPOINT LEGACY PASS'){throw "Checkpoint upgrade failed. See $Run\Candidate.log"}
if((Get-FileHash -LiteralPath $Source).Hash -ne (Get-FileHash -LiteralPath $Target).Hash){
    throw 'The legacy fixture changed during verification.'
}
"Verified the original encounters, gate, host, kit, timers, pickup and expedition progress. Logs in $Run"

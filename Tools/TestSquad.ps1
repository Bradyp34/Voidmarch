# Short two-process connection check confined to the loopback interface.
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
[IO.Directory]::CreateDirectory("$Root\Saved") | Out-Null
[IO.Directory]::CreateDirectory("$Root\Verification") | Out-Null
$Game="$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe"
$Stamp=Get-Date -Format 'yyyyMMdd-HHmmss-fff'
$ServerLog="$Root\Saved\Host-$Stamp.log"
$ClientLog="$Root\Saved\Guest-$Stamp.log"
$Flags='-game -nullrhi -nosound -NoSplash -unattended -NoP4 -multihome=127.0.0.1 -NoSteam -VMNetCheck -VMSeed=481537'
$Server=Start-Process -FilePath $Game -ArgumentList "/Game/Maps/Relay?listen -port=17991 -seconds=45 $Flags -UserDir=""$Root\Saved\SquadHost"" -abslog=""$ServerLog""" -WindowStyle Hidden -PassThru
$Limit=(Get-Date).AddSeconds(150)
while(!(Test-Path $ServerLog) -or !(Select-String -Path $ServerLog -Pattern 'listening on port 17991|listening on 127.0.0.1:17991|Load map complete /Game/Maps/Relay' -Quiet)){
    if($Server.HasExited -or (Get-Date) -gt $Limit){throw "Host did not start, see $ServerLog"}
    Start-Sleep 1
}
$Guest=Start-Process -FilePath $Game -ArgumentList "127.0.0.1:17991 -seconds=35 $Flags -UserDir=""$Root\Saved\SquadGuest"" -abslog=""$ClientLog""" -WindowStyle Hidden -PassThru
if(!$Guest.WaitForExit(150000) -or !$Server.WaitForExit(150000)){throw "Squad check timed out. Inspect $ClientLog and $ServerLog"}
if($Guest.ExitCode -or $Server.ExitCode -or (Select-String -Path $ClientLog,$ServerLog -Pattern 'Fatal error|Error:|VM (VIEW|SQUAD|CREW|ECHO|JUNCTION|CONVERSION|PAIR|REACTION|FOLLOW|CROWN|HIT|TRAIT|CORE|BLADE|RUPTURE|AWAKE|MASTERY|EVADE|LINK|REDLINE) FAIL' -Quiet)){
    throw "Squad check reported errors. Inspect $ClientLog and $ServerLog"
}
foreach($Marker in 'Join succeeded','VM VIEW PASS host','VM SQUAD PASS host','VM DASH PASS host','VM CREW PASS','VM CACHE PASS host','VM ECHO PASS host'){
    if(!(Select-String -Path $ServerLog -SimpleMatch $Marker -Quiet)){throw "Missing '$Marker' in $ServerLog"}
}
foreach($Marker in 'VM VIEW PASS guest','VM SQUAD PASS client','VM CACHE PASS guest','VM INSPECT PASS guest','VM ECHO PASS guest'){
    if(!(Select-String -Path $ClientLog -SimpleMatch $Marker -Quiet)){throw "Missing '$Marker' in $ClientLog"}
}
$Layouts=Select-String -Path $ClientLog,$ServerLog -Pattern 'VM SQUAD PASS .* layout (-?\d+)' |
    ForEach-Object { $_.Matches[0].Groups[1].Value }
if($Layouts.Count -ne 2 -or $Layouts[0] -ne $Layouts[1]){throw "Expected one matching layout per process. Inspect $ClientLog and $ServerLog"}
$Trials=Select-String -Path $ClientLog,$ServerLog -Pattern 'VM ECHO PASS .* distinct trials (\d+/\d+)' |
    ForEach-Object { $_.Matches[0].Groups[1].Value }
if($Trials.Count -ne 2 -or $Trials[0] -ne $Trials[1]){throw "Expected matching trial IDs on both peers. Inspect $ClientLog and $ServerLog"}
$Arena=$null
foreach($Route in 0..2){
    $Expected=$null
    foreach($Peer in 'host','guest'){
        $Log=if($Peer -eq 'host'){$ServerLog}else{$ClientLog}
        $Shield=@(1,2,0)[$Route]
        $Storm=2-$Shield
        $Ballot="VM JUNCTION VOTE $Peer route=$Route shelter=$Shield overload=$Storm needed=2"
        if(!(Select-String -LiteralPath $Log -SimpleMatch $Ballot -Quiet)){throw "Expected '$Ballot' in $Log"}
        $Pattern="VM JUNCTION PASS $Peer route=$Route (seed=-?\d+ layout=-?\d+ boss=\d+) slot=-?\d+ kind=-?\d+ item=-?\d+ level=\d+"
        $Results=@(Select-String -LiteralPath $Log -Pattern $Pattern)
        if($Results.Count -ne 1){throw "Expected one junction result for route $Route in $Log"}
        $Hit=$Results[0].Matches[0]
        $Signature=$Hit.Value.Substring($Hit.Groups[1].Index-$Hit.Index)
        if($Expected -and $Expected -ne $Signature){throw "Host and guest disagree on junction route $Route. Inspect $ClientLog and $ServerLog"}
        if($Arena -and $Arena -ne $Hit.Groups[1].Value){throw "Junction choices changed the seed or boss layout. Inspect $Log"}
        $Expected=$Signature
        $Arena=$Hit.Groups[1].Value
    }
}
$Expected=$null
foreach($Peer in 'host','guest'){
    $Log=if($Peer -eq 'host'){$ServerLog}else{$ClientLog}
    $Pattern="VM CONVERSION PASS $Peer (modes=([1-3])/([1-3]) shots=[1-9]\d* mask=(\d+))"
    $Results=@(Select-String -LiteralPath $Log -Pattern $Pattern)
    if($Results.Count -ne 1){throw "Expected one conversion result in $Log"}
    $Groups=$Results[0].Matches[0].Groups
    if($Groups[2].Value -eq $Groups[3].Value -or (1 -shl [int]$Groups[3].Value) -ne [int]$Groups[4].Value){
        throw "Expected distinct conversions and only the guest's shot to count as discovered. Inspect $Log"
    }
    if($Expected -and $Expected -ne $Groups[1].Value){throw "Conversion results differ. Inspect $ClientLog and $ServerLog"}
    $Expected=$Groups[1].Value
}
# Both processes must see the follow-up before the same single guest burst.
$Room=$null
$ReactionDamage=$null
$TraitDamage=$null
$CoreSignatures=@{}
$BladeDamage=$null
$Rupture=$null
$LinkDamage=$null
$RedlineModules=$null
foreach($Peer in 'host','guest'){
    $Log=if($Peer -eq 'host'){$ServerLog}else{$ClientLog}
    $Prime=@(Select-String -LiteralPath $Log -SimpleMatch "VM PAIR PRIME $Peer guest needs melee")
    $Combo=@(Select-String -LiteralPath $Log -Pattern "VM PAIR PASS $Peer room=(\d+) builds=3/12 guest=dash\+melee pair=1 bursts=0/1\b")
    if($Prime.Count -ne 1 -or $Combo.Count -ne 1 -or $Prime[0].LineNumber -ge $Combo[0].LineNumber){
        throw "Expected one guest dash prompt followed by one Icebreaker burst. Inspect $Log"
    }
    $Serial=$Combo[0].Matches[0].Groups[1].Value
    if(!(Select-String -LiteralPath $Log -SimpleMatch "VM PAIR RETURN $Peer guest=melee+dash bursts=2 cooldown=0" -Quiet)){
        throw "Missing melee-first guest dash reset in $Log"
    }
    if($Room -and $Room -ne $Serial){throw "Combo rooms differ. Inspect $ClientLog and $ServerLog"}
    $Room=$Serial
    $Heat=@(Select-String -LiteralPath $Log -SimpleMatch "VM REACTION PRIME $Peer room=$Room source=host element=Heat")
    $Fire=@(Select-String -LiteralPath $Log -Pattern "VM REACTION PASS $Peer room=$Room source=host finisher=guest kind=Wildfire bursts=0/1 damage=(\d+)")
    if($Heat.Count -ne 1 -or $Fire.Count -ne 1 -or $Heat[0].LineNumber -ge $Fire[0].LineNumber){
        throw "Expected a shared heat mark followed by a single guest Wildfire reaction. Inspect $Log"
    }
    $Damage=[int]$Fire[0].Matches[0].Groups[1].Value
    if($Damage -lt 60 -or ($ReactionDamage -and $ReactionDamage -ne $Damage)){
        throw "Host and guest must agree on Wildfire damage. Inspect $ClientLog and $ServerLog"
    }
    $ReactionDamage=$Damage
    $Arm=@(Select-String -LiteralPath $Log -SimpleMatch "VM FOLLOW ARM $Peer guest=Crosswind ownerOnly=1")
    $Finish=@(Select-String -LiteralPath $Log -SimpleMatch "VM FOLLOW PASS $Peer room=$Room guest=Crosswind bursts=0/1 private=1 evolution=2 rank=3")
    if($Arm.Count -ne 1 -or $Finish.Count -ne 1 -or $Arm[0].LineNumber -ge $Finish[0].LineNumber){
        throw "Expected one private follow-up prompt and one shared result. Inspect $Log"
    }
    $Live=@(Select-String -LiteralPath $Log -SimpleMatch "VM CROWN LIVE $Peer room=$Room elite=Bastion")
    $Taken=@(Select-String -LiteralPath $Log -SimpleMatch "VM CROWN PASS $Peer room=$Room elite=Bastion reloads=2 bursts=1/1 private=1")
    if($Live.Count -ne 1 -or $Taken.Count -ne 1 -or $Finish[0].LineNumber -ge $Live[0].LineNumber -or $Live[0].LineNumber -ge $Taken[0].LineNumber){
        throw "Expected the living elite, two independent Bastion reloads and private cooldowns. Inspect $Log"
    }
    $LocalHits=[int]($Peer -eq 'guest')
    $Volley=@(Select-String -LiteralPath $Log -Pattern "VM HIT PASS $Peer room=$Room owner=guest contacts=2 applied=103 break=1 local=$LocalHits\b")
    if($Volley.Count -ne 1 -or $Taken[0].LineNumber -ge $Volley[0].LineNumber){
        throw "Expected two shield hits grouped into one number visible only to the guest. Inspect $Log"
    }
    $CaptainCharge=[int]($Peer -eq 'host')
    $Charge=@(Select-String -LiteralPath $Log -Pattern "VM TRAIT ARM $Peer room=$Room guest=4 captain=$CaptainCharge\b")
    $Pulse=@(Select-String -LiteralPath $Log -Pattern "VM TRAIT PASS $Peer room=$Room shots=6 pulses=0/1 splash=([1-9]\d*) swap=0 private=1\b")
    if($Charge.Count -ne 1 -or $Pulse.Count -ne 1 -or $Volley[0].LineNumber -ge $Charge[0].LineNumber -or $Charge[0].LineNumber -ge $Pulse[0].LineNumber){
        throw "Expected private rifle charges, a single shared burst and no charge on swap. Inspect $Log"
    }
    $Splash=[int]$Pulse[0].Matches[0].Groups[1].Value
    if($TraitDamage -and $TraitDamage -ne $Splash){throw "Trait splash damage differs between peers. Inspect $ClientLog and $ServerLog"}
    $TraitDamage=$Splash
    $Previous=$Pulse[0].LineNumber
    $CoreDamage=0
    foreach($Round in 0..1){
        $Spell=@(3,7)[$Round]
        $Credit=$Round+1
        $Guard=$Round*2
        $Seen=@(Select-String -LiteralPath $Log -Pattern "VM CORE LIVE $Peer room=$Room guest=$Spell (token=(\d+) point=-?\d+/-?\d+/-?\d+)")
        $Paid=@(Select-String -LiteralPath $Log -Pattern "VM CORE PASS $Peer room=$Room guest=$Spell token=(\d+) shots=2 live=0 credit=0/$Credit damage=([1-9]\d*) guard=$Guard\b")
        if($Seen.Count -ne 1 -or $Paid.Count -ne 1 -or $Previous -ge $Seen[0].LineNumber -or $Seen[0].LineNumber -ge $Paid[0].LineNumber){
            throw "Expected one replicated spell $Spell core, two host shots and a single guest release. Inspect $Log"
        }
        $Token=$Paid[0].Matches[0].Groups[1].Value
        $Damage=[int]$Paid[0].Matches[0].Groups[2].Value
        if($Seen[0].Matches[0].Groups[2].Value -ne $Token -or ($Round -and $Damage -ne $CoreDamage)){
            throw "Stale token or wrong core damage in $Log"
        }
        $Signature=$Seen[0].Matches[0].Groups[1].Value+" damage=$Damage"
        if($CoreSignatures[$Round] -and $CoreSignatures[$Round] -ne $Signature){
            throw "Peers disagree on core $Spell. Inspect $ClientLog and $ServerLog"
        }
        $CoreSignatures[$Round]=$Signature
        $CoreDamage=$Damage
        $Previous=$Paid[0].LineNumber
    }
    $Blade=@(Select-String -LiteralPath $Log -Pattern "VM BLADE PASS $Peer room=$Room blade=2 parries=0/1 arts=0/1 damage=([1-9]\d*) private=1\b")
    if($Blade.Count -ne 1 -or $Blade[0].LineNumber -le $Previous){throw "Expected one guest parry after core replay in $Log"}
    $Damage=$Blade[0].Matches[0].Groups[1].Value
    if($BladeDamage -and $BladeDamage -ne $Damage){throw "Peers disagree on returned damage in $Log"}
    $BladeDamage=$Damage
    $Channel=@(Select-String -LiteralPath $Log -Pattern "VM RUPTURE LIVE $Peer room=$Room phase=1 resolve=1/4 (zones=[1-9]\d* field=[\d,|-]+)")
    $Broken=@(Select-String -LiteralPath $Log -Pattern "VM RUPTURE PASS $Peer room=$Room breaker=guest phase=0 resolve=0 damage=([1-9]\d*)\b")
    if($Channel.Count -ne 1 -or $Broken.Count -ne 1 -or $Channel[0].LineNumber -le $Blade[0].LineNumber -or
       $Broken[0].LineNumber -le $Channel[0].LineNumber){
        throw "Expected a boss channel then a guest melee interruption after the blade replay. Inspect $Log"
    }
    $Signature=$Channel[0].Matches[0].Groups[1].Value+" damage="+$Broken[0].Matches[0].Groups[1].Value
    if($Rupture -and $Rupture -ne $Signature){throw "Peers disagree on the boss pattern or break damage. Inspect $ClientLog and $ServerLog"}
    $Rupture=$Signature
    $Picked=@(Select-String -LiteralPath $Log -Pattern "VM AWAKE GATE $Peer room=$Room choices=1/8 unowned=blocked\b")
    $LocalFlash=[int]($Peer -eq 'guest')
    $Burst=@(Select-String -LiteralPath $Log -Pattern "VM AWAKE PASS $Peer room=$Room choices=1/8 combat=blocked effects=0/145 hp=855 local=$LocalFlash\b")
    if($Picked.Count -ne 1 -or $Burst.Count -ne 1 -or $Picked[0].LineNumber -le $Broken[0].LineNumber -or
       $Burst[0].LineNumber -le $Picked[0].LineNumber){
        throw "Expected distinct relics at the gate, both denied changes and one Carapace burst credited only to the guest. Inspect $Log"
    }
    $First=@(Select-String -LiteralPath $Log -Pattern "VM MASTERY FIRST $Peer room=$Room guest=3 rank=1 insight=10\b")
    $Ranked=@(Select-String -LiteralPath $Log -Pattern "VM MASTERY GATE $Peer room=$Room choices=1/3 ranks=1/2 insight=10/0 stale=blocked\b")
    $Drain=@(Select-String -LiteralPath $Log -Pattern "VM MASTERY PASS $Peer room=$Room combat=blocked effects=0/300 shield=27/0 hp=30 local=$LocalFlash\b")
    $Refund=@(Select-String -LiteralPath $Log -Pattern "VM MASTERY DASH $Peer room=$Room refunded=1\b")
    if($Refund.Count -ne 1 -or $First.Count -ne 1 -or $Ranked.Count -ne 1 -or $Drain.Count -ne 1 -or
       $First[0].LineNumber -le $Burst[0].LineNumber -or $Ranked[0].LineNumber -le $First[0].LineNumber -or
       $Drain[0].LineNumber -le $Ranked[0].LineNumber){
        throw "Expected distinct mastery purchases, rejection of stale and in-combat requests, and one guest drain shielding the host. Inspect $Log"
    }
    $Dispatch=if($Peer -eq 'guest'){"VM EVADE REQUEST guest room=$Room\b"}else{"VM EVADE TRAVEL host room=$Room distance="}
    $DashStart=@(Select-String -LiteralPath $Log -Pattern $Dispatch)
    $Counter=@(Select-String -LiteralPath $Log -Pattern "VM EVADE PASS $Peer room=$Room bites=2 damage=0/100 hp=100 local=$LocalFlash\b")
    if($DashStart.Count -ne 1 -or $Counter.Count -ne 1 -or $DashStart[0].LineNumber -le $Refund[0].LineNumber -or
        $Counter[0].LineNumber -le $DashStart[0].LineNumber){
        throw "Expected two simultaneous bites, one guest counter and private guest confirmation. Inspect $Log"
    }
    $Armed=@(Select-String -LiteralPath $Log -Pattern "VM LINK ARM $Peer room=$Room guest=1 captain=$CaptainCharge\b")
    $Linked=@(Select-String -LiteralPath $Log -Pattern "VM LINK PASS $Peer room=$Room shots=1 bursts=0/1 (effects=0/[1-9]\d* splash=[1-9]\d*) cooling=1\b")
    if($Armed.Count -ne 1 -or $Linked.Count -ne 1 -or $Counter[0].LineNumber -ge $Armed[0].LineNumber -or
       $Armed[0].LineNumber -ge $Linked[0].LineNumber){
        throw "Expected private link charges and one guest Hammerfall with cooldown after the dodge. Inspect $Log"
    }
    $Signature=$Linked[0].Matches[0].Groups[1].Value
    if($LinkDamage -and $LinkDamage -ne $Signature){throw "Link damage differs on host and guest. Inspect $Log"}
    $LinkDamage=$Signature
    $DepotRoom=[int]$Room+1
    $FightRoom=[int]$Room+2
    $Bought=@(Select-String -LiteralPath $Log -Pattern "VM REDLINE BUY $Peer room=$DepotRoom modules=(([1-6])/([1-6])) spent=90/90 stale=blocked\b")
    $Shielded=@(Select-String -LiteralPath $Log -Pattern "VM REDLINE PASS $Peer room=$FightRoom modules=([1-6]/[1-6]) active=0/1 caps=75/25 hit=50 hp=100/62\.5 combat=blocked\b")
    if($Bought.Count -ne 1 -or $Shielded.Count -ne 1 -or $Bought[0].LineNumber -le $Linked[0].LineNumber -or
        $Shielded[0].LineNumber -le $Bought[0].LineNumber){
        throw "Expected personal Redline purchases and different shields on the next deployment. Inspect $Log"
    }
    $Pair=$Bought[0].Matches[0].Groups
    if($Pair[2].Value -eq $Pair[3].Value -or $Pair[1].Value -ne $Shielded[0].Matches[0].Groups[1].Value -or
        ($RedlineModules -and $RedlineModules -ne $Pair[1].Value)){
        throw "Expected distinct retained Redline modules matching on both peers. Inspect $ClientLog and $ServerLog"
    }
    $RedlineModules=$Pair[1].Value
}
# Refresh the checked-in summary only on success. Keep full diagnostics local.
$Report=Select-String -Path $ClientLog,$ServerLog -Pattern 'VM (VIEW|SQUAD|CREW|CACHE|DASH|INSPECT|ECHO|JUNCTION|CONVERSION|PAIR|REACTION|FOLLOW|CROWN|HIT|TRAIT|CORE|BLADE|RUPTURE|AWAKE|MASTERY|EVADE|LINK|REDLINE) PASS|VM REDLINE BUY|Welcomed by server|LogExit: Exiting' |
    ForEach-Object { $_.Line -replace '^\[.+?\]\[ *[0-9]+\]','' }
$Report | Set-Content -LiteralPath "$Root\Verification\Squad check.txt" -Encoding UTF8
$Report

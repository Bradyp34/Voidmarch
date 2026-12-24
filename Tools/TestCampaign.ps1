# Fast runs cover four six-planet routes. -Combat runs one live Earth expedition.
# Repeat -Conversion Standard, Bank, Fork and Delay with the same seed. Compare
# rooms 5 and 6 after leaving the planet's sole depot.
param([switch]$Packaged,[switch]$Combat,[switch]$Hunts,[ValidateRange(1,2147483647)][int]$Seed=483404,[switch]$Echoes,
    [ValidateSet('Bypass','Shelter','Overload')][string]$Junction,[switch]$HoldShelter,
    [ValidateSet('Standard','Bank','Fork','Delay')][string]$Conversion)
if($HoldShelter -and $Junction -ne 'Shelter'){throw 'Use -HoldShelter with -Junction Shelter.'}
if($Junction){$Combat=$true}
if($Echoes -or $Hunts){$Combat=$true}
if($Conversion){$Combat=$true}
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Build=if($Packaged){'Package'}else{'Editor'}
$Mode=if($Combat){'combat'}else{'fast'}
$Plans=if($Hunts){'EM'}elseif($Combat){'EE'}else{'EE,MM,HH,HE'}
$Routes=$Plans.Split(',').Count
$Worlds=if($Combat){1}else{6}
$DeparturesExpected=$Routes*$Worlds
$Rooms=6*$DeparturesExpected
# Six gates, two fight checkpoints and the transfers between planets.
$Reloads=if($Combat){0}else{$Routes*(8*$Worlds+$Worlds-1)}
$Summary="VM CAMPAIGN COMPLETE mode=$Mode seed=$Seed routes=$Routes rooms=$Rooms errors=0"

# Each invocation gets its own profile and log. Only publish a clean run.
$Tag="$Build-$Mode-$Seed"
if($Echoes){$Tag+='-echoes'}
if($Hunts){$Tag+='-hunts'}
if($Junction){$Tag+="-$Junction"}
if($HoldShelter){$Tag+='-hold'}
if($Conversion){$Tag+="-conversion-$Conversion"}
$Directory="$Root\Saved\Campaign"
$Run="$Directory\$Tag-$([guid]::NewGuid().ToString('N'))"
$Log="$Run\Campaign.log"
$Report="$Directory\$Tag.txt"
$Context="$Build $Mode seed=$Seed gates=$Plans"
try {
    [IO.Directory]::CreateDirectory("$Run\Profile") | Out-Null
    $Flags="-game -unattended -NoSplash -NoP4 -nullrhi -nosound -UseFixedTimeStep -FPS=60 -VMVerify -VMCampaign -VMSeed=$Seed"
    if($Combat){$Flags+=' -VMCampaignCombat'}
    if($Echoes){$Flags+=' -VMEchoProbe'}
    if($Hunts){$Flags+=' -VMHuntProbe'}
    if($Conversion){
        $ModeId=@{Standard=0;Bank=1;Fork=2;Delay=3}[$Conversion]
        $Flags+=" -VMConversionProbe=$ModeId"
    }
    if($Junction){
        $ChoiceId=@{Bypass=0;Shelter=1;Overload=2}[$Junction]
        $Flags+=" -VMJunctionProbe=$ChoiceId"
        if($HoldShelter){$Flags+=' -VMHoldShelter'}
    }
    $Flags+=" -UserDir=""$Run\Profile"" -abslog=""$Log"""
    if($Packaged){
        $Game="$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe"
    }else{
        $Game=& "$PSScriptRoot\FindUnreal.ps1" -Tool Commandlet
        $Flags="""$Root\Voidmarch.uproject"" $Flags"
    }
    $Player=Start-Process -FilePath $Game -ArgumentList $Flags -WindowStyle Hidden -PassThru
    if(!$Player.WaitForExit(900000)){
        $Player.Kill()
        throw 'Timed out after 15 minutes.'
    }
    if(!(Test-Path -LiteralPath $Log -PathType Leaf)){throw "Missing log after exit $($Player.ExitCode)."}
    $Evidence=@(Select-String -LiteralPath $Log -Pattern 'VM CAMPAIGN .+$' |
        ForEach-Object { $_.Matches[0].Value.TrimEnd() })
    $Failure=$Evidence -clike 'VM CAMPAIGN FAIL *'
    if($Failure){throw ($Failure -join [Environment]::NewLine)}
    if($Player.ExitCode -ne 0 -or (Select-String -LiteralPath $Log -Pattern 'Error:|Fatal error|Assertion failed|Unhandled Exception' -Quiet)){
        throw "Unreal reported an error or failed to exit normally. Exit code $($Player.ExitCode)."
    }
    $Stops=@($Evidence -clike 'VM CAMPAIGN ROOM *')
    $Departures=@($Evidence -cmatch '^VM CAMPAIGN (EXTRACT|PUSH) ')
    $Completed=@($Evidence -clike 'VM CAMPAIGN COMPLETE *')
    if($Completed.Count -ne 1 -or $Completed[0] -cne $Summary -or $Stops.Count -ne $Rooms -or $Departures.Count -ne $DeparturesExpected){
        throw "Expected '$Summary' and $DeparturesExpected departures. Found $($Stops.Count) rooms and $($Departures.Count) departures."
    }
    if($Evidence -cnotcontains "VM CAMPAIGN RELOADS count=$Reloads"){throw "Expected $Reloads checkpoint reloads."}
    if($Junction){
        $Result=@($Evidence -clike "VM CAMPAIGN JUNCTION route=$ChoiceId *")
        if($Result.Count -ne 1){throw 'Missing junction comparison.'}
        $Result
    }
    if($Hunts){
        $Hunted=@($Evidence -clike 'VM CAMPAIGN HUNT *')
        if($Hunted.Count -ne 1 -or $Hunted[0] -cnotlike 'VM CAMPAIGN HUNT leg=5 *'){throw 'Missing the room 5 hunt.'}
        $Hunted
    }
    if($Echoes){
        $Trials=@($Evidence -clike 'VM CAMPAIGN TRIAL *')
        if($Trials.Count -ne 2 -or $Trials[0] -cnotlike 'VM CAMPAIGN TRIAL leg=2 *' -or
            $Trials[1] -cnotlike 'VM CAMPAIGN TRIAL leg=6 *'){throw "Expected resolved Echo trials in rooms 2 and 6."}
        $Trials
        if($Seed -eq 483404 -and !($Evidence -clike 'VM CAMPAIGN ACTIVATED *')){throw "Expected a live Echo activation."}
    }
    if($Conversion){
        $Measurements=@($Evidence -clike 'VM CAMPAIGN CONVERSION ROOM *')
        $Depots=@($Evidence -clike 'VM CAMPAIGN CONVERSION DEPOT *')
        $Final=@($Evidence -clike 'VM CAMPAIGN CONVERSION FINAL *')
        if($Measurements.Count -ne 6 -or $Depots.Count -ne 1 -or $Final.Count -ne 1){
            throw 'Expected six combat measurements, one conversion offer and a final comparison.'
        }
        $Equipped=0
        foreach($Leg in 1..6){
            $Number=$Leg.ToString('00')
            $Active=if($Equipped){$ModeId}else{0}
            if($Measurements[$Leg-1] -cnotlike "VM CAMPAIGN CONVERSION ROOM leg=$Number mode=$Active *"){
                throw "Unexpected conversion in room $Number."
            }
            if($Leg -eq 4){
                $Offer=$Depots[0]
                if($Offer -cnotmatch "^VM CAMPAIGN CONVERSION DEPOT leg=$Number offered=([1-3])/([1-3])/([1-3]) active=([0-3]) "){
                    throw "Missing depot offer at $Number."
                }
                $Options=@([int]$Matches[1],[int]$Matches[2],[int]$Matches[3])
                if(($Options | Sort-Object) -join ',' -ne '1,2,3'){throw 'Missing conversion in room 4.'}
                if($ModeId -in $Options){
                    $Equipped=$Leg
                    $Active=$ModeId
                }
                if([int]$Matches[4] -ne $Active){throw "Unexpected depot choice at $Number."}
            }
        }
        $Seen=if($ModeId){1 -shl $ModeId}else{0}
        if(($ModeId -and !$Equipped) -or $Final[0] -cnotlike "VM CAMPAIGN CONVERSION FINAL seed=$Seed request=$ModeId equipped=$Equipped seen=$Seen legs=5-6 *"){
            throw 'Conversion discovery or final comparison was not confirmed.'
        }
        $Depots
        $Final
    }
    $Index=0
    foreach($Plan in $Plans.Split(',')){
        for($World=0;$World -lt $Worlds;$World++){
            $Route="seed=$Seed gates=$Plan world=$World"
            $Choice=if($World -eq $Worlds-1){'EXTRACT'}else{'PUSH'}
            if($Departures[$Index] -cnotlike "VM CAMPAIGN $Choice $Route *"){throw "Missing $Choice for $Route."}
            foreach($Leg in 1..6){
                $Room="$Route leg=$($Leg.ToString('00'))"
                if($Stops[$Index*6+$Leg-1] -cnotlike "VM CAMPAIGN ROOM $Room *"){throw "Missing or out of order $Room."}
            }
            $Index++
        }
    }
    if($Evidence -match '\\|[A-Z]:/|/(Users|home)/'){throw 'Unexpected local path in campaign output.'}
    $Evidence | Set-Content -LiteralPath $Report -Encoding utf8
    $Summary
    "Campaign report in $Report"
}catch{
    throw "$Context failed. $($_.Exception.Message) See $Log"
}

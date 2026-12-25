# A loss is a balance result. A stall, early exit, skipped room or assertion is a test failure.
param(
    [switch]$Packaged, [switch]$Invest, [switch]$Counter, [switch]$Bonus,
    [switch]$Links, [switch]$PlainLinks, [switch]$Redline,
    [ValidateRange(1,2147483647)][int]$Seed=483404,
    [ValidateSet('Easy','Medium','Hard')][string]$Risk='Easy'
)
$ErrorActionPreference='Stop'
# The paired baseline is the same seed and options with -Invest -Links.
if($Redline){$Invest=$true; $Links=$true}
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game=if($Packaged){(Get-Item "$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe").FullName}
      else{& "$PSScriptRoot\FindUnreal.ps1" -Tool Commandlet}
$Mode=if($Invest){'Build'}else{'Basic'}
if($Counter){$Mode+='-Dodge'}
if($Bonus){
    if(!$Invest){throw 'The bonus comparison needs the invested build policy.'}
    $Mode+='-Bonus'
}
if($Links -or $PlainLinks){
    if(!$Invest){throw 'The Vanguard gear policy needs -Invest.'}
    $Mode+=if($PlainLinks){'-PlainLinks'}else{'-Links'}
}
if($Redline){$Mode+='-Redline'}
$Dir="$Root\Saved\Deep\$Seed-$Risk-$Mode-$([guid]::NewGuid().ToString('N'))"
[IO.Directory]::CreateDirectory($Dir) | Out-Null
$Log="$Dir\Campaign.log"
$ArgsLine=if($Packaged){''}else{"""$Root\Voidmarch.uproject"" "}
$ArgsLine+="-game -nullrhi -nosound -unattended -NoP4 -NoSplash -VMVerify -VMCampaign -VMCampaignCombat -VMDeepRun -VMSeed=$Seed -UseFixedTimeStep -FPS=60"
if($Invest){$ArgsLine+=' -VMInvest'}
if($Counter){$ArgsLine+=' -VMCounterPilot'}
if($Bonus){$ArgsLine+=' -VMBonusPilot'}
if($Links -or $PlainLinks){$ArgsLine+=' -VMLinkPilot'}
if($PlainLinks){$ArgsLine+=' -VMNoLinks'}
if($Redline){$ArgsLine+=' -VMRedlinePilot'}
if($Risk -ne 'Easy'){$ArgsLine+=" -VM$($Risk)Probe"}
$ArgsLine+=" -UserDir=""$Dir"" -abslog=""$Log"""
"$Risk $Mode seed=$Seed log=$Log"
$Player=Start-Process -FilePath $Game -ArgumentList $ArgsLine -WindowStyle Hidden -Wait -PassThru
if($Player.ExitCode -or !(Test-Path -LiteralPath $Log) -or
    (Select-String -LiteralPath $Log -Pattern 'VM FAIL|VM TIMEOUT|VM CAMPAIGN FAIL|Fatal error|Error:' -Quiet)){
    throw "Live expedition failed. Inspect $Log"
}
$Summary=Select-String -LiteralPath $Log -Pattern 'VM DEEP END result=(wipe|extract) invested=(\d) rooms=(\d+) world=(\d+) leg=(\d+) seconds=(\d+)'
if(!$Summary -or @($Summary).Count -ne 1){throw "Missing expedition result. Inspect $Log"}
$Fields=$Summary.Matches[0].Groups
$Won=$Fields[1].Value -eq 'extract'
$Rooms=[int]$Fields[3].Value
$Detail=@(Select-String -LiteralPath $Log -SimpleMatch 'VM DEEP ROOM ')
if(([int]$Fields[2].Value -ne [int]$Invest.IsPresent) -or $Rooms -ne $Detail.Count -or
    $Rooms -ne (6*[int]$Fields[4].Value+[int]$Fields[5].Value-1+[int]$Won) -or
    ($Won -and ($Rooms -ne 36 -or !(Select-String -LiteralPath $Log -SimpleMatch 'routes=1 rooms=36 errors=0' -Quiet))) -or
    ($Invest -and @(Select-String -LiteralPath $Log -SimpleMatch 'VM DEEP BUILD ').Count -ne $Rooms)){
    throw "Progress mismatch. Inspect $Log"
}
if($Bonus){
    $BonusRows=@(Select-String -LiteralPath $Log -SimpleMatch 'VM DEEP OBJECTIVE ')
    if($BonusRows.Count -ne [int][math]::Floor(($Rooms+4)/6) -or ($BonusRows.Line -match 'earned=0 page=1')){
        throw "Bonus eligibility mismatch. Inspect $Log"
    }
    $BonusRows.Line -replace '^.*LogTemp: Display: ',''
}
if($Counter){
    $Dashes=@(Select-String -LiteralPath $Log -SimpleMatch 'VM DEEP DASH ').Count
    $Counters=@(Select-String -LiteralPath $Log -SimpleMatch 'VM EVADE SUCCESS ').Count
    if($Counters -gt $Dashes){throw "More counters than dashes. Inspect $Log"}
    "Dashes=$Dashes Counters=$Counters"
}
if($Links -or $PlainLinks){
    $Entries=@(Select-String -LiteralPath $Log -SimpleMatch 'VM DEEP KIT ')
    $Linked=@($Entries | Where-Object {$_.Line -match 'element=[0-5] mask=[1-9]'})
    $Attempts=@(Select-String -LiteralPath $Log -SimpleMatch 'VM DEEP PRIMER ')
    $Hits=@(Select-String -LiteralPath $Log -SimpleMatch 'VM LINK HIT element=')
    if($Entries.Count -ne ($Rooms+[int](!$Won)) -or ($Entries.Line -notmatch 'op=0 ') -or
        ($Entries[0].Line -notmatch 'gun=0 power=0 blade=0 element=-1 mask=0') -or
        ($PlainLinks -and $Hits.Count) -or ($Hits.Count -and !$Linked.Count)){
        throw "Vanguard loadout or link activation mismatch. Inspect $Log"
    }
    "Linked rooms=$($Linked.Count) primer attempts=$($Attempts.Count) hits=$($Hits.Count)"
}
# Include the last, lost fight. Read each delta once across planet resets.
$Defense=@(Select-String -LiteralPath $Log -Pattern 'VM DEEP DEFENSE world=(\d+) leg=(\d+) module=([0-6]) bursts=(\d+) damage=(\d+) absorbed=(\d+) taken=(\d+) result=(clear|wipe)')
$Deals=@(Select-String -LiteralPath $Log -Pattern 'VM DEEP DEAL world=(\d+) leg=4 offers=([1-6]),([1-6]) prior=([0-6]) equipped=([0-6]) salvage=(\d+) spent=(\d+)')
if($Defense.Count -ne ($Rooms+[int](!$Won)) -or $Deals.Count -ne ([int]$Redline.IsPresent*[math]::Floor(($Rooms+2)/6))){
    throw "Missing defense or depot evidence. Inspect $Log"
}
$Equipped=$Spent=$Bursts=$Damage=$Absorbed=$Taken=0
for($Index=0;$Index -lt $Defense.Count;++$Index){
    $Row=$Defense[$Index].Matches[0].Groups
    $World=[int][math]::Floor($Index/6)
    $Leg=1+$Index%6
    if([int]$Row[1].Value -ne $World -or [int]$Row[2].Value -ne $Leg -or
        [int]$Row[3].Value -ne $Equipped -or ($Row[8].Value -eq 'wipe') -ne ($Index -eq $Rooms) -or
        (!$Equipped -and ([int]$Row[4].Value -or [int]$Row[5].Value))){
        throw "Unexpected module or room at world $World leg $Leg. Inspect $Log"
    }
    $Bursts+=[int]$Row[4].Value
    $Damage+=[int]$Row[5].Value
    $Absorbed+=[int]$Row[6].Value
    $Taken+=[int]$Row[7].Value
    if($Redline -and $Leg -eq 4 -and $Index -lt $Rooms){
        $Deal=$Deals[$World].Matches[0].Groups
        $Next=[int]$Deal[5].Value
        $Price=[int]$Deal[7].Value
        if([int]$Deal[1].Value -ne $World -or [int]$Deal[4].Value -ne $Equipped -or
            $Price -gt [int]$Deal[6].Value -or ($Price -gt 0) -ne ($Next -ne $Equipped) -or
            ($Price -and $Next -notin [int]$Deal[2].Value,[int]$Deal[3].Value)){
            throw "Unexpected module purchase at world $World. Inspect $Log"
        }
        $Equipped=$Next
        $Spent+=$Price
        $Deals[$World].Line -replace '^.*LogTemp: Display: ',''
    }
}
"Redline spent=$Spent bursts=$Bursts damage=$Damage | Shield absorbed=$Absorbed HP damage=$Taken"
foreach($Marker in Select-String -LiteralPath $Log -Pattern 'VM CAMPAIGN (PUSH|EXTRACT) |VM DEEP END '){
    $Marker.Line -replace '^.*LogTemp: Display: ',''
}

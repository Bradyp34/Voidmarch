# Compare combat with two different lobby waits. Accept existing Visits.csv
# files so the same two recorded runs can be checked without replaying them.
param(
    [ValidateRange(1,2147483647)][int]$Seed=483404,
    [string]$Game="$PSScriptRoot\..\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe",
    [string]$Immediate,
    [string]$Delayed
)
$ErrorActionPreference='Stop'
if([bool]$Immediate -ne [bool]$Delayed){throw 'Supply both visit reports or neither.'}
function Read-CombatEvents([int]$Wait,[string]$Report){
    if(!$Report){
        $Result=& "$PSScriptRoot\TestVisits.ps1" -Game $Game -WaitFrames $Wait -Seeds @($Seed)
        if($Result[-1] -notmatch '^Report saved to (.+)$'){throw "Missing report for delay $Wait"}
        $Report=$Matches[1]
    }
    $Path=(Get-Item -LiteralPath $Report).Directory.FullName
    $Log=Join-Path $Path "Current-$Seed.log"
    Write-Host "$Wait lobby frames. Reading $Log"
    $Lines=Get-Content -LiteralPath $Log
    $Start=@($Lines -match 'LogInit: Command Line:')
    if($Start.Count -ne 1 -or $Start[0] -notmatch " -VMSeed=$Seed\b" -or
        $Start[0] -notmatch ' -UseFixedTimeStep\b' -or $Start[0] -notmatch ' -FPS=30\b' -or
        $Start[0] -match ' -VM(OriginalHolds|TraitPilot)\b' -or
        ($Wait -and $Start[0] -notmatch " -VMWaitFrames=$Wait\b") -or
        (!$Wait -and $Start[0] -match ' -VMWaitFrames=') -or
        !($Lines -match 'VM ECONOMY END success=1 ') -or !($Lines -match 'VM FIGHT ')){
        throw "Incomplete or mismatched replay in $Log"
    }
    # Discard wall timestamps and global engine frame numbers only.
    $Lines -match 'Display: VM (FIGHT|WOUND|LEDGER|ECONOMY END) ' -replace '^.*Display: VM ',''
}
$First=@(Read-CombatEvents 0 $Immediate)
$Second=@(Read-CombatEvents 90 $Delayed)
for($Index=0;$Index -lt [Math]::Max($First.Count,$Second.Count);++$Index){
    if($First[$Index] -cne $Second[$Index]){
        throw "First difference at event $Index. Immediate [$($First[$Index])] Delayed [$($Second[$Index])]"
    }
}
$Fights=@($First -match '^FIGHT ').Count
$Wounds=@($First -match '^WOUND ').Count
if(!$Fights){throw 'Missing encounter data'}
"Seed $Seed matched across $Fights fights and $Wounds hits, including all planet totals."

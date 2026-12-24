# Solo Hard shop pilot. Times are active in-game seconds, summed across planets.
# Supply a second Development executable or a folder of matching pilot logs to compare builds.
param(
    [switch]$OriginalHolds,
    [ValidateRange(0,300)][int]$WaitFrames=0,
    [string]$Game="$PSScriptRoot\..\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe",
    [ValidateRange(1,2147483647)][int[]]$Seeds=@(483404,481537,734129),
    [string]$BaselineGame,
    [string]$BaselineLogs
)
$ErrorActionPreference='Stop'
if(!$Seeds -or ($Seeds | Sort-Object -Unique).Count -ne $Seeds.Count){throw 'Supply distinct seeds.'}
if($BaselineGame -and $BaselineLogs){throw 'Choose one baseline source.'}
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Run="$Root\Saved\Visits\$([guid]::NewGuid().ToString('N'))"
$Planets='Earth','Luna','Mars','Europa','Asteroid Belt','Outer Ruins'
$Builds=[ordered]@{}
if($BaselineGame){$Builds.Baseline=(Get-Item -LiteralPath $BaselineGame).FullName}
if($BaselineLogs){
    $Builds.Baseline=$null
    $Archive=Get-ChildItem -LiteralPath $BaselineLogs -Recurse -Filter '*.log' -File
}
$Builds.Current=(Get-Item -LiteralPath $Game).FullName

function Invoke-VisitPilot([string]$Exe,[string]$Build,[int]$Seed){
    if(!$Exe){
        $Found=@($Archive | Where-Object {Select-String -LiteralPath $_.FullName -SimpleMatch "VM LEDGER seed=$Seed " -Quiet})
        if($Found.Count -ne 1){throw "Expected one baseline log for seed $Seed in $BaselineLogs"}
        return $Found[0].FullName
    }
    $Profile="$Run\$Build-$Seed"
    $Log="$Profile.log"
    [IO.Directory]::CreateDirectory($Profile) | Out-Null
    $Flags="-game -unattended -NoP4 -NoSplash -nullrhi -nosound -VMVerify -VMEconomy -VMPolicy=0 -VMHard -VMSeed=$Seed -UseFixedTimeStep -FPS=30"
    if($OriginalHolds){$Flags+=' -VMOriginalHolds'}
    if($WaitFrames){$Flags+=" -VMWaitFrames=$WaitFrames"}
    $Flags+=" -UserDir=""$Profile"" -abslog=""$Log"""
    $Pilot=Start-Process -FilePath $Exe -ArgumentList $Flags -WindowStyle Hidden -PassThru
    try {
        if(!$Pilot.WaitForExit(1200000)){
            $Pilot.Kill()
            $Pilot.WaitForExit()
            throw "Pilot timed out after 20 minutes. Inspect $Log"
        }
        if(!(Test-Path -LiteralPath $Log)){throw "No ledger after exit $($Pilot.ExitCode). Expected $Log"}
        if($Pilot.ExitCode -and !(Select-String -LiteralPath $Log -SimpleMatch 'VM ECONOMY TIMEOUT' -Quiet)){
            throw "Pilot exited with code $($Pilot.ExitCode). Inspect $Log"
        }
    }finally{$Pilot.Dispose()}
    return $Log
}

function Read-VisitRun([string]$Log,[string]$Build,[int]$Seed){
    $Lines=Get-Content -LiteralPath $Log
    if($Lines -match 'VM ECONOMY TIMEOUT'){throw "Pilot timed out during play. Inspect $Log"}
    $Command=@($Lines -match 'LogInit: Command Line:')
    $End=@($Lines -match 'VM ECONOMY END')
    if($Lines -match 'Error:|Fatal error|Assertion failed|Unhandled Exception' -or
        $Command.Count -ne 1 -or $Command[0] -notmatch ' -UseFixedTimeStep\b' -or $Command[0] -notmatch ' -FPS=30\b' -or
        !($Lines -match 'VM ECONOMY START squad=0 hard=1 policy=0\s*$') -or
        $End.Count -ne 1 -or $End[0] -notmatch 'VM ECONOMY END success=1 worlds=([1-6]) victory=([01])\s*$'){
        throw "Invalid pilot log. Inspect $Log"
    }
    $Worlds=[int]$Matches[1]
    $Victory=[int]$Matches[2]
    $Ledger=@($Lines -match 'VM LEDGER ')
    if($Ledger.Count -ne $Worlds -or ($Victory -and $Worlds -ne 6)){throw "Incomplete ledger in $Log"}
    $Total=[ordered]@{Build=$Build;Seed=$Seed;Planet='Total';Outcome=if($Victory){'Extracted'}else{'Defeat'}}
    # An archived baseline may predate the six-room format. Infer its length
    # once from the first clear and reject mixed schedules within a run.
    $FinalRoom=6
    foreach($World in 0..($Worlds-1)){
        $Fields=ConvertFrom-StringData -StringData (($Ledger[$World] -replace '^.*VM LEDGER ') -replace '\s+', [Environment]::NewLine)
        $Won=$World -lt $Worlds-1 -or $Victory
        if($Build -eq 'Baseline' -and $World -eq 0 -and (!$Won -or $Fields.stop -eq '12')){$FinalRoom=12}
        if($Fields.seed -ne "$Seed" -or $Fields.world -ne "$World" -or $Fields.pushes -ne "$World" -or
            $Fields.original -ne '0' -or $Fields.crew -ne '1' -or $Fields.seat -ne '0' -or
            $Fields.stop -notmatch '^[1-9]\d*$' -or [int]$Fields.stop -gt $FinalRoom -or
            $Fields.win -ne [string][int]$Won -or ($Won -and [int]$Fields.stop -ne $FinalRoom)){
            throw "Unexpected row for world $World in $Log"
        }
        $Row=[ordered]@{Build=$Build;Seed=$Seed;Planet=$Planets[$World];Outcome=if($Won){'Cleared'}else{'Defeat'}}
        foreach($Metric in 'Seconds','Kills','Taken','Shots','Downs'){
            if($Fields[$Metric] -notmatch '^\d+$'){throw "Missing or invalid $Metric in $Log"}
            $Row[$Metric]=[int]$Fields[$Metric]
            $Total[$Metric]+=$Row[$Metric]
        }
        [pscustomobject]$Row
    }
    [pscustomobject]$Total
}

"Solo Hard shop pilot at 30 Hz. The full human playtest target is 52-65 minutes."
$Rows=@()
foreach($Seed in $Seeds){
    foreach($Build in $Builds.Keys){
        $Log=Invoke-VisitPilot $Builds[$Build] $Build $Seed
        $Result=Read-VisitRun $Log $Build $Seed
        $Total=$Result[-1]
        $Time=[TimeSpan]::FromSeconds($Total.Seconds)
        $Band=if($Total.Outcome -eq 'Defeat'){'partial run'}
            elseif($Time.TotalMinutes -lt 52){'below target'}
            elseif($Time.TotalMinutes -gt 65){'above target'}
            else{'within target'}
        "$Build $Seed $($Total.Outcome) in $Time ($Band) with $($Total.Kills) kills, $($Total.Shots) shots and $($Total.Taken) damage taken"
        $Rows+=$Result
    }
}
$Rows | Export-Csv -LiteralPath "$Run\Visits.csv" -UseQuotes AsNeeded
"Report saved to $Run\Visits.csv"

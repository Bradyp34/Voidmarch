# Replay the first planet with and without the combat trait on the first reward gun.
# Separate disposable profiles keep both runs on the same starting unlocks.
param(
    [switch]$OriginalHolds,
    [ValidateRange(0,300)][int]$WaitFrames=0,
    [string]$Game="$PSScriptRoot\..\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe",
    [ValidateRange(1,2147483647)][int[]]$Seeds=@(483404,481537,734129)
)
$ErrorActionPreference='Stop'
if(!$Seeds -or ($Seeds | Sort-Object -Unique).Count -ne $Seeds.Count){throw 'Supply distinct seeds.'}
$Game=(Get-Item -LiteralPath $Game).FullName
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Run="$Root\Saved\TraitRuns\$([guid]::NewGuid().ToString('N'))"
function Invoke-TraitPilot([int]$Seed,[string]$Mode){
    $Profile="$Run\$Mode-$Seed"
    $Log="$Profile.log"
    [IO.Directory]::CreateDirectory($Profile) | Out-Null
    $Flags="-game -unattended -NoP4 -NoSplash -nullrhi -nosound -VMVerify -VMEconomy -VMPolicy=0 -VMHard -VMSeed=$Seed -UseFixedTimeStep -FPS=30 -VMTraitPilot"
    if($Mode -eq 'Plain'){$Flags+=' -VMPlainPilot'}
    if($OriginalHolds){$Flags+=' -VMOriginalHolds'}
    if($WaitFrames){$Flags+=" -VMWaitFrames=$WaitFrames"}
    $Flags+=" -UserDir=""$Profile"" -abslog=""$Log"""
    $Pilot=Start-Process -FilePath $Game -ArgumentList $Flags -WindowStyle Hidden -PassThru
    try {
        if(!$Pilot.WaitForExit(480000)){
            $Pilot.Kill()
            $Pilot.WaitForExit()
            throw "Pilot timed out. Inspect $Log"
        }
        if($Pilot.ExitCode -or !(Test-Path -LiteralPath $Log)){throw "Pilot exited with code $($Pilot.ExitCode). Inspect $Log"}
    }finally{$Pilot.Dispose()}
    $Lines=Get-Content -LiteralPath $Log
    $Record=@($Lines -match 'VM TRAIT PILOT ')
    if($Record.Count -ne 1 -or $Lines -match 'Error:|Fatal error|Assertion failed|VM ECONOMY TIMEOUT' -or
        !($Lines -match 'VM ECONOMY START squad=0 hard=1 policy=0\s*$') -or
        !($Lines -match 'VM ECONOMY END success=1 worlds=1 victory=[01]\s*$')){
        throw "Invalid results. Inspect $Log"
    }
    $Fields=ConvertFrom-StringData -StringData (($Record[0] -replace '^.*VM TRAIT PILOT ') -replace '\s+', [Environment]::NewLine)
    $Row=[ordered]@{Mode=$Mode}
    foreach($Metric in 'Seed','Gun','Mod','Tier','Pulses','Kills','Taken','Shots','Seconds','Damage','Room','Clear'){
        if($Fields[$Metric] -notmatch '^\d+$'){throw "Missing $Metric in $Log"}
        $Row[$Metric]=[int]$Fields[$Metric]
    }
    if($Row.Seed -ne $Seed -or $Row.Room -lt 2 -or $Row.Room -gt 6 -or $Row.Tier -lt 1 -or
        ($Mode -eq 'Plain' -and $Row.Pulses) -or ($Row.Clear -and $Row.Room -ne 6)){
        throw "Unexpected run. Inspect $Log"
    }
    [pscustomobject]$Row
}
"Paired solo Hard runs in $Run"
$Rows=foreach($Seed in $Seeds){
    $Plain=Invoke-TraitPilot $Seed 'Plain'
    $Trait=Invoke-TraitPilot $Seed 'Trait'
    if($Plain.Gun -ne $Trait.Gun -or $Plain.Mod -ne $Trait.Mod -or $Plain.Tier -ne $Trait.Tier){
        throw "Gun changed during comparison for $Seed. Inspect $Run"
    }
    # A gun whose trigger was never met is a control for the paired runs.
    if(!$Trait.Pulses){
        foreach($Metric in 'Kills','Taken','Shots','Seconds','Damage','Room','Clear'){
            if($Plain.$Metric -ne $Trait.$Metric){throw "Untriggered trait differed in $Metric for $Seed. Inspect $Run"}
        }
    }
    $Plain
    $Trait
}
$Rows | Export-Csv -LiteralPath "$Run\Pairs.csv"
$Rows | Format-Table Mode,Seed,Gun,Mod,Tier,Pulses,Kills,Taken,Shots,Seconds,Damage,Room,Clear -AutoSize | Out-String -Width 180
"Results saved to $Run\Pairs.csv"

# Compare all three risks with the same pilot policy, landing and gear.
# Each simulation gets a new profile. A squad wipe is a balance observation.
param([ValidateRange(1,2147483647)][int]$Seed=483404)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game=(Get-Item -LiteralPath "$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe").FullName
$Run="$Root\Saved\Risk\$Seed-$([guid]::NewGuid().ToString('N'))"
foreach($Risk in 'Easy','Medium','Hard'){
    $Dir="$Run\$Risk"
    [IO.Directory]::CreateDirectory($Dir) | Out-Null
    $Log="$Dir\Campaign.log"
    $Flags="-game -unattended -NoP4 -NoSplash -nullrhi -nosound -VMVerify -VMCampaign -VMCampaignCombat -VMSeed=$Seed -UseFixedTimeStep -FPS=60"
    if($Risk -ne 'Easy'){$Flags+=" -VM$($Risk)Probe"}
    $Flags+=" -UserDir=""$Dir"" -abslog=""$Log"""
    $Process=Start-Process -FilePath $Game -ArgumentList $Flags -WindowStyle Hidden -PassThru
    if(!$Process.WaitForExit(600000)){ $Process.Kill(); throw "Probe timeout. Inspect $Log" }
    if($Process.ExitCode -or !(Test-Path -LiteralPath $Log) -or
        (Select-String -LiteralPath $Log -Pattern 'Error:|Fatal error|VM CAMPAIGN FAIL|VM TIMEOUT' -Quiet)){
        throw "Probe failed. Inspect $Log"
    }
    $Plan=$Risk.Substring(0,1)*2
    $Rows=@(Select-String -LiteralPath $Log -SimpleMatch "VM CAMPAIGN ROOM seed=$Seed gates=$Plan world=0 ")
    $Loss=Select-String -LiteralPath $Log -Pattern "VM $Risk PROBE wipe seed=$Seed leg=(\d+) rooms=(\d+) "
    if($Loss -and $Rows.Count -eq [int]$Loss.Matches[0].Groups[2].Value -and $Rows.Count -lt 6){
        "$Risk wiped in room $($Loss.Matches[0].Groups[1].Value)"
        continue
    }
    $Result=Select-String -LiteralPath $Log -Pattern "VM CAMPAIGN EXTRACT seed=$Seed gates=$Plan world=0 .* xp=(\d+) points=(\d+) shots=\d+ taken=(\d+) seconds=(\d+)"
    if(!$Result -or $Rows.Count -ne 6 -or
        !(Select-String -LiteralPath $Log -SimpleMatch "VM CAMPAIGN COMPLETE mode=combat seed=$Seed routes=1 rooms=6 errors=0" -Quiet)){
        throw "Route mismatch. Inspect $Log"
    }
    $Earned=0
    foreach($Line in $Rows){
        if($Line.Line -notmatch ' gain=(\d+) '){throw "Missing room payout. Inspect $Log"}
        $Earned+=[int]$Matches[1]
    }
    $Fields=$Result.Matches[0].Groups
    "$Risk extracted in $($Fields[4].Value)s, took $($Fields[3].Value) damage, earned $Earned salvage, $($Fields[1].Value) XP and $($Fields[2].Value) points"
}
"Probe logs in $Run"

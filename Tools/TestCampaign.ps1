# Fast runs cover three six-planet routes. -Combat runs one live Earth expedition.
param([switch]$Packaged,[switch]$Combat,[ValidateRange(1,2147483647)][int]$Seed=483404)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Build=if($Packaged){'Package'}else{'Editor'}
$Mode=if($Combat){'combat'}else{'fast'}
$Plans=if($Combat){'EEEEE'}else{'EEEEE,HHHHH,EHMHE'}
$Routes=if($Combat){1}else{3}
$Extractions=if($Combat){1}else{18}
$Rooms=12*$Extractions
$Summary="VM CAMPAIGN COMPLETE mode=$Mode seed=$Seed routes=$Routes rooms=$Rooms errors=0"

# Each invocation gets its own profile and log. Only publish a clean run.
$Tag="$Build-$Mode-$Seed"
$Directory="$Root\Saved\Campaign"
$Run="$Directory\$Tag-$([guid]::NewGuid().ToString('N'))"
$Log="$Run\Campaign.log"
$Report="$Directory\$Tag.txt"
$Context="$Build $Mode seed=$Seed gates=$Plans"
try {
    [IO.Directory]::CreateDirectory("$Run\Profile") | Out-Null
    $Flags="-game -unattended -NoSplash -NoP4 -nullrhi -nosound -UseFixedTimeStep -FPS=60 -VMVerify -VMCampaign -VMSeed=$Seed"
    if($Combat){$Flags+=' -VMCampaignCombat'}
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
    $ActualRooms=@($Evidence -clike 'VM CAMPAIGN ROOM *').Count
    $ActualExtractions=@($Evidence -clike 'VM CAMPAIGN EXTRACT *').Count
    $Completed=@($Evidence -clike 'VM CAMPAIGN COMPLETE *')
    if($Completed.Count -ne 1 -or $Completed[0] -cne $Summary -or $ActualRooms -ne $Rooms -or $ActualExtractions -ne $Extractions){
        throw "Expected '$Summary' and $Extractions extractions. Found $ActualRooms rooms and $ActualExtractions extractions."
    }
    if($Evidence -match '\\|[A-Z]:/|/(Users|home)/'){throw 'Unexpected local path in campaign output.'}
    $Evidence | Set-Content -LiteralPath $Report -Encoding utf8
    $Summary
    "Campaign report in $Report"
}catch{
    throw "$Context failed. $($_.Exception.Message) See $Log"
}

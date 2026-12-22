# The default suite runs the disposable encounter. -Squad instead runs one
# packaged host and three independent guests, bound to IPv4 loopback only.
param([switch]$Packaged,[switch]$Squad,[int]$Seed=481537)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
[IO.Directory]::CreateDirectory("$Root\Saved") | Out-Null
$Game="$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe"
$Flags=@('-game','-nullrhi','-nosound','-unattended','-NoSplash','-NoP4',"-VMSeed=$Seed")
if(!$Squad){
    $Flags+=@('-VMVerify','-VMAbilityTest','-UseFixedTimeStep','-FPS=60')
    if($Packaged){
        $Log="$Root\Saved\PackageAbility.log"
        $Arguments=($Flags -join ' ') + " -abslog=""$Log"""
        $GameProcess=Start-Process -FilePath $Game -ArgumentList $Arguments -WindowStyle Hidden -Wait -PassThru
        $Status=$GameProcess.ExitCode
    }else{
        $Log="$Root\Saved\EditorAbility.log"
        $Editor=& "$PSScriptRoot\FindUnreal.ps1" -Tool Commandlet
        & $Editor "$Root\Voidmarch.uproject" @Flags -stdout -FullStdOutLogOutput *> $Log
        $Status=$LASTEXITCODE
    }
    if($Status -or !(Select-String -LiteralPath $Log -SimpleMatch 'VM ABILITY COMPLETE errors=0' -Quiet)){
        throw "Ability checks failed. See $Log"
    }
    (Select-String -LiteralPath $Log -SimpleMatch 'VM ABILITY ').Line
    "Passed. See $Log"
    return
}

$Dir="$Root\Saved\AbilityFour\$(Get-Date -Format 'yyyyMMdd-HHmmss-fff')"
$Flags+=@('-VMNetCheck','-VMFourCheck','-NoSteam','-multihome=127.0.0.1','-seconds=135')
$Peers=@()
$Logs=@()
foreach($Index in 0..3){
    $User="$Dir\Player$Index"
    [IO.Directory]::CreateDirectory($User) | Out-Null
    $Log="$Dir\Player$Index.log"
    $Logs+=$Log
    $Address=if($Index -eq 0){'/Game/Maps/Relay?listen -port=17992'}else{'127.0.0.1:17992'}
    $Arguments="$Address $($Flags -join ' ') -UserDir=""$User"" -abslog=""$Log"""
    if($Index%2){$Arguments+=' -VMZeroMotion'}
    $Peer=Start-Process -FilePath $Game -ArgumentList $Arguments -WindowStyle Hidden -PassThru
    $Peers+=$Peer
    if($Index -eq 0){
        $Limit=(Get-Date).AddSeconds(150)
        while(!(Test-Path -LiteralPath $Log) -or !(Select-String -LiteralPath $Log -Pattern 'listening on (port |127\.0\.0\.1:)17992|Load map complete /Game/Maps/Relay' -Quiet)){
            if($Peer.HasExited -or (Get-Date) -gt $Limit){throw "Host failed to start. See $Log"}
            Start-Sleep -Milliseconds 500
        }
    }
}
$Limit=(Get-Date).AddSeconds(200)
while($Peers | Where-Object {!$_.HasExited}){
    if((Get-Date) -gt $Limit){throw "Four-process timeout. See $Dir"}
    Start-Sleep -Milliseconds 500
}
$Layouts=@()
$Spells=@()
$Operators=@()
foreach($Index in 0..3){
    $Log=$Logs[$Index]
    $Role=if($Index){'guest'}else{'host'}
    $Motion=1-($Index%2)
    $Pass=Select-String -LiteralPath $Log -Pattern "VM FOUR PASS $Role motion=$Motion layout=(-?\d+) spell=(\d+) op=(\d+) cooldowns=8 "
    if($Peers[$Index].ExitCode -or !$Pass -or (Select-String -LiteralPath $Log -Pattern 'VM FOUR FAIL|Fatal error|Error:' -Quiet)){
        throw "Player $Index did not pass. See $Log"
    }
    $Fields=$Pass.Matches[0].Groups
    $Layouts+=$Fields[1].Value
    $Spells+=$Fields[2].Value
    $Operators+=$Fields[3].Value
    $Pass.Line.Substring($Pass.Line.IndexOf('VM FOUR PASS'))
}
if(@($Layouts | Sort-Object -Unique).Count -ne 1 -or @($Spells | Sort-Object -Unique).Count -ne 4 -or @($Operators | Sort-Object -Unique).Count -ne 4){
    throw "Expected four distinct casters on one layout. See $Dir"
}
"Passed on one PC with four processes. Logs in $Dir"

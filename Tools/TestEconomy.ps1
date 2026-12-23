# Run the same live fights with both pricing policies. Each side gets a fresh profile.
param([ValidateRange(1,2147483647)][int]$Seed=483404,
      [ValidateSet('Solo','Duo')][string]$Crew='Solo',
      [ValidateSet('Easy','Hard')][string]$Route='Easy',
      [ValidateSet('Shop','Relics','Save')][string]$Strategy='Shop',
      [ValidateRange(20,120)][int]$FPS=30)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game="$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe"
$Tag="$Seed-$Crew-$Route-$Strategy"
$Run="$Root\Saved\Economy\$Tag-$([guid]::NewGuid().ToString('N'))"
$Policy=@('Shop','Relics','Save').IndexOf($Strategy)
$Flags="-game -unattended -NoP4 -nosound -NoSplash -nullrhi -VMVerify -VMEconomy -VMPolicy=$Policy -VMSeed=$Seed -UseFixedTimeStep -FPS=$FPS"
if($Crew -eq 'Duo'){$Flags+=' -VMDuo'}
if($Route -eq 'Hard'){$Flags+=' -VMHard'}
$Peers=@{}
$Rows=@()
try {
    foreach($Version in 'Before','After'){
        [IO.Directory]::CreateDirectory("$Run\$Version")|Out-Null
        $Params=$Flags+" -UserDir=""$Run\$Version"" -abslog=""$Run\$Version.log"""
        if($Version -eq 'Before'){$Params+=' -VMOriginalPrices'}
        $Peers[$Version]=Start-Process -FilePath $Game -ArgumentList $Params -WindowStyle Hidden -PassThru
    }
    foreach($Version in 'Before','After'){
        $Log="$Run\$Version.log"
        $Peer=$Peers[$Version]
        if(!$Peer.WaitForExit(1200000)){throw "Run stalled, inspect $Log"}
        if($Peer.ExitCode -or !(Select-String -LiteralPath $Log -SimpleMatch 'VM ECONOMY END success=1' -Quiet) -or
            (Select-String -LiteralPath $Log -Pattern 'Error:|Fatal error|Assertion failed|Unhandled Exception' -Quiet)){
            (Select-String -LiteralPath $Log -Pattern 'VM ECONOMY|VM LEDGER|Error:' | Select-Object -Last 4).Line
            throw "Unsuccessful test, inspect $Log"
        }
        $Records=@(Select-String -LiteralPath $Log -Pattern 'VM LEDGER (.+)$')
        $Count=if($Crew -eq 'Duo'){2}else{1}
        $Cash=@(0,0)
        $Index=0
        foreach($Record in $Records){
            $Fields=[ordered]@{Rules=$Version;Route=$Route;Strategy=$Strategy}
            foreach($Pair in $Record.Matches[0].Groups[1].Value.Trim().Split(' ')){
                $Key,$Value=$Pair.Split('=')
                $Fields[$Key]=$Value
            }
            $Seat=[int]$Fields.seat
            $Balance=$Cash[$Seat]+[int]$Fields.earned-[int]$Fields.shop-[int]$Fields.field
            if($Seat -ne $Index%$Count -or $Fields.world -ne [math]::Floor($Index/$Count) -or
                [int]$Fields.cash -ne $Balance -or [int]$Fields.original -ne [int]($Version -eq 'Before')){
                throw "Ledger mismatch at row $Index in $Log"
            }
            $Cash[$Seat]=$Balance
            $Rows+=[pscustomobject]$Fields
            $Index++
        }
        if(!$Index -or $Index%$Count -or ($Fields.win -eq '1' -and $Index -ne 6*$Count)){throw "Missing planet rows in $Log"}
        "$Tag $Version worlds=$($Index/$Count) extracted=$($Fields.win) cash=$($Cash[0])"
    }
    $Rows | Export-Csv -LiteralPath "$Root\Saved\Economy\$Tag.csv" -UseQuotes AsNeeded
} finally {
    foreach($Peer in $Peers.Values){if(!$Peer.HasExited){$Peer.Kill()}}
}

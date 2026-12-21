# Check additional complete expeditions without overwriting the gallery captures.
param([int[]]$Seeds = @(734129, 212903, 501867))
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
[IO.Directory]::CreateDirectory("$Root\Saved") | Out-Null
[IO.Directory]::CreateDirectory("$Root\Verification") | Out-Null
$Game="$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe"
$Report=foreach ($Seed in $Seeds) {
    $Result="$Root\Saved\Route-$Seed.log"
    $Flags="-game -unattended -nosound -nullrhi -NoP4 -NoSplash -VMVerify -VMSeed=$Seed -UseFixedTimeStep -FPS=60 -abslog=""$Result"""
    $Process=Start-Process -FilePath $Game -ArgumentList $Flags -WindowStyle Hidden -Wait -PassThru
    if($Process.ExitCode -ne 0 -or !(Select-String -Path $Result -SimpleMatch 'VM VERIFY COMPLETE errors=0' -Quiet)){
        throw "Route $Seed failed. See $Result"
    }
    $N=(Select-String -Path $Result -SimpleMatch "VM PASS ").Count
    $Nav=(Select-String -Path $Result -SimpleMatch "VMNavTest rays passed").Line -replace '^.*VMNavTest rays passed, ',''
    "Seed $Seed  |  $N checks passed  |  $Nav"
}
$Report | Tee-Object -FilePath "$Root\Verification\Route checks.txt"

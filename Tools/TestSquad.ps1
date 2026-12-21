# Short two-process connection check confined to the loopback interface.
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
[IO.Directory]::CreateDirectory("$Root\Saved") | Out-Null
[IO.Directory]::CreateDirectory("$Root\Verification") | Out-Null
$Game="$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe"
$Stamp=Get-Date -Format 'yyyyMMdd-HHmmss'
$ServerLog="$Root\Saved\Host-$Stamp.log"
$ClientLog="$Root\Saved\Guest-$Stamp.log"
$Flags='-game -nullrhi -nosound -NoSplash -unattended -NoP4 -multihome=127.0.0.1 -NoSteam -VMNetCheck -VMSeed=481537'
$Server=Start-Process -FilePath $Game -ArgumentList "/Game/Maps/Relay?listen -port=17991 -seconds=30 $Flags -abslog=""$ServerLog""" -WindowStyle Hidden -PassThru
$Limit=(Get-Date).AddSeconds(90)
while(!(Test-Path $ServerLog) -or !(Select-String -Path $ServerLog -Pattern 'listening on port 17991|listening on 127.0.0.1:17991|Load map complete /Game/Maps/Relay' -Quiet)){
    if($Server.HasExited -or (Get-Date) -gt $Limit){throw "Host did not start, see $ServerLog"}
    Start-Sleep 1
}
$Guest=Start-Process -FilePath $Game -ArgumentList "127.0.0.1:17991 -seconds=16 $Flags -abslog=""$ClientLog""" -WindowStyle Hidden -PassThru
if(!$Guest.WaitForExit(90000) -or !$Server.WaitForExit(90000)){throw 'Local squad check timed out'}
$Lines=Select-String -Path $ClientLog,$ServerLog -Pattern 'VM SQUAD|VM CREW|Welcomed by server|Error:|Fatal error|LogExit: Exiting'
$Report=$Lines | ForEach-Object { $_.Line -replace '^\[.+?\]\[ *[0-9]+\]','' }
if($Report){$Report | Set-Content -LiteralPath "$Root\Verification\Squad check.txt" -Encoding UTF8}
$Report
if(!(Select-String -Path $ServerLog -SimpleMatch "VM CREW PASS" -Quiet) -or !((Select-String -Path $ServerLog,$ClientLog -SimpleMatch "VM SQUAD PASS").Count -eq 2) -or $Guest.ExitCode -or $Server.ExitCode -or !(Select-String -Path $ServerLog -Pattern 'Join succeeded' -Quiet) -or ($Lines | Where-Object {$_.Line -match 'Fatal error|Error:'})){throw "Inspect $ClientLog and $ServerLog"}

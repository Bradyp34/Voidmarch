param([switch]$Packaged,[switch]$Pictures)
$ErrorActionPreference="Stop"
$Root = (Get-Item -LiteralPath "$PSScriptRoot\..").FullName
[IO.Directory]::CreateDirectory("$Root\Saved") | Out-Null
$TestArgs = @('-game','-unattended','-NoP4','-NoSplash','-VMVerify','-VMSeed=481537','-UseFixedTimeStep','-FPS=60','-stdout','-FullStdOutLogOutput')
if($Pictures){$TestArgs+=@('-RenderOffscreen','-ForceRes','-windowed','-ResX=1440','-ResY=810','-VMPictures')}
else {$TestArgs+=@('-nullrhi','-nosound')}
if($Packaged) {
  $Result = "$Root\Saved\PackageTest.log"
  $Params = ($TestArgs -join ' ') + " -abslog=""$Result"""
  $Process=Start-Process -FilePath "$Root\Play\Windows\Voidmarch.exe" -ArgumentList $Params -Wait -PassThru -WindowStyle Hidden
  $ExitStatus=$Process.ExitCode
} else {
  $Editor = & "$PSScriptRoot\FindUnreal.ps1" -Tool Commandlet
  & $Editor "$Root\Voidmarch.uproject" @TestArgs | Tee-Object -FilePath "$Root\Saved\GameTest.log"
  $ExitStatus=$LASTEXITCODE
  $Result = "$Root\Saved\GameTest.log"
}
if($ExitStatus -ne 0 -or !(Select-String -Path $Result -SimpleMatch 'VM VERIFY COMPLETE errors=0' -Quiet)) {throw "Tests did not finish cleanly. Check $Result"}
Write-Output "Passed. Results saved to $Result"

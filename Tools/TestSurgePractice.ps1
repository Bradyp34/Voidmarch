# Verify that both standalone practice modes can deploy to every world in a Development package.
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game=(Resolve-Path "$Root/Play/Windows/Voidmarch/Binaries/Win64/Voidmarch.exe").Path
foreach($Mode in 'Original','Combo'){
  $Out="$Root\Saved\TourChecks\"+[guid]::NewGuid().ToString("N")
  [IO.Directory]::CreateDirectory($Out) | Out-Null
  $Log="$Out\$Mode.log"
  $Extra=if($Mode -eq 'Combo'){'-VMComboTour'}else{''}
  $p=Start-Process -FilePath $Game -ArgumentList "-game -unattended -NoSplash -nullrhi -nosound -VMVerify -VMPlanetTour $Extra -VMSeed=481537 -UseFixedTimeStep -FPS=60 -UserDir=""$Out"" -abslog=""$Log""" -WindowStyle Hidden -Wait -PassThru
  $ok=(Select-String -LiteralPath $Log -Pattern 'practice grants exactly'|Measure-Object).Count
  $saves=@(Get-ChildItem -LiteralPath $Out -Recurse -File -Filter *.sav)
  "$Mode $Log code=$($p.ExitCode) pairs=$ok saves=$($saves.Count)"
  if($p.ExitCode -or $saves.Count -or ($Mode -eq 'Combo' -and $ok -ne 6) -or !(Select-String -LiteralPath $Log -SimpleMatch "VM TOUR COMPLETE errors=0" -Quiet)){throw "Tour failed $Log"}
}

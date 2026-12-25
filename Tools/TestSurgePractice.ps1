# Verify that all eight standalone practice modes deploy to every world without a save.
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game=(Resolve-Path "$Root/Play/Windows/Voidmarch/Binaries/Win64/Voidmarch.exe").Path
foreach($Mode in 'Original','Combo','Reaction','Follow','Crown','Boss','Awake','Mastery'){
  $Out="$Root\Saved\TourChecks\"+[guid]::NewGuid().ToString("N")
  [IO.Directory]::CreateDirectory($Out) | Out-Null
  $Log="$Out\$Mode.log"
  $Extra=if($Mode -eq 'Original'){''}else{"-VM${Mode}Tour"}
  $p=Start-Process -FilePath $Game -ArgumentList "-game -unattended -NoSplash -nullrhi -nosound -VMVerify -VMPlanetTour $Extra -VMSeed=481537 -UseFixedTimeStep -FPS=60 -UserDir=""$Out"" -abslog=""$Log""" -WindowStyle Hidden -Wait -PassThru
  $ok=(Select-String -LiteralPath $Log -Pattern 'practice grants exactly'|Measure-Object).Count
  $saves=@(Get-ChildItem -LiteralPath $Out -Recurse -File -Filter *.sav)
  "$Mode $Log code=$($p.ExitCode) loadouts=$ok saves=$($saves.Count)"
  if($p.ExitCode -or $saves.Count -or ($Mode -ne 'Original' -and $ok -ne 6) -or !(Select-String -LiteralPath $Log -SimpleMatch "VM TOUR COMPLETE errors=0" -Quiet)){throw "Tour failed $Log"}
}

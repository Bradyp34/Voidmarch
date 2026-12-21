# -Capture records a real 5 s input replay. Default runs the in-engine projection,
# close-range, cadence and reload tests at three simulated view timesteps.
param([switch]$Packaged,[switch]$Capture,[int]$Seed=481537)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Mode=if($Capture){'Take'}else{'Handling'}
$Target=if($Packaged){'Package'}else{'Editor'}
$Log="$Root\Saved\$Target$Mode.log"
[IO.Directory]::CreateDirectory("$Root\Saved") | Out-Null
$Flags=@('-game','-unattended','-NoP4','-NoSplash','-nosound','-VMVerify',"-VMSeed=$Seed",'-UseFixedTimeStep','-FPS=60')
if($Capture) {
    $Flags+=@('-VMHandlingCapture','-RenderOffscreen','-ForceRes','-windowed','-ResX=960','-ResY=540','-VMPictures')
} else {
    $Flags+=@('-VMHandlingTest','-nullrhi')
}
$Started=Get-Date
if($Packaged) {
    $Dir="$Root\Play\Windows\Voidmarch\Saved\Handling"
    $Game="$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe"
    $Arguments=($Flags -join ' ') + " -abslog=""$Log"""
    $Process=Start-Process -FilePath $Game -ArgumentList $Arguments -Wait -PassThru -WindowStyle Hidden
    $ExitStatus=$Process.ExitCode
} else {
    $Dir="$Root\Saved\Handling"
    $Editor=& "$PSScriptRoot\FindUnreal.ps1" -Tool Commandlet
    & $Editor "$Root\Voidmarch.uproject" @Flags -stdout -FullStdOutLogOutput *> $Log
    $ExitStatus=$LASTEXITCODE
}
if($ExitStatus -ne 0 -or !(Select-String -LiteralPath $Log -SimpleMatch "VM $($Mode.ToUpperInvariant()) COMPLETE errors=0" -Quiet)){
    throw "Handling check failed. See $Log"
}
if($Capture){
    foreach($Frame in 1..150){
        $Image=Get-Item -LiteralPath (Join-Path $Dir ('Take-{0:000}.png' -f $Frame))
        if($Image.LastWriteTime -lt $Started -or !$Image.Length){throw "Stale capture $Frame"}
    }
    "150 frames recorded at 30 fps in $Dir"
} else {
    (Select-String -LiteralPath $Log -SimpleMatch 'VM HANDLING cases=').Line
}
"Passed. See $Log"

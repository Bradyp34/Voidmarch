# Capture the staged Windows review using the packaged game. Keep the mixer
# running to exercise the cue path, with output muted at the final submix.
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game="$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe"
$Log="$Root\Saved\PackageAbilityReview.log"
$Dir="$Root\Play\Windows\Voidmarch\Saved\Abilities"
$Started=Get-Date
$Arguments="-game -unattended -NoSplash -NoP4 -VMVerify -VMSeed=481537 -VMAbilityReview -RenderOffscreen -ForceRes -windowed -ResX=1152 -ResY=648 -UseFixedTimeStep -FPS=60 -muteaudio -EnableSound -LogCmds=""LogAudio VeryVerbose"" -abslog=""$Log"""
$Process=Start-Process -FilePath $Game -ArgumentList $Arguments -Wait -PassThru -WindowStyle Hidden
if($Process.ExitCode -or !(Select-String -LiteralPath $Log -SimpleMatch 'VM REEL COMPLETE errors=0' -Quiet)){Get-Content -LiteralPath $Log -Tail 12;throw "Review failed"}
foreach($Frame in 0..699){
    $Image=Get-Item -LiteralPath (Join-Path $Dir ('Cast-{0:0000}.png' -f $Frame))
    if($Image.LastWriteTime -lt $Started -or !$Image.Length){throw "Stale image $Frame"}
}
$Samples=Get-ChildItem -LiteralPath $Dir -Filter '*.pcm'|Where-Object LastWriteTime -ge $Started
if($Samples.Count -ne 82 -or @($Samples|Get-FileHash|Select-Object -ExpandProperty Hash -Unique).Count -ne 82){throw "Cue export mismatch"}
(Select-String -Path $Log -SimpleMatch 'VM REEL scene=').Line
"700 frames and 82 PCM cues verified."

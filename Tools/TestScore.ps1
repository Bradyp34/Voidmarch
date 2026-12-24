# Capture only this standalone game's master submix. Unreal's -muteaudio
# silences the device after the mixer capture. System settings stay untouched.
param([string]$Game="$PSScriptRoot\..\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe")
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Exe=(Get-Item -LiteralPath $Game).FullName
$Run="$Root\Saved\Score\$([guid]::NewGuid().ToString('N'))"
$null=[IO.Directory]::CreateDirectory($Run)
$Log="$Run\Score.log"
$Mix="$Run\Saved\ScoreMix.wav"
# Ignore the focus gain inside this hidden process so the only gain changes
# reaching the recorder are the game's sliders and music director.
$Flags='-game -unattended -NoSplash -NoP4 -nullrhi -AudioMixer -muteaudio -VMScoreCheck -ExecCmds="au.DisableAppVolume 1"'
$Process=Start-Process -FilePath $Exe -ArgumentList "$Flags -UserDir=""$Run"" -abslog=""$Log""" -WindowStyle Hidden -PassThru
if(!$Process.WaitForExit(180000)){
    $Process.Kill()
    throw "Score check timed out in $Run"
}
$Stats=(Select-String -LiteralPath $Log -SimpleMatch 'VM SCORE MIX').Line
$Done=(Select-String -LiteralPath $Log -Pattern 'VM SCORE COMPLETE scenes=15 voices=2 .*errors=0').Line
$Stats
if($Process.ExitCode -or !$Done -or @($Stats).Count -ne 15 -or !(Test-Path -LiteralPath $Mix -PathType Leaf)){
    (Select-String -LiteralPath $Log -Pattern 'VM SCORE FAIL|Fatal error|Error:').Line
    throw "Score check failed in $Run"
}
$Header=Get-Content -LiteralPath $Mix -AsByteStream -TotalCount 44
if([Text.Encoding]::ASCII.GetString($Header,0,4) -ne 'RIFF' -or
    [Text.Encoding]::ASCII.GetString($Header,8,4) -ne 'WAVE' -or
    [BitConverter]::ToUInt32($Header,40)+44 -ne (Get-Item -LiteralPath $Mix).Length){
    throw "Incomplete mixer recording in $Run"
}
$Done
"Master mix saved to $Mix"

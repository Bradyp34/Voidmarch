# Tests bullet contacts and ordnance effects at both motion settings.
# Use the packaged game to record a first-person comparison at 30 fps.
param([switch]$Packaged,[switch]$Capture,[int]$Seed=481537)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
[IO.Directory]::CreateDirectory("$Root\Saved") | Out-Null
$Tag=if($Packaged){'Package'}else{'Editor'}
$Log="$Root\Saved\$($Tag)Impact.log"
$Flags=@('-game','-unattended','-NoP4','-NoSplash','-nosound','-VMVerify',"-VMSeed=$Seed",'-UseFixedTimeStep','-FPS=60','-VMImpactTest')
if($Capture){
    $Flags+=@('-VMImpactCapture','-RenderOffscreen','-ForceRes','-windowed','-ResX=1152','-ResY=648')
}else{$Flags+='-nullrhi'}
$Started=Get-Date
if($Packaged){
    $Game="$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe"
    $Arguments=($Flags -join ' ')+" -abslog=""$Log"""
    $Player=Start-Process -FilePath $Game -ArgumentList $Arguments -WindowStyle Hidden -Wait -PassThru
    $ExitStatus=$Player.ExitCode
    $Dir="$Root\Play\Windows\Voidmarch\Saved\Impacts"
}else{
    $Editor=& "$PSScriptRoot\FindUnreal.ps1" -Tool Commandlet
    & $Editor "$Root\Voidmarch.uproject" @Flags -stdout -FullStdOutLogOutput *> $Log
    $ExitStatus=$LASTEXITCODE
    $Dir="$Root\Saved\Impacts"
}
(Select-String -LiteralPath $Log -Pattern 'VM IMPACT |VM FAIL ').Line
if($ExitStatus -or !(Select-String -LiteralPath $Log -SimpleMatch 'VM IMPACT COMPLETE errors=0' -Quiet)){
    throw "Impact checks failed. See $Log"
}
if($Capture){
    foreach($Frame in 0..539){
        $Image=Get-Item -LiteralPath (Join-Path $Dir ('Hit-{0:0000}.png' -f $Frame))
        if($Image.LastWriteTime -lt $Started -or !$Image.Length){throw "Stale image $Frame"}
    }
    "540 frames verified in $Dir"
}

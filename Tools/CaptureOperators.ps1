# Capture actual roster previews or 16 sequences of 50 frames at 30 fps.
param([switch]$Combat,[int]$Seed=481537,[switch]$Wardrobe)
if($Wardrobe -and $Combat){throw 'Wardrobe is a roster capture only.'}
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game="$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe"
$Mode=if($Combat){'Casts'}elseif($Wardrobe){'Wardrobe'}else{'Roster'}
$Log="$Root\Saved\PackageOperator$Mode.log"
$Dir="$Root\Play\Windows\Voidmarch\Saved"
$Arguments="-game -unattended -NoSplash -NoP4 -VMVerify -VMSeed=$Seed -RenderOffscreen -ForceRes -windowed -UseFixedTimeStep -FPS=60 -abslog=""$Log"""
if($Combat){
    $Arguments+=' -VMAbilityReview -VMOperatorCasts -ResX=1152 -ResY=648 -muteaudio -EnableSound'
    $Template="$Dir\Abilities\Pilot-{0:0000}.png"
    $Total=800
    $Expected='VM REEL COMPLETE errors=0'
}else{
    $Arguments+=' -VMPictures -VMOperatorReview -ResX=1440 -ResY=810 -nosound'
    if($Wardrobe){
        # Development builds only. These are spoiler images, kept out of Review.
        $Arguments+=' -VMWardrobeReview'
        $Template="$Dir\Wardrobe\Wardrobe-{0:00}.png"
    }else{
        $Template="$Dir\Review\Operator-{0:00}.png"
    }
    $Total=14
    $Expected='VM ROSTER COMPLETE operators=14'
}
$Started=Get-Date
$Process=Start-Process -FilePath $Game -ArgumentList $Arguments -Wait -PassThru -WindowStyle Hidden
if($Process.ExitCode -or !(Select-String -LiteralPath $Log -SimpleMatch $Expected -Quiet)){
    throw "Operator review failed. See $Log"
}
for($Frame=0;$Frame -lt $Total;$Frame++){
    $Image=Get-Item -LiteralPath ($Template -f $Frame)
    if($Image.LastWriteTime -lt $Started -or !$Image.Length){throw "Stale image $Frame"}
}
if($Combat){(Select-String -Path $Log -SimpleMatch 'VM REEL scene=').Line}
"Verified $Total frames at $Template"

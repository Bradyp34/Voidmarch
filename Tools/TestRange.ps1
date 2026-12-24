# Run in a disposable profile. -Audio also checks positions and attenuation
# with the Unreal audio mixer enabled and application output muted.
param([switch]$Capture,[switch]$Audio,[string]$Game,
    [ValidateRange(960,3840)][int]$Width=1440,[ValidateRange(600,2160)][int]$Height=810)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
if(!$Game){$Game="$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe"}
$Game=(Get-Item -LiteralPath $Game).FullName
$Out=Join-Path $Root ("Saved\Range\"+[guid]::NewGuid().ToString('N'))
function Invoke-RangeReview([string]$Case,[string]$Flags,[string]$Expected){
    $Log="$Out\$Case.log"
    $Profile="$Out\$Case"
    [IO.Directory]::CreateDirectory($Profile)|Out-Null
    $ArgsLine="-game -unattended -NoSplash -NoP4 -VMVerify -UseFixedTimeStep -FPS=60 $Flags -UserDir=""$Profile"" -abslog=""$Log"""
    $GameProcess=Start-Process -FilePath $Game -ArgumentList $ArgsLine -WindowStyle Hidden -PassThru
    if(!$GameProcess.WaitForExit(480000)){
        $GameProcess.Kill()
        throw "Range replay timed out. Inspect $Log"
    }
    if(!(Test-Path -LiteralPath $Log)){throw "Missing $Log"}
    if($GameProcess.ExitCode -or !(Select-String -LiteralPath $Log -SimpleMatch $Expected -Quiet) -or
        (Select-String -LiteralPath $Log -Pattern 'VM .*FAIL|VM TIMEOUT|Fatal error|Assertion failed' -Quiet)){
        throw "Replay failed. Inspect $Log"
    }
    Select-String -LiteralPath $Log -Pattern 'VM RANGE (VOLLEY|COMPLETE)|VM CORE RANGE COMPLETE|VM BLADE RANGE COMPLETE|VM FIELD AUDIO checks=|VM HIT checks=|VM TRAIT RANGE|VM TRAIT guns=|VM WEAPON FX' |
        ForEach-Object {$_.Line}
}
$Display=if($Capture){"-RenderOffscreen -ForceRes -windowed -ResX=$Width -ResY=$Height -VMPictures"}else{'-nullrhi'}
Invoke-RangeReview 'Blade' "-nosound -VMPlanetTour -VMRange -VMBladeRange -VMSeed=100002 $Display" 'VM BLADE RANGE COMPLETE returns=6 arts=5 errors=0'
if(Get-ChildItem -LiteralPath "$Out\Blade" -Recurse -Filter '*.sav' -File){throw "Blade practice wrote a save under $Out"}
if($Capture){
    foreach($Name in @("75-00-Starter","75-00-Charge","75-00-Swing")+(0..4 | ForEach-Object {"75-{0:00}-Ready" -f $_;"75-{0:00}-Release" -f $_})){
        if(!(Test-Path -LiteralPath "$Out\Blade\Saved\Review\$Name.png")){throw "Missing capture $Name in $Out"}
    }
}
Invoke-RangeReview 'Range' "-nosound -VMPlanetTour -VMRange -VMSeed=100002 $Display" 'VM RANGE COMPLETE guns=24 errors=0'
Invoke-RangeReview 'Ordnance' "-nosound -VMPlanetTour -VMRange -VMCoreRange -VMSeed=100002 $Display" 'VM CORE RANGE COMPLETE powers=12 errors=0'
if(Get-ChildItem -LiteralPath "$Out\Ordnance" -Recurse -Filter '*.sav' -File){throw "Ordnance practice wrote a save under $Out"}
if($Capture){
    foreach($Name in @("73-00-Starter","73-00-Flight")+(0..11 | ForEach-Object {"73-{0:00}-Ready" -f $_;"73-{0:00}-Release" -f $_})){
        if(!(Test-Path -LiteralPath "$Out\Ordnance\Saved\Review\$Name.png")){throw "Missing capture $Name in $Out"}
    }
}
if(!(Select-String -LiteralPath "$Out\Range.log" -SimpleMatch 'VM TRAIT RANGE guns=24 errors=0' -Quiet)){throw "Missing gun trait results in $Out"}
$Saves=@(Get-ChildItem -LiteralPath "$Out\Range" -Recurse -Filter '*.sav' -File)
if($Saves.Count){throw "Range wrote a save under $Out"}
if($Capture){
    foreach($Name in @('71-Plain')+(0..23|ForEach-Object {'71-Gun-{0:00}' -f $_})){
        if(!(Test-Path -LiteralPath "$Out\Range\Saved\Review\$Name.png")){throw "Missing capture $Name in $Out"}
    }
    foreach($Name in 'Range','Plate','Shield','Volley','Cluster'){
        if(!(Test-Path -LiteralPath "$Out\Range\Saved\Review\70-$Name.png")){throw "Missing capture $Name in $Out"}
    }
}
if($Audio){
    Invoke-RangeReview 'Sound' '-nullrhi -VMSeed=481537 -VMFieldReview -AudioMixer -muteaudio' 'VM VERIFY COMPLETE errors=0'
    if(!(Select-String -LiteralPath "$Out\Sound.log" -SimpleMatch 'live=1 errors=0' -Quiet)){throw "Missing mixer result in $Out"}
}
"Range verification passed. Logs in $Out"

# Capture the ordinary campaign UI and the armory using disposable profiles.
# TestRouteChart.ps1 -Capture adds the equipment comparison and squad fixtures.
param([ValidateRange(960,3840)][int]$Width=1440,
    [ValidateRange(540,2160)][int]$Height=810)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game=(Get-Item -LiteralPath "$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe").FullName
$Out=Join-Path $Root ("Saved\Interface\"+[guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($Out) | Out-Null
function Invoke-InterfaceCapture([string]$Name,[string]$Flags,[string[]]$Frames) {
    $Log="$Out\$Name.log"
    $Common="-game -nosound -unattended -NoP4 -NoSplash -VMVerify -VMSeed=481537 -UseFixedTimeStep -FPS=60"
    $Render="-RenderOffscreen -ForceRes -windowed -ResX=$Width -ResY=$Height -VMPictures"
    $Arguments="$Common $Render $Flags -UserDir=""$Out\$Name"" -abslog=""$Log"""
    $Process=Start-Process -FilePath $Game -ArgumentList $Arguments -WindowStyle Hidden -Wait -PassThru
    if($Process.ExitCode -ne 0 -or !(Test-Path -LiteralPath $Log) -or
        (Select-String -LiteralPath $Log -Pattern 'VM FAIL|VM TIMEOUT|Assertion failed|Fatal error' -Quiet)){
        throw "Interface replay failed. See $Log"
    }
    $Review="$Out\$Name\Saved\Review"
    foreach($Frame in $Frames) {
        if(!(Test-Path -LiteralPath "$Review\$Frame.png")){throw "Missing $Frame in $Review"}
    }
    "Review $Name in $Review"
}
Invoke-InterfaceCapture 'Loadout' '-VMLoadoutReview' @('46-Loadout','46-Active','46-Passive','46-Guns',
    '46-Secret','46-Recruit','46-Blade','46-Sealed','46-Scroll')
Invoke-InterfaceCapture 'Campaign' '' @('00-Title','01-Base','01-Operators','01-Armory','02-Deploy',
    '03-Earth','04-ADS','07-Loot','09-Finish','11-Records')
foreach($Marker in 'VM COMPARE gear=','VM VERIFY COMPLETE errors=0'){
    if(!(Select-String -LiteralPath "$Out\Campaign.log" -SimpleMatch $Marker -Quiet)){
        throw "Missing $Marker in $Out\Campaign.log"
    }
}
"Interface replay passed at $Width x $Height"

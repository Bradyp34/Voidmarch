# Run the route input replay against a Development package. Optional captures
# use a separate process and disposable user folder. No player data is loaded.
param([switch]$Capture, [int]$Width=1440, [int]$Height=810)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game=(Get-Item -LiteralPath "$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe").FullName
$Out=Join-Path $Root ("Saved\Chart\"+[guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($Out) | Out-Null
function Invoke-ChartReview([string]$Name,[string]$Flags) {
    $Log="$Out\$Name.log"
    $Common="-game -nosound -unattended -NoP4 -NoSplash -VMVerify -VMSeed=481537 -UseFixedTimeStep -FPS=60"
    $Arguments="$Common $Flags -UserDir=""$Out\$Name"" -abslog=""$Log"""
    $Process=Start-Process -FilePath $Game -ArgumentList $Arguments -WindowStyle Hidden -Wait -PassThru
    if($Process.ExitCode -ne 0 -or !(Test-Path -LiteralPath $Log) -or
        (Select-String -LiteralPath $Log -Pattern 'VM FAIL|VM TIMEOUT|Assertion failed|Fatal error' -Quiet)){
        throw "Chart review failed. Check $Log"
    }
}
Invoke-ChartReview 'Input' '-nullrhi -VMChartTest'
if(!(Select-String -LiteralPath "$Out\Input.log" -SimpleMatch 'VM CHART INPUT COMPLETE errors=0' -Quiet)){
    throw "Missing input result. See $Out\Input.log"
}
"Route input passed. Logs in $Out"
if($Capture) {
    Invoke-ChartReview 'Art' "-RenderOffscreen -ForceRes -windowed -ResX=$Width -ResY=$Height -VMPictures -VMWorldReview"
    $Review="$Out\Art\Saved\Review"
    $Expected=@('48-Map','48-Boss','48-Sectors','48-Gate','49-Draft','49-Archive','49-Spool','49-Meteor',
        '50-Branch-A','50-Branch-B','50-Unequipped','50-Path',
        '51-Spawn','51-Approach','53-Upgrades','53-Stock','54-Finds','55-Tree','55-Exchange',
        '55-Kit','55-Class','57-Lineup-0','57-Lineup-1','57-Lineup-2',
        '59-Shrine','59-Vault','59-Trial','60-Echoes','60-Archive','60-Activation',
        '61-Junction','61-Choice','61-Preview','61-Overload','61-Shelter','61-Cache',
        '63-Bank','63-Legend','63-Aura','63-Armory','63-Passive','63-Proof',
        '65-Offer','65-Bag','65-Prime',
        '66-Vault','66-Pad','66-Start','66-Progress','66-Dash','66-Clear',
        '67-Recipes','67-Primed','67-Shatter','67-Wildfire','67-Conduction','67-Collapse','67-Steam','67-Stasis','67-Cache',
        '68-Wait','68-Backblast','68-Choice','68-Kit','68-Ready','68-Move-0','68-Move-1','68-Move-2',
        '68-Move-6','68-Move-8','68-Move-15','68-Move-12','68-Move-18',
        '69-Checklist','69-Map','69-Claim','69-Storm','70-Throw','70-Swing','71-Stock','71-Kit','71-Field',
        '72-Blocked','72-Capture','72-Down','72-Extract','73-Cache','73-Bag','73-Pickup','73-Shop',
        '74-Trials','75-Cache','75-Bag','75-Pickup','75-Shop',
        '76-Service','76-Shatter','76-Contrast','76-Rifle','76-Pause','76-Settings','76-Controls','76-Squad','77-Risk','77-Elite','77-Finale','78-Atlas','78-Continue','78-Departure','78-Deimos') + (0..9 | ForEach-Object {"78-Bosses-$_"}) + (0..5 | ForEach-Object {"50-Planet-$_","65-Combo-$_","69-Crown-$_"})
    foreach($Label in $Expected) {
        if(!(Test-Path -LiteralPath "$Review\$Label.png")){throw "Missing capture $Label in $Review"}
    }
    "Captured $($Expected.Count) frames in $Review"
}

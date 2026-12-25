# Exercise each isolated planet and its extraction, first solo and then on loopback.
# Use TestCampaign.ps1 to cover continuous pushes from Earth through the Outer Ruins.
param([switch]$Packaged,[ValidateRange(1,2147483647)][int]$Seed=481537,[ValidateRange(1024,65535)][int]$Port=17993)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Dir="$Root\Saved\Planets\$([guid]::NewGuid().ToString('N'))"
$Game="$Root\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe"
$Project=''
if(!$Packaged){
    $Game=& "$PSScriptRoot\FindUnreal.ps1" -Tool Commandlet
    $Project="""$Root\Voidmarch.uproject"" "
}
$Flags="-game -nullrhi -nosound -unattended -NoSplash -NoP4 -NoSteam -multihome=127.0.0.1 -VMPlanetTest -VMNetCheck -VMSeed=$Seed -seconds=210"
$Peers=@{}
function Start-PlanetPeer([string]$Role,[string]$Address){
    [IO.Directory]::CreateDirectory("$Dir\$Role") | Out-Null
    $Arguments="$Project$Address $Flags -UserDir=""$Dir\$Role"" -abslog=""$Dir\$Role.log"""
    $Peers[$Role]=Start-Process -FilePath $Game -ArgumentList $Arguments -PassThru -WindowStyle Hidden
}
function Read-PlanetResult([string]$Role){
    $Peer=$Peers[$Role]
    $Log="$Dir\$Role.log"
    if(!$Peer.WaitForExit(270000)){throw "$Role timed out. See $Log"}
    if($Peer.ExitCode -ne 0 -or !(Test-Path -LiteralPath $Log) -or
        (Select-String -LiteralPath $Log -Pattern 'VM PLANET FAIL|Fatal error|Error:|Assertion failed|Unhandled Exception' -Quiet)){
        throw "$Role failed with exit code $($Peer.ExitCode). See $Log"
    }
    $Checks=@(Select-String -LiteralPath $Log -Pattern "VM PLANET CHECK $Role (world=\d+ check=\w+ layout=-?\d+)" |
        ForEach-Object { $_.Matches[0].Groups[1].Value })
    if($Checks.Count -ne 60 -or !(Select-String -LiteralPath $Log -SimpleMatch "VM PLANET PASS $Role worlds=6 checks=60" -Quiet)){
        throw "Incomplete $Role run. See $Log"
    }
    $Caches=@(Select-String -LiteralPath $Log -SimpleMatch "VM PLANET CACHE $Role ")
    if($Caches.Count -ne 6){throw "Expected one cache claim per objective. See $Log"}
    $Index=0
    foreach($World in 0..5){
        $Bonus=($World%2) -bxor [int]($Role -eq 'guest')
        $Expected="VM PLANET CACHE $Role world=$World bonus=$Bonus slot=$($World%3) claims=1 insight=2"
        if(!$Caches[$World].Line.EndsWith($Expected)){throw "Wrong cache receipt on world $World. See $Log"}
        foreach($Check in 'blocked','restored','wiped','objective','cache','boss3','depot4','hunt5','boss6','extracted'){
            if($Checks[$Index++] -cnotlike "world=$World check=$Check layout=*"){throw "Missing $Role $Check on world $World. See $Log"}
        }
    }
    $Checks
}
try {
    Start-PlanetPeer solo '/Game/Maps/Relay -VMPlanetSolo'
    $Solo=Read-PlanetResult solo
    "Solo passed all 60 checks. Starting two-player test."
    Start-PlanetPeer host "/Game/Maps/Relay?listen -port=$Port"
    $Limit=(Get-Date).AddSeconds(150)
    while(!(Test-Path -LiteralPath "$Dir\host.log") -or
        !(Select-String -LiteralPath "$Dir\host.log" -Pattern "listening on (port |127\.0\.0\.1:)$Port\b|Load map complete /Game/Maps/Relay" -Quiet)){
        if($Peers.host.HasExited -or (Get-Date) -gt $Limit){throw "Host did not start. See $Dir\host.log"}
        Start-Sleep -Milliseconds 500
    }
    Start-PlanetPeer guest "127.0.0.1:$Port"
    $Guest=Read-PlanetResult guest
    $Server=Read-PlanetResult host
    if(($Server -join ',') -ne ($Guest -join ',') -or ($Solo -join ',') -ne ($Server -join ',')){
        throw "The three processes observed different planet layouts or events. See $Dir"
    }
    "Planet checks passed on six worlds for solo, host and guest. Logs in $Dir"
} finally {
    foreach($Peer in $Peers.Values){if(!$Peer.HasExited){$Peer.Kill()}}
}

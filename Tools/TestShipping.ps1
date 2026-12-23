#requires -Version 7.0
param([string] $Archive, [string] $PreviousSaved)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\Shipping\Manifest.ps1"

if (!$Archive) { $Archive = "$Destination\$ZipName" }
$File = Get-Item -LiteralPath $Archive
if ($File.Name -cne $ZipName) { throw "Expected $ZipName" }
$Hash = (Get-FileHash -LiteralPath $File.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
$Sidecar = Get-Content -LiteralPath "$($File.FullName).sha256" -Raw
if ($Sidecar.TrimEnd() -cne "$Hash  $ZipName") { throw 'Archive checksum or sidecar filename mismatch.' }
Assert-VMShippingPayload $File.FullName
Write-Output "SHA256 $Hash"
if (!$PreviousSaved) { return }

# Optional, offline rehearsal using a disposable prior profile. Never launch
# the game, guess a user's profile path or write to the supplied directory.
$Previous = (Get-Item -LiteralPath $PreviousSaved).FullName
$Save = 'SaveGames\Voidmarch_1.sav'
$Settings = 'Config\Windows\GameUserSettings.ini'
$Files = @($Save, $Settings)
$Expected = @{}
foreach ($Name in $Files) {
    $Source = Get-Item -LiteralPath "$Previous\$Name"
    if ($Source.Length -le 4 -or $Source.LinkType) { throw "Invalid test input $Name" }
    $Expected[$Name] = (Get-FileHash -LiteralPath $Source.FullName -Algorithm SHA256).Hash
}
$Magic = Get-Content -LiteralPath "$Previous\$Save" -AsByteStream -TotalCount 4
if ([Text.Encoding]::ASCII.GetString($Magic) -cne 'GVAS') { throw 'Expected an Unreal SaveGame header.' }

$Run = "$Root\Saved\ShippingChecks\$([guid]::NewGuid())"
if ($Run.StartsWith("$Previous\", [StringComparison]::OrdinalIgnoreCase)) {
    throw 'Use a separate previous Saved folder.'
}
$null = New-Item -ItemType Directory -Path "$Run\Clean"
if (Get-ChildItem -LiteralPath "$Run\Clean" -Force) { throw 'Dirty clean profile.' }
foreach ($Branch in 'Backup','Upgrade','Failed','Recovery') {
    $From = if ($Branch -eq 'Backup') { $Previous } else { "$Run\Backup\Saved" }
    foreach ($Name in $Files) {
        $Target = "$Run\$Branch\Saved\$Name"
        $null = [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($Target))
        [IO.File]::Copy("$From\$Name", $Target, $false)
        if ((Get-FileHash -LiteralPath $Target).Hash -ne $Expected[$Name]) {
            throw "$Branch copy mismatch for $Name"
        }
    }
    if ($Branch -eq 'Failed') {
        # Inject a truncated write only into the unique scratch copy.
        [IO.File]::WriteAllBytes("$Run\Failed\Saved\$Save", [byte[]] $Magic)
        if ((Get-FileHash -LiteralPath "$Run\Failed\Saved\$Save").Hash -eq $Expected[$Save]) {
            throw 'Failed to detect a truncated checkpoint.'
        }
    }
}
foreach ($Name in $Files) {
    if ((Get-FileHash -LiteralPath "$Previous\$Name").Hash -ne $Expected[$Name]) {
        throw "Input changed during the rehearsal. Check $Name before proceeding."
    }
}
Write-Output "Clean profile prepared, upgrade copied, truncation detected, recovery matched. Private test folders under $Run"

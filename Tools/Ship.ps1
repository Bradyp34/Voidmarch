#requires -Version 7.0
param([switch] $ArchiveOnly)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\Shipping\Manifest.ps1"

$Project = "$Root\Voidmarch.uproject"
$UAT = & "$PSScriptRoot\FindUnreal.ps1" -Tool Package
$EngineRoot = (Get-Item -LiteralPath $UAT).Directory.Parent.Parent.Parent.FullName
$Version = Get-Content -LiteralPath "$EngineRoot\Engine\Build\Build.version" -Raw | ConvertFrom-Json
if ($Version.PatchVersion -ne 4) { throw 'This candidate requires Unreal Engine 5.7.4.' }
if (!$ArchiveOnly) {
    & $UAT BuildCookRun -WaitForUATMutex "-project=$Project" -noP4 -platform=Win64 -clientconfig=Shipping -nocompileeditor -skipbuildeditor -build -cook -stage -pak -archive "-archivedirectory=$Destination" -nodebuginfo -unattended -utf8output '-ubtargs=-WaitMutex -MaxParallelActions=1 -NoXGE -NoUBA'
    if ($LASTEXITCODE -ne 0) { throw "Shipping BuildCookRun failed with exit code $LASTEXITCODE" }
}

$Stage = "$Destination\Windows"
$Sources = $Extras.Clone()
$Sources[$Installer] = "$EngineRoot\$Installer"
foreach ($Name in $Required + $Optional) {
    $Path = "$Stage\$Name"
    if ($Name -cin $Optional -and !(Test-Path -LiteralPath $Path -PathType Leaf)) { continue }
    $Sources[$Name] = (Get-Item -LiteralPath $Path).FullName
}
foreach ($Path in $Sources.Values) {
    $File = Get-Item -LiteralPath $Path
    if ($File.LinkType -or $File.Length -le 0) { throw "Invalid payload source $Path" }
}

$Final = "$Destination\$ZipName"
$Temp = "$Destination\$([guid]::NewGuid()).zip"
try {
    $Zip = [IO.Compression.ZipFile]::Open($Temp, [IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($Name in ($Sources.Keys | Sort-Object)) {
            [IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
                $Zip, $Sources[$Name], "Voidmarch/$Name", [IO.Compression.CompressionLevel]::Fastest
            ) | Out-Null
        }
    } finally { $Zip.Dispose() }
    Assert-VMShippingPayload $Temp $Sources
    $Hash = (Get-FileHash -LiteralPath $Temp -Algorithm SHA256).Hash.ToLowerInvariant()
    "$Hash  $ZipName" | Set-Content -LiteralPath "$Temp.sha256" -Encoding ascii
    [IO.File]::Move($Temp, $Final, $true)
    [IO.File]::Move("$Temp.sha256", "$Final.sha256", $true)
    Get-Item -LiteralPath $Final, "$Final.sha256" | Select-Object FullName, Length
} finally {
    foreach ($Path in $Temp, "$Temp.sha256") {
        if (Test-Path -LiteralPath $Path) { Remove-Item -LiteralPath $Path }
    }
}

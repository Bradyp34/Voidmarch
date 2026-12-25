# Check the complete Git index, including the proposed commit. No engine install required.
# This is a guard against common accidents. Review the staged diff before sharing.
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false  # git grep returns 1 for a clean scan
$Root = (Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Paths = (git -C $Root ls-files --cached -z) -split "\x00" | Where-Object { $_ }
if ($LASTEXITCODE -ne 0 -or !$Paths) { throw 'Cannot read the Git index. Stage the project first.' }

$Blocked = $Paths | Where-Object {
    $_ -match '(^|/)(Binaries|Saved|Intermediate|DerivedDataCache|Play|\.vs|__pycache__)/' -or
    $_ -match '\.(sav|log|pdb|dll|exe|pak|ucas|utoc|zip|dmp|key|pem|pfx|p12|keystore)$' -or
    $_ -match '(^|/)(\.env(\..*)?|credentials\.json|id_rsa|id_ed25519)$'
}
if ($Blocked) { throw "Remove generated or private files from the index: $($Blocked -join ', ')" }

# Scan text blobs only. Never echo the matching lines.
$Patterns = @(
    '-e', '(security_?token|access_?token|api_?key|client_?secret|password)[" ]*[[:space:]]*[:=]',
    '-e', 'BEGIN ([A-Z0-9]+ )?PRIVATE KEY|github_pat_[[:alnum:]_]{20,}|gh[pousr]_[[:alnum:]]{30,}',
    '-e', '[A-Z]:[\\/]+Users[\\/]|/(Users|home)/[^/[:space:]]+/'
)
$Sensitive = git -C $Root grep --cached -I -i -l -E @Patterns --
if ($LASTEXITCODE -eq 0) { throw "Check for credentials or local profile paths in: $($Sensitive -join ', ')" }
if ($LASTEXITCODE -ne 1) { throw 'Git could not scan the staged text files.' }

$Required = @(
    'Voidmarch.uproject', 'Config/DefaultEngine.ini', 'Config/DefaultGame.ini', 'Config/DefaultInput.ini',
    'Source/Voidmarch.Target.cs', 'Source/VoidmarchEditor.Target.cs', 'Source/Voidmarch/Voidmarch.Build.cs',
    'Source/Voidmarch/Voidmarch.cpp', 'Content/Maps/Relay.umap', 'Content/Surface/M_Composite.uasset',
    'Content/Surface/M_Vault.uasset', 'Build.ps1', 'Tools/FindUnreal.ps1', 'Tools/Verify.ps1', 'Tools/Package.ps1'
)
# Sound names loaded at startup by AVMState::BeginPlay.
foreach ($Sound in 'Pulse Split Rail Spore Rift Cinder Click Confirm Alert Hit Break Blast Step Rise Rack Snarl'.Split(' ')) {
    $Required += "Content/Audio/$Sound.uasset"
}
foreach ($Loop in 'Hangar Earth Luna Mars Europa Belt Ruins Guardian Finale Deimos Io Titan Neptune'.Split(' ')) {
    $Required += "Content/Audio/Score/$Loop.uasset"
}
foreach ($Effect in 'Solar Icebreaker Starfall Lifeline WinterRot Thunderhead'.Split(' ')) {
    $Required += "Content/Audio/Combos/$Effect.uasset"
}
foreach ($Effect in 'Pounce Crush Lock Shatter Plate Low'.Split(' ')) {
    $Required += "Content/Audio/Field/$Effect.uasset"
}
foreach ($Effect in 'Charge Crack Claim'.Split(' ')) {
    $Required += "Content/Audio/Crowns/$Effect.uasset"
}
foreach ($Effect in 'Arm Release'.Split(' ')) {
    $Required += "Content/Audio/Links/$Effect.uasset"
}
foreach ($Effect in 'Deflect Lift Snap'.Split(' ')) {
    $Required += "Content/Audio/Evade/$Effect.uasset"
}
foreach ($Effect in 'Bolt Step Link'.Split(' ')) {
    $Required += "Content/Audio/Mastery/$Effect.uasset"
}
foreach ($Effect in 'Bind Pulse Bloom Rend'.Split(' ')) {
    $Required += "Content/Audio/Awaken/$Effect.uasset"
}
foreach ($Effect in 'Gather Break Sunder'.Split(' ')) {
    $Required += "Content/Audio/Ruptures/$Effect.uasset"
}
foreach ($Effect in 'Drive Ward Quake Splinter Surge Mantle'.Split(' ')) {
    $Required += "Content/Audio/ClassMoves/$Effect.uasset"
}
foreach ($Effect in 'Shatter Wildfire Conduction Collapse Steam Stasis'.Split(' ')) {
    $Required += "Content/Audio/Reactions/$Effect.uasset"
}
$Missing = $Required | Where-Object { $_ -cnotin $Paths }
if ($Missing) { throw "Missing from the index: $($Missing -join ', ')" }

function Read-StagedVoidmarchText([string]$Path) {
    $Lines = git -C $Root cat-file blob ":$Path"
    if ($LASTEXITCODE -ne 0 -or !$Lines) { throw "Empty or unreadable staged file: $Path" }
    return $Lines -join [Environment]::NewLine
}

try { $Project = Read-StagedVoidmarchText 'Voidmarch.uproject' | ConvertFrom-Json }
catch { throw 'Invalid staged Voidmarch.uproject. Check the JSON.' }
if (!$Project.FileVersion -or 'Voidmarch' -cnotin $Project.Modules.Name) {
    throw 'Missing descriptor version or Voidmarch module.'
}
foreach ($Path in $Paths -like '*.ps1') {
    $Errors = $null
    $null = [System.Management.Automation.Language.Parser]::ParseInput((Read-StagedVoidmarchText $Path), [ref]$null, [ref]$Errors)
    if ($Errors) { throw "PowerShell syntax error in $Path at line $($Errors[0].Extent.StartLineNumber)." }
}
Write-Output "Repository check passed for $($Paths.Count) indexed files."

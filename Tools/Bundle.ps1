# Bundle only the game distribution. Never include a host's player ID, logs or save games.
$ErrorActionPreference="Stop"
Add-Type -AssemblyName System.IO.Compression.FileSystem
$Project=(Get-Item "$PSScriptRoot\..").FullName
$Root=(Get-Item "$Project\Play\Windows").FullName
$Path="$Project\Play\Voidmarch-Windows.zip"
$Temp="$Project\Play\Voidmarch-$([guid]::NewGuid()).zip"
if(!(Test-Path -LiteralPath "$Root\Voidmarch.exe")){throw 'Package the game first.'}
Copy-Item -Path "$PSScriptRoot\Distribution\*" -Destination $Root -Force
$Zip=[IO.Compression.ZipFile]::Open($Temp,[IO.Compression.ZipArchiveMode]::Create)
try {
    $Files=Get-ChildItem -LiteralPath $Root -Recurse -File
    foreach ($File in $Files) {
        $Name=$File.FullName.Substring($Root.Length+1).Replace('\','/')
        if($Name -match '(^|/)(Saved|Intermediate|DerivedDataCache)/|\.pdb$|^Manifest_'){continue}
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($Zip,$File.FullName,"Voidmarch/$Name",[IO.Compression.CompressionLevel]::Fastest) | Out-Null
    }
} finally {$Zip.Dispose()}
$Read=[IO.Compression.ZipFile]::OpenRead($Temp)
try {
    foreach($Name in @('Voidmarch.exe','Host LAN.cmd','Two-player test.cmd','Planet tour.cmd','Surge practice.cmd','Echo trials.cmd','Reaction practice.cmd','Link practice.cmd','Redline practice.cmd','Class practice.cmd','Boss practice.cmd','Relic practice.cmd','Mastery practice.cmd','Crown hunts.cmd','Weapon range.cmd','Ordnance range.cmd','Blade range.cmd','Quick start.txt','Voidmarch/Binaries/Win64/Voidmarch.exe','Voidmarch/Content/Paks/Voidmarch-Windows.ucas')){
        $Entry=$Read.GetEntry("Voidmarch/$Name")
        if(!$Entry -or $Entry.Length -ne (Get-Item -LiteralPath "$Root\$Name").Length){throw "Bad entry $Name"}
    }
    if($Read.Entries.FullName -match '/Saved/'){throw 'Unexpected user files'}
    "$($Read.Entries.Count) packaged files verified."
} finally {$Read.Dispose()}
[IO.File]::Copy($Temp,$Path,$true)
Remove-Item -LiteralPath $Temp
Get-Item -LiteralPath $Path | Select-Object FullName,Length

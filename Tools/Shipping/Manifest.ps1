# Exact, case-sensitive ZIP paths relative to the single Voidmarch folder.
$Release = '0.2.0-rc.1'
$Root = (Get-Item -LiteralPath "$PSScriptRoot\..\..").FullName
$Destination = "$Root\Play\Shipping\$Release"
$ZipName = "Voidmarch-$Release-Windows.zip"
$GameBinary = 'Voidmarch/Binaries/Win64/Voidmarch-Win64-Shipping.exe'
$Installer = 'Engine/Extras/Redist/en-us/vc_redist.x64.exe'
$Extras = @{
    'Host LAN.cmd' = "$Root\Tools\Distribution\Host LAN.cmd"
    'Quick start.txt' = "$PSScriptRoot\Quick start.txt"
}
$Required = @(
    'Voidmarch.exe'
    $GameBinary
    'Voidmarch/Content/Paks/global.ucas'
    'Voidmarch/Content/Paks/global.utoc'
    'Voidmarch/Content/Paks/Voidmarch-Windows.pak'
    'Voidmarch/Content/Paks/Voidmarch-Windows.ucas'
    'Voidmarch/Content/Paks/Voidmarch-Windows.utoc'
    'Voidmarch/Binaries/Win64/D3D12/x64/D3D12Core.dll'
    'Voidmarch/Binaries/Win64/tbb12.dll'
    'Voidmarch/Binaries/Win64/tbbmalloc.dll'
    'Engine/Binaries/ThirdParty/Ogg/Win64/VS2015/libogg_64.dll'
    'Engine/Binaries/ThirdParty/Vorbis/Win64/VS2015/libvorbis_64.dll'
    'Engine/Binaries/ThirdParty/Vorbis/Win64/VS2015/libvorbisfile_64.dll'
    'Engine/Binaries/ThirdParty/Windows/XAudio2_9/x64/xaudio2_9redist.dll'
    'Engine/Content/Renderer/TessellationTable.bin'
    'Engine/Content/Slate/Cursor/invisible.cur'
)
# Packaging varies with the linked engine plugins. Omit graphics debugging
# layers, tour launchers, symbols, manifests and all unlisted staged files.
$Optional = @(
    'Engine/Binaries/ThirdParty/DbgHelp/dbghelp.dll'
    'Engine/Binaries/ThirdParty/MsQuic/v220/win64/msquic.dll'
    'Engine/Binaries/ThirdParty/NVIDIA/NVaftermath/Win64/GFSDK_Aftermath_Lib.x64.dll'
    'Engine/Plugins/NNE/NNERuntimeORT/Binaries/ThirdParty/Onnxruntime/Win64/onnxruntime.dll'
    'Voidmarch/Binaries/Win64/DML/x64/DirectML.dll'
)

function Assert-VMShippingPayload([string] $Path, [hashtable] $Sources = @{}) {
    $Seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    $Mandatory = $Required + $Installer + @($Extras.Keys)
    $Allowed = $Mandatory + $Optional
    $Zip = [IO.Compression.ZipFile]::OpenRead($Path)
    try {
        foreach ($Entry in $Zip.Entries) {
            $Name = $Entry.FullName
            if (!$Name.StartsWith('Voidmarch/', [StringComparison]::Ordinal)) { throw "Unexpected root $Name" }
            $Name = $Name.Substring('Voidmarch/'.Length)
            if ($Name -cnotin $Allowed -or !$Seen.Add($Name) -or $Entry.Length -le 0) {
                throw "Unlisted, duplicate or empty payload file $Name"
            }
            if ($Name -match '\.(exe|dll)$') {
                $Reader = [IO.BinaryReader]::new($Entry.Open())
                try {
                    $Header = $Reader.ReadBytes(4096)
                    $Offset = [BitConverter]::ToInt32($Header, 60)
                    if ($Header[0] -ne 0x4D -or $Header[1] -ne 0x5A -or $Offset -lt 64 -or
                        $Offset + 24 -gt $Header.Length -or [BitConverter]::ToUInt32($Header, $Offset) -ne 0x4550) {
                        throw "Invalid Windows executable $Name"
                    }
                    $Machine = [BitConverter]::ToUInt16($Header, $Offset + 4)
                    $IsDll = [bool]([BitConverter]::ToUInt16($Header, $Offset + 22) -band 0x2000)
                    if ($IsDll -ne $Name.EndsWith('.dll') -or ($Machine -ne 0x8664 -and
                        !($Name -eq $Installer -and $Machine -eq 0x14C))) {
                        throw "Unexpected binary type or architecture $Name"
                    }
                    if ($Name -eq 'Voidmarch.exe') {
                        $Resources = [Text.Encoding]::Unicode.GetString($Reader.ReadBytes(4MB))
                        if (!$Resources.Replace('\','/').Contains($GameBinary)) {
                            throw 'Bootstrap does not reference the Shipping executable.'
                        }
                    }
                } finally { $Reader.Dispose() }
            }
            # Read every compressed stream and compare against the original
            # payload when bundling. Always verify the two launch instructions.
            $Stream = $Entry.Open()
            try { $Digest = (Get-FileHash -InputStream $Stream -Algorithm SHA256).Hash }
            finally { $Stream.Dispose() }
            $Original = if ($Sources.Count) { $Sources[$Name] } else { $Extras[$Name] }
            if ($Original -and $Digest -ne (Get-FileHash -LiteralPath $Original -Algorithm SHA256).Hash) {
                throw "Source mismatch $Name"
            }
        }
        foreach ($Name in $Mandatory + @($Sources.Keys)) {
            if (!$Seen.Contains($Name)) { throw "Missing $Name" }
        }
        Write-Output "Verified $($Seen.Count) Shipping files."
    } finally { $Zip.Dispose() }
}

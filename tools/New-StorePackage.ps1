[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Stage,
    [Parameter(Mandatory)][string]$IdentityName,
    [Parameter(Mandatory)][string]$Publisher,
    [Parameter(Mandatory)][string]$PublisherDisplayName,
    [Parameter(Mandatory)][version]$PackageVersion,
    [Parameter(Mandatory)][string]$Output,
    [string]$DisplayName = 'Andiya',
    [string]$MakeAppx = 'makeappx.exe'
)
$ErrorActionPreference = 'Stop'
$stagePath = (Resolve-Path -LiteralPath $Stage).Path
if (!(Test-Path -LiteralPath (Join-Path $stagePath 'bin/Andiya.exe'))) {
    throw 'Stage must point to the deployed Windows x64 install tree.'
}
if ($PackageVersion.Major -lt 1 -or $PackageVersion.Revision -ne 0) {
    throw 'Use a four-part Store version with a positive major number and a zero revision.'
}
$outputPath = [IO.Path]::GetFullPath($Output)
if ($outputPath.StartsWith($stagePath + '\', [StringComparison]::OrdinalIgnoreCase)) {
    throw 'Choose an output path outside the staged install.'
}
$temp = New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid()))
try {
    [xml]$manifest = Get-Content -Raw -LiteralPath "$PSScriptRoot/../packaging/windows/AppxManifest.xml"
    $manifest.Package.Identity.Name = $IdentityName
    $manifest.Package.Identity.Publisher = $Publisher
    $manifest.Package.Identity.Version = $PackageVersion.ToString()
    $manifest.Package.Properties.DisplayName = $DisplayName
    $manifest.Package.Properties.PublisherDisplayName = $PublisherDisplayName
    $visual = $manifest.SelectSingleNode('//*[local-name()="VisualElements"]')
    $visual.SetAttribute('DisplayName', $DisplayName)
    $manifest.Save("$temp/AppxManifest.xml")
    $map = [Collections.Generic.List[string]]::new()
    $map.Add('[Files]')
    $map.Add('"' + "$temp\AppxManifest.xml" + '" "AppxManifest.xml"')
    foreach ($file in Get-ChildItem -LiteralPath $stagePath -Recurse -File) {
        $relative = $file.FullName.Substring($stagePath.Length + 1)
        $map.Add('"' + $file.FullName + '" "' + $relative + '"')
    }
    Add-Type -AssemblyName System.Drawing
    $icon = [Drawing.Image]::FromFile((Resolve-Path "$PSScriptRoot/../assets/andiya-256.png").Path)
    try {
        foreach ($size in 44, 50, 150) {
            $logoPath = "$temp\Logo$size.png"
            $bitmap = [Drawing.Bitmap]::new($icon, $size, $size)
            try { $bitmap.Save($logoPath, [Drawing.Imaging.ImageFormat]::Png) }
            finally { $bitmap.Dispose() }
            $map.Add('"' + $logoPath + '" "Assets\Logo' + $size + '.png"')
        }
    } finally { $icon.Dispose() }
    [IO.File]::WriteAllLines("$temp/files.txt", $map, [Text.Encoding]::UTF8)
    & $MakeAppx pack /f "$temp/files.txt" /p $outputPath /h SHA256 /no
    if ($LASTEXITCODE -ne 0) { throw "MakeAppx failed with exit code $LASTEXITCODE" }
} finally {
    # This directory contains only the mapping file, manifest and generated logos.
    Get-ChildItem -LiteralPath $temp.FullName -File | Remove-Item
    Remove-Item -LiteralPath $temp.FullName
}

# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Tank Director contributors

#Requires -Version 5.1
<#
.SYNOPSIS
    Package a compiled control center build into slim and optional GPL-3.0 full release ZIP archives.

.DESCRIPTION
    Produces dist/TankRun-Control-Center-v<version>.zip containing exactly:

        addons/sourcemod/plugins/tankdirector_menu.smx
        addons/sourcemod/gamedata/tankrun_firstrock.txt
        addons/sourcemod/gamedata/tankrun_wipe.txt
        addons/sourcemod/gamedata/tankrun_rocktarget.txt

    When -Full is passed, also produces dist/TankRun-Control-Center-v<version>-full.zip
    containing the compiled plugin, all three gamedata files, complete scripting/ sources
    (.sp and .inc), configs/, tools/, LICENSE, NOTICE, SOURCE.md, a bundle README.md, and
    an internal SHA256SUMS.txt manifest -- all with forward-slash ('/') archive entry names
    and zero build/ or local-path artifacts.

    Writes dist/SHA256SUMS.txt with the SHA-256 hashes of the shipped plugin, gamedata
    files, slim ZIP, and (when present) full ZIP.

    The version is read from TR_VERSION in scripting/tankrun/tr_core.inc so the
    package name cannot drift from the source.

.PARAMETER Smx
    Compiled plugin. Defaults to build/tankdirector_menu.smx.

.PARAMETER Gamedata
    Primary signature file. Defaults to gamedata/tankrun_firstrock.txt.

.PARAMETER Version
    Override the version read from the source.

.PARAMETER Full
    Also build dist/TankRun-Control-Center-v<version>-full.zip (self-contained GPL-3.0
    release bundle with full corresponding source and build scripts).

.EXAMPLE
    .\tools\package.ps1 -Full

.EXAMPLE
    .\tools\package.ps1 -Smx .\build\tankdirector_menu.smx -Version 2.3.3 -Full
#>
[CmdletBinding()]
param(
    [string]$Smx,
    [string]$Gamedata,
    [string]$Version,
    [switch]$Full
)

$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent $PSScriptRoot
if (-not $Smx) { $Smx = Join-Path $repoRoot 'build\tankdirector_menu.smx' }
if (-not $Gamedata) { $Gamedata = Join-Path $repoRoot 'gamedata\tankrun_firstrock.txt' }
$wipeGamedata = Join-Path $repoRoot 'gamedata\tankrun_wipe.txt'
$rockTargetGamedata = Join-Path $repoRoot 'gamedata\tankrun_rocktarget.txt'

if (-not (Test-Path -LiteralPath $Smx)) { throw "Compiled plugin not found: $Smx (run tools/build.ps1 first)" }
if (-not (Test-Path -LiteralPath $Gamedata)) { throw "Gamedata not found: $Gamedata" }
if (-not (Test-Path -LiteralPath $wipeGamedata)) { throw "Gamedata not found: $wipeGamedata" }
if (-not (Test-Path -LiteralPath $rockTargetGamedata)) { throw "Gamedata not found: $rockTargetGamedata" }

if (-not $Version) {
    $core = Join-Path $repoRoot 'scripting\tankrun\tr_core.inc'
    if (-not (Test-Path -LiteralPath $core)) { throw "Cannot read version: $core not found" }
    $m = Select-String -LiteralPath $core -Pattern '#define\s+TR_VERSION\s+"([^"]+)"' | Select-Object -First 1
    if (-not $m) { throw 'TR_VERSION not found in tr_core.inc' }
    $Version = $m.Matches[0].Groups[1].Value
}

$distDir = Join-Path $repoRoot 'dist'
New-Item -ItemType Directory -Force -Path $distDir | Out-Null
$zipPath = Join-Path $distDir "TankRun-Control-Center-v$Version.zip"
if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath -Force }

# Build archives entry by entry with forward-slash names.
# ZipFile::CreateFromDirectory writes Windows backslashes on .NET Framework, which
# breaks extraction on Linux/macOS; plugin users unzip the package on both.
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem

function Write-ZipEntries {
    param(
        [string]$ArchivePath,
        [System.Collections.IDictionary]$ByteEntries
    )
    if (Test-Path -LiteralPath $ArchivePath) { Remove-Item -LiteralPath $ArchivePath -Force }
    $stream = [System.IO.File]::Open($ArchivePath, [System.IO.FileMode]::Create)
    try {
        $archive = New-Object System.IO.Compression.ZipArchive($stream, [System.IO.Compression.ZipArchiveMode]::Create)
        try {
            foreach ($entryName in $ByteEntries.Keys) {
                if ($entryName.Contains('\')) {
                    throw "Refusing backslash in archive entry name: $entryName"
                }
                $entry = $archive.CreateEntry($entryName, [System.IO.Compression.CompressionLevel]::Optimal)
                $entryStream = $entry.Open()
                try {
                    [byte[]]$data = $ByteEntries[$entryName]
                    $entryStream.Write($data, 0, $data.Length)
                }
                finally { $entryStream.Dispose() }
            }
        }
        finally { $archive.Dispose() }
    }
    finally { $stream.Dispose() }
}

function Get-BytesSha256Hex {
    param([byte[]]$Bytes, [switch]$Lower)
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try {
        $hex = [System.BitConverter]::ToString($sha.ComputeHash($Bytes)).Replace('-', '')
        if ($Lower) { return $hex.ToLowerInvariant() }
        return $hex.ToUpperInvariant()
    }
    finally { $sha.Dispose() }
}

$slimFiles = [ordered]@{
    'addons/sourcemod/plugins/tankdirector_menu.smx'  = $Smx
    'addons/sourcemod/gamedata/tankrun_firstrock.txt' = $Gamedata
    'addons/sourcemod/gamedata/tankrun_wipe.txt'      = $wipeGamedata
    'addons/sourcemod/gamedata/tankrun_rocktarget.txt' = $rockTargetGamedata
}

$slimByteEntries = [ordered]@{}
foreach ($k in $slimFiles.Keys) {
    $slimByteEntries[$k] = [System.IO.File]::ReadAllBytes($slimFiles[$k])
}
Write-ZipEntries -ArchivePath $zipPath -ByteEntries $slimByteEntries

$fullZipPath = Join-Path $distDir "TankRun-Control-Center-v$Version-full.zip"
if ($Full) {
    $utf8NoBom = New-Object System.Text.UTF8Encoding($false)
    $fullPayload = [ordered]@{}

    foreach ($topDoc in @('LICENSE', 'NOTICE', 'SOURCE.md')) {
        $p = Join-Path $repoRoot $topDoc
        if (-not (Test-Path -LiteralPath $p)) { throw "Required file missing for -Full bundle: $p" }
        $fullPayload[$topDoc] = [System.IO.File]::ReadAllBytes($p)
    }

    # Construct Chinese link text via Unicode code points so this BOM-less script
    # remains 100% pure ASCII and immune to Windows PowerShell 5.1 ANSI/CP936 decoding.
    $zhLinkTitle = "$([char]0x5B89)$([char]0x88C5)$([char]0x3001)$([char]0x6E90)$([char]0x7801)$([char]0x4E0E)$([char]0x6784)$([char]0x5EFA)"
    $bundleReadme = @(
        "# Tank Run Control Center v$Version",
        "",
        "[$zhLinkTitle / Installation and corresponding source](SOURCE.md)",
        "",
        "[LICENSE](LICENSE) | [NOTICE](NOTICE)",
        ""
    ) -join "`r`n"
    $fullPayload['README.md'] = $utf8NoBom.GetBytes($bundleReadme)

    $fullPayload['addons/sourcemod/gamedata/tankrun_firstrock.txt']  = [System.IO.File]::ReadAllBytes($Gamedata)
    $fullPayload['addons/sourcemod/gamedata/tankrun_wipe.txt']       = [System.IO.File]::ReadAllBytes($wipeGamedata)
    $fullPayload['addons/sourcemod/gamedata/tankrun_rocktarget.txt'] = [System.IO.File]::ReadAllBytes($rockTargetGamedata)
    $fullPayload['addons/sourcemod/plugins/tankdirector_menu.smx']   = [System.IO.File]::ReadAllBytes($Smx)

    $cfgDir = Join-Path $repoRoot 'configs'
    if (Test-Path -LiteralPath $cfgDir) {
        Get-ChildItem -LiteralPath $cfgDir -Recurse -File -Filter '*.cfg' |
            Where-Object { $_.Name -notlike '*.local.cfg' } |
            Sort-Object FullName |
            ForEach-Object {
                $rel = 'configs/' + ($_.FullName.Substring($cfgDir.Length).TrimStart('\', '/') -replace '\\', '/')
                $fullPayload[$rel] = [System.IO.File]::ReadAllBytes($_.FullName)
            }
    }

    $srcDir = Join-Path $repoRoot 'scripting'
    Get-ChildItem -LiteralPath $srcDir -Recurse -File |
        Where-Object { $_.Extension -in @('.sp', '.inc') } |
        Sort-Object { ($_.FullName.Substring($srcDir.Length).TrimStart('\', '/') -replace '\\', '/') } |
        ForEach-Object {
            $rel = 'scripting/' + ($_.FullName.Substring($srcDir.Length).TrimStart('\', '/') -replace '\\', '/')
            $fullPayload[$rel] = [System.IO.File]::ReadAllBytes($_.FullName)
        }

    $toolsDir = Join-Path $repoRoot 'tools'
    Get-ChildItem -LiteralPath $toolsDir -Recurse -File |
        Where-Object {
            $_.FullName -notmatch '[\\/]__pycache__([\\/]|$)' -and
            $_.Extension -in @('.ps1', '.py', '.sh')
        } |
        Sort-Object { ($_.FullName.Substring($toolsDir.Length).TrimStart('\', '/') -replace '\\', '/') } |
        ForEach-Object {
            $rel = 'tools/' + ($_.FullName.Substring($toolsDir.Length).TrimStart('\', '/') -replace '\\', '/')
            $fullPayload[$rel] = [System.IO.File]::ReadAllBytes($_.FullName)
        }

    # Generate internal SHA256SUMS.txt covering every file inside the full bundle
    $internalLines = New-Object System.Collections.Generic.List[string]
    foreach ($entryKey in ($fullPayload.Keys | Sort-Object)) {
        $h = Get-BytesSha256Hex -Bytes $fullPayload[$entryKey] -Lower
        $internalLines.Add("$h  $entryKey")
    }
    $internalSumsBytes = $utf8NoBom.GetBytes(($internalLines -join "`r`n") + "`r`n")

    # Assemble final ordered entry dictionary with SHA256SUMS.txt near root docs
    $finalFullEntries = [ordered]@{}
    foreach ($rootKey in @('LICENSE', 'NOTICE', 'README.md', 'SHA256SUMS.txt', 'SOURCE.md')) {
        if ($rootKey -eq 'SHA256SUMS.txt') {
            $finalFullEntries[$rootKey] = $internalSumsBytes
        }
        else {
            $finalFullEntries[$rootKey] = $fullPayload[$rootKey]
        }
    }
    foreach ($k in $fullPayload.Keys) {
        if (-not $finalFullEntries.Contains($k)) {
            $finalFullEntries[$k] = $fullPayload[$k]
        }
    }

    Write-ZipEntries -ArchivePath $fullZipPath -ByteEntries $finalFullEntries
}

$smxHash = (Get-FileHash -LiteralPath $Smx -Algorithm SHA256).Hash
$gdHash = (Get-FileHash -LiteralPath $Gamedata -Algorithm SHA256).Hash
$wipeHash = (Get-FileHash -LiteralPath $wipeGamedata -Algorithm SHA256).Hash
$rockTargetHash = (Get-FileHash -LiteralPath $rockTargetGamedata -Algorithm SHA256).Hash
$zipHash = (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash

$sums = @(
    "# Tank Run Control Center v$Version",
    "# generated: $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')",
    "$smxHash  TankRun-Control-Center-v$Version/addons/sourcemod/plugins/tankdirector_menu.smx",
    "$gdHash  TankRun-Control-Center-v$Version/addons/sourcemod/gamedata/tankrun_firstrock.txt",
    "$wipeHash  TankRun-Control-Center-v$Version/addons/sourcemod/gamedata/tankrun_wipe.txt",
    "$rockTargetHash  TankRun-Control-Center-v$Version/addons/sourcemod/gamedata/tankrun_rocktarget.txt",
    "$zipHash  $(Split-Path $zipPath -Leaf)"
)
if (Test-Path -LiteralPath $fullZipPath) {
    $fullZipHash = (Get-FileHash -LiteralPath $fullZipPath -Algorithm SHA256).Hash
    $sums += "$fullZipHash  $(Split-Path $fullZipPath -Leaf)"
}

$sumsPath = Join-Path $distDir 'SHA256SUMS.txt'
$utf8Out = New-Object System.Text.UTF8Encoding($false)
[System.IO.File]::WriteAllText($sumsPath, ($sums -join "`r`n") + "`r`n", $utf8Out)

Write-Host "version  : $Version"
Write-Host "slim zip : $zipPath ($((Get-Item -LiteralPath $zipPath).Length) bytes, sha256 $zipHash)"
if (Test-Path -LiteralPath $fullZipPath) {
    Write-Host "full zip : $fullZipPath ($((Get-Item -LiteralPath $fullZipPath).Length) bytes, sha256 $fullZipHash)"
}
Write-Host "sums     : $sumsPath"
exit 0

# Fetches the instruments Sonicgunk 2033 bundles and puts them in a Plugins
# folder next to the app's .exe, where the app looks first.
#
#   Surge XT 1.3.4      (GPL-3)  https://github.com/surge-synthesizer/surge
#   Cardinal 26.02      (GPL-3)  https://github.com/DISTRHO/Cardinal
#
# Only what the app needs is extracted: Surge XT.vst3 + its SurgeXTData folder
# (they must stay side by side), and CardinalSynth.vst3 (the instrument variant).
# Downloads are pinned and checked against SHA-256 hashes, and cached so a re-run
# doesn't download again.
#
# Usage (from the repo root):
#   powershell -ExecutionPolicy Bypass -File scripts\fetch-instruments.ps1
#   powershell -ExecutionPolicy Bypass -File scripts\fetch-instruments.ps1 -Dest "path\to\Plugins"

param(
    [string]$Dest  = (Join-Path $PSScriptRoot "..\build\SonoBus_artefacts\Release\Standalone\Plugins"),
    [string]$Cache = (Join-Path $env:LOCALAPPDATA "Sonicgunk2033\downloads")
)

$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.IO.Compression.FileSystem

$packages = @(
    @{
        Name     = "Surge XT 1.3.4"
        Url      = "https://github.com/surge-synthesizer/releases-xt/releases/download/1.3.4/surge-xt-win64-1.3.4-portable-install.zip"
        Sha256   = "a5f2376702ad218c0382640ed0c7b9ebb222ba2410a210879899c0f726859d8e"
        # zip path prefix -> folder under $Dest
        Extract  = @{
            "Surge Synth Team/Surge XT.vst3/" = "Surge XT.vst3"
            "Surge Synth Team/SurgeXTData/"   = "SurgeXTData"
        }
        Source   = "https://github.com/surge-synthesizer/surge (tag release_xt_1.3.4)"
    },
    @{
        Name     = "Cardinal 26.02"
        Url      = "https://github.com/DISTRHO/Cardinal/releases/download/26.02/Cardinal-win64-26.02.zip"
        # matches the digest GitHub publishes for this release asset
        Sha256   = "03407f810f99b02e62a41970ae066c1a64591edc924735f3bdec66db1958cb26"
        Extract  = @{
            "CardinalSynth.vst3/" = "CardinalSynth.vst3"
        }
        Source   = "https://github.com/DISTRHO/Cardinal (tag 26.02)"
    }
)

function Get-Sha256([string]$path) {
    (Get-FileHash -Algorithm SHA256 -LiteralPath $path).Hash.ToLowerInvariant()
}

New-Item -ItemType Directory -Force -Path $Cache | Out-Null
New-Item -ItemType Directory -Force -Path $Dest  | Out-Null
$Dest = (Resolve-Path $Dest).Path

foreach ($pkg in $packages) {
    $zip = Join-Path $Cache ([IO.Path]::GetFileName($pkg.Url))

    if (-not (Test-Path $zip) -or (Get-Sha256 $zip) -ne $pkg.Sha256) {
        Write-Host "Downloading $($pkg.Name)..."
        $tmp = "$zip.part"
        Invoke-WebRequest -Uri $pkg.Url -OutFile $tmp -UseBasicParsing
        $hash = Get-Sha256 $tmp
        if ($hash -ne $pkg.Sha256) {
            Remove-Item $tmp -Force
            throw "$($pkg.Name): SHA-256 mismatch (got $hash). Not installing it."
        }
        Move-Item -Force $tmp $zip
    } else {
        Write-Host "$($pkg.Name): using cached download"
    }

    Write-Host "Extracting $($pkg.Name)..."
    $archive = [IO.Compression.ZipFile]::OpenRead($zip)
    try {
        foreach ($prefix in $pkg.Extract.Keys) {
            $target = Join-Path $Dest $pkg.Extract[$prefix]
            if (Test-Path $target) { Remove-Item -Recurse -Force $target }   # replace any older copy

            foreach ($entry in $archive.Entries) {
                if (-not $entry.FullName.StartsWith($prefix)) { continue }
                $rel = $entry.FullName.Substring($prefix.Length)
                if ($rel -eq "") { continue }

                $out = [IO.Path]::GetFullPath((Join-Path $target ($rel -replace '/', '\')))
                if (-not $out.StartsWith($target)) { throw "Unsafe path in archive: $($entry.FullName)" }

                if ($entry.FullName.EndsWith("/")) {
                    New-Item -ItemType Directory -Force -Path $out | Out-Null
                } else {
                    New-Item -ItemType Directory -Force -Path (Split-Path $out) | Out-Null
                    [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, $out, $true)
                }
            }
        }
    } finally {
        $archive.Dispose()
    }
}

# GPL-3 requires telling people where the source is.
$notice = @"
Instruments bundled with Sonicgunk 2033
=======================================

These are separate programs, each licensed under the GNU General Public
License version 3 (https://www.gnu.org/licenses/gpl-3.0.html). Their complete
source code is available from:

"@
foreach ($pkg in $packages) { $notice += "  $($pkg.Name): $($pkg.Source)`r`n" }
$notice += @"

Downloaded from the projects' official GitHub releases:
"@
foreach ($pkg in $packages) { $notice += "`r`n  $($pkg.Url)`r`n    SHA-256 $($pkg.Sha256)" }
Set-Content -Path (Join-Path $Dest "INSTRUMENTS-LICENSES.txt") -Value $notice -Encoding UTF8

Write-Host "Done. Instruments are in $Dest"
Get-ChildItem $Dest | ForEach-Object { Write-Host "  $($_.Name)" }

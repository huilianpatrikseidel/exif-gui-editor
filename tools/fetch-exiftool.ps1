<#
.SYNOPSIS
    Populates vendor/exiftool with the Windows ExifTool distribution.

.DESCRIPTION
    ExifTool is not committed to the repository: 508 files and 33 MB do not
    belong in the history. This script fetches it instead.

    Two modes. -Source copies from an ExifTool installation already on this
    machine, which is the fast path and needs no network. Without it the script
    downloads the official archive from exiftool.org.

    The expected layout is the standard Windows distribution: a small
    exiftool.exe launcher beside an exiftool_files directory holding the Perl
    tree. Geolocation.dat lives in there too, which is what makes offline
    reverse geocoding work.

.PARAMETER Version
    Version to download. Ignored when -Source is given.

.PARAMETER Source
    An existing install to copy from, e.g.
    "$env:LOCALAPPDATA\Programs\ExifTool". Must contain exiftool_files.

.EXAMPLE
    .\tools\fetch-exiftool.ps1 -Source "$env:LOCALAPPDATA\Programs\ExifTool"

.EXAMPLE
    .\tools\fetch-exiftool.ps1 -Version 13.59
#>
[CmdletBinding()]
param(
    [string] $Version = "13.59",
    [string] $Source,
    [string] $Destination = (Join-Path $PSScriptRoot "..\vendor\exiftool")
)

$ErrorActionPreference = "Stop"

$Destination = [System.IO.Path]::GetFullPath($Destination)
New-Item -ItemType Directory -Force $Destination | Out-Null

function Install-FromDirectory([string] $from) {
    $filesDir = Join-Path $from "exiftool_files"
    if (-not (Test-Path $filesDir)) {
        throw "'$from' has no exiftool_files directory - not a Windows ExifTool distribution."
    }

    # The launcher ships as either exiftool.exe or ExifTool.exe depending on how
    # it was installed. Normalise to lowercase: ExifToolLocator looks for that.
    $launcher = Get-ChildItem $from -File |
                Where-Object { $_.Name -ieq "exiftool.exe" } |
                Select-Object -First 1
    if (-not $launcher) { throw "No exiftool.exe found in '$from'." }

    Write-Host "Copiando de $from ..."
    Copy-Item $launcher.FullName (Join-Path $Destination "exiftool.exe") -Force
    Copy-Item $filesDir $Destination -Recurse -Force
}

function Install-FromWeb([string] $version) {
    $url = "https://exiftool.org/exiftool-${version}_64.zip"
    $zip = Join-Path ([System.IO.Path]::GetTempPath()) "exiftool-$version.zip"
    $work = Join-Path ([System.IO.Path]::GetTempPath()) "exiftool-$version-extract"

    Write-Host "Baixando $url ..."
    Invoke-WebRequest -Uri $url -OutFile $zip -UseBasicParsing

    if (Test-Path $work) { Remove-Item $work -Recurse -Force }
    Expand-Archive -Path $zip -DestinationPath $work -Force

    # The archive contains a single top-level directory whose name carries the
    # version, so do not hardcode it.
    $inner = Get-ChildItem $work -Directory | Select-Object -First 1
    if (-not $inner) { throw "Unexpected archive layout in '$zip'." }

    Install-FromDirectory $inner.FullName
    Remove-Item $zip, $work -Recurse -Force -ErrorAction SilentlyContinue
}

if ($Source) { Install-FromDirectory ([System.IO.Path]::GetFullPath($Source)) }
else         { Install-FromWeb $Version }

$exe = Join-Path $Destination "exiftool.exe"
if (-not (Test-Path $exe)) { throw "Nothing was installed into '$Destination'." }

$reported = (& $exe -ver).Trim()
$count = (Get-ChildItem $Destination -Recurse -File | Measure-Object).Count
$size = [math]::Round(((Get-ChildItem $Destination -Recurse -File | Measure-Object Length -Sum).Sum / 1MB), 1)

Write-Host "ExifTool $reported instalado em $Destination ($count arquivos, $size MB)"

if (-not (Test-Path (Join-Path $Destination "exiftool_files\lib\Image\ExifTool\Geolocation.dat"))) {
    Write-Warning "Geolocation.dat ausente - o reverse geocoding offline nao vai funcionar."
}

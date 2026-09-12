<#
.SYNOPSIS
    Populates vendor/qwindowkit with the source QWindowKit is built from.

.DESCRIPTION
    QWindowKit is what gives the window its Mica backdrop. Qt cannot: it
    implements Quick translucency as a layered window, and DWM draws no system
    backdrop on one of those - see docs/02-architecture/ui-styling.md for the
    measurements. QWindowKit handles WM_NCCALCSIZE and the redirection surface
    instead, which is the shape Mica actually needs.

    Not committed, for the same reason ExifTool is not: it is a third-party
    tree with its own history, two submodules of its own, and no business in
    this repository's log.

    The revision is pinned. QWindowKit reaches into Qt's private
    implementation, so "whatever main is today" is not a thing to build
    against - upgrading it is a deliberate act with a rebuild and a look at the
    window afterwards.

.PARAMETER Revision
    Commit to check out. Defaults to the pinned one.

.PARAMETER Force
    Re-fetch even if vendor/qwindowkit already exists.

.EXAMPLE
    .\tools\fetch-qwindowkit.ps1

.EXAMPLE
    .\tools\fetch-qwindowkit.ps1 -Revision 4f683f2e0e4f3a7d6061d0224de9ed30e7c17e0f -Force
#>
[CmdletBinding()]
param(
    [string]$Revision = "4f683f2e0e4f3a7d6061d0224de9ed30e7c17e0f",
    [switch]$Force
)

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
$target = Join-Path $repoRoot "vendor\qwindowkit"

if (Test-Path $target) {
    if (-not $Force) {
        Write-Host "vendor/qwindowkit already present. Use -Force to re-fetch."
        exit 0
    }
    Write-Host "Removing the existing tree..."
    Remove-Item $target -Recurse -Force
}

if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
    throw "git is required to fetch QWindowKit."
}

Write-Host "Cloning QWindowKit..."
# Not --depth 1: a shallow clone cannot check out an arbitrary revision, and
# the whole point here is pinning one.
git clone https://github.com/stdware/qwindowkit.git $target
if ($LASTEXITCODE -ne 0) { throw "git clone failed." }

Push-Location $target
try {
    git checkout $Revision
    if ($LASTEXITCODE -ne 0) { throw "could not check out $Revision." }

    # qmsetup, and stdcorelib beneath it. The build does not configure without
    # them, and the failure it gives is not obviously about a submodule.
    git submodule update --init --recursive
    if ($LASTEXITCODE -ne 0) { throw "git submodule update failed." }
} finally {
    Pop-Location
}

Write-Host ""
Write-Host "QWindowKit is at $target"
Write-Host "Revision: $Revision"
Write-Host "Re-run CMake configure to pick it up."

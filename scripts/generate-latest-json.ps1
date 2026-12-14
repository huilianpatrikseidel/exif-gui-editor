param(
    [Parameter(Mandatory = $true)]
    [string]$Version,

    [Parameter(Mandatory = $true)]
    [string]$WindowsInstallerPath,

    [string]$MacAssetPath = "",
    [string]$ReleaseDate = "",
    [string]$ChangelogPath = "",
    [string]$GithubOwner = "huilianpatrikseidel",
    [string]$GithubRepo = "exif-gui-editor",
    [string]$FlatpakAppId = "io.github.huilianpatrikseidel.ExifGuiEditor",
    [string]$OutPath = ""
)

$ErrorActionPreference = "Stop"

$RepoRoot = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($OutPath)) {
    $OutPath = Join-Path $RepoRoot "dist\latest.json"
}
if ([string]::IsNullOrWhiteSpace($ChangelogPath)) {
    $ChangelogPath = Join-Path $RepoRoot "CHANGELOG.md"
}

$NotesText = ""
$ParsedDate = ""
$SyncScript = Join-Path $PSScriptRoot "sync-changelog.ps1"
if ((Test-Path $SyncScript) -and (Test-Path $ChangelogPath)) {
    $Parsed = & $SyncScript -ChangelogPath $ChangelogPath -Version $Version
    if ($Parsed) {
        if (-not [string]::IsNullOrWhiteSpace($Parsed.markdown)) { $NotesText = $Parsed.markdown }
        if (-not [string]::IsNullOrWhiteSpace($Parsed.date)) { $ParsedDate = $Parsed.date }
    }
}
if ([string]::IsNullOrWhiteSpace($NotesText)) {
    $NotesText = "EXIF GUI Editor $Version release."
}
if ([string]::IsNullOrWhiteSpace($ReleaseDate)) {
    $ReleaseDate = if (-not [string]::IsNullOrWhiteSpace($ParsedDate)) { $ParsedDate } else { (Get-Date).ToUniversalTime().ToString("yyyy-MM-dd") }
}

$WinFull = (Resolve-Path $WindowsInstallerPath).Path
$WinFile = Get-Item $WinFull
$WinHash = (Get-FileHash -Path $WinFull -Algorithm SHA256).Hash.ToLowerInvariant()
$WinName = $WinFile.Name

$BaseReleaseUrl = "https://github.com/$GithubOwner/$GithubRepo/releases"
$Tag = "v$Version"
$DownloadBase = "$BaseReleaseUrl/download/$Tag"

$Assets = [ordered]@{
    windows_x64 = [ordered]@{
        url            = "$DownloadBase/$WinName"
        sha256         = $WinHash
        size_bytes     = [int64]$WinFile.Length
        installer_args = "/SILENT /CLOSEAPPLICATIONS /RESTARTAPPLICATIONS"
    }
    linux_flatpak = [ordered]@{
        flathub_id = $FlatpakAppId
    }
}

if (-not [string]::IsNullOrWhiteSpace($MacAssetPath) -and (Test-Path $MacAssetPath)) {
    $MacFull = (Resolve-Path $MacAssetPath).Path
    $MacFile = Get-Item $MacFull
    $MacHash = (Get-FileHash -Path $MacFull -Algorithm SHA256).Hash.ToLowerInvariant()
    $Assets.macos_universal = [ordered]@{
        url        = "$DownloadBase/$($MacFile.Name)"
        sha256     = $MacHash
        size_bytes = [int64]$MacFile.Length
    }
} else {
    $Assets.macos_universal = [ordered]@{
        url        = "$DownloadBase/ExifGuiEditor-$Version-macos-universal.dmg"
        sha256     = ""
        size_bytes = [int64]0
    }
}

$Manifest = [ordered]@{
    version           = $Version
    release_date      = $ReleaseDate
    release_notes_url = "$BaseReleaseUrl/tag/$Tag"
    changelog         = [ordered]@{
        "en-US" = $NotesText
        "pt-BR" = $NotesText
    }
    assets            = $Assets
}

$OutDir = Split-Path -Parent $OutPath
if (-not [string]::IsNullOrWhiteSpace($OutDir) -and -not (Test-Path $OutDir)) {
    New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
}

$Json = $Manifest | ConvertTo-Json -Depth 6
[System.IO.File]::WriteAllText($OutPath, $Json + "`n", [System.Text.UTF8Encoding]::new($false))
Write-Host "[ege-pkg] Generated update manifest: $OutPath (v$Version, win64 sha256=$WinHash)"

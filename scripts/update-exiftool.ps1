param(
    [string]$Version = '13.68',
    [string]$LocalZip = ''
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

try {
    [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
} catch {}

# Official SHA2-256 checksums published on exiftool.org/checksums.txt (fallback if checksums download fails)
$KnownSha256 = @{
    '13.68' = '5a8826d52ecbf52147ad97326b00b35e00168b83fa068931f11be3984295b7bf'
}

function Invoke-DownloadFile {
    param(
        [Parameter(Mandatory = $true)][string]$Uri,
        [Parameter(Mandatory = $true)][string]$OutFile
    )
    if (Test-Path $OutFile) { Remove-Item -Path $OutFile -Force -ErrorAction SilentlyContinue }

    $curlCmd = Get-Command 'curl.exe' -ErrorAction SilentlyContinue
    if ($curlCmd) {
        & $curlCmd.Source -fsSL --retry 2 --connect-timeout 15 --max-time 240 -A 'curl/8.0' -o $OutFile $Uri
        if (($LASTEXITCODE -eq 0) -and (Test-Path $OutFile) -and ((Get-Item $OutFile).Length -gt 0)) {
            return $true
        }
        if (Test-Path $OutFile) { Remove-Item -Path $OutFile -Force -ErrorAction SilentlyContinue }
    }

    try {
        Invoke-WebRequest -Uri $Uri -OutFile $OutFile -UseBasicParsing -UserAgent 'curl/8.0' -MaximumRedirection 10
        if ((Test-Path $OutFile) -and ((Get-Item $OutFile).Length -gt 0)) {
            return $true
        }
    } catch {
        Write-Warning "Download failed from $Uri : $($_.Exception.Message)"
    }
    return $false
}

function Test-IsZipArchive {
    param([Parameter(Mandatory = $true)][string]$Path)
    if (-not (Test-Path $Path)) { return $false }
    $info = Get-Item $Path
    if ($info.Length -lt 1024) { return $false }
    $fs = [System.IO.File]::OpenRead($Path)
    try {
        $b0 = $fs.ReadByte()
        $b1 = $fs.ReadByte()
        return ($b0 -eq 0x50) -and ($b1 -eq 0x4B)
    } finally {
        $fs.Dispose()
    }
}

function Get-ExpectedSha256FromFile {
    param(
        [Parameter(Mandatory = $true)][string]$ChecksumFile,
        [Parameter(Mandatory = $true)][string]$FileName
    )
    $escaped = [regex]::Escape($FileName)
    $lines = Get-Content -Path $ChecksumFile -ErrorAction SilentlyContinue
    foreach ($line in $lines) {
        if ($line -match "SHA2?-?256\s*\(\s*$escaped\s*\)\s*=\s*([0-9a-fA-F]{64})") {
            return $Matches[1].ToLower()
        }
    }
    foreach ($line in $lines) {
        if (($line -match $escaped) -and ($line -match '([0-9a-fA-F]{64})')) {
            return $Matches[1].ToLower()
        }
    }
    return $null
}

$repoRoot = Split-Path $PSScriptRoot -Parent
$vendorDir = Join-Path $repoRoot 'vendor\exiftool'
$tmpDir = Join-Path $env:TEMP ('exiftool_upgrade_' + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Path $tmpDir -Force | Out-Null

try {
    $zipName = "exiftool-$Version`_64.zip"
    if ([string]::IsNullOrWhiteSpace($LocalZip)) {
        $zipPath = Join-Path $tmpDir $zipName
        $zipMirrors = @(
            "https://downloads.sourceforge.net/project/exiftool/$zipName",
            "https://sourceforge.net/projects/exiftool/files/$zipName/download",
            "https://exiftool.org/$zipName"
        )

        $downloaded = $false
        foreach ($url in $zipMirrors) {
            Write-Host "Downloading $zipName from $url..."
            if ((Invoke-DownloadFile -Uri $url -OutFile $zipPath) -and (Test-IsZipArchive -Path $zipPath)) {
                $downloaded = $true
                break
            }
            Write-Warning "Mirror did not return a valid ZIP archive: $url"
        }
        if (-not $downloaded) {
            throw "Failed to download a valid $zipName from all mirrors. You can download it manually from https://sourceforge.net/projects/exiftool/files/$zipName/download and re-run with -LocalZip <path>."
        }

        $expectedHash = $null
        $chkPath = Join-Path $tmpDir 'checksums.txt'
        $chkMirrors = @(
            "https://downloads.sourceforge.net/project/exiftool/checksums-$Version.txt",
            "https://sourceforge.net/projects/exiftool/files/checksums-$Version.txt/download",
            'https://exiftool.org/checksums.txt'
        )
        foreach ($chkUrl in $chkMirrors) {
            if (Invoke-DownloadFile -Uri $chkUrl -OutFile $chkPath) {
                $expectedHash = Get-ExpectedSha256FromFile -ChecksumFile $chkPath -FileName $zipName
                if ($expectedHash) {
                    Write-Host "Loaded SHA-256 from $chkUrl"
                    break
                }
            }
        }
        if (-not $expectedHash -and $KnownSha256.ContainsKey($Version)) {
            $expectedHash = $KnownSha256[$Version].ToLower()
            Write-Host "Using pinned official SHA-256 for ExifTool $Version"
        }
        if (-not $expectedHash) {
            throw "Could not retrieve SHA-256 checksum for $zipName."
        }

        $actualHash = (Get-FileHash -Path $zipPath -Algorithm SHA256).Hash.ToLower()
        if ($actualHash -ne $expectedHash) {
            throw "SHA-256 verification failed for $zipName (expected: $expectedHash, actual: $actualHash)"
        }
        Write-Host "SHA-256 verified: $actualHash"
    } else {
        $zipPath = (Resolve-Path $LocalZip).Path
        if (-not (Test-IsZipArchive -Path $zipPath)) {
            throw "Local file is not a valid ZIP archive: $zipPath"
        }
        Write-Host "Using local archive: $zipPath"
        $actualHash = (Get-FileHash -Path $zipPath -Algorithm SHA256).Hash.ToLower()
        if ($KnownSha256.ContainsKey($Version) -and ($actualHash -ne $KnownSha256[$Version].ToLower())) {
            throw "SHA-256 mismatch for local archive (expected: $($KnownSha256[$Version]), actual: $actualHash)"
        }
        Write-Host "Local archive SHA-256: $actualHash"
    }

    $extDir = Join-Path $tmpDir 'extracted'
    Expand-Archive -Path $zipPath -DestinationPath $extDir -Force

    $etExe = Get-ChildItem -Path $extDir -Recurse -Filter 'exiftool*.exe' | Select-Object -First 1
    $etFiles = Get-ChildItem -Path $extDir -Recurse -Directory -Filter 'exiftool_files' | Select-Object -First 1
    if (-not $etExe -or -not $etFiles) {
        throw "Extracted archive does not contain exiftool*.exe and exiftool_files/"
    }

    if (-not (Test-Path $vendorDir)) {
        New-Item -ItemType Directory -Path $vendorDir -Force | Out-Null
    }
    Remove-Item -Path (Join-Path $vendorDir '*') -Recurse -Force -ErrorAction SilentlyContinue
    Copy-Item -Path $etExe.FullName -Destination (Join-Path $vendorDir 'exiftool.exe') -Force
    Copy-Item -Path $etFiles.FullName -Destination (Join-Path $vendorDir 'exiftool_files') -Recurse -Force

    # Sync any already-configured build output directories so local builds & tests pick it up immediately
    $buildRoot = Join-Path $repoRoot 'build'
    if (Test-Path $buildRoot) {
        Get-ChildItem -Path $buildRoot -Directory | ForEach-Object {
            $stagedDir = Join-Path $_.FullName 'exiftool'
            if (Test-Path $stagedDir) {
                Remove-Item -Path (Join-Path $stagedDir '*') -Recurse -Force -ErrorAction SilentlyContinue
                Copy-Item -Path (Join-Path $vendorDir '*') -Destination $stagedDir -Recurse -Force
            }
        }
    }

    $installedVer = (& (Join-Path $vendorDir 'exiftool.exe') -ver).Trim()
    Write-Host "Vendored ExifTool updated to version: $installedVer"
}
finally {
    Remove-Item -Path $tmpDir -Recurse -Force -ErrorAction SilentlyContinue
}

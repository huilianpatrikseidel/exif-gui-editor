param(
    [string]$Preset = "windows-clang-release",
    [string]$GuikDir = "",
    [switch]$SkipBuild,
    [switch]$RunTests,
    [switch]$Sign,
    [string]$CertPfxPath = "",
    [string]$CertPassword = "",
    [string]$CertThumbprint = "",
    [switch]$UseSelfSignedDevCert,
    [switch]$NoTimestamp
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot
$ParentRoot = Split-Path -Parent $RepoRoot

if ([string]::IsNullOrWhiteSpace($GuikDir)) {
    $GuikDir = Join-Path $ParentRoot "gauderio-ui-kit"
}

$BuildDir = Join-Path $RepoRoot "build\$Preset"
$DeployDir = Join-Path $RepoRoot "Deploy"
$InstallerDir = Join-Path $RepoRoot "installer"
$AssetsDir = Join-Path $InstallerDir "assets"

# 1. Build or install EXIF GUI Editor into Deploy/
$DeployExiftool = Join-Path $DeployDir "exiftool"
if (Test-Path $DeployExiftool) {
    Remove-Item -Path $DeployExiftool -Recurse -Force
}
if (-not $SkipBuild) {
    $BuildArgs = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", (Join-Path $PSScriptRoot "build.ps1"),
                   "-Preset", $Preset, "-GuikDir", $GuikDir, "-Install")
    if ($RunTests) { $BuildArgs += "-RunTests" }
    & powershell @BuildArgs
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
} else {
    Write-Host "[ege-pkg] Skipping compile (-SkipBuild); installing current build into Deploy\..."
    & cmake --install $BuildDir --prefix $DeployDir
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

Copy-Item (Join-Path $RepoRoot "LICENSE.txt") (Join-Path $DeployDir "LICENSE.txt") -Force

# 2. Ensure GUIK Inno tools (guik_inno_tokens.exe + guik_inno_splash.dll) are fresh & stage tokens/DLL
$GuikInnoBin = $null
foreach ($Cand in @(
    (Join-Path $BuildDir "_deps\guik"),
    (Join-Path $GuikDir "build\$Preset")
)) {
    if ((Test-Path (Join-Path $Cand "guik_inno_tokens.exe")) -and
        (Test-Path (Join-Path $Cand "guik_inno_splash.dll"))) {
        $GuikInnoBin = $Cand
        break
    }
}

if (-not $GuikInnoBin) {
    Write-Host "[ege-pkg] Building guik_inno_tokens & guik_inno_splash inside $GuikDir..."
    $GuikBuildDir = Join-Path $GuikDir "build\$Preset"
    if (-not (Test-Path (Join-Path $GuikBuildDir "CMakeCache.txt"))) {
        Push-Location $GuikDir
        try {
            & cmake --preset $Preset
            if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
        } finally { Pop-Location }
    }
    & cmake --build $GuikBuildDir --target guik_inno_tokens guik_inno_splash
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    $GuikInnoBin = $GuikBuildDir
}

$TokensExe = Join-Path $GuikInnoBin "guik_inno_tokens.exe"
$SplashDll = Join-Path $GuikInnoBin "guik_inno_splash.dll"

& $TokensExe --accent "#2B64EB" --out (Join-Path $InstallerDir "installer_guik_tokens.iss")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Copy-Item $SplashDll (Join-Path $AssetsDir "guik_inno_splash.dll") -Force

# 3. Resolve full version from CMakeLists.txt + git commit count
$CmakeText = Get-Content (Join-Path $RepoRoot "CMakeLists.txt") -Raw
if ($CmakeText -match 'project\s*\(\s*ExifGuiEditor\s+VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)') {
    $BaseVersion = $Matches[1]
} else {
    $BaseVersion = "1.0.0"
}
$BuildNum = (& cmake -P (Join-Path $RepoRoot "cmake\PrintBuildNumber.cmake") | Select-Object -Last 1).ToString().Trim()
if ($BuildNum -notmatch '^\d+$') { throw "Could not resolve build number (got '$BuildNum')." }
$FullVersion = "$BaseVersion.$BuildNum"
Write-Host "[ege-pkg] Packaging EXIF GUI Editor v$FullVersion (Windows x64)..."

# 4. Locate Inno Setup 7 ISCC.exe
$IsccPath = $null
foreach ($Candidate in @(
    "C:\Program Files\Inno Setup 7\ISCC.exe",
    "C:\Program Files (x86)\Inno Setup 7\ISCC.exe"
)) {
    if (Test-Path $Candidate) {
        $IsccPath = $Candidate
        break
    }
}
if (-not $IsccPath) {
    $Cmd = Get-Command ISCC.exe -ErrorAction SilentlyContinue
    if ($Cmd) { $IsccPath = $Cmd.Source }
}
if (-not $IsccPath) {
    throw "Inno Setup 7 compiler (ISCC.exe) not found."
}

$IssPath = Join-Path $InstallerDir "installer.iss"
$IsccArgs = [System.Collections.Generic.List[string]]::new()
$IsccArgs.Add("/DMyAppVersion=$FullVersion")

$ShouldSign = $Sign -or $UseSelfSignedDevCert -or
              (-not [string]::IsNullOrWhiteSpace($CertPfxPath)) -or
              (-not [string]::IsNullOrWhiteSpace($CertThumbprint))

$PrevPfxEnv = $env:WINDOWS_CERT_PFX_PATH
$PrevPwdEnv = $env:WINDOWS_CERT_PASSWORD
$PrevTpEnv  = $env:WINDOWS_CERT_THUMBPRINT
try {
    if ($ShouldSign) {
        $SignScript = Join-Path $PSScriptRoot "sign-windows.ps1"
        if (-not [string]::IsNullOrWhiteSpace($CertPfxPath)) { $env:WINDOWS_CERT_PFX_PATH = (Resolve-Path $CertPfxPath).Path }
        if (-not [string]::IsNullOrEmpty($CertPassword)) { $env:WINDOWS_CERT_PASSWORD = $CertPassword }
        if (-not [string]::IsNullOrWhiteSpace($CertThumbprint)) { $env:WINDOWS_CERT_THUMBPRINT = $CertThumbprint }

        $SignInvokeArgs = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", $SignScript)
        if ($UseSelfSignedDevCert) { $SignInvokeArgs += "-CreateSelfSignedDevCert" }
        if ($NoTimestamp -or $UseSelfSignedDevCert) { $SignInvokeArgs += "-NoTimestamp" }

        Write-Host "[ege-pkg] Signing Deploy\ executables/DLLs and guik_inno_splash.dll before packaging..."
        & powershell @SignInvokeArgs -Directory $DeployDir -Path (Join-Path $AssetsDir "guik_inno_splash.dll")
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

        $SignToolExtra = ""
        if ($UseSelfSignedDevCert) { $SignToolExtra += " -CreateSelfSignedDevCert" }
        if ($NoTimestamp -or $UseSelfSignedDevCert) { $SignToolExtra += " -NoTimestamp" }
        $IsccArgs.Add("/DEnableSignTool=1")
        $IsccArgs.Add("/Sguik=powershell.exe -NoProfile -ExecutionPolicy Bypass -File `$q$SignScript`$q$SignToolExtra -Path `$f")
    }

    $IsccArgs.Add($IssPath)
    & $IsccPath @IsccArgs
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
finally {
    $env:WINDOWS_CERT_PFX_PATH = $PrevPfxEnv
    $env:WINDOWS_CERT_PASSWORD = $PrevPwdEnv
    $env:WINDOWS_CERT_THUMBPRINT = $PrevTpEnv
}

$SetupExe = Join-Path $RepoRoot "dist\ExifGuiEditor_Setup.exe"
if (-not (Test-Path $SetupExe)) {
    throw "Expected installer output not found: $SetupExe"
}

# 5. Sync Flatpak AppStream metainfo releases and generate dist/latest.json + release-notes.md
$SyncChangelog = Join-Path $PSScriptRoot "sync-changelog.ps1"
if (Test-Path $SyncChangelog) {
    & $SyncChangelog `
        -Version $FullVersion `
        -SyncMetainfoPath (Join-Path $RepoRoot "packaging\flatpak\io.github.huilianpatrikseidel.ExifGuiEditor.metainfo.xml") `
        -OutReleaseNotesPath (Join-Path $RepoRoot "dist\release-notes.md") | Out-Null
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

& (Join-Path $PSScriptRoot "generate-latest-json.ps1") `
    -Version $FullVersion `
    -WindowsInstallerPath $SetupExe `
    -OutPath (Join-Path $RepoRoot "dist\latest.json")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "[ege-pkg] Windows x64 package ready: $SetupExe"

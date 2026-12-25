param(
    [string]$Preset = "windows-clang-release",
    [string]$GuikDir = "",
    [switch]$RunTests,
    [switch]$Install,
    [switch]$Clean,
    [switch]$NoBump,
    [switch]$Reconfigure
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot

# Auto-detect portable Gauderio toolchain if not already on PATH
$ToolchainRoot = Join-Path $env:USERPROFILE ".local\guik-toolchain"
if (Test-Path $ToolchainRoot) {
    $ExtraPaths = @()
    $LlvmDir = Get-ChildItem (Join-Path $ToolchainRoot "llvm-mingw") -Directory -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($LlvmDir) { $ExtraPaths += (Join-Path $LlvmDir.FullName "bin") }
    $CmakeDir = Get-ChildItem (Join-Path $ToolchainRoot "cmake") -Directory -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($CmakeDir) { $ExtraPaths += (Join-Path $CmakeDir.FullName "bin") }
    $NinjaDir = Join-Path $ToolchainRoot "ninja"
    if (Test-Path $NinjaDir) { $ExtraPaths += $NinjaDir }
    $GitDir = Join-Path $ToolchainRoot "git\cmd"
    if (Test-Path $GitDir) { $ExtraPaths += $GitDir }
    if ($ExtraPaths.Count -gt 0) {
        $env:PATH = ($ExtraPaths -join ";") + ";" + $env:PATH
    }
}

$BuildDir = Join-Path $RepoRoot "build\$Preset"
if ($Clean -and (Test-Path $BuildDir)) {
    Write-Host "[ege] Removing $BuildDir..."
    Remove-Item -Recurse -Force $BuildDir
}

$ConfigArgs = @("--preset", $Preset)

# Reuse pre-fetched guik-deps cache if present (workspace .guik-deps first, then ~/.local/guik-deps)
$WorkspaceDeps = Join-Path (Split-Path -Parent $RepoRoot) ".guik-deps"
$UserDeps = Join-Path $env:USERPROFILE ".local\guik-deps"
if (Test-Path (Join-Path $WorkspaceDeps "sdl3-src")) {
    $ConfigArgs += "-DGUIK_DEPS_DIR=$($WorkspaceDeps -replace '\\', '/')"
} elseif (Test-Path (Join-Path $UserDeps "sdl3-src")) {
    $ConfigArgs += "-DGUIK_DEPS_DIR=$($UserDeps -replace '\\', '/')"
}

if (-not [string]::IsNullOrWhiteSpace($GuikDir)) {
    $GuikDirFwd = $GuikDir -replace '\\', '/'
    $ConfigArgs += "-DEGE_GUIK_DIR=$GuikDirFwd"
}

Push-Location $RepoRoot
try {
    $EffectiveGuikDir = if (-not [string]::IsNullOrWhiteSpace($GuikDir)) {
        $GuikDir
    } else {
        Join-Path (Split-Path -Parent $RepoRoot) "gauderio-ui-kit"
    }
    $BumpScript = Join-Path $EffectiveGuikDir "cmake\GuikBumpBuild.cmake"
    if (Test-Path $BumpScript) {
        $BumpFlag = if ($NoBump) { "ON" } else { "OFF" }
        & cmake "-DSRC_DIR=$($RepoRoot -replace '\\', '/')" "-DNO_BUMP=$BumpFlag" -P $BumpScript
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }

    $NeedsConfigure = $Clean -or $Reconfigure -or -not (Test-Path (Join-Path $BuildDir "build.ninja"))
    if ($NeedsConfigure) {
        Write-Host "[ege] Configuring preset: $Preset"
        & cmake @ConfigArgs
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

        # Seed workspace .guik-deps from first configure so future -Clean builds stay offline
        $LocalDepsDir = Join-Path $BuildDir "_deps"
        if (Test-Path $LocalDepsDir) {
            foreach ($srcDir in (Get-ChildItem $LocalDepsDir -Directory -Filter "*-src" -ErrorAction SilentlyContinue)) {
                $target = Join-Path $WorkspaceDeps $srcDir.Name
                if (-not (Test-Path $target)) {
                    New-Item -ItemType Directory -Force -Path $WorkspaceDeps | Out-Null
                    Copy-Item -Path $srcDir.FullName -Destination $target -Recurse
                }
            }
        }
    }

    Write-Host "[ege] Building preset: $Preset"
    & cmake --build --preset $Preset -j
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    if ($RunTests) {
        Write-Host "[ege] Running Catch2 test suite..."
        & ctest --preset $Preset --output-on-failure
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }

    if ($Install) {
        $DeployDir = Join-Path $RepoRoot "Deploy"
        Write-Host "[ege] Installing release bundle to $DeployDir..."
        & cmake --install $BuildDir --prefix $DeployDir
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
} finally {
    Pop-Location
}

param(
    [string[]]$Path = @(),
    [string]$Directory = "",
    [string]$CertPfxPath = "",
    [string]$CertPassword = "",
    [string]$CertThumbprint = "",
    [string]$CertSubject = "",
    [switch]$CreateSelfSignedDevCert,
    [string]$TimestampUrl = "http://timestamp.digicert.com",
    [switch]$NoTimestamp,
    [switch]$ForceResign
)

$ErrorActionPreference = "Stop"

if ([string]::IsNullOrWhiteSpace($CertPfxPath) -and -not [string]::IsNullOrWhiteSpace($env:WINDOWS_CERT_PFX_PATH)) {
    $CertPfxPath = $env:WINDOWS_CERT_PFX_PATH
}
if ([string]::IsNullOrWhiteSpace($CertPassword) -and -not [string]::IsNullOrWhiteSpace($env:WINDOWS_CERT_PASSWORD)) {
    $CertPassword = $env:WINDOWS_CERT_PASSWORD
}
if ([string]::IsNullOrWhiteSpace($CertThumbprint) -and -not [string]::IsNullOrWhiteSpace($env:WINDOWS_CERT_THUMBPRINT)) {
    $CertThumbprint = $env:WINDOWS_CERT_THUMBPRINT
}

function Find-SignTool {
    $cmd = Get-Command "signtool.exe" -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $kits = Get-ChildItem "C:\Program Files (x86)\Windows Kits\10\bin\*\x64\signtool.exe" -ErrorAction SilentlyContinue |
            Sort-Object FullName -Descending | Select-Object -First 1
    if ($kits) { return $kits.FullName }
    return $null
}

function Get-OrCreateDevSelfSignedCert {
    $subject = "CN=Huilian Patrik Seidel (Local Dev)"
    $existing = Get-ChildItem "Cert:\CurrentUser\My" -CodeSigningCert -ErrorAction SilentlyContinue |
                Where-Object { $_.Subject -eq $subject -and $_.NotAfter -gt (Get-Date).AddDays(7) } |
                Sort-Object NotAfter -Descending | Select-Object -First 1
    if ($existing) {
        return $existing
    }
    Write-Warning "[sign] Creating local self-signed development certificate '$subject' in Cert:\CurrentUser\My (for local testing ONLY; Windows SmartScreen will not trust it on other PCs)."
    return New-SelfSignedCertificate `
        -Type CodeSigningCert `
        -Subject $subject `
        -FriendlyName "Huilian Patrik Seidel Local Dev Code Signing" `
        -CertStoreLocation "Cert:\CurrentUser\My" `
        -KeyAlgorithm RSA `
        -KeyLength 3072 `
        -HashAlgorithm SHA256 `
        -NotAfter (Get-Date).AddYears(2)
}

function Resolve-SigningCertificate {
    if (-not [string]::IsNullOrWhiteSpace($CertPfxPath)) {
        $pfxFull = (Resolve-Path $CertPfxPath).Path
        $flags = [System.Security.Cryptography.X509Certificates.X509KeyStorageFlags]::Exportable
        $cert = [System.Security.Cryptography.X509Certificates.X509Certificate2]::new($pfxFull, $CertPassword, $flags)
        return @{ Mode = "PFX"; PfxPath = $pfxFull; Cert = $cert; IsSelfSigned = ($cert.Subject -eq $cert.Issuer) }
    }

    if (-not [string]::IsNullOrWhiteSpace($CertThumbprint)) {
        $tp = ($CertThumbprint -replace '\s+', '').ToUpperInvariant()
        foreach ($storePath in @("Cert:\CurrentUser\My", "Cert:\LocalMachine\My")) {
            $c = Get-ChildItem $storePath -CodeSigningCert -ErrorAction SilentlyContinue |
                 Where-Object { $_.Thumbprint.ToUpperInvariant() -eq $tp } | Select-Object -First 1
            if ($c) {
                return @{ Mode = "Store"; Thumbprint = $tp; Cert = $c; IsSelfSigned = ($c.Subject -eq $c.Issuer) }
            }
        }
        throw "Code-signing certificate with thumbprint '$CertThumbprint' not found in CurrentUser\My or LocalMachine\My."
    }

    if (-not [string]::IsNullOrWhiteSpace($CertSubject)) {
        foreach ($storePath in @("Cert:\CurrentUser\My", "Cert:\LocalMachine\My")) {
            $c = Get-ChildItem $storePath -CodeSigningCert -ErrorAction SilentlyContinue |
                 Where-Object { $_.Subject -like "*$CertSubject*" -and $_.NotAfter -gt (Get-Date) } |
                 Sort-Object NotAfter -Descending | Select-Object -First 1
            if ($c) {
                return @{ Mode = "Store"; Thumbprint = $c.Thumbprint; Cert = $c; IsSelfSigned = ($c.Subject -eq $c.Issuer) }
            }
        }
        throw "No valid code-signing certificate matching subject '$CertSubject' found."
    }

    if ($CreateSelfSignedDevCert) {
        $c = Get-OrCreateDevSelfSignedCert
        return @{ Mode = "Store"; Thumbprint = $c.Thumbprint; Cert = $c; IsSelfSigned = $true }
    }

    throw "No signing certificate configured. Supply -CertPfxPath, -CertThumbprint, -CertSubject, or -CreateSelfSignedDevCert."
}

# Collect target files
$targets = [System.Collections.Generic.List[string]]::new()
foreach ($p in $Path) {
    if (-not [string]::IsNullOrWhiteSpace($p) -and (Test-Path $p -PathType Leaf)) {
        $targets.Add((Resolve-Path $p).Path)
    }
}
if (-not [string]::IsNullOrWhiteSpace($Directory)) {
    $dirFull = (Resolve-Path $Directory).Path
    Get-ChildItem -Path $dirFull -Recurse -File | Where-Object {
        $_.Extension -in @(".exe", ".dll", ".vst3")
    } | ForEach-Object {
        $targets.Add($_.FullName)
    }
}

if ($targets.Count -eq 0) {
    Write-Host "[sign] No target files to sign."
    exit 0
}

# Filter out already validly signed binaries unless -ForceResign is set
$toSign = [System.Collections.Generic.List[string]]::new()
foreach ($file in ($targets | Select-Object -Unique)) {
    if (-not $ForceResign) {
        $sig = Get-AuthenticodeSignature -FilePath $file -ErrorAction SilentlyContinue
        if ($sig -and $sig.Status -eq "Valid") {
            Write-Host "[sign] Preserving existing valid signature: $(Split-Path $file -Leaf)"
            continue
        }
    }
    $toSign.Add($file)
}

if ($toSign.Count -eq 0) {
    Write-Host "[sign] All target files already have valid signatures."
    exit 0
}

$certInfo = Resolve-SigningCertificate
$signTool = Find-SignTool
$useTimestamp = (-not $NoTimestamp) -and (-not $certInfo.IsSelfSigned) -and (-not [string]::IsNullOrWhiteSpace($TimestampUrl))
$tsFallbacks = @($TimestampUrl, "http://timestamp.sectigo.com") | Select-Object -Unique

Write-Host "[sign] Signing $($toSign.Count) file(s) with '$($certInfo.Cert.Subject)' (engine: $(if ($signTool) { 'signtool.exe' } else { 'PowerShell Set-AuthenticodeSignature' }))..."

if ($signTool) {
    $batchSize = 20
    for ($i = 0; $i -lt $toSign.Count; $i += $batchSize) {
        $end = [Math]::Min($i + $batchSize - 1, $toSign.Count - 1)
        $batch = @()
        for ($j = $i; $j -le $end; $j++) { $batch += $toSign[$j] }

        $signed = $false
        $tsList = if ($useTimestamp) { $tsFallbacks } else { @("") }
        foreach ($ts in $tsList) {
            $args = [System.Collections.Generic.List[string]]::new()
            $args.Add("sign")
            $args.Add("/fd")
            $args.Add("SHA256")
            if ($certInfo.Mode -eq "PFX") {
                $args.Add("/f")
                $args.Add($certInfo.PfxPath)
                if (-not [string]::IsNullOrEmpty($CertPassword)) {
                    $args.Add("/p")
                    $args.Add($CertPassword)
                }
            } else {
                $args.Add("/sha1")
                $args.Add($certInfo.Thumbprint)
            }
            if (-not [string]::IsNullOrWhiteSpace($ts)) {
                $args.Add("/tr")
                $args.Add($ts)
                $args.Add("/td")
                $args.Add("SHA256")
            }
            foreach ($bf in $batch) { $args.Add($bf) }

            & $signTool @args
            if ($LASTEXITCODE -eq 0) {
                $signed = $true
                break
            }
            Write-Warning "[sign] signtool failed (timestamp='$ts', exit=$LASTEXITCODE); retrying..."
        }
        if (-not $signed) {
            throw "signtool.exe failed to sign batch starting at '$($batch[0])'."
        }
    }
} else {
    foreach ($file in $toSign) {
        $signPath = $file
        $renamedFromVst3 = $false
        if ([System.IO.Path]::GetExtension($file).Equals(".vst3", [System.StringComparison]::OrdinalIgnoreCase)) {
            $tmpDll = "$file.signing_tmp.dll"
            Move-Item -LiteralPath $file -Destination $tmpDll -Force
            $signPath = $tmpDll
            $renamedFromVst3 = $true
        }
        try {
            $res = $null
            if ($useTimestamp) {
                foreach ($ts in $tsFallbacks) {
                    $res = Set-AuthenticodeSignature -FilePath $signPath -Certificate $certInfo.Cert -HashAlgorithm SHA256 -TimestampServer $ts
                    if ($res.SignerCertificate -and $res.SignerCertificate.Thumbprint -eq $certInfo.Cert.Thumbprint -and
                        ($res.Status -eq "Valid" -or ($certInfo.IsSelfSigned -and $res.Status -eq "UnknownError"))) {
                        break
                    }
                }
            } else {
                $res = Set-AuthenticodeSignature -FilePath $signPath -Certificate $certInfo.Cert -HashAlgorithm SHA256
            }

            $ok = $res -and $res.SignerCertificate -and
                  ($res.SignerCertificate.Thumbprint -eq $certInfo.Cert.Thumbprint) -and
                  ($res.Status -eq "Valid" -or ($certInfo.IsSelfSigned -and $res.Status -eq "UnknownError"))
            if (-not $ok) {
                throw "Set-AuthenticodeSignature failed for '$file': Status=$($res.Status) Message=$($res.StatusMessage)"
            }
        }
        finally {
            if ($renamedFromVst3 -and (Test-Path -LiteralPath $signPath)) {
                Move-Item -LiteralPath $signPath -Destination $file -Force
            }
        }
    }
}

Write-Host "[sign] Signed $($toSign.Count) file(s) successfully."

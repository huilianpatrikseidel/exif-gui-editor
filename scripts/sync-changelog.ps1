param(
    [string]$ChangelogPath = "",
    [string]$Version = "",
    [string]$OutReleaseNotesPath = "",
    [string]$SyncMetainfoPath = "",
    [switch]$PrintJson
)

$ErrorActionPreference = "Stop"

$RepoRoot = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($ChangelogPath)) {
    $ChangelogPath = Join-Path $RepoRoot "CHANGELOG.md"
}
if (-not (Test-Path $ChangelogPath)) {
    throw "Changelog file not found: $ChangelogPath"
}

function ConvertFrom-InlineMarkdown {
    param([string]$Text)
    if ([string]::IsNullOrEmpty($Text)) { return "" }
    $s = [regex]::Replace($Text, '\[([^\]]+)\]\([^\)]+\)', '$1')
    $s = [regex]::Replace($s, '\*\*([^*]+)\*\*', '$1')
    $s = [regex]::Replace($s, '__([^_]+)__', '$1')
    $s = [regex]::Replace($s, '`([^`]+)`', '$1')
    return $s.Trim()
}

function Parse-KeepAChangelog {
    param([string]$Path)
    $utf8 = [System.Text.UTF8Encoding]::new($false)
    $lines = [System.IO.File]::ReadAllLines($Path, $utf8)
    $sections = [System.Collections.Generic.List[object]]::new()

    $curVer = $null
    $curDate = ""
    $curLines = [System.Collections.Generic.List[string]]::new()

    foreach ($rawLine in $lines) {
        if ($rawLine -match '^\[[^\]]+\]:\s*https?://') {
            break
        }
        if ($rawLine -match '^##\s+\[?([^\]\s]+)\]?(?:\s*(?:-|\u2013|\u2014)\s*(\d{4}-\d{2}-\d{2}))?') {
            if ($null -ne $curVer) {
                $body = ($curLines -join "`n").Trim()
                $sections.Add([ordered]@{
                    version  = $curVer
                    date     = $curDate
                    markdown = $body
                })
            }
            $curVer = $Matches[1].Trim()
            $curDate = if ($Matches.Count -ge 3 -and $Matches[2]) { $Matches[2].Trim() } else { "" }
            $curLines = [System.Collections.Generic.List[string]]::new()
            continue
        }
        if ($null -ne $curVer) {
            $curLines.Add($rawLine)
        }
    }
    if ($null -ne $curVer) {
        $body = ($curLines -join "`n").Trim()
        $sections.Add([ordered]@{
            version  = $curVer
            date     = $curDate
            markdown = $body
        })
    }
    return $sections
}

function Resolve-VersionSection {
    param(
        [System.Collections.Generic.List[object]]$Sections,
        [string]$RequestedVersion
    )
    $norm = if ([string]::IsNullOrWhiteSpace($RequestedVersion)) { "" } else { $RequestedVersion.Trim().TrimStart('v', 'V') }
    $base3 = ""
    if ($norm -match '^(\d+\.\d+\.\d+)') {
        $base3 = $Matches[1]
    }

    if (-not [string]::IsNullOrWhiteSpace($norm)) {
        foreach ($s in $Sections) {
            if ($s.version.Equals($norm, [System.StringComparison]::OrdinalIgnoreCase) -and -not [string]::IsNullOrWhiteSpace($s.markdown)) {
                return $s
            }
        }
    }
    if (-not [string]::IsNullOrWhiteSpace($base3)) {
        foreach ($s in $Sections) {
            if ($s.version.Equals($base3, [System.StringComparison]::OrdinalIgnoreCase) -and -not [string]::IsNullOrWhiteSpace($s.markdown)) {
                return $s
            }
        }
    }
    foreach ($s in $Sections) {
        if (-not $s.version.Equals("Unreleased", [System.StringComparison]::OrdinalIgnoreCase) -and -not [string]::IsNullOrWhiteSpace($s.markdown)) {
            return $s
        }
    }
    foreach ($s in $Sections) {
        if (-not [string]::IsNullOrWhiteSpace($s.markdown)) {
            return $s
        }
    }
    return $null
}

function ConvertTo-AppStreamDescriptionXml {
    param([string]$Markdown)
    $sb = [System.Text.StringBuilder]::new()
    [void]$sb.AppendLine("      <description>")
    $inList = $false
    $rawLines = $Markdown -split "`r?`n"

    foreach ($line in $rawLines) {
        $t = $line.Trim()
        if ([string]::IsNullOrEmpty($t) -or $t.StartsWith('```')) {
            continue
        }
        if ($t -match '^#{1,6}\s+(.+)$') {
            if ($inList) {
                [void]$sb.AppendLine("        </ul>")
                $inList = $false
            }
            $heading = ConvertFrom-InlineMarkdown $Matches[1]
            if (-not $heading.EndsWith(':')) { $heading += ':' }
            $esc = [System.Security.SecurityElement]::Escape($heading)
            [void]$sb.AppendLine("        <p>$esc</p>")
        } elseif ($t -match '^[-*+]\s+(.+)$') {
            if (-not $inList) {
                [void]$sb.AppendLine("        <ul>")
                $inList = $true
            }
            $item = ConvertFrom-InlineMarkdown $Matches[1]
            $esc = [System.Security.SecurityElement]::Escape($item)
            [void]$sb.AppendLine("          <li>$esc</li>")
        } else {
            if ($inList) {
                [void]$sb.AppendLine("        </ul>")
                $inList = $false
            }
            $para = ConvertFrom-InlineMarkdown $t
            $esc = [System.Security.SecurityElement]::Escape($para)
            [void]$sb.AppendLine("        <p>$esc</p>")
        }
    }

    if ($inList) {
        [void]$sb.AppendLine("        </ul>")
    }
    [void]$sb.Append("      </description>")
    return $sb.ToString()
}

function Sync-AppStreamReleases {
    param(
        [string]$MetainfoPath,
        [System.Collections.Generic.List[object]]$Sections
    )
    if (-not (Test-Path $MetainfoPath)) {
        throw "Metainfo file not found: $MetainfoPath"
    }

    $utf8 = [System.Text.UTF8Encoding]::new($false)
    $xmlText = [System.IO.File]::ReadAllText($MetainfoPath, $utf8)

    $sb = [System.Text.StringBuilder]::new()
    [void]$sb.AppendLine("  <releases>")
    foreach ($s in $Sections) {
        if ($s.version.Equals("Unreleased", [System.StringComparison]::OrdinalIgnoreCase)) { continue }
        if ([string]::IsNullOrWhiteSpace($s.markdown)) { continue }

        $verEsc = [System.Security.SecurityElement]::Escape($s.version)
        if (-not [string]::IsNullOrWhiteSpace($s.date)) {
            $dateEsc = [System.Security.SecurityElement]::Escape($s.date)
            [void]$sb.AppendLine("    <release version=`"$verEsc`" date=`"$dateEsc`">")
        } else {
            [void]$sb.AppendLine("    <release version=`"$verEsc`">")
        }
        [void]$sb.AppendLine((ConvertTo-AppStreamDescriptionXml $s.markdown))
        [void]$sb.AppendLine("    </release>")
    }
    [void]$sb.Append("  </releases>")

    $replacement = ($sb.ToString() -replace "`r`n", "`n").Replace('$', '$$')
    $updated = [regex]::Replace($xmlText, '[ \t]*<releases>[\s\S]*?</releases>', $replacement)
    if ($updated -eq $xmlText -and ($xmlText -notmatch '<releases>')) {
        throw "Could not locate <releases> block in $MetainfoPath"
    }
    [System.IO.File]::WriteAllText($MetainfoPath, ($updated -replace "`r`n", "`n"), $utf8)

    # Strict XML validation
    [void][xml][System.IO.File]::ReadAllText($MetainfoPath, $utf8)
}

$sections = Parse-KeepAChangelog -Path $ChangelogPath
$resolved = Resolve-VersionSection -Sections $sections -RequestedVersion $Version

if (-not [string]::IsNullOrWhiteSpace($SyncMetainfoPath)) {
    Sync-AppStreamReleases -MetainfoPath $SyncMetainfoPath -Sections $sections
}

$notesBody = if ($null -ne $resolved) { $resolved.markdown } else { "" }
$resolvedDate = if ($null -ne $resolved) { $resolved.date } else { "" }
$resolvedVer = if ($null -ne $resolved) { $resolved.version } else { $Version }

if (-not [string]::IsNullOrWhiteSpace($OutReleaseNotesPath)) {
    $outDir = Split-Path -Parent $OutReleaseNotesPath
    if (-not [string]::IsNullOrWhiteSpace($outDir) -and -not (Test-Path $outDir)) {
        New-Item -ItemType Directory -Force -Path $outDir | Out-Null
    }
    $content = if (-not [string]::IsNullOrWhiteSpace($notesBody)) { $notesBody } else { "Release v$Version." }
    [System.IO.File]::WriteAllText($OutReleaseNotesPath, $content + "`n", [System.Text.UTF8Encoding]::new($false))
}

$result = [ordered]@{
    version  = $resolvedVer
    date     = $resolvedDate
    markdown = $notesBody
}

if ($PrintJson) {
    $result | ConvertTo-Json -Depth 4
} else {
    $result
}

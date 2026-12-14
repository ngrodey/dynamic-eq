<#
.SYNOPSIS
    Packages the Release VST3 bundle into a zip archive and publishes a GitHub Release
    with the VST3 zip attached for download. Works with zero external tools (uses the
    built-in GitHub REST API if 'gh' is not installed).

.EXAMPLE
    .\scripts\create-github-release.cmd
    .\scripts\create-github-release.cmd -Tag "v0.1.0" -Title "FreqThings Dynamic EQ v0.1.0"
#>
[CmdletBinding()]
param(
    [string]$Tag = "v0.1.0",
    [string]$Title = "FreqThings Dynamic EQ v0.1.0",
    [string]$RemoteName = "origin",
    [string]$Owner = "",
    [string]$RepoName = "",
    [string]$Token = "",
    [switch]$PackageOnly
)

$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"

$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$GitSafePath = $RepoRoot -replace '\\', '/'
Push-Location $RepoRoot
try {
    # 1. Locate Release VST3 bundle
    $Vst3Src = Join-Path $RepoRoot "build\equinox-dpeq-plugin_artefacts\Release\VST3\equinox-dpeq-plugin.vst3"
    if (-not (Test-Path $Vst3Src)) {
        Write-Error "Release VST3 not found at '$Vst3Src'. Build Release first: cmake --build build --config Release"
        exit 1
    }

    # 2. Package VST3 bundle + INSTALL.txt into dist/
    $DistDir  = Join-Path $RepoRoot "dist"
    $StageDir = Join-Path $DistDir "stage"
    $ZipName  = "FreqThings-Dynamic-EQ-$Tag-Windows-VST3.zip"
    $ZipPath  = Join-Path $DistDir $ZipName

    if (Test-Path $StageDir) { Remove-Item -LiteralPath $StageDir -Recurse -Force }
    New-Item -ItemType Directory -Path $StageDir -Force | Out-Null
    Copy-Item -LiteralPath $Vst3Src -Destination $StageDir -Recurse -Force

    $installText = @"
FreqThings Dynamic EQ ($Tag) - Windows VST3
===========================================

Install:
1. Copy the 'equinox-dpeq-plugin.vst3' folder into:
     C:\Program Files\Common Files\VST3\
2. In your DAW (e.g. Ableton Live), enable VST3 plug-ins and click Re-Scan.
3. Load: Plug-ins -> Effects -> FreqThings -> Dynamic EQ.

Notes:
- Keep Delay Compensation ON in your DAW for time-aligned spectral processing
  (reports 0 samples on the biquad path, 768 samples when Spectral Bell is active).
"@
    Set-Content -Path (Join-Path $StageDir "INSTALL.txt") -Value $installText -Encoding UTF8

    if (Test-Path $ZipPath) { Remove-Item -LiteralPath $ZipPath -Force }
    Write-Host "Packaging $ZipName..." -ForegroundColor Cyan
    Compress-Archive -Path (Join-Path $StageDir "*") -DestinationPath $ZipPath -CompressionLevel Optimal
    Remove-Item -LiteralPath $StageDir -Recurse -Force

    $sha256 = (Get-FileHash -Path $ZipPath -Algorithm SHA256).Hash.ToLowerInvariant()
    $sizeMb = [Math]::Round((Get-Item $ZipPath).Length / 1MB, 2)
    Write-Host "Packaged: $ZipPath ($sizeMb MB, SHA256: $sha256)" -ForegroundColor Green

    if ($PackageOnly) { return }

    # 3. Resolve GitHub Owner / RepoName from git remote if not explicitly passed
    if ([string]::IsNullOrWhiteSpace($Owner) -or [string]::IsNullOrWhiteSpace($RepoName)) {
        $prevEap = $ErrorActionPreference
        $ErrorActionPreference = "Continue"
        $safeDirs = & git config --global --get-all safe.directory 2>$null
        if ($safeDirs -notcontains $GitSafePath) {
            & git config --global --add safe.directory $GitSafePath 2>$null
        }
        $remoteUrl = (& git remote get-url $RemoteName 2>$null)
        $ErrorActionPreference = $prevEap

        if ($remoteUrl -match 'github\.com[:/]([^/]+)/([^/.]+?)(?:\.git)?$') {
            if ([string]::IsNullOrWhiteSpace($Owner))    { $Owner    = $Matches[1] }
            if ([string]::IsNullOrWhiteSpace($RepoName)) { $RepoName = $Matches[2] }
        } else {
            Write-Error "Could not parse GitHub owner/repo from remote '$RemoteName' ('$remoteUrl'). Pass -Owner and -RepoName explicitly."
            exit 1
        }
    }

    $notes = @"
## FreqThings Dynamic EQ $Tag (Windows VST3)

24-band dynamic + spectral parametric equalizer VST3 plugin by **FreqThings**.

### Highlights
- **24 bands, 11 filter types**: Bell, Notch, Low/High Shelf (Q-aware), 6-96 dB/oct Low/High Cut (resonant Q), Band Pass, All Pass, Tilt Shelf, Flat Tilt, and Spectral Bell.
- **Per-band dynamics & routing**: Peak/RMS detector, soft-knee engagement, Stereo / Mid / Side / Left / Right routing, Auto Gain, output gain, and phase invert.
- **Spectral & pitch tracking**: Asymmetric morphing bell, Auto / MIDI / Side-Chain pitch tracking, and Normal / Reversed spectral gating with dynamic 0 / 768-sample latency reporting.
- **Material 3 Dark UI**: Interactive spectrum display, tonal band tabs, context-sensitive control veils, and accessible typography.

### Download & Install
1. Download **$ZipName** below.
2. Extract ``equinox-dpeq-plugin.vst3`` to ``C:\Program Files\Common Files\VST3\``.
3. Re-scan VST3 plug-ins in your DAW and load **FreqThings → Dynamic EQ**.

**SHA-256**: ``$sha256``
"@

    # 4. Publish release via GitHub CLI (if present) or built-in GitHub REST API
    if (Get-Command "gh" -ErrorAction SilentlyContinue) {
        Write-Host "Publishing release $Tag via GitHub CLI..." -ForegroundColor Cyan
        & gh release create $Tag $ZipPath --repo "$Owner/$RepoName" --title $Title --notes $notes
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
        return
    }

    Write-Host "GitHub CLI (gh) not found - using built-in GitHub REST API." -ForegroundColor Cyan
    if ([string]::IsNullOrWhiteSpace($Token)) { $Token = $env:GITHUB_TOKEN }
    if ([string]::IsNullOrWhiteSpace($Token)) {
        Write-Host ""
        Write-Host "Paste your GitHub Personal Access Token (classic, 'repo' scope):" -ForegroundColor Yellow
        $sec = Read-Host "GitHub token (input hidden)" -AsSecureString
        $bstr = [System.Runtime.InteropServices.Marshal]::SecureStringToBSTR($sec)
        try { $Token = [System.Runtime.InteropServices.Marshal]::PtrToStringAuto($bstr) }
        finally { [System.Runtime.InteropServices.Marshal]::ZeroFreeBSTR($bstr) }
    }
    if ([string]::IsNullOrWhiteSpace($Token)) {
        Write-Error "No GitHub token provided."
        exit 1
    }

    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $headers = @{
        Authorization = "Bearer $Token"
        Accept        = "application/vnd.github+json"
        "User-Agent"  = "FreqThings-Dynamic-EQ-Release-Script"
    }

    $releaseApi = "https://api.github.com/repos/$Owner/$RepoName/releases"
    $body = @{
        tag_name   = $Tag
        name       = $Title
        body       = $notes
        draft      = $false
        prerelease = $false
    } | ConvertTo-Json

    Write-Host "Creating GitHub Release '$Tag' on $Owner/$RepoName..." -ForegroundColor Cyan
    $release = $null
    try {
        $release = Invoke-RestMethod -Uri $releaseApi -Headers $headers -Method Post -Body $body -ContentType "application/json"
    }
    catch {
        $statusCode = $null
        if ($_.Exception.Response) { $statusCode = [int]$_.Exception.Response.StatusCode }
        if ($statusCode -eq 422) {
            Write-Host "Release '$Tag' already exists - fetching existing release..." -ForegroundColor Yellow
            $release = Invoke-RestMethod -Uri "$releaseApi/tags/$Tag" -Headers $headers -Method Get
        } else {
            throw
        }
    }

    # Remove existing asset with the same name if re-uploading
    if ($release.assets) {
        foreach ($a in $release.assets) {
            if ($a.name -eq $ZipName) {
                Write-Host "Replacing existing release asset '$ZipName'..." -ForegroundColor Yellow
                Invoke-RestMethod -Uri $a.url -Headers $headers -Method Delete | Out-Null
            }
        }
    }

    $uploadUrl = "https://uploads.github.com/repos/$Owner/$RepoName/releases/$($release.id)/assets?name=$([Uri]::EscapeDataString($ZipName))"
    Write-Host "Uploading $ZipName ($sizeMb MB)..." -ForegroundColor Cyan
    $asset = Invoke-RestMethod -Uri $uploadUrl -Headers $headers -Method Post -InFile $ZipPath -ContentType "application/zip"

    Write-Host ""
    Write-Host "Release published!" -ForegroundColor Green
    Write-Host "  Release page : $($release.html_url)" -ForegroundColor White
    Write-Host "  VST3 download: $($asset.browser_download_url)" -ForegroundColor White
}
finally {
    Pop-Location
}

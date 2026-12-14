<#
.SYNOPSIS
    Creates a new GitHub repository for FreqThings Dynamic EQ and pushes the local repo.
    Works with GitHub CLI (gh) if installed, or falls back to the GitHub REST API
    (using GITHUB_TOKEN / -Token / interactive prompt) — no extra tools required.

.EXAMPLE
    .\scripts\create-github-repo.cmd
    .\scripts\create-github-repo.cmd -RepoName "dynamic-eq" -Visibility public
    .\scripts\create-github-repo.cmd -Owner "FreqThings" -RepoName "dynamic-eq" -Visibility private
    .\scripts\create-github-repo.cmd -RepoUrl "https://github.com/FreqThings/dynamic-eq.git"
#>
[CmdletBinding()]
param(
    [string]$RepoName = "dynamic-eq",

    [ValidateSet("private", "public")]
    [string]$Visibility = "private",

    [string]$Description = "Dynamic + spectral parametric equalizer VST3 plugin by FreqThings",

    [string]$Owner = "",

    [string]$RemoteName = "origin",

    [string]$CommitMessage = "Initial commit: FreqThings Dynamic EQ",

    [string]$Token = "",

    [string]$RepoUrl = "",

    [switch]$SkipCommit
)

$ErrorActionPreference = "Stop"

if (-not (Get-Command "git" -ErrorAction SilentlyContinue)) {
    Write-Error "'git' was not found on PATH. Install Git from https://git-scm.com/downloads"
    exit 1
}

$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$GitSafePath = $RepoRoot -replace '\\', '/'
Push-Location $RepoRoot
try {
    # 0. Ensure Git trusts this directory (avoids "detected dubious ownership" on copied/external drives)
    $prevEap = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    $safeDirs = & git config --global --get-all safe.directory 2>$null
    $ErrorActionPreference = $prevEap
    if ($safeDirs -notcontains $GitSafePath) {
        Write-Host "Marking '$GitSafePath' as a Git safe.directory..." -ForegroundColor Cyan
        & git config --global --add safe.directory $GitSafePath
    }

    # 1. Ensure this directory is a git repository
    if (-not (Test-Path ".git")) {
        Write-Host "Initializing git repository..." -ForegroundColor Cyan
        & git init -b main
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }

    # 2. Stage and commit any pending changes unless -SkipCommit is specified
    if (-not $SkipCommit) {
        $status = & git status --porcelain
        if ($status) {
            Write-Host "Staging and committing local changes..." -ForegroundColor Cyan
            & git add -A
            if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
            & git commit -m $CommitMessage
            if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
        } else {
            Write-Host "Working tree is clean." -ForegroundColor Green
        }
    }

    $RemoteUrl = ""
    $HtmlUrl   = ""

    # 3. Create repository (unless -RepoUrl was provided for an already-created repo)
    if (-not [string]::IsNullOrWhiteSpace($RepoUrl)) {
        $RemoteUrl = if ($RepoUrl.EndsWith(".git")) { $RepoUrl } else { "$RepoUrl.git" }
        $HtmlUrl   = $RemoteUrl -replace '\.git$', ''
    }
    elseif (Get-Command "gh" -ErrorAction SilentlyContinue) {
        # Path A: GitHub CLI
        Write-Host "Using GitHub CLI (gh)..." -ForegroundColor Cyan
        & gh auth status 2>&1 | Out-Null
        if ($LASTEXITCODE -ne 0) {
            & gh auth login
            if ($LASTEXITCODE -ne 0) { Write-Error "GitHub authentication failed."; exit 1 }
        }
        $TargetRepo = if ([string]::IsNullOrWhiteSpace($Owner)) { $RepoName } else { "$Owner/$RepoName" }
        $VisFlag = if ($Visibility -eq "public") { "--public" } else { "--private" }
        Write-Host "Creating GitHub repository '$TargetRepo' ($Visibility)..." -ForegroundColor Cyan
        & gh repo create $TargetRepo $VisFlag --description $Description
        if ($LASTEXITCODE -ne 0) { Write-Error "Failed to create GitHub repository '$TargetRepo'."; exit 1 }

        $HtmlUrl   = (& gh repo view $TargetRepo --json url -q .url).Trim()
        $RemoteUrl = "$HtmlUrl.git"
    }
    else {
        # Path B: Built-in GitHub REST API (no gh CLI required)
        Write-Host "GitHub CLI (gh) not found - using built-in GitHub REST API." -ForegroundColor Cyan
        if ([string]::IsNullOrWhiteSpace($Token)) { $Token = $env:GITHUB_TOKEN }
        if ([string]::IsNullOrWhiteSpace($Token)) {
            Write-Host ""
            Write-Host "Create a GitHub Personal Access Token (classic, 'repo' scope) at:" -ForegroundColor Yellow
            Write-Host "  https://github.com/settings/tokens/new?scopes=repo&description=FreqThings-Dynamic-EQ" -ForegroundColor White
            Write-Host ""
            $sec = Read-Host "Paste your GitHub token (input hidden)" -AsSecureString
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
            "User-Agent"  = "FreqThings-Dynamic-EQ-Script"
        }

        # Determine whether -Owner is the authenticated user or an organization
        $me = Invoke-RestMethod -Uri "https://api.github.com/user" -Headers $headers -Method Get
        $apiUrl = "https://api.github.com/user/repos"
        if (-not [string]::IsNullOrWhiteSpace($Owner) -and $Owner -ine $me.login) {
            $apiUrl = "https://api.github.com/orgs/$Owner/repos"
        }

        $body = @{
            name        = $RepoName
            description = $Description
            private     = ($Visibility -eq "private")
            auto_init   = $false
        } | ConvertTo-Json

        $ownerLogin = if (-not [string]::IsNullOrWhiteSpace($Owner)) { $Owner } else { $me.login }
        Write-Host "Creating GitHub repository '$ownerLogin/$RepoName' ($Visibility)..." -ForegroundColor Cyan
        try {
            $repo = Invoke-RestMethod -Uri $apiUrl -Headers $headers -Method Post -Body $body -ContentType "application/json"
        }
        catch {
            $statusCode = $null
            if ($_.Exception.Response) { $statusCode = [int]$_.Exception.Response.StatusCode }
            if ($statusCode -eq 422) {
                Write-Host "Repository '$ownerLogin/$RepoName' already exists - using existing repo..." -ForegroundColor Yellow
                $repo = Invoke-RestMethod -Uri "https://api.github.com/repos/$ownerLogin/$RepoName" -Headers $headers -Method Get
            } else {
                throw
            }
        }
        $HtmlUrl   = $repo.html_url
        $RemoteUrl = $repo.clone_url
    }

    # 4. Wire git remote
    $prevEap = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    $existingRemote = & git remote get-url $RemoteName 2>$null
    $remoteCode = $LASTEXITCODE
    $ErrorActionPreference = $prevEap
    if ($remoteCode -eq 0 -and $existingRemote) {
        Write-Host "Updating existing remote '$RemoteName' -> $RemoteUrl" -ForegroundColor Yellow
        & git remote set-url $RemoteName $RemoteUrl
    } else {
        Write-Host "Adding remote '$RemoteName' -> $RemoteUrl" -ForegroundColor Cyan
        & git remote add $RemoteName $RemoteUrl
    }
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    # 5. Push current branch and set upstream
    $Branch = (& git rev-parse --abbrev-ref HEAD).Trim()
    Write-Host "Pushing branch '$Branch' to '$RemoteName'..." -ForegroundColor Cyan
    & git push -u $RemoteName $Branch
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    Write-Host ""
    Write-Host "Done! Repository live at: $HtmlUrl" -ForegroundColor Green
}
finally {
    Pop-Location
}

#requires -Version 5.1
<#
.SYNOPSIS
    Checks the personal-branch policy and measures upstream drift.

.DESCRIPTION
    Intended to run before a release or before merging a new upstream tag.
    It fails when the current branch is main, when main no longer mirrors
    personal/main, or when the personal branch does not contain the base.
    Drift in shared upstream files is reported; the Notepad4.cpp budget is a
    warning rather than a hard failure.

.PARAMETER BaseRef
    Upstream base to compare against. Defaults to personal/main, then main.
#>
[CmdletBinding()]
param(
    [string]$BaseRef
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$failures = [System.Collections.Generic.List[string]]::new()
$warnings = [System.Collections.Generic.List[string]]::new()

function Fail([string]$message) {
    $failures.Add($message)
    Write-Host "FAIL  $message" -ForegroundColor Red
}
function Warn([string]$message) {
    $warnings.Add($message)
    Write-Host "WARN  $message" -ForegroundColor Yellow
}
function Ok([string]$message) {
    Write-Host "OK    $message" -ForegroundColor Green
}
function RefExists([string]$ref) {
    git show-ref --verify --quiet $ref
    return $LASTEXITCODE -eq 0
}

Write-Host '== Branch policy ==' -ForegroundColor Cyan
$branch = (git rev-parse --abbrev-ref HEAD).Trim()
if ($branch -eq 'main') {
    Fail 'current branch is main; personal commits must stay on the personal branch'
} else {
    Ok "current branch: $branch"
}

$hasMain = RefExists 'refs/heads/main'
$hasMirror = RefExists 'refs/remotes/personal/main'
if ($hasMain -and $hasMirror) {
    $main = (git rev-parse main).Trim()
    $mirror = (git rev-parse personal/main).Trim()
    if ($main -ne $mirror) {
        Fail "main ($main) does not mirror personal/main ($mirror)"
    } else {
        Ok "main mirrors personal/main at $main"
    }
} elseif ($hasMain) {
    Warn 'personal/main is not fetched; using local main as the base'
} else {
    Warn 'main is not present; branch mirror check skipped'
}

if (-not $BaseRef) {
    $BaseRef = if ($hasMirror) { 'personal/main' } elseif ($hasMain) { 'main' } else { 'HEAD' }
}
$base = (git rev-parse $BaseRef).Trim()
Ok "base: $BaseRef @ $base"

git merge-base --is-ancestor $base HEAD 2>$null
if ($LASTEXITCODE -ne 0) {
    Fail "$BaseRef is not an ancestor of HEAD; rebase onto the official base"
} else {
    Ok "$BaseRef is an ancestor of HEAD"
}

Write-Host '== Shared-file drift ==' -ForegroundColor Cyan
$sharedFiles = @(
    'src/Notepad4.cpp',
    'src/resource.h',
    'src/Notepad4.rc',
    'locale/zh-Hans/Notepad4.rc',
    'build/VisualStudio/Notepad4.vcxproj',
    '.gitattributes'
)
$notepadDrift = 0
foreach ($file in $sharedFiles) {
    $numstat = git diff --numstat $base -- $file
    if (-not $numstat) { continue }
    $parts = $numstat -split "`t"
    if ($parts.Count -lt 2 -or $parts[0] -eq '-') { continue }
    $added = [int]$parts[0]
    $deleted = [int]$parts[1]
    $drift = $added + $deleted
    if ($file -eq 'src/Notepad4.cpp') { $notepadDrift = $drift }
    Write-Host ("  {0,-44} +{1,-5} -{2,-5} ({3})" -f $file, $added, $deleted, $drift)
}
if ($notepadDrift -gt 600) {
    Warn "src/Notepad4.cpp drift is $notepadDrift lines; keep moving integration code into src/Personal"
} elseif ($notepadDrift -gt 0) {
    Ok "src/Notepad4.cpp drift is $notepadDrift lines"
} else {
    Ok 'src/Notepad4.cpp has no personal drift'
}

Write-Host '== Personal layout ==' -ForegroundColor Cyan
$personalFiles = @(git ls-files 'src/Personal/**')
Ok "src/Personal sources: $($personalFiles.Count) files"
if ($personalFiles.Count -eq 0) { Fail 'src/Personal is empty' }

$vcxproj = Get-Content 'build/VisualStudio/Notepad4.vcxproj' -Raw
if ($vcxproj -match 'Personal\.props') {
    Ok 'Personal.props is imported by Notepad4.vcxproj'
} else {
    Fail 'Personal.props is not imported by Notepad4.vcxproj'
}

$resourceHeader = Get-Content 'src/resource.h' -Raw
if ($resourceHeader -match 'Personal/Resources/Personal_res\.h') {
    Ok 'resource.h includes the personal ID header'
} else {
    Warn 'resource.h does not include Personal_res.h'
}

$mainRc = Get-Content 'src/Notepad4.rc' -Raw
if ($mainRc -match 'Personal/Resources/Personal\.rc') {
    Ok 'Notepad4.rc includes the personal dialog/string resource'
} else {
    Warn 'Notepad4.rc does not include Personal.rc'
}

Write-Host '== Upstream remote ==' -ForegroundColor Cyan
$upstreamPush = $null
try { $upstreamPush = (git remote get-url --push upstream 2>$null) } catch { }
if ($upstreamPush -and $upstreamPush -notmatch 'no_push') {
    Warn "upstream push URL is '$upstreamPush'; keep upstream fetch-only"
} else {
    Ok "upstream is fetch-only ($upstreamPush)"
}

Write-Host ''
if ($failures.Count -gt 0) {
    Write-Host "RESULT: FAILED ($($failures.Count) failure(s), $($warnings.Count) warning(s))" -ForegroundColor Red
    exit 1
}
Write-Host "RESULT: PASS ($($warnings.Count) warning(s))" -ForegroundColor Green
exit 0

#requires -Version 5.1
<#
.SYNOPSIS
    Checks that recent commit subjects contain Chinese text.

.DESCRIPTION
    Existing history contains English commits from before the Chinese commit
    convention. Use -Count to check only the newest commits; CI checks one.
#>
[CmdletBinding()]
param(
    [int]$Count = 1,
    [string]$Ref = 'HEAD'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$subjects = @(git log "-$Count" --format=%s $Ref)
if ($LASTEXITCODE -ne 0 -or $subjects.Count -eq 0) {
    Write-Error "cannot read commits from $Ref"
    exit 1
}

$failed = $false
foreach ($subject in $subjects) {
    if ($subject -match '[\u4e00-\u9fff]') {
        Write-Host "OK    $subject" -ForegroundColor Green
    } else {
        Write-Host "FAIL  $subject" -ForegroundColor Red
        $failed = $true
    }
}

if ($failed) {
    Write-Host 'Commit subjects must be written in Chinese; see CONTRIBUTING.md.' -ForegroundColor Yellow
    exit 1
}
exit 0

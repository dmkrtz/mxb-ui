<#
.SYNOPSIS
  Checks that release notes name the reported problems they fix: the line "Fixed issues: #12, #15" ("Fixed issues: none" when no
  reported problem is fixed). Used by Release-Preview.ps1, Publish-Site.ps1 and the build workflow.
.DESCRIPTION
  The line may stand on its own line, as a bullet, or between " | " separators (the update window's notes are one line per point).
  The numbers are the issues of the report service (label "report"). On a release (published on GitHub) the workflow
  .github/workflows/fixed-issues.yml comments "Fixed in v<version>" on each of them (the player sees it under My Reports) and
  closes them with a Stable release. With -Verify every number must exist as an issue of the repository (needs gh).
  Prints the normalised line ("Fixed issues: #12, #15"); throws when the line is missing or malformed.
.EXAMPLE
  .\tools\Check-FixedIssues.ps1 -File documentation\RELEASE-NOTES.md
  .\tools\Check-FixedIssues.ps1 -Text "MXB-UI 1.2.15: replies in the game | Fixed issues: #142, #150" -Verify
#>
[CmdletBinding()]
param([string]$Text = '', [string]$File = '', [switch]$Verify, [string]$Repo = 'dmkrtz/mxb-ui')
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if ($File) { $Text = [IO.File]::ReadAllText($File, [Text.Encoding]::UTF8) }
$m = [regex]::Match($Text, '(?im)Fixed issues:[ \t*_]*([^|\r\n]*?)[ \t*_]*(?:\||\r?\n|$)')
if (-not $m.Success) { throw 'the release notes need a line "Fixed issues: #12, #15" (or "Fixed issues: none")' }
$list = $m.Groups[1].Value.Trim()
if ($list -ieq 'none') { 'Fixed issues: none'; return }
if ($list -notmatch '^#\d+(\s*,\s*#\d+)*$') { throw "Fixed issues: '$list' - write issue numbers as '#12, #15' or 'none'" }
$nums = @([regex]::Matches($list, '#(\d+)') | ForEach-Object { [int]$_.Groups[1].Value } | Sort-Object -Unique)
if ($Verify) {
    $ghCmd = Get-Command gh -ErrorAction SilentlyContinue; $gh = if ($ghCmd) { $ghCmd.Source } else { 'C:\Program Files\GitHub CLI\gh.exe' }
    if (-not (Test-Path -LiteralPath $gh)) { throw 'GitHub CLI (gh) not found - cannot verify the issue numbers' }
    foreach ($n in $nums) {
        $j = & $gh issue view $n --repo $Repo --json number,labels 2>$null
        if ($LASTEXITCODE -ne 0 -or -not $j) { throw "Fixed issues: #$n is not an issue of $Repo" }
        $labels = @(($j | ConvertFrom-Json).labels | ForEach-Object { $_.name })
        if ($labels -notcontains 'report') { Write-Warning "#$n is not labelled 'report' (not a report from the game) - fine if it is meant" }
    }
}
'Fixed issues: ' + (($nums | ForEach-Object { "#$_" }) -join ', ')

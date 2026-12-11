<#
.SYNOPSIS
  Moves the current Preview release to the Stable channel (update channels).
  Copies update-preview.json + .sig to update.json + .sig - the signature covers exactly these bytes, so the copy stays
  valid; nothing is signed again. Stable installations get the release with their next check.
.EXAMPLE
  .\tools\Promote-Stable.ps1 -Version 0.10.25      # only if the preview is still 0.10.25 (guards against a newer preview)
#>
[CmdletBinding(SupportsShouldProcess)]
param([Parameter(Mandatory)][string]$Version, [string]$Dir = '')
Set-StrictMode -Version Latest
if (-not $Dir) { . (Join-Path $PSScriptRoot 'LocalSettings.ps1'); $sr = Get-LocalSetting siteRoot; if (-not $sr) { throw 'set the local setting siteRoot or pass -Dir' }; $Dir = Join-Path $sr 'download' }
$ErrorActionPreference = 'Stop'
$pj = Join-Path $Dir 'update-preview.json'; $ps = "$pj.sig"
foreach ($f in $pj, $ps) { if (-not (Test-Path -LiteralPath $f)) { throw "missing: $f" } }
$bytes = [IO.File]::ReadAllBytes($pj)
$info = [Text.Encoding]::UTF8.GetString($bytes) | ConvertFrom-Json
if ($info.version -ne $Version) { throw "Preview is $($info.version), not $Version - nothing changed" }
$zip = Join-Path $Dir $info.file
if (-not (Test-Path -LiteralPath $zip)) { throw "update ZIP missing: $zip" }
if ((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant() -ne $info.sha256) { throw "SHA-256 of $($info.file) does not match" }
$sj = Join-Path $Dir 'update.json'
if (Test-Path -LiteralPath $sj) {
    $old = ([IO.File]::ReadAllText($sj) | ConvertFrom-Json).version
    if ([version]$old -gt [version]$Version) { throw "Stable is already $old (newer than $Version)" }
}
if ($PSCmdlet.ShouldProcess($sj, "Stable -> $Version")) {
    # signature first: a check in between sees the old json with a new signature and simply fails once (no wrong install)
    Copy-Item -LiteralPath $ps -Destination "$sj.sig" -Force
    Copy-Item -LiteralPath $pj -Destination $sj -Force
    "Stable channel: $Version ($($info.file))"
}

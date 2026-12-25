<#
.SYNOPSIS
  One step for a Preview of MXB-UI: build, package, GitHub release preview-v<version>, update channel (only MXB-UI's own files), check.
.DESCRIPTION
  Replaces the hand-made sequence (build.ps1, package\Build-Package.ps1 -Channel preview, gh release create, gh release upload updates,
  tools\verify). Needs: the version in src\version.h raised, the work committed (the release names the commit), gh logged in.
  Stable is never touched (update.json stays); TrackTalk / Runtime Fixes descriptions are not uploaded.
.EXAMPLE
  .\tools\Release-Preview.ps1 -Notes "MXB-UI 1.2.8: what changed in one or two sentences (shown in the game's update window) | Fixed issues: #12, #15" -Body "Longer text for the GitHub release."
  The notes must name the reported problems they fix: "Fixed issues: #12, #15" (or "Fixed issues: none"). The update window lists them, and
  when the release is published .github/workflows/fixed-issues.yml comments "Fixed in v<version> (Preview)" on them (tools\Check-FixedIssues.ps1).
#>
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Notes, [string]$Body = '', [switch]$NoBuild, [switch]$NoPush, [string]$Repo = 'dmkrtz/mxb-ui')
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
Set-Location $root
$t0 = Get-Date
$ver = ([regex]::Match((Get-Content -Raw (Join-Path $root 'src\version.h')), '#define MXBUI_VERSION "([^"]+)"')).Groups[1].Value
if (-not $ver) { throw 'version not found in src\version.h' }
$fixedLine = & (Join-Path $PSScriptRoot 'Check-FixedIssues.ps1') -Text $Notes -Verify -Repo $Repo   # (throws when the line is missing / wrong)
$dirty = @(git status --porcelain -- src web documentation package tools | Where-Object { $_ -notmatch '^\?\?' })
if ($dirty.Count) { throw "uncommitted changes in the tracked folders - commit first:`n$($dirty -join "`n")" }
$exist = @(gh release list --repo $Repo --limit 100 --json tagName --jq '.[].tagName')
if ($exist -contains "preview-v$ver") { throw "preview-v$ver exists already - raise MXBUI_VERSION" }
$ErrorActionPreference = 'Continue'   # (native tools write warnings to stderr: not an error)
if (-not $NoBuild) { & powershell -NoProfile -File (Join-Path $root 'build.ps1') *> (Join-Path $env:TEMP 'mxbui-build.log'); if ($LASTEXITCODE -ne 0) { throw "build failed - see $env:TEMP\mxbui-build.log" } }
$out = Join-Path $env:TEMP "mxbui-rel-$ver"; if (Test-Path $out) { Remove-Item -Recurse -Force $out }
& powershell -NoProfile -File (Join-Path $root 'package\Build-Package.ps1') -Channel preview -Out $out -Notes $Notes *> (Join-Path $env:TEMP 'mxbui-package.log')
if ($LASTEXITCODE -ne 0) { throw "package failed - see $env:TEMP\mxbui-package.log" }
$pj = Get-Content -Raw (Join-Path $out 'update-preview.json') | ConvertFrom-Json
if ($pj.version -ne $ver) { throw "update-preview.json says $($pj.version), version.h $ver" }
if (-not $NoPush) { git push -q origin main; if ($LASTEXITCODE -ne 0) { throw 'git push failed' } }
$sha = (git rev-parse HEAD).Trim()
$zip = Join-Path $out "mxb-htmlui-preview-$ver.zip"; Copy-Item (Join-Path $out 'mxb-htmlui-latest.zip') $zip -Force
$h = (Get-FileHash $zip -Algorithm SHA256).Hash.ToLower()
$text = if ($Body) { $Body } else { $Notes }
if ($text -notmatch '(?i)Fixed issues:') { $text += "`n`n$fixedLine" }   # (the release text carries it: the workflow reads it from there)
$notesFile = Join-Path $out 'notes.txt'
@"
$text

Install by hand: close MX Bikes, unpack mxb-htmlui-preview-$ver.zip and copy the plugins folder into the game folder (next to mxbikes.exe). Installed copies on the Preview channel update themselves in the game. Built locally from commit $($sha.Substring(0,7)); SHA-256 of the ZIP: $h.
"@ | Set-Content $notesFile -Encoding UTF8
gh release create "preview-v$ver" $zip --repo $Repo --title "MXB-UI v$ver (Preview)" --notes-file $notesFile --prerelease --target $sha | Out-Null
if ($LASTEXITCODE -ne 0) { throw 'gh release create failed' }
gh release upload updates (Join-Path $out "mxb-ui-update-$ver.zip") (Join-Path $out 'update-preview.json') (Join-Path $out 'update-preview.json.sig') --repo $Repo --clobber | Out-Null
if ($LASTEXITCODE -ne 0) { throw 'gh release upload failed' }
# check: the description on the channel is signed with the key in the core and names the ZIP that is there
$chk = Join-Path $env:TEMP "mxbui-chk-$ver"; if (Test-Path $chk) { Remove-Item -Recurse -Force $chk }; New-Item -ItemType Directory $chk | Out-Null
gh release download updates --repo $Repo -p 'update-preview.json' -p "mxb-ui-update-$ver.zip" -D $chk | Out-Null
$j = Get-Content -Raw (Join-Path $chk 'update-preview.json') | ConvertFrom-Json
$zh = (Get-FileHash (Join-Path $chk "mxb-ui-update-$ver.zip") -Algorithm SHA256).Hash.ToLower()
if ($j.version -ne $ver -or $zh -ne $j.sha256) { throw "channel check failed: description $($j.version), zip hash matches $($zh -eq $j.sha256)" }
# Publish-Site reads the channel descriptions from the local download folder (siteRoot\download): keep the preview description there current,
# otherwise the website's start page keeps naming the previous Preview
. (Join-Path $root 'tools\LocalSettings.ps1')
$siteRoot = Get-LocalSetting siteRoot
if ($siteRoot -and (Test-Path -LiteralPath (Join-Path $siteRoot 'download'))) {
  foreach ($n in 'update-preview.json', 'update-preview.json.sig') { Copy-Item -LiteralPath (Join-Path $out $n) -Destination (Join-Path $siteRoot 'download') -Force }
}
"Preview $ver published in $([int]((Get-Date) - $t0).TotalSeconds) s: https://github.com/$Repo/releases/tag/preview-v$ver (channel: description $($j.version), update ZIP hash matches)"

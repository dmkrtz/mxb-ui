<#
.SYNOPSIS
  Publishes MXB-UI on GitHub (repository dmkrtz/mxb-ui):
    https://dmkrtz.github.io/mxb-ui/                              - website: documentation + UI editor (branch gh-pages)
    https://github.com/dmkrtz/mxb-ui/releases/latest/download/    - downloads (assets of the release v<version>)
    https://github.com/dmkrtz/mxb-ui/releases/download/updates/   - update channel (the plugin's update_url)
.DESCRIPTION
  Run after package\Build-Package.ps1 (it makes and signs the download and update files):
    1. docs2html.py -> the site with download links to the release assets; the UI editor (<siteRoot>\editor) -> editor\
    2. the site as ONE commit on the branch gh-pages (replaced every time - the branch keeps no history)
    3. release v<version> with mxb-htmlui-latest.zip, mxb-ui-sdk.zip and SHA256SUMS.txt (replaced if it exists)
    4. the update channel: the pre-release "updates" with update.json / update-preview.json (+ .sig) and the update ZIPs
       they name - also in every repository of -AlsoUpdates (installations of older versions still check there)
  Two update channels (Settings > Interface > Updates > Channel): Stable reads update.json, Preview update-preview.json - both
  in the release "updates". New versions go to Preview first; Stable only gets a version when it is released or promoted.
.EXAMPLE
  .\package\Build-Package.ps1 -Channel preview ; .\tools\Publish-Site.ps1 -Preview
                                          # a preview: only update-preview.json + its package (Stable, website download untouched)
  .\tools\Promote-Stable.ps1 -Version 1.1.0 ; .\tools\Publish-Site.ps1
                                          # the tested preview becomes Stable: website, download release, both channels
  .\package\Build-Package.ps1 -Channel stable ; .\tools\Publish-Site.ps1
                                          # a version straight to both channels (both descriptions point at it)
  .\tools\Publish-Site.ps1 -UpdatesOnly   # only the update channel (both descriptions as they are)
  .\tools\Publish-Site.ps1 -NoRelease     # only the site (documentation changes)
#>
[CmdletBinding(SupportsShouldProcess)]
param([string]$Repo = 'dmkrtz/mxb-ui', [string[]]$AlsoUpdates = @(), [string]$Downloads = '', [string]$Editor = '', [switch]$NoRelease, [switch]$Preview, [switch]$UpdatesOnly)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
. (Join-Path $root 'tools\LocalSettings.ps1')
$siteRoot = Get-LocalSetting siteRoot
if (-not $Downloads) { if (-not $siteRoot) { throw 'set the local setting siteRoot or pass -Downloads' }; $Downloads = Join-Path $siteRoot 'download' }
if (-not $Editor -and $siteRoot) { $Editor = Join-Path $siteRoot 'editor' }
$ghCmd = Get-Command gh -ErrorAction SilentlyContinue; $gh = if ($ghCmd) { $ghCmd.Source } else { 'C:\Program Files\GitHub CLI\gh.exe' }
if (-not (Test-Path -LiteralPath $gh)) { throw 'GitHub CLI (gh) not found' }
$ver = ([regex]::Match((Get-Content -LiteralPath (Join-Path $root 'src\version.h') -Raw), '#define MXBUI_VERSION "([^"]+)"')).Groups[1].Value
if (-not $ver) { throw 'version not found in src\version.h' }
$owner = $Repo.Split('/')[0]; $name = $Repo.Split('/')[1]
$base = "https://github.com/$Repo/releases/latest/download/"
# the channel descriptions decide what may be published: a preview never becomes the website's download
function Get-DescVersion([string]$n) { $f = Join-Path $Downloads $n; if (Test-Path -LiteralPath $f) { [string](Get-Content -LiteralPath $f -Raw | ConvertFrom-Json).version } else { '' } }
$stableVer = Get-DescVersion 'update.json'; $previewVer = Get-DescVersion 'update-preview.json'
if ($Preview) {
    if ($previewVer -ne $ver) { throw "update-preview.json is $previewVer, src\version.h $ver - build the preview first (package\Build-Package.ps1 -Channel preview)" }
    $NoRelease = $true; $UpdatesOnly = $true
} elseif (-not $NoRelease -and -not $UpdatesOnly -and $stableVer -ne $ver) {
    throw "Stable (update.json) is $stableVer, src\version.h $ver - publish it as a preview (-Preview) or promote it first (tools\Promote-Stable.ps1)"
}

# ---- 1 + 2: the site as one commit on gh-pages
if (-not $UpdatesOnly) {
$stage = Join-Path ([IO.Path]::GetTempPath()) ('mxbui-site-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $stage | Out-Null
try {
    & python (Join-Path $root 'tools\docs2html.py') --out $stage --download-base $base --stable=$(if ($stableVer) { $stableVer } else { $ver }) --preview=$previewVer | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'docs2html failed' }
    if ($Editor -and (Test-Path -LiteralPath $Editor)) { Copy-Item -LiteralPath $Editor -Destination (Join-Path $stage 'editor') -Recurse -Force } else { Write-Warning "editor not found: $Editor" }
    Push-Location $stage
    $eap = $ErrorActionPreference; $ErrorActionPreference = 'Continue'   # (git writes hints to stderr; only its exit code counts)
    try {
        git init -q -b gh-pages
        git config core.autocrlf false   # (files as they are; no line-ending warnings - PowerShell 5.1 treats them as errors)
        git config core.safecrlf false
        git add -A
        git commit -q -m "Website of MXB-UI $ver"
        if ($LASTEXITCODE -ne 0) { throw 'site commit failed' }
        git push -q --force "https://github.com/$Repo.git" gh-pages 2>&1 | Out-Null
        if ($LASTEXITCODE -ne 0) { throw 'site push failed' }
    } finally { $ErrorActionPreference = $eap; Pop-Location }
    "site: https://$owner.github.io/$name/"
} finally { Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue }
}
if ($NoRelease -and -not $UpdatesOnly) { return }

if (-not $UpdatesOnly) {

# ---- 3: the release with the downloads
$latest = Join-Path $Downloads 'mxb-htmlui-latest.zip'; $sdk = Join-Path $Downloads 'mxb-ui-sdk.zip'
foreach ($f in $latest, $sdk) { if (-not (Test-Path -LiteralPath $f)) { throw "missing download: $f (run package\Build-Package.ps1 first)" } }
$rel = Join-Path ([IO.Path]::GetTempPath()) ('mxbui-rel-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $rel | Out-Null
try {
    Copy-Item -LiteralPath $latest, $sdk -Destination $rel
    # the installer (package\Build-Installer.ps1) goes with a Stable release next to the ZIP: ZIP = the plugins folder, EXE = the wizard
    $setup = Join-Path $Downloads 'MXB-UI-Setup.exe'; $files = @('mxb-htmlui-latest.zip', 'mxb-ui-sdk.zip')
    if (Test-Path -LiteralPath $setup) { Copy-Item -LiteralPath $setup -Destination $rel; $files += 'MXB-UI-Setup.exe' } else { 'no MXB-UI-Setup.exe in the download folder - the release has the ZIP only (package\Build-Installer.ps1)' }
    $sums = foreach ($f in $files) { '{0}  {1}' -f (Get-FileHash -LiteralPath (Join-Path $rel $f) -Algorithm SHA256).Hash.ToLower(), $f }
    $sums | Set-Content -LiteralPath (Join-Path $rel 'SHA256SUMS.txt') -Encoding ASCII
    $assets = @($files + 'SHA256SUMS.txt' | ForEach-Object { Join-Path $rel $_ })
    $tag = "v$ver"
    $notes = "MXB-UI $ver. Install: close MX Bikes, unpack mxb-htmlui-latest.zip and copy the **plugins** folder into your MX Bikes folder (next to mxbikes.exe); updates then come through the game.`n`nWhat's new: https://$owner.github.io/$name/changelog.html"
    $notesFile = Join-Path $Root 'documentation\RELEASE-NOTES.md'   # the release text of a Stable release (written for it; {VERSION} is replaced)
    if (Test-Path -LiteralPath $notesFile) { $notes = ([IO.File]::ReadAllText($notesFile, [Text.Encoding]::UTF8)).Replace('{VERSION}', $ver) }
    # the release text names the reported problems it fixes ("Fixed issues: #12, #15" / "none"): the workflow fixed-issues.yml comments and closes them
    & (Join-Path $root 'tools\Check-FixedIssues.ps1') -Text $notes -Verify -Repo $Repo | Out-Null
    $tags = @(& $gh release list --repo $Repo --limit 200 --json tagName --jq '.[].tagName')
    if ($tags -contains $tag) { & $gh release upload $tag --repo $Repo --clobber @assets }
    else {
        # (the text from a file: Windows PowerShell passes double quotes inside an argument wrongly - "Syncing..." split the notes into arguments)
        $nf = Join-Path $env:TEMP ('mxbui-notes-' + [guid]::NewGuid().ToString('N') + '.md'); [IO.File]::WriteAllText($nf, $notes, (New-Object Text.UTF8Encoding $false))
        try { & $gh release create $tag --repo $Repo --title "MXB-UI $ver" --notes-file $nf --latest @assets } finally { Remove-Item -LiteralPath $nf -ErrorAction SilentlyContinue }
    }
    if ($LASTEXITCODE -ne 0) { throw 'release failed' }
    "release ${tag}: https://github.com/$Repo/releases/tag/$tag"
} finally { Remove-Item -LiteralPath $rel -Recurse -Force -ErrorAction SilentlyContinue }
}

# ---- 4: the update channel (the ZIPs first, so no description points at a missing file; ZIPs no channel names are removed)
$zips = @(); $descs = @()
foreach ($n in 'update.json', 'update-preview.json', 'tracktalk-update.json', 'tracktalk-update-preview.json', 'fixes-update.json', 'fixes-update-preview.json') {
    $j = Join-Path $Downloads $n
    if (($n -like 'tracktalk-*' -or $n -like 'fixes-*') -and -not (Test-Path -LiteralPath $j)) { continue }   # (the plugins' own channels: once built)
    foreach ($f in $j, "$j.sig") { if (-not (Test-Path -LiteralPath $f)) { throw "missing $f (package\Build-Package.ps1)" } }
    if (-not $Preview -or $n -like '*update-preview.json') { $descs += $j, "$j.sig" }   # (a preview leaves Stable's description as it is)
    $file = [string](Get-Content -LiteralPath $j -Raw | ConvertFrom-Json).file
    if ($file -notmatch '^[A-Za-z0-9._-]+$') { throw "unexpected file name in $n" }
    $z = Join-Path $Downloads $file
    if (-not (Test-Path -LiteralPath $z)) { throw "missing $z" }
    if ($zips -notcontains $z) { $zips += $z }
}
$keep = @($zips | ForEach-Object { Split-Path $_ -Leaf })
foreach ($r in @($Repo) + $AlsoUpdates) {
    $tags = @(& $gh release list --repo $r --limit 200 --json tagName --jq '.[].tagName')
    if ($tags -notcontains 'updates') {
        & $gh release create updates --repo $r --prerelease --title 'Update channel (used by the game)' --notes "The files MXB-UI checks for updates: update.json (Stable), update-preview.json (Preview), each signed (.sig), and the update packages they name. Players don't need to download anything here - the game updates itself. Downloads: https://github.com/$Repo/releases/latest" @zips
    } else { & $gh release upload updates --repo $r --clobber @zips }
    if ($LASTEXITCODE -ne 0) { throw "upload of the update packages failed ($r)" }
    & $gh release upload updates --repo $r --clobber @descs
    if ($LASTEXITCODE -ne 0) { throw "upload of the update descriptions failed ($r)" }
    foreach ($a in @(& $gh release view updates --repo $r --json assets --jq '.assets[].name')) {
        if (($a -like 'mxb-ui-update-*.zip' -or $a -like 'tracktalk-update-*.zip' -or $a -like 'fixes-update-*.zip') -and $keep -notcontains $a) { & $gh release delete-asset updates $a --repo $r --yes | Out-Null }
    }
    "update channel ($(if ($Preview) { 'Preview only' } else { 'Stable + Preview' })): Stable $stableVer, Preview $previewVer - https://github.com/$r/releases/download/updates/ ($($keep -join ', '))"
}

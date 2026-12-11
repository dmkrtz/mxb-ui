# Installs the built plugin (dist\plugins, from build.ps1) into the local MX Bikes installations - for development.
# (Players use the download package: package\Install-HtmlUi.ps1.)
#   .\Deploy.ps1              install/update: plugins\mxb_htmlui.dlo + plugins\mxb_htmlui_data\ (an existing htmlui.ini is
#                             kept, also taken over from the old folder name plugins\htmlui\), then the game's own
#                             graphics/fonts are converted for the HTML pages (tools\Convert-MxbUiAssets.ps1)
#   .\Deploy.ps1 -Check       only report whether every installation has the current build
#   .\Deploy.ps1 -Uninstall   remove plugin and folder (changed files are backed up to backup-<time>-<game>\ first)
# Games: deploy.json {"gameDirs": [...]} next to this script, else the standalone (C:\Program Files\MX Bikes) and the
# Steam installation (registry, Steam app 655500). MX Bikes must be closed.
param([switch]$Check, [switch]$Uninstall, [string[]]$Only = @())   # -Only <folder>: only these installations (e.g. the standalone while the Steam version is in use)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$src = Join-Path $root 'dist\plugins'

$cfgFile = Join-Path $root 'deploy.json'
$games = @(if (Test-Path -LiteralPath $cfgFile) { (Get-Content -LiteralPath $cfgFile -Raw | ConvertFrom-Json).gameDirs })
if (-not $games) {
    $games = @('C:\Program Files\MX Bikes')
    $st = Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 655500' -ErrorAction SilentlyContinue
    if ($st -and $st.InstallLocation) { $games += [string]$st.InstallLocation }
}
if ($Only) { $games = $Only }
$games = @($games | Where-Object { $_ -and (Test-Path -LiteralPath (Join-Path $_ 'mxbikes.exe')) })
if ($games.Count -eq 0) { throw 'No MX Bikes installation found (set "gameDirs" in deploy.json)' }

if ($Check) {
    $same = { param($a, $b) (Test-Path -LiteralPath $a) -and (Test-Path -LiteralPath $b) -and ((Get-FileHash -LiteralPath $a).Hash -eq (Get-FileHash -LiteralPath $b).Hash) }
    foreach ($game in $games) {
        $ok = (& $same (Join-Path $src 'mxb_htmlui.dlo') (Join-Path $game 'plugins\mxb_htmlui.dlo')) -and
              (& $same (Join-Path $src 'mxb_htmlui_data\mxbui_core.dll') (Join-Path $game 'plugins\mxb_htmlui_data\mxbui_core.dll'))   # loader and core
        '{0,-8} {1}' -f $(if ($ok) { 'current' } else { 'OLD' }), $game
    }
    return
}

foreach ($game in $games) {
    $running = Get-Process -Name mxbikes -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($game, [StringComparison]::OrdinalIgnoreCase) }
    if ($running) { throw "MX Bikes is running ($game) - close it first" }
}

if ($Uninstall) {
    $ref = Join-Path $src 'mxb_htmlui_data'
    foreach ($game in $games) {
        $plug = Join-Path $game 'plugins'
        foreach ($assets in @((Join-Path $plug 'mxb_htmlui_data'), (Join-Path $plug 'htmlui'))) {   # current and old folder name
            if (-not (Test-Path -LiteralPath (Join-Path $assets 'WebView2Loader.dll'))) { continue }   # only our folder
            $changed = @(Get-ChildItem -LiteralPath $assets -Recurse -File | Where-Object {
                $r = Join-Path $ref $_.FullName.Substring($assets.Length).TrimStart('\')
                -not (Test-Path -LiteralPath $r) -or ((Get-FileHash -LiteralPath $_.FullName).Hash -ne (Get-FileHash -LiteralPath $r).Hash) })
            if ($changed.Count -gt 0) {
                $bak = Join-Path $root ('backup-' + (Get-Date -Format 'yyyyMMdd-HHmmss') + '-' + (Split-Path $game -Leaf).Replace(' ', ''))
                Copy-Item -LiteralPath $assets -Destination $bak -Recurse -Force
                "  changed files backed up: $bak"
            }
            Remove-Item -LiteralPath $assets -Recurse -Force
        }
        Remove-Item -LiteralPath (Join-Path $plug 'mxb_htmlui.dlo') -Force -ErrorAction SilentlyContinue
        Remove-Item -LiteralPath (Join-Path $plug 'mxb_proxvoice.dlo') -Force -ErrorAction SilentlyContinue
        Remove-Item -LiteralPath (Join-Path $plug 'proxvoice_data') -Recurse -Force -ErrorAction SilentlyContinue   # (test builds before the rename to TrackTalk)
        Remove-Item -LiteralPath (Join-Path $plug 'mxb_tracktalk.dlo') -Force -ErrorAction SilentlyContinue
        Remove-Item -LiteralPath (Join-Path $plug 'mxb_tracktalk_data') -Recurse -Force -ErrorAction SilentlyContinue
        "Removed from $game"
    }
    return
}

if (-not (Test-Path -LiteralPath (Join-Path $src 'mxb_htmlui.dlo'))) { throw 'Plugin not built: run build.ps1 first' }
$sig = Get-AuthenticodeSignature -LiteralPath (Join-Path $src 'mxb_htmlui_data\WebView2Loader.dll')
if ($sig.Status -ne 'Valid' -or $sig.SignerCertificate.Subject -notlike 'CN=Microsoft Corporation*') { throw 'WebView2Loader.dll is not validly signed by Microsoft' }
foreach ($game in $games) {
    $plug = Join-Path $game 'plugins'
    $assets = Join-Path $plug 'mxb_htmlui_data'
    New-Item -ItemType Directory -Force -Path $assets | Out-Null
    # old folder name "htmlui": take over its htmlui.ini (the old folder stays, it is no longer used)
    $oldIni = Join-Path $plug 'htmlui\htmlui.ini'
    if ((Test-Path -LiteralPath $oldIni) -and -not (Test-Path -LiteralPath (Join-Path $assets 'htmlui.ini'))) { Copy-Item -LiteralPath $oldIni -Destination $assets }
    $hadIni = Test-Path -LiteralPath (Join-Path $assets 'htmlui.ini')
    Get-ChildItem -LiteralPath (Join-Path $src 'mxb_htmlui_data') | Where-Object { -not ($hadIni -and $_.Name -eq 'htmlui.ini') } |
        ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination $assets -Recurse -Force }
    Copy-Item -LiteralPath (Join-Path $src 'mxb_htmlui.dlo') -Destination $plug -Force
    # MXB TrackTalk (a plugin of its own): plugins\mxb_tracktalk.dlo + plugins\mxb_tracktalk_data\
    if (Test-Path -LiteralPath (Join-Path $src 'mxb_tracktalk.dlo')) {
        Remove-Item -LiteralPath (Join-Path $plug 'mxb_proxvoice.dlo') -Force -ErrorAction SilentlyContinue   # (test builds before the rename: never two voice plugins)
        Remove-Item -LiteralPath (Join-Path $plug 'proxvoice_data') -Recurse -Force -ErrorAction SilentlyContinue
        # the loader only when it changed (it is in use while the game runs); the core in mxb_tracktalk_data is taken over by the running game
        $ttl = Join-Path $plug 'mxb_tracktalk.dlo'
        if (-not (Test-Path -LiteralPath $ttl) -or (Get-FileHash -LiteralPath $ttl).Hash -ne (Get-FileHash -LiteralPath (Join-Path $src 'mxb_tracktalk.dlo')).Hash) {
            Copy-Item -LiteralPath (Join-Path $src 'mxb_tracktalk.dlo') -Destination $plug -Force
        }
        Copy-Item -LiteralPath (Join-Path $src 'mxb_tracktalk_data') -Destination $plug -Recurse -Force
    }
    # MXB Runtime Fixes (a plugin of its own, not hot-swappable): only when it changed - the game must be closed for it
    $fxs = Join-Path $src 'mxb_fixes.dlo'
    if (Test-Path -LiteralPath $fxs) {
        $fxd = Join-Path $plug 'mxb_fixes.dlo'
        if (-not (Test-Path -LiteralPath $fxd) -or (Get-FileHash -LiteralPath $fxd).Hash -ne (Get-FileHash -LiteralPath $fxs).Hash) {
            try { Copy-Item -LiteralPath $fxs -Destination $plug -Force -ErrorAction Stop } catch { "  mxb_fixes.dlo in use (the game runs) - not replaced" }
        }
    }
    & (Join-Path $root 'tools\Convert-MxbUiAssets.ps1') -Game $game -Out (Join-Path $assets 'web\img') | Out-Null
    # vector versions of the game fonts (sharp at every size): traced from the atlases, cached by atlas hash
    $py = Join-Path $root 'tools\.venv-fonts\Scripts\python.exe'
    if (Test-Path -LiteralPath $py) {
        $cache = Join-Path $root 'tools\.font-cache'; New-Item -ItemType Directory -Force -Path $cache | Out-Null
        foreach ($j in Get-ChildItem -LiteralPath (Join-Path $assets 'web\img\fonts') -Filter *.json) {
            $png = [IO.Path]::ChangeExtension($j.FullName, '.png')
            $h = (Get-FileHash -LiteralPath $png -Algorithm SHA256).Hash.Substring(0, 16) + (Get-FileHash -LiteralPath $j.FullName -Algorithm SHA256).Hash.Substring(0, 8)
            $c = Join-Path $cache "$($j.BaseName)-$h.otf"
            if (-not (Test-Path -LiteralPath $c)) { & $py -I (Join-Path $root 'tools\fnt2otf.py') $j.FullName $c | Out-Null; if ($LASTEXITCODE) { "  font $($j.BaseName): conversion failed"; continue } }
            Copy-Item -LiteralPath $c -Destination ([IO.Path]::ChangeExtension($j.FullName, '.otf')) -Force
        }
    } else { "  (no tools\.venv-fonts: game fonts stay bitmap only)" }
    "Installed into $game"
}

<#
.SYNOPSIS
  Writes the signed update description for an MXB-UI update package: update.json + update.json.sig next to the ZIP.
.DESCRIPTION
  update.json: version, file name of the ZIP (relative to update.json), SHA-256 of the ZIP and of mxbui_core.dll in it,
  size, minimum loader version, notes.
  update.json.sig: ECDSA P-256 / SHA-256 signature over the exact bytes of update.json (64 bytes r|s, base64).
  The private key lies DPAPI-protected (this Windows user) in <secrets>\mxbui-update-signing.key (local setting "secrets");
  the plugin carries only the public key (src\update_pubkey.h) and installs nothing whose signature does not match.
  The same two files work as GitHub release assets later (update_url= in htmlui.ini).
.EXAMPLE
  .\tools\Sign-Update.ps1 -Zip <siteRoot>\download\mxb-ui-update-0.9.1.zip -Version 0.9.1 -Notes 'Faster start'
#>
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Zip, [Parameter(Mandatory)][string]$Version, [string]$Notes = '', [int]$MinLoader = 1, [ValidateSet('update', 'update-preview', 'tracktalk-update', 'tracktalk-update-preview', 'fixes-update', 'fixes-update-preview')][string]$Name = 'update',
      [string]$Key = '', [string]$CoreEntry = 'mxbui_core.dll', [switch]$Restart)   # -Restart: this version needs the game restarted ("restart":true - MXB-UI says so before installing)   # (MXB TrackTalk's own package: -CoreEntry mxb_tracktalk_data/tracktalk_core.dll)
Set-StrictMode -Version Latest
if (-not $Key) { . (Join-Path $PSScriptRoot 'LocalSettings.ps1'); $sec = Get-LocalSetting secrets; if (-not $sec) { throw 'set the local setting secrets or pass -Key' }; $Key = Join-Path $sec 'mxbui-update-signing.key' }
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Security
if ($Version -notmatch '^\d+\.\d+\.\d+$') { throw "Version must be x.y.z: $Version" }
$zipItem = Get-Item -LiteralPath $Zip
$sha = (Get-FileHash -LiteralPath $zipItem.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
# hash of the core inside the ZIP: the loader checks the extracted file against it before every load
Add-Type -AssemblyName System.IO.Compression.FileSystem
$z = [IO.Compression.ZipFile]::OpenRead($zipItem.FullName)
try {
    $e = $z.Entries | Where-Object { ($_.FullName -replace '\\', '/') -eq $CoreEntry } | Select-Object -First 1
    if (-not $e) { throw "$CoreEntry missing in the ZIP" }
    $st = $e.Open(); $hs = [Security.Cryptography.SHA256]::Create()
    try { $coreSha = (($hs.ComputeHash($st) | ForEach-Object { $_.ToString('x2') }) -join '') } finally { $st.Dispose(); $hs.Dispose() }
} finally { $z.Dispose() }
function J([string]$s) { '"' + ($s -replace '\\', '\\' -replace '"', '\"' -replace "`r?`n", '\n') + '"' }
$json = '{"version":' + (J $Version) + ',"file":' + (J $zipItem.Name) + ',"sha256":' + (J $sha) + ',"core_sha256":' + (J $coreSha) + ',"size":' + $zipItem.Length +
        ',"min_loader":' + $MinLoader + ',"date":' + (J (Get-Date -Format 'yyyy-MM-dd')) + ',"notes":' + (J $Notes) + $(if ($Restart) { ',"restart":true' } else { '' }) + '}'
$bytes = (New-Object Text.UTF8Encoding $false).GetBytes($json)

$blob = [Security.Cryptography.ProtectedData]::Unprotect([IO.File]::ReadAllBytes($Key), $null, [Security.Cryptography.DataProtectionScope]::CurrentUser)
try {
    $k = [Security.Cryptography.CngKey]::Import($blob, [Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob)
    $ec = New-Object Security.Cryptography.ECDsaCng $k
    $ec.HashAlgorithm = [Security.Cryptography.CngAlgorithm]::Sha256
    $sig = $ec.SignData($bytes)   # P1363: r|s, 64 bytes - what BCryptVerifySignature expects
    if (-not $ec.VerifyData($bytes, $sig)) { throw 'Signature check failed' }
} finally { [Array]::Clear($blob, 0, $blob.Length) }

$dir = $zipItem.DirectoryName
[IO.File]::WriteAllBytes((Join-Path $dir "$Name.json"), $bytes)
[IO.File]::WriteAllText((Join-Path $dir "$Name.json.sig"), [Convert]::ToBase64String($sig), (New-Object Text.UTF8Encoding $false))
"$Name.json: $json"
"Signed ($($sig.Length) bytes) -> $(Join-Path $dir "$Name.json.sig")"

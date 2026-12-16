<#
.SYNOPSIS
  For plugin authors: key pair, update.json and update.json.sig for a plugin that updates through MXB-UI (MXBUI_UPDATE_INFO).
.DESCRIPTION
  -NewKey <file>   creates your ECDSA P-256 key pair: the private key goes to <file> (keep it secret, never into a repository),
                   the 128 hex digits for "key" in MXBUI_UPDATE_INFO are printed.
  -Zip <zip> -Version x.y.z -Key <file> [-Notes '...'] [-Restart] [-Name myplugin-update]
                   writes <Name>.json (version, file, sha256, size, date, notes) and <Name>.json.sig next to the ZIP
                   (sig = base64 of the 64-byte r|s ECDSA P-256 / SHA-256 signature over the exact bytes of the json).
  Upload the ZIP, the .json and the .json.sig to the same place (e.g. a GitHub release); "stable" in MXBUI_UPDATE_INFO is the
  address of the .json. The ZIP holds the entries named in "files" at its top level. See MXBIKES-HTMLUI-PLUGINS.md, "Updates".
.EXAMPLE
  .\Sign-PluginUpdate.ps1 -NewKey .\myplugin-signing.key
  .\Sign-PluginUpdate.ps1 -Zip .\myplugin-1.2.1.zip -Version 1.2.1 -Key .\myplugin-signing.key -Notes "Fixed the crash`nNew option" -Name myplugin-update
#>
[CmdletBinding(DefaultParameterSetName = 'sign')]
param([Parameter(ParameterSetName = 'new', Mandatory)][string]$NewKey,
      [Parameter(ParameterSetName = 'sign', Mandatory)][string]$Zip, [Parameter(ParameterSetName = 'sign', Mandatory)][string]$Version,
      [Parameter(ParameterSetName = 'sign', Mandatory)][string]$Key, [Parameter(ParameterSetName = 'sign')][string]$Notes = '',
      [Parameter(ParameterSetName = 'sign')][string]$Name = 'update', [Parameter(ParameterSetName = 'sign')][switch]$Restart)
Set-StrictMode -Version Latest; $ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Security
if ($PSCmdlet.ParameterSetName -eq 'new') {
    if (Test-Path -LiteralPath $NewKey) { throw "$NewKey exists - not overwritten" }
    $p = New-Object Security.Cryptography.CngKeyCreationParameters; $p.ExportPolicy = [Security.Cryptography.CngExportPolicies]::AllowPlaintextExport
    $k = [Security.Cryptography.CngKey]::Create([Security.Cryptography.CngAlgorithm]::ECDsaP256, [NullString]::Value, $p)   # (no name: a key that is not stored in Windows)
    [IO.File]::WriteAllBytes($NewKey, $k.Export([Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob))
    $pub = $k.Export([Security.Cryptography.CngKeyBlobFormat]::EccPublicBlob)   # "ECS1", 32, x(32), y(32)
    Write-Host "private key: $NewKey (keep it secret)"; Write-Host 'key for MXBUI_UPDATE_INFO:'; ($pub[8..71] | ForEach-Object { $_.ToString('x2') }) -join ''
    return
}
if ($Version -notmatch '^\d+\.\d+\.\d+$') { throw "Version must be x.y.z: $Version" }
$z = Get-Item -LiteralPath $Zip
$sha = (Get-FileHash -LiteralPath $z.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
function J([string]$s) { '"' + ($s -replace '\\', '\\' -replace '"', '\"' -replace "`r?`n", '\n') + '"' }
$json = '{"version":' + (J $Version) + ',"file":' + (J $z.Name) + ',"sha256":' + (J $sha) + ',"size":' + $z.Length + ',"date":' + (J (Get-Date -Format 'yyyy-MM-dd')) +
        ',"notes":' + (J $Notes) + $(if ($Restart) { ',"restart":true' } else { '' }) + '}'
$bytes = (New-Object Text.UTF8Encoding $false).GetBytes($json)
$k = [Security.Cryptography.CngKey]::Import([IO.File]::ReadAllBytes($Key), [Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob)
$e = New-Object Security.Cryptography.ECDsaCng($k); $e.HashAlgorithm = [Security.Cryptography.CngAlgorithm]::Sha256
$sig = [Convert]::ToBase64String($e.SignData($bytes))
$out = Join-Path $z.DirectoryName $Name
[IO.File]::WriteAllBytes("$out.json", $bytes); [IO.File]::WriteAllText("$out.json.sig", $sig)
Write-Host "written: $out.json, $out.json.sig (ZIP: $($z.Name), sha256 $sha)"

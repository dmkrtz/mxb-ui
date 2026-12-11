# Machine-specific paths for the build and publish scripts. Read from local.settings.json in the repository root (not in
# git - see local.settings.example.json); an environment variable MXBUI_<NAME> (upper case) wins over the file.
function Get-LocalSetting([Parameter(Mandatory)][string]$Name, [string]$Default = '') {
    $env = [Environment]::GetEnvironmentVariable('MXBUI_' + $Name.ToUpperInvariant())
    if ($env) { return $env }
    $file = Join-Path (Split-Path $PSScriptRoot -Parent) 'local.settings.json'
    if (Test-Path -LiteralPath $file) {
        $j = Get-Content -LiteralPath $file -Raw | ConvertFrom-Json
        $p = $j.PSObject.Properties[$Name]
        if ($p -and $p.Value) { return [string]$p.Value }
    }
    return $Default
}
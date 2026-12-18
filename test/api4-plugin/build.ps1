# Builds mxbui_api4test.dlo (test plugin for the plugin window / input capture / settings key, plugin API 4) next to its source.
# -OldHeader <mxbui_plugin_api.h of API 3>: builds against that header (git show <commit>:src/mxbui_plugin_api.h) - an API 3 caller on this MXB-UI.
# gcc: the parameter, else the local setting gxx's folder, else PATH.
param([string]$Gcc = '', [string]$Deploy = '', [string]$OldHeader = '')
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\..\tools\LocalSettings.ps1')
if (-not $Gcc) { $g = Get-LocalSetting gxx; if ($g) { $Gcc = Join-Path (Split-Path $g) 'gcc.exe' } }
if (-not $Gcc) { $c = Get-Command gcc -ErrorAction SilentlyContinue | Select-Object -First 1; if ($c) { $Gcc = $c.Source } else { throw 'gcc not found' } }
$root = Resolve-Path (Join-Path $PSScriptRoot '..\..')
$inc = Join-Path $root 'src'
if ($OldHeader) { $inc = Join-Path $env:TEMP 'mxbui_api3_header'; New-Item -ItemType Directory -Force $inc | Out-Null; Copy-Item -LiteralPath $OldHeader -Destination (Join-Path $inc 'mxbui_plugin_api.h') -Force }
$out = Join-Path $PSScriptRoot 'mxbui_api4test.dlo'
& $Gcc -std=c11 -O2 -Wall -shared '-Wl,--no-insert-timestamp' "-ffile-prefix-map=$root=." -I $inc -o $out (Join-Path $PSScriptRoot 'mxbui_api4test.c') -static-libgcc -lshell32
if ($LASTEXITCODE -ne 0) { throw "Compiler error ($LASTEXITCODE)" }
"built: $out"
if ($Deploy) { Copy-Item -LiteralPath $out -Destination (Join-Path $Deploy 'plugins\mxbui_api4test.dlo') -Force; "copied into $Deploy\plugins" }

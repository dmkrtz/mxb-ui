# Builds mxbui_api6test.dlo (test plugin for the slots, plugin API 6) next to its source.
# gcc: the parameter, else the local setting gxx's folder, else PATH.
param([string]$Gcc = "", [string]$Deploy = "")
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\..\tools\LocalSettings.ps1')
if (-not $Gcc) { $g = Get-LocalSetting gxx; if ($g) { $Gcc = Join-Path (Split-Path $g) 'gcc.exe' } }
if (-not $Gcc) { $c = Get-Command gcc -ErrorAction SilentlyContinue | Select-Object -First 1; if ($c) { $Gcc = $c.Source } else { throw 'gcc not found' } }
$root = Resolve-Path (Join-Path $PSScriptRoot '..\..')
$inc = Join-Path $root 'src'
$out = Join-Path $PSScriptRoot 'mxbui_api6test.dlo'
& $Gcc -std=c11 -O2 -Wall -shared '-Wl,--no-insert-timestamp' "-ffile-prefix-map=$root=." -I $inc -o $out (Join-Path $PSScriptRoot 'mxbui_api6test.c') -static-libgcc -lshell32
if ($LASTEXITCODE -ne 0) { throw "Compiler error ($LASTEXITCODE)" }
"built: $out"
if ($Deploy) { Copy-Item -LiteralPath $out -Destination (Join-Path $Deploy 'plugins\mxbui_api6test.dlo') -Force; "copied into $Deploy\plugins" }

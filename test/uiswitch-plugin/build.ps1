# Builds mxbui_uitest.dlo (test plugin for the interface switch, plugin API 3) next to its source. gcc: the parameter, else MXBUI_GXX's folder, else PATH.
param([string]$Gcc = '', [string]$Deploy = '')
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\..\tools\LocalSettings.ps1')
if (-not $Gcc) { $g = Get-LocalSetting gxx; if ($g) { $Gcc = Join-Path (Split-Path $g) 'gcc.exe' } }
if (-not $Gcc) { $c = Get-Command gcc -ErrorAction SilentlyContinue | Select-Object -First 1; if ($c) { $Gcc = $c.Source } else { throw 'gcc not found' } }
$root = Resolve-Path (Join-Path $PSScriptRoot '..\..')
$out = Join-Path $PSScriptRoot 'mxbui_uitest.dlo'
& $Gcc -std=c11 -O2 -Wall -shared '-Wl,--no-insert-timestamp' "-ffile-prefix-map=$root=." -I (Join-Path $root 'src') -o $out (Join-Path $PSScriptRoot 'mxbui_uitest.c') -static-libgcc -lshell32
if ($LASTEXITCODE -ne 0) { throw "Compiler error ($LASTEXITCODE)" }
"built: $out"
if ($Deploy) { Copy-Item -LiteralPath $out -Destination (Join-Path $Deploy 'plugins\mxbui_uitest.dlo') -Force; "copied into $Deploy\plugins" }

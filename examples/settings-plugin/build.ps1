# Builds mxbui_example.dlo (MX Bikes plugin) from mxbui_example.c next to it: the same command as the repository's build.ps1 (which also
# does it, into dist\sdk - that file is the one in the SDK download). gcc: the parameter, else MXBUI_GXX's folder, else gcc on PATH.
param([string]$Gcc = '')
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if (-not $Gcc -and $env:MXBUI_GXX) { $Gcc = Join-Path (Split-Path $env:MXBUI_GXX) 'gcc.exe' }
if (-not $Gcc) { $c = Get-Command gcc -ErrorAction SilentlyContinue | Select-Object -First 1; if ($c) { $Gcc = $c.Source } else { throw 'gcc not found: pass -Gcc, set MXBUI_GXX or put MinGW-w64 on PATH' } }
$root = Resolve-Path (Join-Path $PSScriptRoot '..\..')
$out = Join-Path $PSScriptRoot 'mxbui_example.dlo'
& $Gcc -std=c11 -O2 -Wall -shared '-Wl,--no-insert-timestamp' '-Wl,--disable-auto-image-base' "-ffile-prefix-map=$root=." -I (Join-Path $root 'src') -o $out (Join-Path $PSScriptRoot 'mxbui_example.c') -static-libgcc -lshell32
if ($LASTEXITCODE -ne 0) { throw "Compiler error ($LASTEXITCODE)" }
"built: $out"

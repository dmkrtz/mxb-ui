# Builds mxbui_example.dlo (MX Bikes plugin) with the MinGW-w64 compiler of this repository's tool folder.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$gcc = Join-Path $PSScriptRoot '..\..\..\mingw-winlibs\mingw64\bin\gcc.exe'
$out = Join-Path $PSScriptRoot 'mxbui_example.dlo'
& $gcc -std=c11 -O2 -Wall -shared -I (Join-Path $PSScriptRoot '..\..\src') -o $out (Join-Path $PSScriptRoot 'mxbui_example.c') -static-libgcc -lshell32
if ($LASTEXITCODE -ne 0) { throw "Compiler error ($LASTEXITCODE)" }
"built: $out"

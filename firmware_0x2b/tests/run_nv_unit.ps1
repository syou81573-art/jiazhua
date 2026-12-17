param([string]$LccRoot='D:\software\Matlab\sys\lcc64\lcc64')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$out=Join-Path $root 'build\nv_unit'
New-Item -ItemType Directory -Force -Path $out | Out-Null
$obj=Join-Path $out 'nv_test.obj'
& "$LccRoot\bin\lcc64.exe" -noregistrylookup "-I$LccRoot\include64" "-I$root\include" "-I$root\tests" -o $obj (Join-Path $root 'tests/test_nv_0x2b.c')
if($LASTEXITCODE){throw 'NV compile failed'}
$exe=Join-Path $out 'nv_unit.exe'
& "$LccRoot\bin\lcclnk64.exe" "-L$LccRoot\lib64" -o $exe $obj
if($LASTEXITCODE){throw 'NV link failed'}
& $exe
if($LASTEXITCODE){throw 'NV tests failed'}

param([string]$LccRoot='D:\software\Matlab\sys\lcc64\lcc64')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$out=Join-Path $root 'build\motor_unit'
New-Item -ItemType Directory -Force -Path $out | Out-Null
$objs=@()
foreach($file in @('modules/motor/motor.c','drivers/motor/hemm_codec.c','drivers/motor/hemm_identity.c','tests/test_motor_0x2b.c','tests/motor_unit_support.c')) {
 $obj=Join-Path $out (($file -replace '[/\\]','_')+'.obj')
 & "$LccRoot\bin\lcc64.exe" -noregistrylookup "-I$LccRoot\include64" "-I$root\include" -o $obj (Join-Path $root $file)
 if($LASTEXITCODE){throw "Compile failed: $file"}
 $objs+=$obj
}
$exe=Join-Path $out 'motor_unit.exe'
& "$LccRoot\bin\lcclnk64.exe" "-L$LccRoot\lib64" -o $exe @objs
if($LASTEXITCODE){throw 'Link failed'}
& $exe
if($LASTEXITCODE){throw 'Motor tests failed'}

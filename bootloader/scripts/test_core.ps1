param([string]$LccRoot='D:\software\Matlab\sys\lcc64\lcc64', [string]$Package='')
$ErrorActionPreference='Stop'
$bootRoot=Split-Path $PSScriptRoot -Parent
$buildDir=Join-Path $bootRoot 'build\host_tests'
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
$objects=@()
foreach($source in @('src\bl_core.c','tests\test_core.c')) {
    $object=Join-Path $buildDir (($source -replace '[/\\]','_')+'.obj')
    & "$LccRoot\bin\lcc64.exe" -noregistrylookup "-I$LccRoot\include64" "-I$bootRoot\include" -o $object (Join-Path $bootRoot $source)
    if($LASTEXITCODE){throw "Compile failed: $source"}
    $objects+=$object
}
$exe=Join-Path $buildDir 'boot_core_tests.exe'
& "$LccRoot\bin\lcclnk64.exe" "-L$LccRoot\lib64" -o $exe @objects
if($LASTEXITCODE){throw 'Link failed'}
if($Package){ & $exe $Package } else { & $exe }
if($LASTEXITCODE){throw 'Boot core tests failed'}

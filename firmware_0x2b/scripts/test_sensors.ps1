param([string]$LccRoot = 'D:\software\Matlab\sys\lcc64\lcc64')
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$testBuild = Join-Path $projectRoot 'build\sensor_tests'
New-Item -ItemType Directory -Force -Path $testBuild | Out-Null
$sources = @('drivers/ft_stream.c','modules/force/force.c','tests/fake_force_io.c','tests/test_sensor_0x2b.c')
$objects = @()
foreach ($src in $sources) {
 $obj = Join-Path $testBuild (($src -replace '[/\\]','_') + '.obj')
 & "$LccRoot\bin\lcc64.exe" -noregistrylookup "-I$LccRoot\include64" "-I$projectRoot\include" "-I$projectRoot\tests" "-I$projectRoot\bsp" "-I$projectRoot\drivers" -o $obj (Join-Path $projectRoot $src)
 if ($LASTEXITCODE) { throw "C compile failed: $src" }
 $objects += $obj
}
$exe = Join-Path $testBuild 'sensor_tests.exe'
& "$LccRoot\bin\lcclnk64.exe" "-L$LccRoot\lib64" -o $exe @objects
if ($LASTEXITCODE) { throw 'Native link failed' }
& $exe
if ($LASTEXITCODE) { throw 'Sensor tests failed' }
$tactileObj = Join-Path $testBuild 'test_tactile_scan.obj'
& "$LccRoot\bin\lcc64.exe" -noregistrylookup "-I$LccRoot\include64" "-I$projectRoot\include" "-I$projectRoot\bsp" "-I$projectRoot\drivers" -o $tactileObj (Join-Path $projectRoot 'tests/test_tactile_scan.c')
if ($LASTEXITCODE) { throw 'Tactile scan compile failed' }
$tactileExe = Join-Path $testBuild 'tactile_scan_tests.exe'
& "$LccRoot\bin\lcclnk64.exe" "-L$LccRoot\lib64" -o $tactileExe $tactileObj
if ($LASTEXITCODE) { throw 'Tactile scan link failed' }
& $tactileExe
if ($LASTEXITCODE) { throw 'Tactile scan tests failed' }
$imuObjects = @()
foreach ($src in @('drivers/icm45686.c','vendor/icm45686/inv_imu_driver.c','vendor/icm45686/inv_imu_transport.c','tests/test_imu_startup.c')) {
 $obj = Join-Path $testBuild (($src -replace '[/\\]','_') + '.obj')
 & "$LccRoot\bin\lcc64.exe" -noregistrylookup -DGW_IMU_STARTUP_STANDALONE=1 "-I$LccRoot\include64" "-I$projectRoot\include" "-I$projectRoot\bsp" "-I$projectRoot\drivers" "-I$projectRoot\vendor\icm45686" -o $obj (Join-Path $projectRoot $src)
 if ($LASTEXITCODE) { throw "IMU compile failed: $src" }
 $imuObjects += $obj
}
$imuExe = Join-Path $testBuild 'imu_startup_tests.exe'
& "$LccRoot\bin\lcclnk64.exe" "-L$LccRoot\lib64" -o $imuExe @imuObjects
if ($LASTEXITCODE) { throw 'IMU startup link failed' }
& $imuExe
if ($LASTEXITCODE) { throw 'IMU startup tests failed' }

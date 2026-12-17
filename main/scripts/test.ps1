param(
 [string]$LccRoot = 'D:\software\Matlab\sys\lcc64\lcc64',
 [string]$Python = 'C:\Users\jiangwl\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$testBuild = Join-Path $projectRoot 'build\native_tests'
New-Item -ItemType Directory -Force -Path $testBuild | Out-Null
$sources = @('app/app_config.c','app/app_startup.c','app/app_runtime.c','app/app_health.c',
 'services/sensor_store.c','services/sensor_mailbox.c','services/sensor_report.c','services/motor_bridge.c',
 'protocol/gw_protocol.c','protocol/gw_heartbeat.c','tests/test_heartbeat.c','drivers/motor/hemm_codec.c','drivers/motor/hemm_identity.c','drivers/ft_stream.c','drivers/icm45686.c',
 'vendor/icm45686/inv_imu_driver.c','vendor/icm45686/inv_imu_transport.c',
 'tests/fake_port.c','tests/fake_force_io.c','tests/test_force.c','tests/test_protocol.c','tests/test_motor.c','tests/test_core.c','tests/test_startup.c','tests/test_health.c','tests/test_imu_startup.c','tests/test_main.c')
$objects = @()
foreach ($src in $sources) {
 $obj = Join-Path $testBuild (($src -replace '[/\\]','_') + '.obj')
 & "$LccRoot\bin\lcc64.exe" -noregistrylookup "-I$LccRoot\include64" "-I$projectRoot\include" "-I$projectRoot\tests" "-I$projectRoot\bsp" "-I$projectRoot\drivers" "-I$projectRoot\vendor\icm45686" -o $obj (Join-Path $projectRoot $src)
 if ($LASTEXITCODE) { throw "C compile failed: $src" }
 $objects += $obj
}
$exe = Join-Path $testBuild 'gateway_tests.exe'
& "$LccRoot\bin\lcclnk64.exe" "-L$LccRoot\lib64" -o $exe @objects
if ($LASTEXITCODE) { throw 'Native link failed' }
& $exe
if ($LASTEXITCODE) { throw 'Native tests failed' }
$env:PYTHONIOENCODING = 'utf-8'
& $Python -m unittest discover -s (Join-Path $projectRoot 'tests') -p 'test_*.py' -v
if ($LASTEXITCODE) { throw 'Python tests failed' }
& $Python -X utf8 (Join-Path $projectRoot 'tests\test_can_recovery_extract.py') --lcc-root $LccRoot
if ($LASTEXITCODE) { throw 'CAN recovery tests failed' }
& $Python -X utf8 (Join-Path $projectRoot 'tests\test_spi_dma_extract.py') --lcc-root $LccRoot
if ($LASTEXITCODE) { throw 'SPI DMA tests failed' }
& $Python -X utf8 (Join-Path $projectRoot 'tests\test_uart_dma_extract.py') --lcc-root $LccRoot
if ($LASTEXITCODE) { throw 'UART DMA tests failed' }
& $Python -X utf8 (Join-Path $projectRoot 'tests\test_uart_bridge_extract.py') --lcc-root $LccRoot
if ($LASTEXITCODE) { throw 'UART parser bridge tests failed' }
& $Python (Join-Path $projectRoot 'tools\bandwidth_budget.py')
if ($LASTEXITCODE) { throw 'Bandwidth check failed' }

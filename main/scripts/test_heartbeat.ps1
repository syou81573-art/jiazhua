param(
 [string]$LccRoot = 'D:\software\Matlab\sys\lcc64\lcc64'
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$testBuild = Join-Path $projectRoot 'build\heartbeat_tests'
New-Item -ItemType Directory -Force -Path $testBuild | Out-Null
$sources = @('app/app_config.c','app/app_startup.c','app/app_runtime.c','app/app_health.c',
 'services/sensor_store.c','services/sensor_mailbox.c','services/sensor_report.c','services/motor_bridge.c',
 'protocol/gw_protocol.c','protocol/gw_heartbeat.c','drivers/motor/hemm_codec.c','drivers/motor/hemm_identity.c',
 'tests/fake_port.c','tests/test_heartbeat.c','tests/test_heartbeat_runtime.c')
$objects = @()
foreach ($src in $sources) {
 $obj = Join-Path $testBuild (($src -replace '[/\\]','_') + '.obj')
 & "$LccRoot\bin\lcc64.exe" -noregistrylookup "-I$LccRoot\include64" "-I$projectRoot\include" "-I$projectRoot\tests" "-I$projectRoot\bsp" '-DGW_HEARTBEAT_ONLY=1' -o $obj (Join-Path $projectRoot $src)
 if ($LASTEXITCODE) { throw "Heartbeat profile compile failed: $src" }
 $objects += $obj
}
$exe = Join-Path $testBuild 'heartbeat_tests.exe'
& "$LccRoot\bin\lcclnk64.exe" "-L$LccRoot\lib64" -o $exe @objects
if ($LASTEXITCODE) { throw 'Heartbeat profile link failed' }
& $exe
if ($LASTEXITCODE) { throw 'Heartbeat profile tests failed' }

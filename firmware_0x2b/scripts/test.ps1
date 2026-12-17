param(
 [string]$LccRoot = 'D:\software\Matlab\sys\lcc64\lcc64',
 [string]$Python = 'C:\Users\jiangwl\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$env:PYTHONIOENCODING = 'utf-8'
$env:PYTHONUTF8 = '1'

# Every command below is an offline test. Hardware acceptance is tools/acceptance.py.
& (Join-Path $PSScriptRoot 'test_protocol_0x2b.ps1') -LccRoot $LccRoot
& (Join-Path $projectRoot 'tests\run_motor_unit.ps1') -LccRoot $LccRoot
& (Join-Path $PSScriptRoot 'test_sensors.ps1') -LccRoot $LccRoot
& (Join-Path $projectRoot 'tests\run_nv_unit.ps1') -LccRoot $LccRoot
foreach ($suite in @('test_host_2b.py','test_acceptance_0x2b.py')) {
 & $Python -X utf8 -c "import sys,unittest; tests=unittest.defaultTestLoader.discover(sys.argv[1],pattern=sys.argv[2]); result=unittest.TextTestRunner(stream=sys.stdout,verbosity=2).run(tests); sys.exit(not result.wasSuccessful())" (Join-Path $projectRoot 'tests') $suite
 if ($LASTEXITCODE) { throw "Python tests failed: $suite" }
}
Write-Host '0x2B offline protocol, motor, sensors, NV and host tests passed.'

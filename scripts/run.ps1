param(
    [ValidateSet('sensors', 'imu', 'force485', 'gateway')][string]$App = 'sensors',
    [string]$SdkRoot = 'D:\project\robot_feet\sdk_env_v1.12.1',
    [ValidateRange(0, 86400)][double]$Seconds = 0,
    [string]$OutDir = '',
    [ValidateRange(1, 25000)][int]$JtagKHz = 14000,
    [ValidateRange(1, 65535)][int]$TclPort = 6666,
    [switch]$Attach,
    [ValidateRange(2400, 1000000)][int]$Baud = 115200,
    [ValidateRange(1, 247)][int]$Station = 1,
    [ValidateSet('None', 'Odd', 'Even')][string]$Parity = 'None',
    [ValidateSet(1, 2)][int]$StopBits = 1,
    [string]$StopFile = ''
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
if (-not $Attach) { & (Join-Path $PSScriptRoot 'build.ps1') -App $App -SdkRoot $SdkRoot -Baud $Baud -Station $Station -Parity $Parity -StopBits $StopBits }
$viewer = switch ($App) { 'sensors' { 'monitor.py' } 'imu' { 'imu_monitor.py' } 'force485' { 'force485_monitor.py' } 'gateway' { 'force485_monitor.py' } }
$argsList = @('-u', (Join-Path $projectRoot "tools\$viewer"), '--sdk-root', $SdkRoot,
    '--seconds', $Seconds.ToString([Globalization.CultureInfo]::InvariantCulture),
    '--jtag-khz', $JtagKHz, '--tcl-port', $TclPort)
if ($OutDir) { $argsList += @('--out', $OutDir) }
if ($Attach) { $argsList += '--attach' }
if ($App -eq 'gateway') { $argsList += @('--app', 'gateway') }
if ($StopFile) {
    if ($App -eq 'imu') { throw 'StopFile is supported by sensors, force485 and gateway viewers' }
    $argsList += @('--stop-file', $StopFile)
}
& (Join-Path $SdkRoot 'tools\python3\python.exe') @argsList
if ($LASTEXITCODE) { throw 'J-Link viewer failed; inspect capture logs' }

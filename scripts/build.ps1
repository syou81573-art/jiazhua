param(
    [ValidateSet('sensors', 'imu', 'force485', 'gateway')][string]$App = 'sensors',
    [string]$SdkRoot = 'D:\project\robot_feet\sdk_env_v1.12.1',
    [ValidateRange(2400, 1000000)][int]$Baud = 115200,
    [ValidateRange(1, 247)][int]$Station = 1,
    [ValidateSet('None', 'Odd', 'Even')][string]$Parity = 'None',
    [ValidateSet(1, 2)][int]$StopBits = 1
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$env:HPM_SDK_BASE = Join-Path $SdkRoot 'hpm_sdk'
$env:GNURISCV_TOOLCHAIN_PATH = Join-Path $SdkRoot 'toolchains\rv32imac_zicsr_zifencei_multilib_b_ext-win'
$env:HPM_SDK_TOOLCHAIN_VARIANT = 'gcc'
$env:PYTHONIOENCODING = 'utf-8'
$env:PYTHONUTF8 = '1'
$env:PATH = "$SdkRoot\tools\cmake\bin;$SdkRoot\tools\ninja;$SdkRoot\tools\python3;$env:GNURISCV_TOOLCHAIN_PATH\bin;$env:PATH"
$cmake = Join-Path $SdkRoot 'tools\cmake\bin\cmake.exe'
$buildDir = Join-Path $projectRoot "build\$App"
$extra = @()
if ($App -in @('force485', 'gateway')) {
    $parityCode = @{ None = 0; Odd = 1; Even = 2 }[$Parity]
    $extra = @("-DFORCE485_BAUD=$Baud", "-DFORCE485_STATION=$Station", "-DFORCE485_PARITY=$parityCode", "-DFORCE485_STOP_BITS=$StopBits")
}
& $cmake -S $projectRoot -B $buildDir -G Ninja -DCMAKE_BUILD_TYPE=release "-DGRIPPER_APP=$App" @extra
if ($LASTEXITCODE) { throw 'Configure failed' }
& $cmake --build $buildDir --parallel 4
if ($LASTEXITCODE) { throw 'Build failed' }
Write-Host "Built $App RAM firmware: $buildDir\output\demo.elf"

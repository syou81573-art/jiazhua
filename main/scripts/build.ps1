param([string]$SdkRoot = 'D:\project\robot_feet\sdk_env_v1.12.1', [switch]$Heartbeat)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$env:HPM_SDK_BASE = Join-Path $SdkRoot 'hpm_sdk'
$env:GNURISCV_TOOLCHAIN_PATH = Join-Path $SdkRoot 'toolchains\rv32imac_zicsr_zifencei_multilib_b_ext-win'
$env:HPM_SDK_TOOLCHAIN_VARIANT = 'gcc'
$env:PYTHONIOENCODING = 'utf-8'
$env:PYTHONUTF8 = '1'
$env:PATH = "$SdkRoot\tools\cmake\bin;$SdkRoot\tools\ninja;$SdkRoot\tools\python3;$env:GNURISCV_TOOLCHAIN_PATH\bin;$env:PATH"
$cmake = Join-Path $SdkRoot 'tools\cmake\bin\cmake.exe'
if (!(Test-Path -LiteralPath $cmake)) { throw "SDK cmake missing: $cmake" }
$profile = if ($Heartbeat) { 'heartbeat' } else { 'firmware' }
$heartbeatOption = if ($Heartbeat) { 'ON' } else { 'OFF' }
$buildDir = Join-Path $projectRoot "build\$profile"
& $cmake -S $projectRoot -B $buildDir -G Ninja -DCMAKE_BUILD_TYPE=release "-DGW_HEARTBEAT_ONLY=$heartbeatOption"
if ($LASTEXITCODE) { throw 'Configure failed' }
& $cmake --build $buildDir --parallel 4
if ($LASTEXITCODE) { throw 'Build failed' }
Write-Host "Built RAM firmware: $buildDir\output\demo.elf (no flashing performed)"

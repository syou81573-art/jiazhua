param([string]$SdkRoot = '')
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
if ([string]::IsNullOrWhiteSpace($SdkRoot)) {
 $bundledSdk = Join-Path (Split-Path $projectRoot -Parent) 'sdk_env'
 if (![string]::IsNullOrWhiteSpace($env:HPM_SDK_ROOT)) { $SdkRoot = $env:HPM_SDK_ROOT }
 elseif (Test-Path -LiteralPath $bundledSdk -PathType Container) { $SdkRoot = $bundledSdk }
 else { $SdkRoot = 'D:\project\robot_feet\sdk_env_v1.12.1' }
}
$env:HPM_SDK_BASE = Join-Path $SdkRoot 'hpm_sdk'
$env:GNURISCV_TOOLCHAIN_PATH = Join-Path $SdkRoot 'toolchains\rv32imac_zicsr_zifencei_multilib_b_ext-win'
$env:HPM_SDK_TOOLCHAIN_VARIANT = 'gcc'
$env:PYTHONIOENCODING = 'utf-8'
$env:PYTHONUTF8 = '1'
$env:PATH = "$SdkRoot\tools\cmake\bin;$SdkRoot\tools\ninja;$SdkRoot\tools\python3;$env:GNURISCV_TOOLCHAIN_PATH\bin;$env:PATH"
$cmake = Join-Path $SdkRoot 'tools\cmake\bin\cmake.exe'
if (!(Test-Path -LiteralPath $cmake)) { throw "SDK cmake missing: $cmake" }
$buildDir = Join-Path $projectRoot 'build\firmware'
& $cmake -S $projectRoot -B $buildDir -G Ninja -DCMAKE_BUILD_TYPE=release
if ($LASTEXITCODE) { throw 'Configure failed' }
& $cmake --build $buildDir --parallel 4
if ($LASTEXITCODE) { throw 'Build failed' }
Write-Host "Built RAM firmware: $buildDir\output\demo.elf (no flashing performed)"

param(
    [string]$LccRoot = 'D:\software\Matlab\sys\lcc64\lcc64',
    [string]$Python = ''
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
if (!$Python) {
    foreach ($candidate in @(
        (Join-Path $projectRoot '.venv\Scripts\python.exe'),
        'D:\project\robot_feet\sdk_env_v1.12.1\tools\python3\python.exe'
    )) {
        if (Test-Path -LiteralPath $candidate -PathType Leaf) {
            $Python = $candidate
            break
        }
    }
}
if (!$Python -or !(Test-Path -LiteralPath $Python -PathType Leaf)) {
    throw 'Python interpreter missing; pass -Python with a host Python executable'
}
$compiler = Join-Path $LccRoot 'bin\lcc64.exe'
$linker = Join-Path $LccRoot 'bin\lcclnk64.exe'
if (!(Test-Path -LiteralPath $compiler -PathType Leaf) -or !(Test-Path -LiteralPath $linker -PathType Leaf)) {
    throw 'Host LCC64 compiler missing; pass -LccRoot. The RISC-V cross compiler cannot run these native tests.'
}
$outDir = Join-Path $projectRoot 'build\tests'
New-Item -ItemType Directory -Force $outDir | Out-Null
Push-Location $projectRoot
try {
    & $Python -B -m unittest discover -s tests -v
    if ($LASTEXITCODE) { throw 'Python tests failed' }
    foreach ($file in @('src\drivers\paxini.c', 'src\common\imu_format.c', 'tests\protocol_test.c')) {
        $name = [System.IO.Path]::GetFileNameWithoutExtension($file)
        & $compiler -noregistrylookup "-I$LccRoot\include64" "-I$projectRoot\include" -DTACTILE_ADDRESS=3 -DTACTILE_CS_BITS=3 -o "$outDir\$name.obj" $file
        if ($LASTEXITCODE) { throw "Native compile failed: $file" }
    }
    & $linker "-L$LccRoot\lib64" -o "$outDir\protocol_test.exe" "$outDir\protocol_test.obj" "$outDir\paxini.obj" "$outDir\imu_format.obj"
    if ($LASTEXITCODE) { throw 'Native link failed' }
    & "$outDir\protocol_test.exe"
    if ($LASTEXITCODE) { throw 'Native tests failed' }
    foreach ($file in @('src\common\force485_protocol.c', 'tests\force485_protocol_test.c')) {
        $name = [System.IO.Path]::GetFileNameWithoutExtension($file)
        & $compiler -noregistrylookup "-I$LccRoot\include64" "-I$projectRoot\include" -o "$outDir\$name.obj" $file
        if ($LASTEXITCODE) { throw "Force485 native compile failed: $file" }
    }
    & $linker "-L$LccRoot\lib64" -o "$outDir\force485_protocol_test.exe" "$outDir\force485_protocol_test.obj" "$outDir\force485_protocol.obj"
    if ($LASTEXITCODE) { throw 'Force485 native link failed' }
    & "$outDir\force485_protocol_test.exe"
    if ($LASTEXITCODE) { throw 'Force485 native tests failed' }
    foreach ($file in @('src\common\can_gateway_queue.c', 'tests\can_gateway_queue_test.c')) {
        $name = [System.IO.Path]::GetFileNameWithoutExtension($file)
        & $compiler -noregistrylookup "-I$LccRoot\include64" "-I$projectRoot\include" -o "$outDir\$name.obj" $file
        if ($LASTEXITCODE) { throw "Gateway native compile failed: $file" }
    }
    & $linker "-L$LccRoot\lib64" -o "$outDir\can_gateway_queue_test.exe" "$outDir\can_gateway_queue_test.obj" "$outDir\can_gateway_queue.obj"
    if ($LASTEXITCODE) { throw 'Gateway native link failed' }
    & "$outDir\can_gateway_queue_test.exe"
    if ($LASTEXITCODE) { throw 'Gateway native tests failed' }
} finally { Pop-Location }

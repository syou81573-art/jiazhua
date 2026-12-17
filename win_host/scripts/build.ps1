param(
    [string]$Python = '',
    [string]$SdkRoot = 'D:\project\robot_feet\sdk_env_v1.12.1'
)

$ErrorActionPreference = 'Stop'
$appRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$projectRoot = [System.IO.Path]::GetFullPath((Join-Path $appRoot '..'))
$entryPoint = Join-Path $appRoot 'run.py'
$appModule = Join-Path $appRoot 'gripper_studio\app.py'
$distRoot = Join-Path $appRoot 'dist'
$buildRoot = Join-Path $appRoot 'build'

if (-not $Python) {
    $Python = Join-Path $projectRoot '.venv\Scripts\python.exe'
    if (-not (Test-Path -LiteralPath $Python -PathType Leaf)) {
        $Python = (Get-Command python.exe -ErrorAction Stop).Source
    }
}
if (-not (Test-Path -LiteralPath $entryPoint -PathType Leaf) -or
    -not (Test-Path -LiteralPath $appModule -PathType Leaf)) {
    throw 'Application entry point is incomplete. Expected run.py and gripper_studio/app.py.'
}

& (Join-Path $PSScriptRoot 'prepare_flash_assets.ps1') -SdkRoot $SdkRoot

New-Item -ItemType Directory -Force -Path $buildRoot | Out-Null
$oldCacheDirectory = $env:PYINSTALLER_CONFIG_DIR
$env:PYINSTALLER_CONFIG_DIR = Join-Path $buildRoot 'pyinstaller-cache'
$buildArguments = @(
    '-m', 'PyInstaller',
    '--noconfirm', '--clean', '--onedir', '--windowed',
    '--name', 'GripperStudio',
    '--distpath', $distRoot,
    '--workpath', (Join-Path $buildRoot 'pyinstaller'),
    '--specpath', $buildRoot,
    '--paths', $appRoot
)
$assetsPath = Join-Path $appRoot 'assets'
if (Test-Path -LiteralPath $assetsPath -PathType Container) {
    $buildArguments += @('--add-data', ($assetsPath + ';assets'))
}
foreach ($document in @('README.md', 'THIRD_PARTY.md')) {
    $buildArguments += @('--add-data', ((Join-Path $appRoot $document) + ';.'))
}
$iconPath = Join-Path $assetsPath 'app.ico'
if (Test-Path -LiteralPath $iconPath -PathType Leaf) {
    $buildArguments += @('--icon', $iconPath)
}
$buildArguments += $entryPoint

try {
    # Windows PowerShell 5 treats native stderr (including INFO) as errors.
    # PyInstaller intentionally logs to stderr; determine failure by exit code.
    $ErrorActionPreference = 'Continue'
    & $Python @buildArguments 2>&1 | ForEach-Object { $_.ToString() }
    $buildExitCode = $LASTEXITCODE
    $ErrorActionPreference = 'Stop'
    if ($buildExitCode -ne 0) {
        throw "PyInstaller failed with exit code $buildExitCode."
    }
    $executable = Join-Path $distRoot 'GripperStudio\GripperStudio.exe'
    if (-not (Test-Path -LiteralPath $executable -PathType Leaf)) {
        throw "Expected executable was not produced: $executable"
    }
    Write-Output "Built: $executable"
    Write-Output 'Distribute the complete dist/GripperStudio folder.'
}
finally {
    $env:PYINSTALLER_CONFIG_DIR = $oldCacheDirectory
}

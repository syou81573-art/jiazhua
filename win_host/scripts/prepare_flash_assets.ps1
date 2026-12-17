param([string]$SdkRoot = 'D:\project\robot_feet\sdk_env_v1.12.1')

$ErrorActionPreference = 'Stop'
$appRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$assetRoot = [System.IO.Path]::GetFullPath((Join-Path $appRoot 'assets\flashing'))
$sdkPath = (Resolve-Path -LiteralPath $SdkRoot -ErrorAction Stop).Path
$openocdSource = Join-Path $sdkPath 'tools\openocd'
$boardsSource = Join-Path $sdkPath 'hpm_sdk\boards\openocd'
$sdkLicense = Join-Path $sdkPath 'hpm_sdk\LICENSE'
$sdkVersionFile = Join-Path $sdkPath 'hpm_sdk\VERSION'
$gplLicense = Join-Path $appRoot 'assets\licenses\GPL-2.0-only.txt'

foreach ($required in @(
    (Join-Path $openocdSource 'openocd.exe'),
    (Join-Path $openocdSource 'tcl\interface\jlink.cfg'),
    (Join-Path $boardsSource 'soc\hpm6280-single-core.cfg'),
    (Join-Path $boardsSource 'soc\hpm_common.cfg'),
    $sdkLicense, $sdkVersionFile, $gplLicense
)) {
    if (-not (Test-Path -LiteralPath $required -PathType Leaf)) {
        throw "Required flashing asset is missing: $required"
    }
}

# --version exits before adapter initialization; it never opens a probe.
$versionProcess = New-Object System.Diagnostics.Process
$versionProcess.StartInfo.FileName = Join-Path $openocdSource 'openocd.exe'
$versionProcess.StartInfo.Arguments = '--version'
$versionProcess.StartInfo.UseShellExecute = $false
$versionProcess.StartInfo.CreateNoWindow = $true
$versionProcess.StartInfo.RedirectStandardOutput = $true
$versionProcess.StartInfo.RedirectStandardError = $true
try {
    if (-not $versionProcess.Start()) { throw 'Cannot read OpenOCD version.' }
    $versionOutput = $versionProcess.StandardOutput.ReadToEnd() + $versionProcess.StandardError.ReadToEnd()
    $versionProcess.WaitForExit()
    if ($versionProcess.ExitCode -ne 0) { throw "OpenOCD --version failed: $versionOutput" }
}
finally { $versionProcess.Dispose() }
$version = ($versionOutput -split '[\r\n]+' | Where-Object { $_ -match '^Open On-Chip Debugger ' } | Select-Object -First 1)
if (-not $version) { throw "Unrecognized OpenOCD version output: $versionOutput" }
$openocdSourceUrl = 'https://github.com/hpmicro/riscv-openocd'
if ($version -match '-g([0-9a-fA-F]+)\b') { $openocdSourceUrl += '/tree/' + $Matches[1] }
$sdkVersionText = Get-Content -LiteralPath $sdkVersionFile -Raw
$versionParts = foreach ($field in @('VERSION_MAJOR', 'VERSION_MINOR', 'PATCHLEVEL')) {
    if ($sdkVersionText -notmatch "(?m)^$field\s*=\s*(\d+)") { throw "Invalid SDK version: $sdkVersionFile" }
    $Matches[1]
}
$sdkVersion = $versionParts -join '.'

New-Item -ItemType Directory -Force -Path $assetRoot | Out-Null
$records = [System.Collections.Generic.List[object]]::new()

function Copy-AssetFile([string]$Source, [string]$Destination) {
    New-Item -ItemType Directory -Force -Path ([System.IO.Path]::GetDirectoryName($Destination)) | Out-Null
    Copy-Item -LiteralPath $Source -Destination $Destination -Force
    $sourceHash = (Get-FileHash -LiteralPath $Source -Algorithm SHA256).Hash.ToLowerInvariant()
    if ((Get-FileHash -LiteralPath $Destination -Algorithm SHA256).Hash.ToLowerInvariant() -ne $sourceHash) {
        throw "Copied flashing asset differs: $Destination"
    }
    $records.Add([ordered]@{
        path = $Destination.Substring($assetRoot.Length + 1).Replace('\', '/')
        source = $Source
        bytes = (Get-Item -LiteralPath $Destination).Length
        sha256 = $sourceHash
    })
}

foreach ($component in @(
    @{ Name = 'openocd'; Source = $openocdSource },
    @{ Name = 'hpm_boards'; Source = $boardsSource }
)) {
    $destination = [System.IO.Path]::GetFullPath((Join-Path $assetRoot $component.Name))
    # Only replace these two owned directories, after checking their final paths.
    if ([System.IO.Path]::GetDirectoryName($destination) -ne $assetRoot -or
        $component.Name -notin @('openocd', 'hpm_boards')) {
        throw "Refusing to replace an unexpected directory: $destination"
    }
    if (Test-Path -LiteralPath $destination) {
        if ((Get-Item -LiteralPath $destination -Force).Attributes -band [System.IO.FileAttributes]::ReparsePoint) {
            throw "Refusing to replace a linked directory: $destination"
        }
        Remove-Item -LiteralPath $destination -Recurse -Force
    }
    foreach ($file in (Get-ChildItem -LiteralPath $component.Source -File -Recurse -Force | Sort-Object FullName)) {
        $relative = $file.FullName.Substring($component.Source.Length + 1)
        Copy-AssetFile $file.FullName (Join-Path $destination $relative)
    }
}
Copy-AssetFile $sdkLicense (Join-Path $assetRoot 'licenses\HPM-SDK-LICENSE.txt')
Copy-AssetFile $gplLicense (Join-Path $assetRoot 'licenses\GPL-2.0-only.txt')

$manifest = [ordered]@{
    schema_version = 1
    prepared_utc = [DateTime]::UtcNow.ToString('o')
    sdk_root = $sdkPath
    sdk_version = $sdkVersion
    openocd_version = $version
    sources = [ordered]@{
        openocd = 'https://github.com/hpmicro/riscv-openocd'
        bundled_openocd_commit = $openocdSourceUrl
        hpm_sdk = 'https://github.com/hpmicro/hpm_sdk/tree/v' + $sdkVersion
        sdk_environment = 'https://github.com/hpmicro/sdk_env'
    }
    files = @($records.ToArray())
}
$manifestJson = $manifest | ConvertTo-Json -Depth 6
[System.IO.File]::WriteAllText((Join-Path $assetRoot 'manifest.json'), $manifestJson + "`n", [System.Text.UTF8Encoding]::new($false))
Write-Output "Prepared $($records.Count) verified flashing assets: $assetRoot"
Write-Output $version

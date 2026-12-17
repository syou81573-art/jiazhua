$ErrorActionPreference = 'Stop'
$motorProject = Split-Path -Parent $PSScriptRoot
$motorActiveFile = Join-Path $motorProject 'captures\hemm_velocity_active.json'
$motorActive = Get-Content -LiteralPath $motorActiveFile -Raw | ConvertFrom-Json
Set-Content -LiteralPath $motorActive.stop_file -Value 'User requested stop' -Encoding UTF8
$motorStopDeadline = (Get-Date).AddSeconds(8)
do {
    Start-Sleep -Milliseconds 200
    $motorState = Get-Content -LiteralPath $motorActive.state_file -Raw | ConvertFrom-Json
    if ($motorState.phase -eq 'stopped' -and $motorState.stop_confirmed) {
        Write-Output ('Motor stopped; mode=' + $motorState.feedback.mode + ', RPM=' + $motorState.feedback.rpm)
        exit 0
    }
} while ((Get-Date) -lt $motorStopDeadline)
Write-Error 'Stop requested, but stopped-state feedback was not confirmed. Check state.json and the motor.'

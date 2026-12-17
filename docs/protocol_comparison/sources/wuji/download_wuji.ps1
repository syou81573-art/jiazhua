$ErrorActionPreference = 'Stop'
$baseDir = $PSScriptRoot
$items = Get-Content -LiteralPath (Join-Path $baseDir 'download_plan.json') -Raw -Encoding UTF8 | ConvertFrom-Json
$records = @()
foreach ($item in $items) {
    $target = Join-Path $baseDir $item.path
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $target) | Out-Null
    Invoke-WebRequest -Uri $item.url -OutFile $target
    $records += [pscustomobject]@{url=$item.url; path=$item.path; version=$item.version; commit=$item.commit; downloaded_at=(Get-Date).ToUniversalTime().ToString('o'); bytes=(Get-Item -LiteralPath $target).Length}
    Write-Output ('Downloaded: ' + $item.path)
    $records | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $baseDir 'manifest.json') -Encoding UTF8
}

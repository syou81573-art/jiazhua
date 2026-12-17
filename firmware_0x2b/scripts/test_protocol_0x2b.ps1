param([string]$LccRoot='D:\software\Matlab\sys\lcc64\lcc64')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$dir=Join-Path $root 'build\protocol_tests'
New-Item -ItemType Directory -Force -Path $dir|Out-Null
$sources=@('app/app_runtime.c','app/app_config.c','app/app_startup.c','protocol/gw_protocol.c','services/sensor_store.c','services/sensor_mailbox.c','services/sensor_report.c','tests/test_runtime_0x2b.c')
$objects=@()
foreach($src in $sources){
 $obj=Join-Path $dir (($src -replace '[/\\]','_')+'.obj')
 & "$LccRoot\bin\lcc64.exe" -noregistrylookup "-I$LccRoot\include64" "-I$root\include" "-I$root\app" "-I$root\modules\force" -o $obj (Join-Path $root $src)
 if($LASTEXITCODE){throw "Compile failed: $src"}
 $objects+=$obj
}
$exe=Join-Path $dir 'protocol_tests.exe'
& "$LccRoot\bin\lcclnk64.exe" "-L$LccRoot\lib64" -o $exe @objects
if($LASTEXITCODE){throw 'Link failed'}
& $exe
if($LASTEXITCODE){throw 'Protocol tests failed'}

param(
  [Parameter(Mandatory)][string]$BuildDir,
  [string]$Config = 'Debug'
)

$ErrorActionPreference = 'Stop'
$runner = Join-Path $PSScriptRoot '../tools/run_desktop_chat_smoke.py'
Write-Output 'Running local shared-chat acceptance with two fixture peers in one process.'
& python $runner --build-dir $BuildDir --config $Config
exit $LASTEXITCODE

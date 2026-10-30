# Execute real acquisition/UART behavior against hardware-only HAL stubs.
# Former source-shape assertions are preserved beside this file as .legacy.txt.
$ErrorActionPreference = 'Stop'
$taskRunner = Join-Path (Split-Path -Parent $PSScriptRoot) 'tools\run_host_tests.py'
& python $taskRunner
exit $LASTEXITCODE
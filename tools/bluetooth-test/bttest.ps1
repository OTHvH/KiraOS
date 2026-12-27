# Starts the Bluetooth test. Windows compiles bttest.cs itself each time (a few seconds).
param([string]$Test = '')   # only for testing without Bluetooth: a port on this computer
$ErrorActionPreference = 'Stop'
$results = Join-Path (Split-Path $PSScriptRoot) 'results'
[void](New-Item -ItemType Directory -Force $results)
$log = Join-Path $results ('bluetooth-{0}.txt' -f (Get-Date -Format 'yyyyMMdd-HHmmss'))
try {
    Write-Host 'Getting ready...'
    Add-Type -Path (Join-Path $PSScriptRoot 'bttest.cs') -IgnoreWarnings
    exit [PhoneBt.Program]::Run($log, $Test)
} catch {
    Write-Host 'SOMETHING WENT WRONG. Please send a photo of this window.' -ForegroundColor Red
    Write-Host ($_ | Out-String)
    ($_ | Out-String) | Add-Content $log
    exit 3
}

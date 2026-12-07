# Starts the Mosquitto broker in the foreground using the project config.
# Press Ctrl+C to stop. Leave this window open while the system runs.

. (Join-Path $PSScriptRoot 'common.ps1')

$mosq = Join-Path (Get-MosquittoDir) 'mosquitto.exe'
$conf = Join-Path $script:NetworkRoot 'mosquitto.conf'

Write-Host "Starting broker: $mosq -c $conf -v" -ForegroundColor Cyan
Set-Location $script:ProjectRoot
& $mosq -c $conf -v

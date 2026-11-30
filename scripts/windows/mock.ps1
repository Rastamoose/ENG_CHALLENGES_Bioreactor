# Publishes a mock sensor reading and two mock commands about every 500 ms.
# Press Ctrl+C to stop.

. (Join-Path $PSScriptRoot 'common.ps1')

$pub  = Join-Path (Get-MosquittoDir) 'mosquitto_pub.exe'
$args = Get-MqttArgs
$elapsed = 0

Write-Host "Publishing mock data to $($args[1]):$($args[3]) every 500 ms. Ctrl+C to stop." -ForegroundColor Cyan
while ($true) {
    & $pub @args -q 1 -t 'bioreactor/mock/esp32-to-broker/sensors/data'        -m "25.40,6.80,1200,$elapsed"
    & $pub @args -q 1 -t 'bioreactor/mock/broker-to-esp32/commands/setpoint/temp' -m '26.0'
    & $pub @args -q 1 -t 'bioreactor/mock/broker-to-esp32/commands/control/ping'  -m 'ping'
    Start-Sleep -Milliseconds 500
    $elapsed += 500
}

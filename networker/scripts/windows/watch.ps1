# Subscribes to all bioreactor topics and prints each message with its topic.
# Press Ctrl+C to stop.

. (Join-Path $PSScriptRoot 'common.ps1')

$sub  = Join-Path (Get-MosquittoDir) 'mosquitto_sub.exe'
$mqttArgs = Get-MqttArgs

Write-Host "Watching bioreactor/# on $($mqttArgs[1]):$($mqttArgs[3]). Ctrl+C to stop." -ForegroundColor Cyan
& $sub @mqttArgs -v -t 'bioreactor/#'

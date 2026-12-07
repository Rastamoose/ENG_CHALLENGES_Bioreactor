# Detects this laptop's current Wi-Fi IPv4 address and writes it into both
# mosquitto.conf (listener line) and creds.h (MQTT_HOST). Run this on the
# broker host whenever the laptop's IP changes, then restart the broker and
# re-upload the firmware so the ESP32 uses the new address.
#
# Usage:
#   .\networker\scripts\windows\set-broker-ip.ps1            # auto-detect Wi-Fi IPv4
#   .\networker\scripts\windows\set-broker-ip.ps1 -IP 1.2.3.4  # set a specific address

param(
    [string]$IP,
    [string]$InterfaceAlias = 'Wi-Fi'
)

. (Join-Path $PSScriptRoot 'common.ps1')

if (-not $IP) {
    # Prefer the named Wi-Fi adapter; fall back to any preferred, non-loopback,
    # non-APIPA IPv4 address.
    $addr = Get-NetIPAddress -AddressFamily IPv4 -ErrorAction SilentlyContinue |
        Where-Object {
            $_.IPAddress -ne '127.0.0.1' -and
            $_.AddressState -eq 'Preferred' -and
            $_.IPAddress -notlike '169.254.*'
        }
    $wifi = $addr | Where-Object { $_.InterfaceAlias -eq $InterfaceAlias } | Select-Object -First 1
    if ($wifi) { $IP = $wifi.IPAddress }
    elseif ($addr) { $IP = ($addr | Select-Object -First 1).IPAddress }
    else { throw "Could not detect an IPv4 address. Pass one explicitly with -IP." }
}

[System.Net.IPAddress]$parsedIP = $null
if ($IP -notmatch '^\d{1,3}(\.\d{1,3}){3}$' -or
    -not ([System.Net.IPAddress]::TryParse($IP, [ref]$parsedIP)) -or
    $parsedIP.AddressFamily -ne [System.Net.Sockets.AddressFamily]::InterNetwork) {
    throw "Not a valid IPv4 address: $IP"
}

$conf  = Join-Path $script:NetworkRoot 'mosquitto.conf'
$creds = Join-Path $script:NetworkRoot 'creds.h'
if (-not (Test-Path $conf))  { throw "Missing mosquitto.conf at $conf" }
if (-not (Test-Path $creds)) { throw "Missing creds.h at $creds. Copy creds.example.h to creds.h first." }

# mosquitto.conf: "listener <port> <ip>"
$confText = Get-Content $conf -Raw
$confText = [regex]::Replace($confText, '(?m)^(\s*listener\s+\d+\s+)\S+', "`${1}$IP")
Set-Content -Path $conf -Value $confText -NoNewline

# creds.h: constexpr char MQTT_HOST[] = "<ip>";
$credsText = Get-Content $creds -Raw
$credsText = [regex]::Replace($credsText, '(constexpr char\s+MQTT_HOST\[\]\s*=\s*")[^"]*(")', "`${1}$IP`${2}")
Set-Content -Path $creds -Value $credsText -NoNewline

Write-Host "Broker IP set to $IP in mosquitto.conf and creds.h." -ForegroundColor Green
Write-Host "Next: restart the broker (broker.ps1) and re-upload the firmware." -ForegroundColor Yellow

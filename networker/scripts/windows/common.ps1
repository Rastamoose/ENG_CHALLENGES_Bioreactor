# Shared helpers for the Windows PowerShell MQTT scripts.
# Locates the Mosquitto install and reads the broker host/port from
# mosquitto.conf and the MQTT credentials from creds.h.

$ErrorActionPreference = 'Stop'

# Networker directory is two levels up; project root is one level above that.
$script:NetworkRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$script:ProjectRoot = (Resolve-Path (Join-Path $script:NetworkRoot '..')).Path

function Get-MosquittoDir {
    $candidates = @(
        "$env:ProgramFiles\mosquitto",
        "${env:ProgramFiles(x86)}\mosquitto"
    )
    foreach ($d in $candidates) {
        if (Test-Path (Join-Path $d 'mosquitto.exe')) { return $d }
    }
    # Fall back to anything already on PATH.
    $cmd = Get-Command mosquitto.exe -ErrorAction SilentlyContinue
    if ($cmd) { return (Split-Path $cmd.Source) }
    throw "Could not find mosquitto.exe. Install Mosquitto 2.1+ or add it to PATH."
}

function Get-MqttSettings {
    $conf  = Join-Path $script:NetworkRoot 'mosquitto.conf'
    $creds = Join-Path $script:NetworkRoot 'creds.h'
    if (-not (Test-Path $conf))  { throw "Missing mosquitto.conf at $conf" }
    if (-not (Test-Path $creds)) { throw "Missing creds.h at $creds. Copy creds.example.h to creds.h and fill it in." }

    $listener = (Select-String -Path $conf -Pattern '^\s*listener\s+' | Select-Object -First 1).Line
    $parts = $listener -split '\s+'
    $port = $parts[1]
    $brokerHost = if ($parts.Count -ge 3) { $parts[2] } else { 'localhost' }

    $user = ((Select-String -Path $creds -Pattern '^\s*constexpr char\s+MQTT_USER\[\]\s*=\s*"([^"]*)"').Matches.Groups[1].Value)
    $pass = ((Select-String -Path $creds -Pattern '^\s*constexpr char\s+MQTT_PASSWORD\[\]\s*=\s*"([^"]*)"').Matches.Groups[1].Value)

    return [pscustomobject]@{
        Host = $brokerHost
        Port = $port
        User = $user
        Pass = $pass
    }
}

# Common mosquitto_pub/_sub argument array built from the resolved settings.
function Get-MqttArgs {
    $s = Get-MqttSettings
    return @('-h', $s.Host, '-p', $s.Port, '-u', $s.User, '-P', $s.Pass)
}

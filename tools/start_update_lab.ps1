param(
    [string]$BuildDirectory = "build/win-update-lab",
    [string]$Profile = "artifacts/update-lab/device-windows",
    [string]$Installation = "artifacts/update-lab/installation-windows",
    [switch]$FileSource,
    [string]$Provider
)
$ErrorActionPreference = "Stop"
$repo = Split-Path $PSScriptRoot -Parent
Push-Location $repo
try {
    $binaries = (Resolve-Path "$BuildDirectory/examples/update_lab/Debug").Path
    $store = (Resolve-Path "artifacts/update-lab/store").Path
    $arguments = @("--install", [IO.Path]::GetFullPath($Installation), "--profile", [IO.Path]::GetFullPath($Profile), "--seed", "$binaries/update_lab_e0.exe")
    if ($Provider) { $arguments += @("--provider", $Provider) }
    else { $arguments += @("--store", $store) }
    & "$binaries/update_lab_launcher.exe" @arguments
    if ($LASTEXITCODE -ne 0 -and $LASTEXITCODE -ne 3) { throw "Application exited with $LASTEXITCODE" }
} finally { Pop-Location }

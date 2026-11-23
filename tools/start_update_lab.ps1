param(
    [string]$BuildDirectory = "build/win-update-lab",
    [string]$Profile = "artifacts/update-lab/distribution-device-windows",
    [string]$Installation = "artifacts/update-lab/distribution-installation-windows",
    [ValidateRange(0, 3)][int]$InitialRelease = 0,
    [string]$StoreDirectory = "artifacts/update-lab/device-releases",
    [switch]$FileSource,
    [string]$Provider
)
$ErrorActionPreference = "Stop"
$repo = Split-Path $PSScriptRoot -Parent
Push-Location $repo
try {
    $binaries = (Resolve-Path "$BuildDirectory/examples/update_lab/Debug").Path
    $store = (Resolve-Path -LiteralPath $StoreDirectory).Path
    $arguments = @("--install", [IO.Path]::GetFullPath($Installation), "--profile", [IO.Path]::GetFullPath($Profile), "--image", (Join-Path $store "images/R$InitialRelease"))
    if ($Provider) { $arguments += @("--provider", $Provider) }
    else { $arguments += @("--store", $store) }
    & "$binaries/update_lab_launcher.exe" @arguments
    if ($LASTEXITCODE -ne 0 -and $LASTEXITCODE -ne 3) { throw "Application exited with $LASTEXITCODE" }
} finally { Pop-Location }

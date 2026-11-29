param(
    [Parameter(Mandatory)][ValidatePattern('\A[0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12}\z')][string]$Provider,
    [ValidatePattern('\A[a-z][a-z0-9-]{0,47}\z')][string]$App = "lifecycle-demo",
    [string]$BuildDirectory = "build/win-lifecycle",
    [string]$DeviceRoot = "$env:LOCALAPPDATA/AppTraverse/LifecycleDemo",
    [switch]$BitmapCache
)
$ErrorActionPreference = "Stop"
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    if ($BitmapCache -and !$PSBoundParameters.ContainsKey('App')) { $App = 'lifecycle-artwork' }
    $bin = (Resolve-Path -LiteralPath "$BuildDirectory/examples/update_lab/Debug").Path
    $deviceName = if ($BitmapCache) { "app-$App-bitmap-cache" } else { "app-$App" }
    $device = [IO.Path]::GetFullPath((Join-Path $DeviceRoot $deviceName))
    $installation = Join-Path $device "installation"
    $profile = Join-Path $device "profile"
    $argsForLauncher = @("--app", $App, "--profile", $profile, "--install", $installation, "--provider", $Provider)
    if (!(Test-Path -LiteralPath "$installation/installation.bin")) {
        $bootstrap = Join-Path $device "bootstrap"
        $image = Join-Path $bootstrap "apps/app-$App/images/R0"
        $baseFile = if ($BitmapCache) { "supply.bin" } else { "full.ats" }
        if (!(Test-Path -LiteralPath "$image/windows-x64/update_lab.exe") -or
            !(Test-Path -LiteralPath "$image/$baseFile") -or !(Test-Path -LiteralPath "$image/release.bin")) {
            $publish = @("publish", "--out", $bootstrap, "--app", $App, "--through", "0", "--windows-x64-e0", "$bin/update_lab_e0.exe")
            if ($BitmapCache) { $publish += @("--windows-x64-e0-bitmap-cache", "$bin/update_lab_bitmap_cache_e0.exe") }
            & "$bin/update_lab_pack.exe" @publish
            if ($LASTEXITCODE) { throw "Could not prepare the R0 bootstrap image" }
        }
        $argsForLauncher += @("--image", $image)
    }
    & "$bin/update_lab_launcher.exe" @argsForLauncher
    if ($LASTEXITCODE -notin 0, 3) { throw "Application exited with $LASTEXITCODE" }
} finally { Pop-Location }

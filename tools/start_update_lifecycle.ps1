[CmdletBinding(DefaultParameterSetName = 'Aether')]
param(
    [Parameter(Mandatory, ParameterSetName = 'Aether')][ValidatePattern('\A[0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12}\z')][string]$Provider,
    [Parameter(Mandatory, ParameterSetName = 'Files')][switch]$FileSource,
    [ValidatePattern('\A[a-z][a-z0-9-]{0,47}\z')][string]$App = "lifecycle-demo",
    [ValidatePattern('\A[Rr]?[0-3]\z')][string]$InitialRelease = 'R0',
    [string]$BuildDirectory = "build/win-lifecycle",
    [string]$DeviceRoot = "$env:LOCALAPPDATA/AppTraverse/LifecycleDemo",
    [switch]$BitmapCache,
    [switch]$DevicePresets,
    [ValidateSet('auto', 'low', 'medium', 'high')][string]$TextureQuality,
    [ValidateSet('jpeg', 'jpeg,bc1')][string]$TextureFormats,
    [ValidateRange(1, 32768)][int]$TextureMaxSize,
    [ValidateSet('portable', 'prepared')][string]$TextureBudget,
    [switch]$TextureOnDemand,
    [switch]$Headless,
    [string]$SnapshotFile
)
$ErrorActionPreference = "Stop"
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    if ($DevicePresets) { $BitmapCache = $true }
    if (!$PSBoundParameters.ContainsKey('App')) {
        if ($DevicePresets) { $App = 'lifecycle-artwork-presets' }
        elseif ($BitmapCache) { $App = 'lifecycle-artwork' }
    }
    $bin = (Resolve-Path -LiteralPath "$BuildDirectory/examples/update_lab/Debug").Path
    $deviceName = if ($DevicePresets) { "app-$App-device-presets" } elseif ($BitmapCache) { "app-$App-bitmap-cache" } else { "app-$App" }
    $device = [IO.Path]::GetFullPath((Join-Path $DeviceRoot $deviceName))
    $installation = Join-Path $device "installation"
    $profile = Join-Path $device "profile"
    $bootstrap = Join-Path $device 'bootstrap'
    $argsForLauncher = @('--app', $App, '--profile', $profile, '--install', $installation)
    if ($FileSource) { $argsForLauncher += @('--store', $bootstrap) }
    else { $argsForLauncher += @('--provider', $Provider) }
    if ($TextureQuality) { $argsForLauncher += @('--texture-quality', $TextureQuality.ToLowerInvariant()) }
    if ($TextureFormats) { $argsForLauncher += @('--texture-formats', $TextureFormats.ToLowerInvariant()) }
    if ($TextureMaxSize) { $argsForLauncher += @('--texture-max-size', $TextureMaxSize.ToString()) }
    if ($TextureBudget) { $argsForLauncher += @('--texture-budget', $TextureBudget.ToLowerInvariant()) }
    if ($TextureOnDemand) { $argsForLauncher += '--texture-on-demand' }
    if ($Headless) { $argsForLauncher += '--headless' }
    if ($SnapshotFile) { $argsForLauncher += @('--snapshot-file', [IO.Path]::GetFullPath($SnapshotFile)) }
    if (!(Test-Path -LiteralPath "$installation/installation.bin")) {
        $revision = [int]$InitialRelease[-1].ToString()
        $image = Join-Path $bootstrap "apps/app-$App/images/R$revision"
        $required = @('release.bin', 'windows-x64/update_lab.exe')
        if ($BitmapCache) { $required += @('supply.bin', 'windows-x64/update_lab_bitmap_cache.exe') }
        else { $required += 'full.ats' }
        if ($DevicePresets) { $required += 'presets.bin' }
        $missing = $required | Where-Object { !(Test-Path -LiteralPath (Join-Path $image $_) -PathType Leaf) }
        if ($missing) {
            $publish = @('publish', '--out', $bootstrap, '--app', $App, '--through', "$revision",
                '--windows-x64-launcher', "$bin/update_lab_launcher.exe", '--windows-x64-e0', "$bin/update_lab_e0.exe")
            if ($BitmapCache) { $publish += @('--windows-x64-e0-bitmap-cache', "$bin/update_lab_bitmap_cache_e0.exe") }
            if ($revision -ge 3) {
                $publish += @('--windows-x64-e1', "$bin/update_lab_e1.exe")
                if ($BitmapCache) { $publish += @('--windows-x64-e1-bitmap-cache', "$bin/update_lab_bitmap_cache_e1.exe") }
            }
            if ($DevicePresets) { $publish += @('--device-presets', 'true') }
            & "$bin/update_lab_pack.exe" @publish
            if ($LASTEXITCODE) { throw "Could not prepare the R$revision bootstrap image" }
        }
        $argsForLauncher += @("--image", $image)
    }
    & "$bin/update_lab_launcher.exe" @argsForLauncher
    if ($LASTEXITCODE -notin 0, 3) { throw "Application exited with $LASTEXITCODE" }
} finally { Pop-Location }

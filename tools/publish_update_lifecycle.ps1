[CmdletBinding(DefaultParameterSetName = 'Https')]
param(
    [Parameter(Mandatory, ParameterSetName = 'Https')][uri]$Endpoint,
    [Parameter(Mandatory, ParameterSetName = 'Ssh')][ValidatePattern('\A[a-zA-Z_][a-zA-Z0-9_.-]*@[a-zA-Z0-9][a-zA-Z0-9.-]*\z')][string]$Remote,
    [ValidatePattern('\A[a-z][a-z0-9-]{0,47}\z')][string]$App = "lifecycle-demo",
    [ValidateRange(0, 3)][int]$Through = 3,
    [string]$BuildDirectory = "build/win-lifecycle",
    [Parameter(ParameterSetName = 'Ssh')][string]$IdentityFile = "",
    [Parameter(ParameterSetName = 'Https')][string]$CaCertificate = "",
    [Parameter(ParameterSetName = 'Https')][string]$LinuxBinaries = "",
    [switch]$BitmapCache,
    [switch]$DevicePresets,
    [switch]$NoBuild
)
$ErrorActionPreference = "Stop"
if ($Endpoint -and (!$Endpoint.IsAbsoluteUri -or $Endpoint.Scheme -ne 'https' -or
        !$Endpoint.Host -or $Endpoint.UserInfo -or $Endpoint.Query -or $Endpoint.Fragment)) {
    throw 'Endpoint must be an absolute HTTPS URL without credentials, a query, or a fragment'
}
if ($Endpoint -and $env:APPTRAVERSE_PUBLISH_TOKEN -cnotmatch '\A[A-Za-z0-9._~-]{32,256}\z') {
    throw 'Set APPTRAVERSE_PUBLISH_TOKEN to the publisher token for this application'
}
if ($DevicePresets) { $BitmapCache = $true }
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    if (!$PSBoundParameters.ContainsKey('App')) {
        if ($DevicePresets) { $App = 'lifecycle-artwork-presets' }
        elseif ($BitmapCache) { $App = 'lifecycle-artwork' }
    }
    if (!$NoBuild) { & "$PSScriptRoot/build_update_lab.ps1" -BuildDirectory $BuildDirectory -BuildOnly }
    $bin = (Resolve-Path -LiteralPath "$BuildDirectory/examples/update_lab/Debug").Path
    $artifacts = [ordered]@{
        'windows-x64-launcher' = Join-Path $bin 'update_lab_launcher.exe'
        'windows-x64-e0' = Join-Path $bin 'update_lab_e0.exe'
    }
    if ($BitmapCache) { $artifacts['windows-x64-e0-bitmap-cache'] = Join-Path $bin 'update_lab_bitmap_cache_e0.exe' }
    if ($Through -ge 3) {
        $artifacts['windows-x64-e1'] = Join-Path $bin 'update_lab_e1.exe'
        if ($BitmapCache) { $artifacts['windows-x64-e1-bitmap-cache'] = Join-Path $bin 'update_lab_bitmap_cache_e1.exe' }
    }
    if ($LinuxBinaries) {
        $linux = (Resolve-Path -LiteralPath $LinuxBinaries).Path
        $artifacts['linux-x64-launcher'] = Join-Path $linux 'update_lab_launcher'
        $artifacts['linux-x64-e0'] = Join-Path $linux 'update_lab_e0'
        if ($BitmapCache) { $artifacts['linux-x64-e0-bitmap-cache'] = Join-Path $linux 'update_lab_bitmap_cache_e0' }
        if ($Through -ge 3) {
            $artifacts['linux-x64-e1'] = Join-Path $linux 'update_lab_e1'
            if ($BitmapCache) { $artifacts['linux-x64-e1-bitmap-cache'] = Join-Path $linux 'update_lab_bitmap_cache_e1' }
        }
    }
    $paths = [ordered]@{}
    foreach ($artifact in $artifacts.GetEnumerator()) {
        $paths[$artifact.Key] = (Get-Item -LiteralPath $artifact.Value).FullName
    }
    if ($Endpoint) {
        $mode = 'classic'
        if ($DevicePresets) { $mode = 'bitmap-presets' }
        elseif ($BitmapCache) { $mode = 'bitmap' }
        $manifest = @{
            through = $Through
            mode = $mode
            files = @($paths.GetEnumerator() | ForEach-Object {
                @{ name = $_.Key; size = (Get-Item -LiteralPath $_.Value).Length }
            })
        }
        $encoded = [Text.Encoding]::UTF8.GetBytes((ConvertTo-Json -InputObject $manifest -Depth 4 -Compress))
        $upload = [IO.Path]::GetTempFileName()
        try {
            $stream = [IO.File]::OpenWrite($upload)
            try {
                $writer = [IO.BinaryWriter]::new($stream, [Text.Encoding]::UTF8, $true)
                try {
                    $writer.Write([uint32]$encoded.Length)
                    $writer.Write($encoded)
                } finally { $writer.Dispose() }
                foreach ($path in $paths.Values) {
                    $source = [IO.File]::OpenRead($path)
                    try { $source.CopyTo($stream) } finally { $source.Dispose() }
                }
            } finally { $stream.Dispose() }
            $url = "$($Endpoint.AbsoluteUri.TrimEnd('/'))/v1/apps/$App/publications"
            $curl = @('-q', '--silent', '--show-error', '--fail-with-body', '--proto', '=https',
                '--connect-timeout', '15', '--max-time', '1800', '--config', '-',
                '--header', 'Content-Type: application/vnd.apptraverse.publication', '--data-binary', "@$upload")
            if ($CaCertificate) { $curl += @('--cacert', (Resolve-Path -LiteralPath $CaCertificate).Path) }
            $curl += @('--', $url)
            $authorization = 'header = "Authorization: Bearer ' + $env:APPTRAVERSE_PUBLISH_TOKEN + '"'
            $response = $authorization | & curl.exe @curl
            if ($LASTEXITCODE) { throw "HTTPS publication failed ($LASTEXITCODE). $response" }
            $result = $response | ConvertFrom-Json
            if ($result.application -cne $App -or $result.through -ne $Through) {
                throw 'Unexpected publication response'
            }
            Write-Host "Published $App through R$Through."
        } finally { Remove-Item -LiteralPath $upload }
        return
    }

    $uploadPaths = @($paths.Values)
    $files = @($uploadPaths | ForEach-Object { Split-Path -Leaf $_ })
    $options = @("-o", "BatchMode=yes", "-o", "StrictHostKeyChecking=yes", "-o", "ConnectTimeout=10")
    if ($IdentityFile) { $options += @("-o", "IdentitiesOnly=yes", "-i", (Resolve-Path -LiteralPath $IdentityFile).Path) }

    $stage = [string](& ssh @options $Remote "mktemp -d /tmp/apptraverse-lifecycle.XXXXXXXXXX")
    if ($LASTEXITCODE -or $stage -cnotmatch '\A/tmp/apptraverse-lifecycle\.[a-zA-Z0-9]{10}\z') {
        throw "Could not create the server's staging directory"
    }
    $stagedFiles = ($files | ForEach-Object { "$stage/$_" }) -join " "
    try {
        & scp @options @uploadPaths "${Remote}:$stage/"
        if ($LASTEXITCODE) { throw "Upload to the test server failed" }
        $prefix = "/opt/apptraverse-lifecycle"
        $publish = "set -eu; sudo -n chgrp -- apptraverse-lifecycle $stage $stagedFiles; chmod 0750 -- $stage; chmod 0640 -- $stagedFiles; "
        $publisher = if ($BitmapCache) { "update_lab_bitmap_pack" } else { "update_lab_provider" }
        $store = if ($BitmapCache) { "/var/lib/apptraverse-artwork-store" } else { "/var/lib/apptraverse-lifecycle-store" }
        $publish += "sudo -n -u apptraverse-lifecycle -- $prefix/runtime/ld-linux-x86-64.so.2 --library-path $prefix/runtime $prefix/$publisher publish --out $store --app $App --through $Through"
        $publish += " --windows-x64-launcher $stage/update_lab_launcher.exe --windows-x64-e0 $stage/update_lab_e0.exe"
        if ($BitmapCache) { $publish += " --windows-x64-e0-bitmap-cache $stage/update_lab_bitmap_cache_e0.exe" }
        if ($Through -ge 3) { $publish += " --windows-x64-e1 $stage/update_lab_e1.exe" }
        if ($BitmapCache -and $Through -ge 3) { $publish += " --windows-x64-e1-bitmap-cache $stage/update_lab_bitmap_cache_e1.exe" }
        if ($DevicePresets) { $publish += " --device-presets true" }
        & ssh @options $Remote $publish
        if ($LASTEXITCODE) { throw "Service-side publication failed" }
    } finally {
        & ssh @options $Remote "rm -f -- $stagedFiles && rmdir -- $stage"
        if ($LASTEXITCODE) { Write-Warning "Could not remove staging directory $stage on $Remote" }
    }
} finally { Pop-Location }

param(
    [Parameter(Mandatory)][ValidatePattern('\A[a-zA-Z_][a-zA-Z0-9_.-]*@[a-zA-Z0-9][a-zA-Z0-9.-]*\z')][string]$Remote,
    [ValidateRange(0, 2)][int]$Through = 2,
    [string]$BuildDirectory = "build/shared-editor-network",
    [string]$IdentityFile = "",
    [string]$ServerPublisher = "/opt/apptraverse-lifecycle/shared_editor_pack",
    [string]$LinuxPublisherFile = "",
    [string]$LinuxBuildDirectory = "",
    [string]$ServerRuntime = "/opt/apptraverse-lifecycle/runtime",
    [string]$ServerStore = "/var/lib/apptraverse-lifecycle-store",
    [string]$RegistrationConfigFile = "",
    [string]$RegistrationExporter = "",
    [ValidatePattern('\A[0-9a-f-]{36}\z')][string]$AccountsService = "961699f8-680d-4fa0-88fc-9e7ddff7e2ac",
    [string]$AuthorityProfile = "",
    [string]$AccountOwner = "",
    [switch]$AcceptDefaultRegistrationParent,
    [switch]$NoBuild
)
$ErrorActionPreference = "Stop"
$repo = Split-Path $PSScriptRoot -Parent
function Assert-ServerPath([string]$Value) {
    if ($Value -cnotmatch '\A/[a-zA-Z0-9_./-]+\z' -or $Value -match '(^|/)\.\.(/|$)') {
        throw "Unsafe absolute server path: $Value"
    }
}
foreach ($path in @($ServerPublisher, $ServerRuntime, $ServerStore)) { Assert-ServerPath $path }
if ($ServerStore.TrimEnd('/') -eq '/') { throw "An application store root is required" }
Push-Location $repo
$exportedRegistration = ""
try {
    if ($RegistrationExporter) {
        if ($RegistrationConfigFile) { throw "Choose RegistrationConfigFile or RegistrationExporter" }
        if (!$AuthorityProfile -or !$AccountOwner -or !$env:SIMPLENOTE_PASSWORD) {
            throw "RegistrationExporter requires AuthorityProfile, AccountOwner and private SIMPLENOTE_PASSWORD environment"
        }
        $exporter = (Resolve-Path -LiteralPath $RegistrationExporter).Path
        $exportedRegistration = Join-Path ([IO.Path]::GetTempPath()) ("shared-editor-registration-" + [Guid]::NewGuid().ToString('N') + '.json')
        & $exporter $AccountsService ([IO.Path]::GetFullPath($AuthorityProfile)) shared-editor $AccountOwner registration-export $exportedRegistration
        if ($LASTEXITCODE) { throw "Authenticated registration metadata export failed" }
        $RegistrationConfigFile = $exportedRegistration
    }
    if (!$RegistrationConfigFile -and !$AcceptDefaultRegistrationParent) {
        throw "Choose authenticated registration metadata or explicit AcceptDefaultRegistrationParent for the documented public test parent"
    }
    if (!$NoBuild) { & "$PSScriptRoot/build_shared_editor.ps1" -BuildDirectory $BuildDirectory }
    $editor = (Resolve-Path -LiteralPath "$BuildDirectory/examples/shared_editor/windows/Debug").Path
    $native = (Resolve-Path -LiteralPath "$BuildDirectory/examples/shared_editor/Debug").Path
    $upload = [ordered]@{
        'shared_editor.exe' = (Join-Path $editor 'shared_editor.exe')
        'shared_editor_launcher.exe' = (Join-Path $native 'shared_editor_launcher.exe')
        'mark-r0.png' = (Join-Path $repo 'examples/shared_editor/assets/mark-r0.png')
        'mark-r2.png' = (Join-Path $repo 'examples/shared_editor/assets/mark-r2.png')
    }
    if ($Through -ge 2) { $upload['shared_editor_e1.exe'] = Join-Path $editor 'shared_editor_e1.exe' }
    if ($LinuxPublisherFile) { $upload['shared_editor_pack'] = $LinuxPublisherFile }
    if ($LinuxBuildDirectory) {
        $linuxRoot = (Resolve-Path -LiteralPath $LinuxBuildDirectory).Path
        $upload['linux-shared_editor'] = Join-Path $linuxRoot 'examples/shared_editor/linux/shared_editor'
        $upload['linux-shared_editor_launcher'] = Join-Path $linuxRoot 'examples/shared_editor/shared_editor_launcher'
        if ($Through -ge 2) { $upload['linux-shared_editor_e1'] = Join-Path $linuxRoot 'examples/shared_editor/linux/shared_editor_e1' }
    }
    if ($RegistrationConfigFile) { $upload['registration.json'] = $RegistrationConfigFile }
    foreach ($key in @($upload.Keys)) { $upload[$key] = (Resolve-Path -LiteralPath $upload[$key]).Path }
    $ssh = @('-o', 'BatchMode=yes', '-o', 'StrictHostKeyChecking=yes', '-o', 'ConnectTimeout=10')
    if ($IdentityFile) { $ssh += @('-o', 'IdentitiesOnly=yes', '-i', (Resolve-Path -LiteralPath $IdentityFile).Path) }
    $stage = [string](& ssh @ssh $Remote 'mktemp -d /tmp/apptraverse-editor.XXXXXXXXXX')
    if ($LASTEXITCODE -or $stage -cnotmatch '\A/tmp/apptraverse-editor\.[a-zA-Z0-9]{10}\z') {
        throw "Could not create an isolated server staging directory"
    }
    # Only these enumerated files beneath the verified mktemp root are removed.
    $remoteFiles = @($upload.Keys | ForEach-Object { "$stage/$_" })
    try {
        foreach ($key in $upload.Keys) {
            & scp @ssh $upload[$key] "${Remote}:$stage/$key"
            if ($LASTEXITCODE) { throw "Upload failed: $key" }
        }
        $files = $remoteFiles -join ' '
        $publisher = if ($LinuxPublisherFile) { "$stage/shared_editor_pack" } else { $ServerPublisher }
        $appRoot = "$($ServerStore.TrimEnd('/'))/apps/app-shared-editor"
        # Pack owns publisher.lock and publishes its native catalog last, after
        # immutable full/delta/resource/executable files. No service restart.
        $command = "set -eu; test -f $publisher; test -f $ServerRuntime/ld-linux-x86-64.so.2; "
        $command += "sudo -n chgrp -- apptraverse-lifecycle $stage $files; chmod 0750 -- $stage; chmod 0640 -- $files; "
        $command += "sudo -n -u apptraverse-lifecycle -- mkdir -p -- $appRoot; "
        $command += "sudo -n -u apptraverse-lifecycle -- flock --exclusive $appRoot/publish-staging.lock "
        $command += "$ServerRuntime/ld-linux-x86-64.so.2 --library-path $ServerRuntime $publisher "
        $command += "--store $ServerStore --assets $stage --through $Through "
        $command += "--windows-x64-launcher $stage/shared_editor_launcher.exe --windows-x64-e0 $stage/shared_editor.exe"
        if ($Through -ge 2) { $command += " --windows-x64-e1 $stage/shared_editor_e1.exe" }
        if ($LinuxBuildDirectory) {
            $command += " --linux-x64-launcher $stage/linux-shared_editor_launcher --linux-x64-e0 $stage/linux-shared_editor"
            if ($Through -ge 2) { $command += " --linux-x64-e1 $stage/linux-shared_editor_e1" }
        }
        if ($RegistrationConfigFile) { $command += " --registration-config $stage/registration.json" }
        & ssh @ssh $Remote $command
        if ($LASTEXITCODE) { throw "Service-side shared editor publication failed" }
        Write-Host "Published shared-editor R0..R$Through to the running lifecycle service store."
        Write-Host "Transport: SSH upload + Linux native pack; clients retrieve components through the existing Aether read protocol."
    } finally {
        $files = $remoteFiles -join ' '
        & ssh @ssh $Remote "rm -f -- $files && rmdir -- $stage"
        if ($LASTEXITCODE) { Write-Warning "Could not remove the enumerated staging files in $stage" }
    }
} finally {
    if ($exportedRegistration -and (Test-Path -LiteralPath $exportedRegistration -PathType Leaf)) {
        Remove-Item -LiteralPath $exportedRegistration
    }
    Pop-Location
}

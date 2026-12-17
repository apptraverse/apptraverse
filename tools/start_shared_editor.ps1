param(
    [Parameter(Mandatory)][string]$Store,
    [Parameter(Mandatory)][string]$Installation,
    [Parameter(Mandatory)][string]$Profile,
    [ValidateRange(0, 2)][int]$Release = 0,
    [string]$Name = "Windows",
    [string]$Provider = "",
    [switch]$UseRemoteProvider,
    [string]$AccountsService = "",
    [string]$GooglePython = "",
    [string]$GoogleHelper = "",
    [string]$MailboxService = "",
    [switch]$Joiner,
    [string]$GoogleCredentials = ""
)
$ErrorActionPreference = "Stop"
$storePath = (Resolve-Path -LiteralPath $Store).Path
$image = Join-Path $storePath "apps/app-shared-editor/images/R$Release"
$launcher = Join-Path $image "windows-x64/shared_editor_launcher.exe"
if (!(Test-Path -LiteralPath $launcher -PathType Leaf)) { throw "Packaged launcher is absent: $launcher" }
$arguments = @('--app', 'shared-editor', '--install', [IO.Path]::GetFullPath($Installation),
    '--profile', [IO.Path]::GetFullPath($Profile), '--image', $image, '--name', $Name)
if ($Joiner) { $arguments += '--client' }
if (!$UseRemoteProvider -and !$Provider) { $arguments += @('--store', $storePath) }
if ($Provider) { $arguments += @('--provider', $Provider) }
if ($AccountsService) { $arguments += @('--accounts-service', $AccountsService) }
if ($MailboxService) { $arguments += @('--mailbox-service', $MailboxService) }
if ($GoogleHelper -and !$GooglePython) {
    throw "-GoogleHelper requires -GooglePython."
}
if ($GooglePython) {
    if (!$GoogleHelper) {
        $GoogleHelper = Join-Path $PSScriptRoot '../services/shared_editor_accounts/google_login.py'
    }
    $arguments += @('--google-python', (Resolve-Path -LiteralPath $GooglePython).Path,
        '--google-helper', (Resolve-Path -LiteralPath $GoogleHelper).Path)
}
# This is the interactive product launcher, with its actual health/rollback
# protocol. It preserves the supplied profile and installation on exit.
$previousGoogleCredentials = $env:APPTRAVERSE_EDITOR_GOOGLE_CREDENTIALS
try {
    if ($GoogleCredentials) {
        $env:APPTRAVERSE_EDITOR_GOOGLE_CREDENTIALS = (Resolve-Path -LiteralPath $GoogleCredentials).Path
    }
    & $launcher @arguments
    if ($LASTEXITCODE) { throw "Shared editor launcher exited $LASTEXITCODE" }
} finally {
    if ($GoogleCredentials) { $env:APPTRAVERSE_EDITOR_GOOGLE_CREDENTIALS = $previousGoogleCredentials }
}

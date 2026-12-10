param([Parameter(Mandatory=$true)][string]$Executable)
$ErrorActionPreference = 'Stop'
$executablePath = (Resolve-Path -LiteralPath $Executable).Path
$temporaryRoot = [IO.Path]::GetFullPath([IO.Path]::GetTempPath()).TrimEnd([IO.Path]::DirectorySeparatorChar)
$directory = Join-Path $temporaryRoot ('apptraverse-authority-input-' + [guid]::NewGuid())
[IO.Directory]::CreateDirectory($directory) | Out-Null
$secret = 'ISOLATED_AUTHORITY_PASSWORD_NEVER_PRINTED'
function Invoke-IsolatedCli([string]$Arguments, [string]$InputValue = '', [int]$ExpectedExit = 0) {
  $start = New-Object Diagnostics.ProcessStartInfo
  $start.FileName = $executablePath
  $start.Arguments = $Arguments
  $start.UseShellExecute = $false
  $start.CreateNoWindow = $true
  $start.RedirectStandardInput = $true
  $start.RedirectStandardOutput = $true
  $start.RedirectStandardError = $true
  # Isolate this test from a caller's real compatibility credential.
  [void]$start.EnvironmentVariables.Remove('SIMPLENOTE_PASSWORD')
  $process = [Diagnostics.Process]::Start($start)
  $process.StandardInput.Write($InputValue)
  $process.StandardInput.Close()
  $stdout = $process.StandardOutput.ReadToEnd()
  $stderr = $process.StandardError.ReadToEnd()
  $process.WaitForExit()
  $exitCode = $process.ExitCode
  $process.Dispose()
  if ($exitCode -ne $ExpectedExit -or ($stdout + $stderr).Contains($secret)) {
    throw 'CLI exit code or private-output validation failed'
  }
  if ($Arguments.Contains('--check-private-input') -and $ExpectedExit -eq 0 -and
      ($stdout.Trim() -ne 'PRIVATE_INPUT_PASS' -or $stderr)) {
    throw 'Private input did not complete locally'
  }
  return $stdout
}
try {
  $help = Invoke-IsolatedCli '--help'
  foreach ($command in @('distribution-publish', 'distribution-manifest', 'distribution-select',
                         'distribution-rollback', 'google-set', 'registration-set', '--password-file', '--password-stdin')) {
    if (-not $help.Contains($command)) { throw 'Required native CLI command absent from help' }
  }
  $privateFile = Join-Path $directory 'password.txt'
  [IO.File]::WriteAllText($privateFile, $secret)
  $owner = [Security.Principal.WindowsIdentity]::GetCurrent().User
  $acl = New-Object Security.AccessControl.FileSecurity
  $acl.SetOwner($owner)
  $acl.SetAccessRuleProtection($true, $false)
  $acl.AddAccessRule((New-Object Security.AccessControl.FileSystemAccessRule($owner, 'FullControl', 'Allow')))
  Set-Acl -LiteralPath $privateFile -AclObject $acl
  [void](Invoke-IsolatedCli "--password-file `"$privateFile`" --check-private-input")
  [void](Invoke-IsolatedCli '--password-stdin --check-private-input' ($secret + "`n"))
  [void](Invoke-IsolatedCli '--password-stdin --check-private-input' '' 3)
  [void](Invoke-IsolatedCli "--password-file `"$privateFile`" --password-stdin --check-private-input" '' 2)
  & icacls.exe $privateFile /grant '*S-1-1-0:R' | Out-Null
  if ($LASTEXITCODE -ne 0) { throw 'Unsafe ACL fixture setup failed' }
  [void](Invoke-IsolatedCli "--password-file `"$privateFile`" --check-private-input" '' 3)
  Write-Output 'PASS Windows native authority CLI distribution help, owner-only file/stdin, unsafe ACL/empty/conflicting input rejection and redacted output'
} finally {
  $resolved = [IO.Path]::GetFullPath($directory)
  if ([IO.Path]::GetDirectoryName($resolved) -ne $temporaryRoot -or
      -not [IO.Path]::GetFileName($resolved).StartsWith('apptraverse-authority-input-')) {
    throw 'Unsafe temporary directory'
  }
  Remove-Item -LiteralPath $resolved -Recurse -Force
}

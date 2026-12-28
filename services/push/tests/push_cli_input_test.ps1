param([Parameter(Mandatory=$true)][string]$Executable)
$ErrorActionPreference='Stop'
$executablePath=(Resolve-Path -LiteralPath $Executable).Path
$temporaryRoot=[IO.Path]::GetFullPath([IO.Path]::GetTempPath()).TrimEnd([IO.Path]::DirectorySeparatorChar)
$directory=Join-Path $temporaryRoot ('apptraverse-push-input-'+[guid]::NewGuid().ToString())
[IO.Directory]::CreateDirectory($directory) | Out-Null
try {
  $privateFile=Join-Path $directory 'credential.json'
  $secret='{"private_key":"LOCAL_TEST_SENTINEL_NEVER_PRINTED"}'
  [IO.File]::WriteAllText($privateFile,$secret)
  $owner=[Security.Principal.WindowsIdentity]::GetCurrent().User
  $acl=New-Object Security.AccessControl.FileSecurity
  $acl.SetOwner($owner)
  $acl.SetAccessRuleProtection($true,$false)
  $acl.AddAccessRule((New-Object Security.AccessControl.FileSystemAccessRule($owner,'FullControl','Allow')))
  Set-Acl -LiteralPath $privateFile -AclObject $acl
  $output=& $executablePath --operation check-input --input-file $privateFile 2>&1
  if($LASTEXITCODE -ne 0 -or "$output" -ne 'INPUT_READ_PASS'){throw 'Detached input failed'}
  $start=New-Object Diagnostics.ProcessStartInfo
  $start.FileName=$executablePath
  $start.Arguments='--operation check-input --input-stdin'
  $start.UseShellExecute=$false
  $start.CreateNoWindow=$true
  $start.RedirectStandardInput=$true
  $start.RedirectStandardOutput=$true
  $start.RedirectStandardError=$true
  $process=[Diagnostics.Process]::Start($start)
  $process.StandardInput.Write($secret)
  $process.StandardInput.Close()
  $stdout=$process.StandardOutput.ReadToEnd()
  $stderr=$process.StandardError.ReadToEnd()
  $process.WaitForExit()
  if($process.ExitCode -ne 0 -or $stdout.Trim() -ne 'INPUT_READ_PASS' -or $stderr){throw 'Stdin input failed'}
  $process.Dispose()
  # Publicly readable private input must fail without revealing a byte.
  & icacls.exe $privateFile /grant '*S-1-1-0:R' | Out-Null
  if($LASTEXITCODE -ne 0){throw 'Cannot prepare unsafe-file fixture'}
  $output=& $executablePath --operation check-input --input-file $privateFile 2>&1
  if($LASTEXITCODE -ne 3 -or "$output" -match 'SENTINEL|private_key'){throw 'Unsafe input not rejected'}
  Write-Output 'PASS native CLI private detached file, stdin, unsafe ACL rejection and redacted output'
} finally {
  $resolved=[IO.Path]::GetFullPath($directory)
  if([IO.Path]::GetDirectoryName($resolved) -ne $temporaryRoot -or -not [IO.Path]::GetFileName($resolved).StartsWith('apptraverse-push-input-')){throw 'Unsafe temporary directory'}
  Remove-Item -LiteralPath $resolved -Recurse -Force
}

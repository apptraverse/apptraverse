param(
    [string]$BuildDirectory = "build/shared-editor-network",
    [string]$Cache = "C:/cpm",
    [ValidateRange(1, 16)][int]$Parallel = 2
)
$ErrorActionPreference = "Stop"
$repo = Split-Path $PSScriptRoot -Parent
Push-Location $repo
try {
    & cmake -S . -B $BuildDirectory -G "Visual Studio 17 2022" -A x64 `
        -DCMAKE_CONFIGURATION_TYPES=Debug -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDebug `
        -DAPPTRAVERSE_BUILD_EXAMPLES=OFF -DAPPTRAVERSE_BUILD_SHARED_EDITOR=ON `
        -DAPPTRAVERSE_BUILD_AETHER_LINK=ON -DBUILD_TESTING=ON "-DCPM_SOURCE_CACHE=$Cache"
    if ($LASTEXITCODE) { throw "Shared editor configure failed" }
    & cmake --build $BuildDirectory --config Debug --target shared_editor shared_editor_e1 shared_editor_bitmap_cache_e0 shared_editor_bitmap_cache_e1 shared_editor_pack shared_editor_launcher shared_editor_push_cli shared_editor_authority_cli apptraverse_shared_editor_release_test --parallel $Parallel
    if ($LASTEXITCODE) { throw "Shared editor incremental Debug build failed" }
    & ctest --test-dir $BuildDirectory -C Debug -R '^apptraverse_shared_editor_release_test$' --output-on-failure
    if ($LASTEXITCODE) { throw "Native release acceptance failed" }
    $dumpbin = Get-Command dumpbin.exe -ErrorAction SilentlyContinue
    $inspector = if ($dumpbin) { $dumpbin.Source } else { "" }
    if (!$inspector) {
        $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
        if (Test-Path -LiteralPath $vswhere) {
            $inspector = @(& $vswhere -latest -products '*' -find 'VC/Tools/MSVC/*/bin/Hostx64/x64/dumpbin.exe' | Sort-Object -Descending | Select-Object -First 1)[0]
        }
    }
    if (!$inspector) { throw "dumpbin is required to verify packaged executables have no Debug CRT DLL dependency" }
    $binaries = @("examples/shared_editor/windows/Debug/shared_editor.exe", "examples/shared_editor/windows/Debug/shared_editor_e1.exe",
        "examples/shared_editor/Debug/shared_editor_launcher.exe", "examples/shared_editor/cache-e0/Debug/shared_editor_bitmap_cache.exe",
        "examples/shared_editor/cache-e1/Debug/shared_editor_bitmap_cache.exe")
    foreach ($binary in $binaries) {
        $dependencies = & $inspector /dependents (Join-Path $BuildDirectory $binary)
        if ($LASTEXITCODE) { throw "Could not inspect $binary" }
        if (($dependencies -join "`n") -match '(?im)^\s*(?:MSVCP\d+(?:_\d+)?D|VCRUNTIME\d+(?:_\d+)?D|ucrtbased)\.dll\s*$') {
            throw "Packaged executable imports a Debug CRT DLL: $binary"
        }
        Write-Host "CRT dependency check PASS: $binary"
    }
} finally { Pop-Location }

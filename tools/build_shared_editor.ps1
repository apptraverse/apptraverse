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
    & cmake --build $BuildDirectory --config Debug --target shared_editor shared_editor_e1 shared_editor_pack shared_editor_launcher apptraverse_shared_editor_release_test --parallel $Parallel
    if ($LASTEXITCODE) { throw "Shared editor incremental Debug build failed" }
    & ctest --test-dir $BuildDirectory -C Debug -R '^apptraverse_shared_editor_release_test$' --output-on-failure
    if ($LASTEXITCODE) { throw "Native release acceptance failed" }
} finally { Pop-Location }

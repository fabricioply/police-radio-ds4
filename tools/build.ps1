param([ValidateSet('Debug','Release')][string]$Configuration = 'Release')
$ErrorActionPreference = 'Stop'
$sourceRoot = Split-Path -Parent $PSScriptRoot
$vswherePath = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$cmakePath = $null
if (Test-Path -LiteralPath $vswherePath) {
    $candidates = @(& $vswherePath -products '*' -find 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe')
    if ($candidates.Count -gt 0) { $cmakePath = $candidates[0] }
}
if (-not $cmakePath) {
    $command = Get-Command cmake -ErrorAction SilentlyContinue
    if ($command) { $cmakePath = $command.Source }
}
if (-not $cmakePath) { throw 'CMake not found. Install Visual Studio Build Tools with C++ and CMake.' }
$buildRoot = Join-Path $sourceRoot 'build'
& $cmakePath -S $sourceRoot -B $buildRoot -G 'Visual Studio 17 2022' -A x64
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed' }
& $cmakePath --build $buildRoot --config $Configuration
if ($LASTEXITCODE -ne 0) { throw 'Compilation failed' }
$nativeOutput=Join-Path $buildRoot 'native'
& dotnet publish (Join-Path $sourceRoot 'native-audio\Ds4NativeAudio.csproj') -c $Configuration -r win-x64 --self-contained true -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true -o $nativeOutput --nologo -v quiet
if($LASTEXITCODE-ne0){throw 'Native audio publish failed'}
$nativeExe=Join-Path $nativeOutput 'ds4-native-audio.exe'
& $nativeExe --self-test
if($LASTEXITCODE-ne0){throw 'Native audio tests failed'}
$layoutPath=Join-Path $buildRoot 'native-layout.json'
& (Join-Path $buildRoot ($Configuration+'\ds4-shared-layout.exe')) | Set-Content -LiteralPath $layoutPath -Encoding UTF8
if($LASTEXITCODE-ne0){throw 'Cannot export shared memory layout'}
& $nativeExe --verify-abi $layoutPath
if($LASTEXITCODE-ne0){throw 'C++/native IPC ABI check failed'}
& (Join-Path $PSScriptRoot 'build-setup.ps1')
$ctestPath = Join-Path (Split-Path -Parent $cmakePath) 'ctest.exe'
& $ctestPath --test-dir $buildRoot -C $Configuration --output-on-failure
if ($LASTEXITCODE -ne 0) { throw 'Tests failed' }

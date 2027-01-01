param([string]$Ndk = $env:ANDROID_NDK_HOME)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (-not $Ndk -or -not (Test-Path "$Ndk/build/cmake/android.toolchain.cmake")) {
    throw 'Android NDK not found. Set ANDROID_NDK_HOME or pass -Ndk <folder>.'
}
if (-not (Test-Path "$root/extern/libsl2.so")) { throw 'Run scripts/setup.ps1 first.' }
cmake -S $root -B "$root/build" -G Ninja -DCMAKE_BUILD_TYPE=Release `
    "-DCMAKE_TOOLCHAIN_FILE=$Ndk/build/cmake/android.toolchain.cmake" `
    -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-29 -DANDROID_STL=c++_static
if ($LASTEXITCODE) { exit $LASTEXITCODE }
cmake --build "$root/build"
exit $LASTEXITCODE

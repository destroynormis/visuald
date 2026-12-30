# Run in a child PowerShell process to keep compiler settings local.
param(
    [string]$BuildDir = "build-win",
    [ValidateSet("Debug","Release")][string]$Config = "Release",
    [switch]$Shared
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
if (-not [IO.Path]::IsPathRooted($BuildDir)) {
    $BuildDir = Join-Path $root $BuildDir
}
$compiler = (Get-Command gcc.exe -CommandType Application | Select-Object -First 1).Source
$bin = Split-Path -Parent $compiler
$lib = Join-Path $bin "..\x86_64-w64-mingw32\lib"
# WinLibs GCC 16 may split default-manifest.o's path when the profile has spaces.
if ($bin.Contains(" ") -and (Test-Path (Join-Path $lib "default-manifest.o"))) {
    $short = (New-Object -ComObject Scripting.FileSystemObject).GetFolder($bin).ShortPath
    if ($short.Contains(" ")) { throw "Use a WinLibs location without spaces." }
    $libPath = $short.Replace('\','/') + "/../x86_64-w64-mingw32/lib/"
    $env:LDFLAGS = "-B$libPath " + $env:LDFLAGS
    $bin = $short
}
$env:CC = Join-Path $bin "gcc.exe"
$env:CXX = Join-Path $bin "g++.exe"
$mode = if ($Shared) { "ON" } else { "OFF" }
cmake -S $root -B $BuildDir -G Ninja "-DCMAKE_BUILD_TYPE=$Config" "-DBUILD_SHARED_LIBS=$mode"
if ($LASTEXITCODE) { exit $LASTEXITCODE }
cmake --build $BuildDir --parallel
if ($LASTEXITCODE) { exit $LASTEXITCODE }
ctest --test-dir $BuildDir --output-on-failure
exit $LASTEXITCODE

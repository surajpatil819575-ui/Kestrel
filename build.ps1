param(
    [ValidateSet("release", "stats", "debug", "all")]
    [string]$Mode = "release",
    [switch]$Test
)

$ErrorActionPreference = "Stop"

$vsRoot = "C:\Program Files\Microsoft Visual Studio\18\Community"
$vcvars = "$vsRoot\VC\Auxiliary\Build\vcvars64.bat"
$cmake  = "$vsRoot\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$ninja  = "$vsRoot\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"

if (-not (Get-Command cl -ErrorAction SilentlyContinue)) {
    if (Test-Path $vcvars) {
        # Import MSVC x64 environment variables into PowerShell
        $envOut = cmd /c "`"$vcvars`" >nul 2>&1 && set"
        foreach ($line in $envOut) {
            if ($line -match "^([^=]+)=(.*)$") {
                [System.Environment]::SetEnvironmentVariable($matches[1], $matches[2], "Process")
            }
        }
    }
}

$cmakeCmd = if (Get-Command cmake -ErrorAction SilentlyContinue) { "cmake" } else { $cmake }
$ninjaCmd = if (Get-Command ninja -ErrorAction SilentlyContinue) { "ninja" } else { $ninja }

function Build-Target([string]$buildDir, [string]$buildType, [string]$statsFlag) {
    Write-Host "=== Configuring $buildDir ($buildType, KESTREL_STATS=$statsFlag) ==="
    & $cmakeCmd -S $PSScriptRoot -B "$PSScriptRoot\$buildDir" -G Ninja `
        "-DCMAKE_MAKE_PROGRAM=$ninjaCmd" `
        "-DCMAKE_BUILD_TYPE=$buildType" `
        "-DKESTREL_STATS=$statsFlag"
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    Write-Host "=== Building $buildDir ==="
    & $cmakeCmd --build "$PSScriptRoot\$buildDir"
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    if ($Test) {
        Write-Host "=== Running tests in $buildDir ==="
        & "$PSScriptRoot\$buildDir\kestrel_tests.exe"
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
}

if ($Mode -eq "release" -or $Mode -eq "all") {
    Build-Target "build\release" "Release" "OFF"
}
if ($Mode -eq "stats" -or $Mode -eq "all") {
    Build-Target "build\stats" "RelWithDebInfo" "ON"
}
if ($Mode -eq "debug") {
    Build-Target "build\debug" "Debug" "ON"
}

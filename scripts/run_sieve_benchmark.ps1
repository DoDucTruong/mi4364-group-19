<#
.SYNOPSIS
Build, run and plot the Sieve benchmark matrix.
#>
param(
    [string[]]$Sizes = @("100000000", "1000000000", "10000000000"),
    [string]$BasicMaxN = "100000000",
    [string[]]$SegmentBytes = @("32768", "262144", "2097152", "8388608"),
    [string[]]$Threads = @("1", "2", "4", "8"),
    [string[]]$Schedules = @("static_block", "static_cyclic", "dynamic"),
    [string[]]$Chunks = @("1", "4", "16"),
    [int]$Trials = 5,
    [int]$TargetMilliseconds = 100,
    [string]$OutputPath = "results\sieve.csv",
    [string]$PlotDirectory = "results\plots\sieve",
    [string]$EnvironmentPath = "results\environment_sieve.json",
    [string]$BuildDirectory = "build",
    [string]$BuildConfig = "Release",
    [string]$PythonExecutable = "python",
    [switch]$SkipBuild,
    [switch]$SkipSegmented,
    [switch]$SkipEnvironment
)

$ErrorActionPreference = "Stop"
$repositoryRoot = Split-Path -Parent $PSScriptRoot
Set-Location -LiteralPath $repositoryRoot

if (-not $SkipBuild) {
    & cmake -S . -B $BuildDirectory -DCMAKE_BUILD_TYPE=$BuildConfig
    if ($LASTEXITCODE -ne 0) {
        throw "CMake configure failed with exit code $LASTEXITCODE."
    }

    & cmake --build $BuildDirectory --config $BuildConfig --target bench_sieve
    if ($LASTEXITCODE -ne 0) {
        throw "Building bench_sieve failed with exit code $LASTEXITCODE."
    }
}

$benchmarkExecutable = Join-Path $BuildDirectory (
    Join-Path $BuildConfig "bench_sieve.exe"
)
if (-not (Test-Path -LiteralPath $benchmarkExecutable)) {
    $singleConfigExecutable = Join-Path $BuildDirectory "bench_sieve.exe"
    if (Test-Path -LiteralPath $singleConfigExecutable) {
        $benchmarkExecutable = $singleConfigExecutable
    }
}
if (-not (Test-Path -LiteralPath $benchmarkExecutable)) {
    throw "Benchmark executable not found: $benchmarkExecutable"
}

$benchmarkArguments = @(
    "--sizes", ($Sizes -join ","),
    "--basic-max-n", $BasicMaxN,
    "--segment-bytes", ($SegmentBytes -join ","),
    "--threads", ($Threads -join ","),
    "--schedules", ($Schedules -join ","),
    "--chunks", ($Chunks -join ","),
    "--trials", "$Trials",
    "--target-ms", "$TargetMilliseconds",
    "--output", $OutputPath
)
if ($SkipSegmented) { $benchmarkArguments += "--skip-segmented" }

& $benchmarkExecutable @benchmarkArguments
if ($LASTEXITCODE -ne 0) {
    throw "Sieve benchmark failed with exit code $LASTEXITCODE."
}

if (-not $SkipEnvironment) {
    $captureArgs = @{
        OutputPath = $EnvironmentPath
        BuildDirectory = $BuildDirectory
        BuildConfig = $BuildConfig
        BenchmarkExecutable = $benchmarkExecutable
    }
    $cxxFile = Get-ChildItem -Path (Join-Path $BuildDirectory "CMakeFiles") `
        -Filter "CMakeCXXCompiler.cmake" -Recurse -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($cxxFile -and (Get-Content -LiteralPath $cxxFile.FullName -Raw) -match 'set\(CMAKE_CXX_COMPILER\s+"([^"]+)"\)') {
        $captureArgs.Compiler = $Matches[1]
    }
    & (Join-Path $PSScriptRoot "capture_environment.ps1") @captureArgs
    if ($LASTEXITCODE -ne 0) {
        throw "Capturing environment metadata failed with exit code $LASTEXITCODE."
    }
}

& $PythonExecutable (Join-Path $PSScriptRoot "plot_sieve.py") `
    --input $OutputPath `
    --output-dir $PlotDirectory
if ($LASTEXITCODE -ne 0) {
    throw "Plotting Sieve results failed with exit code $LASTEXITCODE."
}

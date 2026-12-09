<#
.SYNOPSIS
Ghi thông tin cấu hình máy, trình biên dịch và OpenMP vào tệp JSON.
#>
param(
    [string]$OutputPath = "results\environment.json",
    [string]$BuildDirectory = "build",
    [string]$BuildConfig = "Release",
    [string]$Compiler = "g++",
    [string]$CompilerFlags = "",
    [string]$BenchmarkExecutable = "",
    [string]$OpenMPRuntimeLibraryPath = ""
)

$ErrorActionPreference = "Stop"

$cpu = Get-CimInstance Win32_Processor | Select-Object -First 1
$computer = Get-CimInstance Win32_ComputerSystem
$os = Get-CimInstance Win32_OperatingSystem
$buildType = $BuildConfig
$generator = "unknown"
$resolvedCompiler = $Compiler
$configuredFlags = $CompilerFlags
$baseFlags = ""
$cmakeVersion = "not found"
$configFlagPattern = '^CMAKE_CXX_FLAGS_' +
    [regex]::Escape($BuildConfig.ToUpperInvariant()) + ':STRING=(.*)$'
$cachePath = Join-Path $BuildDirectory "CMakeCache.txt"

if (Test-Path -LiteralPath $cachePath) {
    $cache = Get-Content -LiteralPath $cachePath
    foreach ($line in $cache) {
        if ($line -match '^CMAKE_BUILD_TYPE:STRING=(.*)$') {
            if ($Matches[1]) { $buildType = $Matches[1] }
        } elseif ($line -match '^CMAKE_GENERATOR:INTERNAL=(.*)$') {
            if ($Matches[1]) { $generator = $Matches[1] }
        } elseif ($line -match '^CMAKE_CXX_COMPILER:FILEPATH=(.*)$') {
            if ($Matches[1]) { $resolvedCompiler = $Matches[1] }
        } elseif ($line -match $configFlagPattern) {
            if ($Matches[1]) { $configuredFlags = $Matches[1] }
        } elseif ($line -match '^CMAKE_CXX_FLAGS:STRING=(.*)$') {
            $baseFlags = $Matches[1]
        }
    }
}

$compilerCommand = Get-Command $resolvedCompiler -ErrorAction SilentlyContinue
if (-not $compilerCommand -and (Test-Path -LiteralPath $resolvedCompiler)) {
    $compilerPath = (Resolve-Path -LiteralPath $resolvedCompiler).Path
} elseif ($compilerCommand) {
    $compilerPath = $compilerCommand.Source
} else {
    throw "Cannot find compiler '$resolvedCompiler'. Pass -Compiler or configure CMake first."
}

$compilerName = [IO.Path]::GetFileName($compilerPath)
if ($compilerName -match '^(cl|cl\.exe)$') {
    $versionOutput = & $env:ComSpec /d /c ('"' + $compilerPath + '" /Bv /? 2>&1')
    $versionExitCode = $LASTEXITCODE
    if ($versionExitCode -ne 0 -or -not $versionOutput) {
        throw "Failed to query compiler version from '$compilerPath'."
    }
    $compilerVersion = ($versionOutput | Select-Object -First 1).Trim()
} else {
    $compilerVersion = (& $compilerPath --version 2>&1 | Out-String).Trim()
}
$cmakeCommand = Get-Command cmake -ErrorAction SilentlyContinue
if ($cmakeCommand) {
    $cmakeVersion = (& $cmakeCommand.Source --version 2>&1 |
        Select-Object -First 1)
}

$openMpMetadata = $null
if ($BenchmarkExecutable) {
    if (-not (Test-Path -LiteralPath $BenchmarkExecutable)) {
        throw "Benchmark executable not found: $BenchmarkExecutable"
    }
    $metadataOutput = & $BenchmarkExecutable --metadata
    if ($LASTEXITCODE -ne 0) {
        throw "Benchmark executable failed to report compiler/OpenMP metadata."
    }
    $openMpMetadata = $metadataOutput | ConvertFrom-Json
}

$openMpRuntimeVersion = $null
$resolvedOpenMPRuntime = $OpenMPRuntimeLibraryPath
if (-not $resolvedOpenMPRuntime -and
    $openMpMetadata -and $openMpMetadata.compiler -like "GCC*") {
    $runtimeCandidate = (& $compilerPath "-print-file-name=libgomp-1.dll" |
        Out-String).Trim()
    if ($runtimeCandidate -and
        (Test-Path -LiteralPath $runtimeCandidate)) {
        $resolvedOpenMPRuntime =
            (Resolve-Path -LiteralPath $runtimeCandidate).Path
    } else {
        $compilerDirectory = Split-Path -Parent $compilerPath
        $runtimeCandidate =
            Join-Path $compilerDirectory "libgomp-1.dll"
        if (Test-Path -LiteralPath $runtimeCandidate) {
            $resolvedOpenMPRuntime =
                (Resolve-Path -LiteralPath $runtimeCandidate).Path
        }
    }
}

$openMpRuntimePackage = $null
if ($resolvedOpenMPRuntime) {
    if (-not (Test-Path -LiteralPath $resolvedOpenMPRuntime)) {
        throw "OpenMP runtime library not found: $resolvedOpenMPRuntime"
    }
    $runtimeFile = Get-Item -LiteralPath $resolvedOpenMPRuntime
    $openMpRuntimeVersion = $runtimeFile.VersionInfo.ProductVersion
    if (-not $openMpRuntimeVersion) {
        $openMpRuntimeVersion = $runtimeFile.VersionInfo.FileVersion
    }
    if (-not $openMpRuntimeVersion) {
        $openMpRuntimeVersion = "version metadata unavailable"
    }

    $pacman = Get-Command pacman -ErrorAction SilentlyContinue
    if ($pacman -and $resolvedOpenMPRuntime -like "*\ucrt64\*") {
        $packageVersion = (& $pacman.Source -Q mingw-w64-ucrt-x86_64-libgomp 2>$null |
            Out-String).Trim()
        if ($LASTEXITCODE -eq 0 -and $packageVersion) {
            $openMpRuntimePackage = $packageVersion
        }
    }
}

$cacheMemory = Get-CimInstance Win32_CacheMemory |
    Select-Object Level, InstalledSize, MaxCacheSize
$environment = [ordered]@{
    captured_at = (Get-Date).ToString("o")
    cpu = $cpu.Name.Trim()
    physical_cores = $cpu.NumberOfCores
    logical_processors = $cpu.NumberOfLogicalProcessors
    l2_cache_kb = $cpu.L2CacheSize
    l3_cache_kb = $cpu.L3CacheSize
    cache_devices = @($cacheMemory)
    ram_bytes = [uint64]$computer.TotalPhysicalMemory
    operating_system = $os.Caption
    os_version = $os.Version
    compiler_path = $compilerPath
    compiler_version = $compilerVersion
    cmake_version = $cmakeVersion
    build_directory = $BuildDirectory
    build_type = $buildType
    generator = $generator
    compiler_flags = $baseFlags
    build_type_flags = $configuredFlags
    benchmark_compiler_openmp_metadata = $openMpMetadata
    openmp_runtime_library = $resolvedOpenMPRuntime
    openmp_runtime_version = $openMpRuntimeVersion
    openmp_runtime_package = $openMpRuntimePackage
}

$parent = Split-Path -Parent $OutputPath
if ($parent -and -not (Test-Path -LiteralPath $parent)) {
    New-Item -ItemType Directory -Path $parent -Force | Out-Null
}
$environment | ConvertTo-Json -Depth 6 |
    Set-Content -LiteralPath $OutputPath -Encoding UTF8
Write-Output "Environment updated: $OutputPath"

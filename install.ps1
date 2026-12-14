<#
.SYNOPSIS
  Build and install Vellum UI on Windows.

.DESCRIPTION
  Installs public headers, static libraries and metadata into a prefix.
  The script prefers CMake (which builds the full optional stack) and falls
  back to a direct compiler build of the core and asset libraries when CMake
  is unavailable.

  Toolchains:
    * MSVC       - cl.exe / lib.exe (run from a Developer PowerShell)
    * MinGW-w64  - gcc.exe / ar.exe (MSYS2, winlibs, or x86_64-w64-mingw32-*)
    * CMake      - any generator CMake can configure

.PARAMETER Prefix
  Install prefix. Defaults to $env:LOCALAPPDATA\Vellum.

.PARAMETER Components
  Comma-separated list: core, assets, cairo, gl, platform, all.
  Default: core,assets. Core is always installed.

.PARAMETER BuildDir
  Build directory. Defaults to <repo>\build-windows.

.PARAMETER Jobs
  Parallel build jobs. 0 lets the toolchain decide.

.PARAMETER Toolchain
  Auto, CMake, MSVC or MinGW. Default: Auto.

.PARAMETER NoBuild
  Install existing artifacts without building.

.PARAMETER DryRun
  Print commands without changing files.

.EXAMPLE
  .\install.ps1 -Prefix "$env:LOCALAPPDATA\Vellum"

.EXAMPLE
  .\install.ps1 -Prefix C:\Vellum -Components all -Toolchain MinGW

.EXAMPLE
  .\install.ps1 -Prefix C:\Vellum -Components core -Toolchain MSVC
#>
[CmdletBinding()]
param(
    [string]$Prefix = "$env:LOCALAPPDATA\Vellum",
    [string]$Components = "core,assets",
    [string]$BuildDir = "",
    [int]$Jobs = 0,
    [ValidateSet("Auto", "CMake", "MSVC", "MinGW")]
    [string]$Toolchain = "Auto",
    [switch]$NoBuild,
    [switch]$DryRun
)

$ErrorActionPreference = "Stop"

$Root = $PSScriptRoot
if (-not $Prefix -or $Prefix.Trim() -eq "") {
    Write-Host "  error: -Prefix must not be empty" -ForegroundColor Red
    exit 2
}
if (-not $BuildDir -or $BuildDir.Trim() -eq "") {
    $BuildDir = Join-Path $Root "build-windows"
}
$BuildDir = [IO.Path]::GetFullPath($BuildDir)
$Prefix = [IO.Path]::GetFullPath($Prefix).TrimEnd('\')

function Write-Step([string]$Message) {
    Write-Host "  $Message"
}

function Write-Warn([string]$Message) {
    Write-Host "  warning: $Message" -ForegroundColor Yellow
}

function Fail([string]$Message) {
    Write-Host "  error: $Message" -ForegroundColor Red
    exit 1
}

function Invoke-Tool {
    param(
        [Parameter(Mandatory = $true)][string]$Exe,
        [string[]]$Arguments = @(),
        [string]$WorkingDirectory = $Root
    )
    $display = "$Exe $($Arguments -join ' ')"
    if ($DryRun) {
        Write-Host "  [dry-run] $display"
        return
    }
    Push-Location $WorkingDirectory
    try {
        & $Exe @Arguments
        if ($LASTEXITCODE -ne 0) {
            throw "command failed with exit code $($LASTEXITCODE): $display"
        }
    }
    finally {
        Pop-Location
    }
}

function Find-Tool([string[]]$Names) {
    foreach ($name in $Names) {
        $cmd = Get-Command $name -ErrorAction SilentlyContinue
        if ($cmd) { return $cmd.Source }
    }
    return $null
}

function New-Directory([string]$Path) {
    if ($DryRun) {
        Write-Host "  [dry-run] mkdir $Path"
        return
    }
    New-Item -ItemType Directory -Force -Path $Path | Out-Null
}

function Copy-InstalledFile([string]$Source, [string]$DestinationRelative) {
    $dest = Join-Path $Prefix $DestinationRelative
    if (-not (Test-Path $Source)) {
        Fail "missing build artifact: $Source"
    }
    New-Directory (Split-Path $dest -Parent)
    if ($DryRun) {
        Write-Host "  [dry-run] copy $Source -> $dest"
        return
    }
    Copy-Item -Force $Source $dest
}

# ---------------------------------------------------------------------------
# Component parsing
# ---------------------------------------------------------------------------

$ComponentList = @()
foreach ($raw in ($Components -split ",")) {
    $c = $raw.Trim().ToLowerInvariant()
    if ($c -eq "") { continue }
    switch ($c) {
        "all" { $ComponentList += @("core", "assets", "cairo", "gl", "platform") }
        default { $ComponentList += $c }
    }
}
if ($ComponentList.Count -eq 0) { $ComponentList = @("core") }
if (-not ($ComponentList -contains "core")) { $ComponentList += "core" }
$Requested = @($ComponentList | Select-Object -Unique)
foreach ($c in $Requested) {
    if ($c -notin @("core", "assets", "cairo", "gl", "platform")) {
        Fail "unknown component '$c' (expected core, assets, cairo, gl, platform or all)"
    }
}
$WantAssets = $Requested -contains "assets"
$WantCairo = $Requested -contains "cairo"
$WantGl = $Requested -contains "gl"
$WantPlatform = $Requested -contains "platform"
$WantFull = $WantCairo -or $WantGl -or $WantPlatform

# ---------------------------------------------------------------------------
# Toolchain discovery
# ---------------------------------------------------------------------------

$CMake = Find-Tool @("cmake")
$CC = $null
$CXX = $null
$AR = $null
$LIB = $null
$ResolvedToolchain = $Toolchain

if ($ResolvedToolchain -eq "Auto") {
    if ($CMake) {
        $ResolvedToolchain = "CMake"
    }
    elseif (Find-Tool @("cl.exe", "cl")) {
        $ResolvedToolchain = "MSVC"
    }
    elseif (Find-Tool @("gcc.exe", "gcc", "x86_64-w64-mingw32-gcc.exe", "x86_64-w64-mingw32-gcc")) {
        $ResolvedToolchain = "MinGW"
    }
    else {
        Fail "no CMake, MSVC (cl.exe) or MinGW-w64 (gcc.exe) toolchain found. Install one or open a Developer PowerShell."
    }
}

if ($ResolvedToolchain -eq "CMake" -and -not $CMake) {
    Fail "CMake was requested but cmake.exe was not found on PATH."
}

if ($ResolvedToolchain -eq "MSVC") {
    $CC = $env:CC
    if (-not $CC) { $CC = Find-Tool @("cl.exe", "cl") }
    $CXX = $env:CXX
    if (-not $CXX) { $CXX = Find-Tool @("cl.exe", "cl") }
    $LIB = Find-Tool @("lib.exe", "lib")
    if (-not $CC -or -not $LIB) {
        Fail "MSVC was requested but cl.exe/lib.exe were not found. Run this script from a Visual Studio Developer PowerShell."
    }
}

if ($ResolvedToolchain -eq "MinGW") {
    $CC = $env:CC
    if (-not $CC) { $CC = Find-Tool @("gcc.exe", "gcc", "x86_64-w64-mingw32-gcc.exe", "x86_64-w64-mingw32-gcc") }
    $CXX = $env:CXX
    if (-not $CXX) { $CXX = Find-Tool @("g++.exe", "g++", "x86_64-w64-mingw32-g++.exe", "x86_64-w64-mingw32-g++") }
    $AR = $env:AR
    if (-not $AR) { $AR = Find-Tool @("ar.exe", "ar", "llvm-ar.exe", "llvm-ar", "x86_64-w64-mingw32-ar.exe", "x86_64-w64-mingw32-ar") }
    if (-not $CC -or -not $AR) {
        Fail "MinGW was requested but gcc.exe/ar.exe were not found on PATH."
    }
}

function Test-MsvcCompiler {
    if (-not $CC) { return $false }
    return ((Split-Path $CC -Leaf) -match '^cl(\.exe)?$')
}

function Get-ObjectExtension {
    if (Test-MsvcCompiler) { return ".obj" }
    return ".o"
}

function Get-CoreLibraryName {
    if (Test-MsvcCompiler) { return "vellum.lib" }
    return "libvellum.a"
}

function Get-AssetsLibraryName {
    if (Test-MsvcCompiler) { return "vellum_assets.lib" }
    return "libvellum_assets.a"
}

# ---------------------------------------------------------------------------
# Direct compiler fallback: core
# ---------------------------------------------------------------------------

function Build-CoreDirect {
    Write-Step "Building core library with $ResolvedToolchain"
    $objDir = Join-Path $BuildDir "obj-core"
    $libPath = Join-Path $BuildDir (Get-CoreLibraryName)
    New-Directory $objDir
    $sources = @(Get-ChildItem -Path (Join-Path $Root "src") -Filter "*.c" -File | Sort-Object Name)
    if ($sources.Count -eq 0) { Fail "no core sources found under src\" }

    if (Test-MsvcCompiler) {
        $objects = @()
        foreach ($src in $sources) {
            $obj = Join-Path $objDir ($src.BaseName + ".obj")
            $objects += $obj
            $args = @("/nologo", "/c", "/std:c11", "/O2",
                       "/I$(Join-Path $Root 'include')", "/I$(Join-Path $Root 'src')",
                       $src.FullName, "/Fo$obj")
            Invoke-Tool $CC $args
        }
        Invoke-Tool $LIB (@("/nologo", "/OUT:$libPath") + $objects)
    }
    else {
        $objects = @()
        foreach ($src in $sources) {
            $obj = Join-Path $objDir ($src.BaseName + ".o")
            $objects += $obj
            $args = @("-std=c99", "-O2",
                      "-I$(Join-Path $Root 'include')", "-I$(Join-Path $Root 'src')",
                      "-c", $src.FullName, "-o", $obj)
            Invoke-Tool $CC $args
        }
        Invoke-Tool $AR (@("rcs", $libPath) + $objects)
    }
    return $libPath
}

# ---------------------------------------------------------------------------
# Direct compiler fallback: assets
# ---------------------------------------------------------------------------

function Get-AssetSources {
    $list = New-Object System.Collections.Generic.List[string]
    $list.Add((Join-Path $Root "backends\vellum_assets.c"))
    Get-ChildItem -Path (Join-Path $Root "third_party\plutovg\source") -Filter "*.c" -File |
        ForEach-Object { $list.Add($_.FullName) }
    $list.Add((Join-Path $Root "third_party\plutosvg\source\plutosvg.c"))
    foreach ($sub in @("dec", "dsp", "utils")) {
        $dir = Join-Path $Root "third_party\webpdec\src\$sub"
        if (Test-Path $dir) {
            Get-ChildItem -Path $dir -Filter "*.c" -File |
                ForEach-Object { $list.Add($_.FullName) }
        }
    }
    return $list.ToArray()
}

function Build-AssetsDirect {
    Write-Step "Building asset pipeline with $ResolvedToolchain"
    $objDir = Join-Path $BuildDir "obj-assets"
    $libPath = Join-Path $BuildDir (Get-AssetsLibraryName)
    New-Directory $objDir
    $sources = Get-AssetSources
    if ($sources.Count -eq 0) { Fail "no asset sources found" }

    $includes = @(
        "-I$(Join-Path $Root 'include')",
        "-I$(Join-Path $Root 'third_party\plutovg\include')",
        "-I$(Join-Path $Root 'third_party\plutosvg\source')",
        "-I$(Join-Path $Root 'third_party\webpdec')",
        "-I$(Join-Path $Root 'third_party\webpdec\src')"
    )
    $defines = @("-DPLUTOVG_BUILD_STATIC", "-DPLUTOSVG_BUILD_STATIC", "-DHAVE_CONFIG_H")

    if (Test-MsvcCompiler) {
        $objects = @()
        $index = 0
        foreach ($src in $sources) {
            $index++
            $obj = Join-Path $objDir ("asset_" + $index + ".obj")
            $objects += $obj
            $args = @("/nologo", "/c", "/std:c11", "/O2") + $includes + $defines + @($src, "/Fo$obj")
            Invoke-Tool $CC $args
        }
        Invoke-Tool $LIB (@("/nologo", "/OUT:$libPath") + $objects)
    }
    else {
        $objects = @()
        $index = 0
        foreach ($src in $sources) {
            $index++
            $obj = Join-Path $objDir ("asset_" + $index + ".o")
            $objects += $obj
            $args = @("-std=c99", "-O2") + $includes + $defines + @("-c", $src, "-o", $obj)
            Invoke-Tool $CC $args
        }
        Invoke-Tool $AR (@("rcs", $libPath) + $objects)
    }
    return $libPath
}

# ---------------------------------------------------------------------------
# CMake build
# ---------------------------------------------------------------------------

function Build-WithCMake {
    Write-Step "Configuring CMake build in $BuildDir"
    New-Directory $BuildDir

    $buildGl = $WantGl -or $WantPlatform
    $buildAssets = $WantAssets -or $buildGl -or $WantPlatform
    $buildPlatform = $WantPlatform
    $buildSdl2 = $WantCairo

    $configureArgs = @(
        "-S", $Root,
        "-B", $BuildDir,
        "-DCMAKE_BUILD_TYPE=Release",
        "-DVELLUM_BUILD_GL=$(if ($buildGl) { 'ON' } else { 'OFF' })",
        "-DVELLUM_BUILD_ASSETS=$(if ($buildAssets) { 'ON' } else { 'OFF' })",
        "-DVELLUM_BUILD_PLATFORM=$(if ($buildPlatform) { 'ON' } else { 'OFF' })",
        "-DVELLUM_BUILD_SDL2=$(if ($buildSdl2) { 'ON' } else { 'OFF' })",
        "-DVELLUM_BUILD_TESTS=OFF"
    )

    if ($ResolvedToolchain -eq "MinGW") {
        $generator = "MinGW Makefiles"
        $configureArgs += @("-G", $generator)
        if ($CC) { $configureArgs += "-DCMAKE_C_COMPILER=$CC" }
        if ($CXX) { $configureArgs += "-DCMAKE_CXX_COMPILER=$CXX" }
    }
    elseif ($ResolvedToolchain -eq "MSVC") {
        if ($CC) { $configureArgs += "-DCMAKE_C_COMPILER=$CC" }
        if ($CXX) { $configureArgs += "-DCMAKE_CXX_COMPILER=$CXX" }
    }

    if ($NoBuild) {
        Write-Step "Skipping build (--NoBuild); installing existing CMake build"
    }
    else {
        Invoke-Tool $CMake $configureArgs

        $buildArgs = @("--build", $BuildDir, "--config", "Release")
        if ($Jobs -gt 0) { $buildArgs += @("--parallel", "$Jobs") }
        else { $buildArgs += "--parallel" }
        Invoke-Tool $CMake $buildArgs
    }

    Write-Step "Installing CMake build into $Prefix"
    Invoke-Tool $CMake @("--install", $BuildDir, "--config", "Release", "--prefix", $Prefix)
}

# ---------------------------------------------------------------------------
# Install metadata & manifest
# ---------------------------------------------------------------------------

function Install-Headers {
    Write-Step "Installing public headers"
    $includeDir = Join-Path $Prefix "include"
    New-Directory $includeDir
    foreach ($header in @("vellum.h", "vellum_assets.h", "vellum_backends.h", "vellum_gpu.h",
                          "vellum_platform.h", "vellum_standalone.h")) {
        Copy-InstalledFile (Join-Path $Root "include\$header") "include\$header"
    }
}

function Write-TextFile([string]$Path, [string]$Content) {
    if ($DryRun) {
        Write-Host "  [dry-run] write $Path"
        return
    }
    New-Directory (Split-Path $Path -Parent)
    $utf8NoBom = New-Object System.Text.UTF8Encoding($false)
    [IO.File]::WriteAllText($Path, $Content, $utf8NoBom)
}

function Write-WindowsMetadata {
    $libDir = Join-Path $Prefix "lib"
    $includeDir = Join-Path $Prefix "include"
    $pcPrefix = $Prefix -replace '\\', '/'
    $pc = @"
prefix=$pcPrefix
exec_prefix=`${prefix}
libdir=`${exec_prefix}/lib
includedir=`${prefix}/include

Name: vellum
Description: Vellum UI portable declarative C99 UI framework (core)
Version: 1.1.0
Libs: -L`${libdir} -lvellum -lm
Cflags: -I`${includedir}
"@
    Write-TextFile (Join-Path $libDir "pkgconfig\vellum.pc") $pc

    $props = @"
<?xml version="1.0" encoding="utf-8"?>
<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">
  <PropertyGroup>
    <VellumRoot>$Prefix</VellumRoot>
  </PropertyGroup>
  <ItemDefinitionGroup>
    <ClCompile>
      <AdditionalIncludeDirectories>`$(VellumRoot)\include;%(AdditionalIncludeDirectories)</AdditionalIncludeDirectories>
    </ClCompile>
    <Link>
      <AdditionalLibraryDirectories>`$(VellumRoot)\lib;%(AdditionalLibraryDirectories)</AdditionalLibraryDirectories>
      <AdditionalDependencies>vellum.lib;%(AdditionalDependencies)</AdditionalDependencies>
    </Link>
  </ItemDefinitionGroup>
</Project>
"@
    Write-TextFile (Join-Path $includeDir "vellum.props") $props
}

function Write-Manifest {
    Write-Step "Writing uninstall manifest"
    $manifestDir = Join-Path $Prefix "lib\vellum"
    New-Directory $manifestDir
    $manifest = Join-Path $manifestDir "install-manifest.txt"
    if ($DryRun) {
        Write-Host "  [dry-run] write $manifest"
        return
    }

    $libDir = Join-Path $Prefix "lib"
    $includeDir = Join-Path $Prefix "include"
    $entries = New-Object System.Collections.Generic.List[string]

    if (Test-Path $includeDir) {
        Get-ChildItem -Path $includeDir -File -Filter "vellum*.h" |
            ForEach-Object { $entries.Add("include\" + $_.Name) }
        $props = Join-Path $includeDir "vellum.props"
        if (Test-Path $props) { $entries.Add("include\vellum.props") }
    }

    if (Test-Path $libDir) {
        Get-ChildItem -Path $libDir -File | Where-Object {
            $_.Name -match 'vellum|plutovg|plutosvg|webpdec'
        } | ForEach-Object { $entries.Add("lib\" + $_.Name) }

        $pcDir = Join-Path $libDir "pkgconfig"
        if (Test-Path $pcDir) {
            Get-ChildItem -Path $pcDir -File -Filter "vellum*.pc" |
                ForEach-Object { $entries.Add("lib\pkgconfig\" + $_.Name) }
        }
    }

    $unique = [string[]]@($entries | Sort-Object -Unique)
    $utf8NoBom = New-Object System.Text.UTF8Encoding($false)
    [IO.File]::WriteAllLines($manifest, $unique, $utf8NoBom)
}

# ---------------------------------------------------------------------------
# Main
# ---------------------------------------------------------------------------

Write-Host ""
Write-Host "Vellum UI 1.1.0 Windows installer"
Write-Host "  source:      $Root"
Write-Host "  prefix:      $Prefix"
Write-Host "  components:  $($Requested -join ',')"
Write-Host "  toolchain:   $ResolvedToolchain"
Write-Host "  build dir:   $BuildDir"
if ($DryRun) { Write-Host "  mode:        dry-run" }
Write-Host ""

if (-not (Test-Path (Join-Path $Root "include\vellum.h"))) {
    Fail "include\vellum.h not found; run this script from the Vellum repository."
}

if ($NoBuild -and $ResolvedToolchain -ne "CMake") {
    # Direct fallback installs known artifact names; require them to exist.
    $coreLib = Join-Path $BuildDir (Get-CoreLibraryName)
    if (-not (Test-Path $coreLib)) {
        Fail "--NoBuild requested but $coreLib does not exist."
    }
}

if ($ResolvedToolchain -eq "CMake") {
    Build-WithCMake
    # CMake installs headers and libraries; ensure metadata and manifest exist.
    Write-WindowsMetadata
    Write-Manifest
}
else {
    $coreLib = $null
    if ($NoBuild) {
        $coreLib = Join-Path $BuildDir (Get-CoreLibraryName)
    }
    else {
        $coreLib = Build-CoreDirect
    }

    Install-Headers
    $libDir = Join-Path $Prefix "lib"
    New-Directory $libDir
    Copy-InstalledFile $coreLib ("lib\" + (Split-Path $coreLib -Leaf))

    if ($WantAssets) {
        if ($NoBuild) {
            $assetsLib = Join-Path $BuildDir (Get-AssetsLibraryName)
            if (-not (Test-Path $assetsLib)) { Fail "--NoBuild requested but $assetsLib does not exist." }
        }
        else {
            $assetsLib = Build-AssetsDirect
        }
        Copy-InstalledFile $assetsLib ("lib\" + (Split-Path $assetsLib -Leaf))
    }

    if ($WantFull) {
        $missing = @()
        if ($WantCairo) { $missing += "cairo" }
        if ($WantGl) { $missing += "gl" }
        if ($WantPlatform) { $missing += "platform" }
        Fail ("the $($missing -join ', ') component(s) require CMake and the vendored C++ text stack; install CMake or build with CMake. See docs/13-platform.md.")
    }

    Write-WindowsMetadata
    Write-Manifest
}

Write-Host ""
Write-Host "Installed into $Prefix"
Write-Host "  headers:    $Prefix\include"
Write-Host "  libraries:  $Prefix\lib"
Write-Host ""
Write-Host "Compile with MSVC (Developer PowerShell):"
Write-Host "  cl /std:c11 /I`"$Prefix\include`" app.c /link /LIBPATH:`"$Prefix\lib`" vellum.lib"
Write-Host ""
Write-Host "Compile with MinGW-w64:"
Write-Host "  gcc -std=c99 -I`"$Prefix\include`" app.c -L`"$Prefix\lib`" -lvellum -lm -o app.exe"
Write-Host ""
Write-Host "Uninstall with:"
Write-Host "  powershell -ExecutionPolicy Bypass -File `"$Root\uninstall.ps1`" -Prefix `"$Prefix`""

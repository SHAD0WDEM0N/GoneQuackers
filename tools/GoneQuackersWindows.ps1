# Builds the native x64 Windows game from the user's ROM. Generated code, the ROM,
# tool downloads and build output stay outside git; the zip contains the program only.
# Run from PowerShell: .\tools\GoneQuackersWindows.ps1 -RomPath 'D:\Games\Donald Duck.7z'
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$RomPath,
    [string]$Python = "python",
    [string]$LlvmBin = "",
    [ValidateRange(1, 128)][int]$Jobs = 4,
    [switch]$SkipSubmodules
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest
if ($env:OS -ne "Windows_NT") { throw "This script builds on x64 Windows. See docs/windows-build.md." }
if (-not [Environment]::Is64BitOperatingSystem) { throw "64-bit Windows is required." }
$Root = Split-Path -Parent $PSScriptRoot
$InputRom = (Resolve-Path -LiteralPath $RomPath).Path
$Tools = Join-Path $Root ".tools"
$Venv = Join-Path $Tools "windows-venv"
$Build = Join-Path $Root "build/windows"
$HostBuild = Join-Path $Root "build/n64recomp"

function Invoke-Checked {
    param([string]$Program, [string[]]$Arguments)
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program failed with exit code $LASTEXITCODE." }
}

function Require-Command {
    param([string]$Name, [string]$HelpText)
    if (-not (Get-Command $Name -ErrorAction SilentlyContinue)) { throw "$Name is missing. $HelpText" }
}

Require-Command "git" "Install Git for Windows and open a new terminal."
Require-Command "make" "Install GNU make (for example: winget install GnuWin32.Make), then add its bin directory to PATH."
Require-Command $Python "Install Python 3.12 or later and put python.exe on PATH."
Invoke-Checked $Python @("-c", "import sys; assert sys.version_info >= (3,12), 'Python 3.12+ required'")
New-Item -ItemType Directory -Force -Path $Tools | Out-Null
if (-not (Test-Path -LiteralPath (Join-Path $Venv "Scripts/python.exe"))) {
    Invoke-Checked $Python @("-m", "venv", $Venv)
}
$VenvPython = Join-Path $Venv "Scripts/python.exe"
Invoke-Checked $VenvPython @("-m", "pip", "install", "cmake==3.31.10", "ninja==1.13.2",
    "-r", (Join-Path $Root "tools/requirements-import.txt"))
$env:PATH = "$(Join-Path $Venv 'Scripts');$env:PATH"

# clang-cl needs the MSVC C++ libraries and Windows SDK, installed separately with
# Visual Studio Build Tools' Desktop development with C++ workload. LLVM is portable.
if ($LlvmBin) {
    $LlvmBin = (Resolve-Path -LiteralPath $LlvmBin).Path
    $env:PATH = "$LlvmBin;$env:PATH"
}
$ClangCommand = Get-Command "clang-cl" -ErrorAction SilentlyContinue
$NeedLlvm = -not $ClangCommand
if ($ClangCommand) {
    $ClangVersion = (& clang-cl --version | Out-String)
    $NeedLlvm = $LASTEXITCODE -ne 0 -or $ClangVersion -notmatch "clang version (2[2-9]|[3-9][0-9])\."
}
if ($NeedLlvm) {
    if ($LlvmBin) { throw "-LlvmBin must contain LLVM 22 or later (clang-cl, clang and ld.lld)." }
    $Archive = Join-Path $Tools "clang-llvm-22.1.8-windows-x64.tar.xz"
    $LlvmRoot = Join-Path $Tools "clang+llvm-22.1.8-x86_64-pc-windows-msvc"
    $ExpectedHash = "d96c2cc1736f4eb7fa43cb9bbdf56d93551a9ae0a9aadb9c99c3c3b2b712a234"
    $DownloadUrl = "https://github.com/llvm/llvm-project/releases/download/llvmorg-22.1.8/clang%2Bllvm-22.1.8-x86_64-pc-windows-msvc.tar.xz"
    if (-not (Test-Path -LiteralPath $Archive)) {
        Write-Host "Downloading official LLVM 22.1.8 (about 823 MiB)..."
        Invoke-WebRequest -Uri $DownloadUrl -OutFile "$Archive.partial" -UseBasicParsing
        Move-Item -LiteralPath "$Archive.partial" -Destination $Archive
    }
    if ((Get-FileHash -LiteralPath $Archive -Algorithm SHA256).Hash.ToLowerInvariant() -ne $ExpectedHash) {
        throw "LLVM archive SHA256 does not match the pinned release. Remove $Archive and retry."
    }
    if (-not (Test-Path -LiteralPath (Join-Path $LlvmRoot ".extracted"))) {
        # Only the compiler tools and builtin headers are needed. The archive's
        # official layout is checked and Python's data filter rejects unsafe paths.
        $Extract = @'
import pathlib, sys, tarfile
archive, destination = sys.argv[1:]
prefix = "clang+llvm-22.1.8-x86_64-pc-windows-msvc/"
with tarfile.open(archive, "r|xz") as tf:
    for member in tf:
        if member.name.startswith((prefix + "bin/", prefix + "lib/clang/")):
            tf.extract(member, destination, filter="data")
(pathlib.Path(destination) / prefix / ".extracted").write_text("22.1.8\n")
'@
        Invoke-Checked $VenvPython @("-c", $Extract, $Archive, $Tools)
    }
    $env:PATH = "$(Join-Path $LlvmRoot 'bin');$env:PATH"
}
Require-Command "clang-cl" "LLVM 22+ is required."
Require-Command "clang" "The LLVM MIPS compiler is required."
Require-Command "ld.lld" "The LLVM MIPS linker is required."
Invoke-Checked "clang-cl" @("--version")
Invoke-Checked "clang" @("--version")

Push-Location $Root
try {
    if (-not $SkipSubmodules) {
        Invoke-Checked $VenvPython @("tools/bootstrap_deps.py", "--jobs", "$Jobs")
    }
    Invoke-Checked $VenvPython @("tools/bootstrap_assets.py")
    Invoke-Checked $VenvPython @("tools/import_rom.py", $InputRom)
    Invoke-Checked "cmake" @("-P", "runtime-patches/apply.cmake")
    Invoke-Checked "cmake" @("-S", "lib/N64ModernRuntime/N64Recomp", "-B", $HostBuild, "-G", "Ninja",
        "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_C_COMPILER=clang-cl", "-DCMAKE_CXX_COMPILER=clang-cl")
    Invoke-Checked "cmake" @("--build", $HostBuild, "--target", "N64RecompCLI", "RSPRecomp", "--parallel", "$Jobs")
    # This directory is exclusively generated output, as in tools/recompile.sh.
    $Generated = Join-Path $Root "RecompiledFuncs"
    if (Test-Path -LiteralPath $Generated) { Remove-Item -LiteralPath $Generated -Recurse -Force }
    New-Item -ItemType Directory -Path $Generated | Out-Null
    Invoke-Checked (Join-Path $HostBuild "N64Recomp.exe") @("us.toml")
    Invoke-Checked (Join-Path $HostBuild "RSPRecomp.exe") @("aspMain.us.toml")
    Invoke-Checked "cmake" @("-S", ".", "-B", $Build, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_C_COMPILER=clang-cl", "-DCMAKE_CXX_COMPILER=clang-cl",
        "-DPATCHES_C_COMPILER=clang", "-DPATCHES_LD=ld.lld", "-DDQ_PATCHES=ON")
    Invoke-Checked "cmake" @("--build", $Build, "--target", "GoinQuackersRecompiled", "--parallel", "$Jobs")

    $Out = Join-Path $Root "out"
    $Stage = Join-Path $Out "GoneQuackers-windows-x64"
    if (Test-Path -LiteralPath $Stage) { Remove-Item -LiteralPath $Stage -Recurse -Force }
    New-Item -ItemType Directory -Force -Path $Stage | Out-Null
    foreach ($File in @("GoinQuackersRecompiled.exe", "SDL2.dll", "dxcompiler.dll", "dxil.dll")) {
        Copy-Item -LiteralPath (Join-Path $Build $File) -Destination $Stage
    }
    foreach ($File in @("recompcontrollerdb.txt", "recomplauncher.json", "LICENSE", "UPSTREAM.md")) {
        Copy-Item -LiteralPath (Join-Path $Root $File) -Destination $Stage
    }
    Copy-Item -LiteralPath (Join-Path $Root "assets") -Destination $Stage -Recurse
    Copy-Item -LiteralPath (Join-Path $Root "tools/windows/Run Vulkan Test.cmd") -Destination $Stage
    foreach ($File in @("GoinQuackersRecompiled.pdb", "GoinQuackersRecompiled.map")) {
        $Symbols = Join-Path $Build $File
        if (Test-Path -LiteralPath $Symbols) { Copy-Item -LiteralPath $Symbols -Destination $Stage }
    }
    $Commit = (& git rev-parse HEAD | Out-String).Trim()
    if ($LASTEXITCODE -ne 0) { throw "Could not record the source commit." }
    "Source: $Commit`nRepository: https://gitlab.com/SHAD0WDEM0N/gonequackers`nBuilt with LLVM clang-cl for Windows x64.`n" |
        Set-Content -LiteralPath (Join-Path $Stage "BUILD.txt") -Encoding UTF8
    $Zip = Join-Path $Out "GoneQuackers-windows-x64.zip"
    Push-Location $Out
    try {
        Invoke-Checked "cmake" @("-E", "tar", "cf", $Zip, "--format=zip", "--", "GoneQuackers-windows-x64")
    } finally {
        Pop-Location
    }
    Write-Host "Built $Zip"
    Write-Host "Run GoinQuackersRecompiled.exe, select Load ROM, choose your ROM, then Start Game."
    Write-Host "Compilation succeeded. A Windows playtest is still required before declaring this build working."
} finally {
    Pop-Location
}

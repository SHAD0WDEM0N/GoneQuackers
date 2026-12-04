#!/usr/bin/env bash
# Builds the complete Windows game on Linux. Microsoft headers/libraries are
# supplied by an existing xwin splat; native helper tools run directly on Linux.
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd)
llvm_root=${LLVM_ROOT:-}
xwin_root=${XWIN_ROOT:-}
mips_bin=${MIPS_BIN:-}
python_bin=${PYTHON:-python3}
jobs=${JOBS:-3}
rom_path=
redist_dir=
source_ref=
report_path=
build_dir="$ROOT/build/windows-msvc"
output="$ROOT/out/GoneQuackers-windows-x64.zip"
skip_bootstrap=false

usage() {
    cat <<'EOF'
Usage: tools/build_windows_cross.sh --llvm-root DIR --xwin-root DIR --mips-bin DIR [options]
  --llvm-root DIR       Linux LLVM with clang, lld-link, llvm-lib and llvm-rc
  --xwin-root DIR       Existing xwin splat containing crt/ and sdk/
  --mips-bin DIR        Host clang and ld.lld with the MIPS backend
  --rom FILE           Import/validate a local ROM or archive (optional if imported)
  --redist-dir DIR      Include the ten official MSVC x64 runtime DLLs
  --python FILE        Python 3.12+ executable (default: python3)
  --jobs N             Parallel compile jobs (default: 3)
  --build-dir DIR      Windows CMake build directory
  --output FILE        Resulting Windows zip
  --source-ref SHA     Published GitHub source commit recorded in the package
  --report FILE        Optional build/playtest report to include in the package
  --skip-bootstrap     Use dependencies/assets already restored
  --help               Show this help
LLVM_ROOT, XWIN_ROOT and MIPS_BIN may supply the three directory defaults.
EOF
}

while (($#)); do
    case "$1" in
        --llvm-root|--xwin-root|--mips-bin|--rom|--redist-dir|--python|--jobs|--build-dir|--output|--source-ref|--report)
            (($# >= 2)) || { echo "Missing value for $1" >&2; exit 2; }
            case "$1" in
                --llvm-root) llvm_root=$2 ;;
                --xwin-root) xwin_root=$2 ;;
                --mips-bin) mips_bin=$2 ;;
                --rom) rom_path=$2 ;;
                --redist-dir) redist_dir=$2 ;;
                --python) python_bin=$2 ;;
                --jobs) jobs=$2 ;;
                --build-dir) build_dir=$2 ;;
                --output) output=$2 ;;
                --source-ref) source_ref=$2 ;;
                --report) report_path=$2 ;;
            esac
            shift 2 ;;
        --skip-bootstrap) skip_bootstrap=true; shift ;;
        --help|-h) usage; exit 0 ;;
        *) echo "Unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
done
[[ $(uname -s) == Linux ]] || { echo "This wrapper runs on Linux." >&2; exit 2; }
[[ $jobs =~ ^[1-9][0-9]*$ ]] || { echo "--jobs must be positive." >&2; exit 2; }
for task_dir in "$llvm_root" "$xwin_root" "$mips_bin"; do
    [[ -n $task_dir && -d $task_dir ]] || { echo "Set --llvm-root, --xwin-root and --mips-bin to existing directories." >&2; exit 2; }
done
# Resolve user arguments before changing the working directory.
llvm_root=$(realpath "$llvm_root")
xwin_root=$(realpath "$xwin_root")
mips_bin=$(realpath "$mips_bin")
build_dir=$(realpath -m "$build_dir")
output=$(realpath -m "$output")
[[ -z $rom_path ]] || rom_path=$(realpath "$rom_path")
[[ -z $redist_dir ]] || redist_dir=$(realpath "$redist_dir")
[[ -z $report_path ]] || report_path=$(realpath "$report_path")
for task_tool in git make gcc g++ "$python_bin" "$mips_bin/clang" "$mips_bin/ld.lld"; do
    command -v "$task_tool" >/dev/null || { echo "Missing required tool: $task_tool" >&2; exit 2; }
done
"$python_bin" -c 'import sys; assert sys.version_info >= (3,12), "Python 3.12+ required"'

cd "$ROOT"
venv="$ROOT/.tools/cross-venv"
[[ -x $venv/bin/python ]] || "$python_bin" -m venv "$venv"
"$venv/bin/python" -m pip install cmake==3.31.10 ninja==1.13.2 -r tools/requirements-import.txt
export PATH="$venv/bin:$mips_bin:$llvm_root/bin:$PATH"

if ! $skip_bootstrap; then
    "$venv/bin/python" tools/bootstrap_deps.py --jobs "$jobs"
    "$venv/bin/python" tools/bootstrap_assets.py
fi
if [[ -n $rom_path ]]; then
    "$venv/bin/python" tools/import_rom.py "$rom_path"
else
    [[ -f roms/ddgq.us.z64 ]] || { echo "Pass --rom FILE for the initial ROM import." >&2; exit 2; }
    "$venv/bin/python" - <<'PY'
import hashlib
from pathlib import Path
import sys
sys.path.insert(0, "tools")
from import_rom import EXPECTED_SHA1, EXPECTED_SIZE
rom = Path("roms/ddgq.us.z64")
if rom.stat().st_size != EXPECTED_SIZE or hashlib.sha1(rom.read_bytes()).hexdigest() != EXPECTED_SHA1:
    raise SystemExit("Cached ROM does not match the supported USA image; pass --rom FILE to reimport.")
print("Verified cached USA ROM")
PY
fi

cmake -P runtime-patches/apply.cmake
cmake -S lib/N64ModernRuntime/N64Recomp -B build/n64recomp -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++
cmake --build build/n64recomp --target N64RecompCLI RSPRecomp --parallel "$jobs"
mkdir -p build/host-tools
g++ -std=c++17 -O2 lib/rt64/src/tools/file_to_c/file_to_c.cpp -o build/host-tools/file_to_c

# This directory is exclusively generated output, as in tools/recompile.sh.
rm -rf RecompiledFuncs
mkdir RecompiledFuncs
build/n64recomp/N64Recomp us.toml
build/n64recomp/RSPRecomp aspMain.us.toml

cmake -S . -B "$build_dir" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/windows-msvc-cross.cmake" \
    -DLLVM_ROOT="$llvm_root" -DXWIN_ROOT="$xwin_root" \
    -DDQ_HOST_N64RECOMP="$ROOT/build/n64recomp/N64Recomp" \
    -DRT64_HOST_FILE_TO_C="$ROOT/build/host-tools/file_to_c" \
    -DPATCHES_C_COMPILER="$mips_bin/clang" -DPATCHES_LD="$mips_bin/ld.lld" \
    -DDQ_PATCHES=ON
cmake --build "$build_dir" --target GoinQuackersRecompiled --parallel "$jobs"

package_args=(--build-dir "$build_dir" --output "$output")
[[ -z $redist_dir ]] || package_args+=(--redist-dir "$redist_dir")
[[ -z $source_ref ]] || package_args+=(--source-ref "$source_ref")
[[ -z $report_path ]] || package_args+=(--report "$report_path")
"$venv/bin/python" tools/package_windows.py "${package_args[@]}"
echo "Built Windows package: $output"
echo "Test the application on Windows before accepting the build for release."

# Translated-code compiler checkpoint

This smaller CMake project compiles all generated CPU code and audio microcode
without the renderer or launcher. Its library is an intermediate artifact, not
a playable application. Generate the game first with `tools/recompile.sh`.

From the repository root, a Linux native checkpoint is:

```sh
cmake -S tools/proof -B build/proof-native -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++
cmake --build build/proof-native -j3
ctest --test-dir build/proof-native --output-on-failure
```

To cross-compile the same full library and CPU smoke executable to Windows x64
using a Linux-hosted LLVM-MinGW installation:

```sh
cmake -S tools/proof -B build/proof-windows -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/windows-llvm-mingw.cmake" \
  -DLLVM_MINGW_ROOT=/absolute/path/to/llvm-mingw
cmake --build build/proof-windows -j3
```

The output is `GoinQuackersRecompiledCode.lib`, a Windows x64 COFF archive, and
`GoinQuackersCpuSmoke.exe`, a console executable. The archive still needs the
full game's runtime and renderer before it can be linked into a playable port.
Its C++ audio object uses LLVM-MinGW's ABI; it is not an MSVC runtime library.
The full desktop application's documented Windows build uses clang-cl and the
MSVC Windows SDK instead.

The smoke test translates four actual routines from the supplied ROM, using the
same pinned recompiler as the full game, then checks 59 arithmetic, memory and
COP1 results. It verifies function calling, 32-bit wrapping and sign extension,
RDRAM load/store addressing, and square root in a return delay slot. It does not
boot the game or validate gameplay, graphics, sound, saves or Windows execution
unless the produced `.exe` is run on Windows (or a configured emulator).

`N64RECOMP_HOST_BIN` can override the path to the host-native N64Recomp used to
generate the four isolated smoke routines. `smoke-symbols.toml` contains only
function addresses and sizes; generated source stays under the ignored build
directory.

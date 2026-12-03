# Letterbox drawer regression

Requires the supported local ROM and the game's runtime-pinned N64Recomp. Generates just `func_8008EC5C` using its
symbol metadata and the actual hook from `us.toml`, then executes it on synthetic RAM. No generated game code or ROM
is tracked. The nine routine cases compare all RAM with original output after accounting for the two removed
overlay commands: 4:3, the Original option, absent bars, rendering setup, script flags, list pointers and menu
countdowns retain their original behavior. Hide removes the overlays at 4:3 too; Original keeps them at every aspect.
An additional check rejects an unexpected command pair.

```sh
cmake -S tools/proof-letterbox -B build/letterbox-proof -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/letterbox-proof
ctest --test-dir build/letterbox-proof --output-on-failure
```

The same target can use `cmake/windows-msvc-cross.cmake` to produce a real Windows x64 proof EXE. Supply the usual
LLVM_ROOT and XWIN_ROOT toolchain paths and run `LetterboxProof.exe` on Windows or under Wine. These tests verify
the actual game routine and overlay modification, not final GPU output or gameplay.

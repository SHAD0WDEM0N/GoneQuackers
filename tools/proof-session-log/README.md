# Microsoft CRT session-log regression probe

This isolated test reproduces a Windows logging failure without building or running the game. It links Microsoft's static CRT (`/MT`), so running it under Wine still executes Microsoft's stdio implementation instead of Wine's builtin `ucrtbase.dll`.

The console parent starts four children: the old and corrected stream setup, each as a console program with valid inherited output handles and as a GUI program without standard handles. The GUI starts with `_fileno(stdout) == _fileno(stderr) == -2`. A counting invalid-parameter handler lets the old failure return an error instead of aborting the test.

The old sequence reopens stderr and stdout independently against the same append-mode log. Microsoft's CRT opens stderr successfully, rejects the second open with `EACCES` (13), and leaves stdout invalid. The following `fprintf(stdout, ...)` returns -1 and calls the invalid-parameter handler. The corrected sequence opens stderr once, reopens stdout against `NUL` to initialize its CRT descriptor, then duplicates stderr's descriptor with `_dup2`. Both streams write their markers to the log without invoking the handler.

Build on Linux using the existing MSVC cross toolchain:

```sh
cmake -S tools/proof-session-log -B build/proof-session-log -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/windows-msvc-cross.cmake" \
  -DLLVM_ROOT="$LLVM_ROOT" -DXWIN_ROOT="$XWIN_ROOT"
cmake --build build/proof-session-log
wine64 build/proof-session-log/session-log-console.exe 'build\proof-session-log\logs'
```

On Windows, build the same isolated CMake project with clang-cl and run `build\proof-session-log\session-log-console.exe build\proof-session-log\logs`.

Expected result: all four cases print **PASS** and the parent exits 0. The old logs contain only `STDERR_MARKER_old`, `stdout_open=13`, `stdout_result=-1` and `invalid_parameters=1`. The corrected logs contain both `STDOUT_MARKER_fixed` and `STDERR_MARKER_fixed`, `stdout_open=0`, `dup2=0` and `invalid_parameters=0`.

The x64 test executables import only `KERNEL32.dll`; neither `ucrtbase.dll` nor the Visual C++ runtime DLLs provide stdio to this test. The GUI binary uses `IMAGE_SUBSYSTEM_WINDOWS_GUI`. This checks the stdio regression specifically; game rendering, audio and gameplay are separate tests.

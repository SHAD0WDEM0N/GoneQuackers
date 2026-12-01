# Build the Windows application on Linux

`tools/build_windows_cross.sh` builds the complete Windows x64 application with the MSVC ABI. It uses Linux tools for code generation, shaders and file conversion, and links the game with clang-cl/lld-link against the Microsoft CRT and Windows SDK. The separate MinGW proof builds only the generated game-code library.

Prepare these dependencies:

- Python 3.12+, Git, GNU make and native GCC/G++ with C++20 support.
- Linux-hosted LLVM with clang, lld-link, llvm-lib and llvm-rc. The tested compiler is LLVM **23.1.6** from llvm-mingw **20261117**. Its unprefixed Linux clang supports the MSVC target; its MinGW runtime is not used by this application build.
- A native clang/ld.lld pair with the MIPS backend for the game's patches. The tested pair is LLVM **19**. These must be runnable Linux tools.
- Microsoft's x64 desktop CRT and Windows SDK, provisioned with [xwin](https://github.com/Jake-Shadle/xwin). The tested xwin **0.10.0** splat contains MSVC **14.44** and Windows SDK **10.0.26100**.

Provision the SDK into a directory of your choice. xwin downloads Microsoft components and asks you to accept their license; review those terms when obtaining them:

```sh
xwin --accept-license --arch x86_64 --variant desktop \
  --crt-version 14.44.17.14 --sdk-version 10.0.26100 \
  splat --output /path/to/xwin-sdk
```

Wait for xwin to finish. The toolchain expects `crt/include`, `crt/lib/x86_64`, `sdk/include/{ucrt,shared,um,winrt}`, and `sdk/lib/{ucrt,um}/x86_64` under that output. xwin creates the header-name aliases needed on a case-sensitive filesystem. A normal release splat does not contain debug CRT libraries, so this wrapper builds **Release** and performs its compiler checks in Release as well.

For exact manifest replay, retain xwin's Visual Studio channel JSON and the referenced product manifest. `xwin --manifest` expects the **channel JSON** containing `channelItems`, rather than the product manifest itself. The channel points to an immutable product-manifest URL; both files identify the package selection used for this build.

From the checkout:

```sh
bash tools/build_windows_cross.sh \
  --llvm-root /path/to/llvm \
  --xwin-root /path/to/xwin-sdk \
  --mips-bin /path/to/native-llvm/bin \
  --rom '/path/to/Donald Duck.7z' \
  --redist-dir /path/to/official-msvc-x64-dlls \
  --jobs 3
```

`LLVM_ROOT`, `XWIN_ROOT` and `MIPS_BIN` can supply the directory defaults. `--rom` is optional after import; the existing local ROM is revalidated. The wrapper installs pinned Python/build packages in `.tools/cross-venv`, restores pinned dependencies and launcher fonts, builds native N64Recomp/RSPRecomp and `file_to_c`, translates the game and audio microcode, then builds the MIPS patches and full Windows game. `--skip-bootstrap` reuses already restored dependencies and assets. Run `--help` for build/output directory overrides.

The Windows toolchain is `cmake/windows-msvc-cross.cmake`. It creates a clang-cl alias for the Linux compiler and uses lld-link to embed the executable manifest directly, avoiding Windows-only `mt.exe`. Native helper programs are passed through `DQ_HOST_N64RECOMP` and `RT64_HOST_FILE_TO_C`; they do not require Wine during compilation. RT64 uses Linux DXC to generate both Windows DXIL and Vulkan SPIR-V shaders, while the package carries the Windows DXC DLLs needed at runtime.

The result is `out/GoneQuackers-windows-x64.zip`, with the game executable, SDL2/DXC DLLs, launcher assets, configuration, license, attribution and `BUILD.json` file hashes. `--redist-dir` includes the ten x64 runtime DLLs from the official Microsoft Visual C++ Redistributable. Without it, the user must install that redistributable on Windows. The directory must contain `concrt140.dll`, `msvcp140.dll`, `msvcp140_1.dll`, `msvcp140_2.dll`, `msvcp140_atomic_wait.dll`, `msvcp140_codecvt_ids.dll`, `vccorlib140.dll`, `vcruntime140.dll`, `vcruntime140_1.dll` and `vcruntime140_threads.dll`.

An existing complete build can be repackaged independently:

```sh
python3 tools/package_windows.py --build-dir build/windows-msvc \
  --redist-dir /path/to/official-msvc-x64-dlls \
  --output out/GoneQuackers-windows-x64.zip
```

The packager checks x64 PE headers and reads only the explicit application files and launcher assets. It never includes the ROM or generated game-code source. Compilation, packaging and successful Wine startup are distinct checks; test the title screen, a level, controls, audio and saving on native Windows before judging the game complete.

`--source-ref` records the corresponding full published GitLab commit SHA in `BUILD.json`, alongside the local Git commit and whether the tracked working tree contained changes. This keeps a GitLab source import's revision distinct from its original upstream Git history. `--report` includes a Markdown, text or JSON build/playtest report. Every packaged file, including that report, has a SHA-256 in the build metadata. The wrapper forwards both options to the packager.

# Linux -> Windows x64 using clang-cl/lld-link plus Microsoft's CRT and SDK,
# provisioned by xwin. Unlike the isolated MinGW proof this matches the complete
# application's MSVC ABI and its prebuilt SDL2/FreeType/DXC import libraries.
#
# cmake -S . -B build/windows-msvc -G Ninja \
#   -DCMAKE_TOOLCHAIN_FILE=cmake/windows-msvc-cross.cmake \
#   -DLLVM_ROOT=/path/to/llvm -DXWIN_ROOT=/path/to/xwin/sdk
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)
# xwin's normal release CRT splat does not include MSVC debug-runtime libraries.
set(CMAKE_TRY_COMPILE_CONFIGURATION Release)

list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES LLVM_ROOT XWIN_ROOT)
foreach(_required LLVM_ROOT XWIN_ROOT)
    if(NOT DEFINED ${_required})
        message(FATAL_ERROR "Pass -D${_required}=/absolute/path to the cross toolchain")
    endif()
endforeach()
get_filename_component(LLVM_ROOT "${LLVM_ROOT}" ABSOLUTE)
get_filename_component(XWIN_ROOT "${XWIN_ROOT}" ABSOLUTE)
if(NOT EXISTS "${LLVM_ROOT}/bin/clang" OR NOT EXISTS "${LLVM_ROOT}/bin/lld-link")
    message(FATAL_ERROR "LLVM_ROOT must contain Linux-hosted clang and lld-link")
endif()
if(NOT EXISTS "${XWIN_ROOT}/crt/include/yvals_core.h" OR NOT EXISTS "${XWIN_ROOT}/sdk/include/ucrt/stdio.h")
    message(FATAL_ERROR "XWIN_ROOT must contain the complete xwin CRT and Windows SDK splat")
endif()

# LLVM-MinGW ships a Linux clang with the required MSVC backend, but no clang-cl
# alias. Its basename selects the MSVC command-line syntax CMake expects.
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/cross-tools")
if(NOT EXISTS "${CMAKE_BINARY_DIR}/cross-tools/clang-cl")
    file(CREATE_LINK "${LLVM_ROOT}/bin/clang" "${CMAKE_BINARY_DIR}/cross-tools/clang-cl" SYMBOLIC RESULT _clang_link)
    if(NOT _clang_link STREQUAL "0")
        message(FATAL_ERROR "Could not create clang-cl alias: ${_clang_link}")
    endif()
endif()
set(CMAKE_C_COMPILER "${CMAKE_BINARY_DIR}/cross-tools/clang-cl")
set(CMAKE_CXX_COMPILER "${CMAKE_BINARY_DIR}/cross-tools/clang-cl")
set(CMAKE_C_COMPILER_TARGET x86_64-pc-windows-msvc)
set(CMAKE_CXX_COMPILER_TARGET x86_64-pc-windows-msvc)
set(CMAKE_LINKER "${LLVM_ROOT}/bin/lld-link")
set(CMAKE_AR "${LLVM_ROOT}/bin/llvm-lib")
set(CMAKE_RANLIB "${LLVM_ROOT}/bin/llvm-ranlib")
set(CMAKE_RC_COMPILER "${LLVM_ROOT}/bin/llvm-rc")

set(_msvc_includes "")
foreach(_include crt/include sdk/include/ucrt sdk/include/shared sdk/include/um sdk/include/winrt)
    string(APPEND _msvc_includes " -imsvc\"${XWIN_ROOT}/${_include}\"")
endforeach()
set(CMAKE_C_FLAGS_INIT "${_msvc_includes}")
set(CMAKE_CXX_FLAGS_INIT "${_msvc_includes}")
set(CMAKE_RC_FLAGS_INIT "/I\"${XWIN_ROOT}/sdk/include/shared\" /I\"${XWIN_ROOT}/sdk/include/um\" /I\"${XWIN_ROOT}/sdk/include/ucrt\"")

set(_msvc_libraries "")
foreach(_library crt/lib/x86_64 sdk/lib/um/x86_64 sdk/lib/ucrt/x86_64)
    string(APPEND _msvc_libraries " /libpath:\"${XWIN_ROOT}/${_library}\"")
endforeach()
set(CMAKE_EXE_LINKER_FLAGS_INIT "${_msvc_libraries} /manifest:embed")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${_msvc_libraries} /manifest:embed")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "${_msvc_libraries} /manifest:embed")

# lld-link embeds its own manifest without the Windows-only mt.exe step.
set(CMAKE_USER_MAKE_RULES_OVERRIDE "${CMAKE_CURRENT_LIST_DIR}/windows-msvc-rules.cmake")
set(CMAKE_FIND_ROOT_PATH "${XWIN_ROOT}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

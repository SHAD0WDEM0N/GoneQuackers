cmake_minimum_required(VERSION 3.20)
project(GoneQuackersCodeProof LANGUAGES C CXX)

# Compile all generated CPU functions and audio microcode without requiring a
# renderer or frontend. The resulting archive needs the game's full runtime to
# link into an application; this target is a compiler/toolchain checkpoint.
get_filename_component(DQ_SOURCE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
file(GLOB DQ_GENERATED_C CONFIGURE_DEPENDS "${DQ_SOURCE_ROOT}/RecompiledFuncs/*.c")
file(GLOB DQ_GENERATED_CXX CONFIGURE_DEPENDS "${DQ_SOURCE_ROOT}/RecompiledFuncs/*.cpp")
if(NOT DQ_GENERATED_C OR NOT DQ_GENERATED_CXX)
    message(FATAL_ERROR "Generate the CPU code and audio microcode first: bash tools/recompile.sh")
endif()
list(LENGTH DQ_GENERATED_C DQ_C_COUNT)
list(LENGTH DQ_GENERATED_CXX DQ_CXX_COUNT)
message(STATUS "Compiling ${DQ_C_COUNT} generated C files and ${DQ_CXX_COUNT} generated C++ files")

add_library(GoinQuackersRecompiledCode STATIC ${DQ_GENERATED_C} ${DQ_GENERATED_CXX})
target_include_directories(GoinQuackersRecompiledCode PRIVATE
    "${DQ_SOURCE_ROOT}/include"
    "${DQ_SOURCE_ROOT}/lib/N64ModernRuntime/ultramodern/include"
    "${DQ_SOURCE_ROOT}/lib/N64ModernRuntime/librecomp/include"
    "${DQ_SOURCE_ROOT}/lib/N64ModernRuntime/N64Recomp/include")
target_compile_options(GoinQuackersRecompiledCode PRIVATE
    -fno-strict-aliasing -Wno-unused-variable
    "$<$<COMPILE_LANGUAGE:C>:-Wno-implicit-function-declaration>")
if(NOT MSVC)
    target_compile_options(GoinQuackersRecompiledCode PRIVATE -ffunction-sections -fdata-sections)
endif()
if(CMAKE_SIZEOF_VOID_P EQUAL 8 AND CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|amd64|AMD64")
    target_compile_options(GoinQuackersRecompiledCode PRIVATE -march=nehalem)
endif()
if(WIN32)
    # COFF object archive; extension does not make this an MSVC C++ ABI runtime.
    set_target_properties(GoinQuackersRecompiledCode PROPERTIES PREFIX "" SUFFIX ".lib")
endif()

# COFF weak aliases can require symbols from unrelated functions in a grouped
# output file even when section GC is enabled. Generate these four routines as
# their own translation unit and avoid supplying fake runtime implementations.
set(N64RECOMP_HOST_BIN "${DQ_SOURCE_ROOT}/build/n64recomp/N64Recomp" CACHE FILEPATH
    "Host-native N64Recomp executable for smoke function generation")
configure_file(smoke.toml.in smoke.toml @ONLY)
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/smoke-generated/funcs_0.c"
    COMMAND "${N64RECOMP_HOST_BIN}" "${CMAKE_CURRENT_BINARY_DIR}/smoke.toml"
    DEPENDS "${N64RECOMP_HOST_BIN}" smoke-symbols.toml
        "${DQ_SOURCE_ROOT}/roms/ddgq.us.z64"
    VERBATIM)
add_executable(GoinQuackersCpuSmoke cpu_smoke.c
    "${CMAKE_CURRENT_BINARY_DIR}/smoke-generated/funcs_0.c")
target_include_directories(GoinQuackersCpuSmoke PRIVATE
    "${DQ_SOURCE_ROOT}/lib/N64ModernRuntime/N64Recomp/include")
if(NOT MSVC)
    target_link_options(GoinQuackersCpuSmoke PRIVATE -Wl,--gc-sections)
endif()
if(NOT WIN32)
    target_link_libraries(GoinQuackersCpuSmoke PRIVATE m)
endif()
enable_testing()
add_test(NAME translated_cpu_abi COMMAND GoinQuackersCpuSmoke)

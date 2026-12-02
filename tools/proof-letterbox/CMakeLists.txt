cmake_minimum_required(VERSION 3.20)
project(GoinQuackersLetterboxProof LANGUAGES C CXX)
set(CMAKE_C_STANDARD 17)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
get_filename_component(DQ_SOURCE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
set(N64RECOMP_HOST_BIN "${DQ_SOURCE_ROOT}/build/n64recomp/N64Recomp" CACHE FILEPATH "Host-native game-pinned N64Recomp")
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/funcs_0.c"
    COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_LIST_DIR}/generate.py"
        "${DQ_SOURCE_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}" "${N64RECOMP_HOST_BIN}"
    DEPENDS generate.py "${DQ_SOURCE_ROOT}/us.toml" "${DQ_SOURCE_ROOT}/syms/ddgq.us.syms.toml"
        "${DQ_SOURCE_ROOT}/roms/ddgq.us.z64" "${N64RECOMP_HOST_BIN}"
    VERBATIM)
add_executable(LetterboxProof letterbox_proof.cpp "${CMAKE_CURRENT_BINARY_DIR}/generated/funcs_0.c")
target_include_directories(LetterboxProof PRIVATE "${DQ_SOURCE_ROOT}/include"
    "${DQ_SOURCE_ROOT}/lib/N64ModernRuntime/N64Recomp/include")
target_compile_options(LetterboxProof PRIVATE -fno-strict-aliasing)
if(NOT WIN32)
    target_link_libraries(LetterboxProof PRIVATE m)
endif()
enable_testing()
add_test(NAME actual_letterbox_drawer COMMAND LetterboxProof)

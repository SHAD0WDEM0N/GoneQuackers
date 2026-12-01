cmake_minimum_required(VERSION 3.20)
project(WindowsSessionLogProbe LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
# The static Microsoft CRT is essential: Wine's builtin ucrtbase.dll does not
# reproduce native UCRT file sharing behavior.
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
foreach(kind console gui)
    add_executable(session-log-${kind} windows_session_log_probe.cpp)
    target_compile_definitions(session-log-${kind} PRIVATE PROBE_GUI=$<STREQUAL:${kind},gui>)
    target_link_options(session-log-${kind} PRIVATE /entry:wmainCRTStartup)
endforeach()
target_link_options(session-log-gui PRIVATE /subsystem:windows)

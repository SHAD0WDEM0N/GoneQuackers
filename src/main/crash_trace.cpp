// On Windows, keeps stdout/stderr in GoinQuackers-session.log (or the persistent
// host's GoinQuackers-launcher.log) in LocalAppData/GoinQuackersRecompiled/logs,
// or a portable release's logs/ folder. The previous session is kept
// with a .previous.log suffix. This also captures runtime failures in a
// windowed Release build, where stderr otherwise has no visible destination.
// Prints where the program crashed: the exception and each frame of the crashing thread's stack,
// named from the .pdb beside the exe. Recompiled functions carry the game's names (syms/), so a trace points at the
// game code that crashed; abort(), std::terminate and the CRT's checks print theirs too. --stacks <seconds> (development) prints every thread's stack that long after start, so a hang
// shows where each thread waits or spins.
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <DbgHelp.h>
#include <TlHelp32.h>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <intrin.h>
#include <io.h>
#include <thread>
#include <vector>

static void start_session_log() {
    wchar_t buffer[32768];
    std::vector<std::filesystem::path> directories;
    std::filesystem::path executable_logs;
    DWORD length = GetModuleFileNameW(nullptr, buffer, 32768);
    if (length > 0 && length < 32768) {
        const auto executable_dir = std::filesystem::path(buffer).parent_path();
        executable_logs = executable_dir / L"logs";
        std::error_code ec;
        if (std::filesystem::is_regular_file(executable_dir / L"portable.txt", ec)) {
            directories.push_back(executable_logs);
        }
    }
    length = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer, 32768);
    if (length > 0 && length < 32768) {
        directories.push_back(std::filesystem::path(buffer) / L"GoinQuackersRecompiled" / L"logs");
    }
    if (!executable_logs.empty()) directories.push_back(executable_logs);
    for (const auto& directory : directories) {
        std::error_code ec;
        std::filesystem::create_directories(directory, ec);
        if (ec) continue;
        wchar_t role[32]{};
        GetEnvironmentVariableW(L"GQ_LOG_ROLE",role,32);
        const bool launcher=wcscmp(role,L"launcher")==0;
        auto path = directory / (launcher?L"GoinQuackers-launcher.log":L"GoinQuackers-session.log");
        auto previous = directory / (launcher?L"GoinQuackers-launcher.previous.log":L"GoinQuackers-session.previous.log");
        MoveFileExW(path.c_str(), previous.c_str(), MOVEFILE_REPLACE_EXISTING);
        FILE* stream = nullptr;
        if (_wfopen_s(&stream, path.c_str(), L"w") != 0) continue;
        fclose(stream);
        // Open the log once. Native UCRT's secure freopen can deny a second
        // writer to the same path and leave stdout closed. Give GUI stdout a
        // valid descriptor through NUL, then duplicate stderr's log descriptor.
        // Unbuffered output survives quick_exit.
        if (_wfreopen_s(&stream, path.c_str(), L"a", stderr) != 0) continue;
        setvbuf(stderr, nullptr, _IONBF, 0);
        if (_wfreopen_s(&stream, L"NUL", L"w", stdout) == 0) {
            if (_dup2(_fileno(stderr), _fileno(stdout)) != 0) {
                fprintf(stderr, "Could not redirect stdout to the session log; stdout remains on NUL.\n");
            }
            setvbuf(stdout, nullptr, _IONBF, 0);
        }
        SYSTEMTIME now{};
        GetLocalTime(&now);
        fprintf(stderr, "GoinQuackers session %04u-%02u-%02u %02u:%02u:%02u; image base %p\n",
            now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond, GetModuleHandleW(nullptr));
        int cpu[4]{};
        __cpuid(cpu, 1);
        fprintf(stderr, "CPU features: SSE4.1=%d SSE4.2=%d POPCNT=%d\n",
            (cpu[2] >> 19) & 1, (cpu[2] >> 20) & 1, (cpu[2] >> 23) & 1);
        // The renderer reports its selected GPU. One desktop-adapter summary
        // is sufficient here; enumerating mirror displays delays remote launch.
        DISPLAY_DEVICEW device{};
        device.cb = sizeof(device);
        if (EnumDisplayDevicesW(nullptr, 0, &device, 0)) {
            fprintf(stderr, "Display adapter: %ls\n", device.DeviceString);
        }
        return;
    }
}

static void print_module_address(uint64_t address) {
    HMODULE module = nullptr;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(address), &module)) {
        wchar_t path[MAX_PATH]{};
        if (GetModuleFileNameW(module, path, MAX_PATH)) {
            const wchar_t* name = wcsrchr(path, L'\\');
            fprintf(stderr, " [%ls+0x%llX]", name ? name + 1 : path,
                static_cast<unsigned long long>(address - reinterpret_cast<uint64_t>(module)));
        }
    }
}

static void print_stack(HANDLE process, HANDLE thread, CONTEXT context) {
    STACKFRAME64 frame{};
    frame.AddrPC.Offset = context.Rip;
    frame.AddrPC.Mode = AddrModeFlat;
    frame.AddrFrame.Offset = context.Rbp;
    frame.AddrFrame.Mode = AddrModeFlat;
    frame.AddrStack.Offset = context.Rsp;
    frame.AddrStack.Mode = AddrModeFlat;
    alignas(SYMBOL_INFO) char buffer[sizeof(SYMBOL_INFO) + 256];
    for (int i = 0; i < 48; i++) {
        if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, process, thread, &frame, &context, nullptr,
                SymFunctionTableAccess64, SymGetModuleBase64, nullptr) || frame.AddrPC.Offset == 0) {
            break;
        }
        SYMBOL_INFO* symbol = reinterpret_cast<SYMBOL_INFO*>(buffer);
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = 255;
        DWORD64 displacement = 0;
        if (SymFromAddr(process, frame.AddrPC.Offset, &displacement, symbol)) {
            fprintf(stderr, "  %2d %s+0x%llX", i, symbol->Name, (unsigned long long)displacement);
            IMAGEHLP_LINE64 line{};
            line.SizeOfStruct = sizeof(line);
            DWORD line_displacement = 0;
            if (SymGetLineFromAddr64(process, frame.AddrPC.Offset, &line_displacement, &line)) {
                fprintf(stderr, " (%s:%lu)", line.FileName, line.LineNumber);
            }
            fprintf(stderr, "\n");
        } else {
            fprintf(stderr, "  %2d %p", i, (void*)frame.AddrPC.Offset);
            print_module_address(frame.AddrPC.Offset);
            fprintf(stderr, "\n");
        }
    }
}

static LONG WINAPI print_crash(EXCEPTION_POINTERS* info) {
    HANDLE process = GetCurrentProcess();
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
    SymInitialize(process, nullptr, TRUE);
    fprintf(stderr, "Crash: exception 0x%08lX at %p", info->ExceptionRecord->ExceptionCode,
        info->ExceptionRecord->ExceptionAddress);
    print_module_address(reinterpret_cast<uint64_t>(info->ExceptionRecord->ExceptionAddress));
    if (info->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION) {
        fprintf(stderr, " (%s 0x%llX)", info->ExceptionRecord->ExceptionInformation[0] ? "writing" : "reading",
            (unsigned long long)info->ExceptionRecord->ExceptionInformation[1]);
    }
    fprintf(stderr, "\n");

    print_stack(process, GetCurrentThread(), *info->ContextRecord);
    fflush(stderr);
    return EXCEPTION_CONTINUE_SEARCH;
}


// abort(), std::terminate and the CRT's invalid parameter check end the program by __fastfail, which no exception
// filter sees, so each prints the stack it was called on first.
static void print_here(const char* what) {
    HANDLE process = GetCurrentProcess();
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
    SymInitialize(process, nullptr, TRUE);
    fprintf(stderr, "Crash: %s\n", what);
    CONTEXT context{};
    RtlCaptureContext(&context);
    print_stack(process, GetCurrentThread(), context);
    fflush(stderr);
}

void install_crash_trace() {
    start_session_log();
    SetUnhandledExceptionFilter(print_crash);
    signal(SIGABRT, [](int) { print_here("abort()"); });
    std::set_terminate([] {
        if (auto error = std::current_exception()) {
            try { std::rethrow_exception(error); }
            catch (const std::exception& exception) { fprintf(stderr, "Unhandled C++ exception: %s\n", exception.what()); }
            catch (...) { fprintf(stderr, "Unhandled non-standard C++ exception\n"); }
        }
        print_here("std::terminate");
        std::abort();
    });
    _set_invalid_parameter_handler([](const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, uintptr_t) {
        print_here("invalid parameter to a CRT function");
        std::abort();
    });
}

void print_stacks_after(double seconds) {
    std::thread([seconds] {
        std::this_thread::sleep_for(std::chrono::duration<double>(seconds));
        HANDLE process = GetCurrentProcess();
        SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
        SymInitialize(process, nullptr, TRUE);
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        THREADENTRY32 entry{};
        entry.dwSize = sizeof(entry);
        for (BOOL ok = Thread32First(snapshot, &entry); ok; ok = Thread32Next(snapshot, &entry)) {
            if (entry.th32OwnerProcessID != GetCurrentProcessId() || entry.th32ThreadID == GetCurrentThreadId()) {
                continue;
            }
            HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE,
                entry.th32ThreadID);
            if (thread == nullptr) {
                continue;
            }
            SuspendThread(thread);
            CONTEXT context{};
            context.ContextFlags = CONTEXT_FULL;
            if (GetThreadContext(thread, &context)) {
                fprintf(stderr, "Thread %lu:\n", entry.th32ThreadID);
                print_stack(process, thread, context);
            }
            ResumeThread(thread);
            CloseHandle(thread);
        }
        CloseHandle(snapshot);
        fflush(stderr);
    }).detach();
}
#else
void install_crash_trace() {}
void print_stacks_after(double) {}
#endif

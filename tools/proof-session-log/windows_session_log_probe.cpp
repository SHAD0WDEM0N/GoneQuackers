// Regression probe for Release GUI logging under the actual Microsoft static
// CRT. The parent starts children with valid console handles or absent GUI
// handles, then checks both streams and the non-aborting invalid-parameter hook.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <io.h>
#include <string>
#include <vector>

static int invalid_parameters = 0;
static void invalid_parameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned, uintptr_t) {
    ++invalid_parameters;
}

static int child(const wchar_t* pattern, const wchar_t* path) {
    _set_invalid_parameter_handler(invalid_parameter);
    const bool fixed = wcscmp(pattern, L"fixed") == 0;
    const int initial_stdout = _fileno(stdout);
    const int initial_stderr = _fileno(stderr);
    FILE* reopened = nullptr;
    if (_wfopen_s(&reopened, path, L"w") != 0) return 10;
    fclose(reopened);
    const int stderr_open = _wfreopen_s(&reopened, path, L"a", stderr);
    if (stderr_open != 0) return 11;
    setvbuf(stderr, nullptr, _IONBF, 0);
    int stdout_open = 0;
    int duplicate = 0;
    if (fixed) {
        stdout_open = _wfreopen_s(&reopened, L"NUL", L"w", stdout);
        if (stdout_open == 0) {
            duplicate = _dup2(_fileno(stderr), _fileno(stdout));
            if (duplicate == 0) setvbuf(stdout, nullptr, _IONBF, 0);
        }
    } else {
        stdout_open = _wfreopen_s(&reopened, path, L"a", stdout);
        if (stdout_open == 0) setvbuf(stdout, nullptr, _IONBF, 0);
    }
    const int output = fprintf(stdout, "STDOUT_MARKER_%ls\n", pattern);
    const int error = fprintf(stderr, "STDERR_MARKER_%ls\n", pattern);
    const int observed_invalid = invalid_parameters;
    const bool initial_handles_ok = PROBE_GUI ? initial_stdout == -2 && initial_stderr == -2
                                             : initial_stdout >= 0 && initial_stderr >= 0;
    const bool reproduced = stdout_open != 0 && output < 0 && observed_invalid > 0;
    const bool repaired = stdout_open == 0 && duplicate == 0 && output > 0 && error > 0 && observed_invalid == 0;
    fprintf(stderr, "CASE pattern=%ls gui=%d initial_stdout=%d initial_stderr=%d stderr_open=%d stdout_open=%d "
                    "dup2=%d stdout_result=%d invalid_parameters=%d initial_handles_ok=%d result=%s\n",
        pattern, PROBE_GUI, initial_stdout, initial_stderr, stderr_open, stdout_open, duplicate, output,
        observed_invalid, initial_handles_ok, (fixed ? repaired : reproduced) ? "PASS" : "FAIL");
    fflush(stderr);
    return initial_handles_ok && (fixed ? repaired : reproduced) ? 0 : 12;
}

static bool read_file(const std::wstring& path, std::string& data) {
    FILE* file = nullptr;
    if (_wfopen_s(&file, path.c_str(), L"rb") != 0) return false;
    char block[4096];
    size_t length;
    while ((length = fread(block, 1, sizeof(block), file)) != 0) data.append(block, length);
    fclose(file);
    return true;
}

static int parent(const wchar_t* output_directory) {
    wchar_t executable[MAX_PATH];
    DWORD length = GetModuleFileNameW(nullptr, executable, MAX_PATH);
    if (!length || length == MAX_PATH) return 20;
    std::wstring directory(executable);
    directory.resize(directory.find_last_of(L"\\/") + 1);
    std::wstring output(output_directory);
    CreateDirectoryW(output.c_str(), nullptr);
    bool all_ok = true;
    for (const wchar_t* kind : {L"console", L"gui"}) {
        const bool gui = wcscmp(kind, L"gui") == 0;
        for (const wchar_t* pattern : {L"old", L"fixed"}) {
            std::wstring program = directory + L"session-log-" + kind + L".exe";
            std::wstring log = output + L"\\" + kind + L"-" + pattern + L".log";
            std::wstring command = L"\"" + program + L"\" --child " + pattern + L" \"" + log + L"\"";
            std::vector<wchar_t> mutable_command(command.begin(), command.end());
            mutable_command.push_back(0);
            SECURITY_ATTRIBUTES attributes{sizeof(attributes), nullptr, TRUE};
            HANDLE null_input = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                &attributes, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            HANDLE null_output = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                &attributes, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            STARTUPINFOW startup{};
            startup.cb = sizeof(startup);
            startup.dwFlags = STARTF_USESTDHANDLES;
            startup.hStdInput = gui ? nullptr : null_input;
            startup.hStdOutput = gui ? nullptr : null_output;
            startup.hStdError = gui ? nullptr : null_output;
            PROCESS_INFORMATION process{};
            BOOL started = CreateProcessW(program.c_str(), mutable_command.data(), nullptr, nullptr,
                gui ? FALSE : TRUE, gui ? DETACHED_PROCESS : 0, nullptr, nullptr, &startup, &process);
            DWORD exit_code = 21;
            if (started) {
                if (WaitForSingleObject(process.hProcess, 10000) == WAIT_OBJECT_0) {
                    GetExitCodeProcess(process.hProcess, &exit_code);
                } else {
                    TerminateProcess(process.hProcess, 22);
                    WaitForSingleObject(process.hProcess, 1000);
                }
                CloseHandle(process.hThread);
                CloseHandle(process.hProcess);
            }
            CloseHandle(null_input);
            CloseHandle(null_output);
            std::string text;
            const bool read = read_file(log, text);
            const bool markers = text.find("STDERR_MARKER_") != std::string::npos &&
                (text.find("STDOUT_MARKER_") != std::string::npos) == (wcscmp(pattern, L"fixed") == 0);
            const bool passed = started && exit_code == 0 && read && markers;
            printf("%ls %ls: %s (exit=%lu)\n%s", kind, pattern, passed ? "PASS" : "FAIL", exit_code, text.c_str());
            all_ok = all_ok && passed;
        }
    }
    return all_ok ? 0 : 23;
}

int wmain(int argc, wchar_t** argv) {
    if (argc == 4 && wcscmp(argv[1], L"--child") == 0) return child(argv[2], argv[3]);
    if (argc == 2) return parent(argv[1]);
    fprintf(stderr, "Usage: session-log-console.exe <output-directory>\n");
    return 2;
}

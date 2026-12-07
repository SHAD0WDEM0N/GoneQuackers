// Isolated Windows integration driver. It starts only a copied test helper and
// supplies its own process identity; no user installation is selected implicitly.
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <shellapi.h>
#include <filesystem>
#include <fstream>
#include "json/json.hpp"
int main(){
    int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(!argv||argc!=2)return 2;
    std::filesystem::path path(argv[1]);LocalFree(argv);
    auto root=path.parent_path().parent_path().parent_path();
    std::ifstream marker(root/"qa-only.txt");std::string text;std::getline(marker,text);
    if(text!="GQ_UPDATER_TEST"||!std::filesystem::exists(root/"portable.txt"))return 3;
    std::ifstream input(path);auto plan=nlohmann::json::parse(input);input.close();
    FILETIME created{},exit{},kernel{},user{};if(!GetProcessTimes(GetCurrentProcess(),&created,&exit,&kernel,&user))return 4;
    plan["parent_pid"]=GetCurrentProcessId();plan["parent_created"]=(uint64_t(created.dwHighDateTime)<<32)|created.dwLowDateTime;
    std::ofstream output(path);output<<plan.dump(2);output.close();
    auto exe=path.parent_path()/"helper/GoinQuackersRecompiled.exe";
    auto before=std::filesystem::file_size(root/"GoinQuackersRecompiled.exe");
    // Keep the old EXE locked until this process exits, like a live installation.
    HANDLE locked=CreateFileW((root/"GoinQuackersRecompiled.exe").c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(locked==INVALID_HANDLE_VALUE)return 7;
    auto command=L"\""+exe.wstring()+L"\" --apply-update \""+path.wstring()+L"\"";
    STARTUPINFOW startup{};startup.cb=sizeof(startup);PROCESS_INFORMATION child{};
    if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,exe.parent_path().c_str(),&startup,&child))return 5;
    CloseHandle(child.hProcess);CloseHandle(child.hThread);
    Sleep(700);
    return std::filesystem::file_size(root/"GoinQuackersRecompiled.exe")==before?0:6;
}
#else
int main(){return 0;}
#endif

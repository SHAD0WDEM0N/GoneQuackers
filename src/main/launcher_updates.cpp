// Windows-only manual update coordinator. Public GitHub metadata and ZIP requests
// run off the UI thread. A copied instance of this EXE waits for clean shutdown,
// verifies the archive again, replaces only application files and restarts.
#include "launcher_updates.h"
#include "update_package.h"
#include "save_store.h"
#include "librecomp/game.hpp"
#include "json/json.hpp"
#include <atomic>
#include <mutex>
#include <thread>
#include <fstream>
#include <chrono>
#include <array>
#include <cstdio>
#include <algorithm>
#include <cstdlib>
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <winhttp.h>
#include <shellapi.h>
namespace dq::launcher_updates {
namespace fs=std::filesystem;
namespace {
using json=nlohmann::json;
constexpr const wchar_t* exe_name=L"GoinQuackersRecompiled.exe";
std::mutex mutex;
State status;
std::string installed;
std::optional<updates::Release> candidate;
fs::path workspace;
std::thread job;
std::atomic_bool cancelled{false};
std::atomic<HINTERNET> request{nullptr};
fs::path executable() {
    std::wstring path(32768,L'\0');auto size=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
    if(!size||size>=path.size())throw std::runtime_error("Could not locate the launcher executable.");
    path.resize(size);return path;
}
std::string utf8(const fs::path& path) {auto u=path.u8string();return {reinterpret_cast<const char*>(u.data()),u.size()};}
std::wstring wide(const std::string& value) {
    int count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),nullptr,0);
    if(count<=0)throw std::runtime_error("Invalid update text.");
    std::wstring result(count,L'\0');MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),result.data(),count);return result;
}
void set(Phase phase,const std::string& message,const std::string& version={},bool prerelease=false) {
    std::lock_guard lock(mutex);status={phase,message,version,prerelease};
}
void close_request(){auto handle=request.exchange(nullptr);if(handle)WinHttpCloseHandle(handle);}
struct Internet {HINTERNET handle{};~Internet(){if(handle)WinHttpCloseHandle(handle);}};
// Redirects remain HTTPS and are restricted to GitHub's release/CDN hosts.
std::vector<uint8_t> get(std::wstring url,uint64_t limit) {
    // Honor an explicitly supplied HTTP CONNECT proxy; otherwise use Windows'
    // automatic proxy settings. Credentials stay in the OS proxy configuration.
    std::wstring proxy,bypass;DWORD access=WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY;
    const char* configured=std::getenv("HTTPS_PROXY");if(!configured)configured=std::getenv("https_proxy");
    if(configured&&*configured) {
        auto address=wide(configured);URL_COMPONENTS parts{};parts.dwStructSize=sizeof(parts);
        parts.dwHostNameLength=parts.dwUserNameLength=parts.dwPasswordLength=DWORD(-1);
        if(!WinHttpCrackUrl(address.c_str(),0,0,&parts)||parts.nScheme!=INTERNET_SCHEME_HTTP||parts.dwUserNameLength||parts.dwPasswordLength)
            throw std::runtime_error("Use an HTTP proxy URL without embedded credentials, or configure the proxy in Windows settings.");
        proxy.assign(parts.lpszHostName,parts.dwHostNameLength);
        if(proxy.find(L':')!=std::wstring::npos)proxy=L"["+proxy+L"]";
        proxy+=L":"+std::to_wstring(parts.nPort);access=WINHTTP_ACCESS_TYPE_NAMED_PROXY;
        const char* exceptions=std::getenv("NO_PROXY");if(!exceptions)exceptions=std::getenv("no_proxy");
        if(exceptions&&*exceptions) {
            if(std::string(exceptions)=="*"){access=WINHTTP_ACCESS_TYPE_NO_PROXY;proxy.clear();}
            else {
                std::string input=exceptions,patterns;size_t start=0;
                while(start<input.size()) {
                    auto end=input.find(',',start);auto token=input.substr(start,end==std::string::npos?end:end-start);
                    auto first=token.find_first_not_of(" \t"),last=token.find_last_not_of(" \t");
                    if(first!=std::string::npos) {
                        token=token.substr(first,last-first+1);if(!patterns.empty())patterns+=';';
                        if(token.front()=='.')patterns+=token.substr(1)+";*"+token;else patterns+=token;
                    }
                    if(end==std::string::npos)break;start=end+1;
                }
                if(!patterns.empty())bypass=wide(patterns);
            }
        }
    }
    Internet session{WinHttpOpen(L"GoneQuackers-Updater/1",access,proxy.empty()?WINHTTP_NO_PROXY_NAME:proxy.c_str(),bypass.empty()?WINHTTP_NO_PROXY_BYPASS:bypass.c_str(),0)};
    if(!session.handle)throw std::runtime_error("Windows could not start an update connection.");
    WinHttpSetTimeouts(session.handle,5000,5000,5000,10000);
    for(int redirect=0;redirect<6;redirect++) {
        if(cancelled)throw std::runtime_error("Update cancelled.");
        URL_COMPONENTS parts{};parts.dwStructSize=sizeof(parts);parts.dwHostNameLength=parts.dwUrlPathLength=parts.dwExtraInfoLength=DWORD(-1);
        if(!WinHttpCrackUrl(url.c_str(),0,0,&parts)||parts.nScheme!=INTERNET_SCHEME_HTTPS||parts.nPort!=INTERNET_DEFAULT_HTTPS_PORT)
            throw std::runtime_error("An update URL is not a supported HTTPS address.");
        std::wstring host(parts.lpszHostName,parts.dwHostNameLength);
        if(host!=L"api.github.com"&&host!=L"github.com"&&host!=L"release-assets.githubusercontent.com"&&host!=L"objects.githubusercontent.com")
            throw std::runtime_error("An update redirect left GitHub's download servers.");
        std::wstring path(parts.lpszUrlPath,parts.dwUrlPathLength);if(parts.dwExtraInfoLength)path.append(parts.lpszExtraInfo,parts.dwExtraInfoLength);
        Internet connection{WinHttpConnect(session.handle,host.c_str(),parts.nPort,0)};
        if(!connection.handle)throw std::runtime_error("Could not connect to GitHub. Check your internet connection.");
        HINTERNET active=WinHttpOpenRequest(connection.handle,L"GET",path.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE);
        if(!active)throw std::runtime_error("Could not create the update request.");
        request=active;
        DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;WinHttpSetOption(active,WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy));
        bool good=!cancelled&&WinHttpSendRequest(active,L"Accept: application/vnd.github+json\r\n",DWORD(-1),WINHTTP_NO_REQUEST_DATA,0,0,0)&&WinHttpReceiveResponse(active,nullptr);
        if(!good){auto error=GetLastError();close_request();throw std::runtime_error(cancelled?"Update cancelled.":
            "GitHub could not be reached securely (Windows error "+std::to_string(error)+"). Check your internet connection and try again.");}
        DWORD code=0,size=sizeof(code);WinHttpQueryHeaders(active,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&code,&size,WINHTTP_NO_HEADER_INDEX);
        if(code==301||code==302||code==303||code==307||code==308) {
            DWORD length=0;WinHttpQueryHeaders(active,WINHTTP_QUERY_LOCATION,WINHTTP_HEADER_NAME_BY_INDEX,nullptr,&length,WINHTTP_NO_HEADER_INDEX);
            std::wstring location(length/sizeof(wchar_t),L'\0');
            good=length&&WinHttpQueryHeaders(active,WINHTTP_QUERY_LOCATION,WINHTTP_HEADER_NAME_BY_INDEX,location.data(),&length,WINHTTP_NO_HEADER_INDEX);
            close_request();if(!good)throw std::runtime_error("GitHub returned an invalid download redirect.");
            location.resize(wcslen(location.c_str()));url=std::move(location);continue;
        }
        if(code!=200){close_request();throw std::runtime_error(code==403||code==429?"GitHub's update service is rate limited. Please try again later.":"GitHub did not return the requested release. Please try again later.");}
        std::vector<uint8_t> data;std::array<uint8_t,65536> chunk{};
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::minutes(3);
        while(true) {
            if(cancelled||std::chrono::steady_clock::now()>deadline){close_request();throw std::runtime_error("Update cancelled or download timed out.");}
            DWORD count=0;
            if(!WinHttpReadData(active,chunk.data(),chunk.size(),&count)){close_request();throw std::runtime_error(cancelled?"Update cancelled.":"The update download was interrupted. Your installed files are unchanged.");}
            if(!count)break;
            if(data.size()+count>limit){close_request();throw std::runtime_error("The update response exceeded its size limit.");}
            data.insert(data.end(),chunk.begin(),chunk.begin()+count);
        }
        close_request();return data;
    }
    throw std::runtime_error("GitHub returned too many update redirects.");
}
void start(std::function<void()> work) {
    if(job.joinable())job.join();cancelled=false;
    job=std::thread([work=std::move(work)] {
        try {work();}catch(const std::exception& error){close_request();set(Phase::Error,error.what());}
    });
}
void write(const fs::path& path,const std::string& content) {
    std::ofstream file(path,std::ios::binary|std::ios::trunc);file.write(content.data(),content.size());file.close();
    if(!file)throw std::runtime_error("Could not stage the update. Check folder permissions and disk space.");
}
bool menu_fixture() {
    const char* flag=std::getenv("GQ_CONTROLLER_MENU_CHECK");if(!flag||std::string(flag)!="1")return false;
    std::ifstream marker("qa-only.txt");std::string text;std::getline(marker,text);
    if(text!="GQ_CONTROLLER_MENU_TEST"||!fs::is_regular_file("portable.txt"))throw std::runtime_error("Invalid update-menu QA folder.");
    return true;
}
std::vector<uint8_t> fixture_file(const fs::path& path,uint64_t limit) {
    auto size=fs::file_size(path);if(!size||size>limit)throw std::runtime_error("Invalid update QA fixture size.");
    std::vector<uint8_t> data(size);std::ifstream file(path,std::ios::binary);
    if(!file.read(reinterpret_cast<char*>(data.data()),size))throw std::runtime_error("Could not read update QA fixture.");return data;
}
uint64_t creation(HANDLE process) {
    FILETIME created{},exit{},kernel{},user{};
    if(!GetProcessTimes(process,&created,&exit,&kernel,&user))throw std::runtime_error("Could not identify the launcher session.");
    return (uint64_t(created.dwHighDateTime)<<32)|created.dwLowDateTime;
}
bool launch(const fs::path& path,const std::wstring& arguments,const fs::path& directory) {
    auto command=L"\""+path.wstring()+L"\""+arguments;
    STARTUPINFOW startup{};startup.cb=sizeof(startup);PROCESS_INFORMATION process{};
    bool good=CreateProcessW(path.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,directory.c_str(),&startup,&process);
    if(good){CloseHandle(process.hThread);CloseHandle(process.hProcess);}return good;
}
int apply_update_plan(const fs::path& plan_path,const std::string& current) {
    fs::path root,work;bool can_restart=false;
    try {
        if(fs::file_size(plan_path)>16384)throw std::runtime_error("Invalid updater plan size.");
        std::ifstream stream(plan_path);auto plan=json::parse(stream);
        if(plan.value("schema",0)!=1||plan.value("project",std::string{})!="GoneQuackers")throw std::runtime_error("Invalid updater plan.");
        root=fs::weakly_canonical(fs::u8path(plan.at("install").get<std::string>()));work=fs::weakly_canonical(plan_path).parent_path();
        auto relative=work.lexically_relative(root);
        if(relative.empty()||*relative.begin()!=".gq-updates"||std::distance(relative.begin(),relative.end())!=2||
            fs::weakly_canonical(executable())!=fs::weakly_canonical(work/"helper"/exe_name))throw std::runtime_error("The update helper is outside its installation workspace.");
        auto zip=work/"download.zip";auto version=plan.at("version").get<std::string>();auto digest=plan.at("sha256").get<std::string>();
        std::wstring arguments;
        if(plan.value("qa_smoke",false)) {
            std::ifstream marker(root/"qa-only.txt");std::string text;std::getline(marker,text);
            if(text!="GQ_UPDATER_TEST"||!fs::is_regular_file(root/"portable.txt"))throw std::runtime_error("Invalid updater QA workspace.");
            arguments=L" --startup-smoke --window 1180x812";
        }
        auto package=updates::read_package(zip,digest,version,current);
        auto pid=plan.at("parent_pid").get<DWORD>();
        if(!pid||pid==GetCurrentProcessId())throw std::runtime_error("Invalid launcher process.");
        HANDLE parent=OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
        if(parent) {
            bool correct=creation(parent)==plan.at("parent_created").get<uint64_t>();
            auto result=correct?WaitForSingleObject(parent,120000):WAIT_FAILED;CloseHandle(parent);
            if(!correct||result!=WAIT_OBJECT_0)throw std::runtime_error("The launcher did not finish closing. Installed files are unchanged.");
        }else if(GetLastError()!=ERROR_INVALID_PARAMETER)throw std::runtime_error("Could not wait for the launcher to close.");
        can_restart=true;
        // Keep cooperating game sessions and save imports out until replacement
        // finishes, including the gap between the launcher's preflight and exit.
        saves::Store protected_save(fs::u8path(plan.at("data_folder").get<std::string>())/"saves/controllerpak_1.mpk");
        auto save_error=protected_save.begin_session();
        if(!save_error.empty())throw std::runtime_error(save_error);
        updates::apply_files(root,work,package.files,{},[&] {
            // Another open launcher may already have installed a newer release.
            // Compare again under the installation lock, after the old process exits.
            auto metadata=root/"support/BUILD.json";
            if(fs::exists(metadata)) {
                if(fs::file_size(metadata)>512*1024)throw std::runtime_error("The installed build manifest is too large to verify.");
                std::ifstream file(metadata);auto build=json::parse(file);
                auto text=build.value("version",std::string{});
                if(!text.empty()) {
                    auto existing=updates::Version::parse(text),next=updates::Version::parse(version);
                    if(!existing)throw std::runtime_error("The installed build version cannot be verified.");
                    if(*next<*existing)throw std::runtime_error("A newer build is already installed. The update was cancelled without changing application files.");
                }
            }
        });
        protected_save.end_session();
        can_restart=false;
        write(work/"result.json",json{{"version",version},{"success",true}}.dump(2));
        if(!launch(root/exe_name,arguments,root))throw std::runtime_error("The update was installed, but the launcher could not restart. Open the game EXE again.");
        return 0;
    }catch(const updates::ApplyError& error) {
        can_restart=can_restart&&error.rollback_complete;
        MessageBoxW(nullptr,wide(error.what()).c_str(),L"GoneQuackers update",MB_OK|MB_ICONERROR);
    }catch(const std::exception& error) {
        MessageBoxW(nullptr,wide(error.what()).c_str(),L"GoneQuackers update",MB_OK|MB_ICONERROR);
    }
    if(can_restart&&!root.empty())launch(root/exe_name,L"",root);
    return 1;
}
}
void initialize(const std::string& current){installed=current;}
State state(){std::lock_guard lock(mutex);return status;}
bool busy(){auto phase=state().phase;return phase==Phase::Checking||phase==Phase::Downloading||phase==Phase::Installing;}
void check() {
    if(busy())return;
    set(Phase::Checking,"Checking published GitHub releases...");
    start([] {
        // Explicitly marked UI tests use local public-release fixtures, never the network.
        std::vector<uint8_t> data;
        if(menu_fixture()) {
            if(fs::is_regular_file("qa-releases.json"))data=fixture_file("qa-releases.json",4*1024*1024);
            else data={'[',']'};
        }else data=get(L"https://api.github.com/repos/SHAD0WDEM0N/GoneQuackers/releases?per_page=100",4*1024*1024);
        auto found=updates::select_release({data.begin(),data.end()},installed);
        {std::lock_guard lock(mutex);candidate=found;}
        if(found)set(Phase::Available,"A newer Windows build is available. Download it to verify the update before installation.",found->version,found->prerelease);
        else set(Phase::UpToDate,"No newer published Windows build is available. New builds appear here after the project owner publishes them.",installed);
    });
}
void download() {
    if(state().phase!=Phase::Available)return;
    updates::Release release;{std::lock_guard lock(mutex);if(!candidate)return;release=*candidate;}
    set(Phase::Downloading,"Downloading and verifying the Windows update...",release.version,release.prerelease);
    start([release] {
        auto root=executable().parent_path();
        auto stamp=std::to_string(std::chrono::system_clock::now().time_since_epoch().count());
        auto work=root/".gq-updates"/(stamp+"-"+std::to_string(GetCurrentProcessId()));
        for(auto parent=work;parent!=root;parent=parent.parent_path()) {
            auto attributes=GetFileAttributesW(parent.c_str());
            if(attributes!=INVALID_FILE_ATTRIBUTES&&(attributes&FILE_ATTRIBUTE_REPARSE_POINT))throw std::runtime_error("Update staging folders cannot be links or junctions.");
        }
        if(fs::exists(work))throw std::runtime_error("An update workspace already exists. Please try again.");
        fs::create_directories(work/"helper");
        write(work/"owner.txt","GoneQuackers updater workspace 1\n");
        auto data=menu_fixture()?fixture_file("qa-update.zip",release.bytes):get(wide(release.url),release.bytes);
        if(data.size()!=release.bytes||updates::sha256(data)!=release.sha256)throw std::runtime_error("The update download failed size/checksum verification. Installed files are unchanged.");
        write(work/"download.zip",{reinterpret_cast<const char*>(data.data()),data.size()});
        updates::read_package(work/"download.zip",release.sha256,release.version,installed);
        if(cancelled)throw std::runtime_error("Update cancelled. Installed files are unchanged.");
        for(const auto& name:{"GoinQuackersRecompiled.exe","SDL2.dll","dxcompiler.dll","dxil.dll","msvcp140.dll","msvcp140_atomic_wait.dll","vcruntime140.dll","vcruntime140_1.dll"})
            fs::copy_file(root/name,work/"helper"/name,fs::copy_options::none);
        json plan={{"schema",1},{"project","GoneQuackers"},{"install",utf8(root)},{"version",release.version},
            {"data_folder",utf8(recomp::get_config_path())},{"sha256",release.sha256},
            {"parent_pid",GetCurrentProcessId()},{"parent_created",creation(GetCurrentProcess())}};
        write(work/"plan.json",plan.dump(2));
        if(cancelled)throw std::runtime_error("Update cancelled. Installed files are unchanged.");
        {std::lock_guard lock(mutex);workspace=work;}
        set(Phase::Ready,"The update passed checksum and package verification. Install & Restart replaces application files and retains the previous files for recovery.",release.version,release.prerelease);
    });
}
std::string install() {
    if(state().phase!=Phase::Ready)return "Download and verify an update first.";
    fs::path work;{std::lock_guard lock(mutex);work=workspace;}
    if(!launch(work/"helper"/exe_name,L" --apply-update \""+(work/"plan.json").wstring()+L"\"",work/"helper"))return "Could not start the update helper. Installed files are unchanged.";
    set(Phase::Installing,"Closing the launcher to install the update...");return {};
}
void cancel(){cancelled=true;close_request();}
void shutdown(){cancel();if(job.joinable())job.join();}
int command_line(int argc,char** argv,const std::string& current) {
    try {
        // The helper can live in a Unicode installation path; CRT narrow argv uses
        // the system ANSI codepage, so take filesystem arguments from Win32 directly.
        int count=0;auto arguments=CommandLineToArgvW(GetCommandLineW(),&count);
        struct FreeArgs {LPWSTR* value;~FreeArgs(){if(value)LocalFree(value);}}free_args{arguments};
        auto path_argument=[&](int index){if(!arguments||index>=count)throw std::runtime_error("Invalid update arguments.");return fs::path(arguments[index]);};
        if(argc==2&&std::string(argv[1])=="--check-updates") {
            auto data=get(L"https://api.github.com/repos/SHAD0WDEM0N/GoneQuackers/releases?per_page=100",4*1024*1024);
            auto found=updates::select_release({data.begin(),data.end()},current);
            std::printf("UPDATE_ONLINE_PASS version=%s\n",found?found->version.c_str():"none");return 0;
        }
        if(argc==4&&std::string(argv[1])=="--check-update-download") {
            std::string url=argv[2];
            if(!url.starts_with("https://github.com/SHAD0WDEM0N/GoneQuackers/releases/download/"))throw std::runtime_error("Use this project's public release download URL.");
            auto data=get(wide(url),128ULL*1024*1024);
            if(updates::sha256(data)!=argv[3])throw std::runtime_error("Public release download checksum mismatch.");
            std::printf("UPDATE_DOWNLOAD_PASS bytes=%zu\n",data.size());return 0;
        }
        if(argc==3&&std::string(argv[1])=="--apply-update")return apply_update_plan(path_argument(2),current);
        if(argc==5&&std::string(argv[1])=="--check-update-package") {
            auto package=updates::read_package(path_argument(2),argv[3],argv[4],current);
            std::printf("UPDATE_PACKAGE_PASS files=%zu version=%s\n",package.files.size(),package.version.c_str());return 0;
        }
        if(argc==3&&std::string(argv[1])=="--check-update-feed") {
            auto path=path_argument(2);if(fs::file_size(path)>4*1024*1024)throw std::runtime_error("Release response too large.");
            std::ifstream file(path);std::string text{std::istreambuf_iterator<char>(file),{}};
            auto found=updates::select_release(text,current);
            std::printf("UPDATE_FEED_PASS version=%s\n",found?found->version.c_str():"none");return 0;
        }
    }catch(const std::exception& error){std::fprintf(stderr,"UPDATE_CHECK_FAIL %s\n",error.what());return 1;}
    return -1;
}
}

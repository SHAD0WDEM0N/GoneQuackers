// File replacement is confined to the packaged executable, runtime and assets.
// Failure rolls completed replacements back in reverse order; old files are kept.
#include "update_transaction.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <fstream>
#include <set>
#include <cctype>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif
namespace dq::updates {
namespace fs=std::filesystem;
namespace {
const std::set<std::string> runtime={"GoinQuackersRecompiled.exe","SDL2.dll","dxcompiler.dll","dxil.dll",
    "msvcp140.dll","msvcp140_atomic_wait.dll","vcruntime140.dll","vcruntime140_1.dll",
    "recomplauncher.json","recompcontrollerdb.txt","licenses/LICENSE","licenses/UPSTREAM.md"};
bool link(const fs::path& path) {
#ifdef _WIN32
    auto attributes=GetFileAttributesW(path.c_str());
    return attributes!=INVALID_FILE_ATTRIBUTES && (attributes&FILE_ATTRIBUTE_REPARSE_POINT);
#else
    return fs::is_symlink(fs::symlink_status(path));
#endif
}
void check_path(const fs::path& root,const fs::path& relative) {
    fs::path current=root;
    if(link(root))throw std::runtime_error("Update folders cannot be links or junctions.");
    for(const auto& part:relative) {
        current/=part;
        if(link(current))throw std::runtime_error("An update path is a link or junction.");
    }
}
struct InstallLock {
#ifdef _WIN32
    HANDLE file=INVALID_HANDLE_VALUE;
    explicit InstallLock(const fs::path& path){file=CreateFileW(path.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);if(file==INVALID_HANDLE_VALUE)throw std::runtime_error("Another update is running, or the installation folder is not writable.");}
    ~InstallLock(){CloseHandle(file);}
#else
    int file=-1;
    explicit InstallLock(const fs::path& path){file=::open(path.c_str(),O_RDWR|O_CREAT,0600);if(file<0||flock(file,LOCK_EX|LOCK_NB)){if(file>=0)::close(file);throw std::runtime_error("Another update is running, or the installation folder is not writable.");}}
    ~InstallLock(){::close(file);}
#endif
};
void durable_write(const fs::path& path,std::span<const uint8_t> data) {
    fs::create_directories(path.parent_path());
#ifdef _WIN32
    HANDLE file=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)throw std::runtime_error("Could not stage update files.");
    DWORD count=0;bool good=WriteFile(file,data.data(),static_cast<DWORD>(data.size()),&count,nullptr)&&count==data.size();
    good=good&&FlushFileBuffers(file);CloseHandle(file);
#else
    int file=::open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL,0600);if(file<0)throw std::runtime_error("Could not stage update files.");
    size_t count=0;bool good=true;
    while(count<data.size()){auto n=::write(file,data.data()+count,data.size()-count);if(n<=0){good=false;break;}count+=n;}
    good=good&&fsync(file)==0;::close(file);
#endif
    if(!good)throw std::runtime_error("Could not flush update files. Check disk space and permissions.");
}
void move(const fs::path& from,const fs::path& to) {
    fs::create_directories(to.parent_path());
#ifdef _WIN32
    if(!MoveFileExW(from.c_str(),to.c_str(),MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Could not replace an application file. Close other game instances and check folder permissions.");
#else
    fs::rename(from,to);
    int parent=::open(to.parent_path().c_str(),O_RDONLY|O_DIRECTORY);if(parent>=0){fsync(parent);::close(parent);}
#endif
}
}
std::optional<Version> Version::parse(const std::string& value) {
    std::string_view text=value;if(!text.empty()&&text.front()=='v')text.remove_prefix(1);
    std::array<unsigned,3> parts{};
    for(size_t i=0;i<3;i++) {
        auto dot=text.find('.');auto piece=i==2?text:text.substr(0,dot);
        if(piece.empty()||(piece.size()>1&&piece.front()=='0')||piece.size()>6)return {};
        auto result=std::from_chars(piece.data(),piece.data()+piece.size(),parts[i]);
        if(result.ec!=std::errc{}||result.ptr!=piece.data()+piece.size())return {};
        if(i<2){if(dot==std::string_view::npos)return {};text.remove_prefix(dot+1);}
    }
    return Version{parts[0],parts[1],parts[2]};
}
bool required_file(const std::string& path) {return runtime.contains(path);}
bool allowed_file(const std::string& path) {
    if(path.empty()||path.size()>240||path.front()=='/'||path.back()=='/'||path.find('\\')!=std::string::npos||path.find(':')!=std::string::npos)return false;
    fs::path parsed(path);
    for(const auto& part:parsed) {
        auto name=part.string();if(name.empty()||name=="."||name==".."||name.back()=='.'||name.back()==' ')return false;
        if(std::any_of(name.begin(),name.end(),[](unsigned char c){return c<32||c>126||c=='<'||c=='>'||c=='|'||c=='?'||c=='*';}))return false;
        std::string base=name.substr(0,name.find('.'));for(auto& c:base)c=static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if(base=="CON"||base=="PRN"||base=="AUX"||base=="NUL"||base=="CLOCK$"||
            (base.size()==4&&(base.starts_with("COM")||base.starts_with("LPT"))&&base[3]>='0'&&base[3]<='9'))return false;
    }
    if(path.find("//")!=std::string::npos)return false;
    if(runtime.contains(path)||path=="README-Windows.txt"||path=="support/BUILD.json")return true;
    static const std::set<std::string> extensions={".otf",".ttf",".svg",".txt",".css",".rcss",".ogg"};
    return path.starts_with("assets/")&&extensions.contains(parsed.extension().string());
}
void apply_files(const fs::path& input,const fs::path& work,const Files& files,const std::function<void(size_t)>& fault,const std::function<void()>& before_apply) {
    const auto root=fs::absolute(input).lexically_normal(),workspace=fs::absolute(work).lexically_normal();
    if(!fs::is_directory(root))throw std::runtime_error("The installation folder is missing.");
    auto relative=workspace.lexically_relative(root);
    if(relative.empty()||*relative.begin()!=".gq-updates"||std::distance(relative.begin(),relative.end())!=2)
        throw std::runtime_error("Invalid update workspace.");
    check_path(root,relative);check_path(root,".gq-updates/install.lock");fs::create_directories(root/".gq-updates");
    InstallLock lock(root/".gq-updates/install.lock");
    check_path(root,"support/BUILD.json");
    if(before_apply)before_apply();
    if(files.empty())throw std::runtime_error("The update has no application files.");
    if(fs::exists(workspace/"payload")||fs::exists(workspace/"rollback"))throw std::runtime_error("This update workspace has already been used. Download a fresh update.");
    std::set<std::string> folded;
    for(const auto& [name,data]:files) {
        if(!allowed_file(name))throw std::runtime_error("The update contains a non-application path.");
        auto lower=name;for(auto& c:lower)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if(!folded.insert(lower).second)throw std::runtime_error("The update contains duplicate paths.");
        check_path(root,fs::path(name));
        if(fs::exists(root/name)&&!fs::is_regular_file(root/name))throw std::runtime_error("An application file is replaced by a directory.");
        durable_write(workspace/"payload"/name,data);
    }
    struct Changed {std::string name;bool previous=false,installed=false;};
    std::vector<Changed> changed;
    std::string journal="GQUPDATE1\n";
    try {
        size_t count=0;
        for(const auto& [name,data]:files) {
            if(fault)fault(count);
            ++count;
            changed.push_back({name,fs::exists(root/name),false});auto& entry=changed.back();
            journal+=name+"|"+(entry.previous?"1":"0")+"\n";
            // A separate durable record per step also survives a helper interruption.
            durable_write(workspace/("step-"+std::to_string(count)+".txt"),
                {reinterpret_cast<const uint8_t*>(journal.data()),journal.size()});
            if(entry.previous)move(root/name,workspace/"rollback"/name);
            move(workspace/"payload"/name,root/name);entry.installed=true;
        }
    }catch(const std::exception& error) {
        bool good=true;
        for(auto it=changed.rbegin();it!=changed.rend();++it) {
            try {
                if(it->installed)fs::remove(root/it->name);
                if(it->previous&&fs::exists(workspace/"rollback"/it->name))move(workspace/"rollback"/it->name,root/it->name);
            }catch(...){good=false;}
        }
        throw ApplyError(std::string(error.what())+(good?" Previous application files were restored.":" Some files need manual recovery from the update rollback folder."),good);
    }
}
}

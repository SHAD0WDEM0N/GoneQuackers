// Protect the original pak format with verified snapshots and durable replacement.
// Session locks also exclude another EXE or a restore using the same save target.
// Backups contain complete pak files, never an arbitrary running-game snapshot.
// Imports validate all profiles and preserve displaced bytes; exports copy only the pak.
#include "save_store.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace dq::saves {
namespace fs = std::filesystem;
namespace {
constexpr size_t bank_size = 32768, limit = 62 * bank_size, keep = 10;
uint16_t word(std::span<const uint8_t> data, size_t pos) { return (data[pos] << 8) | data[pos+1]; }
std::vector<uint8_t> read(const fs::path& path) {
    const auto size = fs::file_size(path);
    if(size > limit) throw std::runtime_error("Save file is larger than a supported Controller Pak.");
    std::vector<uint8_t> data(size);
    std::ifstream file(path, std::ios::binary);
    if(!file || (size && !file.read(reinterpret_cast<char*>(data.data()), size)))
        throw std::runtime_error("Could not read save file.");
    return data;
}
std::string unique_id() {
    static std::atomic_uint count{0};
    auto stamp = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    std::ostringstream out;out << std::setw(20) << std::setfill('0') << stamp << '-' << std::setw(8) << count++;
    return out.str();
}
bool backup_name(const std::string& name) {
    if(name.size()!=40 || name.substr(0,7)!="backup-" || name.substr(36)!=".mpk" || name[27]!='-')return false;
    for(size_t i=7;i<36;i++)if(i!=27 && (name[i]<'0'||name[i]>'9'))return false;
    return true;
}
std::vector<fs::path> files(const fs::path& directory) {
    std::vector<fs::path> result;
    if(!fs::exists(directory))return result;
    for(const auto& entry:fs::directory_iterator(directory)) {
        if(!entry.is_symlink() && entry.is_regular_file() && backup_name(entry.path().filename().string()))result.push_back(entry.path());
    }
    std::sort(result.rbegin(),result.rend());return result;
}
std::string date(const fs::path& file) {
    const auto ms=std::stoll(file.filename().string().substr(7,20));
    const std::time_t seconds=ms/1000;std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm,&seconds);
#else
    localtime_r(&seconds,&tm);
#endif
    std::ostringstream out;out<<std::put_time(&tm,"%Y-%m-%d %H:%M:%S");return out.str();
}
// The old file is never removed first. Flush content before atomic replacement.
void replace(const fs::path& target, std::span<const uint8_t> data) {
    fs::create_directories(target.parent_path());
    fs::path temp=target;temp+=".tmp-"+unique_id();
    try {
#ifdef _WIN32
        HANDLE file=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file==INVALID_HANDLE_VALUE)throw std::runtime_error("Could not create temporary save file.");
        DWORD written=0;
        bool ok=WriteFile(file,data.data(),static_cast<DWORD>(data.size()),&written,nullptr) && written==data.size();
        ok=ok && FlushFileBuffers(file);CloseHandle(file);
        if(!ok)throw std::runtime_error("Could not flush save file; check free disk space and folder permissions.");
        if(!MoveFileExW(temp.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("Could not replace save file; the previous file is retained.");
#else
        int file=::open(temp.c_str(),O_WRONLY|O_CREAT|O_EXCL,0600);
        if(file<0)throw std::runtime_error("Could not create temporary save file.");
        size_t total=0;bool ok=true;
        while(total<data.size()) { auto n=::write(file,data.data()+total,data.size()-total);if(n<=0){ok=false;break;}total+=n; }
        ok=ok && fsync(file)==0;::close(file);
        if(!ok)throw std::runtime_error("Could not flush save file; check free disk space and folder permissions.");
        fs::rename(temp,target);
        int parent=::open(target.parent_path().c_str(),O_RDONLY|O_DIRECTORY);
        if(parent>=0){fsync(parent);::close(parent);}
#endif
    } catch(...) {std::error_code ec;fs::remove(temp,ec);throw;}
}
}

Inspection inspect(std::span<const uint8_t> data) {
    Inspection result;
    auto fail=[&](const char* error){result.error=error;return result;};
    if(data.empty() || data.size()>limit || data.size()%bank_size)return fail("Save file has an invalid size.");
    const size_t banks=data.size()/bank_size, start=3+2*banks, notes=(1+2*banks)*256;
    for(size_t copy:{0x60,0x80,0xC0})
        if(!std::equal(data.begin()+0x20,data.begin()+0x40,data.begin()+copy))return fail("Save file ID copies disagree.");
    uint16_t sum=0;for(size_t i=0x20;i<0x3C;i+=2)sum+=word(data,i);
    if(word(data,0x3C)!=sum || word(data,0x3E)!=uint16_t(0xFFF2-sum) || data[0x3A]!=banks)
        return fail("Save file ID checksum is invalid.");
    for(size_t bank=0;bank<banks;bank++) {
        const size_t table=(1+bank)*256, backup=(1+banks+bank)*256;
        if(!std::equal(data.begin()+table,data.begin()+table+256,data.begin()+backup))return fail("Save allocation table copies disagree.");
        uint8_t checksum=0;for(size_t i=(bank==0?start:1)*2;i<256;i++)checksum+=data[table+i];
        if(data[table+1]!=checksum)return fail("Save allocation checksum is invalid.");
    }
    std::vector<bool> owned(banks*128,false);
    for(size_t slot=0;slot<16;slot++) {
        const size_t note=notes+slot*32;
        if(std::all_of(data.begin()+note,data.begin()+note+6,[](uint8_t c){return c==0;}))continue;
        uint16_t page=word(data,note+6);
        while(true) {
            size_t bank=page>>8, index=page&255;
            if(bank>=banks || index>=128 || index<(bank==0?start:1) || owned[bank*128+index])
                return fail("Save contains an invalid, shared or cyclic page chain.");
            owned[bank*128+index]=true;
            page=word(data,(1+bank)*256+index*2);
            if(page==1)break;
        }
        std::string name;
        for(size_t i=note+16;i<note+32;i++) {
            uint8_t c=data[i];if(!c)continue;
            name+=c==0x0F?' ':c>=0x10&&c<=0x19?'0'+c-0x10:c>=0x1A&&c<=0x33?'A'+c-0x1A:'?';
        }
        while(!name.empty()&&name.back()==' ')name.pop_back();
        result.profiles.push_back(name.empty()?"Unnamed profile":name);
    }
    for(size_t bank=0;bank<banks;bank++)for(size_t index=bank==0?start:1;index<128;index++)
        if(!owned[bank*128+index] && word(data,(1+bank)*256+index*2)!=3)return fail("Save contains unreferenced allocated pages.");
    return result;
}

struct Store::Lock {
#ifdef _WIN32
    HANDLE handle=INVALID_HANDLE_VALUE;
#else
    int handle=-1;
#endif
    explicit Lock(const fs::path& path) {
        fs::create_directories(path.parent_path());
        fs::path lock=path;lock+=".lock";
#ifdef _WIN32
        handle=CreateFileW(lock.c_str(),GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        OVERLAPPED overlapped{};
        if(handle==INVALID_HANDLE_VALUE || !LockFileEx(handle,LOCKFILE_EXCLUSIVE_LOCK|LOCKFILE_FAIL_IMMEDIATELY,0,1,0,&overlapped)) {
            if(handle!=INVALID_HANDLE_VALUE)CloseHandle(handle);
            throw std::runtime_error("The save is in use by another game session. Close that session first.");
        }
#else
        handle=::open(lock.c_str(),O_RDWR|O_CREAT,0600);
        if(handle<0 || flock(handle,LOCK_EX|LOCK_NB)!=0) {
            if(handle>=0)::close(handle);
            throw std::runtime_error("The save is in use or its folder is not writable. Close other sessions and check permissions.");
        }
#endif
    }
    ~Lock() {
#ifdef _WIN32
        CloseHandle(handle);
#else
        ::close(handle);
#endif
    }
};
Store::Store(fs::path path):pak(fs::weakly_canonical(path)),directory(pak.parent_path()/"backups"/pak.stem()) {}
Store::~Store() = default;

std::string Store::snapshot(std::span<const uint8_t> data) {
    auto info=inspect(data);
    if(!info.error.empty())return info.error;
    // Empty allocations can occur between the game's delete/allocate/write calls.
    if(info.profiles.empty())return {};
    const auto existing=files(directory);
    for(const auto& previous:existing) {
        try {
            auto bytes=read(previous);
            if(!inspect(bytes).error.empty())continue;
            if(bytes==std::vector<uint8_t>(data.begin(),data.end()))return {};
            break;
        }catch(...){/* A damaged backup must not prevent a new valid snapshot. */}
    }
    fs::create_directories(directory);
    auto target=directory/("backup-"+unique_id()+".mpk");
    while(fs::exists(target))target=directory/("backup-"+unique_id()+".mpk");
    replace(target,data);
    if(read(target)!=std::vector<uint8_t>(data.begin(),data.end()))throw std::runtime_error("Backup verification failed.");
    // Remove only excess valid snapshots owned by this store, after verifying the new one.
    size_t valid=0;
    for(const auto& file:files(directory)) {
        try {if(!inspect(read(file)).error.empty())continue;}catch(...){continue;}
        if(++valid>keep){std::error_code ec;fs::remove(file,ec);}
    }
    return {};
}
std::string Store::prepare_locked() {
    if(!fs::exists(pak))return {};
    auto data=read(pak);auto info=inspect(data);
    if(!info.error.empty())return info.error+" Open Save Backups to restore a valid backup. The original file is untouched.";
    return snapshot(data);
}
std::string Store::prepare() {
    try {Lock lock(pak);return last_error=prepare_locked();}catch(const std::exception& e){return last_error=e.what();}
}
std::string Store::begin_session() {
    if(session)return {};
    try {
        auto lock=std::make_unique<Lock>(pak);
        auto error=prepare_locked();if(!error.empty())return last_error=error;
        session=std::move(lock);return last_error={};
    }catch(const std::exception& e){return last_error=e.what();}
}
void Store::end_session() {settle(true);session.reset();}
std::string Store::write(std::span<const uint8_t> data) {
    try {
        auto error=begin_session();if(!error.empty())return error;
        error=inspect(data).error;if(!error.empty())return last_error=error;
        // Never overwrite an externally damaged file with a freshly formatted pak.
        if(fs::exists(pak) && !inspect(read(pak)).error.empty())return last_error="Existing save is damaged; replacement was blocked. Restore a backup from the launcher.";
        replace(pak,data);
        pending_data.assign(data.begin(),data.end());dirty=true;changed=std::chrono::steady_clock::now();
        return last_error={};
    }catch(const std::exception& e){return last_error=e.what();}
}
std::string Store::settle(bool force) {
    if(!dirty || (!force && std::chrono::steady_clock::now()-changed<std::chrono::seconds(2)))return last_error;
    try {
        auto error=snapshot(pending_data);
        if(error.empty()){dirty=false;pending_data.clear();}
        // A successful backup of earlier bytes does not undo a later failed write.
        if(!error.empty())last_error=error;
        return last_error;
    }catch(const std::exception& e){return last_error=e.what();}
}
std::string Store::backup_now() {
    if(session)return last_error="Return to the launcher before managing saves.";
    return prepare();
}
std::vector<Backup> Store::backups() {
    std::vector<Backup> result;
    for(const auto& file:files(directory)) {
        try {auto info=inspect(read(file));if(info.error.empty())result.push_back({file.filename().string(),date(file),info.profiles});}catch(...){/* Keep unreadable files untouched. */}
    }
    return result;
}
Inspection Store::current() {
    try {if(!fs::exists(pak))return {};return inspect(read(pak));}catch(const std::exception& e){return {e.what(),{}};}
}
std::string Store::restore(const std::string& id) {
    try {
        if(session)return "Return to the launcher before managing saves.";
        Lock lock(pak);
        if(!backup_name(id))return "Invalid backup selection.";
        const fs::path source=directory/id;
        if(fs::is_symlink(source)||!fs::is_regular_file(source))return "Backup is unavailable.";
        auto data=read(source);auto error=inspect(data).error;if(!error.empty())return error;
        return replace_current(data);
    }catch(const std::exception& e){return last_error=e.what();}
}
std::string Store::replace_current(std::span<const uint8_t> data) {
    // Preserve the displaced bytes even if corrupt; recovery copies are never rotated.
    if(fs::exists(pak))replace(directory/"replaced"/("recovery-"+unique_id()+".mpk"),read(pak));
    replace(pak,data);dirty=false;pending_data.clear();return last_error={};
}
std::string Store::import_data(std::span<const uint8_t> data) {
    try {
        if(session)return "Return to the launcher before importing saves.";
        Lock lock(pak);auto error=inspect(data).error;
        if(!error.empty())return error;
        return replace_current(data);
    }catch(const std::exception& e){return last_error=e.what();}
}
std::string Store::export_file(const fs::path& destination) {
    try {
        if(session)return "Return to the launcher before exporting saves.";
        Lock lock(pak);auto target=fs::weakly_canonical(destination);
        auto relative=target.lexically_relative(directory);
        if(target==pak || target==directory || (!relative.empty() && *relative.begin()!=".."))
            return "Choose an export location outside the active save and its backup folder.";
        auto data=read(pak);auto error=inspect(data).error;if(!error.empty())return error;
        replace(target,data);return {};
    }catch(const std::exception& e){return e.what();}
}
}

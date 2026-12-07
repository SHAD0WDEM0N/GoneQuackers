// Runtime callbacks run on game threads. UI polls immutable summaries under the
// same mutex; it never touches pak memory or manages files during a live session.
// Import/export uses the same store lock and displaced-file preservation as recovery.
#include "save_protection.h"
#include "librecomp/game.hpp"
#include "librecomp/pak_io.hpp"
#include <map>
#include <mutex>
#include <cstdio>

namespace dq::save_protection {
namespace {
std::mutex mutex;
std::map<std::filesystem::path,std::unique_ptr<saves::Store>> stores;
std::string message;
bool have_written=false;
std::chrono::steady_clock::time_point saved_at;
saves::Store& get(const std::filesystem::path& path) {
    auto key=std::filesystem::weakly_canonical(path);
    auto& value=stores[key];if(!value)value=std::make_unique<saves::Store>(key);return *value;
}
saves::Store& standard() { return get(recomp::get_config_path()/"saves"/"controllerpak_1.mpk"); }
std::string before_load(const std::filesystem::path& path) {
    std::lock_guard lock(mutex);
    try {return get(path).begin_session();}catch(const std::exception& e){return e.what();}
}
std::string write(const std::filesystem::path& path,const uint8_t* data,size_t size) {
    std::lock_guard lock(mutex);
    std::string error;
    try {error=get(path).write({data,size});}catch(const std::exception& e){error=e.what();}
    if(error.empty()){have_written=true;message="Saving...";}
    else {message="Save failed: "+error;fprintf(stderr,"SAVE_PROTECTION_ERROR %s\n",error.c_str());}
    return error;
}
}
void initialize() {recomp::set_pak_io_callbacks({before_load,write});}
std::string prepare_launch() {
    std::lock_guard lock(mutex);
    try {return standard().prepare();}catch(const std::exception& e){return e.what();}
}
void finish() {
    std::lock_guard lock(mutex);
    for(auto& [path,store]:stores) {
        store->end_session();
        if(!store->error().empty())fprintf(stderr,"SAVE_PROTECTION_ERROR %s\n",store->error().c_str());
    }
}
void update() {
    std::lock_guard lock(mutex);bool pending=false;std::string error;
    for(auto& [path,store]:stores) {
        store->settle();pending|=store->pending();if(!store->error().empty())error=store->error();
    }
    if(!error.empty())message="Save protection: "+error;
    else if(have_written && !pending) {
        have_written=false;saved_at=std::chrono::steady_clock::now();message="Saved to disk";
        fprintf(stderr,"SAVE_PROTECTION_SAVED\n");
    } else if(!pending && std::chrono::steady_clock::now()-saved_at>std::chrono::seconds(4))message.clear();
}
std::string feedback() {std::lock_guard lock(mutex);return message;}
saves::Inspection current() {
    std::lock_guard lock(mutex);try{return standard().current();}catch(const std::exception& e){return {e.what(),{}};}
}
std::vector<saves::Backup> backups() {
    std::lock_guard lock(mutex);try{return standard().backups();}catch(const std::exception& e){message=e.what();return {};}
}
std::string backup_now() {
    std::lock_guard lock(mutex);try{return standard().backup_now();}catch(const std::exception& e){return e.what();}
}
std::string restore(const std::string& id) {
    std::lock_guard lock(mutex);try{return standard().restore(id);}catch(const std::exception& e){return e.what();}
}
std::string import_data(const std::vector<uint8_t>& data) {
    std::lock_guard lock(mutex);try{return standard().import_data(data);}catch(const std::exception& e){return e.what();}
}
std::string export_file(const std::filesystem::path& destination) {
    std::lock_guard lock(mutex);try{return standard().export_file(destination);}catch(const std::exception& e){return e.what();}
}
}

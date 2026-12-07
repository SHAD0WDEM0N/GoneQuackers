// Thread-safe bridge between runtime pak I/O and native launcher/save feedback.
#pragma once
#include "save_store.h"
namespace dq::save_protection {
#ifdef __EMSCRIPTEN__
// Browser storage keeps its existing IndexedDB synchronization policy.
inline void initialize() {}
inline std::string prepare_launch() { return {}; }
inline void finish() {}
inline void update() {}
inline void init_feedback_ui() {}
inline void update_feedback_ui() {}
inline std::string feedback() { return {}; }
inline saves::Inspection current() { return {}; }
inline std::vector<saves::Backup> backups() { return {}; }
inline std::string backup_now() { return {}; }
inline std::string restore(const std::string&) { return {}; }
inline std::string import_data(const std::vector<uint8_t>&) { return {}; }
inline std::string export_file(const std::filesystem::path&) { return {}; }
#else
void initialize();
std::string prepare_launch();
void finish();
void update();
void init_feedback_ui();
void update_feedback_ui();
std::string feedback();
saves::Inspection current();
std::vector<saves::Backup> backups();
std::string backup_now();
std::string restore(const std::string& id);
std::string import_data(const std::vector<uint8_t>& data);
std::string export_file(const std::filesystem::path& destination);
#endif
}

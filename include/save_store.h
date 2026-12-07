// Disk-only Controller Pak protection. No game memory, ROM data or save states.
// Store owns an exclusive session lock; callers serialize access to each instance.
#pragma once
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace dq::saves {
struct Inspection { std::string error; std::vector<std::string> profiles; };
Inspection inspect(std::span<const uint8_t> data);
struct Backup { std::string id, date; std::vector<std::string> profiles; };
class Store {
public:
    explicit Store(std::filesystem::path pak);
    ~Store();
    Store(const Store&) = delete;
    Store& operator=(const Store&) = delete;
    std::string prepare(); // Validate and protect an existing save; never repair silently.
    std::string begin_session(); // Hold the disk lock until end_session/destruction.
    void end_session();
    std::string write(std::span<const uint8_t> data);
    std::string settle(bool force = false); // Snapshot after two seconds without writes.
    std::string backup_now();
    std::string restore(const std::string& id);
    std::string import_data(std::span<const uint8_t> data);
    std::string export_file(const std::filesystem::path& destination);
    std::vector<Backup> backups();
    Inspection current();
    bool pending() const { return dirty; }
    const std::string& error() const { return last_error; }
    const std::filesystem::path& path() const { return pak; }
private:
    struct Lock;
    std::filesystem::path pak, directory;
    std::unique_ptr<Lock> session;
    std::vector<uint8_t> pending_data;
    std::chrono::steady_clock::time_point changed;
    bool dirty = false;
    std::string last_error;
    std::string snapshot(std::span<const uint8_t> data);
    std::string prepare_locked();
    std::string replace_current(std::span<const uint8_t> data);
};
}

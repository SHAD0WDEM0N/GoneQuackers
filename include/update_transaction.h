// Update policy shared by the Windows updater and isolated filesystem tests.
// Only player-package paths are writable. Player data is never part of a transaction.
#pragma once
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include <cstdint>
#include <stdexcept>
#include <span>
#include <compare>
namespace dq::updates {
struct Version {
    unsigned major{},minor{},patch{};
    auto operator<=>(const Version&) const = default;
    static std::optional<Version> parse(const std::string& text);
};
bool allowed_file(const std::string& relative);
bool required_file(const std::string& relative);
using Files=std::map<std::string,std::vector<uint8_t>>;
struct ApplyError:std::runtime_error {
    bool rollback_complete;
    ApplyError(const std::string& error,bool rolled_back):std::runtime_error(error),rollback_complete(rolled_back){}
};
// Workspace must be a fresh child of install/.gq-updates/. Verified payloads are
// written and flushed before touching the installed files. Retains rollback files.
void apply_files(const std::filesystem::path& install,const std::filesystem::path& workspace,
    const Files& files,const std::function<void(size_t)>& before_replace = {},
    const std::function<void()>& before_apply = {});
}

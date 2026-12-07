// GitHub release selection and fully verified Windows ZIP payloads.
#pragma once
#include "update_transaction.h"
namespace dq::updates {
struct Release {
    std::string version,url,sha256;
    uint64_t bytes=0;
    bool prerelease=false;
};
struct Package {Files files;std::string version,source;};
std::optional<Release> select_release(const std::string& json,const std::string& current);
std::string sha256(std::span<const uint8_t> data);
Package read_package(const std::filesystem::path& zip,const std::string& digest,
    const std::string& version,const std::string& current);
}

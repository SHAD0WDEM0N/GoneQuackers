// Downloads are authenticated by GitHub's asset SHA-256 over HTTPS. The package
// manifest then confines writes to the runtime/assets and binds every payload hash.
#include "update_package.h"
#include "json/json.hpp"
#include "miniz.h"
#include <fstream>
#include <set>
#include <algorithm>
#include <array>
#include <cctype>
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <bcrypt.h>
namespace dq::updates {
namespace {
using json=nlohmann::json;
constexpr uint64_t zip_limit=128ULL*1024*1024,expanded_limit=256ULL*1024*1024;
constexpr const char* repository="https://github.com/SHAD0WDEM0N/GoneQuackers";
bool digest_valid(const std::string& text) {
    return text.size()==64&&std::all_of(text.begin(),text.end(),[](unsigned char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});
}
void require(bool value,const char* error){if(!value)throw std::runtime_error(error);}
std::vector<uint8_t> read(const std::filesystem::path& path) {
    auto size=std::filesystem::file_size(path);require(size>0&&size<=zip_limit,"The update archive has an invalid size.");
    std::vector<uint8_t> data(size);std::ifstream file(path,std::ios::binary);
    require(bool(file.read(reinterpret_cast<char*>(data.data()),size)),"Could not read the update archive.");return data;
}
}
std::string sha256(std::span<const uint8_t> data) {
    BCRYPT_ALG_HANDLE algorithm{};BCRYPT_HASH_HANDLE hash{};
    if(BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)throw std::runtime_error("Windows could not initialize SHA-256 verification.");
    std::array<uint8_t,32> output{};
    bool good=BCryptCreateHash(algorithm,&hash,nullptr,0,nullptr,0,0)>=0;
    good=good&&BCryptHashData(hash,const_cast<PUCHAR>(data.data()),static_cast<ULONG>(data.size()),0)>=0;
    good=good&&BCryptFinishHash(hash,output.data(),output.size(),0)>=0;
    if(hash)BCryptDestroyHash(hash);BCryptCloseAlgorithmProvider(algorithm,0);
    require(good,"Windows could not verify the update checksum.");
    std::string result;for(auto c:output){result+="0123456789abcdef"[c>>4];result+="0123456789abcdef"[c&15];}return result;
}
std::optional<Release> select_release(const std::string& input,const std::string& current) {
    auto installed=Version::parse(current);require(bool(installed),"The installed version cannot be compared.");
    auto releases=json::parse(input);require(releases.is_array(),"GitHub returned an unexpected release response.");
    std::optional<Release> best;
    for(const auto& release:releases) {
        if(!release.is_object()||release.value("draft",false))continue;
        auto tag=release.value("tag_name",std::string{});auto version=Version::parse(tag);
        if(!version||tag.empty()||tag.front()!='v'||*version<=*installed)continue;
        if(best&&*version<=*Version::parse(best->version))continue;
        auto name="GoneQuackers-windows-x64-"+tag+".zip";
        if(!release.contains("assets")||!release["assets"].is_array())continue;
        for(const auto& asset:release["assets"]) {
            if(asset.value("name",std::string{})!=name)continue;
            auto digest=asset.value("digest",std::string{});
            require(digest.starts_with("sha256:")&&digest_valid(digest.substr(7)),"The newer release has no GitHub SHA-256 checksum. It cannot be installed automatically.");
            auto url=asset.value("browser_download_url",std::string{});
            require(url==std::string(repository)+"/releases/download/"+tag+"/"+name,"The Windows asset is not hosted by this project's GitHub release.");
            auto bytes=asset.value("size",uint64_t{});require(bytes>0&&bytes<=zip_limit,"The Windows update is unexpectedly large.");
            best=Release{tag.substr(1),url,digest.substr(7),bytes,release.value("prerelease",false)};break;
        }
    }
    return best;
}
Package read_package(const std::filesystem::path& path,const std::string& digest,const std::string& version,const std::string& current) {
    auto next=Version::parse(version),installed=Version::parse(current);
    require(next&&installed&&*next>*installed,"An update must be newer than the installed version.");
    auto bytes=read(path);require(digest_valid(digest)&&sha256(bytes)==digest,"Update archive checksum mismatch. The installed files are untouched.");
    mz_zip_archive archive{};require(mz_zip_reader_init_mem(&archive,bytes.data(),bytes.size(),0),"Could not open the Windows update ZIP.");
    struct Close {mz_zip_archive* zip;~Close(){mz_zip_reader_end(zip);}}close{&archive};
    Files files;std::set<std::string> folded;uint64_t total=0;
    auto count=mz_zip_reader_get_num_files(&archive);require(count>0&&count<=1024,"The update has an invalid file count.");
    const std::string prefix="GoneQuackers-windows-x64/";
    for(mz_uint i=0;i<count;i++) {
        mz_zip_archive_file_stat stat{};require(mz_zip_reader_file_stat(&archive,i,&stat),"Could not read the update file list.");
        require(!stat.m_is_directory&&!stat.m_is_encrypted&&((stat.m_external_attr>>16)&0170000)!=0120000,"Update entries must be ordinary, unencrypted files.");
        std::string full=stat.m_filename;require(full.starts_with(prefix),"The update has an unexpected root folder.");
        auto name=full.substr(prefix.size());require(allowed_file(name),"The update contains a non-application file or unsafe path.");
        auto lower=name;for(auto& c:lower)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        require(folded.insert(lower).second,"The update contains duplicate file paths.");
        total+=stat.m_uncomp_size;require(total<=expanded_limit&&stat.m_uncomp_size<=64ULL*1024*1024,"The expanded update is unexpectedly large.");
        auto& data=files[name];data.resize(static_cast<size_t>(stat.m_uncomp_size));
        require(mz_zip_reader_extract_to_mem(&archive,i,data.data(),data.size(),0),"An update file failed decompression or its CRC check.");
        if(data.size()>=4) {
            uint32_t word=(uint32_t(data[0])<<24)|(uint32_t(data[1])<<16)|(uint32_t(data[2])<<8)|data[3];
            require(word!=0x80371240&&word!=0x37804012&&word!=0x40123780,"ROM data cannot be installed as an update.");
        }
    }
    auto build=files.find("support/BUILD.json");require(build!=files.end()&&build->second.size()<512*1024,"The update manifest is missing or too large.");
    auto manifest=json::parse(build->second);
    require(manifest.value("project",std::string{})=="GoneQuackers"&&manifest.value("repository",std::string{})==repository&&
        manifest.value("target",std::string{})=="windows-x86_64-msvc"&&manifest.value("msvc_runtime_included",false),"This is not a complete GoneQuackers Windows package.");
    require(manifest.value("update_schema",0)==1&&manifest.value("version",std::string{})==version,"The update package version or update format is incompatible.");
    auto source=manifest.value("published_source_commit",std::string{});
    require((source.size()==40||source.size()==64)&&std::all_of(source.begin(),source.end(),[](unsigned char c){return std::isxdigit(c);}),"The update has no published source revision.");
    require(manifest.contains("files_sha256")&&manifest["files_sha256"].is_object(),"The payload manifest is missing.");
    auto hashes=manifest["files_sha256"];
    require(files.contains("README-Windows.txt")&&files.size()==hashes.size()+2,"The update has missing or unmanifested files.");
    for(const auto& [name,data]:files) {
        if(name=="support/BUILD.json"||name=="README-Windows.txt")continue;
        require(hashes.contains(name)&&hashes[name].is_string()&&sha256(data)==hashes[name].get<std::string>(),"An update payload checksum does not match its manifest.");
        auto extension=std::filesystem::path(name).extension().string();
        if(extension==".exe"||extension==".dll") {
            require(data.size()>=64&&data[0]=='M'&&data[1]=='Z',"The update contains an invalid Windows binary.");
            uint32_t offset=uint32_t(data[60])|(uint32_t(data[61])<<8)|(uint32_t(data[62])<<16)|(uint32_t(data[63])<<24);
            require(offset<=data.size()-26&&data[offset]=='P'&&data[offset+1]=='E'&&data[offset+2]==0&&data[offset+3]==0&&
                data[offset+4]==0x64&&data[offset+5]==0x86&&data[offset+24]==0x0b&&data[offset+25]==0x02,"The update requires Windows x64 binaries.");
        }
    }
    for(const auto& required:{"GoinQuackersRecompiled.exe","SDL2.dll","dxcompiler.dll","dxil.dll","msvcp140.dll","msvcp140_atomic_wait.dll","vcruntime140.dll","vcruntime140_1.dll","recomplauncher.json","recompcontrollerdb.txt","licenses/LICENSE","licenses/UPSTREAM.md"})
        require(files.contains(required)&&hashes.contains(required),"The update is missing required runtime files.");
    require(std::any_of(files.begin(),files.end(),[](const auto& item){return item.first.starts_with("assets/");}),"Launcher assets are missing.");
    return {std::move(files),version,source};
}
}

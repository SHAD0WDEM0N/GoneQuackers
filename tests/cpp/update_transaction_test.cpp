// Generated application bytes and private temp folders only. No actual game data.
#include "update_transaction.h"
#include <fstream>
#include <iostream>
using namespace dq::updates;
namespace fs=std::filesystem;
void require(bool value,const char* error){if(!value)throw std::runtime_error(error);}
void put(const fs::path& path,const std::string& data){fs::create_directories(path.parent_path());std::ofstream file(path,std::ios::binary);file<<data;}
std::string read(const fs::path& path){std::ifstream file(path,std::ios::binary);return {std::istreambuf_iterator<char>(file),{}};}
bool rejected(const std::function<void()>& action){try{action();return false;}catch(const std::exception&){return true;}}
int main(int argc,char** argv){
    fs::path base=argc==2?fs::path(argv[1]):fs::temp_directory_path()/"gq-update-test";
    require(!fs::exists(base),"test folder must be fresh");fs::create_directories(base);
    try {
        require(Version::parse("v0.1.24")>Version::parse("0.1.23"),"version comparison");
        require(Version::parse("0.10.0")>Version::parse("0.9.99"),"numeric comparison");
        for(auto version:{"1.2","1.2.3.4","1.2.3-rc1","-1.2.3","01.2.3","99999999.0.0","1.2.x"})require(!Version::parse(version),"invalid version accepted");
        for(auto path:{"../saves/a.mpk","assets/../saves/a.mpk","C:/foo.txt","assets/test:payload.txt","assets/CON.txt","assets/name. /x.txt","assets\\a.txt","assets/a.txt/","assets//x.txt","portable.txt","graphics.json","saves/controllerpak_1.mpk","mods/foo.txt","game.z64","assets/fake.exe"})require(!allowed_file(path),"unsafe path accepted");
        require(allowed_file("GoinQuackersRecompiled.exe")&&allowed_file("assets/launcher/theme.ogg"),"normal application path rejected");
        Files files{{"GoinQuackersRecompiled.exe",{'n','e','w'}},{"assets/launcher/test.svg",{'s','v','g'}}};
        auto root=base/"install";fs::create_directories(root);
        put(root/"GoinQuackersRecompiled.exe","old");put(root/"portable.txt","portable");
        put(root/"saves/controllerpak_1.mpk","private-save");put(root/"graphics.json","settings");put(root/"game.z64","private-rom");put(root/"mods/local.txt","mod");
        auto work=root/".gq-updates/first";
        apply_files(root,work,files);
        require(read(root/"GoinQuackersRecompiled.exe")=="new","EXE updated");
        require(read(work/"rollback/GoinQuackersRecompiled.exe")=="old","old EXE retained");
        require(read(root/"saves/controllerpak_1.mpk")=="private-save"&&read(root/"graphics.json")=="settings"&&read(root/"game.z64")=="private-rom"&&read(root/"portable.txt")=="portable"&&read(root/"mods/local.txt")=="mod","player files touched");
        require(rejected([&]{apply_files(root,work,files);}),"reused workspace accepted");
        Files next{{"GoinQuackersRecompiled.exe",{'b','a','d'}},{"assets/new.txt",{'x'}}};
        bool rolled_back=false;
        try {apply_files(root,root/".gq-updates/rollback-test",next,[](size_t count){if(count==1)throw std::runtime_error("injected replacement failure");});}
        catch(const ApplyError& error){rolled_back=error.rollback_complete;}
        require(rolled_back&&read(root/"GoinQuackersRecompiled.exe")=="new"&&!fs::exists(root/"assets/new.txt"),"failed update did not roll back");
        require(rejected([&]{apply_files(root,base/"outside",files);}),"outside workspace accepted");
        require(rejected([&]{apply_files(root,root/".gq-updates/precondition",files,{},[]{throw std::runtime_error("installed version changed");});}),"failed precondition accepted");
        require(read(root/"GoinQuackersRecompiled.exe")=="new","precondition failure changed application files");
        require(rejected([&]{apply_files(root,root/".gq-updates/private-data",{{"saves/controllerpak_1.mpk",{'x'}}});}),"save update accepted");
        require(read(root/"saves/controllerpak_1.mpk")=="private-save","rejected update damaged save");
        require(rejected([&]{apply_files(root,root/".gq-updates/duplicate",{{"assets/a.txt",{'a'}},{"assets/A.txt",{'b'}}});}),"case-insensitive duplicate accepted");
#ifndef _WIN32
        auto linked=base/"linked";fs::create_directory_symlink(root,linked);
        require(rejected([&]{apply_files(linked,linked/".gq-updates/symlink",files);}),"symlinked installation accepted");
        fs::create_directory_symlink(base,root/"assets/escape");
        require(rejected([&]{apply_files(root,root/".gq-updates/asset-link",{{"assets/escape/private.txt",{'x'}}});}),"symlinked asset accepted");
        require(!fs::exists(base/"private.txt"),"wrote through symlink");
#endif
        std::cout<<"UPDATE_TRANSACTION_PASS\n";fs::remove_all(base);return 0;
    }catch(const std::exception& error){std::cerr<<"UPDATE_TRANSACTION_FAIL "<<error.what()<<" folder="<<base<<'\n';return 1;}
}

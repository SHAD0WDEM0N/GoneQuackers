// Synthetic Controller Pak fixtures: format/layout only, no game-derived payload.
// Exercises the real disk store including process locks, replacement and recovery.
#include "save_store.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace dq::saves;
namespace fs=std::filesystem;
void require(bool value,const char* what){if(!value)throw std::runtime_error(what);}
void w(std::vector<uint8_t>& d,size_t at,uint16_t v){d[at]=v>>8;d[at+1]=v;}
std::vector<uint8_t> fixture(uint8_t payload=0,bool empty=false){
    std::vector<uint8_t> d(32768);d[0x3A]=1;
    uint16_t sum=0;for(size_t i=0x20;i<0x3C;i+=2)sum+=uint16_t(d[i]<<8|d[i+1]);
    w(d,0x3C,sum);w(d,0x3E,0xFFF2-sum);
    for(size_t copy:{0x60,0x80,0xC0})std::copy(d.begin()+0x20,d.begin()+0x40,d.begin()+copy);
    for(size_t page=5;page<128;page++)w(d,256+page*2,3);
    if(!empty){d[768]='T';d[772]=1;w(d,774,5);w(d,266,1);d[784]=0x1A;d[785]=0x1B;d[786]=0x1C;d[1280]=payload;}
    uint8_t checksum=0;for(size_t i=266;i<512;i++)checksum+=d[i];d[257]=checksum;
    std::copy(d.begin()+256,d.begin()+512,d.begin()+512);return d;
}
std::vector<uint8_t> larger_fixture(size_t banks){
    std::vector<uint8_t> d(banks*32768);d[0x3A]=banks;
    uint16_t sum=0;for(size_t i=0x20;i<0x3C;i+=2)sum+=uint16_t(d[i]<<8|d[i+1]);
    w(d,0x3C,sum);w(d,0x3E,0xFFF2-sum);
    for(size_t copy:{0x60,0x80,0xC0})std::copy(d.begin()+0x20,d.begin()+0x40,d.begin()+copy);
    const size_t note=(1+2*banks)*256;d[note]='T';d[note+4]=1;w(d,note+6,((banks-1)<<8)|1);
    for(size_t bank=0;bank<banks;bank++){
        size_t table=(1+bank)*256,start=bank==0?3+2*banks:1;
        for(size_t page=start;page<128;page++)w(d,table+page*2,3);
        if(bank==banks-1)w(d,table+2,1);
        uint8_t checksum=0;for(size_t i=start*2;i<256;i++)checksum+=d[table+i];d[table+1]=checksum;
        std::copy(d.begin()+table,d.begin()+table+256,d.begin()+(1+banks+bank)*256);
    }
    return d;
}
void put(const fs::path& p,const std::vector<uint8_t>& d){fs::create_directories(p.parent_path());std::ofstream f(p,std::ios::binary);f.write(reinterpret_cast<const char*>(d.data()),d.size());require(bool(f),"fixture write");}
std::vector<uint8_t> get(const fs::path& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char** argv){
    fs::path root=argc==2?fs::path(argv[1]):fs::temp_directory_path()/"gq-save-store-test";
    require(!fs::exists(root),"test folder must be fresh");fs::create_directories(root);
    int passed=0;auto pass=[&](const char* what){++passed;std::cout<<"PASS "<<what<<'\n';};
    try {
        auto original=fixture();auto pak=root/"saves/controllerpak_1.mpk";
        require(inspect(original).error.empty(),"valid synthetic pak");
        require(inspect(original).profiles==std::vector<std::string>{"ABC"},"decoded profiles");
        auto bad=original;bad[0x60]^=1;require(!inspect(bad).error.empty(),"bad ID rejected");
        bad=original;bad.resize(1024);require(!inspect(bad).error.empty(),"truncation rejected");
        bad=original;bad[512]^=1;require(!inspect(bad).error.empty(),"inode backup rejected");
        bad=original;w(bad,774,4);require(!inspect(bad).error.empty(),"out-of-range chain rejected");
        bad=original;std::copy(bad.begin()+768,bad.begin()+800,bad.begin()+800);require(!inspect(bad).error.empty(),"shared chain rejected");
        pass("pak structure and profile names");
        require(inspect(larger_fixture(2)).error.empty(),"two-bank image supported");
        require(inspect(larger_fixture(62)).error.empty(),"maximum-bank image supported");
        pass("larger emulator pak compatibility");
        Store store(pak);require(store.prepare().empty()&&!fs::exists(pak),"fresh launch does not create pak");
        require(store.write(original).empty(),"first write");require(get(pak)==original,"current bytes exact");
        require(store.pending(),"writes await quiet snapshot");require(store.settle(true).empty(),"snapshot");
        require(store.backups().size()==1,"first snapshot");
        auto first=store.backups().front().id;
        require(store.write(original).empty()&&store.settle(true).empty(),"same write");
        require(store.backups().size()==1,"identical data deduplicated");pass("new save, disk replacement, deduplication");
        require(!store.export_file(root/"exports/live.mpk").empty(),"live-session export refused");
        require(!store.import_data(original).empty(),"live-session import refused");
        Store other(pak);require(!other.prepare().empty(),"second session excluded");
        require(!other.restore(first).empty(),"restore excluded by session lock");
        require(!store.restore(first).empty(),"own live session cannot restore");
        require(get(pak)==original,"locked operation preserves file");pass("session and restore exclusion");
        require(!store.write(bad).empty()&&get(pak)==original,"invalid new pak never replaces current");
        require(store.write(fixture(42)).empty(),"good write clears earlier failure");
        require(!store.write(bad).empty(),"invalid later write");
        require(!store.settle(true).empty()&&!store.error().empty(),"backup does not mask failed game write");
        pass("invalid write preserves original");
        for(int i=1;i<=14;i++)require(store.write(fixture(i)).empty()&&store.settle(true).empty(),"rotating snapshots");
        require(store.backups().size()==10,"bounded history");
        auto chosen=store.backups().back();auto selected=get(pak.parent_path()/"backups/controllerpak_1"/chosen.id);
        require(store.write(fixture(0,true)).empty()&&store.settle(true).empty(),"empty pak write");
        require(store.backups().size()==10,"empty pak does not rotate useful snapshots");
        store.end_session();require(store.restore(chosen.id).empty(),"restore valid backup");
        require(get(pak)==selected,"restored bytes exact");
        size_t displaced=0;for(const auto& e:fs::directory_iterator(pak.parent_path()/"backups/controllerpak_1/replaced"))if(e.is_regular_file())++displaced;
        require(displaced==1,"displaced file retained");
        auto exported=root/"exports/profiles.mpk";
        require(store.export_file(exported).empty()&&get(exported)==selected,"export contains every profile byte");
        require(!store.export_file(pak).empty(),"export cannot overwrite active pak");
        auto transfer=root/"another-install/saves/controllerpak_1.mpk";Store imported(transfer);
        require(imported.import_data(get(exported)).empty()&&get(transfer)==selected,"import into new installation");
        auto rejected_data=selected;rejected_data.resize(9);
        require(!imported.import_data(rejected_data).empty()&&get(transfer)==selected,"invalid import preserves active save");
        require(imported.import_data(original).empty(),"replacement import");
        size_t preserved=0;for(const auto& e:fs::directory_iterator(transfer.parent_path()/"backups/controllerpak_1/replaced"))if(e.is_regular_file()&&get(e.path())==selected)++preserved;
        require(preserved==1,"import preserves displaced profiles");
        pass("profile export and import across installations");
        require(!store.restore("../controllerpak_1.mpk").empty(),"path traversal rejected");pass("rotation and restore preserve displaced data");
        bad=original;bad.resize(33);put(pak,bad);
        require(!store.prepare().empty()&&get(pak)==bad,"corruption not formatted away");
        require(!store.write(original).empty()&&get(pak)==bad,"corruption blocks new session");
        require(store.restore(chosen.id).empty()&&get(pak)==selected,"explicit restore recovers corrupt pak");
        bool found=false;for(const auto& e:fs::directory_iterator(pak.parent_path()/"backups/controllerpak_1/replaced"))found|=get(e.path())==bad;
        require(found,"corrupt displaced bytes retained");pass("explicit corruption recovery");
        auto target=pak.parent_path()/"backups/controllerpak_1"/chosen.id;put(target,bad);
        auto before=get(pak);require(!store.restore(chosen.id).empty()&&get(pak)==before,"corrupt backup rejected");
        require(store.backups().size()==9,"corrupt backups hidden, not deleted");pass("corrupt backup cannot replace a save");
        // Force a real I/O failure: a directory cannot be replaced by a pak file.
        auto blocked=root/"blocked/controllerpak_1.mpk";fs::create_directories(blocked);
        Store failure(blocked);require(!failure.write(original).empty()&&fs::is_directory(blocked),"failed write retains destination");
        pass("I/O errors propagate without deleting destination");
        auto no_backup=root/"no-backup/controllerpak_1.mpk";put(no_backup,original);
        put(no_backup.parent_path()/"backups/controllerpak_1",{1});
        Store backup_failure(no_backup);
        require(!backup_failure.prepare().empty()&&get(no_backup)==original,"unwritable backup destination preserves current");
        pass("backup I/O failure blocks an unprotected session");
#ifndef _WIN32
        auto link=root/"linked/controllerpak_1.mpk";fs::create_directories(link.parent_path());fs::create_symlink(pak,link);
        Store linked(link);require(linked.write(fixture(99)).empty(),"symlink write");
        require(fs::is_symlink(link)&&get(pak)==fixture(99),"symlink preserved and target updated");linked.end_session();
        pass("symlink target and shared lock");
#endif
        std::cout<<"SAVE_STORE_PASS cases="<<passed<<'\n';fs::remove_all(root);return 0;
    }catch(const std::exception& error){std::cerr<<"SAVE_STORE_FAIL "<<error.what()<<" folder="<<root<<'\n';return 1;}
}

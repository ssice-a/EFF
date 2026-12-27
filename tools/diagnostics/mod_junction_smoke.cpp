// Standalone Windows C++17 smoke test. No game installation or symlink privilege needed.
#define NOMINMAX
#include <cmath>
#include <iostream>
#include <map>
#include <sstream>
#include "../../src/eiem_global_settings.h"
#include "../../src/eiem_mod_directory.h"

namespace fs=std::filesystem;
using EiemModDirectory::Roots;

void Check(bool ok,const char* message){
  if(!ok)throw std::runtime_error(message);
}

// Build a real NTFS junction without invoking a shell.
struct Fixture {
  fs::path base;
  std::vector<fs::path> links;
  ~Fixture(){
    // Remove even dangling and cyclic junctions before traversing the tree.
    for(const auto& path:links)RemoveDirectoryW(path.c_str());
    std::error_code ec;
    fs::remove_all(base,ec);
  }
  void Junction(const fs::path& path,const fs::path& target,bool trailingSlash=false){
    std::wstring name=L"\\??\\"+target.wstring();
    if(trailingSlash&&!name.empty()&&name.back()!=L'\\')name.push_back(L'\\');
    struct Buffer {
      DWORD tag=IO_REPARSE_TAG_MOUNT_POINT;
      WORD length=0,reserved=0,offset=0,bytes=0,printOffset=0,printBytes=0;
      wchar_t names[4096]={};
    } data;
    Check(name.size()+2<4096,"test target too long");
    std::copy(name.begin(),name.end(),data.names);
    data.bytes=WORD(name.size()*sizeof(wchar_t));
    data.printOffset=WORD(data.bytes+sizeof(wchar_t));
    data.length=WORD(8+data.printOffset+sizeof(wchar_t));
    fs::create_directories(path);
    HANDLE h=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr);
    Check(h!=INVALID_HANDLE_VALUE,"open junction fixture");
    DWORD written=0;
    BOOL ok=DeviceIoControl(h,FSCTL_SET_REPARSE_POINT,&data,8+data.length,nullptr,0,&written,nullptr);
    CloseHandle(h);
    Check(ok,"create junction fixture");
    links.push_back(path);
  }
};

void Settings(){
  EiemGlobalConfig config;
  std::string error;
  auto parse=[&](const std::string& text){
    std::istringstream in(text);
    return EiemParseGlobalConfig(in,&config,error);
  };
  Check(parse(kEiemDefaultGlobalConfig)&&!config.allowModJunctions,"default config");
  std::ifstream distribution("config/eff.ini");
  Check(distribution&&EiemParseGlobalConfig(distribution,&config,error)&&!config.allowModJunctions,
        "run from repository root with default config/eff.ini");
  Check(parse("[Compatibility]\nlegacy_lua_panels=true\n")&&!config.allowModJunctions,"old config");
  Check(parse("[Compatibility]\nallow_mod_junctions=true\n")&&config.allowModJunctions,"opt in");
  Check(!parse("[Compatibility]\nallow_mod_junctions=maybe\n"),"invalid value");
  Check(!parse("[Compatibility]\nallow_mod_junctions=true\nallow_mod_junctions=false\n"),"duplicate");
}

int main()try{
  Settings();
  const auto base=fs::temp_directory_path()/("EFF-junction-"+std::to_string(GetCurrentProcessId()));
  Check(fs::create_directory(base),"test directory exists");
  Fixture fixture{base,{}};
  const auto mods=base/"mods",target=base/fs::u8path(u8"外部 Mod"),other=base/"other",
      trailing=base/"trailing_mod",hiddenTrailing=base/".hidden_trailing";
  for(const auto& dir:{target,other,target/"child",mods/"normal",trailing,hiddenTrailing}){
    fs::create_directories(dir);
    std::ofstream(dir/"mod.ini")<<"[Mod]\nformat=3\n";
  }
  fixture.Junction(mods/"linked",target);
  fixture.Junction(mods/"duplicate",target);
  fixture.Junction(mods/"alias",mods/"normal");
  fixture.Junction(mods/"trailing",trailing,true);
  fixture.Junction(mods/"hidden_trailing_link",hiddenTrailing,true);
  fixture.Junction(mods/"group"/"nested",other);
  fixture.Junction(mods/".hidden",other);
  fixture.Junction(mods/"missing",base/"absent");
  fixture.Junction(mods/"chain",mods/".hidden");
  fixture.Junction(mods/"loop",mods/"loop");
  Check(Roots(mods).size()==1,"default must skip links");
  auto expected=std::vector<fs::path>{fs::canonical(target),fs::canonical(mods/"normal"),fs::canonical(trailing)};
  std::sort(expected.begin(),expected.end());
  std::map<std::string,std::string> skipped;
  auto discovered=Roots(mods,true,[&](const fs::path& entry,const char* reason){
    skipped[entry.filename().u8string()]=reason?reason:"";
  });
  Check(discovered==expected,"discovery, trailing slash, alias or scope");
  Check(skipped["hidden_trailing_link"]=="hidden-target","hidden trailing target must be skipped");
  Check(skipped["missing"]=="target-missing","missing target skip reason");
  Check(skipped["chain"]=="chained-reparse","chained reparse skip reason");
  Check(skipped["alias"]=="duplicate-target","duplicate target skip reason");
  Check(RemoveDirectoryW((mods/"linked").c_str())&&RemoveDirectoryW((mods/"duplicate").c_str())&&
        RemoveDirectoryW((mods/"trailing").c_str()),"unlink");
  Check(Roots(mods,true).size()==1&&fs::exists(target/"mod.ini"),"removal changed library");
  fixture.Junction(mods/"linked",other);
  std::ofstream(other/"state.ini")<<"[Values]\n";
  auto refreshed=Roots(mods,true);
  Check(refreshed.size()==2&&std::find(refreshed.begin(),refreshed.end(),fs::canonical(other))!=refreshed.end(),
        "retargeted link");
  fixture.Junction(other/"resource",target);
  bool rejected=false;
  try{EiemModDirectory::Files(other);}catch(const std::runtime_error&){rejected=true;}
  Check(rejected,"resource reparse check lost");
  std::cout<<"PASS Mod junction discovery and settings\n";
  return 0;
}catch(const std::exception& e){
  std::cerr<<"FAIL "<<e.what()<<'\n';
  return 1;
}

#pragma once
#include <windows.h>
#include <winioctl.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <functional>
#include <set>
#include <tuple>
#include <stdexcept>
#include <string_view>
#include <vector>

// A Mod may contain independent child Mods. Discovery crosses that boundary;
// author-resource validation and change detection stop at it.
namespace EiemModDirectory {
inline bool Reparse(const std::filesystem::directory_entry& entry) {
  std::error_code ec;
  auto attributes=GetFileAttributesW(entry.path().c_str());
  return entry.is_symlink(ec)||(attributes!=INVALID_FILE_ATTRIBUTES&&(attributes&FILE_ATTRIBUTE_REPARSE_POINT));
}
inline bool Root(const std::filesystem::path& path) {
  std::error_code ec;
  return std::filesystem::is_regular_file(path/"mod.ini",ec)&&!ec;
}
inline bool Hidden(const std::filesystem::path& path) {
  auto name=path.filename().u8string();return !name.empty()&&name.front()=='.';
}
// Read the substitute name without following the link. A volume mount uses the
// same tag as a junction, so only accept a direct NT drive-letter target.
inline std::filesystem::path JunctionTarget(const std::filesystem::path& link,
                                            const char** skipReason=nullptr) {
  auto fail=[&](const char* reason) noexcept -> std::filesystem::path {
    if(skipReason)*skipReason=reason;
    return {};
  };
  HANDLE handle=CreateFileW(link.c_str(),0,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
      nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
  if(handle==INVALID_HANDLE_VALUE)return fail("open-failed");
  BYTE data[MAXIMUM_REPARSE_DATA_BUFFER_SIZE];
  DWORD size=0;
  const BOOL ok=DeviceIoControl(handle,FSCTL_GET_REPARSE_POINT,nullptr,0,data,sizeof(data),&size,nullptr);
  CloseHandle(handle);
  // Fixed prefix of REPARSE_DATA_BUFFER for IO_REPARSE_TAG_MOUNT_POINT.
  struct MountPoint {
    DWORD tag;
    WORD length,reserved,offset,bytes,printOffset,printBytes;
  } header;
  if(!ok||size<sizeof(header))return fail("reparse-read-failed");
  std::memcpy(&header,data,sizeof(header));
  if(header.tag==IO_REPARSE_TAG_SYMLINK)return fail("symlink-unsupported");
  if(header.tag!=IO_REPARSE_TAG_MOUNT_POINT)return fail("reparse-tag-unsupported");
  if(header.length+8u!=size||
     header.offset%sizeof(wchar_t)||header.bytes%sizeof(wchar_t)||
     sizeof(header)+header.offset+header.bytes>size)return fail("reparse-buffer-invalid");
  std::wstring name(header.bytes/sizeof(wchar_t),L'\0');
  std::memcpy(name.data(),data+sizeof(header)+header.offset,header.bytes);
  // Tolerate a single trailing backslash emitted by external Mod managers (e.g. \??\C:\Mods\Foo\),
  // while still rejecting bare drive roots (\??\C:\) and consecutive backslashes.
  if(name.size()>7&&name.back()==L'\\')name.pop_back();
  if(name.size()<=7||name.compare(0,4,L"\\??\\")!=0||name[5]!=L':'||name[6]!=L'\\'||
     name.back()==L'\\'||name.find(L'\0')!=name.npos||
     name.find_first_of(L":/",7)!=name.npos||name.find(L"\\\\",4)!=name.npos)return fail("volume-or-invalid-target");
  const auto drive=name[4];
  if(!(drive>=L'A'&&drive<=L'Z')&&!(drive>=L'a'&&drive<=L'z'))return fail("volume-or-invalid-target");
  std::filesystem::path target(name.substr(4));
  auto current=target.root_path();
  if(GetDriveTypeW(current.c_str())!=DRIVE_FIXED)return fail("not-fixed-drive");
  // Reject chained links, including junctions in parent directories.
  for(const auto& part:target.relative_path()){
    if(part.empty()||part==L"."||part==L"..")return fail("invalid-target-segment");
    current/=part;
    auto attrs=GetFileAttributesW(current.c_str());
    if(attrs==INVALID_FILE_ATTRIBUTES)return fail("target-missing");
    if(!(attrs&FILE_ATTRIBUTE_DIRECTORY))return fail("target-not-directory");
    if(attrs&FILE_ATTRIBUTE_REPARSE_POINT)return fail("chained-reparse");
  }
  return target;
}

inline bool PlainModFiles(const std::filesystem::path& root) {
  for(const auto* file:{L"mod.ini",L"state.ini"}){
    const auto path=root/file;
    auto attrs=GetFileAttributesW(path.c_str());
    if(attrs==INVALID_FILE_ATTRIBUTES){
      if(GetLastError()==ERROR_FILE_NOT_FOUND&&file==std::wstring_view(L"state.ini"))continue;
      return false;
    }
    if(attrs&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))return false;
  }
  return true;
}

inline std::vector<std::filesystem::path> Roots(const std::filesystem::path& directory,
                                                bool allowModJunctions=false,
                                                const std::function<void(const std::filesystem::path&,const char*)>& onJunctionSkip={}) {
  std::vector<std::filesystem::path> result;
  std::vector<std::pair<std::filesystem::path,std::filesystem::path>> junctions;
  std::error_code ec;
  if(!std::filesystem::exists(directory,ec)||ec)return result;
  if(!std::filesystem::is_directory(directory,ec)||ec)throw std::runtime_error("Mod path is not a directory");
  std::filesystem::recursive_directory_iterator it(
      directory,std::filesystem::directory_options::skip_permission_denied,ec),end;
  while(!ec&&it!=end){
    const auto entry=*it;
    std::error_code entryEc;
    if(Hidden(entry.path())){
      it.disable_recursion_pending();
    }else if(Reparse(entry)){
      it.disable_recursion_pending();
      // A manager link represents one Mod, never an extra search tree.
      if(allowModJunctions&&it.depth()==0){
        const char* skipReason="invalid-target";
        auto target=JunctionTarget(entry.path(),&skipReason);
        if(target.empty()){
          if(onJunctionSkip)onJunctionSkip(entry.path(),skipReason);
        }else if(Hidden(target)){
          if(onJunctionSkip)onJunctionSkip(entry.path(),"hidden-target");
        }else if(!PlainModFiles(target)){
          if(onJunctionSkip)onJunctionSkip(entry.path(),"missing-or-reparse-mod-ini");
        }else{
          auto canon=std::filesystem::canonical(target,entryEc);
          if(!entryEc)junctions.emplace_back(std::move(canon),entry.path());
          else if(onJunctionSkip)onJunctionSkip(entry.path(),"canonical-failed");
        }
      }
    }else if(entry.is_directory(entryEc)&&!entryEc&&Root(entry.path())){
      const auto canon=std::filesystem::canonical(entry.path(),entryEc);
      if(!entryEc)result.push_back(canon);
    }
    it.increment(ec);
  }
  // A manager may use a different spelling (case or short name) of an
  // already discovered directory. Prefer the ordinary installation.
  if(!junctions.empty()){
    std::set<std::tuple<DWORD,DWORD,DWORD>> seen;
    auto firstVisit=[&](const std::filesystem::path& path){
      HANDLE h=CreateFileW(path.c_str(),0,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
          nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,nullptr);
      if(h==INVALID_HANDLE_VALUE)return false;
      BY_HANDLE_FILE_INFORMATION info{};
      const BOOL ok=GetFileInformationByHandle(h,&info);
      CloseHandle(h);
      return ok&&seen.emplace(info.dwVolumeSerialNumber,info.nFileIndexHigh,info.nFileIndexLow).second;
    };
    for(const auto& path:result)firstVisit(path);
    std::sort(junctions.begin(),junctions.end(),
              [](const auto& a,const auto& b){return a.first<b.first;});
    for(const auto& [canon,linkPath]:junctions){
      if(firstVisit(canon))result.push_back(canon);
      else if(onJunctionSkip)onJunctionSkip(linkPath,"duplicate-target");
    }
  }
  std::sort(result.begin(),result.end());result.erase(std::unique(result.begin(),result.end()),result.end());return result;
}
inline std::vector<std::filesystem::path> Files(const std::filesystem::path& root) {
  std::vector<std::filesystem::path> result;
  for(auto it=std::filesystem::recursive_directory_iterator(root);it!=std::filesystem::recursive_directory_iterator();++it){
    if(Reparse(*it))throw std::runtime_error("symlink/reparse resources forbidden");
    if(it->is_directory()&&Root(it->path())){it.disable_recursion_pending();continue;}
    if(it->is_regular_file())result.push_back(it->path());
  }
  return result;
}
inline bool Owns(const std::filesystem::path& root,const std::filesystem::path& file) {
  auto relative=file.lexically_relative(root);
  if(relative.empty()||relative.is_absolute()||*relative.begin()=="..")return false;
  for(auto parent=file.parent_path();parent!=root;parent=parent.parent_path()){
    if(parent.empty()||parent==parent.parent_path())return false;
    if(Root(parent))return false;
  }
  return true;
}
}

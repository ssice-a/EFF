#include "../../src/eiem_demand_generation_diff.h"
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace EiemDemandGenerationDiff;
void Require(bool value, const char* message) {
  if (!value) throw std::runtime_error(message);
}
Target TargetRow(const char* path, const char* asset) {
  Target target;
  target.rule = "Replace";
  target.lod = 0;
  target.path = path;
  target.asset = asset;
  target.parts.insert("body");
  return target;
}
USN FixtureUsn(const std::filesystem::path& file) {
  HANDLE handle = CreateFileW(file.c_str(), FILE_READ_ATTRIBUTES,
      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  Require(handle != INVALID_HANDLE_VALUE, "cannot open F10 file fixture");
  const auto usn = ReadFileUsn(handle);
  CloseHandle(handle);
  return usn;
}
void SameSizeWriteWithPreservedTime(bool requireUsn) {
  const auto folder=std::filesystem::temp_directory_path()/
    ("eff-f10-fingerprint-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
  Require(std::filesystem::create_directory(folder),"cannot create F10 file fixture");
  struct Cleanup {std::filesystem::path path;~Cleanup(){std::error_code error;std::filesystem::remove_all(path,error);}} cleanup{folder};
  const auto file=folder/"replacement.dds";
  {std::ofstream output(file,std::ios::binary);output << 'A';}
  const auto written=std::filesystem::last_write_time(file);
  Snapshot old;
  old["mod"].root=folder.u8string();
  old["mod"].resourceDeclarations="Texture=replacement.dds";
  old["mod"].files["replacement.dds"]=FileFingerprint(file);
  const auto oldUsn = requireUsn ? FixtureUsn(file) : 0;
  {std::fstream output(file,std::ios::binary|std::ios::in|std::ios::out);output.put('B');}
  std::filesystem::last_write_time(file,written);
  Require(std::filesystem::last_write_time(file)==written&&std::filesystem::file_size(file)==1,
    "F10 overwrite fixture did not preserve size and last-write time");
  Require(std::ifstream(file,std::ios::binary).get()=='B',"F10 overwrite fixture did not write new bytes");
  if (requireUsn) {
    const auto newUsn = FixtureUsn(file);
    Require(oldUsn > 0 && newUsn > oldUsn, "file USN did not advance on the journal-enabled test volume");
  }
  auto next=old;
  next["mod"].files["replacement.dds"]=FileFingerprint(file);
  const auto delta=Compare(old,next);
  Require(delta.changed&&delta.modifiedPackages.count("mod")&&delta.controlOnlyPackages.empty(),
    "F10 missed an in-place resource write with the original size and last-write time");
  Require(FileFingerprint(file)==next["mod"].files.at("replacement.dds"),"no-op fingerprint was not stable");
}
void DeletedOrRenamedPreviousResourceDoesNotThrow() {
  const auto folder=std::filesystem::temp_directory_path()/
    ("eff-f10-deleted-old-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
  Require(std::filesystem::create_directories(folder/"materials"),"cannot create deleted-resource fixture");
  struct Cleanup {std::filesystem::path path;~Cleanup(){std::error_code error;std::filesystem::remove_all(path,error);}} cleanup{folder};
  const auto ini=folder/"mod.ini";
  const auto kept=folder/"materials"/"body.effres";
  const auto removed=folder/"materials"/"cloth_04.effres";
  {std::ofstream(ini,std::ios::binary) << "[Mod]\n";}
  {std::ofstream(kept,std::ios::binary) << "BODY";}
  {std::ofstream(removed,std::ios::binary) << "CLOTH";}

  Snapshot old;
  old["mimino"].root=folder.u8string();
  old["mimino"].resourceDeclarations="body=materials/body.effres;cloth=materials/cloth_04.effres";
  old["mimino"].files["mod.ini"]=FileFingerprint(ini);
  old["mimino"].files["materials/body.effres"]=FileFingerprint(kept);
  old["mimino"].files["materials/cloth_04.effres"]=FileFingerprint(removed);

  // Re-export removes an old material file and updates mod.ini.
  std::filesystem::remove(removed);
  {std::ofstream(ini,std::ios::binary) << "[Mod]\n; updated\n";}

  // Non-throwing probe must return nullopt / false instead of aborting F10 catalog reuse.
  Require(!TryFileFingerprint(removed).has_value(),"TryFileFingerprint must return nullopt for deleted file");
  Require(!FileMatchesFingerprint(removed,old["mimino"].files.at("materials/cloth_04.effres")),
    "FileMatchesFingerprint must return false for deleted file");
  Require(FileMatchesFingerprint(kept,old["mimino"].files.at("materials/body.effres")),
    "FileMatchesFingerprint must return true for unchanged file");

  // Strict FileFingerprint must still reject a missing file declared by a new manifest.
  bool strictThrew=false;
  try{(void)FileFingerprint(removed);}catch(const std::runtime_error&){strictThrew=true;}
  Require(strictThrew,"strict FileFingerprint must still throw for missing declared file");

  // Simulate previous-generation catalog reuse probe: must conclude !allMatch without throwing.
  bool allMatch=true;
  for(const auto& [rel,fp]:old["mimino"].files){
    if(!FileMatchesFingerprint(folder/std::filesystem::u8path(rel),fp)){allMatch=false;break;}
  }
  Require(!allMatch,"catalog reuse probe must invalidate when a previous resource file was deleted");

  Snapshot next;
  next["mimino"].root=folder.u8string();
  next["mimino"].resourceDeclarations="body=materials/body.effres";
  next["mimino"].files["mod.ini"]=FileFingerprint(ini);
  next["mimino"].files["materials/body.effres"]=FileFingerprint(kept);
  const auto delta=Compare(old,next);
  Require(delta.changed&&delta.modifiedPackages.count("mimino")&&delta.controlOnlyPackages.empty(),
    "deleting a previous resource file must mark the Mod modified and non-control-only");
}
int main(int argc, char** argv) {
  try {
    SameSizeWriteWithPreservedTime(argc == 2 && std::string(argv[1]) == "--require-usn");
    DeletedOrRenamedPreviousResourceDoesNotThrow();
    Snapshot old;
    old["chen"].root = "mods/chen";
    old["chen"].files["mod.ini"] = "1/10/a";
    old["chen"].files["meshes/body.effmesh"] = "2/20/b";
    old["chen"].targets.insert(TargetRow("assets/mesh/body", "MeshBody"));

    Require(!Compare(old, old).changed, "unchanged generation was marked changed");

    auto texturePath = old;
    texturePath["chen"].files["mod.ini"] = "1/11/edited-dds-path";
    auto texturePathDelta = Compare(old, texturePath);
    Require(texturePathDelta.changed &&
                texturePathDelta.modifiedPackages.count("chen") &&
                !texturePathDelta.targetDeclarationsChanged &&
                texturePathDelta.targets.empty(),
            "an INI-only DDS path change did not mark its Mod resource generation modified");
    auto controlBase=old;controlBase["chen"].resourceDeclarations="MeshBody=meshes/body.effres";
    auto controlEdit=controlBase;controlEdit["chen"].files["mod.ini"]="new-ui";
    Require(Compare(controlBase,controlEdit).controlOnlyPackages.count("chen"),"UI/logic edit rebuilds resource owners");
    auto resourceEdit=controlEdit;resourceEdit["chen"].resourceDeclarations+=";dds=other.dds";
    Require(Compare(controlBase,resourceEdit).controlOnlyPackages.empty(),"resource reference edit classified as control-only");
    resourceEdit=controlEdit;resourceEdit["chen"].files["meshes/body.effmesh"]="edited-payload";
    Require(Compare(controlBase,resourceEdit).controlOnlyPackages.empty(),"payload edit classified as control-only");

    auto added = old;
    added["lino"].root = "mods/lino";
    added["lino"].files["mod.ini"] = "1/11/c";
    added["lino"].targets.insert(TargetRow("assets/mesh/hair", "MeshHair"));
    auto addDelta = Compare(old, added);
    Require(addDelta.changed && addDelta.packages.count("lino") &&
                addDelta.addedPackages.count("lino") &&
                addDelta.targetDeclarationsChanged &&
                addDelta.targets.count({"assets/mesh/hair", "MeshHair"}),
            "added Mod did not contribute its targets");

    auto removed = Compare(added, old);
    Require(removed.changed && removed.packages.count("lino") &&
                removed.removedPackages.count("lino") &&
                removed.targetDeclarationsChanged &&
                removed.targets.count({"assets/mesh/hair", "MeshHair"}),
            "removed Mod targets were omitted from the affected set");

    auto replaced = old;
    replaced["chen"].files["meshes/body.effmesh"] = "2/21/new-file-id";
    replaced["chen"].targets.clear();
    replaced["chen"].targets.insert(TargetRow("assets/mesh/body-v2", "MeshBodyV2"));
    auto replaceDelta = Compare(old, replaced);
    Require(replaceDelta.changed && replaceDelta.packages.count("chen") &&
                replaceDelta.modifiedPackages.count("chen") &&
                replaceDelta.targetDeclarationsChanged &&
                replaceDelta.targets.count({"assets/mesh/body", "MeshBody"}) &&
                replaceDelta.targets.count({"assets/mesh/body-v2", "MeshBodyV2"}),
            "replacement did not include both previous and next targets");

    auto sameName = old;
    sameName["chen"].targets.clear();
    sameName["chen"].targets.insert(TargetRow("assets/other/body", "MeshBody"));
    auto sameNameDelta = Compare(old, sameName);
    Require(sameNameDelta.targets.size() == 2 &&
                sameNameDelta.targets.count({"assets/other/body", "MeshBody"}) &&
                sameNameDelta.targets.count({"assets/mesh/body", "MeshBody"}) &&
                sameNameDelta.targetDeclarationsChanged,
            "same asset name on a different path was conflated or previous identity omitted");

    auto payloadOnly = old;
    payloadOnly["chen"].files["textures/body.dds"] = "4/40/new-file-id";
    auto payloadDelta = Compare(old, payloadOnly);
    Require(payloadDelta.changed &&
                payloadDelta.modifiedPackages.count("chen") &&
                !payloadDelta.targetDeclarationsChanged &&
                payloadDelta.targets.empty(),
            "resource-only edit was treated as a target-graph change");

    std::cout << "PASS Format 3 generation delta: no-op, same-size timestamp-preserving write, INI DDS path edit, add, remove, replace\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "FAIL " << error.what() << '\n';
    return 1;
  }
}

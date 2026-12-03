// Production discovery and identity contracts with temporary author directories.
// No game, resource compilation, Blender export or managed API is invoked.
#include "../../src/eiem_resource_entry.cpp"
#include "../../src/eiem_file_io.h"
#include <iostream>
#include <functional>

using namespace Entry;
void LoggingChecks(const std::filesystem::path& root) {
  std::filesystem::create_directories(root);
  const auto current=root/"eff_log.txt", previous=root/"eff_log.previous.txt";
  std::ofstream(current,std::ios::binary)<<"previous session evidence\n";
  auto read=[](const std::filesystem::path& path){
    std::ifstream file(path,std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file),{});
  };
  OpenRuntimeLog(root);
  Require(logFile&&runtimeLogging.load(),"runtime log fixture open failed");
  auto cleanup=[&]{
    runtimeLogging=false;
    if(logFile)fclose(logFile);
    logFile=nullptr;
    CloseHandle(logWriterLock);
    logWriterLock=INVALID_HANDLE_VALUE;
  };
  try {
    Require(read(previous)=="previous session evidence\n","startup lost preceding session");
    Log("[BUILD] fixture identity");
    const auto startup=read(current);
    Require(startup.find("[BUILD] fixture identity")!=std::string::npos,"build identity was left buffered");
    Log("[ENTRY-FIXTURE] ordinary message mentions ERROR without an error tag");
    Require(read(current)==startup,"ordinary event forced synchronous writes");
    logFlushClock=GetTickCount64()-logFlushIntervalMs;
    WriteLogBatch();
    Require(read(current).find("ordinary message")!=std::string::npos,"background flush lost context");
    Log("[DEMAND-PROXY-LOAD] default must omit this");
    for(const auto* marker:{"[CONTROL-PANEL-REQUEST] requestedOpen=1", "[CONTROL-PANEL-GRAPHICS] stage=first-present",
                            "[DEMAND-F10-COMMIT] generation=3","[DEMAND-SHARED-SUBMIT-FAIL] route=fixture"}){
      Log("%s",marker);
      Require(read(current).find(marker)!=std::string::npos,"critical event was left buffered");
    }
    Require(read(current).find("default must omit")==std::string::npos,"detailed trace leaked into default log");
    EiemGlobalConfig detail;
    detail.detailedDiagnostics=true;
    settings.Publish(detail);
    Log("[DEMAND-PROXY-LOAD] opted into details");
    Log("[DEMAND-LIFETIME-GAP] critical fixture evidence");
    Require(read(current).find("opted into details")!=std::string::npos,"opt-in did not restore detailed trace");
    settings.Publish(EiemGlobalConfig{});
    std::string bounded(2048,'x');
    for(size_t batch=0;batch<34;++batch){
      for(size_t i=0;i<200;++i)Log("[ENTRY-FIXTURE] %zu %s",i,bounded.c_str());
      Require(logQueue.size()<=logQueueLimit&&logDropped>0,"burst exceeded the log queue budget");
      WriteLogBatch({},true);
    }
    const auto contents=read(current);
    Require(contents.find("[BUILD] fixture identity")!=std::string::npos &&
            contents.find("[LOG-ROTATED]")!=std::string::npos && contents.find("[LOG-DROPPED]")!=std::string::npos &&
            std::filesystem::file_size(current)<=logFileLimit && std::filesystem::file_size(previous)<=logFileLimit,
            "rotation lost session identity, dropped-event counts or the file budget");
  } catch(...) { cleanup(); throw; }
  cleanup();
}
void Rejects(const std::function<void()>& action, const std::string& expected) {
  try { action(); }
  catch (const std::exception& error) {
    Require(std::string(error.what()).find(expected) != std::string::npos,
            "unexpected contract rejection: " + std::string(error.what()));
    return;
  }
  throw std::runtime_error("contract accepted: " + expected);
}
int main() {
  const auto root = std::filesystem::temp_directory_path() /
      ("eff-entry-contract-" + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(GetTickCount64()));
  try {
    Require(!std::filesystem::exists(root), "fixture directory already exists");
    gameDirectory = root;
    LoggingChecks(root/"logging");
    Require(EiemGlobalConfig{}.reload.vk == VK_F10, "default reload shortcut regressed");
    EiemGlobalConfig defaultConfig;std::istringstream defaultText(kEiemDefaultGlobalConfig);std::string configError;
    Require(EiemParseGlobalConfig(defaultText, &defaultConfig, configError) && defaultConfig.reload.vk == VK_F10,
            "generated configuration disagrees with default reload shortcut");
    Require(std::string(kEiemDefaultGlobalConfig).find("effects_reload") == std::string::npos,
            "generated configuration still advertises a separate effects reload shortcut");
    std::istringstream legacyText("[Hotkeys]\nreload=F10\ngui=INSERT\neffects_reload=F9\n");
    EiemGlobalConfig legacyConfig;
    Require(EiemParseGlobalConfig(legacyText,&legacyConfig,configError)&&legacyConfig.reload.vk==VK_F10,
            "legacy effects_reload setting changed or invalidated the unified F10 binding");
    Require(!defaultConfig.detailedDiagnostics&&!legacyConfig.detailedDiagnostics,
            "detailed native diagnostics enabled without an explicit opt-in");
    std::istringstream compatibilityText("[Compatibility]\nlegacy_lua_panels=true\n");
    EiemGlobalConfig compatibilityConfig;
    Require(!defaultConfig.legacyLuaPanels&&!legacyConfig.legacyLuaPanels&&
            EiemParseGlobalConfig(compatibilityText,&compatibilityConfig,configError)&&compatibilityConfig.legacyLuaPanels,
            "Lua panel compatibility ran by default or could not be explicitly enabled");
    std::ifstream distributionText("config/eff.ini");EiemGlobalConfig distributionConfig;
    Require(distributionText&&EiemParseGlobalConfig(distributionText,&distributionConfig,configError)&&
            !distributionConfig.detailedDiagnostics&&!distributionConfig.legacyLuaPanels&&distributionConfig.reload.vk==defaultConfig.reload.vk&&
            distributionConfig.gui.vk==defaultConfig.gui.vk&&distributionConfig.disableCameraFade==defaultConfig.disableCameraFade&&
            defaultConfig.toggleMods.vk==VK_F11&&distributionConfig.toggleMods==defaultConfig.toggleMods&&
            distributionConfig.modTextureMaxSize==0&&defaultConfig.modTextureMaxSize==0,
            "distributed eff.ini disagrees with generated defaults");
    for(bool enabled : {true,false}) {
      std::istringstream text(std::string("[Diagnostics]\ndetailed=")+(enabled?"true\n":"false\n"));
      EiemGlobalConfig parsed;
      Require(EiemParseGlobalConfig(text,&parsed,configError)&&parsed.detailedDiagnostics==enabled,
              "explicit detailed diagnostics setting was not respected");
      settings.Publish(parsed);
      Require(settings.Get().detailedDiagnostics==enabled,"diagnostics publication lost the new configuration");
    }
    for(const char* text : {"[Diagnostics]\ndetailed=1\n","[Diagnostics]\nunknown=true\n","[Diagnostics]\ndetailed=false\ndetailed=true\n"}) {
      std::istringstream input(text);EiemGlobalConfig parsed;
      Require(!EiemParseGlobalConfig(input,&parsed,configError),"invalid diagnostics setting accepted");
    }
    std::istringstream capped("[Hotkeys]\ntoggle_mods=Ctrl+F11\n[Graphics]\nmod_texture_max_size=4096\n");
    Require(EiemParseGlobalConfig(capped,&distributionConfig,configError)&&distributionConfig.modTextureMaxSize==4096&&
            distributionConfig.toggleMods==EiemKeyChord{VK_F11,MOD_CONTROL},"Mod visibility or DDS cap setting was ignored");
    for(const char* text : {"[Hotkeys]\ntoggle_mods=F10\n","[Graphics]\nmod_texture_max_size=4096x\n",
                            "[Graphics]\nmod_texture_max_size=-1\n","[Graphics]\nmod_texture_max_size=16385\n"}){
      std::istringstream input(text);
      Require(!EiemParseGlobalConfig(input,&distributionConfig,configError),"invalid Mod visibility/graphics setting accepted");
    }
    AP_HotkeyInfo hotkeys[3]{};
    Require(AP_GetHotkeys(hotkeys,2)==2&&AP_GetHotkeys(hotkeys,3)==3&&std::string(hotkeys[0].configKey)=="reload"&&
            std::string(hotkeys[1].configKey)=="gui"&&std::string(hotkeys[2].configKey)=="toggle_mods",
            "plugin API did not advertise all current global hotkeys");
    auto mods = root / "plugin/mods";
    Require(DiscoverModRoots().empty()&&InstalledAuthorsMatch({}),"deleted/missing mods directory is not an empty set");
    std::filesystem::create_directories(mods);
    { std::ofstream file(root / "plugin/eff.ini",std::ios::binary);file << ';' << std::string(70000,'x') << '\n' << kEiemDefaultGlobalConfig; }
    Require(EiemEntrySettings::Read(root).reload.vk==VK_F10,"valid configuration rejected by a file size ceiling");
    Require(DiscoverModRoots().empty(),"empty Mod directory rejected");
    auto first = mods / "First";
    std::filesystem::create_directory(first);
    { std::ofstream file(first / "mod.ini"); file << "[Mod]\nformat=2\nid=First\n"; }
    Require(DiscoverModRoots().size() == 1 && DiscoverModRoots().front() == first,
            "single installed author directory rejected");
    auto foreign = root / "Foreign";
    std::filesystem::create_directory(foreign);
    Package package;package.id="First";package.root=first;
    Require(InstalledAuthorsMatch({package}),"installed author membership rejected");
    auto foreignPackage=package;foreignPackage.root=foreign;
    Require(!InstalledAuthorsMatch({foreignPackage}),"foreign author directory matched");
    auto second = mods / "Second";
    std::filesystem::create_directory(second);
    { std::ofstream file(second / "mod.ini"); file << "[Mod]\nformat=2\nid=Second\n"; }
    Package other;other.id="Second";other.root=second;
    Require(DiscoverModRoots().size()==2&&InstalledAuthorsMatch({package,other})&&!InstalledAuthorsMatch({package}),"added character Mod membership was ignored");
    std::filesystem::remove(second/"mod.ini");
    Require(InstalledAuthorsMatch({package})&&!InstalledAuthorsMatch({package,other}),"deleted character Mod membership was ignored");
    std::filesystem::remove(first/"mod.ini");Require(InstalledAuthorsMatch({}),"last Mod deletion rejected empty set");
    Require(EiemRelativeFilePath("ui/panel.lua") && EiemRelativeFilePath("ui\\panel.lua"), "valid relative script path rejected");
    for (const auto* path : {"", "/ui.lua", "C:/ui.lua", "../ui.lua", "ui/../panel.lua", "ui//panel.lua", "ui/./panel.lua", "ui/"})
      Require(!EiemRelativeFilePath(path), "invalid relative script path accepted");
    Require(std::filesystem::canonical(root).parent_path() == std::filesystem::canonical(std::filesystem::temp_directory_path()),
            "fixture cleanup escaped temporary directory");
    std::filesystem::remove_all(root);
    std::cout << "PASS bounded logging, current package contract, character Mod discovery, add/remove membership, default F10, config beyond 64 KiB, strict Lua file paths\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "FAIL " << error.what() << '\n';
    return 1;
  }
}

#pragma once
#include "eiem_resource_directory.h"
#include <atomic>
#include <cmath>
#include <iomanip>
#include <locale>
#include <mutex>
#include <optional>

// Runtime preferences for Mod state.ini ([Values] numeric persist variables +
// optional [Stage] camera/follow/audio/slot/transform preferences). Unity
// callbacks enqueue values; the Win32 poller atomically flushes them without Unity I/O.
class EiemEntryPreferences {
 public:
  struct StageTransform {
    float dx=0.f,dy=0.f,dz=0.f,yawDeg=0.f;
    bool IsZero() const noexcept {
      return std::fabs(dx)<1e-4f && std::fabs(dy)<1e-4f && std::fabs(dz)<1e-4f && std::fabs(yawDeg)<1e-3f;
    }
    bool operator==(const StageTransform& o) const noexcept {
      return std::fabs(dx-o.dx)<1e-4f && std::fabs(dy-o.dy)<1e-4f &&
             std::fabs(dz-o.dz)<1e-4f && std::fabs(yawDeg-o.yawDeg)<1e-3f;
    }
  };
  struct StageState {
    std::optional<std::string> mode; // "replace" or "free"
    std::optional<bool> camera;
    std::optional<bool> follow;
    std::optional<bool> audio;
    std::optional<double> audioVolume;
    std::map<std::string,std::string> slots;
    std::map<std::string,StageTransform> transforms;
    bool Empty() const noexcept {
      return !mode && !camera && !follow && !audio && !audioVolume && slots.empty() && transforms.empty();
    }
    bool operator==(const StageState& o) const noexcept {
      const bool volEq=audioVolume.has_value()==o.audioVolume.has_value() &&
        (!audioVolume || std::fabs(*audioVolume-*o.audioVolume)<1e-4);
      return mode==o.mode && camera==o.camera && follow==o.follow && audio==o.audio && volEq &&
             slots==o.slots && transforms==o.transforms;
    }
    bool operator!=(const StageState& o) const noexcept { return !(*this==o); }
  };
  struct FileData {
    EiemVariables values;
    StageState stage;
  };
  static bool HasStageFeatures(const EiemDirectory::Package& p) noexcept {
    if (p.program) {
      for (const auto& [id,st]:p.program->stages) if (!st.global) return true;
      for (const auto& [id,sl]:p.program->actorSlots) if (!sl.global) return true;
      if (!p.program->externalStages.empty() || !p.program->externalActorSlots.empty()) return true;
    }
    for (const auto& [id,clip]:p.shapeAnimations)
      if (clip.HasCamera() || clip.HasAudio()) return true;
    return false;
  }
 private:
  struct Entry {
    EiemVariables values;
    StageState stage;
    bool dirty=false;
    ULONGLONG attempted=0;
    std::string error,owner;
  };
  std::mutex mutex;
  std::atomic<bool> hasDirty{false};
  std::map<std::filesystem::path,Entry> entries;
  static std::filesystem::path Path(const EiemDirectory::Package& p) { return p.root/L"state.ini"; }
  static bool ParseBool(const std::string& v,bool& out) noexcept {
    if(v=="1"||!_stricmp(v.c_str(),"true")){out=true;return true;}
    if(v=="0"||!_stricmp(v.c_str(),"false")){out=false;return true;}
    return false;
  }
  static bool ValidSlotSourceText(const std::string& v) noexcept {
    if(v.size()>260||v.find('\\')!=std::string::npos||v.find("..")!=std::string::npos)return false;
    for(unsigned char c:v)if(c<32||c==127)return false;
    return true;
  }
  static bool ParseTransform(const std::string& v,StageTransform& out) noexcept {
    std::vector<std::string> parts;
    size_t start=0;
    while(start<=v.size()){
      auto comma=v.find(',',start);
      parts.push_back(EiemDirectory::Trim(comma==std::string::npos?v.substr(start):v.substr(start,comma-start)));
      if(comma==std::string::npos)break;
      start=comma+1;
    }
    if(parts.size()!=4)return false;
    try{
      double n[4]{};
      for(size_t i=0;i<4;++i){
        n[i]=EiemDirectory::Number(parts[i]);
        if(!std::isfinite(n[i]))return false;
      }
      out.dx=float(std::clamp(n[0],-50.0,50.0));
      out.dy=float(std::clamp(n[1],-10.0,20.0));
      out.dz=float(std::clamp(n[2],-50.0,50.0));
      double yaw=std::fmod(n[3],360.0);
      if(yaw>180.0)yaw-=360.0;
      if(yaw<-180.0)yaw+=360.0;
      out.yawDeg=float(yaw);
      return true;
    }catch(...){return false;}
  }
 public:
  static FileData ReadFull(const std::filesystem::path& path,const std::string& owner={},bool requireOwner=false) {
    if (!std::filesystem::exists(path)) return {};
    std::ifstream input(path,std::ios::binary);
    EiemDirectory::Require(bool(input),"cannot read state file");
    FileData data;std::string line;
    enum class Sec { None, Values, Stage } sec=Sec::None;
    bool seenValues=false,seenStage=false,tagged=false,firstLine=true;
    std::set<std::string> seenStageKeys;
    while (std::getline(input,line)) {
      if (firstLine) {
        firstLine=false;
        if (line.size()>=3&&uint8_t(line[0])==0xEF&&uint8_t(line[1])==0xBB&&uint8_t(line[2])==0xBF)
          line.erase(0,3);
      }
      auto text=EiemDirectory::Trim(line);
      const std::string tag="; EFF Mod ID: ";
      if(text.rfind(tag,0)==0) {
        EiemDirectory::Require(!tagged && (owner.empty() || text.substr(tag.size())==owner),"state belongs to another Mod ID");
        tagged=true;continue;
      }
      if (text.empty() || text[0]==';' || text[0]=='#') continue;
      if (text=="[Values]") { EiemDirectory::Require(!seenValues,"duplicate state [Values] section"); seenValues=true; sec=Sec::Values; continue; }
      if (text=="[Stage]") { EiemDirectory::Require(!seenStage,"duplicate state [Stage] section"); seenStage=true; sec=Sec::Stage; continue; }
      auto equals=text.find('=');
      EiemDirectory::Require(sec!=Sec::None && equals!=std::string::npos,"invalid state section/assignment");
      auto key=EiemDirectory::Trim(text.substr(0,equals)),value=EiemDirectory::Trim(text.substr(equals+1));
      if (sec==Sec::Values) {
        EiemDirectory::Require(EiemVariableName(key) && data.values.emplace(key,EiemDirectory::Number(value)).second,"invalid/duplicate state value");
      } else {
        EiemDirectory::Require(seenStageKeys.insert(key).second,"duplicate stage state key");
        bool flag=false;
        if (key=="mode") {
          EiemDirectory::Require(value=="replace"||value=="free","invalid stage mode state");
          data.stage.mode=value;
        } else if (key=="camera") { EiemDirectory::Require(ParseBool(value,flag),"invalid stage camera state"); data.stage.camera=flag; }
        else if (key=="follow") { EiemDirectory::Require(ParseBool(value,flag),"invalid stage follow state"); data.stage.follow=flag; }
        else if (key=="audio") { EiemDirectory::Require(ParseBool(value,flag),"invalid stage audio state"); data.stage.audio=flag; }
        else if (key=="audio_volume") {
          const double vol=EiemDirectory::Number(value);
          EiemDirectory::Require(std::isfinite(vol)&&vol>=0.0&&vol<=2.0,"invalid stage audio_volume state");
          data.stage.audioVolume=vol;
        } else if (key.rfind("slot.",0)==0) {
          const auto slotId=key.substr(5);
          EiemDirectory::Require(EiemDirectory::Identifier(slotId)&&ValidSlotSourceText(value),"invalid stage slot state");
          data.stage.slots.emplace(slotId,value);
        } else if (key.rfind("transform.",0)==0) {
          const auto stageId=key.substr(10);
          StageTransform tf;
          EiemDirectory::Require(EiemDirectory::Identifier(stageId)&&ParseTransform(value,tf),"invalid stage transform state");
          if(!tf.IsZero())data.stage.transforms.emplace(stageId,tf);
        } else {
          EiemDirectory::Require(false,"unknown stage state key: "+key);
        }
      }
    }
    EiemDirectory::Require(!input.bad(),"state read failed");
    EiemDirectory::Require(!requireOwner||tagged,"untagged state cannot cross a changed Mod ID");
    return data;
  }
  static EiemVariables Read(const std::filesystem::path& path,const std::string& owner={},bool requireOwner=false) {
    return ReadFull(path,owner,requireOwner).values;
  }
  static void ValidateValue(const EiemDirectory::Package& p,const EiemVariables::value_type& v) {
    EiemDirectory::Require(p.defaults.count(v.first) && std::isfinite(v.second),"undeclared/nonfinite state value");
    if(p.program){auto d=p.program->parameters.find(v.first);if(d!=p.program->parameters.end())d->second.Validate(v.second);}
    for(const auto& clip:p.shapeAnimations)if(clip.second.speedVariable==v.first)EiemDirectory::Require(v.second>0,"animation speed must be positive");
    auto control=p.controls.find(v.first);
    if (control!=p.controls.end()) EiemDirectory::Require(v.second>=control->second.minimum && v.second<=control->second.maximum,"state exceeds shape range");
    for (const auto& key:p.bindings) if (key.variable==v.first && key.type=="cycle")
      EiemDirectory::Require(std::find(key.values.begin(),key.values.end(),v.second)!=key.values.end(),"state exceeds cycle domain");
  }
  static void Validate(const EiemDirectory::Package& p,const EiemVariables& values) {
    for(const auto& v:values)ValidateValue(p,v);
  }
  static void WriteText(const std::filesystem::path& path,const std::string& text) {
    auto tmp=path;tmp+=L".tmp-"+std::to_wstring(GetCurrentProcessId());
    HANDLE file=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    EiemDirectory::Require(file!=INVALID_HANDLE_VALUE,"cannot create temporary settings file");
    size_t offset=0;bool ok=true;
    while(ok&&offset<text.size()){DWORD written=0,count=DWORD(std::min(text.size()-offset,size_t(1024*1024)));ok=WriteFile(file,text.data()+offset,count,&written,nullptr)&&written==count;offset+=written;}
    if(ok)ok=FlushFileBuffers(file)!=FALSE;CloseHandle(file);
    if(ok)ok=MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=FALSE;
    if(!ok)DeleteFileW(tmp.c_str());EiemDirectory::Require(ok,"atomic settings save failed; previous file retained");
  }
  static void WriteFull(const std::filesystem::path& path,const EiemVariables& values,const StageState& stage,const std::string& owner={}) {
    std::ostringstream out;out.imbue(std::locale::classic());
    out<<"; EFF runtime preferences, not Mod actions\n";
    if(!owner.empty()) out<<"; EFF Mod ID: "<<owner<<'\n';
    out<<"[Values]\n";
    for (const auto& v:std::map<std::string,double>(values.begin(),values.end())) out<<v.first<<'='<<std::setprecision(17)<<v.second<<'\n';
    if(!stage.Empty()) {
      out<<"\n[Stage]\n";
      if(stage.mode && (*stage.mode=="replace"||*stage.mode=="free")) out<<"mode="<<*stage.mode<<'\n';
      if(stage.camera) out<<"camera="<<(*stage.camera?1:0)<<'\n';
      if(stage.follow) out<<"follow="<<(*stage.follow?1:0)<<'\n';
      if(stage.audio) out<<"audio="<<(*stage.audio?1:0)<<'\n';
      if(stage.audioVolume) out<<"audio_volume="<<std::setprecision(6)<<std::clamp(*stage.audioVolume,0.0,2.0)<<'\n';
      for(const auto& [slotId,src]:stage.slots)
        if(EiemDirectory::Identifier(slotId)&&ValidSlotSourceText(src)) out<<"slot."<<slotId<<'='<<src<<'\n';
      for(const auto& [stageId,tf]:stage.transforms)
        if(EiemDirectory::Identifier(stageId)&&!tf.IsZero())
          out<<"transform."<<stageId<<'='<<std::setprecision(6)<<tf.dx<<','<<tf.dy<<','<<tf.dz<<','<<tf.yawDeg<<'\n';
    }
    WriteText(path,out.str());
  }
  static void Write(const std::filesystem::path& path,const EiemVariables& values,const std::string& owner={}) {
    WriteFull(path,values,{},owner);
  }
  // Candidate preparation must not mutate the live preference cache. A
  // failed F10 can read disk/queued numbers but cannot replace their owner.
  FileData PreviewFull(const EiemDirectory::Package& p,bool requireOwner=false) {
    FileData result;
    result.values=p.defaults;
    const bool wantValues=!p.persistent.empty();
    const bool wantStage=HasStageFeatures(p);
    if (!wantValues && !wantStage) return result;
    FileData saved;bool queued=false;
    {std::lock_guard<std::mutex> lock(mutex);auto found=entries.find(Path(p));
      if(found!=entries.end() && found->second.owner!=EiemDirectory::DeclaredId(p)) requireOwner=true;
      if(found!=entries.end() && found->second.owner==EiemDirectory::DeclaredId(p) && found->second.dirty) {
        saved.values=found->second.values;saved.stage=found->second.stage;queued=true;
      }}
    if(!queued) saved=ReadFull(Path(p),EiemDirectory::DeclaredId(p),requireOwner);
    if(wantValues) {
      for(const auto& key:p.persistent) {
        const auto found=saved.values.find(key);
        if(found==saved.values.end())continue;
        try { ValidateValue(p,*found); }
        catch(const std::runtime_error&) { continue; }
        result.values.at(key)=found->second;
      }
    }
    if(wantStage) result.stage=std::move(saved.stage);
    return result;
  }
  EiemVariables Preview(const EiemDirectory::Package& p,bool requireOwner=false) {
    return PreviewFull(p,requireOwner).values;
  }
  EiemVariables Load(const EiemDirectory::Package& p) {
    auto full=PreviewFull(p);
    if(p.persistent.empty() && !HasStageFeatures(p)) return full.values;
    std::lock_guard<std::mutex> lock(mutex);auto& entry=entries[Path(p)];
    if(entry.owner!=EiemDirectory::DeclaredId(p)) {entry=Entry{};entry.owner=EiemDirectory::DeclaredId(p);}
    entry.values.clear();for(const auto& key:p.persistent) entry.values[key]=full.values.at(key);
    entry.stage=std::move(full.stage);
    return full.values;
  }
  void Capture(const EiemDirectory::Package& p,const EiemVariables& values) {
    EiemVariables selected;for (const auto& key:p.persistent) selected[key]=values.at(key);
    Validate(p,selected);
    std::lock_guard<std::mutex> lock(mutex);
    if (p.persistent.empty() && !entries.count(Path(p))) return;
    auto& entry=entries[Path(p)];
    if(entry.owner!=EiemDirectory::DeclaredId(p)) {entry=Entry{};entry.owner=EiemDirectory::DeclaredId(p);}
    if (entry.values!=selected) {entry.values=std::move(selected);entry.dirty=true;hasDirty.store(true,std::memory_order_release);}
  }
  void CaptureStage(const EiemDirectory::Package& p,const EiemVariables& values,const StageState& stage) {
    if (!HasStageFeatures(p)) return;
    EiemVariables selected;for (const auto& key:p.persistent) selected[key]=values.at(key);
    if(!selected.empty()) Validate(p,selected);
    std::lock_guard<std::mutex> lock(mutex);
    auto& entry=entries[Path(p)];
    if(entry.owner!=EiemDirectory::DeclaredId(p)) {entry=Entry{};entry.owner=EiemDirectory::DeclaredId(p);}
    if(entry.values!=selected || entry.stage!=stage) {
      entry.values=std::move(selected);
      entry.stage=stage;
      entry.dirty=true;
      hasDirty.store(true,std::memory_order_release);
    }
  }
  template<class Log> void Flush(Log log,bool force=false) {
    if (!force && !hasDirty.load(std::memory_order_acquire)) return;
    struct Snapshot {std::filesystem::path path;EiemVariables values;StageState stage;std::string owner;};
    std::vector<Snapshot> batch;
    {
      std::lock_guard<std::mutex> lock(mutex);auto now=GetTickCount64();
      bool anyDirty=false;
      for (auto& pair:entries) {
        auto& entry=pair.second;if (!entry.dirty) continue;
        anyDirty=true;
        if (!force && now-entry.attempted<250) continue;
        entry.attempted=now;batch.push_back({pair.first,entry.values,entry.stage,entry.owner});
      }
      if (!anyDirty) hasDirty.store(false,std::memory_order_release);
    }
    // File flushes may be slow: never hold the input queue lock during I/O.
    for (const auto& snapshot:batch) {
      try {
        bool current=false;
        for(const auto& section:EiemDirectory::ParseIni(EiemDirectory::Read(snapshot.path.parent_path()/"mod.ini")))
          if(section.id=="Mod") current=section.values.at("id")==snapshot.owner;
        EiemDirectory::Require(current,"state save owner changed or Mod removed");
        {std::lock_guard<std::mutex> lock(mutex);if(entries.at(snapshot.path).owner!=snapshot.owner) continue;}
        WriteFull(snapshot.path,snapshot.values,snapshot.stage,snapshot.owner);
        {std::lock_guard<std::mutex> lock(mutex);auto& entry=entries.at(snapshot.path);
          if(entry.owner==snapshot.owner) {if(entry.values==snapshot.values&&entry.stage==snapshot.stage) entry.dirty=false;entry.error.clear();}}
        log("[CONTROL-STATE-SAVED] file=%s values=%zu stage=%d",snapshot.path.u8string().c_str(),snapshot.values.size(),int(!snapshot.stage.Empty()));
      } catch(const std::exception& e) {
        bool changed=false;
        {std::lock_guard<std::mutex> lock(mutex);auto& entry=entries.at(snapshot.path);
          if(entry.owner!=snapshot.owner) continue;
          changed=entry.error!=e.what();entry.error=e.what();}
        if (changed) log("[CONTROL-STATE-GAP] file=%s reason=%s",snapshot.path.u8string().c_str(),e.what());
      }
    }
  }
};

#pragma once
#include "eiem_entry_preferences.h"

// Runtime UI toggles for key_switch_enabled / gui_enabled are stored in per-Mod
// state.ini ([Settings]) so EFF treats author mod.ini as strictly read-only at
// runtime and never triggers self-inflicted F10 fingerprint rejections.
// Rewrite() remains as a pure offline INI text helper.
class EiemModKeySettings {
  EiemEntryPreferences* sink = nullptr;
  EiemEntryPreferences owned;
  EiemEntryPreferences& Store() noexcept { return sink ? *sink : owned; }
public:
  explicit EiemModKeySettings(EiemEntryPreferences* target = nullptr) noexcept : sink(target) {}
  void Bind(EiemEntryPreferences* target) noexcept { sink = target; }
  static std::string Rewrite(const EiemDirectory::Bytes& bytes,const std::string& owner,bool enabled,const std::string& field="key_switch_enabled"){
    using namespace EiemDirectory;auto sections=ParseIni(bytes);const Section* mod=nullptr;
    for(const auto& section:sections)if(section.id=="Mod")mod=&section;
    Require(mod&&mod->values.count("id")&&mod->values.at("id")==owner,"key settings INI belongs to another Mod");
    if(field=="key_switch_enabled"&&mod->values.count(field))KeySwitchEnabled(mod->values.at(field));
    auto text=Text(bytes.data(),bytes.size());size_t insert=std::string::npos;bool inMod=false;
    std::string newline=text.find("\r\n")!=std::string::npos?"\r\n":"\n";
    for(size_t start=0;start<text.size();){auto end=text.find('\n',start);auto stop=end==std::string::npos?text.size():end+1;auto line=Trim(text.substr(start,(end==std::string::npos?text.size():end)-start));
      if(start==0&&Begins(line,"\xEF\xBB\xBF"))line.erase(0,3);
      if(line=="[Mod]"){inMod=true;insert=stop;}
      else if(inMod&&!line.empty()&&line.front()=='[')inMod=false;
      else if(inMod&&!line.empty()&&line.front()!=';'&&line.front()!='#'){
        auto equals=line.find('=');if(equals!=std::string::npos&&Trim(line.substr(0,equals))==field){
          auto valueStart=text.find('=',start)+1;auto valueEnd=end==std::string::npos?text.size():end;
          while(valueEnd>valueStart&&(text[valueEnd-1]=='\r'||text[valueEnd-1]==' '||text[valueEnd-1]=='\t'))--valueEnd;
          while(valueStart<valueEnd&&(text[valueStart]==' '||text[valueStart]=='\t'))++valueStart;
          text.replace(valueStart,valueEnd-valueStart,enabled?"1":"0");return text;
        }
      }start=stop;
    }
    Require(insert!=std::string::npos,"key settings Mod section absent");
    text.insert(insert,std::string(insert&&text[insert-1]!='\n'?newline:"")+field+"="+(enabled?"1":"0")+newline);return text;
  }
  bool Preview(const EiemDirectory::Package& p,bool gui=false){
    return Store().PreviewModSetting(p,gui);
  }
  void Capture(const EiemDirectory::Package& p,bool enabled,bool gui=false){
    Store().CaptureModSetting(p,enabled,gui);
  }
  template<class Log> void Flush(Log log,bool force=false){
    Store().Flush(log,force);
  }
};

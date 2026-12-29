#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>
#include <utility>

// Session-only. No Unity references, account values or UI text cross to Ins.
namespace EiemGameUi {
struct Options {
  bool hideUid=true;
  bool hideAll=false;
  std::set<uint64_t> layers;
  void RestoreLayers() { hideAll=false; layers.clear(); }
  bool Wants(uint64_t key,bool canvas,bool uid) const {
    return (uid&&hideUid)||(canvas&&hideAll)||layers.count(key)!=0;
  }
};
struct Layer {
  uint64_t key=0;   // local token for this live instance, never a Unity pointer
  std::string path;
  int order=0;
  bool canvas=false;
  bool uid=false;
  bool masked=false;
};
struct Report {
  std::vector<Layer> layers;
  size_t uidFound=0,uidMasked=0,errors=0;
  bool ready=false;
};
class Channel {
  mutable std::mutex lock;
  Options desired;
  std::shared_ptr<const Report> published;
public:
  std::atomic_bool inspecting{false};
  std::atomic<uint64_t> revision{1};
  Options Read() const {
    std::lock_guard<std::mutex> guard(lock);
    return desired;
  }
  void Write(Options next) {
    std::lock_guard<std::mutex> guard(lock);
    desired=std::move(next);
    Refresh();
  }
  // Unity can retire a widget while Ins is closed. A retired token is never reused.
  void Retire(uint64_t key) {
    std::lock_guard<std::mutex> guard(lock);
    desired.layers.erase(key);
  }
  void Refresh() { revision.fetch_add(1,std::memory_order_release); }
  void Publish(std::shared_ptr<const Report> next) {
    std::atomic_store(&published,std::move(next));
  }
  std::shared_ptr<const Report> View() const {return std::atomic_load(&published);}
};

inline bool Digit(char c) noexcept {return c>='0'&&c<='9';}
inline std::string Lower(std::string s) {
  for(auto& c:s)if(c>='A'&&c<='Z')c=char(c+('a'-'A'));
  return s;
}
// Do not match substrings like "Guide", "UIDialog" or editable account fields.
inline bool UidNode(std::string name) {
  name=Lower(std::move(name));
  const auto clone=name.find("(clone)");
  if(clone!=std::string::npos)name.resize(clone);
  std::string key;
  for(char c:name)if(c!=' '&&c!='_'&&c!='-')key.push_back(c);
  if(key.find("uid")==std::string::npos&&key.find("playerid")==std::string::npos&&
     key.find("userid")==std::string::npos)return false;
  for(const char* tag:{"uid","playeruid","useruid","playerid","userid","roleuid","accountuid"}){
    if(key==tag)return true;
    for(const char* part:{"text","txt","label","num","number","value","node","root","group","panel","hud","watermark","canvas","info"})
      if(key==std::string(tag)+part||key==std::string(part)+tag)return true;
  }
  return false;
}
enum class Label { Other, Uid, Prefix, Number };
// A bare number is never a UID on its own. Only a direct sibling of a
// standalone UID caption can qualify. Never publish or log the input string.
inline Label Classify(const std::string& text) {
  if(text.empty()||text.size()>96)return Label::Other;
  std::string s;
  for(size_t i=0;i<text.size();++i){
    if(text[i]=='<'){
      i=text.find('>',i);
      if(i==std::string::npos)return Label::Other;
    }else if(text[i]!=' '&&text[i]!='\t'&&text[i]!='\n'&&text[i]!='\r')s.push_back(text[i]);
  }
  s=Lower(std::move(s));
  const bool uid=s.compare(0,3,"uid")==0;
  size_t pos=uid?3:0;
  if(uid){
    if(s.compare(pos,1,":")==0)++pos;
    else if(s.compare(pos,3,"\xef\xbc\x9a")==0)pos+=3;
    if(pos==s.size())return Label::Prefix;
  }
  const size_t count=s.size()-pos;
  if(count<6||count>20)return Label::Other;
  for(;pos<s.size();++pos)if(!Digit(s[pos]))return Label::Other;
  return uid?Label::Uid:Label::Number;
}
// Some runtime object names include numeric IDs. Keep the hierarchy useful
// without reflecting long numbers into the layer browser.
inline std::string DisplayName(const std::string& name) {
  if(Classify(name)==Label::Uid)return "UID";
  std::string out;
  for(size_t i=0;i<name.size();){
    if(Digit(name[i])){
      const size_t start=i;
      while(i<name.size()&&Digit(name[i]))++i;
      out+=(i-start>=6)?"***":name.substr(start,i-start);
    }else{
      char c=name[i++];
      out.push_back(static_cast<unsigned char>(c)<32||c=='#'?'_':c);
    }
  }
  return out.empty()?"?":out;
}
} // namespace EiemGameUi

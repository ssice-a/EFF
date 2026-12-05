#pragma once
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <charconv>
#include <string>
#include <string_view>

struct EiemKeyChord {
  UINT vk = 0;
  UINT modifiers = 0;
  bool operator==(const EiemKeyChord &other) const {
    return vk == other.vk && modifiers == other.modifiers;
  }
};

inline constexpr UINT EiemKeyModifiers = MOD_CONTROL | MOD_SHIFT | MOD_ALT | MOD_WIN;
namespace EiemInputCode {
inline constexpr UINT WheelFirst=0x100, WheelEnd=0x104, NumpadEnter=0x104, MainEnter=0x105;
inline constexpr UINT PadFirst=0x110, PadGuide=0x128, PadShare=0x129, PadEnd=0x12a;
inline constexpr UINT ButtonFirst=0x200, ButtonCount=256, AxisFirst=0x300, AxisCount=32;
inline constexpr UINT HatFirst=0x340, HatCount=16;
inline bool Wheel(UINT code) { return code>=WheelFirst && code<WheelEnd; }
inline bool Press(UINT code,bool held) { return !held || Wheel(code); }
inline bool Pad(UINT code) { return code>=PadFirst && code<PadEnd; }
inline bool RawController(UINT code) { return code>=ButtonFirst && code<HatFirst+4*HatCount; }
}
inline bool EiemKeyChordMatches(EiemKeyChord chord, UINT modifiers) {
  return chord.vk && chord.modifiers == modifiers;
}
inline bool EiemValidKeyChord(EiemKeyChord key) {
  using namespace EiemInputCode;
  const auto code=key.vk;
  return !(key.modifiers & ~EiemKeyModifiers) &&
    ((code>=1 && code<=0xfe) || Wheel(code) || code==NumpadEnter || code==MainEnter ||
     Pad(code) || RawController(code));
}
inline void EiemKeyTrim(std::string &s) {
  auto nonspace = [](unsigned char c) { return !std::isspace(c); };
  s.erase(s.begin(), std::find_if(s.begin(), s.end(), nonspace));
  s.erase(std::find_if(s.rbegin(), s.rend(), nonspace).base(), s.end());
}
namespace EiemKeyNames {
struct NamedCode { const char* name; UINT code; };
inline constexpr NamedCode names[] = {
#define EFF_KEY(name, code) {name, code},
#define EFF_KEY_ALIAS(alias, name)
#include "../tools/nativepack/input_keys.def"
#undef EFF_KEY_ALIAS
#undef EFF_KEY
};
struct Alias { const char* alias; const char* name; };
inline constexpr Alias aliases[] = {
#define EFF_KEY(name, code)
#define EFF_KEY_ALIAS(alias, name) {alias, name},
#include "../tools/nativepack/input_keys.def"
#undef EFF_KEY_ALIAS
#undef EFF_KEY
};
inline constexpr NamedCode modifiers[] = {
  {"CTRL",MOD_CONTROL},{"SHIFT",MOD_SHIFT},{"ALT",MOD_ALT},{"WIN",MOD_WIN}
};
inline constexpr const char* directions[] = {"UP","RIGHT","DOWN","LEFT"};
inline UINT Number(std::string_view value, UINT min, UINT max, int radix=10) {
  if(value.empty()) return 0;
  UINT number=0;
  const auto result=std::from_chars(value.data(),value.data()+value.size(),number,radix);
  return result.ec==std::errc{} && result.ptr==value.data()+value.size() &&
         number>=min && number<=max ? number : 0;
}
inline UINT Code(std::string_view name) {
  using namespace EiemInputCode;
  if(name.size()==1 && ((name[0]>='A'&&name[0]<='Z')||(name[0]>='0'&&name[0]<='9')))
    return name[0];
  for(const auto& entry:names) if(name==entry.name) return entry.code;
  if(name.substr(0,1)=="F") {
    if(UINT n=Number(name.substr(1),1,24)) return VK_F1+n-1;
  } else if(name.substr(0,6)=="NUMPAD" && name.size()==7 && name[6]>='0' && name[6]<='9') {
    return VK_NUMPAD0+name[6]-'0';
  } else if(name.substr(0,2)=="VK") {
    auto value=name.substr(2);
    if(value.substr(0,2)=="0X") return Number(value.substr(2),1,0xfe,16);
    return Number(value,1,0xfe);
  } else if(name.substr(0,10)=="JOY_BUTTON") {
    if(UINT n=Number(name.substr(10),1,ButtonCount)) return ButtonFirst+n-1;
  } else if(name.substr(0,8)=="JOY_AXIS" || name.substr(0,7)=="JOY_HAT") {
    const bool axis=name[4]=='A';
    auto argument=name.substr(axis?8:7);
    auto separator=argument.find('_');
    if(separator==argument.npos) return 0;
    const auto direction=argument.substr(separator+1);
    if(UINT n=Number(argument.substr(0,separator),1,axis?AxisCount:HatCount)) {
      if(axis) {
        if(direction=="NEG" || direction=="POS") return AxisFirst+2*(n-1)+(direction=="POS");
      } else {
        for(UINT i=0;i<4;++i) if(direction==directions[i]) return HatFirst+4*(n-1)+i;
      }
    }
  }
  return 0;
}
}

// Chords take keyboard modifiers and one primary input from any device.
inline bool EiemParseKeyChord(const std::string &text, EiemKeyChord *out) {
  EiemKeyChord chord;
  size_t start=0;
  while(start<=text.size()) {
    const auto end=text.find('+',start);
    auto part=text.substr(start,end==text.npos?end:end-start);
    EiemKeyTrim(part);
    std::transform(part.begin(),part.end(),part.begin(),[](unsigned char c){return char(std::toupper(c));});
    std::string_view name=part;
    for(const auto& alias:EiemKeyNames::aliases) if(name==alias.alias){name=alias.name;break;}
    UINT modifier=0;
    for(const auto& entry:EiemKeyNames::modifiers) if(name==entry.name){modifier=entry.code;break;}
    if(modifier){
      if(chord.modifiers & modifier) return false;
      chord.modifiers|=modifier;
    }else{
      if(chord.vk) return false;
      chord.vk=EiemKeyNames::Code(name);
      if(!chord.vk) return false;
    }
    if(end==text.npos) break;
    start=end+1;
  }
  if(!EiemValidKeyChord(chord)) return false;
  *out=chord;
  return true;
}

inline std::string EiemFormatKeyChord(EiemKeyChord chord) {
  using namespace EiemInputCode;
  if(!EiemValidKeyChord(chord)) return {};
  std::string result;
  if(chord.modifiers & MOD_CONTROL) result+="Ctrl+";
  if(chord.modifiers & MOD_SHIFT) result+="Shift+";
  if(chord.modifiers & MOD_ALT) result+="Alt+";
  if(chord.modifiers & MOD_WIN) result+="Win+";
  const UINT code=chord.vk;
  if((code>='0'&&code<='9')||(code>='A'&&code<='Z')) return result+char(code);
  if(code>=VK_F1&&code<=VK_F24) return result+"F"+std::to_string(code-VK_F1+1);
  if(code>=VK_NUMPAD0&&code<=VK_NUMPAD9) return result+"NUMPAD"+std::to_string(code-VK_NUMPAD0);
  for(const auto& entry:EiemKeyNames::names) if(code==entry.code) return result+entry.name;
  if(code>=ButtonFirst&&code<AxisFirst) return result+"JOY_BUTTON"+std::to_string(code-ButtonFirst+1);
  if(code>=AxisFirst&&code<HatFirst)
    return result+"JOY_AXIS"+std::to_string((code-AxisFirst)/2+1)+((code-AxisFirst)%2?"_POS":"_NEG");
  if(code>=HatFirst)
    return result+"JOY_HAT"+std::to_string((code-HatFirst)/4+1)+"_"+EiemKeyNames::directions[(code-HatFirst)%4];
  return result+"VK"+std::to_string(code);
}

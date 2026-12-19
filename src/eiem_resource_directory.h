#pragma once
// The format-2 resource graph is independent from Unity object creation.
#ifndef NOMINMAX
#define NOMINMAX
#endif
// bcrypt.h depends on the Windows type declarations; keep this include first.
#include <windows.h>

#include <atomic>
#include <bcrypt.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <regex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <vector>

#include "eiem_animation_samples.h"
#include "eiem_camera_animation.h"
#include "eiem_expression.h"
#include "eiem_keys.h"
#include "eiem_control_program.h"
#include "eiem_custom_gui.h"
#include "eiem_effect_native_types.h"
#include "eiem_mod_directory.h"
#pragma comment(lib, "bcrypt.lib")

namespace EiemReadonlyFileRange { class Range; }

namespace EiemDirectory {
using Bytes = std::vector<unsigned char>;
using Digest = std::array<unsigned char, 32>;
struct InputBytes { const unsigned char* data = nullptr; size_t size = 0; };
[[noreturn]] __declspec(noinline) inline void FailRequire(const std::string& message) {
  throw std::runtime_error(message);
}
[[noreturn]] __declspec(noinline) inline void FailRequire(const char* message) {
  throw std::runtime_error(message);
}
inline void Require(bool ok, const std::string& message) {
  if (!ok) FailRequire(message);
}
// Literal checks dominate TypeTree traversal. Build an owning error string
// only on failure, rather than allocating it for every valid scalar/field.
inline void Require(bool ok, const char* message) {
  if (!ok) FailRequire(message);
}
inline size_t AddSize(size_t a,size_t b) {
  Require(b<=SIZE_MAX-a,"byte extent overflow");return a+b;
}
inline size_t MultiplySize(size_t a,size_t b) {
  Require(!a||b<=SIZE_MAX/a,"byte extent overflow");return a*b;
}
inline size_t AlignSize(size_t value,size_t alignment) {
  return AddSize(value,alignment-1)&~(alignment-1);
}
inline uint64_t Le(const Bytes& b, size_t p, size_t n) {
  Require(n <= 8 && p <= b.size() && n <= b.size() - p, "truncated integer");
  uint64_t v = 0;
  for (size_t i = 0; i < n; ++i) v |= uint64_t(b[p + i]) << (i * 8);
  return v;
}
inline std::string Text(const unsigned char* p, size_t n) {
  if (n == 0) return {};
  // The Windows conversion API takes an int length. Validate in chunks at
  // codepoint boundaries instead of imposing that API's width on the field.
  for(size_t offset=0;offset<n;) {
    size_t chunk=std::min(n-offset,size_t(1024*1024));
    if(chunk<n-offset)while(chunk&&(p[offset+chunk]&0xC0)==0x80)--chunk;
    Require(chunk&&MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,
                (const char*)p+offset,int(chunk),nullptr,0)>0,"invalid UTF-8");
    offset+=chunk;
  }
  std::string s((const char*)p, n);
  Require(s.find('\0') == s.npos, "embedded NUL");
  return s;
}
// Editable image sources and the manual converter may sit beside .tex files.
// They are never executable Mod inputs and cannot trigger a native rebuild.
inline bool AuthorAuxiliary(const std::filesystem::path& path) {
  auto extension=path.extension().u8string(),name=path.filename().u8string();
  for(auto& ch:extension)if(ch>='A'&&ch<='Z')ch+=32;
  for(auto& ch:name)if(ch>='A'&&ch<='Z')ch+=32;
  return extension==".png"||extension==".psd"||name=="eff_texture_convert.exe";
}
inline Bytes Read(const std::filesystem::path& p) {
  std::ifstream f(p, std::ios::binary | std::ios::ate);
  Require(bool(f), "cannot open " + p.u8string());
  auto n = f.tellg();
  Require(n >= 0 && uint64_t(n) <= Bytes{}.max_size(), "file size cannot be represented " + p.u8string());
  Bytes b((size_t)n);
  f.seekg(0);
  if (!b.empty()) f.read((char*)b.data(), b.size());
  Require(bool(f), "short file read " + p.u8string());
  return b;
}
inline Digest Sha(const unsigned char* p, size_t n) {
  BCRYPT_HASH_HANDLE hash = nullptr;
  Digest d{};
  // The shared Windows SHA-256 provider creates independent hash objects.
  NTSTATUS status = BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &hash, nullptr, 0, nullptr, 0, 0);
  if (status >= 0) {
    size_t i = 0;
    while (i < n && status >= 0) {
      ULONG step = (ULONG)std::min<size_t>(n - i, 0x10000000);
      status = BCryptHashData(hash, (PUCHAR)(p + i), step, 0);
      i += step;
    }
  }
  if (status >= 0) status = BCryptFinishHash(hash, d.data(), (ULONG)d.size(), 0);
  if (hash) BCryptDestroyHash(hash);
  Require(status >= 0, "SHA256 calculation failed");
  return d;
}
template <class ReadFn>
inline Digest ShaStream(size_t total, ReadFn&& readAt) {
  BCRYPT_HASH_HANDLE hash = nullptr;
  Digest d{};
  NTSTATUS status = BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &hash, nullptr, 0, nullptr, 0, 0);
  constexpr size_t kChunk = 256 * 1024;
  const size_t bufSize = total ? std::min(kChunk, total) : 1;
  std::unique_ptr<unsigned char[]> buf(new unsigned char[bufSize]);
  size_t pos = 0;
  while (pos < total && status >= 0) {
    const size_t step = std::min(bufSize, total - pos);
    readAt(pos, buf.get(), step);
    status = BCryptHashData(hash, buf.get(), static_cast<ULONG>(step), 0);
    pos += step;
  }
  if (status >= 0) status = BCryptFinishHash(hash, d.data(), (ULONG)d.size(), 0);
  if (hash) BCryptDestroyHash(hash);
  Require(status >= 0, "streaming SHA256 calculation failed");
  return d;
}
inline std::string Hex(const unsigned char* p, size_t n) {
  std::string s;
  static const char digits[] = "0123456789ABCDEF";
  for (size_t i = 0; i < n; ++i) {
    s += digits[p[i] >> 4];
    s += digits[p[i] & 15];
  }
  return s;
}
inline bool EqualDigest(const Digest& d, const Bytes& b, size_t p) {
  return p <= b.size() && 32 <= b.size() - p && std::equal(d.begin(), d.end(), b.begin() + p);
}
struct Block {
  size_t offset = 0, size = 0;
  Digest digest{};
};
struct DeferredVerification {
  std::once_flag once;
  std::atomic<bool> complete{false};
  std::string expected;
  const unsigned char* data=nullptr;
  size_t size=0;
};
struct Resource {
  uint32_t kind = 0;
  std::array<unsigned char, 16> type{};
  Bytes bytes;
  std::shared_ptr<const EiemReadonlyFileRange::Range> mapped;
  const unsigned char* mappedBytes = nullptr;
  size_t byteSize = 0;
  bool directoryVerified = false;
  std::map<std::string, Block> blocks;
  // Set only when bytes have been verified. Packages share immutable Resources.
  std::string contentHash;
  std::shared_ptr<DeferredVerification> deferredVerification;
};
inline void VerifyDeferredResource(const Resource& resource) {
  auto state=resource.deferredVerification;
  if(!state)return;
  std::call_once(state->once,[state]{
    Require(state->data&&state->size,"deferred author resource backing absent");
    auto digest=Sha(state->data,state->size);
    Require(Hex(digest.data(),digest.size())==state->expected,
      "mapped author resource content changed before use");
    state->complete.store(true,std::memory_order_release);
  });
}
inline std::string ResourceContentHash(const Resource& resource) {
  if (!resource.contentHash.empty()) return resource.contentHash;
  auto data=resource.mappedBytes?resource.mappedBytes:resource.bytes.data();
  auto size=resource.byteSize?resource.byteSize:resource.bytes.size();
  auto hash=Sha(data,size);return Hex(hash.data(),hash.size());
}
inline size_t ResourceSize(const Resource& resource) { return resource.byteSize ? resource.byteSize : resource.bytes.size(); }
inline const unsigned char* ResourceData(const Resource& resource) { return resource.mappedBytes ? resource.mappedBytes : resource.bytes.data(); }
inline uint64_t Le(const unsigned char* bytes,size_t size,size_t p,size_t n) {
  Require(n<=8&&p<=size&&n<=size-p,"truncated integer");uint64_t value=0;
  for(size_t i=0;i<n;++i)value|=uint64_t(bytes[p+i])<<(i*8);return value;
}
inline uint64_t ResourceLe(const Resource& resource,size_t offset,size_t width) {
  return Le(ResourceData(resource),ResourceSize(resource),offset,width);
}
inline Resource DecodeView(const unsigned char* data,size_t size,unsigned expected,bool verifyPayload=true) {
  Require(size >= 80, "resource header truncated");
  Require(memcmp(data, "EFFRES", 6) == 0 && data[7] == 0,
          "unsupported resource container");
  Resource r;
  r.kind = (uint32_t)Le(data,size,12,4);
  Require(r.kind && (!expected || r.kind == expected),
          "resource kind mismatch");
  Require(Le(data,size,40,8) == size, "resource total size mismatch");
  if(verifyPayload){
    auto bodyHash=Sha(data+80,size-80);
    Require(std::equal(bodyHash.begin(),bodyHash.end(),data+48),
            "resource body SHA256 mismatch");
  }
  std::copy_n(data + 24, 16, r.type.begin());
  size_t count = (size_t)Le(data,size,16,4), directory = (size_t)Le(data,size,20,4);
  Require(directory <= size - 80 && count <= directory / 51, "invalid block directory");
  size_t stop = 80 + directory, p = 80, end = stop;
  for (size_t i = 0; i < count; ++i) {
    Require(p <= stop && stop - p >= 2, "truncated block directory");
    size_t n = (size_t)Le(data,size,p,2);
    p += 2;
    Require(n && n <= stop - p && stop - p - n >= 48, "truncated block name");
    auto name = Text(data + p, n);
    p += n;
    uint64_t off = Le(data,size,p,8), blockSize = Le(data,size,p+8,8);
    Require(off == ((end + 15) & ~size_t(15)) && off <= size && blockSize <= size - off,
            "overlapping/unreferenced block");
    Require(std::all_of(data + end, data + (size_t)off,
                        [](unsigned char v) { return v == 0; }),
            "nonzero block alignment");
    Block block;
    block.offset = (size_t)off;
    block.size = (size_t)blockSize;
    std::copy_n(data + p + 16, 32, block.digest.begin());
    if(verifyPayload){
      auto blockHash=Sha(data+block.offset,block.size);
      Require(std::equal(blockHash.begin(),blockHash.end(),data+p+16),
              "block SHA256 mismatch: " + name);
    }
    Require(r.blocks.emplace(name, block).second, "duplicate block: " + name);
    p += 48;
    end = block.offset + blockSize;
  }
  Require(p == stop && end == size, "unreferenced directory/suffix");
  if(verifyPayload){auto content=Sha(data,size);r.contentHash=Hex(content.data(),content.size());}
  r.byteSize=size;r.directoryVerified=true;
  return r;
}
inline Resource Decode(Bytes bytes, unsigned expected) {
  auto r=DecodeView(bytes.data(),bytes.size(),expected);
  r.bytes = std::move(bytes);
  return r;
}
inline std::vector<std::string> Strings(const Resource& r, const char* name) {
  const auto& b = r.blocks.at(name);
  size_t end = b.offset + b.size, p = b.offset;
  Require(b.size >= 4, "binding table truncated");
  auto data=ResourceData(r);auto size=ResourceSize(r);
  size_t count = (size_t)Le(data,size,p,4);
  p += 4;
  Require(count <= (end - p) / 2, "invalid binding count");
  std::vector<std::string> out;
  std::set<std::string> seen;
  for (size_t i = 0; i < count; ++i) {
    Require(end - p >= 2, "truncated binding length");
    size_t n = (size_t)Le(data,size,p,2);
    p += 2;
    Require(n && n <= end - p, "truncated/empty binding");
    auto text = Text(data + p, n);
    p += n;
    Require(seen.insert(text).second, "duplicate binding");
    out.push_back(text);
  }
  Require(p == end, "binding table suffix");
  return out;
}
using Settings = std::map<std::string, std::string>;
struct Section {
  std::string id;
  Settings values;
  size_t line=0;
  std::string source;
};
inline bool Begins(const std::string& s, const char* prefix) {
  return s.compare(0, strlen(prefix), prefix) == 0;
}
inline std::string Trim(std::string s) {
  EiemKeyTrim(s);
  return s;
}
inline bool TableIdentity(const std::string& row,const char* name,const std::string& key) {
  auto first=row.find('\t');if(first==row.npos||row.substr(0,first)!=name)return false;
  auto second=row.find('\t',first+1);
  return second!=row.npos&&second>first+1&&row.substr(second+1)==key;
}
inline bool Identifier(const std::string& s) {
  return !s.empty() && std::all_of(s.begin(), s.end(), [](unsigned char c) {
    return std::isalnum(c) || c == '_' || c == '.' || c == '-';
  });
}
inline double Number(const std::string& s) {
  double n = 0;
  Require(s != "true" && s != "false" && EiemNumber(s, &n), "invalid finite number: " + s);
  return n;
}
inline bool KeySwitchEnabled(std::string value) {
  for(auto& ch:value)if(ch>='A'&&ch<='Z')ch+=32;
  Require(value=="0"||value=="1"||value=="false"||value=="true","key_switch_enabled must be 0/1 or false/true");
  return value=="1"||value=="true";
}
inline unsigned Integer(const std::string& s) {
  Require(!s.empty() && s.size() <= 10 &&
              std::all_of(s.begin(), s.end(), [](unsigned char c) { return c >= '0' && c <= '9'; }),
          "invalid integer: " + s);
  auto v = std::stoull(s);
  Require(v <= UINT_MAX, "integer overflow");
  return (unsigned)v;
}
inline std::vector<std::string> Split(const std::string& s) {
  std::vector<std::string> out;
  size_t p = 0;
  do {
    size_t e = s.find(',', p);
    auto v = Trim(s.substr(p, e == s.npos ? e : e - p));
    Require(!v.empty(), "empty list item");
    out.push_back(v);
    if (e == s.npos) break;
    p = e + 1;
  } while (true);
  return out;
}
inline std::vector<Section> ParseIni(const Bytes& bytes) {
  auto all = Text(bytes.data(), bytes.size());
  if (Begins(all, "\xEF\xBB\xBF")) all.erase(0, 3);
  std::istringstream input(all);
  std::string line;
  std::vector<Section> out;
  std::set<std::string> seen;
  std::string continuation;
  size_t number = 0;
  while (std::getline(input, line)) {
    ++number;
    auto raw=line;line = Trim(line);
    if(!line.empty()&&line.front()=='['&&line.back()==']'){}
    else if(!out.empty())out.back().source+=raw+"\n";
    if(!(line.size()>1&&line.front()=='['&&line.back()==']')&&
       !out.empty()&&!raw.empty()&&(raw[0]==' '||raw[0]=='\t')){
      auto& section=out.back();
      if(Begins(section.id,"Action")&&continuation=="code"&&section.values.count("code")){
        auto& code=section.values.at("code");
        if(!code.empty()&&code.back()!='\n')code+="\n";
        code+=line+"\n";continue;
      }
      if(!continuation.empty()&&
         (Begins(section.id,"Rule")||Begins(section.id,"RigProfile")||
          Begins(section.id,"StageRule")||Begins(section.id,"Contact")||
          Begins(section.id,"ActorPool")||Begins(section.id,"Interact"))){
        if(!line.empty()&&line.front()!=';'&&line.front()!='#')
          section.values.at(continuation)+="\n"+line;
        continue;
      }
    }
    if (line.empty() || line[0] == ';' || line[0] == '#') continue;
    if (line[0] == '[' && line.back() == ']') {
      auto id = line.substr(1, line.size() - 2);
      Require(Identifier(id) && seen.insert(id).second,
              "invalid/duplicate section at line " + std::to_string(number));
      out.push_back({id, {},number,raw+"\n"});
      continuation.clear();
      continue;
    }
    auto equals = line.find('=');
    Require(!out.empty() && equals != line.npos,
            "expected key=value at line " + std::to_string(number));
    auto key = Trim(line.substr(0, equals)), value = Trim(line.substr(equals + 1));
    const bool ruleContinuation=
      (Begins(out.back().id,"Rule")&&(key=="when"||key=="where"||key=="do"||key=="match"||key=="match.target"||key=="exclude.target"||key=="prefer"))||
      ((Begins(out.back().id,"RigProfile")||Begins(out.back().id,"StageRule")||Begins(out.back().id,"Contact"))&&key=="when")||
      (Begins(out.back().id,"ActorPool")&&(key=="prefer"||key=="exclude"))||
      (Begins(out.back().id,"Interact")&&(key=="enabled"||key=="match.character"));
    const bool actionContinuation=Begins(out.back().id,"Action")&&key=="code";
    Require(!key.empty() && (!value.empty()||ruleContinuation||actionContinuation) && out.back().values.emplace(key, value).second,
            "empty/duplicate setting at line " + std::to_string(number));
    continuation=(ruleContinuation||actionContinuation)?key:std::string{};
  }
  return out;
}
// Required keys define the current schema; additional keys are forward-compatible metadata.
inline void Keys(const Section& s, std::initializer_list<const char*> required,
                 std::initializer_list<const char*> = {},
                 std::initializer_list<const char*> = {}) {
  for (auto k : required) Require(s.values.count(k) != 0, "missing " + s.id + "." + k);
}
struct Identity {
  std::string path, asset;
  bool operator<(const Identity& b) const {
    return std::tie(path, asset) < std::tie(b.path, b.asset);
  }
};
inline std::string LogicalResourcePath(std::string path) {
  Require(!path.empty() && path.back() != '/' && path.find('\\') == path.npos &&
              path.find(':') == path.npos && path.find('\0') == path.npos,
          "invalid logical resource path " + path);
  std::transform(path.begin(), path.end(), path.begin(),
                 [](unsigned char c) { return char(std::tolower(c)); });
  Require(Begins(path, "assets/") || Begins(path, "packages/"),
          "invalid logical resource path " + path);
  for (size_t start = 0; start < path.size();) {
    const auto end = path.find('/', start);
    const auto part = path.substr(start, end == path.npos ? path.size() - start : end - start);
    Require(!part.empty() && part != "." && part != "..",
            "invalid logical resource path " + path);
    if (end == path.npos) break;
    start = end + 1;
  }
  return path;
}
inline Identity Source(const Settings& v, const std::string& prefix) {
  Identity id{LogicalResourcePath(v.at(prefix + "path")), v.at(prefix + "asset")};
  return id;
}
} // namespace EiemDirectory
#include "eiem_shape_animation_types.h"
namespace EiemDirectory {
struct Mesh {
  std::string resource;
  unsigned vertices = 0, indices = 0;
  std::vector<std::string> bones, shapes;
  std::string skeleton;
};
struct Material {
  std::string resource;
  Identity source;
  std::map<std::string, std::string> textures;
  bool hasTextureOverrides = false;
};
struct Texture {
  std::string resource;
  Identity source;
  unsigned width = 0, height = 0, mips = 0, format = 4, filter = 0, wrap = 0, aniso = 0;
  bool linear = false;
  double bias = 0;
};
enum class MaterialScope { Legacy, Visible, Shadows, All };
struct Part {
  std::string mesh, material;
  std::shared_ptr<EiemExpression> visible;
  std::map<std::string, std::string> shapes;
  unsigned materialSlot = 0;
  bool afterimage = true;
  bool additive = false;
  std::string gameSkeleton;
  std::map<std::string,std::string> sourceShapes;
  MaterialScope materialScope = MaterialScope::Legacy;
  std::map<Identity, std::set<Identity>> materialBindings;
};
struct Rule {
  std::vector<std::string> parts;
  std::map<unsigned, Identity> targets;
  bool skip = false;
};
struct Control {
  std::string label;
  double minimum = 0, maximum = 1;
};
struct Binding {
  std::string id, variable, type;
  EiemKeyChord key;
  std::vector<double> values;
  double speed = 1;
  std::string label;
};
} // namespace EiemDirectory
#include "eiem_runtime_control_types.h"
namespace EiemDirectory {
struct Package {
  std::filesystem::path root;
  std::string id;
  Digest iniHash{};
  std::map<std::string, std::shared_ptr<const Resource>> resources;
  std::map<std::string, Mesh> meshes;
  std::map<std::string, Material> materials;
  std::map<std::string, Texture> textures;
  std::map<std::string, Part> parts;
  std::map<std::string, Rule> rules;
  std::map<Identity, std::string> targetIndex;
  EiemVariables defaults;
  std::set<std::string> persistent;
  std::map<std::string, Control> controls;
  std::vector<Binding> bindings;
  std::map<std::string,ShapeAnimation> shapeAnimations;
  std::set<std::string> materialAnimationIds;
  std::map<std::string,MaterialTrack> materialTracks;
  std::map<std::string,EffectAttachment> effects;
  bool keySwitchEnabled=true;
  EiemCustomGui::Declaration customGui;
  bool functional=false;
  std::vector<std::string> requiresMods;
  std::shared_ptr<const EiemControlProgram::Program> program;
  std::string loadError;
  // Compiler-only ownership metadata, reconstructed from the original authors
  // when a composed manifest is decoded. Never authored in mod.ini.
  bool composed=false;
  std::map<std::string,std::pair<std::string,std::string>> partOwners;
  // Installed runtime IDs isolate copies. Persisted INI/state ownership still
  // uses the author's declared ID; the directory isolates each state file.
  std::string authorId;
};
inline const std::string& DeclaredId(const Package& p){return p.authorId.empty()?p.id:p.authorId;}
inline void RestoreRuntimeControls(Package& p){
 for(const auto& row:p.resources){const auto& resource=*row.second;
  if(resource.kind==9){std::string owner;std::map<std::string,MaterialTrack> tracks;auto clip=DecodeMaterialAnimation(resource,owner,tracks);if(owner!=p.id)continue;
   Require(p.materialAnimationIds.insert(clip.id).second&&p.shapeAnimations.emplace(clip.id,clip).second,"duplicate material animation");
   for(const auto& target:tracks)Require(p.materials.count(target.second.material)&&p.materialTracks.emplace(target).second,"material animation missing material/duplicate variable");
  }else if(resource.kind==10){auto decoded=DecodeEffectAttachment(resource,row.second);if(decoded.first!=p.id)continue;auto& e=decoded.second;
   Require((p.parts.count(e.part)||!e.targetPrefab.empty())&&p.controls.count(e.variable)&&p.defaults.count(e.variable)&&p.effects.emplace(e.id,std::move(e)).second,"effect attachment target/control absent or duplicate");}
 }
 std::map<std::tuple<std::string,std::string,unsigned>,std::string> channels;
 for(const auto& row:p.materialTracks){const auto& t=row.second;Require(p.controls.count(row.first)&&p.defaults.count(row.first)&&channels.emplace(std::make_tuple(t.material,t.property,t.component),row.first).second,"material animation channel absent/duplicate target");}
 for(const auto& row:p.effects){const auto& e=row.second;const auto& c=p.controls.at(e.variable);Require(EiemVariableName(e.variable)&&c.minimum==0&&c.maximum==1&&(p.defaults.at(e.variable)==0||p.defaults.at(e.variable)==1),"effect enable control domain differs");}
}
inline void RestoreShapeAnimations(Package& p){
 for(const auto& row:p.resources)if(row.second->kind==8){auto decoded=DecodeShapeAnimation(*row.second);if(decoded.first==p.id)Require(p.shapeAnimations.emplace(decoded.second.id,std::move(decoded.second)).second,"duplicate animation resource");}
 RestoreRuntimeControls(p);
}
inline void ValidateShapeAnimationSamples(const ShapeAnimation& clip,const std::map<std::string,Control>& controls,
                                         const EiemAnimationSamples::Data* data=nullptr){
 const bool cameraSampled=clip.camera&&!clip.camera->isCurve;
 const size_t cameraScalars=cameraSampled?(1u+(clip.camera->HasNear()?1u:0u)):0u;
 const size_t cameraTransforms=cameraSampled?1u:0u;
 if(data)Require(data->scalar.size()==clip.tracks.size()+clip.faceTracks.size()+cameraScalars&&data->bone.size()==clip.boneTracks.size()+clip.transformTracks.size()+cameraTransforms,"animation sample channel count differs from INI bindings");
 size_t sampleCount=0;
 for(const auto& track:clip.tracks){auto c=controls.find(track.first);Require(c!=controls.end(),"animation track absent");
  const auto& samples=clip.ScalarSamples(track.first,data);
  Require(samples.size()>=2&&(!sampleCount||sampleCount==samples.size()),"animation channels do not share one sample timeline");sampleCount=samples.size();
  Require(std::all_of(samples.begin(),samples.end(),[&](float v){return std::isfinite(v)&&v>=c->second.minimum-1e-6&&v<=c->second.maximum+1e-6;}),"animation weight exceeds shape range");}
 for(const auto& track:clip.faceTracks){const auto& samples=clip.FaceSamples(track,data);
  Require(samples.size()>=2&&(!sampleCount||sampleCount==samples.size()),"facial channels do not share the sample timeline");sampleCount=samples.size();
  Require(std::all_of(samples.begin(),samples.end(),[](float weight){return std::isfinite(weight)&&weight>=0&&weight<=1;}),"native facial weight exceeds 0–1");}
 std::set<std::pair<std::string,std::string>> bones;
 for(const auto& track:clip.boneTracks){const auto& samples=clip.BoneSamples(track,data);
  Require(!track.skeleton.empty()&&!track.path.empty()&&bones.emplace(track.skeleton,track.path).second&&samples.size()>=2&&(!sampleCount||sampleCount==samples.size()),"animation Bone channels do not share one sample timeline or have duplicate targets");sampleCount=samples.size();
  for(const auto& sample:samples){double rotation=0;for(size_t i=0;i<sample.size();++i){Require(std::isfinite(sample[i]),"animation Bone sample is nonfinite");if(i>=3&&i<7)rotation+=double(sample[i])*sample[i];}Require(std::abs(rotation-1.0)<=.001,"animation Bone rotation is not normalized");}}
  for(const auto& track:clip.transformTracks){const auto& samples=clip.TransformSamples(track,data);
   Require(!track.hierarchy.empty()&&!track.path.empty()&&samples.size()>=2&&(!sampleCount||sampleCount==samples.size()),"animation Transform channels do not share one sample timeline");sampleCount=samples.size();
   for(const auto& sample:samples){double rotation=0;for(size_t i=0;i<sample.size();++i){Require(std::isfinite(sample[i]),"animation Transform sample is nonfinite");if(i>=3&&i<7)rotation+=double(sample[i])*sample[i];}Require(std::abs(rotation-1.0)<=.001&&sample[7]>0&&sample[8]>0&&sample[9]>0,"animation Transform sample rotation/scale differs");}}
  if(clip.camera){
   if(clip.camera->isCurve){
    const auto* curve=clip.CameraCurve(data);
    Require(curve!=nullptr,"animation Camera curve payload absent");
    EiemCameraAnimation::ValidateCurve(*curve);
    if(!sampleCount)sampleCount=2;
   }else{
    const auto& transforms=clip.CameraTransforms(data);
    const auto& fovs=clip.CameraFovs(data);
    const auto* nears=clip.CameraNears(data);
    EiemCameraAnimation::ValidateSamples(transforms,fovs,nears,clip.camera->cutFrames);
    Require(!sampleCount||sampleCount==transforms.size(),"animation Camera channels do not share one sample timeline");
    sampleCount=transforms.size();
   }
  }
  Require(sampleCount>=2||!clip.nativeOutputs.empty()||clip.HasAudio(),"animation clip has no sampled channels or native outputs");
}
inline void ValidateShapeAnimations(const Package& p){
 std::set<std::string> speeds;
 for(const auto& row:p.shapeAnimations){const auto& clip=row.second;
  if(!clip.speedVariable.empty()){
   Require(!p.controls.count(clip.speedVariable)&&speeds.insert(clip.speedVariable).second,"animation speed variable aliases a shape or another group");
   Require(p.defaults.count(clip.speedVariable)&&p.defaults.at(clip.speedVariable)==clip.speed&&p.persistent.count(clip.speedVariable),"animation speed default/persistence absent");
  }else{
   Require(clip.HasAudio(),"non-audio animation requires speed_variable");
  }
  std::set<std::pair<std::string,std::string>> facial;
  for(const auto& track:clip.faceTracks){
   const auto& c=track.control;
   Require(!track.skeleton.empty()&&c.size()<=128&&Identifier(c)&&
           (Begins(c,"eye_")||Begins(c,"brow_")||Begins(c,"mouth_"))&&
           facial.emplace(track.skeleton,c).second&&facial.size()<=128,"native facial channel binding differs");
  }
  if(!clip.sampleSource){ValidateShapeAnimationSamples(clip,p.controls);continue;}
   Require(clip.scalarChannels.size()==clip.tracks.size()&&(!clip.tracks.empty()||!clip.boneTracks.empty()||!clip.transformTracks.empty()||!clip.faceTracks.empty()||clip.HasCamera()),"animation lazy channel declaration differs");
   std::set<size_t> scalar,bone;std::set<std::pair<std::string,std::string>> targets,transforms;
  for(const auto& track:clip.tracks)Require(p.controls.count(track.first)&&clip.scalarChannels.count(track.first)&&scalar.insert(clip.scalarChannels.at(track.first)).second,"animation lazy scalar binding differs");
  for(const auto& track:clip.faceTracks)Require(scalar.insert(track.channel).second,"animation facial sample index is duplicated");
  if(clip.camera&&!clip.camera->isCurve){
   Require(scalar.insert(clip.camera->fovChannel).second,"animation camera FOV sample index is duplicated");
   if(clip.camera->HasNear())Require(scalar.insert(clip.camera->nearChannel).second,"animation camera near sample index is duplicated");
  }
  for(size_t i=0;i<scalar.size();++i)Require(scalar.count(i),"animation scalar channel indices are not contiguous");
  for(const auto& track:clip.boneTracks)Require(!track.skeleton.empty()&&!track.path.empty()&&targets.emplace(track.skeleton,track.path).second&&bone.insert(track.channel).second,"animation lazy Bone binding differs");
   for(const auto& track:clip.transformTracks)Require(!track.hierarchy.empty()&&!track.path.empty()&&transforms.emplace(track.hierarchy,track.path).second&&bone.insert(track.channel).second,"animation lazy Transform binding differs");
  if(clip.camera&&!clip.camera->isCurve)Require(bone.insert(clip.camera->transformChannel).second,"animation camera transform sample index is duplicated");
  for(size_t i=0;i<bone.size();++i)Require(bone.count(i),"animation Bone channel indices are not contiguous");
 }
}
inline std::filesystem::path DiskPath(const std::filesystem::path& root,
                                      const std::string& relative, unsigned kind) {
  const char* folder = kind == 1 ? "meshes/" : kind == 2 ? "materials/" : kind == 4 ? "textures/" : "resources/";
  Require((Begins(relative, folder) || Begins(relative, "resources/")) && relative.find('\\') == relative.npos &&
              relative.find(':') == relative.npos,
          "resource folder/kind mismatch");
  auto r = std::filesystem::u8path(relative);
  for (const auto& c : r) Require(c != ".." && c != "." && !c.empty(), "unsafe resource path");
  auto path = std::filesystem::weakly_canonical(root / r), rel = path.lexically_relative(root);
  Require(!rel.empty() && !rel.is_absolute() && *rel.begin() != "..",
          "resource escaped Mod folder");
  return path;
}
inline Package LoadImpl(const std::filesystem::path& directory,const Package* verified,
                        const Bytes* inputIni,
                        const std::map<std::string,InputBytes>* inputResources) {
  Package p;
  p.root = inputIni ? std::filesystem::weakly_canonical(directory) : std::filesystem::canonical(directory);
  auto ini = inputIni ? *inputIni : Read(p.root / "mod.ini");
  auto sections = ParseIni(ini);
  p.iniHash = Sha(ini.data(), ini.size());
  std::set<std::string> allowed{"mod.ini"};
  bool mod = false, constants = false, effectOnly=false;
  for (const auto& s : sections) {
    if (s.id == "Mod") {
      Keys(s, {"format", "id"}, {"key_switch_enabled","type"});
      if(s.values.count("type"))Require(s.values.at("type")=="effect","unknown Mod type");
      effectOnly=s.values.count("type")!=0;
      Require(Identifier(s.values.at("id")),
              "unsupported Mod format/id");
      p.id = s.values.at("id");
      if(s.values.count("key_switch_enabled"))p.keySwitchEnabled=KeySwitchEnabled(s.values.at("key_switch_enabled"));
      mod = true;
    }
    if (s.id == "Constants") {
      constants = true;
      for (const auto& row : s.values) {
        bool persist = Begins(row.first, "persist ");
        auto var = persist ? row.first.substr(8) : row.first;
        Require(EiemVariableName(var) && p.defaults.emplace(var, Number(row.second)).second,
                "invalid/duplicate state");
        if (persist) p.persistent.insert(var);
      }
    }
  }
  Require(mod && constants, "Mod and Constants required; format 2 only");
  auto load = [&](const std::string& relative, unsigned kind) -> const Resource& {
    auto found = p.resources.find(relative);
    if (found != p.resources.end()) {
      Require(!kind || found->second->kind == kind, "resource alias kind");
      return *found->second;
    }
    std::shared_ptr<const Resource> resource;
    if(verified){auto cached=verified->resources.find(relative);if(cached!=verified->resources.end()){
      Require(!kind||cached->second->kind==kind,"verified resource alias kind");resource=cached->second;
    }}
    if(!resource&&inputResources){
      auto input=inputResources->find(relative);
      Require(input!=inputResources->end()&&input->second.data&&input->second.size,
              "in-memory author resource is absent");
      auto path=DiskPath(p.root,relative,kind);
      (void)path;
      resource=std::make_shared<Resource>(
          Decode(Bytes(input->second.data,input->second.data+input->second.size),kind));
    }
    if(!resource)resource=std::make_shared<Resource>(Decode(Read(DiskPath(p.root,relative,kind)),kind));
    allowed.insert(relative);
    p.resources.emplace(relative, resource);
    return *resource;
  };
  static const std::set<std::string> geometry = {"m_SubMeshes",
                                                 "m_Shapes",
                                                 "m_BindPose",
                                                 "m_BoneNameHashes",
                                                 "m_BonesAABB",
                                                 "m_VariableBoneCountWeights",
                                                 "m_MeshCompression",
                                                 "m_IndexFormat",
                                                 "m_IndexBuffer",
                                                 "m_VertexData",
                                                 "m_CompressedMesh",
                                                 "m_LocalAABB",
                                                 "m_StreamData",
                                                 "m_BonesPerVertex",
                                                 "@geometry",
                                                 "@bones",
                                                 "@shapes"};
  bool genericResources=false;
  for (const auto& s : sections) {
    const auto& v = s.values;
    if (s.id == "Mod" || s.id == "Constants") continue;
    if (Begins(s.id, "ShapeAnimation")) {
      Keys(s,{"path"});auto decoded=DecodeShapeAnimation(load(v.at("path"),8));
      Require(decoded.first==p.id&&s.id=="ShapeAnimation"+decoded.second.id&&p.shapeAnimations.emplace(decoded.second.id,std::move(decoded.second)).second,"shape animation owner/id mismatch");
    } else if (Begins(s.id, "MaterialAnimation")||Begins(s.id,"EffectAttachment")) {
      Keys(s,{"path"});auto kind=Begins(s.id,"MaterialAnimation")?9u:10u;const auto& resource=load(v.at("path"),kind);
      if(kind==9){std::string owner;std::map<std::string,MaterialTrack> targets;auto clip=DecodeMaterialAnimation(resource,owner,targets);Require(owner==p.id&&s.id=="MaterialAnimation"+clip.id,"material animation declaration identity");}
      else {auto decoded=DecodeEffectAttachment(resource,p.resources.at(v.at("path")));Require(decoded.first==p.id&&s.id=="EffectAttachment"+decoded.second.id,"effect attachment declaration identity");}
    } else if (Begins(s.id, "Resource")) {
      Keys(s, {"path"});
      Require(Begins(v.at("path"), "resources/"), "generic resource folder mismatch");
      auto kind=load(v.at("path"),0).kind;Require(kind!=8&&kind!=9&&kind!=10,"runtime controls require their typed declaration");
      genericResources=true;
    } else if (Begins(s.id, "Mesh")) {
      Keys(s, {"path"});
      const auto& r = load(v.at("path"), 1);
      std::set<std::string> fields;
      for (const auto& b : r.blocks) fields.insert(b.first);
      Require(fields == geometry, "incomplete/unknown Mesh fields");
      auto g = r.blocks.at("@geometry");
      Require(g.size == 8, "invalid geometry metadata");
      Mesh m;
      m.resource = v.at("path");
      m.vertices = (unsigned)ResourceLe(r, g.offset, 4);
      m.indices = (unsigned)ResourceLe(r, g.offset + 4, 4);
      Require(m.vertices && m.indices && m.indices % 3 == 0, "invalid geometry count");
      m.bones = Strings(r, "@bones");
      m.shapes = Strings(r, "@shapes");
      p.meshes.emplace(s.id, std::move(m));
    } else if (Begins(s.id, "Material")) {
      Keys(s, {"path", "source.path", "source.asset"}, {}, {"texture."});
      const auto& r = load(v.at("path"), 2);
      Material m;
      m.resource = v.at("path");
      m.source = Source(v, "source.");
      for (const auto& b : r.blocks) Require(!Begins(b.first, "@"), "invalid material metadata");
      for (const auto& row : v)
        if (Begins(row.first, "texture.")) {
          Require(row.first.size() > 8, "empty texture property");
          m.textures.emplace(row.first.substr(8), row.second);
        }
      p.materials.emplace(s.id, std::move(m));
    } else if (Begins(s.id, "Texture")) {
      Keys(s, {"path"}, {"source.path", "source.asset", "width", "height", "format", "mip_count",
                        "linear", "filter", "wrap", "aniso", "mip_bias"});
      const auto& r = load(v.at("path"), 4);
      Require(r.blocks.count("pixels") &&
                  (r.blocks.size() == 1 || (r.blocks.size() == 2 && r.blocks.count("@texture"))) &&
                  std::all_of(r.type.begin(), r.type.end(), [](unsigned char c) { return !c; }),
              "invalid Pixels resource");
      Texture t;
      t.resource = v.at("path");
      if (v.count("source.path") || v.count("source.asset")) t.source = Source(v, "source.");
      auto setting = [&](const char* key, const char* fallback) {
        auto it = v.find(key); return it == v.end() ? std::string(fallback) : it->second;
      };
      if (r.blocks.count("@texture")) {
        const auto& spec = r.blocks.at("@texture");
        auto version = ResourceLe(r, spec.offset, 4);
        Require((version == 1 && spec.size == 20 && ResourceLe(r, spec.offset + 12, 4) == 4) ||
                    (version == 2 && spec.size == 52 &&
                     (ResourceLe(r, spec.offset + 12, 4) == 25 || ResourceLe(r, spec.offset + 12, 4) == 27)),
                "unsupported TEX metadata structure/pixel encoding");
        t.width = (unsigned)ResourceLe(r, spec.offset + 4, 4);
        t.height = (unsigned)ResourceLe(r, spec.offset + 8, 4);
        t.format = (unsigned)ResourceLe(r, spec.offset + 12, 4);
        t.mips = (unsigned)ResourceLe(r, spec.offset + 16, 4);
      } else {
        Require(v.count("width") && v.count("height") && v.count("mip_count") &&
                    v.count("format") && v.at("format") == "RGBA32", "legacy TEX needs INI dimensions; re-export once");
        t.width = Integer(v.at("width")); t.height = Integer(v.at("height")); t.mips = Integer(v.at("mip_count"));
      }
      t.filter = Integer(setting("filter", "1"));
      t.wrap = Integer(setting("wrap", "0"));
      t.aniso = Integer(setting("aniso", "1"));
      t.bias = Number(setting("mip_bias", "0"));
      Require(setting("linear", "false") == "true" || setting("linear", "false") == "false",
              "unsupported texture encoding/color");
      t.linear = setting("linear", "false") == "true";
      Require(t.width && t.height && t.width <= INT_MAX && t.height <= INT_MAX && t.mips &&
                  t.filter <= 2 && t.wrap <= 3 && t.aniso <= 16 &&
                  std::abs(t.bias) <= 3.402823466e38,
              "invalid texture declaration range");
      size_t size = 0;
      unsigned w = t.width, h = t.height, maxMips = 1;
      for (unsigned n = std::max(w, h); n > 1; n >>= 1) ++maxMips;
      Require(t.mips <= maxMips, "too many mip levels");
      for (unsigned i = 0; i < t.mips; ++i) {
        size_t mipBytes;
        if (t.format == 4) {
          Require(uint64_t(w) * h <= UINT_MAX / 4, "texture layer exceeds native size field");
          mipBytes = (size_t)w * h * 4;
        } else {
          auto blocks = MultiplySize(std::max(1u, (w + 3) / 4), std::max(1u, (h + 3) / 4));
          mipBytes = MultiplySize(blocks, 16);
        }
        size = AddSize(size, mipBytes);
        Require(size <= UINT_MAX, "texture exceeds native size field");
        w = std::max(1u, w / 2);
        h = std::max(1u, h / 2);
      }
      Require(size == r.blocks.at("pixels").size,
              "pixel size does not match TEX dimensions/mips");
      p.textures.emplace(s.id, std::move(t));
    } else if (Begins(s.id, "Part")) {
      Keys(s, {"mesh", "material", "visible"}, {}, {"shape."});
      Part part;
      part.mesh = v.at("mesh");
      part.material = v.at("material");
      std::string error;
      part.visible = EiemExpressionParser(v.at("visible"), error).Parse();
      Require(part.visible && part.visible->Validate(p.defaults, error),
              "invalid visibility: " + s.id + ": " + error);
      for (const auto& row : v)
        if (Begins(row.first, "shape.")) {
          Require(row.first.size() > 6, "empty shape channel");
          part.shapes.emplace(row.first.substr(6), row.second);
        }
      p.parts.emplace(s.id, std::move(part));
    } else if (Begins(s.id, "ShapeControl")) {
      Keys(s, {"variable", "label", "min", "max"});
      auto var = v.at("variable");
      Control c{v.at("label"), Number(v.at("min")), Number(v.at("max"))};
      Require(p.defaults.count(var) && c.minimum < c.maximum && p.defaults.at(var) >= c.minimum &&
                  p.defaults.at(var) <= c.maximum && p.controls.emplace(var, c).second,
              "invalid shape control/default");
    } else if (Begins(s.id, "Key")) {
      const bool switchSection=Begins(s.id,"KeySwitch");
      if(switchSection)Keys(s,{"key","type"},{"speed","label"},{"$"});
      else Keys(s,{"key","type"},{"speed"},{"$"});
      Binding b;
      b.id = s.id;
      b.type = v.at("type");
      if(switchSection&&v.count("label"))b.label=v.at("label");
      Require(EiemParseKeyChord(v.at("key"), &b.key), "unknown key chord");
      Require(b.type == "cycle" || b.type == "hold" || b.type == "press", "unsupported key type");
      Require(b.type!="hold"||!EiemInputCode::Wheel(b.key.vk),"mouse wheel only supports press or cycle");
      size_t assignments = 0;
      for (const auto& row : v)
        if (Begins(row.first, "$")) {
          ++assignments;
          b.variable = row.first;
          for (const auto& text : Split(row.second)) b.values.push_back(Number(text));
        }
      Require(assignments == 1 && p.defaults.count(b.variable),
              "key requires one declared state assignment");
      if (v.count("speed")) b.speed = Number(v.at("speed"));
      Require(b.speed > 0 && (b.type == "hold" || !v.count("speed")), "invalid speed declaration");
      if (b.type == "cycle") {
        std::set<double> values(b.values.begin(), b.values.end());
        Require(b.values.size() >= 2 && values.size() == b.values.size() &&
                    values.count(p.defaults.at(b.variable)),
                "invalid cycle values/default");
      } else
        Require(b.values.size() == 1, "press/hold requires one target");
      p.bindings.push_back(std::move(b));
    } else if (Begins(s.id, "Replace")) {
      Keys(s, {"target.path", "target.asset"}, {"parts", "handling", "target.bundle"}, {"lod."});
      Rule rule;
      rule.skip = v.count("handling") != 0;
      Require(!rule.skip || v.at("handling") == "skip", "unknown handling");
      Require(rule.skip != bool(v.count("parts")), "rule requires parts or skip");
      if (!rule.skip) {
        rule.parts = Split(v.at("parts"));
        Require(
            std::set<std::string>(rule.parts.begin(), rule.parts.end()).size() == rule.parts.size(),
            "duplicate replacement part");
      }
      rule.targets.emplace(0, Source(v, "target."));
      std::map<unsigned, Settings> lods;
      for (const auto& row : v)
        if (Begins(row.first, "lod.")) {
          std::smatch match;
          Require(
              std::regex_match(row.first, match, std::regex("lod\\.([1-9][0-9]*)\\.(path|asset|bundle)")),
              "invalid LOD key");
          lods[Integer(match[1])][match[2]] = row.second;
        }
      for (const auto& lod : lods) {
        Require(lod.second.count("path")&&lod.second.count("asset")&&
          (lod.second.size()==2||(lod.second.size()==3&&lod.second.count("bundle"))), "incomplete LOD identity");
        rule.targets.emplace(lod.first, Source(lod.second, ""));
      }
      for (const auto& target : rule.targets)
        Require(p.targetIndex.emplace(target.second, s.id).second, "duplicate path+asset target");
      p.rules.emplace(s.id, std::move(rule));
    } else
      throw std::runtime_error("unknown INI section: " + s.id);
  }
  RestoreRuntimeControls(p);
  Require(effectOnly?(!p.effects.empty()&&p.parts.empty()&&p.rules.empty()&&p.meshes.empty()&&p.materials.empty()&&p.textures.empty()&&p.materialTracks.empty()):(genericResources||(!p.parts.empty()&&!p.rules.empty())),"Mod requires valid character resources or standalone effect declarations");
  std::set<std::string> usedMesh, usedMaterial, usedTexture, usedControl, usedPart;
  for(const auto& row:p.materialTracks)usedControl.insert(row.first);
  for(const auto& row:p.effects)usedControl.insert(row.second.variable);
  for (const auto& row : p.parts) {
    const auto& part = row.second;
    Require(p.meshes.count(part.mesh) && p.materials.count(part.material),
            "unresolved part resources " + row.first);
    usedMesh.insert(part.mesh);
    usedMaterial.insert(part.material);
    for (const auto& shape : part.shapes) {
      const auto& channels = p.meshes.at(part.mesh).shapes;
      Require(std::find(channels.begin(), channels.end(), shape.first) != channels.end() &&
                  p.controls.count(shape.second),
              "unresolved shape binding " + row.first);
      usedControl.insert(shape.second);
    }
  }
  for (const auto& row : p.materials)
    for (const auto& tex : row.second.textures) {
      Require(p.textures.count(tex.second), "unresolved material texture");
      usedTexture.insert(tex.second);
    }
  for (const auto& row : p.rules)
    for (const auto& part : row.second.parts) {
      Require(p.parts.count(part), "unresolved replacement part");
      usedPart.insert(part);
    }
  Require(usedMesh.size() == p.meshes.size() && usedMaterial.size() == p.materials.size() &&
              usedTexture.size() == p.textures.size() && usedControl.size() == p.controls.size() &&
              usedPart.size() == p.parts.size(),
          "unreferenced declaration");
  for (const auto& state : p.defaults) {
    const Binding* cycle = nullptr;
    for (const auto& b : p.bindings)
      if (b.variable == state.first && b.type == "cycle") {
        if (!cycle)
          cycle = &b;
        else
          Require(std::set<double>(cycle->values.begin(), cycle->values.end()) ==
                      std::set<double>(b.values.begin(), b.values.end()),
                  "shared-state cycle domains differ");
      }
    for (const auto& b : p.bindings)
      if (b.variable == state.first)
        for (double target : b.values) {
          if (cycle)
            Require(std::find(cycle->values.begin(), cycle->values.end(), target) !=
                        cycle->values.end(),
                    "key exceeds cycle domain");
          if (p.controls.count(state.first)) {
            const auto& c = p.controls.at(state.first);
            Require(target >= c.minimum && target <= c.maximum, "shape key exceeds control range");
          }
        }
  }
  ValidateShapeAnimations(p);
  if(std::filesystem::is_regular_file(p.root/"source-inputs.bin"))allowed.insert("source-inputs.bin");
  if(std::filesystem::is_regular_file(p.root/"compiled.bin"))allowed.insert("compiled.bin");
  static const std::regex compiledBlob("compiled\\.blocks/[0-9A-Fa-f]{64}\\.bin");
  static const std::regex compiledTemporary("(?:compiled\\.bin|compiled\\.blocks/[0-9A-Fa-f]{64}\\.bin)\\.tmp-[0-9]+-[0-9]+-[0-9]+");
  std::set<std::string> actual;
  if(inputResources){
    actual.insert("mod.ini");
    for(const auto& file:*inputResources)actual.insert(file.first);
  }else for (const auto& file : EiemModDirectory::Files(p.root)) {
      auto relative=file.lexically_relative(p.root).generic_u8string();
      // Player preferences are not author resources and are excluded from the
      // package digest. A concurrent atomic save can expose a temporary file.
      if (relative=="state.ini" || std::regex_match(relative,std::regex("state\\.ini\\.tmp-[0-9]+"))) continue;
      if (AuthorAuxiliary(file)) continue;
      if (std::regex_match(relative,compiledTemporary)) continue;
      // The compiled reader validates each immutable blob against the v2
      // index. These derived runtime blocks are outside the author digest.
      if (std::regex_match(relative,compiledBlob)) continue;
      actual.insert(std::move(relative));
  }
  Require(actual == allowed, "unreferenced/source files in Mod directory");
  return p;
}
inline Package Load(const std::filesystem::path& directory,const Package* verified=nullptr) {
  return LoadImpl(directory,verified,nullptr,nullptr);
}
inline Package LoadMemory(const std::filesystem::path& directory,const Bytes& ini,
                          const std::map<std::string,InputBytes>& resources) {
  return LoadImpl(directory,nullptr,&ini,&resources);
}
}  // namespace EiemDirectory

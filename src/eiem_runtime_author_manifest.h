#pragma once
#include "eiem_author_bone_animation.h"
#include "eiem_mesh_target_directory.h"
#include "eiem_runtime_author_directory.h"
#include <cerrno>
#include <cstdlib>

// Startup manifest view. It validates relationships and paths but deliberately
// does not stat, hash, or read the resource payloads.
namespace EiemRuntimeAuthorManifest {
using namespace EiemDirectory;
namespace D = EiemRuntimeAuthorDirectory;
struct TextureSettings {
  bool linear = false;
  bool hasLinear = false;
  unsigned filter = 1, wrap = 0, aniso = 1;
  double mipBias = 0.0;
};
struct Resource {
  std::string id;
  unsigned kind = 0;
  std::string type;
  std::string path;
  std::string dds;
  std::string author;
  std::string skeleton;
  EiemAuthorBoneAnimation::RetargetPaths retargets;
  Identity source;
  std::string sourcePrefab;
  TextureSettings textureSettings;
  std::map<std::string, std::string> textureBindings;
  std::vector<std::string> targetRules;
  std::map<Identity,std::pair<std::string,unsigned>> targetBindings;
  std::string mountBone;
};
struct Part {
  std::string mesh;
  std::string material;
  unsigned materialSlot = 0;
  bool afterimage = true;
  bool additive = false;
  std::string gameSkeleton;
  std::map<std::string,std::string> sourceShapes;
  MaterialScope materialScope = MaterialScope::Legacy;
  std::map<Identity, std::set<Identity>> materialBindings;
};
struct Manifest {
  std::filesystem::path root;
  std::string id;
  std::map<std::string, Resource> resources;
  std::map<std::string, Part> parts;
  std::vector<EiemMeshTargetDirectory::Target> targets;
  std::vector<Section> sections;
  bool inlineControls = true;
  EiemCustomGui::Declaration customGui;
  bool standalone=false, functional=false;
  std::vector<std::string> requiresMods;
};

inline void ResourcePath(const std::string& value) {
  D::Relative(value);
}

inline unsigned TextureInteger(const std::map<std::string, std::string>& values,
                               const char* name, unsigned fallback, unsigned maximum) {
  auto found = values.find(name);
  if (found == values.end()) return fallback;
  const auto& text = found->second;
  Require(!text.empty() && text.find_first_not_of("0123456789") == text.npos,
          std::string("invalid Texture setting: ") + name);
  auto parsed = std::stoul(text);
  Require(parsed <= maximum, std::string("Texture setting out of range: ") + name);
  return unsigned(parsed);
}

inline double TextureNumber(const std::map<std::string, std::string>& values,
                            const char* name, double fallback) {
  auto found = values.find(name);
  if (found == values.end()) return fallback;
  const auto& text = found->second;
  errno = 0;
  char* end = nullptr;
  auto parsed = std::strtod(text.c_str(), &end);
  Require(end == text.c_str() + text.size() && end != text.c_str() &&
              errno != ERANGE && std::isfinite(parsed),
          std::string("invalid Texture setting: ") + name);
  return parsed;
}

inline unsigned PartMaterialSlot(const std::map<std::string, std::string>& values) {
  auto found = values.find("material_slot");
  if (found == values.end()) return 0;
  const auto& text = found->second;
  Require(!text.empty() && text.find_first_not_of("0123456789") == text.npos,
          "invalid Part material_slot");
  auto parsed = std::stoull(text);
  Require(parsed <= UINT_MAX, "Part material_slot is out of range");
  return unsigned(parsed);
}

inline auto ReadMaterialBindings(const Section& section, const std::string& prefix) {
  std::map<unsigned, Settings> bindings;
  for (const auto& [key, value] : section.values) {
    if (!Begins(key, prefix.c_str())) continue;
    const auto dot = key.find('.', prefix.size());
    const auto index = key.substr(prefix.size(), dot - prefix.size());
    Require(dot != key.npos && !index.empty() && index.find_first_not_of("0123456789") == index.npos,
            "invalid Part material binding index: " + section.id);
    const auto ordinal = PartMaterialSlot({{"material_slot", index}});
    Require(index == std::to_string(ordinal), "noncanonical Part material binding index: " + section.id);
    bindings[ordinal].emplace(key.substr(dot + 1), value);
  }
  decltype(Part::materialBindings) result;
  unsigned expected = 0;
  for (const auto& [index, fields] : bindings) {
    Require(index == expected++ && fields.size() == 4 &&
            fields.count("mesh.path") && fields.count("mesh.asset") &&
            fields.count("material.path") && fields.count("material.asset"),
            "invalid Part material binding: " + section.id);
    auto mesh = Source(fields, "mesh.");
    auto material = Source(fields, "material.");
    Require(!mesh.asset.empty() && !material.asset.empty() &&
            result[mesh].insert(std::move(material)).second,
            "empty or duplicate Part material binding: " + section.id);
  }
  return result;
}

inline MaterialScope ReadMaterialScope(const std::string& scope, const std::string& id) {
  if (scope == "visible") return MaterialScope::Visible;
  if (scope == "shadows") return MaterialScope::Shadows;
  if (scope == "all") return MaterialScope::All;
  throw std::runtime_error("invalid material scope: " + id + " (" + scope + ")");
}

struct SourceSlots {
  MaterialScope scope;
  decltype(Part::materialBindings) bindings;
};

inline void ReadPartMaterialScope(const Section& section, Part& part,
                                  const std::map<std::string, SourceSlots>& sourceSlots,
                                  bool /*visibleByDefault*/) {
  part.materialBindings = ReadMaterialBindings(section, "material_binding.");
  const auto scope = section.values.find("material_scope");
  if (scope == section.values.end()) {
    Require(part.materialBindings.empty(), "Part material bindings require material_scope: " + section.id);
    return;
  }
  Require(!part.material.empty(), "Part material_scope requires material: " + section.id);
  if (Begins(scope->second, "SourceSlots")) {
    const auto slots = sourceSlots.find(scope->second);
    Require(slots != sourceSlots.end(), "Part SourceSlots reference is unresolved: " + section.id + "/" + scope->second);
    Require(part.materialBindings.empty(), "Part cannot mix SourceSlots and inline material bindings: " + section.id);
    part.materialScope = slots->second.scope;
    part.materialBindings = slots->second.bindings;
  } else {
    part.materialScope = scope->second=="legacy"?MaterialScope::Legacy:ReadMaterialScope(scope->second, section.id);
    Require((part.materialScope==MaterialScope::Visible||part.materialScope==MaterialScope::Shadows)||
            part.materialBindings.empty(),"Part material scope cannot restrict Material bindings: "+section.id);
  }
}

inline EiemAuthorBoneAnimation::RetargetPaths ReadRetargets(const Section& section) {
  const std::string prefix = "retarget.";
  struct Mapping { std::string source, target; };
  std::map<std::string, Mapping> mappings;
  for (const auto& [key, value] : section.values) {
    if (!Begins(key, prefix.c_str())) continue;
    const auto dot = key.find_last_of('.');
    const auto field = key.substr(dot + 1);
    Require(dot > prefix.size() && (field == "source" || field == "target"),
            "invalid retarget key: " + section.id + "." + key);
    const auto id = key.substr(prefix.size(), dot - prefix.size());
    Require(Identifier(id) && EiemAuthorBoneAnimation::ValidPath(value),
            "invalid retarget id or bone path: " + section.id + "." + key);
    auto& mapping = mappings[id];
    (field == "source" ? mapping.source : mapping.target) = value;
  }
  EiemAuthorBoneAnimation::RetargetPaths result;
  for (const auto& [id, mapping] : mappings) {
    Require(!mapping.source.empty() && !mapping.target.empty() && mapping.source != mapping.target,
            "retarget requires distinct source and target paths: " + section.id + ".retarget." + id);
    Require(result.emplace(mapping.target, mapping.source).second,
            "duplicate retarget target: " + mapping.target);
  }
  return result;
}

inline Manifest Read(const std::filesystem::path& root,
                     const std::vector<Section>& sections) {
  Manifest result;
  result.root = std::filesystem::canonical(root);
  result.sections = sections;
  std::map<std::string, const Section*> index;
  for (const auto& section : sections)
    Require(index.emplace(section.id, &section).second, "duplicate author manifest section");

  auto mod = index.find("Mod");
  Require(mod != index.end(), "format 3 Mod section absent");
  Keys(*mod->second, {"format", "id"}, {"controls", "key_switch_enabled", "type", "gui_script", "gui_key", "gui_enabled", "script_version", "assembly_version", "requires"});
  const unsigned scriptVersion = EiemControlProgram::ReadScriptVersion(mod->second->values);
  if (auto reqIt = mod->second->values.find("requires"); reqIt != mod->second->values.end() && !reqIt->second.empty()) {
    std::set<std::string> seenReq;
    for (const auto& token : Split(reqIt->second)) {
      Require(Identifier(token), "invalid Mod requires id: " + token);
      if (seenReq.insert(token).second) result.requiresMods.push_back(token);
    }
  }
  const auto assemblyField=mod->second->values.find("assembly_version");
  const bool compactAssembly=assemblyField!=mod->second->values.end()&&assemblyField->second=="1";
  Require(assemblyField==mod->second->values.end()||assemblyField->second=="0"||assemblyField->second=="1",
          "unsupported Format 3 assembly version");
  for(const auto* legacy:{"lua_script","lua_enabled","lua_scope","lua_priority"})
    Require(!mod->second->values.count(legacy),"Lua logic has been replaced by INI controls: "+std::string(legacy));
  Require(mod->second->values.at("format") == "3", "runtime accepts format 3 Mods only");
  Require(Identifier(mod->second->values.at("id")), "invalid format 3 Mod id");
  result.id = mod->second->values.at("id");
  result.customGui = EiemCustomGui::Declaration::Read(mod->second->values);
  const auto modType=mod->second->values.find("type");
  Require(modType==mod->second->values.end()||modType->second.empty()||
          modType->second=="effect"||modType->second=="logic","invalid format 3 Mod type");
  result.standalone=modType!=mod->second->values.end()&&(modType->second=="effect"||modType->second=="logic");
  result.functional=modType!=mod->second->values.end()&&modType->second=="logic";

  std::map<std::string, SourceSlots> sourceSlots;
  for (const auto& section : sections) {
    if (!Begins(section.id, "SourceSlots")) continue;
    Require(!result.standalone, "SourceSlots requires a model replacement Mod: " + section.id);
    Require(section.id.size() > sizeof("SourceSlots") - 1 && Identifier(section.id) && section.values.count("scope"),
            "SourceSlots requires an id and scope: " + section.id);
    for (const auto& field : section.values)
      Require(field.first == "scope" || Begins(field.first, "binding."),
              "unknown SourceSlots field: " + section.id + "/" + field.first);
    const auto scope = ReadMaterialScope(section.values.at("scope"), section.id);
    auto bindings = ReadMaterialBindings(section, "binding.");
    Require(scope != MaterialScope::All && !bindings.empty(),
            "SourceSlots requires visible or shadows scope and at least one binding: " + section.id);
    sourceSlots.emplace(section.id, SourceSlots{scope, std::move(bindings)});
  }
  std::string controlsPath;
  std::map<std::string,std::vector<std::pair<std::string,unsigned>>> derivedPhysicsSources;
  for (const auto& section : sections) {
    const auto& values = section.values;
    Require(!Begins(section.id,"LuaScript")&&!Begins(section.id,"LuaKey"),
            "Lua logic has been replaced by INI controls: "+section.id);
    Require(result.functional||!EiemControlRenderRules::IsSection(section.id),
            "global render rules require a functional Mod: "+section.id);
    Resource resource;
    resource.id = section.id;
    bool isResource = false;
    if (Begins(section.id, "Mesh")) {
      Keys(section, {"path"}, {"skeleton"});
      resource.kind = 1;
      resource.path = values.at("path");
      if(values.count("skeleton"))resource.skeleton=values.at("skeleton");
      isResource = true;
    } else if (Begins(section.id, "Skeleton")) {
      Keys(section, {"type", "path"}, {"mount_bone"});
      if(auto mount=values.find("mount_bone");mount!=values.end()){
        Require(EiemAuthorBoneAnimation::ValidPath(mount->second),
                "invalid Skeleton mount_bone path: "+section.id);
        resource.mountBone=mount->second;
      }
      Require(section.id.size()>strlen("Skeleton")&&values.at("type")=="skeleton",
        "format 3 Skeleton declaration identity/type differs");
      resource.kind=8;resource.type="skeleton";resource.path=values.at("path");
      resource.skeleton=section.id.substr(strlen("Skeleton"));
      Require(Identifier(resource.skeleton),"invalid format 3 Skeleton id");
      resource.retargets=ReadRetargets(section);
      Require(resource.mountBone.empty()||resource.retargets.empty(),
              "mount_bone requires an independent Skeleton without retargets: "+section.id);
      isResource=true;
    } else if (Begins(section.id, "ShapeAnimation")) {
      Keys(section, {"path"});
      Require(section.id.size() > strlen("ShapeAnimation"), "empty ShapeAnimation id");
      resource.kind = 6;
      resource.type = "shape-animation";
      resource.path = values.at("path");
      isResource = true;
    } else if (Begins(section.id, "MaterialAnimation")) {
      Keys(section, {"path"});
      Require(section.id.size() > strlen("MaterialAnimation"), "empty MaterialAnimation id");
      resource.kind = 6;
      resource.type = "material-animation";
      resource.path = values.at("path");
      isResource = true;
    } else if (Begins(section.id, "Animation") || Begins(section.id, "MaterialTrack")) {
      continue;
    } else if ((Begins(section.id,"AttachEffect")||Begins(section.id,"ReplaceEffect"))&&values.count("effect")) {
      continue; // Effect usage is assembled by the controls/relationship reader.
    } else if (Begins(section.id, "EffectAttachment")) {
      if(!values.count("path"))continue;
      Keys(section, {"path"}, {"author"});
      Require(section.id.size() > strlen("EffectAttachment"), "empty EffectAttachment id");
      resource.kind = 6;
      resource.type = "effect-attachment";
      resource.path = values.at("path");
      if(values.count("author"))resource.author=values.at("author");
      isResource = true;
    } else if (Begins(section.id, "Material")) {
      Keys(section, result.functional ? std::initializer_list<const char*>{} : std::initializer_list<const char*>{"path"},
           {"path", "source.path", "source.asset", "source.prefab"}, {"texture."});
      resource.kind = 2;
      if(values.count("path"))resource.path = values.at("path");
      Require(result.functional || !resource.path.empty(),
              "Material path is required: " + section.id);
      Require(values.count("source.path") == values.count("source.asset"),
              "Material source identity is incomplete: " + section.id);
      if(values.count("source.path"))resource.source = Source(values, "source.");
      if(values.count("source.prefab")){resource.sourcePrefab=values.at("source.prefab");
        Require(resource.sourcePrefab.rfind("assets/",0)==0&&resource.sourcePrefab.size()>7&&
          resource.sourcePrefab.compare(resource.sourcePrefab.size()-7,7,".prefab")==0,"Material source Prefab logical path differs");}
      for (const auto& row : values)
        if (Begins(row.first, "texture.")) {
          Require(row.first.size() > 8, "empty Material texture property");
          resource.textureBindings.emplace(row.first.substr(8), row.second);
        }
      isResource = true;
    } else if (Begins(section.id, "Texture")) {
      Keys(section, {});
      resource.kind = 3;
      if(values.count("path"))resource.path=values.at("path");
      if(values.count("dds"))resource.dds=values.at("dds");
      if (auto linear = values.find("linear"); linear != values.end()) {
        Require(linear->second == "true" || linear->second == "false" ||
                    linear->second == "1" || linear->second == "0",
                "Texture linear setting is invalid");
        resource.textureSettings.linear = linear->second == "true" || linear->second == "1";
        resource.textureSettings.hasLinear = true;
      }
      resource.textureSettings.filter = TextureInteger(values, "filter", 1, 2);
      resource.textureSettings.wrap = TextureInteger(values, "wrap", 0, 3);
      resource.textureSettings.aniso = TextureInteger(values, "aniso", 1, 16);
      resource.textureSettings.mipBias = TextureNumber(values, "mip_bias", 0.0);
      if (values.count("source.path") || values.count("source.asset")) {
        Require(values.count("source.path") && values.count("source.asset"), "Texture source identity is incomplete");
        resource.source = Source(values, "source.");
      }
      Require(!resource.path.empty() || (!resource.source.path.empty() && !resource.source.asset.empty()) ||
              (result.functional && !resource.dds.empty()),
              "DDS Texture requires a logical source template");
      Require(!resource.dds.empty()||resource.path.empty(),"Texture scaffold without DDS is not a game logical reference");
      if(resource.dds.empty())for(const auto* setting:{"linear","filter","wrap","aniso","mip_bias"})
        Require(!values.count(setting),"game Texture sampling is owned by the game");
      isResource = true;
    } else if (Begins(section.id, "Resource")) {
      Keys(section, {"type", "path"}, {"targets", "skeleton"});
      const auto& type = values.at("type");
      Require(type == "physics" || type == "effect" || type == "controls" || type == "effect-author" || type == "animation-samples" || type == "animation-clip" || type == "cloth-layers" || (scriptVersion >= 3 && (type == "audio" || type == "actor-prefab")),
              "unknown format 3 resource type");
      resource.kind = type == "physics" ? 4 : type == "effect" ? 5 : type == "effect-author" ? 7 : type == "animation-samples" ? 9 : type == "animation-clip" ? 10 : type == "audio" ? 11 : type == "actor-prefab" ? 12 : type == "cloth-layers" ? 13 : 6;
      resource.type = type;
      resource.path = values.at("path");
      if (type == "controls") {
        Require(section.id == "ResourceControls" && controlsPath.empty(),
                "format 3 Controls resource must be declared once as ResourceControls");
        controlsPath = resource.path;
      }
      if (values.count("targets")) resource.targetRules = Split(values.at("targets"));
      if (auto skeleton=values.find("skeleton");skeleton!=values.end()){
        Require((type=="physics"||type=="cloth-layers")&&Identifier(skeleton->second),"Resource Skeleton id differs");
        resource.skeleton=skeleton->second;
      }
      std::set<std::string> bindings;
      for(const auto& field:values)if(Begins(field.first,"bind.")){
        auto end=field.first.find('.',5);
        Require(end!=field.first.npos&&end>5,"Physics binding field is incomplete");
        const auto suffix=field.first.substr(end+1);
        Require(suffix=="rule"||suffix=="lod"||suffix=="source.path"||suffix=="source.asset",
                "unknown Physics binding field: "+field.first);
        bindings.insert(field.first.substr(0,end+1));
      }
      std::set<std::string> boundRules;
      for(const auto& prefix:bindings){Require(type=="physics","target bindings require Physics");
        Require(values.count(prefix+"rule")&&values.count(prefix+"lod")&&
                values.count(prefix+"source.path")==values.count(prefix+"source.asset"),
                "Physics target binding is incomplete");
        const auto& rule=values.at(prefix+"rule");auto lod=Integer(values.at(prefix+"lod"));
        Require(lod<=UINT_MAX,"Physics target binding LOD differs");
        boundRules.insert(rule);
        const auto route=std::make_pair(rule,unsigned(lod));
        if(values.count(prefix+"source.path"))
          Require(resource.targetBindings.emplace(Source(values,prefix+"source."),route).second,"Physics source binding is duplicated");
        else derivedPhysicsSources[section.id].push_back(route);
      }
      if(!boundRules.empty()){
        if(values.count("targets"))
          Require(std::all_of(boundRules.begin(),boundRules.end(),[&](const auto& rule){
            return std::find(resource.targetRules.begin(),resource.targetRules.end(),rule)!=resource.targetRules.end();
          }),"Physics target binding rule differs");
        else resource.targetRules.assign(boundRules.begin(),boundRules.end());
      }
      isResource = true;
    } else if (Begins(section.id, "Part")) {
      Keys(section, {}, {"visible", "mesh", "material", "material_slot", "material_scope", "afterimage", "additive", "game_skeleton"}, {"shape.", "source_shape.", "material_binding."});
      auto material = values.find("material");
      auto afterimage = values.find("afterimage");
      bool participates = true;
      if (afterimage != values.end()) {
        const auto& flag = afterimage->second;
        Require(flag == "true" || flag == "false" || flag == "1" || flag == "0",
                "invalid Part afterimage setting: " + section.id);
        participates = flag == "true" || flag == "1";
      }
      auto& part=result.parts.emplace(section.id, Part{values.count("mesh") ? values.at("mesh") : std::string{},
          material == values.end() ? std::string{} : material->second,
          PartMaterialSlot(values), participates,
          values.count("additive") && KeySwitchEnabled(values.at("additive")),
          values.count("game_skeleton") ? values.at("game_skeleton") : std::string{}, {}}).first->second;
      ReadPartMaterialScope(section, part, sourceSlots, compactAssembly);
      if(values.count("game_skeleton"))
        Require(Identifier(values.at("game_skeleton")), "invalid Part game_skeleton: " + section.id);
      if(!values.count("mesh")){
        Require(part.additive&&!part.gameSkeleton.empty()&&
                (!values.count("visible")||values.at("visible")=="1"),
                "animation-only Part requires an additive game Skeleton and visible=1: "+section.id);
        for(const auto& field:values)Require(field.first=="visible"||field.first=="additive"||
          field.first=="game_skeleton"||Begins(field.first,"source_shape."),"invalid animation-only Part field: "+field.first);
      }else Require(!part.mesh.empty(),"empty Part Mesh reference: "+section.id);
      for(const auto& [key,variable]:values)if(Begins(key,"source_shape.")){
        Require(part.additive&&key.size()>13&&EiemVariableName(variable),"invalid source shape route: "+section.id);
        part.sourceShapes.emplace(key.substr(13),variable);
      }
    }
    if (!isResource) continue;
    if(!resource.path.empty())ResourcePath(resource.path);
    if (resource.kind == 3 && !resource.dds.empty()) ResourcePath(resource.dds);
    Require(result.resources.emplace(resource.id, std::move(resource)).second,
            "duplicate format 3 resource id");
  }

  result.inlineControls=controlsPath.empty();
  auto controlMode=mod->second->values.find("controls");
  if(controlMode!=mod->second->values.end()){
    Require(controlMode->second=="ini"||controlMode->second=="resource","unknown format 3 controls mode");
    result.inlineControls=controlMode->second=="ini";
  }
  if(!result.inlineControls){
    Require(!mod->second->values.count("script_version"),"[Mod] script_version requires inline controls");
    Require(!controlsPath.empty(), "format 3 controls=resource requires ResourceControls");
    for(const auto& section:sections)
      Require(!EiemControlRenderRules::IsRuleSection(section.id),"Rules require controls=ini: "+section.id);
  }
  std::map<std::string, Resource> textureFiles;
  for (const auto& row : result.resources) {
    const auto& resource = row.second;
    if (resource.kind != 3) continue;
    if(resource.path.empty())continue;
    auto inserted = textureFiles.emplace(resource.path, resource);
    if (!inserted.second) {
      const auto& prior = inserted.first->second;
      const auto& a = prior.textureSettings;
      const auto& b = resource.textureSettings;
      Require(prior.dds == resource.dds && a.hasLinear == b.hasLinear && a.linear == b.linear && a.filter == b.filter &&
                  a.wrap == b.wrap && a.aniso == b.aniso && a.mipBias == b.mipBias,
              "shared Texture resource path has conflicting DDS or sampling semantics: " + resource.path);
    }
  }

  std::set<std::string> skeletonIds;
  for(const auto& row:result.resources)if(row.second.type=="skeleton")
    Require(skeletonIds.insert(row.second.skeleton).second,"duplicate format 3 Skeleton id");
  for(const auto& row:result.resources)if(row.second.kind==1&&!row.second.skeleton.empty())
    Require(skeletonIds.count(row.second.skeleton),"Mesh Skeleton is unresolved: "+row.first);
  for (const auto& row : result.resources) {
    const auto& resource = row.second;
    if(resource.type=="effect-attachment"&&!resource.author.empty()){
      auto author=result.resources.find(resource.author);
      Require(author!=result.resources.end()&&author->second.type=="effect-author",
        "format 3 Effect author resource is unresolved: "+resource.author);
    }
    if (resource.type == "shape-animation" || resource.type == "material-animation" ||
        resource.type == "effect-attachment")
      Require(resource.path == controlsPath,
              "format 3 control declaration does not reference ResourceControls: " + row.first);
  }

  for(const auto& resource:result.resources)if(resource.second.kind==2)
    for(const auto& binding:resource.second.textureBindings){auto texture=result.resources.find(binding.second);
      Require(texture!=result.resources.end()&&texture->second.kind==3,"Material Texture resource is unresolved: "+resource.first+"/"+binding.first);}
  for (const auto& row : result.parts) {
    if(row.second.mesh.empty()){
      Require(result.inlineControls&&skeletonIds.count(row.second.gameSkeleton),"animation-only Part game Skeleton is unresolved: "+row.first);
      continue;
    }
    auto mesh = result.resources.find(row.second.mesh);
    Require(mesh != result.resources.end() && mesh->second.kind == 1,
            "Part Mesh resource is unresolved: " + row.first);
    if(!mesh->second.skeleton.empty()&&!result.resources.at("Skeleton"+mesh->second.skeleton).mountBone.empty())
      Require(row.second.additive,"mount_bone requires an additive Part: "+row.first);
    if(!row.second.gameSkeleton.empty())
      Require(row.second.additive && skeletonIds.count(row.second.gameSkeleton) &&
              row.second.gameSkeleton != mesh->second.skeleton,
              "Part game_skeleton requires an additive Part and a distinct Skeleton: " + row.first);
    if (!row.second.material.empty()) {
      auto material = result.resources.find(row.second.material);
      Require(material != result.resources.end() && material->second.kind == 2,
              "Part Material resource is unresolved: " + row.first);
      for (const auto& binding : material->second.textureBindings) {
        auto texture = result.resources.find(binding.second);
        Require(texture != result.resources.end() && texture->second.kind == 3,
                "Material Texture resource is unresolved: " + row.first);
      }
    }
  }

  auto meshSections=sections;meshSections.erase(std::remove_if(meshSections.begin(),meshSections.end(),[](const auto& section){
    return (Begins(section.id,"AttachEffect")||Begins(section.id,"ReplaceEffect"))&&section.values.count("effect");}),meshSections.end());
  result.targets = EiemMeshTargetDirectory::Read(result.root, meshSections);
  std::map<std::pair<std::string,unsigned>,Identity> targetSources;
  for(const auto& target:result.targets)targetSources.emplace(std::make_pair(target.rule,target.lod),target.source);
  for(const auto& [id,routes]:derivedPhysicsSources){
    auto& bindings=result.resources.at(id).targetBindings;
    for(const auto& route:routes){
      const auto source=targetSources.find(route);
      Require(source!=targetSources.end(),"Physics target binding rule/LOD is unresolved: "+id);
      Require(bindings.emplace(source->second,route).second,"Physics source binding is duplicated: "+id);
    }
  }
  for(const auto& [id,resource]:result.resources)
    for(const auto& binding:resource.targetBindings)
      Require(targetSources.count(binding.second),"Physics target binding rule/LOD is unresolved: "+id);
  if(modType!=mod->second->values.end()&&modType->second=="logic"){
    std::set<std::string> prefabParts;
    bool hasActorPrefabs=false;
    for(const auto& section:sections)if(Begins(section.id,"ActorPrefab")){
      hasActorPrefabs=true;
      if(auto partsIt=section.values.find("parts");partsIt!=section.values.end()){
        for(const auto& pid:Split(partsIt->second))prefabParts.insert(pid);
      }
    }
    const bool partsOwnedByActorPrefabs = scriptVersion >= 3 && hasActorPrefabs &&
      std::all_of(result.parts.begin(), result.parts.end(), [&](const auto& row){ return prefabParts.count(row.first) != 0; });
    const bool onlyLogicResources = scriptVersion >= 3 && std::all_of(
      result.resources.begin(), result.resources.end(), [&](const auto& row) {
        if (row.second.type == "audio" || row.second.type == "animation-samples" ||
            row.second.type == "actor-prefab" || row.second.type == "skeleton") return true;
        if (hasActorPrefabs && (row.second.kind == 1 || row.second.kind == 2 || row.second.kind == 3)) return true;
        return false;
      });
    Require(result.inlineControls&&(result.parts.empty()||partsOwnedByActorPrefabs)&&result.targets.empty()&&
            (result.resources.empty()||onlyLogicResources)&&sourceSlots.empty(),
      "logic Mod requires inline controls and cannot declare replacement resources");
  }
  std::set<std::string> rules;
  for (const auto& target : result.targets) rules.insert(target.rule);
  for (const auto& row : result.resources)
    for (const auto& rule : row.second.targetRules)
      Require(rules.count(rule), "Resource target rule is unresolved: " + rule);
  for (const auto& target : result.targets)
    for (const auto& part : target.partIds)
      Require(result.parts.count(part), "Replace target Part is unresolved: " + target.rule);
  for(const auto& [id,resource]:result.resources)if(resource.type=="cloth-layers"&&!resource.skeleton.empty()){
    Require(skeletonIds.count(resource.skeleton),"ClothLayers Skeleton is unresolved: "+id);
  }
  for(const auto& [id,resource]:result.resources)if(resource.type=="physics"&&!resource.skeleton.empty()){
    Require(skeletonIds.count(resource.skeleton)&&!resource.targetRules.empty(),
            "animation Physics requires a declared Skeleton and target rules: "+id);
    for(const auto& rule:resource.targetRules)
      Require(std::any_of(result.targets.begin(),result.targets.end(),[&](const auto& target){
        return target.rule==rule&&std::any_of(target.partIds.begin(),target.partIds.end(),[&](const auto& partId){
          const auto& part=result.parts.at(partId);
          return part.additive&&!part.gameSkeleton.empty()&&!part.mesh.empty()&&
                 result.resources.at(part.mesh).skeleton==resource.skeleton;
        });
      }),"animation Physics target has no Part using its companion Skeleton: "+rule);
  }
  for (const auto& row : result.parts)
    Require((row.second.mesh.empty()||result.resources.count(row.second.mesh)) &&
                (row.second.material.empty() || result.resources.count(row.second.material)),
            "unreferenced Part has missing resources: " + row.first);
  return result;
}
inline Manifest Read(const std::filesystem::path& root) {
  const auto canonicalRoot = std::filesystem::canonical(root);
  const auto sections = ParseIni(EiemDirectory::Read(canonicalRoot / "mod.ini"));
  return Read(canonicalRoot, sections);
}
} // namespace EiemRuntimeAuthorManifest

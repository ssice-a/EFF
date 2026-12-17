#include "../../src/eiem_runtime_author_manifest.h"
#include <fstream>
#include <iostream>

using namespace EiemDirectory;
using namespace EiemRuntimeAuthorManifest;

int main() {
  const auto root = std::filesystem::temp_directory_path() /
      ("eff-format3-manifest-" + std::to_string(GetTickCount64()));
  try {
    std::filesystem::create_directories(root);
    const std::string ini =
        "[Mod]\nformat=3\nid=FormatThree\nname=Human readable name\nmanager.note=ignored metadata\n\n"
        "[Constants]\n$outfit=0\n\n"
        "[MeshBody]\npath=author/characters/body.mesh\nfuture.mesh_option=ignored\n\n"
        "[ShapeAnimationWalk]\npath=author/controls.effres\n\n"
        "[MaterialAnimationGlow]\npath=author/controls.effres\n\n"
        "[EffectAttachmentSpark]\npath=author/controls.effres\nauthor=ResourceEffectAuthor_Spark\n\n"
        "[MaterialBody]\npath=author/materials/body.mat\nsource.path=packages/com.hg.render-pipelines/runtime/renderpipelineresources/material/defaultmaterial.mat\nsource.asset=Body\ntexture._BaseMap=TextureBody\n\n"
        "[TextureBody]\npath=author/textures/body.texmeta\ndds=editable/custom/body.dds\n"
        "source.path=packages/com.hg.render-pipelines/runtime/renderpipelineresources/texture/defaulttexture.tex\nsource.asset=DefaultTexture\n"
        "linear=true\nfilter=2\nwrap=1\naniso=8\nmip_bias=-0.5\n\n"
        "[ResourceEffect_0123456789ABCDEF]\ntype=effect\npath=effects/spark.effres\ntargets=ReplaceBody\n\n"
        "[ResourceEffectAuthor_Spark]\ntype=effect-author\npath=effects/author/spark.effres\n\n"
        "[ResourceControls]\ntype=controls\npath=author/controls.effres\n\n"
        "[PartBody]\nmesh=MeshBody\nmaterial=MaterialBody\nvisible=1\n\n"
        "[ReplaceBody]\ntarget.path=packages/com.hg.game/runtime/characters/body.asset\ntarget.asset=Body\nparts=PartBody\nmanager.target_note=ignored\n";
    { std::ofstream output(root / "mod.ini", std::ios::binary); output << ini; }

    auto manifest = EiemRuntimeAuthorManifest::Read(root);
    Require(manifest.id == "FormatThree" && manifest.resources.size() == 9 &&
                manifest.parts.size() == 1 && manifest.targets.size() == 1,
            "format 3 relationships differ");
    {
      const auto invalid=ini+"\n[LuaScriptColor]\npath=logic.lua\n";
      bool rejected=false;
      try{(void)EiemRuntimeAuthorManifest::Read(root,ParseIni(Bytes(invalid.begin(),invalid.end())));}
      catch(const std::exception& error){rejected=std::string(error.what()).find("replaced by INI")!=std::string::npos;}
      Require(rejected,"retired Lua logic declaration accepted");
    }
    Require(manifest.targets.front().source.path ==
                "packages/com.hg.game/runtime/characters/body.asset",
            "Format 3 Mesh package target identity was not preserved");
    {
      auto routed=ini;auto pos=routed.find("target.asset=Body\n");
      routed.insert(pos+std::string("target.asset=Body\n").size(),
        "target.bundle=Bundles/Windows/main/weapon.ab\nlod.1.path=assets/weapon.fbx\nlod.1.asset=LOD1\nlod.1.bundle=Bundles/Windows/main/weapon-lod.ab\n");
      {std::ofstream output(root/"mod.ini",std::ios::binary);output<<routed;}
      auto targets=EiemRuntimeAuthorManifest::Read(root).targets;
      Require(targets.size()==2,"dependency-only Mesh route lost an LOD target");
      Require(targets[0].bundle=="main/weapon.ab"&&targets[1].bundle=="main/weapon-lod.ab",
        "dependency-only Mesh route changed its logical Bundle identity");
      {std::ofstream output(root/"mod.ini",std::ios::binary);output<<ini;}
    }
    Require(manifest.resources.at("TextureBody").dds == "editable/custom/body.dds",
            "user-selected DDS path was not preserved");
    Require(manifest.resources.at("MaterialBody").source.path ==
                "packages/com.hg.render-pipelines/runtime/renderpipelineresources/material/defaultmaterial.mat" &&
                manifest.resources.at("TextureBody").source.path ==
                "packages/com.hg.render-pipelines/runtime/renderpipelineresources/texture/defaulttexture.tex",
            "Format 3 Material/Texture package source identities were not preserved");
    const auto& sampling = manifest.resources.at("TextureBody").textureSettings;
    Require(sampling.linear && sampling.filter == 2 && sampling.wrap == 1 &&
                sampling.aniso == 8 && sampling.mipBias == -0.5,
            "Format 3 Texture semantic/sampling settings were not parsed");
    Require(manifest.resources.at("ShapeAnimationWalk").type == "shape-animation" &&
                manifest.resources.at("MaterialAnimationGlow").type == "material-animation" &&
                manifest.resources.at("EffectAttachmentSpark").type == "effect-attachment" &&
                manifest.resources.at("EffectAttachmentSpark").author == "ResourceEffectAuthor_Spark" &&
                manifest.resources.at("ResourceEffectAuthor_Spark").type == "effect-author" &&
                manifest.resources.at("ResourceEffect_0123456789ABCDEF").targetRules ==
                    std::vector<std::string>{"ReplaceBody"},
            "format 3 control/effect declarations were not parsed");
    Require(!std::filesystem::exists(root / "author/characters/body.mesh") &&
                !std::filesystem::exists(root / "author/materials/body.mat") &&
                !std::filesystem::exists(root / "editable/custom/body.dds"),
            "startup manifest validation opened or required resource payloads");

    const auto skeletonIni = ini.substr(0, ini.find("[MeshBody]")) +
        "[MeshBody]\npath=author/characters/body.mesh\nskeleton=Rig\n\n"
        "[SkeletonRig]\ntype=skeleton\npath=author/rig.effres\n"
        "retarget.front_01.source=Root/Native/Front\n"
        "retarget.front_01.target=Root/LongSkirt/Front\n\n" +
        ini.substr(ini.find("[ShapeAnimationWalk]"));
    { std::ofstream output(root / "mod.ini", std::ios::binary); output << skeletonIni; }
    const auto rig = EiemRuntimeAuthorManifest::Read(root).resources.at("SkeletonRig");
    Require(rig.retargets.size() == 1 && rig.retargets.at("Root/LongSkirt/Front") == "Root/Native/Front",
            "standalone Skeleton retarget paths were not preserved");
    auto skeletonSections = EiemDirectory::ParseIni(EiemDirectory::Read(root / "mod.ini"));
    const auto section = std::find_if(skeletonSections.begin(), skeletonSections.end(),
        [](const auto& item) { return item.id == "SkeletonRig"; });
    Require(section != skeletonSections.end(), "test Skeleton section absent");
    for (const bool incomplete : {true, false}) {
      auto broken = *section;
      if (incomplete) broken.values.erase("retarget.front_01.source");
      else {
        broken.values.emplace("retarget.conflict.source", "Root/Native/Other");
        broken.values.emplace("retarget.conflict.target", "Root/LongSkirt/Front");
      }
      bool rejected = false;
      try { (void)ReadRetargets(broken); } catch (const std::exception&) { rejected = true; }
      Require(rejected, "missing or duplicate retarget pair was accepted");
    }

    auto mountIni = skeletonIni;
    mountIni.replace(mountIni.find("retarget.front_01.source="),
                     mountIni.find("[ShapeAnimationWalk]")-mountIni.find("retarget.front_01.source="),
                     "mount_bone=Bip001/Spine\n\n");
    mountIni.insert(mountIni.find("[PartBody]")+strlen("[PartBody]"),"\nadditive=true");
    { std::ofstream output(root / "mod.ini", std::ios::binary); output << mountIni; }
    Require(EiemRuntimeAuthorManifest::Read(root).resources.at("SkeletonRig").mountBone=="Bip001/Spine",
            "independent Skeleton mount path was not preserved");
    for(const auto& invalidPath:{"../Spine","Bip001//Spine","/Spine","Bip001/Spine/"}){
      auto invalid=mountIni;
      invalid.replace(invalid.find("Bip001/Spine"),strlen("Bip001/Spine"),invalidPath);
      { std::ofstream output(root / "mod.ini",std::ios::binary);output<<invalid; }
      bool rejected=false;
      try{(void)EiemRuntimeAuthorManifest::Read(root);}catch(const std::exception&){rejected=true;}
      Require(rejected,"invalid mount_bone path was accepted");
    }

    auto inheritedMaterial = ini;
    const auto oldPart = std::string("[PartBody]\nmesh=MeshBody\nmaterial=MaterialBody\nvisible=1\n");
    const auto partAt = inheritedMaterial.find(oldPart);
    Require(partAt != inheritedMaterial.npos, "smoke Part fixture is absent");
    inheritedMaterial.replace(partAt, oldPart.size(),
        "[PartBody]\nmesh=MeshBody\nmaterial_slot=2\nvisible=1\n");
    { std::ofstream output(root / "mod.ini", std::ios::binary | std::ios::trunc);
      output << inheritedMaterial; }
    auto inheritedManifest = EiemRuntimeAuthorManifest::Read(root);
    Require(inheritedManifest.parts.at("PartBody").material.empty(),
            "Format 3 Part without material did not request source material inheritance");
    Require(inheritedManifest.parts.at("PartBody").materialSlot == 2 &&
                inheritedManifest.targets.front().resources.size() == 1,
            "Format 3 inherited material slot or target resource set differs");

    const auto parse = [&](const std::string& source) {
      return EiemRuntimeAuthorManifest::Read(root, ParseIni(Bytes(source.begin(), source.end())));
    };
    const std::string bindingFields =
        "0.mesh.path=packages/com.hg.game/runtime/characters/body.asset\n"
        "0.mesh.asset=Body\n"
        "0.material.path=assets/game/body.mat\n"
        "0.material.asset=Original\n"
        "1.mesh.path=assets/game/body.fbx\n"
        "1.mesh.asset=BodyLOD1\n"
        "1.material.path=assets/game/bodylod.mat\n"
        "1.material.asset=OriginalLOD1\n";
    const auto prefixed = [&](const std::string& prefix) {
      std::string fields, line;
      std::istringstream input(bindingFields);
      while(std::getline(input,line)) fields += prefix + line + "\n";
      return fields;
    };
    auto inlineSlots = ini;
    inlineSlots.insert(ini.find("[ReplaceBody]"), "material_scope=visible\n" + prefixed("material_binding.") + "\n");
    const auto legacySlots = parse(inlineSlots).parts.at("PartBody");
    auto sharedSlots = ini;
    sharedSlots.insert(ini.find("[ReplaceBody]"), "material_scope=SourceSlotsBody\n\n");
    const std::string secondPart =
        "\n[PartDetail]\nmesh=MeshBody\nvisible=1\nmaterial=MaterialBody\nmaterial_scope=SourceSlotsBody\n";
    const auto sharedSection = "\n[SourceSlotsBody]\nscope=visible\n" + prefixed("binding.");
    const auto compact = parse(sharedSlots + secondPart + sharedSection);
    for (const auto* id : {"PartBody", "PartDetail"}) {
      const auto& part = compact.parts.at(id);
      Require(part.materialScope == legacySlots.materialScope && part.materialBindings.size() == 2,
              "shared Material source scope or LOD count differs");
      for (const auto& [mesh, materials] : legacySlots.materialBindings) {
        const auto& loaded = part.materialBindings.at(mesh);
        Require(materials.size() == loaded.size() && loaded.count(*materials.begin()),
                "shared Material source identity differs");
      }
    }
    auto shadowSlots = sharedSection;
    shadowSlots.replace(shadowSlots.find("scope=visible"), strlen("scope=visible"), "scope=shadows");
    Require(parse(sharedSlots + shadowSlots).parts.at("PartBody").materialScope == MaterialScope::Shadows,
            "shared shadow scope differs");
    auto mixedSlots = sharedSlots;
    mixedSlots.insert(mixedSlots.find("[ReplaceBody]"), prefixed("material_binding."));
    for (const auto& invalid : {sharedSlots, mixedSlots + sharedSection,
                                sharedSlots + "\n[SourceSlotsBody]\nscope=all\n"}) {
      bool rejected = false;
      try { (void)parse(invalid); } catch (const std::exception&) { rejected = true; }
      Require(rejected, "invalid shared Material source scopes accepted");
    }

    bool traversalRejected = false;
    { std::ofstream output(root / "mod.ini", std::ios::binary | std::ios::trunc);
      output << ini.substr(0, ini.find("author/characters/body.mesh"))
             << "../outside.mesh\n" << ini.substr(ini.find("\n\n[MaterialBody]")); }
    try { (void)EiemRuntimeAuthorManifest::Read(root); } catch (const std::exception&) { traversalRejected = true; }
    Require(traversalRejected, "format 3 accepted a resource path outside the Mod root");

    { std::ofstream output(root / "mod.ini", std::ios::binary | std::ios::trunc);
      auto invalidTarget = ini;
      const auto oldTarget = std::string("target.path=packages/com.hg.game/runtime/characters/body.asset");
      const auto targetAt = invalidTarget.find(oldTarget);
      Require(targetAt != invalidTarget.npos, "smoke target path fixture is absent");
      invalidTarget.replace(targetAt, oldTarget.size(),
          "target.path=packages/../assets/body.asset");
      output << invalidTarget; }
    bool traversalTargetRejected = false;
    try { (void)EiemRuntimeAuthorManifest::Read(root); }
    catch (const std::exception&) { traversalTargetRejected = true; }
    Require(traversalTargetRejected, "format 3 accepted a traversing Mesh target path");

    { std::ofstream output(root / "mod.ini", std::ios::binary | std::ios::trunc);
      output << ini << "\n[TextureAlias]\npath=author/textures/body.texmeta\n"
                "dds=editable/other.dds\nlinear=true\n"; }
    bool textureAliasRejected = false;
    try { (void)EiemRuntimeAuthorManifest::Read(root); }
    catch (const std::exception&) { textureAliasRejected = true; }
    Require(textureAliasRejected, "format 3 accepted conflicting semantics for one Texture file");

    { std::ofstream output(root / "mod.ini", std::ios::binary | std::ios::trunc);
      output << "[Mod]\nformat=2\nid=Legacy\n\n[Constants]\n"; }
    bool legacyRejected = false;
    try { (void)EiemRuntimeAuthorManifest::Read(root); } catch (const std::exception&) { legacyRejected = true; }
    Require(legacyRejected, "runtime accepted a Mod Manager migration input");

    std::filesystem::remove_all(root);
    std::cout << "PASS Format 3 manifest validates relationships only; payloads remain unopened, traversal and legacy format are rejected\n";
    return 0;
  } catch (const std::exception& error) {
    std::error_code ignored;
    std::filesystem::remove_all(root, ignored);
    std::cerr << "FAIL: " << error.what() << '\n';
    return 1;
  }
}

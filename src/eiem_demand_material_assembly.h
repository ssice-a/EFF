#pragma once
#include "eiem_demand_native_assembly.h"
#include "eiem_native_preload_closure.h"
#include "eiem_input_span_view.h"

// Material inputs are selected from the original slots in the matched PFB.
namespace EiemDemandMaterialAssembly {
using namespace EiemNativeInput;
namespace N=EiemDemandNativeAssembly;
namespace P=EiemNativeSerializedSplice;

inline bool SameInput(const EiemNativeStandaloneInput::Input& left,const EiemNativeStandaloneInput::Input& right){
  return left.cab==right.cab&&left.bundle==right.bundle&&left.path==right.path&&
    left.asset==right.asset&&left.origin==right.origin&&left.dependencies==right.dependencies&&left.view&&right.view&&
    (left.view==right.view||EiemInputSpanView::SameBytes(*left.view,*right.view));
}
inline bool SameTexture(const EiemDemandAuthorResources::Texture& left,const EiemDemandAuthorResources::Texture& right){
  return left.cab==right.cab&&left.id==right.id&&
    ((!left.contentHash.empty()&&left.contentHash==right.contentHash)||
     (left.input&&right.input&&(left.input==right.input||EiemInputSpanView::SameBytes(*left.input,*right.input))));
}
struct Use {
  RendererMaterialKey key;
  std::string material;
  // Only ShadowsOnly uses may need a directional-shadow queue variant (<= 2500).
  // The original slot is the compatibility context, not a persisted identity.
  NativeReference legacyShadowSlot;
  bool scoped=false;
};
inline constexpr const char* scopedMaterialTag="EFFScopedMaterial";
inline constexpr int32_t geometryLastQueue=2500;
using N::MatchMaterial;
// Unity's directional shadow pass (4096x4096) only renders RenderQueue <= GeometryLast (2500),
// whereas Character/UI shadows (4096x1024) also draw Transparent queues (>= 3000).
// Keep the authored material (including _ALPHABLEND_ON IGN-dithered ShadowCaster and custom alpha
// textures), clamping only the ShadowsOnly variant's queue into <= 2500 so it enters directional shadows.
inline std::optional<int32_t> LegacyShadowQueue(int32_t editedQueue,int32_t sourceQueue,int32_t slotQueue) {
  constexpr int32_t alphaTest=2450;
  const auto effective=editedQueue<0?sourceQueue:editedQueue;
  if(effective<=geometryLastQueue)return {};
  return slotQueue>=0&&slotQueue<=geometryLastQueue?slotQueue:alphaTest;
}
inline std::vector<Use> CollectUses(const N::Author& author,const RendererTargetMatches& matches,
    EiemNativeEditTransaction::Member* transaction=nullptr,const MatchMaterial& matchMaterial={},
    const EiemMaterialSwitch::Consumers* switches=nullptr,bool allowLazyParts=false,
    std::set<RendererMaterialKey>* lazyPartsOut=nullptr,
    const std::function<bool(const std::string&,const Part&)>& isInitiallyVisible={}) {
  std::vector<Use> result;
  for(const auto& consumer:matches.consumers){
    const EiemMaterialSwitch::Assembly* switchGroup=nullptr;
    if(switches)if(auto found=switches->find(consumer.renderer);found!=switches->end())
      switchGroup=found->second.group;
    auto identity=matches.identities.find(CanonicalSerializedAssetReference(consumer.mesh));
    Require(identity!=matches.identities.end(),"native Material consumer Mesh target identity absent: "+consumer.mesh.first+"/"+std::to_string(consumer.mesh.second));
    auto ruleId=author.package.targetIndex.find(identity->second);
    Require(ruleId!=author.package.targetIndex.end(),"native Material consumer target has no author rule: "+identity->second.path+" / "+identity->second.asset);
    auto rule=author.package.rules.find(ruleId->second);
    Require(rule!=author.package.rules.end(),"native Material consumer author rule is absent: "+ruleId->second);
    const EiemMaterialSwitch::Assembly* targetSwitchPlan=nullptr;
    if(auto sp=author.materialSwitches.find(identity->second);sp!=author.materialSwitches.end())
      targetSwitchPlan=&sp->second;
    std::optional<bool> shadowsOnly;
    std::optional<std::vector<NativeReference>> slots;
    auto sourceSlot=[&](unsigned slot){
      if(!slots){
        const auto& layout=transaction->Layout();
        const auto& type=layout.types.at(layout.objects.at(consumer.renderer).type);
        auto renderer=transaction->Project(consumer.renderer,{"m_Materials"});
        slots=RendererMaterialSlots(type,renderer,layout,transaction->Cab());
      }
      return SourceRendererMaterial(*slots,slot);
    };
    for(const auto& part:rule->second.parts){auto partEntry=author.package.parts.find(part);
      if(switchGroup&&switchGroup->parts.count(part))continue;
      Require(partEntry!=author.package.parts.end(),"native Material consumer part is absent: "+part);
      const auto& declaration=partEntry->second;
      if(declaration.material.empty())continue;
      const auto scope=declaration.materialScope;
      if(transaction&&!shadowsOnly.has_value()){
        const auto& layout=transaction->Layout();
        const auto& type=layout.types.at(layout.objects.at(consumer.renderer).type);
        const auto renderer=transaction->Project(consumer.renderer,{"m_CastShadows"});
        const auto* mode=EiemAuthorMaterialEdits::Find(type,renderer,"m_CastShadows");
        constexpr unsigned unityShadowsOnly=3;
        shadowsOnly=mode&&Integer(*mode)==unityShadowsOnly;
      }
      if(scope==MaterialScope::Visible||scope==MaterialScope::Shadows){
        Require(transaction,"scoped Material selection requires the current Renderer");
        if(*shadowsOnly!=(scope==MaterialScope::Shadows))continue;
        const auto binding=declaration.materialBindings.find(identity->second);
        if(binding!=declaration.materialBindings.end()){
          const auto slot=sourceSlot(declaration.materialSlot);
          if(!slot.second||!matchMaterial||!matchMaterial(slot,binding->second))continue;
        }
      }
      // Defer ONLY initially-hidden conditional Parts (and hidden ShadowsOnly
      // MaterialSwitch parts) to on-demand async loading so hidden alternate outfits
      // consume 0 bytes of texture VRAM at spawn, while every initially-visible Part
      // is baked eagerly into the Prefab's m_Materials[0] before deserialize.
      const bool shadowSwitchLeak=shadowsOnly.value_or(false)&&targetSwitchPlan&&
        targetSwitchPlan->parts.count(part)&&(scope==MaterialScope::Legacy||scope==MaterialScope::All);
      if(allowLazyParts&&lazyPartsOut&&
         (shadowSwitchLeak||EiemMaterialSwitch::IsLazyMaterialPart(author.package,part,declaration))){
        if(!(isInitiallyVisible&&isInitiallyVisible(part,declaration))&&
           (!transaction||sourceSlot(declaration.materialSlot).second)){
          lazyPartsOut->emplace(consumer.renderer,part);
          continue;
        }
      }
      const bool needsShadowQueue=shadowsOnly.value_or(false)&&
        (scope==MaterialScope::Legacy||scope==MaterialScope::All);
      result.push_back({{consumer.renderer,part},declaration.material,
                        needsShadowQueue?sourceSlot(declaration.materialSlot):NativeReference{},
                        scope==MaterialScope::Visible||scope==MaterialScope::Shadows});
    }
  }return result;
}
struct Textures {
  std::map<std::string,NativeReference> references;
  std::map<std::string,std::shared_ptr<const EiemDemandAuthorResources::Texture>> inputs;
};
struct Shared {
  RendererMaterialReferences references;
  std::map<std::string,EiemNativeStandaloneInput::Input> inputs;
  Textures textures;
  MaterialPreloadIndex closures;
  size_t variants=0,cacheHits=0;
};
using PrepareInput=std::function<EiemNativeStandaloneInput::Input(const EiemDemandAuthorResources::Material&,const Use&)>;
inline Shared PrepareShared(const N::Author& author,const std::vector<Use>& uses,const PrepareInput& prepare={},
    const EiemDemandAuthorResources::TextureResolver& resolveTexture={}) {
  Shared result;std::map<std::tuple<std::string,NativeReference,bool>,NativeReference> built;
  for(const auto& use:uses){
    Require(use.key.first&&!use.key.second.empty()&&!result.references.count(use.key),"native Material Renderer/Part use is invalid or duplicated");
    auto variant=std::make_tuple(use.material,use.legacyShadowSlot,use.scoped);
    auto found=built.find(variant);
    if(found!=built.end()){
      result.references.emplace(use.key,found->second);
      continue;
    }
    Require(bool(prepare),"current game Material source builder is absent");
    auto material=author.GetMaterial(use.material,resolveTexture);auto input=prepare(*material,use);
    Require(input.asset.second&&!input.cab.empty()&&input.asset.first==input.cab&&input.view,
      "native author Material input is incomplete: "+use.material);
    auto previous=result.inputs.emplace(input.cab,input);
    Require(previous.second||SameInput(previous.first->second,input),
      "native author Material CAB collision");
    std::set<NativeReference> closure=input.dependencies;closure.insert(input.asset);auto expectedClosure=closure;
    auto prior=result.closures.emplace(input.asset,std::move(closure));
    Require(prior.second||prior.first->second==expectedClosure,
      "native author Material dependency closure differs");
    built.emplace(std::move(variant),input.asset);
    result.references.emplace(use.key,input.asset);

    // Only this Material can introduce authored Texture dependencies. The
    // native closure can also contain the donor Shader and game Textures.
    for(const auto& row:material->textureAssets){
      const auto& texture=row.second;
      const NativeReference dependency{texture->cab,texture->id};
      if(!texture->input||!input.dependencies.count(dependency))continue;
      auto inserted=result.textures.inputs.emplace(texture->cab,texture);
      Require(inserted.second||inserted.first->second==texture||SameTexture(*inserted.first->second,*texture),"native author Texture CAB collision");
      result.textures.references.emplace(texture->cab+":"+std::to_string(texture->id),dependency);
    }
  }
  result.variants=result.inputs.size();
  return result;
}
inline void Merge(Shared& destination,Shared source) {
  for(auto& row:source.references){auto prior=destination.references.emplace(row.first,row.second);Require(prior.second||prior.first->second==row.second,"native Material Renderer/Part use resolves to multiple assets");}
  for(auto& row:source.inputs){auto prior=destination.inputs.find(row.first);if(prior==destination.inputs.end())destination.inputs.emplace(row.first,row.second);
    else Require(SameInput(prior->second,row.second),"native Material CAB collision across dependency groups");}
  for(auto& row:source.textures.references){auto prior=destination.textures.references.emplace(row.first,row.second);Require(prior.second||prior.first->second==row.second,"native Texture id resolves to multiple CAB/PathID pairs");}
  for(auto& row:source.textures.inputs){auto prior=destination.textures.inputs.emplace(row.first,row.second);Require(prior.second||prior.first->second==row.second||SameTexture(*prior.first->second,*row.second),"native author Texture CAB collision across dependency groups");}
  for(auto& row:source.closures){auto prior=destination.closures.emplace(row.first,row.second);Require(prior.second||prior.first->second==row.second,"native Material closure differs across dependency groups");}
  destination.variants+=source.variants;destination.cacheHits+=source.cacheHits;
}
} // namespace EiemDemandMaterialAssembly

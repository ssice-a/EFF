#pragma once
#include "eiem_target_mod_precedence.h"
#include "eiem_demand_generation_routes.h"
#include "eiem_demand_target_lookup.h"
#include "eiem_demand_mesh_provenance.h"
// Creation-before observation, with an explicitly separate native-input
// acceptance build. The ordinary observation build never changes inputs.
namespace DemandLoadingProbe {
using namespace EiemNativeInput;
using RuntimeShapes::Ref;using RuntimeShapes::Call;
namespace Q=EiemDemandRequests;
namespace R=EiemNativeRandomAccess;
struct Api {void *lookup=nullptr,*subLookup=nullptr,*packClass=nullptr,*proxyInfo=nullptr,*assetPath=nullptr;size_t packSize=0,bundleOffset=0,assetOffset=0;} api;
struct Binding {size_t target=0;uint64_t bundle=0,asset=0;std::string cab;int64_t object=0;};
struct LogicalRoute {uint64_t bundle=0,asset=0;bool found=false,exact=false;};
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
struct NativeMeshAddress {uint64_t bundle;std::string cab;int64_t object;};
struct NativeMeshRoutes {
  using Addresses=std::vector<NativeMeshAddress>;
  std::mutex mutex;
  std::map<Identity,std::map<uint64_t,Addresses>> confirmed;
  std::map<Identity,LogicalRoute> logical;
  std::map<std::string,uint64_t> hints;
  std::map<std::string,uint64_t> cabHints;
  size_t routeCount=0;
  Addresses Read(const Identity& identity,uint64_t candidate){
    std::lock_guard<std::mutex> lock(mutex);
    auto row=confirmed.find(identity);if(row==confirmed.end())return {};
    auto route=row->second.find(candidate);
    return route==row->second.end()?Addresses{}:route->second;
  }
  void Remember(const Identity& identity,uint64_t candidate,const Addresses& addresses){
    if(addresses.empty())return;
    std::lock_guard<std::mutex> lock(mutex);
    if(routeCount<4096&&confirmed[identity].try_emplace(candidate,addresses).second)++routeCount;
  }
};
#endif
struct InstalledGeneration;
struct ProvenNativeMesh {Ref mesh;std::set<Identity> identities;};
struct Manifest {Ref object;uint64_t serial=0;std::vector<Binding> bindings;std::unordered_set<uint64_t> bundles;std::mutex candidateMutex;std::map<uint64_t,Q::Candidate> candidates;
  std::vector<size_t> unresolved;
  std::vector<Identity> unresolvedRestorations;
  std::mutex provenanceMutex;
  std::map<std::string,std::shared_ptr<const EiemDemandMeshProvenance::Prefab>> provenancePrefabs;
  std::set<std::string> provenanceMisses;
  std::map<std::pair<void*,std::string>,Ref> provenPrefabSources;
  std::map<void*,ProvenNativeMesh> provenMeshes;
  std::map<Identity,std::pair<uint64_t,uint64_t>> observedMeshBindings;
  std::set<uint64_t> observedMeshBundles;bool unresolvedObservedMeshes=false;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  std::shared_ptr<const InstalledGeneration> catalog;
  std::shared_ptr<NativeMeshRoutes> meshRoutes=std::make_shared<NativeMeshRoutes>();
  StartupDependencies::ManifestState nativeSource;
  std::map<Identity,uint64_t> restorationCandidates;
#endif
};
std::mutex mutex;
Q::Registry registry;
std::vector<EiemMeshTargetDirectory::Target> targets;
std::map<void*,std::shared_ptr<Manifest>> manifests;
std::map<uint64_t,std::weak_ptr<Manifest>> scopes;
using MeshIdentity=std::pair<std::string,int64_t>;
std::map<uint64_t,std::map<MeshIdentity,size_t>> meshes;
std::map<uint64_t,std::pair<uint64_t,std::set<MeshIdentity>>> tokenMeshes;
std::atomic<unsigned> inspectors{0};
struct Native {Ref weak;uint64_t token=0;std::chrono::steady_clock::time_point submittedAt{};std::shared_ptr<Manifest> generation;};
std::map<void*,Native> requests,bundles;
std::set<std::pair<uint64_t,std::pair<std::string,uint64_t>>> inspected;
std::set<uint64_t> vfsBound;
std::set<std::pair<uint64_t,bool>> dependencyLogged;
std::atomic<uint64_t> vfsEvents{0},matchedVfs{0};
std::atomic<bool> enabled{false};
std::atomic<uint64_t> readBytes{0},decodedBytes{0},inspectMicros{0},maxInspectMicros{0};
std::atomic<uint64_t> serial{0},fileEvents{0},unknownFiles{0},unrelatedFiles{0},candidateFiles{0},exactBindings{0},exactReferences{0},assetEvents{0},gaps{0};
std::atomic<uint64_t> candidateAssetEvents{0},candidateAssetCompletions{0};
std::atomic<uint64_t> timingEvents{0},timingDropped{0};
std::atomic<unsigned> gapLogs{0};
constexpr uint64_t timingEventLimit=1024;
void LogGap(const char* phase,const char* reason) noexcept {
  auto ordinal=++gapLogs;if(ordinal<=64)Log("[DEMAND-TIMING-GAP] ordinal=%u phase=%s reason=%s",ordinal,phase,reason);
}
double ElapsedMs(std::chrono::steady_clock::time_point begin) noexcept {
  return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
}
void LogTiming(uint64_t token,const char* phase,double elapsedMs,const char* detail) noexcept {
  if(!settings.Get().detailedDiagnostics)return;
  auto ordinal=++timingEvents;if(ordinal>timingEventLimit){++timingDropped;return;}
  Log("[DEMAND-TIMING] event=%llu token=%llu phase=%s elapsedMs=%.3f %s",ordinal,token,phase,elapsedMs,detail);
}
thread_local uint64_t helperToken=0;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
namespace A=EiemDemandMeshPreparation;
namespace N=EiemDemandNativeAssembly;
namespace M=EiemDemandMaterialAssembly;
bool CanSwitchMaterials();
using MaterialPrepare=std::function<M::Shared(const N::Author&,const std::vector<M::Use>&)>;
using PreparedPublisher=std::function<void(uint64_t,std::shared_ptr<const EiemInputSpanView::View>,bool)>;
struct PreparedInput {bool ready=false,blocked=false;std::exception_ptr failure;std::shared_ptr<const EiemInputSpanView::View> view;
  std::set<std::string> usedMods,usedMaterials;std::set<Identity> usedLogicalDependencies;};
struct NativeMeshObservation {Ref mesh;std::set<std::string> bundleInputs;};
std::map<uint64_t,std::shared_ptr<PreparedInput>> preparedInputs;
struct AuthorRuntime {
  std::shared_ptr<N::Author> author;
  AssetIndex targets;
};
using ScopeAuthors=std::map<std::string,AuthorRuntime>;
struct InstalledGeneration {
  uint64_t serial=0;
  uint64_t comparedWith=0;
  bool legacyLuaPanels=false;
  std::map<std::string,std::shared_ptr<N::Author>> authors;
  std::vector<EiemMeshTargetDirectory::Target> declaredTargets;
  std::vector<EiemMeshTargetDirectory::Target> targets;
  std::shared_ptr<const std::vector<Package>> packages;
  std::shared_ptr<const std::vector<Package>> standalone;
  EiemDemandGenerationDiff::Snapshot snapshot;
  EiemCharacterMods::Choices appearanceChoices,appearance;
  EiemDemandGenerationDiff::Delta delta;
  std::set<std::string> deltaBundles;
  std::map<Identity,std::set<std::string>> deltaRoutes;
  std::set<Identity> observedMeshTargets;
  std::set<std::string> dissolveShaders;
  // Logical identities only: a removed/retargeted Mesh still needs a fresh
  // baseline input when the game next requests it, including after later F10s.
  // No old author payload or native object is retained by this history.
  std::set<Identity> restorationTargets;
};
void RetainRestorationTargets(InstalledGeneration& next,const InstalledGeneration* previous){
  if(previous){next.restorationTargets=previous->restorationTargets;
    for(const auto& target:previous->targets)next.restorationTargets.insert(target.source);}
  for(const auto& target:next.targets)next.restorationTargets.erase(target.source);
}
// Immutable declarations are shared between manifest generations. Opening
// them never opens Mesh/Texture/effect payloads or old compiled consumers.
std::shared_ptr<const InstalledGeneration> installedGeneration;
uint64_t installedGenerationSerial=0;
std::map<uint64_t,ScopeAuthors> authors;
std::map<uint64_t,std::vector<BuiltMeshPart>> scopeParts;
std::map<uint64_t,std::shared_ptr<std::mutex>> scopePreparationLocks;
std::condition_variable preparedReady;
std::atomic<uint64_t> replacementSubmissions{0},authorPayloadBytes{0};
std::atomic<unsigned> nativeProofs{0};
// The key is the stable logical target. CAB/PathID and the weak native object
// below are observations for this game generation, never lookup identities.
std::map<std::tuple<uint64_t,std::string,std::string,std::string>,NativeMeshObservation> nativeMeshObservations;
std::map<std::tuple<uint64_t,std::string,std::string>,NativeMeshObservation> nativeResourceObservations;
thread_local bool submittingView=false;
std::shared_ptr<std::mutex> ScopePreparationLock(uint64_t scope){std::lock_guard<std::mutex> guard(mutex);auto& value=scopePreparationLocks[scope];if(!value)value=std::make_shared<std::mutex>();return value;}
void PublishPrepared(uint64_t token,std::shared_ptr<const EiemInputSpanView::View> view,bool blocked=false,std::exception_ptr failure={}){
  {std::lock_guard<std::mutex> lock(mutex);auto found=preparedInputs.find(token);if(found==preparedInputs.end())return;
    found->second->view=std::move(view);found->second->blocked=blocked;found->second->failure=std::move(failure);found->second->ready=true;}
  preparedReady.notify_all();
}
struct PreparationComposition {
  std::vector<std::shared_ptr<N::Author>> authors;
  std::shared_ptr<N::Author> combined;
  N::Author& Get(const std::vector<std::shared_ptr<N::Author>>& requested,
      const EiemCharacterMods::Choices& appearance){
    if(authors!=requested){
      EiemLoadPerformance::Scope performance(EiemLoadPerformance::DemandCompose);
      combined=N::Author::Compose(requested,appearance);
      authors=requested;
    }
    return *combined;
  }
};
void PrepareReplacement(uint64_t token,uint64_t scope,R::Reader& reader,const std::shared_ptr<R::File>& file,const std::shared_ptr<Manifest>& manifest,
    const MaterialPrepare* materialPrepare=nullptr,const PreparedPublisher* publisher=nullptr,std::unique_lock<std::mutex>* scopeTransaction=nullptr,const char** phaseOut=nullptr,
    void (*phaseObserver)(void*,const char*)=nullptr,void* phaseContext=nullptr,std::set<std::string>* usedMods=nullptr,
    EiemDemandTargetLookup::Inspection* inspection=nullptr,const M::MatchMaterial& matchMaterial={},PreparationComposition* groupComposition=nullptr,
    const N::MaterialSwitchNeedsOutgoing& materialSwitchNeedsOutgoing={}){
  auto phase=[&](const char* value){if(phaseOut)*phaseOut=value;if(phaseObserver)phaseObserver(phaseContext,value);};phase("initialize-rewrite");
  auto publish=[&](std::shared_ptr<const EiemInputSpanView::View> view){if(publisher)(*publisher)(token,std::move(view),false);else PublishPrepared(token,std::move(view));};
  phase("lock-mod-generation");
  auto scopeLock=ScopePreparationLock(scope);std::unique_lock<std::mutex> serial;
  if(scopeTransaction)Require(scopeTransaction->owns_lock(),"demand scope transaction is not locked");
  else serial=std::unique_lock<std::mutex>(*scopeLock);
  auto begin=std::chrono::steady_clock::now();auto record=registry.Get(token);std::vector<EiemNativeSpliceView::Rewrite> rewrites;size_t carriers=0,carrierParts=0,consumerMatches=0;
  std::set<std::string> matchedModIds,carrierPartIds;
  PreparationComposition localComposition;
  ScopeAuthors staged;std::vector<BuiltMeshPart> stagedParts;{std::lock_guard<std::mutex> lock(mutex);auto old=authors.find(scope);if(old!=authors.end())staged=old->second;auto parts=scopeParts.find(scope);if(parts!=scopeParts.end())stagedParts=parts->second;}
  auto nativeName=[](const std::string& value){auto result=value;std::transform(result.begin(),result.end(),result.begin(),[](unsigned char c){return char(std::tolower(c));});return result;};
  for(size_t mi=0;mi<reader.directory.members.size();++mi){const auto& member=reader.directory.members[mi];if(!(member.flags&4))continue;phase("read-native-member-layout");
    // The transaction owns the parsed source. Matching reads its immutable
    // baseline instead of retaining another full copy of every type tree.
    EiemNativeEditTransaction::Member transaction(reader,mi,inspection?inspection->TakeLayout(reader,member):reader.Layout(member));
    const auto& layout=transaction.SourceLayout();bool touched=false;
    if(record.candidate==Q::Candidate::Target){
      phase("match-target-meshes");
      std::map<std::string,AssetIndex> selectedByMod;std::map<std::string,std::set<size_t>> bindingIndices;
      std::optional<decltype(reader.HashAssets(member,layout))> hashes;
      std::optional<std::vector<Asset>> names;
      for(size_t bi=0;bi<manifest->bindings.size();++bi){const auto& binding=manifest->bindings[bi];if(binding.bundle!=record.bundle)continue;const auto& target=manifest->catalog->targets.at(binding.target);
        EiemNativeInput::Asset observed;const EiemNativeInput::Asset* selected=nullptr;
        if(binding.object){
          if(nativeName(binding.cab)!=nativeName(member.name))continue;
          auto object=layout.objects.find(binding.object);
          Require(object!=layout.objects.end()&&layout.types.at(object->second.type).classId==43,
            "confirmed Mesh no longer belongs to the current Bundle member: "+target.source.path+"#"+target.source.asset);
          observed.cab=member.name;observed.pathId=binding.object;observed.classId=43;
          observed.type=layout.types.at(object->second.type).hash;selected=&observed;
        }
        if(!selected&&binding.asset){
          if(!hashes)hashes=reader.HashAssets(member,layout);
          auto hashed=hashes->find(binding.asset);
          if(hashed!=hashes->end()&&hashed->second.classId==43&&nativeName(hashed->second.cab)==nativeName(member.name))selected=&hashed->second;
        }
        if(!selected){
          if(!names)names=reader.Assets(member,layout);
          for(const auto& candidate:*names)if(candidate.classId==43&&candidate.cab==member.name&&nativeName(candidate.path)==nativeName(target.source.path)&&candidate.asset==target.source.asset){selected=&candidate;break;}
        }
        if(!selected)continue;auto asset=*selected;asset.path=target.source.path;asset.asset=target.source.asset;
        if(target.skip)Log("[DEMAND-SKIP-MESH] token=%llu mod=%s target=%s#%s cab=%s pathId=%lld",token,target.mod.c_str(),target.source.path.c_str(),target.source.asset.c_str(),asset.cab.c_str(),asset.pathId);
        auto& targetsForMod=selectedByMod[target.mod];Require(targetsForMod.emplace(target.source,std::move(asset)).second,"two manifest bindings resolved one native Mesh identity");bindingIndices[target.mod].insert(binding.target);
      }
      for(auto& selected:selectedByMod){const auto& mod=selected.first;matchedModIds.insert(mod);auto author=staged.find(mod);
        if(usedMods)usedMods->insert(mod);
        if(author==staged.end()){
          auto declaration=manifest->catalog->authors.find(mod);Require(declaration!=manifest->catalog->authors.end(),"native author declaration absent: "+mod);
          author=staged.emplace(mod,AuthorRuntime{}).first;author->second.author=declaration->second;
        }
        for(auto index:bindingIndices.at(mod)){const auto& target=manifest->catalog->targets.at(index);Require(author->second.author->package.targetIndex.count(target.source),"native author package lacks declared target "+target.source.path+" / "+target.source.asset);}
        for(const auto& target:selected.second){auto prior=author->second.targets.find(target.first);if(prior!=author->second.targets.end())Require(NativeReference{prior->second.cab,prior->second.pathId}==NativeReference{target.second.cab,target.second.pathId},"native target changed its current asset identity during one generation");
          author->second.targets[target.first]=target.second;
        }
      }
    }
    phase("compose-author-set");std::vector<std::shared_ptr<N::Author>> authorPackages;AssetIndex combinedTargets;
    for(const auto& row:staged)if(!row.second.targets.empty()){
      authorPackages.push_back(row.second.author);
      for(const auto& target:row.second.targets){auto prior=combinedTargets.find(target.first);
        if(prior!=combinedTargets.end())Require(NativeReference{prior->second.cab,prior->second.pathId}==NativeReference{target.second.cab,target.second.pathId},"overlapping Mods resolved one logical Mesh to different native identities");
        else combinedTargets.emplace(target.first,target.second);
      }
    }
    if(!authorPackages.empty()){
      // All inputs in the group share the same declarations and appearance.
      // Mesh metadata filled by one carrier is valid for its other consumers.
      phase("compose-authors");auto* combined=&(groupComposition?*groupComposition:localComposition).Get(authorPackages,manifest->catalog->appearance);
      phase("stage-mesh-carrier");
      auto carrier=[&]{EiemLoadPerformance::Scope performance(EiemLoadPerformance::DemandCarrier);return N::StageCarrier(transaction,reader,mi,*combined,combinedTargets);}();++carriers;carrierParts+=carrier.parts.size();
      for(const auto& part:carrier.parts)carrierPartIds.insert(part.part);
      touched|=!carrier.parts.empty();
      if(record.candidate==Q::Candidate::Target){std::set<Identity> refreshed;
        for(const auto& target:combinedTargets)if(target.second.cab==member.name&&layout.objects.count(target.second.pathId))refreshed.insert(target.first);
        stagedParts.erase(std::remove_if(stagedParts.begin(),stagedParts.end(),[&](const auto& part){return refreshed.count(part.target)!=0;}),stagedParts.end());
        // The target's old rows have been removed. Deduplicate the new rows
        // in carrier order without searching every previous Part on each add.
        std::set<std::tuple<const Identity&,const std::string&,const std::string&,int64_t>> seen;
        for(const auto& part:carrier.parts)
          if(seen.emplace(part.target,part.part,part.cab,part.id).second)stagedParts.push_back(part);
      }
      phase("collect-renderer-material-uses");RendererTargetMatches matches;
      EiemMaterialSwitch::Consumers switches;
      auto uses=[&]{EiemLoadPerformance::Scope performance(EiemLoadPerformance::DemandMaterialUses);
        matches=N::MatchConsumers(transaction,*combined,combinedTargets);
        N::EnsureStagedMeshMetadata(*combined,stagedParts,matches);
        if(CanSwitchMaterials()&&materialSwitchNeedsOutgoing)
          switches=N::MaterialSwitchConsumers(transaction,*combined,matches,manifest->catalog->observedMeshTargets,
            materialSwitchNeedsOutgoing,matchMaterial);
        return M::CollectUses(*combined,matches,&transaction,matchMaterial,&switches);}();
      M::Shared materials;
      if(!uses.empty()){
        phase("prepare-shared-materials");
        Require(materialPrepare,"matched native Renderer reached input before its shared dependency group was prepared");
        materials=(*materialPrepare)(*combined,uses);Require(materials.references.size()==uses.size(),"native Renderer Material donor group is incomplete");
      }
      phase("stage-renderer-consumer");
      auto consumer=[&]{EiemLoadPerformance::Scope performance(EiemLoadPerformance::DemandConsumer);return N::StageConsumer(transaction,*combined,combinedTargets,stagedParts,
        &materials.references,&materials.closures,&matches,&switches,scope);}();
#ifdef EIEM_LOAD_PERF
      if(consumer.result.matches)Log("[DEBUG-loadperf] prefabAssembly=1 token=%llu bundle=%s matchedSourceRenderers=%zu addedRenderers=%zu addedSkinnedRenderers=%zu mergedSourceRenderers=%zu outgoingRenderers=%zu authoredMaterialInputs=%zu authoredTextureInputs=%zu",
        token,member.name.c_str(),consumer.result.matches,consumer.result.addedRenderers,consumer.result.addedSkinnedRenderers,
        switches.size(),consumer.result.switchOutgoing.size(),materials.inputs.size(),materials.textures.inputs.size());
#endif
      if(!switches.empty())Log("[DEMAND-MATERIAL-SWITCH] bundle=%s merged=%zu outgoing=%zu otherMaterialUses=%zu",
        member.name.c_str(),switches.size(),consumer.result.switchOutgoing.size(),uses.size());
      for(const auto& target:combinedTargets){auto selected=combined->package.targetIndex.find(target.first);
        if(selected==combined->package.targetIndex.end()||!combined->package.rules.at(selected->second).skip)continue;
        NativeReference mesh{target.second.cab,target.second.pathId};std::vector<int64_t> renderers;
        for(const auto& row:consumer.result.consumers)if(CanonicalSerializedAssetReference(row.second.mesh)==CanonicalSerializedAssetReference(mesh))renderers.push_back(row.second.renderer);
        if(renderers.empty())continue;
        Log("[DEMAND-SKIP-RENDERERS] token=%llu target=%s#%s cab=%s pathId=%lld matches=%zu disabled=%zu",token,target.first.path.c_str(),target.first.asset.c_str(),mesh.first.c_str(),mesh.second,renderers.size(),renderers.size());
        for(auto renderer:renderers)Log("[DEMAND-SKIP-RENDERER] token=%llu target=%s#%s pfb=%s rendererPathId=%lld action=m_Enabled:0",token,target.first.path.c_str(),target.first.asset.c_str(),member.name.c_str(),renderer);
        Require(consumer.result.skipped>=renderers.size(),"handling=skip disabled Renderer count differs from target consumers");
      }
      if(consumer.result.matches&&usedMods){
        std::set<Identity> usedTargets;
        for(const auto& match:matches.consumers)
          usedTargets.insert(matches.identities.at(CanonicalSerializedAssetReference(match.mesh)));
        for(const auto& row:staged){
          if(std::any_of(usedTargets.begin(),usedTargets.end(),[&](const auto& target){return row.second.targets.count(target)!=0;}))
            usedMods->insert(row.first);
        }
      }
      consumerMatches+=consumer.result.matches;touched|=consumer.result.matches!=0;
    }
    if(touched||transaction.ChangedObjects()||transaction.AddedObjects()){phase("commit-member-rewrite");EiemLoadPerformance::Scope performance(EiemLoadPerformance::DemandEditCommit);rewrites.push_back(transaction.Commit().rewrite);}
  }
  auto commitScope=[&](){std::lock_guard<std::mutex> lock(mutex);authors[scope]=std::move(staged);scopeParts[scope]=std::move(stagedParts);};
  if(rewrites.empty()){
    std::shared_ptr<const EiemInputSpanView::View> identityView;
    if(record.candidate==Q::Candidate::Target||record.candidate==Q::Candidate::Yes){
      EiemLoadPerformance::Scope performance(EiemLoadPerformance::DemandView);
      auto passthrough=EiemNativeSpliceView::BuildRanges(reader,{});
      identityView=passthrough.Bind([file](size_t at,unsigned char* out,size_t n){file->ReadAt(at,out,n);});
    }
    file->VerifyStable();commitScope();publish(std::move(identityView));return;
  }
  phase("encode-native-input-view");
  EiemLoadPerformance::Scope viewPerformance(EiemLoadPerformance::DemandView);
  auto prepared=EiemNativeSpliceView::BuildRanges(reader,rewrites,32*1024*1024);file->VerifyStable();auto view=prepared.Bind([file](size_t at,unsigned char* out,size_t n){file->ReadAt(at,out,n);});
  std::string modIds,partIds;
  for(const auto& mod:matchedModIds){if(!modIds.empty())modIds+=',';modIds+=mod;}
  if(carrierPartIds.size()<=32)for(const auto& part:carrierPartIds){if(!partIds.empty())partIds+=',';partIds+=part;}
  else partIds="omitted-count-"+std::to_string(carrierPartIds.size());
  commitScope();
  publish(std::move(view));
    Log("[DEMAND-NATIVE-PREPARED] token=%llu carrierMods=%zu carrierParts=%zu consumers=%zu ownedLiteralBytes=%zu reusedEncodedBytes=%zu streamedAuthorBytes=%zu prepareMs=%.3f authorPayloadDecoded=0 vertexBoundsComputed=0 nativeObjectsCreatedByEff=0 generation=%llu mods=%s carrierPartIds=%s",token,carriers,carrierParts,consumerMatches,prepared.literalBytes,prepared.reusedEncoded,prepared.streamedAuthorBytes,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count(),(unsigned long long)manifest->catalog->serial,modIds.c_str(),partIds.c_str());
}
bool SubmitPrepared(uint64_t token,uint32_t crc,bool asynchronous,void*& result){
  std::shared_ptr<const EiemInputSpanView::View> view;bool blocked=false;auto waitBegin=std::chrono::steady_clock::now();
  {std::unique_lock<std::mutex> lock(mutex);auto found=preparedInputs.find(token);if(found==preparedInputs.end())return false;auto input=found->second;
    if(!input->ready&&!preparedReady.wait_for(lock,std::chrono::milliseconds(1000),[&]{return input->ready;})){LogTiming(token,"prepared-input-wait-timeout",ElapsedMs(waitBegin),"async=unknown");Log("[DEMAND-NATIVE-FALLBACK] token=%llu reason=preparation-timeout originalInputPreserved=1",token);return false;}
    blocked=input->blocked;view=input->view;}
  LogTiming(token,"prepared-input-wait",ElapsedMs(waitBegin),asynchronous?"async=1":"async=0");
  if(blocked){Log("[DEMAND-NATIVE-FALLBACK] token=%llu reason=preparation-failed originalInputPreserved=1",token);return false;}if(!view)return false;
  // Reuse the loader's retained seekable stream. Its cursor owns the view,
  // and the view callback owns the source handle beyond async completion.
  Require(!crc,"demand native acceptance caller CRC differs");struct Guard{bool previous;Guard():previous(submittingView){submittingView=true;}~Guard(){submittingView=previous;}} guard;
  LogTiming(token,"native-view-submit-enter",0.0,asynchronous?"async=1":"async=0");auto nativeBegin=std::chrono::steady_clock::now();
  result=NativeBundle::LoadView(view,0,asynchronous);LogTiming(token,"native-view-submit-return",ElapsedMs(nativeBegin),asynchronous?"async=1":"async=0");++replacementSubmissions;
  Log("[DEMAND-NATIVE-SUBMIT] token=%llu async=%d nativeResult=%p viewBytes=%zu nativeDeserializerOwnsCreation=1",token,int(asynchronous),result,view->Size());return true;
}
void VerifyAsset(uint64_t token,void* object){
  auto record=registry.Get(token);ScopeAuthors loaded;
  {std::lock_guard<std::mutex> lock(mutex);auto found=authors.find(record.scope);if(found!=authors.end())loaded=found->second;}
  if(loaded.empty()||!RuntimeShapes::Main()||nativeProofs>=128)return;
  auto klass=il2cpp_object_get_class(object);auto name=klass?il2cpp_class_get_name(klass):nullptr;if(!name)return;
  std::vector<void*> renderers;
  if(!strcmp(name,"GameObject")){bool inactive=true;void* args[]={RuntimeShapes::api.rendererType,&inactive};auto values=Ref::Make(Call(RuntimeShapes::api.modelRenderers,object,args),false);renderers=FullResourceReload::ReferenceArray(values.Get());}
  auto check=[&](void* mesh,void* renderer){if(!mesh)return;auto meshName=String(Call(RuntimeShapes::api.name,mesh));for(const auto& row:loaded)for(const auto& markerEntry:row.second.author->markers){const auto& partId=markerEntry.first;const auto& marker=markerEntry.second;if(meshName!=marker)continue;
    const auto& expected=row.second.author->package.meshes.at(partId);
    auto vertices=RuntimeShapes::Scalar<int>(RuntimeShapes::api.vertexCount,mesh);auto shapes=RuntimeShapes::Scalar<int>(RuntimeShapes::api.shapeCount,mesh);
    auto poses=Ref::Make(Call(RuntimeShapes::api.bindPoses,mesh),false);size_t bindCount=0;Require(ArrayLength(poses.Get(),&bindCount),"demand native bindpose readback absent");
    size_t boneCount=0;if(renderer&&RuntimeShapes::RendererKind(renderer)==137){auto bones=Ref::Make(Call(RuntimeShapes::api.bones,renderer),false);Require(ArrayLength(bones.Get(),&boneCount),"demand native Renderer bones absent");}
    Identity source;bool hasSource=false;for(const auto& target:row.second.author->package.targetIndex){const auto& rule=row.second.author->package.rules.at(target.second);
      if(std::find(rule.parts.begin(),rule.parts.end(),partId)!=rule.parts.end()){source=target.first;hasSource=true;break;}}
    Require(hasSource,"native readback part has no source Mesh target");auto native=row.second.targets.find(source);Require(native!=row.second.targets.end(),"native readback source Mesh identity is absent");
    int sharedAcrossBundles=-1;size_t distinctBundles=0;{
      std::lock_guard<std::mutex> lock(mutex);auto key=std::make_tuple(record.scope,source.path,source.asset,partId);auto& observation=nativeMeshObservations[key];
      auto previous=observation.mesh.Get();if(!previous){observation.mesh=Ref::Make(mesh,true);observation.bundleInputs.clear();}
      else if(std::any_of(observation.bundleInputs.begin(),observation.bundleInputs.end(),[&](const auto& input){return input!=record.name;}))sharedAcrossBundles=int(previous==mesh);
      observation.bundleInputs.insert(record.name);distinctBundles=observation.bundleInputs.size();}
    ++nativeProofs;
    Log("[DEMAND-NATIVE-READBACK] token=%llu bundle=%s logicalPath=%s logicalAsset=%s currentCab=%s currentPathId=%lld part=%s object=%p mesh=%p renderer=%p vertices=%d expectedVertices=%zu shapes=%d bindposes=%zu rendererBones=%zu expectedBones=%zu sharedAcrossBundles=%d distinctBundles=%zu",token,record.name.c_str(),source.path.c_str(),source.asset.c_str(),native->second.cab.c_str(),native->second.pathId,partId.c_str(),object,mesh,renderer,vertices,size_t(expected.vertices),shapes,bindCount,boneCount,expected.bones.size(),sharedAcrossBundles,distinctBundles);
    Require(vertices==int(expected.vertices)&&shapes==int(expected.shapes.size())&&bindCount==expected.bones.size()&&(!renderer||boneCount==expected.bones.size()),"demand native loaded geometry/bone coverage differs");
    if(renderer){
      if(const auto* spec=RuntimeShapes::Match(renderer,mesh);spec&&spec->materialSwitch){
        Log("[DEMAND-NATIVE-MATERIAL-READBACK] part=%s renderer=%p material=selected-at-runtime",spec->part.c_str(),renderer);
        return;
      }
      auto values=Ref::Make(Call(FullResourceReload::api.materials,renderer),false);auto materials=FullResourceReload::ReferenceArray(values.Get());
      if(materials.size()!=1){Log("[DEMAND-NATIVE-MATERIAL-GAP] reason=slot-count part=%s renderer=%p actualSlots=%zu expectedSlots=1",partId.c_str(),renderer,materials.size());
        throw std::runtime_error("demand native Renderer Material slot count differs");}
      if(!RuntimeShapes::Alive(materials.front())){Log("[DEMAND-NATIVE-MATERIAL-GAP] reason=empty-slot part=%s renderer=%p actualSlots=1 slot0=null",partId.c_str(),renderer);
        throw std::runtime_error("demand native Renderer Material slot is empty");}
      auto material=materials.front();
      auto declaration=row.second.author->GetMaterial(row.second.author->package.parts.at(partId).material);
      auto materialName=String(Call(RuntimeShapes::api.name,material));
      if(materialName!=declaration->declaration.source.asset){Log("[DEMAND-NATIVE-MATERIAL-GAP] reason=source-identity part=%s renderer=%p actual=%s expected=%s material=%p",
          partId.c_str(),renderer,materialName.c_str(),declaration->declaration.source.asset.c_str(),material);
        throw std::runtime_error("demand native Renderer received a different Material identity");}
      auto proof=[&](const std::string& kind,const std::string& identity,void* resource){int shared=-1;size_t consumers=0;
        {std::lock_guard<std::mutex> lock(mutex);auto& observation=nativeResourceObservations[{record.scope,kind,identity}];auto old=observation.mesh.Get();
          if(!old){observation.mesh=Ref::Make(resource,true);observation.bundleInputs.clear();}
          else if(std::any_of(observation.bundleInputs.begin(),observation.bundleInputs.end(),[&](const auto& input){return input!=record.name;}))shared=int(old==resource);
          observation.bundleInputs.insert(record.name);consumers=observation.bundleInputs.size();}
        Log("[DEMAND-SHARED-READBACK] token=%llu kind=%s identity=%s object=%p part=%s sharedAcrossBundles=%d distinctBundles=%zu",token,kind.c_str(),identity.c_str(),resource,partId.c_str(),shared,consumers);};
      proof("Material",declaration->declaration.source.path+"#"+declaration->declaration.source.asset+"#"+declaration->declaration.hash,material);
      Log("[DEMAND-NATIVE-MATERIAL-READBACK] part=%s sourcePath=%s sourceAsset=%s authorHash=%s targetSlotCount=%zu variantBuiltFromCurrentSource=1",
        partId.c_str(),declaration->declaration.source.path.c_str(),declaration->declaration.source.asset.c_str(),declaration->declaration.hash.c_str(),materials.size());
    }return;
  }
  };
  if(!strcmp(name,"Mesh"))check(object,nullptr);
  for(auto renderer:renderers)if(RuntimeShapes::RendererKind(renderer))check(RuntimeShapes::SourceMesh(renderer),renderer);
}
#endif
void PruneSharedLocked();
void PruneNativeDependencyBindings();
void PruneLocked() {
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  PruneNativeDependencyBindings();
  PruneSharedLocked();
  for(auto it=scopes.begin();it!=scopes.end();)if(it->second.expired()){registry.RetireScope(it->first);it=scopes.erase(it);}else ++it;
  for(auto it=preparedInputs.begin();it!=preparedInputs.end();)if(!registry.Get(it->first).token){it->second->blocked=true;it->second->ready=true;it=preparedInputs.erase(it);preparedReady.notify_all();}else ++it;
  for(auto it=authors.begin();it!=authors.end();){auto scope=scopes.find(it->first);if(scope==scopes.end()||scope->second.expired()){
      auto retired=it->first;scopePreparationLocks.erase(retired);scopeParts.erase(retired);
      for(auto observed=nativeMeshObservations.begin();observed!=nativeMeshObservations.end();)if(std::get<0>(observed->first)==retired)observed=nativeMeshObservations.erase(observed);else ++observed;
      for(auto observed=nativeResourceObservations.begin();observed!=nativeResourceObservations.end();)if(std::get<0>(observed->first)==retired)observed=nativeResourceObservations.erase(observed);else ++observed;
      it=authors.erase(it);
    }else ++it;}
#endif
  for(auto it=tokenMeshes.begin();it!=tokenMeshes.end();) {
    if(registry.Get(it->first).token){++it;continue;}
    auto known=meshes.find(it->second.first);
    if(known!=meshes.end()){for(const auto& identity:it->second.second){auto ref=known->second.find(identity);if(ref!=known->second.end()&&!--ref->second)known->second.erase(ref);}if(known->second.empty())meshes.erase(known);}
    it=tokenMeshes.erase(it);
  }
  for(auto it=inspected.begin();it!=inspected.end();)if(!registry.Get(it->first).token)it=inspected.erase(it);else ++it;
  for(auto it=vfsBound.begin();it!=vfsBound.end();)if(!registry.Get(*it).token)it=vfsBound.erase(it);else ++it;
  for(auto it=dependencyLogged.begin();it!=dependencyLogged.end();)if(!registry.Get(it->first).token)it=dependencyLogged.erase(it);else ++it;
  auto prune=[](auto& map){for(auto it=map.begin();it!=map.end();)if(!registry.Get(it->second.token).token||it->second.weak.Get()!=it->first)it=map.erase(it);else ++it;};
  prune(requests);prune(bundles);
}
void UnsupportedInput(const char* kind) noexcept {
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  if(submittingView)return;
#endif
  if(!enabled)return;auto n=++gaps;if(n<=32)Log("[DEMAND-PROBE-GAP] phase=input boundary=%s fileCorrelationUnavailable=1 originalArgumentsPreserved=1",kind);
}
bool LookupTarget(void* object,const Identity& source,Bytes& info,bool& exact,
                  std::map<std::string,Bytes>* pathResults=nullptr){
  info.assign(api.packSize,0);exact=false;
  auto byPath=[&](){
    if(pathResults){
      auto saved=pathResults->find(source.path);
      if(saved!=pathResults->end()){
        if(saved->second.empty())return false;
        info=saved->second;return true;
      }
    }
    std::fill(info.begin(),info.end(),static_cast<unsigned char>(0));auto path=FullResourceReload::Path(source.path);uint64_t hash=0;
    il2cpp_field_get_value(path.Get(),FullResourceReload::api.pathHashField,&hash);void* args[]={&hash,info.data()};
    const bool found=RuntimeShapes::Scalar<unsigned char>(api.lookup,object,args)!=0;
    if(pathResults)pathResults->try_emplace(source.path,found?info:Bytes{});
    return found;
  };
  auto byAsset=[&](){std::fill(info.begin(),info.end(),static_cast<unsigned char>(0));auto path=Ref::Make(il2cpp_string_new(source.path.c_str()),false),name=Ref::Make(il2cpp_string_new(source.asset.c_str()),false);
    void* args[]={path.Get(),info.data(),name.Get()};exact=RuntimeShapes::Scalar<unsigned char>(api.subLookup,object,args)!=0;return exact;};
  return EiemLogicalAssetLookup::Find(source.path,byPath,byAsset);
}
std::shared_ptr<Manifest> Current(void* object) {
  for(;;){
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  auto catalog=std::atomic_load(&installedGeneration);Require(bool(catalog),"format 3 runtime generation is absent");const auto& activeTargets=catalog->targets;
  std::shared_ptr<Manifest> previous;
#else
  const auto& activeTargets=targets;
#endif
  {std::lock_guard<std::mutex> lock(mutex);auto old=manifests.find(object);if(old!=manifests.end()&&old->second->object.Get()==object){
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
    if(old->second->catalog==catalog)return old->second;
    previous=old->second;
#else
    return old->second;
#endif
  }}
  auto state=std::make_shared<Manifest>();state->object=Ref::Make(object,true);state->serial=++serial;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  state->catalog=catalog;
  if(StartupDependencies::api.manifestData)state->nativeSource=StartupDependencies::State(object);
  if(previous){
    const auto& before=previous->nativeSource;const auto& after=state->nativeSource;
    if(before.data&&before.address&&before.length>0&&
        before.data==after.data&&before.address==after.address&&before.length==after.length)
      state->meshRoutes=previous->meshRoutes;
  }
#endif
  auto begin=std::chrono::steady_clock::now();
  StartupDependencies::Names hintNames;
  for(const auto& target:activeTargets)if(!target.bundle.empty())hintNames[target.bundle];
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  for(const auto& name:catalog->deltaBundles)hintNames[name];
#endif
  std::map<std::string,uint64_t> hintKeys;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  {
    std::lock_guard<std::mutex> lock(state->meshRoutes->mutex);
    for(auto hint=hintNames.begin();hint!=hintNames.end();){
      auto saved=state->meshRoutes->hints.find(hint->first);
      if(saved==state->meshRoutes->hints.end()){++hint;continue;}
      hintKeys.insert(*saved);hint=hintNames.erase(hint);
    }
  }
#endif
  if(!hintNames.empty())try{
    auto found=StartupDependencies::ManifestKeys(object,StartupDependencies::State(object),hintNames,false);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
    {
      std::lock_guard<std::mutex> lock(state->meshRoutes->mutex);
      for(const auto& hint:found)if(state->meshRoutes->hints.size()<4096)state->meshRoutes->hints.insert(hint);
    }
#endif
    hintKeys.merge(found);
  }
  catch(const std::exception& e){Log("[DEMAND-TARGET-ROUTE-GAP] scope=%llu reason=%s",state->serial,e.what());}
  std::map<Identity,LogicalRoute> logicalRoutes;
  // Several Meshes can share one FBX/asset container. Only the path-only
  // lookup is shared, and only while resolving this generation's routes.
  std::map<std::string,Bytes> pathResults;
  const auto resolve=[&](const Identity& source){
    auto [entry,inserted]=logicalRoutes.try_emplace(source);
    auto& route=entry->second;
    if(inserted){
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
      {
        std::lock_guard<std::mutex> lock(state->meshRoutes->mutex);
        auto saved=state->meshRoutes->logical.find(source);
        if(saved!=state->meshRoutes->logical.end())return route=saved->second;
      }
#endif
      Bytes info;route.found=LookupTarget(object,source,info,route.exact,&pathResults);
      if(route.found){
        std::memcpy(&route.bundle,info.data()+api.bundleOffset,sizeof(route.bundle));
        std::memcpy(&route.asset,info.data()+api.assetOffset,sizeof(route.asset));
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
        std::lock_guard<std::mutex> lock(state->meshRoutes->mutex);
        if(route.bundle&&state->meshRoutes->logical.size()<4096)state->meshRoutes->logical.try_emplace(source,route);
#endif
      }
    }
    return route;
  };
  for(size_t i=0;i<activeTargets.size();++i){const auto& source=activeTargets[i].source;const auto route=resolve(source);
    const auto& hint=activeTargets[i].bundle;auto hinted=hintKeys.find(hint);
    const auto [bundle,asset,found,exactLookup]=route;
    if(!found||(!exactLookup&&(source.path.size()<5||source.path.compare(source.path.size()-5,5,".mesh")!=0)))state->unresolved.push_back(i);
    if(!found&&!hint.empty()&&hinted!=hintKeys.end()){
      // Some dependency-only Meshes have no standalone RuntimeManifest asset
      // entry. A logical Bundle route locates their current native input; the
      // payload is still opened only on a game request, then path+asset checked.
      state->bindings.push_back({i,hinted->second,0});state->bundles.insert(hinted->second);
      Log("[DEMAND-TARGET-BUNDLE-ROUTE] scope=%llu mod=%s target=%s#%s logical=%s bundle=%016llX payloadBytes=0",
        state->serial,activeTargets[i].mod.c_str(),source.path.c_str(),source.asset.c_str(),hint.c_str(),hinted->second);continue;
    }
    if(!found){Log("[DEMAND-TARGET-UNRESOLVED] scope=%llu mod=%s target=%s#%s bundleHint=%s replacementUnavailable=1",state->serial,activeTargets[i].mod.c_str(),source.path.c_str(),source.asset.c_str(),hint.c_str());if(activeTargets[i].skip)Log("[DEMAND-SKIP-MANIFEST] scope=%llu mod=%s target=%s#%s resolved=0",state->serial,activeTargets[i].mod.c_str(),source.path.c_str(),source.asset.c_str());continue;}
    Binding binding{i,bundle,asset};state->bindings.push_back(binding);state->bundles.insert(binding.bundle);
    if(activeTargets[i].skip)Log("[DEMAND-SKIP-MANIFEST] scope=%llu mod=%s target=%s#%s resolved=1 bundle=%016llX asset=%016llX",state->serial,activeTargets[i].mod.c_str(),source.path.c_str(),source.asset.c_str(),binding.bundle,binding.asset);
  }
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
   for(const auto& identity:catalog->observedMeshTargets){const auto [bundle,asset,found,exact]=resolve(identity);
    if(!found){state->unresolvedObservedMeshes=true;continue;}
    state->observedMeshBundles.insert(bundle);
    if(exact||(identity.path.size()>=5&&identity.path.compare(identity.path.size()-5,5,".mesh")==0))state->observedMeshBindings.emplace(identity,std::make_pair(bundle,asset));
    else state->unresolvedObservedMeshes=true;
   }
   for(const auto& name:catalog->deltaBundles){auto key=hintKeys.find(name);if(key!=hintKeys.end())state->bundles.insert(key->second);}
  for(const auto& identity:catalog->restorationTargets){const auto route=resolve(identity);
    if(route.bundle){state->bundles.insert(route.bundle);state->restorationCandidates.emplace(identity,route.bundle);}
    if(!route.found||(!route.exact&&(identity.path.size()<5||identity.path.compare(identity.path.size()-5,5,".mesh")))){
      state->unresolvedRestorations.push_back(identity);
    }
  }
  EiemDemandGenerationRoutes::IncludeTargetRoots(state->bundles,catalog->delta.targets,
    [&](const std::string& path,const std::string& asset){
      return resolve({path,asset}).bundle;
    });
#endif
  {std::lock_guard<std::mutex> lock(mutex);auto old=manifests.find(object);if(old!=manifests.end()&&old->second->object.Get()==object
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
      &&old->second->catalog==catalog
#endif
      )return old->second;
    // A slower builder must not publish an older catalog over a completed F10.
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
    if(std::atomic_load(&installedGeneration)!=catalog)continue;
#endif
    for(auto it=manifests.begin();it!=manifests.end();)if(!it->second->object.Get()){registry.RetireScope(it->second->serial);scopes.erase(it->second->serial);it=manifests.erase(it);}else if(it->first==object){it=manifests.erase(it);}else ++it;
    PruneLocked();Require(manifests.size()<64,"demand manifest scope budget exhausted");
    manifests[object]=state;scopes[state->serial]=state;}
  Log("[DEMAND-PROBE-DIRECTORY] scope=%llu generation=%llu declared=%zu resolved=%zu targetBundles=%zu ms=%.3f reverseSearch=0 payloadBytes=0",state->serial,
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
      (unsigned long long)catalog->serial,
#else
      0ull,
#endif
      activeTargets.size(),state->bindings.size(),state->bundles.size(),std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count());return state;
  }
}
Q::Record CandidateRoute(const std::shared_ptr<Manifest>& state,uint64_t hash,const std::string& name,Q::Candidate verdict) {
  // Proxy construction also initializes thousands of catalog entries which
  // are never loaded. Only positives need persistent native file routes.
  if(verdict!=Q::Candidate::Target&&verdict!=Q::Candidate::Yes)return {};
  auto record=registry.ObserveCandidate(state->serial,hash,name,verdict);if(!record.token){++gaps;LogGap("candidate-route","registry returned no token");return {};}
  {std::lock_guard<std::mutex> lock(mutex);if(vfsBound.count(record.token))return record;}
  // Native VFS spelling previously verified against the game's GetFileInfo.
  // Build its hash through the game's own StringPathHash constructor.
  auto path=FullResourceReload::Path("Data/Bundles/Windows/"+name);uint64_t nativeHash=0;
  il2cpp_field_get_value(path.Get(),FullResourceReload::api.pathHashField,&nativeHash);
  Require(registry.BindVfs(record.token,nativeHash),"candidate VFS alias budget exhausted");
  {std::lock_guard<std::mutex> lock(mutex);vfsBound.insert(record.token);}
  Log("[DEMAND-PROBE-VFS-IDENTITY] token=%llu scope=%llu bundle=%016llX vfsHash=%016llX logical=Data/Bundles/Windows/%s nativeHashConstructor=1",record.token,record.scope,record.bundle,nativeHash,name.c_str());
  return record;
}
Q::Candidate CachedCandidate(const std::shared_ptr<Manifest>& state,uint64_t bundle){
  if(state->bundles.count(bundle))return Q::Candidate::Target;
  std::lock_guard<std::mutex> lock(state->candidateMutex);auto found=state->candidates.find(bundle);
  return found==state->candidates.end()?Q::Candidate::Unknown:found->second;
}
void CacheCandidate(const std::shared_ptr<Manifest>& state,uint64_t bundle,Q::Candidate candidate){
  if(candidate==Q::Candidate::Unknown)return;std::lock_guard<std::mutex> lock(state->candidateMutex);
  auto& old=state->candidates[bundle];if(old!=Q::Candidate::Target)old=candidate;
}
std::atomic<unsigned> prefabCandidateObservations{0};
std::atomic<unsigned> assetTreeRouteObservations{0};
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
bool PrepareDependencyGroup(const std::shared_ptr<Manifest>& manifest,uint64_t hash,void* prototype);
#endif
Q::Record PrefabAssetRequest(void* manager,void* asset) noexcept {
  if(!enabled||!manager||!asset||!api.proxyInfo||!api.assetPath)return {};
  try{
    auto boxed=Ref::Make(Call(api.proxyInfo,asset),false);
    Require(boxed.Get()&&il2cpp_object_get_class(boxed.Get())==api.packClass,"Prefab asset request returned a different AssetInfoPack");
    auto info=il2cpp_object_unbox(boxed.Get());auto path=Q::Name(String(Call(api.assetPath,info)));
    uint64_t bundle=0;std::memcpy(&bundle,(char*)info+api.bundleOffset,sizeof(bundle));
    auto observed=++assetTreeRouteObservations;
    if(observed<=64)Log("[DEMAND-ASSET-TREE-IDENTITY] ordinal=%u path=%s bundle=%016llX",observed,path.c_str(),(unsigned long long)bundle);
    if(path.size()<7||path.compare(path.size()-7,7,".prefab"))return {};
    auto manifest=Call(StartupDependencies::api.managerManifest,manager);if(!manifest)return {};
    auto state=Current(manifest);if(!bundle)return {};
    auto verdict=CachedCandidate(state,bundle);const bool cached=verdict!=Q::Candidate::Unknown;
    size_t dependencyCount=0;bool complete=false,dependencyTarget=false;
    if(verdict==Q::Candidate::Unknown){
      auto list=StartupDependencies::NewListForManifest(manifest);complete=StartupDependencies::originalAll(manifest,bundle,list.Get(),StartupDependencies::api.allInfo);
      auto dependencies=StartupDependencies::ReadList(list.Get());dependencyCount=dependencies.size();dependencyTarget=EiemMeshTargetDirectory::Candidate(bundle,dependencies,state->bundles);
      verdict=state->bundles.count(bundle)?Q::Candidate::Target:
        dependencyTarget?Q::Candidate::Yes:
        complete?Q::Candidate::No:Q::Candidate::Unknown;
      CacheCandidate(state,bundle,verdict);
    }
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
    if(verdict!=Q::Candidate::Target&&verdict!=Q::Candidate::Yes&&(!state->unresolved.empty()||!state->unresolvedRestorations.empty())){
      if(PrepareDependencyGroup(state,bundle,nullptr)){verdict=Q::Candidate::Yes;CacheCandidate(state,bundle,verdict);}
    }
#endif
    auto routeOrdinal=++prefabCandidateObservations;
    if(routeOrdinal<=256)Log("[DEMAND-PREFAB-ROUTE-DECISION] ordinal=%u path=%s bundle=%016llX cached=%d selfTarget=%d dependencyTarget=%d dependencyCount=%zu complete=%d verdict=%d",
      routeOrdinal,path.c_str(),(unsigned long long)bundle,int(cached),int(state->bundles.count(bundle)!=0),int(dependencyTarget),dependencyCount,int(complete),int(verdict));
    if(verdict!=Q::Candidate::Target&&verdict!=Q::Candidate::Yes)return {};
    void* args[]={&bundle};auto name=String(Call(StartupDependencies::api.bundleName,manifest,args));
    auto record=CandidateRoute(state,bundle,name,verdict);
    if(routeOrdinal<=512)
      Log("[DEMAND-PREFAB-CANDIDATE] path=%s bundle=%016llX name=%s dependencyCount=%zu verdict=%s token=%llu beforeAssetTree=1",
        path.c_str(),bundle,name.c_str(),dependencyCount,verdict==Q::Candidate::Target?"target":"dependency",
        (unsigned long long)record.token);
    return record;
  }catch(const std::exception& e){++gaps;LogGap("prefab-asset-route",e.what());}
   catch(...){++gaps;LogGap("prefab-asset-route","unknown");}
  return {};
}
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
void Submitted(uint64_t token,void* result,bool asynchronous) noexcept;
#include "eiem_entry_demand_shared_inputs.h"
#endif
uint64_t BeginVfs(uint64_t hash) noexcept {
  auto previous=helperToken;if(!enabled)return previous;++vfsEvents;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  // Production substitutions use generation-specific proxies and isolated
  // inputs. A source VFS key can outlive F10 in the observation registry; it
  // must never submit that old, unisolated preparation into a new game load.
  if(sharedInputsEnabled){helperToken=0;return previous;}
#endif
  try{auto record=registry.Vfs(hash);helperToken=record.token;if(record.token){auto n=++matchedVfs;if(n<=128)Log("[DEMAND-PROBE-VFS-BEGIN] token=%llu hash=%016llX beforePhysicalTranslation=1",record.token,hash);}else if(vfsEvents<=16)Log("[DEMAND-PROBE-VFS-UNRELATED] hash=%016llX candidateRoute=0 authorPayloadBytes=0",hash);}
  catch(const std::exception& e){helperToken=0;++gaps;LogGap("vfs-route",e.what());}catch(...){helperToken=0;++gaps;LogGap("vfs-route","unknown");}return previous;
}
void BundleRequest(void* manifest,uint64_t hash,const char* stage) noexcept {
  if(!enabled)return;try{auto state=Current(manifest);if(!state->bundles.count(hash))return;CacheCandidate(state,hash,Q::Candidate::Target);void* args[]={&hash};auto name=String(Call(StartupDependencies::api.bundleName,manifest,args));
    auto record=CandidateRoute(state,hash,name,state->bundles.count(hash)?Q::Candidate::Target:Q::Candidate::Unknown);
    if(record.token)Log("[DEMAND-PROBE-REQUEST] token=%llu scope=%llu bundle=%016llX stage=%s name=%s target=%d beforeNativeInput=1",record.token,record.scope,hash,stage,name.c_str(),int(record.candidate==Q::Candidate::Target));
  }catch(const std::exception& e){++gaps;Log("[DEMAND-PROBE-GAP] phase=request reason=%s",e.what());}
}
void Dependencies(void* manifest,uint64_t hash,void* list,bool complete,bool direct=false) noexcept {
  if(!enabled)return;try{auto state=Current(manifest);auto dependencies=StartupDependencies::ReadList(list);
    auto verdict=state->bundles.count(hash)?Q::Candidate::Target:EiemMeshTargetDirectory::Candidate(hash,dependencies,state->bundles)?Q::Candidate::Yes:complete?Q::Candidate::No:Q::Candidate::Unknown;
    if(verdict==Q::Candidate::Target||verdict==Q::Candidate::Yes||(!direct&&complete))CacheCandidate(state,hash,verdict);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
    if(sharedRequestDepth&&(verdict==Q::Candidate::Yes||verdict==Q::Candidate::Target||!state->unresolved.empty()||!state->unresolvedRestorations.empty()))
      if(PrepareDependencyGroup(state,hash,list)&&verdict!=Q::Candidate::Target){verdict=Q::Candidate::Yes;CacheCandidate(state,hash,verdict);}
#endif
    if(verdict!=Q::Candidate::Yes&&verdict!=Q::Candidate::Target)return;
    void* args[]={&hash};auto name=String(Call(StartupDependencies::api.bundleName,manifest,args));
    auto record=CandidateRoute(state,hash,name,verdict);bool report=false;
    if(record.token){std::lock_guard<std::mutex> lock(mutex);report=dependencyLogged.insert({record.token,complete}).second;}
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
    if(report)Log("[DEMAND-PROBE-DEPENDENCIES] token=%llu bundle=%016llX complete=%d dependencies=%zu candidate=%d requestDepth=%u beforeNativeInput=1",record.token,hash,int(complete),dependencies.size(),int(verdict),sharedRequestDepth);
#else
    if(report)Log("[DEMAND-PROBE-DEPENDENCIES] token=%llu bundle=%016llX complete=%d dependencies=%zu candidate=%d beforeNativeInput=1",record.token,hash,int(complete),dependencies.size(),int(verdict));
#endif
  }catch(const std::exception& e){++gaps;Log("[DEMAND-PROBE-GAP] phase=dependencies reason=%s",e.what());}
}
void Retire(void* manifest,uint64_t hash) noexcept {
  try{
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
    auto shared=ExistingShared(manifest,hash);
    ObserveSharedRetire(manifest,hash);
    if(shared){
      uint64_t related=0;
      // A source record backs the prepared alias. Retire it with the graph
      // after its last consumer releases, including when ClearAll was inlined.
      if(shared->bundleNamespace.Source(hash,related)||PublishedRootAlias(*shared,hash,related))return;
      registry.Retire(shared->serial,hash);return;
    }
#endif
    std::lock_guard<std::mutex> lock(mutex);auto found=manifests.find(manifest);
    if(found!=manifests.end()){registry.Retire(found->second->serial,hash);PruneLocked();}
  }catch(const std::exception& e){++gaps;LogGap("manifest-retire",e.what());}catch(...){++gaps;LogGap("manifest-retire","unknown");}
}
uint64_t BeginHelper(void* dir,void* name) noexcept {
  auto previous=helperToken;if(!enabled)return previous;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  if(sharedInputsEnabled){helperToken=0;return previous;}
#endif
  try{auto label=String(name),directory=String(dir);auto selected=registry.Resolve({label,(std::filesystem::u8path(directory)/std::filesystem::u8path(label)).generic_u8string()});helperToken=selected.token?selected.token:previous;
    if(!helperToken&&unknownFiles.load()<16)Log("[DEMAND-PROBE-HELPER-UNKNOWN] dir=%s name=%s identityNotGuessed=1",directory.c_str(),label.c_str());
  }catch(const std::exception& e){helperToken=0;++gaps;LogGap("helper-route",e.what());}catch(...){helperToken=0;++gaps;LogGap("helper-route","unknown");}return previous;
}
void EndHelper(uint64_t previous) noexcept {helperToken=previous;}
uint64_t BeforeFile(void* path,uint64_t offset,bool asynchronous) noexcept {
  if(!enabled)return 0;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  if(sharedInputsEnabled)return 0;
#endif
  uint64_t selectedToken=0;std::pair<uint64_t,std::pair<std::string,uint64_t>> inspection;bool started=false;
  try{auto physical=String(path);auto record=helperToken?registry.BindFile(helperToken,physical,offset):registry.File(physical,offset);++fileEvents;selectedToken=record.token;
    if(!record.token){auto n=++unknownFiles;if(n<=16)Log("[DEMAND-PROBE-INPUT-UNKNOWN] path=%s offset=%llu async=%d payloadBytesRead=0",physical.c_str(),offset,int(asynchronous));return 0;}
    if(record.candidate==Q::Candidate::No){++unrelatedFiles;return record.token;}
    if(record.candidate==Q::Candidate::Unknown)return record.token;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
    // Early dependency preparation owns this transaction, including failure.
    // A late file callback must never replace it with a mesh-only fallback.
    {std::lock_guard<std::mutex> lock(mutex);if(preparedInputs.count(record.token))return record.token;}
#endif
    struct Permit{bool held;Permit():held(++inspectors<=2){if(!held)--inspectors;}~Permit(){if(held)--inspectors;}} permit;
    if(!permit.held){++gaps;Log("[DEMAND-NATIVE-FALLBACK] token=%llu reason=inspection-budget originalInputPreserved=1",record.token);return record.token;}
    std::shared_ptr<Manifest> state;
    {std::lock_guard<std::mutex> lock(mutex);auto found=scopes.find(record.scope);if(found!=scopes.end())state=found->second.lock();
      inspection={record.token,{Q::Name(physical),offset}};
      if(!state||!inspected.insert(inspection).second)return record.token;started=true;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
      preparedInputs.emplace(record.token,std::make_shared<PreparedInput>());
#endif
    }
    ++candidateFiles;auto begin=std::chrono::steady_clock::now();auto sourceFile=std::make_shared<R::File>(std::filesystem::u8path(physical),offset);R::Limits limits;limits.blockBytes=8*1024*1024;limits.metadataBytes=8*1024*1024;limits.fieldBytes=4*1024*1024;limits.cacheBytes=1024*1024;limits.readBytes=8*1024*1024;
    R::Reader reader(sourceFile->Size(),[sourceFile](size_t at,unsigned char* out,size_t n){sourceFile->ReadAt(at,out,n);},limits);
    size_t bindings=0,refs=0,hits=0;std::vector<std::pair<std::string,int64_t>> references;std::set<std::pair<std::string,int64_t>> bound;
    for(const auto& member:reader.directory.members){if(!(member.flags&4))continue;auto layout=reader.Layout(member);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
      if(record.candidate==Q::Candidate::Target){auto names=reader.Assets(member,layout);auto hashes=reader.HashAssets(member,layout);
        for(const auto& binding:state->bindings){if(binding.bundle!=record.bundle)continue;const auto& target=state->catalog->targets[binding.target];
          const EiemNativeInput::Asset* selected=nullptr;auto native=hashes.find(binding.asset);if(native!=hashes.end()&&native->second.classId==43)selected=&native->second;
          if(!selected)for(const auto& asset:names)if(asset.classId==43&&asset.path==Q::Name(target.source.path)&&asset.asset==target.source.asset){selected=&asset;break;}
          if(selected){bound.insert({Q::Name(selected->cab),selected->pathId});++bindings;Log("[DEMAND-PROBE-MESH-IDENTITY] token=%llu logical=%s asset=%s nativeKey=%016llX cab=%s pathId=%lld beforeDeserialize=1",record.token,target.source.path.c_str(),target.source.asset.c_str(),binding.asset,selected->cab.c_str(),selected->pathId);}
        }
      }
#endif
      for(auto id:layout.order){const auto& type=layout.types.at(layout.objects.at(id).type);if(type.classId!=137&&type.classId!=33)continue;
        auto fields=reader.Fields(member,layout,id,{"m_Mesh"});const auto& p=fields.at("m_Mesh");auto index=Integer(Child(type,p,"m_FileID"));auto meshId=int64_t(Integer(Child(type,p,"m_PathID")));Require(index<=layout.externals.size(),"candidate Mesh reference external invalid");
        if(meshId)references.push_back({Q::Name(index?layout.externals[size_t(index)-1]:member.name),meshId});++refs;
      }
    }
    sourceFile->VerifyStable();
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
    PrepareReplacement(record.token,record.scope,reader,sourceFile,state);
#endif
    {std::lock_guard<std::mutex> lock(mutex);if(!registry.Get(record.token).token){inspected.erase(inspection);return 0;}
      auto& known=meshes[record.scope];auto& owned=tokenMeshes[record.token];owned.first=record.scope;
      for(const auto& identity:bound)if(owned.second.insert(identity).second)++known[identity];
      for(const auto& ref:references)hits+=known.count(ref);}
    exactBindings+=bindings;exactReferences+=hits;
    readBytes+=reader.stats.encodedBytes;decodedBytes+=reader.stats.inflatedBytes;
    auto micros=uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-begin).count());inspectMicros+=micros;
    auto maximum=maxInspectMicros.load();while(maximum<micros&&!maxInspectMicros.compare_exchange_weak(maximum,micros)){}
    Log("[DEMAND-PROBE-INPUT] token=%llu bundle=%016llX path=%s offset=%llu async=%d inputBytes=%zu readBytes=%zu decodedBytes=%zu decodedBlocks=%zu totalBlocks=%zu boundMeshes=%zu rendererRefs=%zu exactRefs=%zu inspectMs=%.3f beforeNativeBundleCall=1",record.token,record.bundle,physical.c_str(),offset,int(asynchronous),reader.header.bytes,reader.stats.encodedBytes,reader.stats.inflatedBytes,reader.stats.inflatedBlocks,reader.directory.blocks.size(),bindings,refs,hits,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count());return record.token;
  }catch(const std::exception& e){++gaps;Log("[DEMAND-PROBE-GAP] phase=before-input reason=%s",e.what());
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
    if(started){
      auto failure=std::current_exception();bool deterministic=false;
      try{std::rethrow_exception(failure);}catch(const R::InspectionBudgetExceeded&){deterministic=true;}catch(...){}
      PublishPrepared(selectedToken,{},true,failure);
      if(!deterministic){std::lock_guard<std::mutex> lock(mutex);inspected.erase(inspection);preparedInputs.erase(selectedToken);}
    }
#else
    if(started){std::lock_guard<std::mutex> lock(mutex);inspected.erase(inspection);}
#endif
    return selectedToken;}
}
void Submitted(uint64_t token,void* result,bool asynchronous) noexcept {
  if(!enabled||!token||!result)return;
  try{auto record=registry.Get(token);if(record.candidate!=Q::Candidate::Yes&&record.candidate!=Q::Candidate::Target)return;
    auto weak=Ref::Make(result,true);std::lock_guard<std::mutex> lock(mutex);auto& map=asynchronous?requests:bundles;
    for(auto it=map.begin();it!=map.end();)if(!it->second.weak.Get())it=map.erase(it);else ++it;
    auto scope=scopes.find(record.scope);auto lease=scope==scopes.end()?nullptr:scope->second.lock();
    if(map.size()<8192)map[result]={std::move(weak),token,std::chrono::steady_clock::now(),std::move(lease)};else {++gaps;LogGap("bundle-submit-track","request map capacity exceeded");}
  }catch(const std::exception& e){++gaps;LogGap("bundle-submit-track",e.what());}catch(...){++gaps;LogGap("bundle-submit-track","unknown");}
}
bool SubmitCurrentHelper(uint32_t crc,bool asynchronous,void*& result) noexcept {
  result=nullptr;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  const auto token=helperToken;
  if(!enabled||!token||sharedInputsEnabled)return false;
  try{
    if(!SubmitPrepared(token,crc,asynchronous,result)||!result){result=nullptr;return false;}
    Submitted(token,result,asynchronous);
    Log("[DEMAND-NATIVE-HELPER-SUBMIT] token=%llu async=%d nativeResult=%p gameHelperOwnsRequest=1",token,int(asynchronous),result);
    return true;
  }catch(const std::exception& error){
    result=nullptr;++gaps;
    Log("[DEMAND-NATIVE-FALLBACK] token=%llu reason=helper-submit:%s originalInputPreserved=1",token,error.what());
  }catch(...){
    result=nullptr;++gaps;
    Log("[DEMAND-NATIVE-FALLBACK] token=%llu reason=helper-submit-unknown originalInputPreserved=1",token);
  }
#else
  (void)crc;(void)asynchronous;
#endif
  return false;
}
void Completed(void* request,void* bundle) noexcept {
  if(!enabled||!bundle)return;uint64_t token=0;auto started=std::chrono::steady_clock::time_point{};{std::lock_guard<std::mutex> lock(mutex);auto found=requests.find(request);if(found!=requests.end()&&found->second.weak.Get()==request){token=found->second.token;started=found->second.submittedAt;requests.erase(found);}}
  if(token){if(started.time_since_epoch().count())LogTiming(token,"bundle-async-complete",std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count(),"async=1");Submitted(token,bundle,false);Log("[DEMAND-PROBE-BUNDLE-COMPLETE] token=%llu bundle=%p",token,bundle);}
}
uint64_t AssetBeginning(void* bundle,uint64_t hash,void* label,const char* kind) noexcept {
  if(!enabled)return 0;try{++assetEvents;uint64_t token=0;{std::lock_guard<std::mutex> lock(mutex);auto found=bundles.find(bundle);if(found!=bundles.end()&&found->second.weak.Get()==bundle)token=found->second.token;}
    auto record=registry.Get(token);if(!record.token){if(assetEvents<=16)Log("[DEMAND-PROBE-ASSET-UNKNOWN] boundary=%s bundle=%p hash=%016llX",kind,bundle,hash);return 0;}
    if((record.candidate==Q::Candidate::Yes||record.candidate==Q::Candidate::Target)&&++candidateAssetEvents<=256)Log("[DEMAND-PROBE-ASSET-BEGIN] token=%llu boundary=%s hash=%016llX name=%s beforeNativeAssetCall=1 bundleAlreadyLoaded=1",token,kind,hash,label?String(label).c_str():"<hash>");
    return record.token;
  }catch(const std::exception& e){++gaps;LogGap("asset-begin",e.what());}catch(...){++gaps;LogGap("asset-begin","unknown");}return 0;
}
uint64_t AssetToken(void* bundle) {
  std::lock_guard<std::mutex> lock(mutex);auto found=bundles.find(bundle);return found!=bundles.end()&&found->second.weak.Get()==bundle?found->second.token:0;
}
void AssetSubmitted(void* bundle,void* result,bool asynchronous) noexcept {
  if(!enabled||!result)return;try{auto token=AssetToken(bundle);if(!token)return;
    if(asynchronous){auto weak=Ref::Make(result,true);std::lock_guard<std::mutex> lock(mutex);auto record=registry.Get(token);auto scope=scopes.find(record.scope);
      auto lease=scope==scopes.end()?nullptr:scope->second.lock();
      if(requests.size()<8192)requests[result]={std::move(weak),token,std::chrono::steady_clock::now(),std::move(lease)};else {++gaps;LogGap("asset-submit-track","request map capacity exceeded");}}
    else {if(++candidateAssetCompletions<=256)Log("[DEMAND-PROBE-ASSET-COMPLETE] token=%llu async=0 object=%p",token,result);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
      FullResourceReload::ObservePrefabSource(result);
      VerifyAsset(token,result);
#endif
    }
  }catch(const std::exception& e){++gaps;LogGap("asset-submit-track",e.what());}catch(...){++gaps;LogGap("asset-submit-track","unknown");}
}
void AssetCompleted(void* request,void* object) noexcept {
  if(!enabled||!object)return;try{uint64_t token=0;auto started=std::chrono::steady_clock::time_point{};{std::lock_guard<std::mutex> lock(mutex);auto found=requests.find(request);
    if(found!=requests.end()&&found->second.weak.Get()==request){token=found->second.token;started=found->second.submittedAt;if(++candidateAssetCompletions<=256)Log("[DEMAND-PROBE-ASSET-COMPLETE] token=%llu async=1 request=%p object=%p",token,request,object);requests.erase(found);}}
    if(token&&started.time_since_epoch().count())LogTiming(token,"asset-async-complete",std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count(),"async=1");
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
    if(token){FullResourceReload::ObservePrefabSource(object);VerifyAsset(token,object);}
#endif
  }catch(const std::exception& e){++gaps;LogGap("asset-complete",e.what());}catch(...){++gaps;LogGap("asset-complete","unknown");}
}
using HashFn=void*(*)(void*,int64_t,void*);using StringFn=void*(*)(void*,void*,void*);using Getter=void*(*)(void*);
HashFn hashAsset=nullptr,hashAsync=nullptr;StringFn stringAsset=nullptr,stringAsync=nullptr;Getter bundleGetter=nullptr,assetGetter=nullptr;
void* HashAsset(void* self,int64_t hash,void* type){auto token=AssetBeginning(self,uint64_t(hash),nullptr,"hash-sync");auto begin=std::chrono::steady_clock::now();auto result=hashAsset(self,hash,type);if(token)LogTiming(token,"asset-call-return",ElapsedMs(begin),"async=0 lookup=hash");AssetSubmitted(self,result,false);return result;}
void* HashAsync(void* self,int64_t hash,void* type){auto token=AssetBeginning(self,uint64_t(hash),nullptr,"hash-async");auto begin=std::chrono::steady_clock::now();auto result=hashAsync(self,hash,type);if(token)LogTiming(token,"asset-call-return",ElapsedMs(begin),"async=1 lookup=hash");AssetSubmitted(self,result,true);return result;}
void* StringAsset(void* self,void* name,void* type){auto token=AssetBeginning(self,0,name,"string-sync");auto begin=std::chrono::steady_clock::now();auto result=stringAsset(self,name,type);if(token)LogTiming(token,"asset-call-return",ElapsedMs(begin),"async=0 lookup=string");AssetSubmitted(self,result,false);return result;}
void* StringAsync(void* self,void* name,void* type){auto token=AssetBeginning(self,0,name,"string-async");auto begin=std::chrono::steady_clock::now();auto result=stringAsync(self,name,type);if(token)LogTiming(token,"asset-call-return",ElapsedMs(begin),"async=1 lookup=string");AssetSubmitted(self,result,true);return result;}
void* BundleGetter(void* self){auto bundle=bundleGetter(self);Completed(self,bundle);return bundle;}
void* AssetGetter(void* self){auto result=assetGetter(self);AssetCompleted(self,result);return result;}
using NativeFileFn=void*(*)(void*,uint32_t,uint64_t);
NativeFileFn nativeFile=nullptr,nativeFileAsync=nullptr;
void* FileResult(void* path,uint32_t crc,uint64_t offset,bool asynchronous){auto routeBegin=std::chrono::steady_clock::now();auto token=BeforeFile(path,offset,asynchronous);void* result=nullptr;bool handled=false;
  auto record=token?registry.Get(token):Q::Record{};bool timed=record.token&&(record.candidate==Q::Candidate::Yes||record.candidate==Q::Candidate::Target);
  if(timed)LogTiming(token,"file-route-ready",ElapsedMs(routeBegin),asynchronous?"async=1":"async=0");
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  try{handled=SubmitPrepared(token,crc,asynchronous,result);if(handled&&!result){handled=false;Log("[DEMAND-NATIVE-FALLBACK] token=%llu reason=replacement-loader-returned-null originalInputPreserved=1",token);}}
  catch(const std::exception& e){handled=false;result=nullptr;++gaps;Log("[DEMAND-NATIVE-FALLBACK] token=%llu reason=%s originalInputPreserved=1",token,e.what());}
#endif
  if(!handled){if(timed)LogTiming(token,"native-file-call-enter",0.0,asynchronous?"async=1 passthrough=1":"async=0 passthrough=1");auto nativeBegin=std::chrono::steady_clock::now();result=(asynchronous?nativeFileAsync:nativeFile)(path,crc,offset);if(timed)LogTiming(token,"native-file-call-return",ElapsedMs(nativeBegin),asynchronous?"async=1 passthrough=1":"async=0 passthrough=1");}
  if(timed)LogTiming(token,"file-route-return",ElapsedMs(routeBegin),handled?"replacement=1":"replacement=0");Submitted(token,result,asynchronous);return result;
}
void* NativeFile(void* path,uint32_t crc,uint64_t offset){return FileResult(path,crc,offset,false);}
void* NativeFileAsync(void* path,uint32_t crc,uint64_t offset){return FileResult(path,crc,offset,true);}
void Report(int frame) noexcept {
  if(!enabled||frame%300)return;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  PumpSharedRetirements();
#endif
  try{std::lock_guard<std::mutex> lock(mutex);PruneLocked();}catch(const std::exception& e){++gaps;LogGap("periodic-prune",e.what());}catch(...){++gaps;LogGap("periodic-prune","unknown");}
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  ReportShared(frame);
  Log("[DEMAND-NATIVE-STATS] frame=%d submissions=%llu authorPayloadBytes=%llu gaps=%llu nativeObjectsCreatedByEff=0",frame,replacementSubmissions.load(),authorPayloadBytes.load(),gaps.load());
#endif
  Log("[DEMAND-TIMING-STATS] frame=%d emitted=%llu dropped=%llu gapLogs=%u gapCount=%llu eventLimit=%llu",frame,timingEvents.load()-timingDropped.load(),timingDropped.load(),gapLogs.load(),gaps.load(),timingEventLimit);
  Log("[DEMAND-PROBE-STATS] frame=%d fileEvents=%llu unassociated=%llu unrelated=%llu inspected=%llu meshBindings=%llu exactRendererRefs=%llu assetEvents=%llu gaps=%llu liveRoutes=%zu vfsEvents=%llu matchedVfs=%llu readBytes=%llu decodedBytes=%llu inspectMs=%.3f maxInspectMs=%.3f nativeObjectsCreatedByEff=0",frame,fileEvents.load(),unknownFiles.load(),unrelatedFiles.load(),candidateFiles.load(),exactBindings.load(),exactReferences.load(),assetEvents.load(),gaps.load(),registry.Size(),vfsEvents.load(),matchedVfs.load(),readBytes.load(),decodedBytes.load(),inspectMicros.load()/1000.0,maxInspectMicros.load()/1000.0);
}
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
void RefreshGenerationDelta(InstalledGeneration& next,const InstalledGeneration* previous){
  next.dissolveShaders.clear();
  for(const auto& row:next.authors)EiemMaterialSwitch::CollectDissolveShaders(row.second->package,next.dissolveShaders);
  next.comparedWith=previous?previous->serial:0;
  next.delta=EiemDemandGenerationDiff::Compare(previous?previous->snapshot:EiemDemandGenerationDiff::Snapshot{},next.snapshot);
  if(previous&&(previous->dissolveShaders!=next.dissolveShaders||
                !EiemMaterialSwitch::SameTargets(previous->observedMeshTargets,next.observedMeshTargets))){
    const auto update=[&](const auto& source){
      for(const auto& [mod,author]:source.authors)for(const auto& [target,parts]:author->materialSwitches){
        if(previous->dissolveShaders==next.dissolveShaders&&
           previous->observedMeshTargets.count(target)==next.observedMeshTargets.count(target))continue;
        next.delta.targets.emplace(target.path,target.asset);
        next.delta.changed=true;
      }
    };
    update(*previous);update(next);
  }
  if(previous&&next.appearance!=previous->appearance){
    const auto changes=[&](const InstalledGeneration& source){
      for(const auto& target:source.targets){
        const bool before=EiemCharacterMods::AllowsBase(previous->appearance,target.source,target.mod);
        const bool after=EiemCharacterMods::AllowsBase(next.appearance,target.source,target.mod);
        auto author=source.authors.find(target.mod);
        if(before!=after&&author!=source.authors.end()&&EiemCharacterMods::ReplacesAppearance(
            author->second->package,author->second->package.rules.at(target.rule))){
          next.delta.targets.emplace(target.source.path,target.source.asset);
          next.delta.targetDeclarationsChanged=true;
          next.delta.changed=true;
        }
      }
    };
    changes(next);changes(*previous);
  }
  next.deltaBundles.clear();next.deltaRoutes.clear();
  auto retainRoutes=[&](const auto& targets){
    for(const auto& target:targets)if(!target.bundle.empty()&&next.delta.targets.count({target.source.path,target.source.asset})){
      next.deltaBundles.insert(target.bundle);next.deltaRoutes[target.source].insert(target.bundle);
    }
  };
  retainRoutes(next.targets);if(previous)retainRoutes(previous->targets);
  RetainRestorationTargets(next,previous);
}
void ApplyAppearance(InstalledGeneration& next){
  next.appearance.clear();
  if(!next.appearanceChoices.empty())
    next.appearance=EiemCharacterMods::Available(EiemCharacterMods::Build(*next.packages),*next.packages,next.appearanceChoices);
  next.targets=next.declaredTargets;
  if(next.appearance.empty())return;
  next.targets.erase(std::remove_if(next.targets.begin(),next.targets.end(),[&](const auto& target){
    const auto& package=next.authors.at(target.mod)->package;
    return !EiemCharacterMods::AllowsTarget(next.appearance,target.source,package,package.rules.at(target.rule));
  }),next.targets.end());
}
std::shared_ptr<const InstalledGeneration> BuildInstalledGeneration(
    const std::shared_ptr<const std::vector<Package>>& expectedPackages={},unsigned textureMaxSize=0,
    const EiemCharacterMods::Choices& choices={},bool legacyLuaPanels=false){
  auto begin=std::chrono::steady_clock::now();std::map<std::string,std::shared_ptr<N::Author>> next;auto graph=std::make_shared<std::vector<Package>>();std::vector<EiemMeshTargetDirectory::Target> selected;
  EiemDemandGenerationDiff::Snapshot snapshot;
  auto previous=std::atomic_load(&installedGeneration);
  for(const auto& root:DiscoverModRoots()){
    std::string mod=root.filename().u8string();
    try{
      auto catalog=std::make_shared<EiemDemandAuthorResources::Catalog>(root,textureMaxSize,Log);
      auto author=std::make_shared<N::Author>(std::move(catalog));author->InstallInstance();mod=author->package.id;author->package.root=root;
      if(!legacyLuaPanels)author->package.customGui={};
      EiemDemandGenerationDiff::Mod fingerprint;fingerprint.root=author->catalog->Root().generic_u8string();
      fingerprint.files=author->catalog->FileFingerprints();
      fingerprint.resourceDeclarations=author->catalog->ResourceDeclarations();
      fingerprint.resourceDeclarations+=EiemMaterialSwitch::Topology(author->package);
      auto modTargets=author->catalog->Targets();
      for(auto& target:modTargets)target.mod=mod;
      for(const auto& rule:author->package.rules)for(const auto& target:rule.second.targets){
        EiemDemandGenerationDiff::Target diff;diff.rule=rule.first;diff.lod=target.first;diff.path=target.second.path;diff.asset=target.second.asset;diff.parts.insert(rule.second.parts.begin(),rule.second.parts.end());diff.skip=rule.second.skip;fingerprint.targets.insert(std::move(diff));
      }
      // Control-only F10 keeps existing game owners. Transfer their activity
      // lease, while resource/target changes wait for the new native owners.
      if(previous){auto old=previous->authors.find(mod);auto stamp=previous->snapshot.find(mod);
        if(old!=previous->authors.end())author->catalog->ReuseAnimationPayloads(*old->second->catalog);
        if(old!=previous->authors.end()&&stamp!=previous->snapshot.end()&&stamp->second.resourceDeclarations==fingerprint.resourceDeclarations&&stamp->second.targets==fingerprint.targets){
          auto before=stamp->second.files,after=fingerprint.files;before.erase("mod.ini");after.erase("mod.ini");
          if(before==after)author->catalog->ShareAnimationActivity(*old->second->catalog);
        }}
      Require(!next.count(mod),"duplicate native Mod id");
      next.emplace(mod,author);graph->push_back(author->package);
      selected.insert(selected.end(),std::make_move_iterator(modTargets.begin()),std::make_move_iterator(modTargets.end()));
      snapshot.emplace(mod,std::move(fingerprint));
    }catch(const std::exception& error){
      bool retained=false;if(previous)for(const auto& old:previous->authors)if(old.second->catalog->Root()==std::filesystem::weakly_canonical(root)){
        auto stamp=previous->snapshot.at(old.first);for(const auto& file:stamp.files)if(file.first!="mod.ini")Require(EiemDemandGenerationDiff::FileFingerprint(root/std::filesystem::u8path(file.first))==file.second,"invalid edited Mod also changed resource files; previous generation retained");
        stamp.files["mod.ini"]=EiemDemandGenerationDiff::FileFingerprint(root/"mod.ini");auto author=std::make_shared<N::Author>(*old.second);author->package.loadError=error.what();
        if(!legacyLuaPanels)author->package.customGui={};
        Require(!next.count(old.first),"duplicate native Mod id while retaining invalid edit");next.emplace(old.first,author);graph->push_back(author->package);snapshot.emplace(old.first,std::move(stamp));
        auto targets=author->catalog->Targets();for(auto& target:targets)target.mod=old.first;selected.insert(selected.end(),targets.begin(),targets.end());retained=true;
        Log("[DEMAND-AUTHOR-MOD-RETAIN] mod=%s root=%s reason=%s previousDeclarationsRetained=1",old.first.c_str(),root.u8string().c_str(),error.what());break;
      }
      if(retained)continue;
      Log("[DEMAND-AUTHOR-MOD-SKIP] mod=%s root=%s reason=%s otherModsContinue=1",mod.c_str(),root.u8string().c_str(),error.what());
    }
  }
  auto result=std::make_shared<InstalledGeneration>();result->serial=++installedGenerationSerial;result->legacyLuaPanels=legacyLuaPanels;result->authors=std::move(next);result->targets=std::move(selected);result->packages=graph;result->snapshot=std::move(snapshot);
  if(expectedPackages){
    std::set<std::string> expectedIds;
    for(const auto& package:*expectedPackages){
      expectedIds.insert(package.id);auto found=result->authors.find(package.id);
      try{
        Require(found!=result->authors.end()&&found->second->catalog->Root()==std::filesystem::canonical(package.root),
          "F10 demand candidate Mod identity/root differs: "+package.id);
        const auto& actual=found->second->package.rules;
        Require(actual.size()==package.rules.size(),"F10 demand candidate target count differs: "+package.id);
        auto sameTargets=[](const auto& a,const auto& b){if(a.size()!=b.size())return false;auto left=a.begin(),right=b.begin();
          for(;left!=a.end();++left,++right)if(left->first!=right->first||left->second.path!=right->second.path||left->second.asset!=right->second.asset)return false;
          return true;};
        for(const auto& rule:package.rules){auto row=actual.find(rule.first);Require(row!=actual.end()&&row->second.parts==rule.second.parts&&
          sameTargets(row->second.targets,rule.second.targets)&&row->second.skip==rule.second.skip,
          "F10 demand candidate target declaration differs: "+package.id+"/"+rule.first);}
      }catch(const std::exception& error){
        Log("[DEMAND-AUTHOR-MOD-SKIP] mod=%s reason=%s otherModsContinue=1",package.id.c_str(),error.what());
        result->authors.erase(package.id);
        result->targets.erase(std::remove_if(result->targets.begin(),result->targets.end(),[&](const auto& row){return row.mod==package.id;}),result->targets.end());
        result->snapshot.erase(package.id);
      }
    }
    for(auto it=result->authors.begin();it!=result->authors.end();)if(!expectedIds.count(it->first)&&!it->second->package.rules.empty()){
      Log("[DEMAND-AUTHOR-MOD-SKIP] mod=%s reason=target-Mod-not-in-compiled-generation otherModsContinue=1",it->first.c_str());
      result->targets.erase(std::remove_if(result->targets.begin(),result->targets.end(),[&](const auto& row){return row.mod==it->first;}),result->targets.end());
      result->snapshot.erase(it->first);it=result->authors.erase(it);
    }else ++it;
    auto runtime=std::make_shared<std::vector<Package>>();
    for(const auto& package:*expectedPackages)if(result->authors.count(package.id)){
      runtime->push_back(package);
      if(!legacyLuaPanels)runtime->back().customGui={};
    }
    result->packages=runtime;
  }
  auto standalone=std::make_shared<std::vector<Package>>();
  for(const auto& row:result->authors)if(row.second->catalog->Standalone())standalone->push_back(row.second->package);
  result->standalone=standalone;
  if(expectedPackages)result->packages=std::make_shared<std::vector<Package>>(*result->packages);
  else {auto runtime=std::make_shared<std::vector<Package>>();for(const auto& row:result->authors)
    if(!row.second->catalog->Standalone())runtime->push_back(row.second->package);
    result->packages=runtime;}
  result->declaredTargets=std::move(result->targets);
  result->appearanceChoices=choices;
  ApplyAppearance(*result);
  // Attachments observe the game's existing Meshes. They are deliberately
  // separate from Replace targets: no author Mesh carrier or versioned native
  // input is created merely to prove an attachment's logical identity.
  for(const auto& author:result->authors)for(const auto& row:author.second->package.effects){const auto& effect=row.second;
    if(IsGamePrefabReplacement(effect))continue;
    if(!effect.targetPath.empty()&&!effect.targetAsset.empty())result->observedMeshTargets.insert({effect.targetPath,effect.targetAsset});
    for(const auto& lod:effect.lodTargets)result->observedMeshTargets.insert({lod.path,lod.asset});
  }
  RefreshGenerationDelta(*result,previous.get());
  Log("[DEMAND-AUTHOR-DECLARATIONS] generation=%llu mods=%zu targets=%zu ms=%.3f meshTextureEffectPayloadBytes=0 compiledInputsRead=0 consumerPfbEnumeration=0",
    (unsigned long long)result->serial,graph->size(),result->targets.size(),std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count());
  Log("[DEMAND-GENERATION-DIFF] generation=%llu changed=%d packages=%zu added=%zu removed=%zu modified=%zu affectedTargets=%zu resourcePayloadBytesRead=0",
    (unsigned long long)result->serial,int(result->delta.changed),result->delta.packages.size(),result->delta.addedPackages.size(),result->delta.removedPackages.size(),result->delta.modifiedPackages.size(),result->delta.targets.size());
  return result;
}
bool InstalledGenerationFilesUnchanged(const InstalledGeneration& value){
  try{
    for(const auto& mod:value.snapshot){auto author=value.authors.find(mod.first);if(author==value.authors.end())return false;
      for(const auto& file:mod.second.files){
        auto path=author->second->catalog->Root()/std::filesystem::u8path(file.first);
        if(EiemDemandGenerationDiff::FileFingerprint(path)!=file.second)return false;
      }
    }
    return true;
  }catch(...){return false;}
}
bool SameTargetDeclarations(const InstalledGeneration& a,const InstalledGeneration& b){
  auto signature=[](const InstalledGeneration& value){std::vector<std::string> rows;rows.reserve(value.targets.size());
    for(const auto& target:value.targets){std::string row=target.mod+"\n"+target.rule+"\n"+target.source.path+"\n"+target.source.asset+"\n"+std::to_string(target.lod)+"\n"+(target.skip?"1":"0");
      for(const auto& part:target.partIds)row+="\n"+part;rows.push_back(std::move(row));}
    std::sort(rows.begin(),rows.end());return rows;};
  return signature(a)==signature(b);
}
std::shared_ptr<const InstalledGeneration> PrepareInstalledGeneration(
    const std::shared_ptr<const std::vector<Package>>& expectedPackages){
  auto current=CurrentInstalledGeneration();
  const auto config=settings.Get();
  return BuildInstalledGeneration(expectedPackages,config.modTextureMaxSize,current?current->appearanceChoices:EiemCharacterMods::Choices{},config.legacyLuaPanels);
}
std::shared_ptr<const InstalledGeneration> PrepareInstalledGeneration(unsigned textureMaxSize){
  auto current=CurrentInstalledGeneration();
  return BuildInstalledGeneration({},textureMaxSize,current?current->appearanceChoices:EiemCharacterMods::Choices{},settings.Get().legacyLuaPanels);
}
std::shared_ptr<const InstalledGeneration> PrepareHiddenGeneration(EiemCharacterMods::Choices choices){
  auto next=std::make_shared<InstalledGeneration>();next->serial=++installedGenerationSerial;
  next->packages=next->standalone=std::make_shared<const std::vector<Package>>();
  auto current=CurrentInstalledGeneration();
  next->appearanceChoices=std::move(choices);
  RefreshGenerationDelta(*next,current.get());
  return next;
}
std::shared_ptr<const InstalledGeneration> CurrentInstalledGeneration(){return std::atomic_load(&installedGeneration);}
void PublishInstalledGeneration(std::shared_ptr<const InstalledGeneration> next) noexcept {
  if(next)std::atomic_store(&installedGeneration,std::move(next));
}
std::shared_ptr<const std::vector<Package>> StandalonePackages(const std::shared_ptr<const InstalledGeneration>& value){return value?value->standalone:nullptr;}
std::shared_ptr<const std::vector<Package>> ReadInstalledPackages(const EiemGlobalConfig& config){
  EiemCharacterMods::Choices choices;
  try{choices=EiemCharacterMods::ReadChoices(gameDirectory/"plugin"/"eff_appearance.ini");}
  catch(const std::exception& error){Log("[EFF-APPEARANCE] settings=%s",error.what());}
  auto next=BuildInstalledGeneration({},config.modTextureMaxSize,choices,config.legacyLuaPanels);
  RuntimeControls::panel.PublishAppearance(std::make_shared<const EiemCharacterMods::Choices>(next->appearance));
  auto packages=next->packages;PublishInstalledGeneration(std::move(next));return packages;
}
#endif
void ReadInstalledTargets(){auto begin=std::chrono::steady_clock::now();size_t mods=0;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  auto current=std::atomic_load(&installedGeneration);if(!current){ReadInstalledPackages(settings.Get());current=std::atomic_load(&installedGeneration);}Require(bool(current),"format 3 runtime generation is absent");mods=current->packages->size();
  const auto& selectedTargets=current->targets;
#else
  targets.clear();for(const auto& root:DiscoverModRoots()){auto rows=EiemMeshTargetDirectory::Read(root);targets.insert(targets.end(),rows.begin(),rows.end());++mods;}
  const auto& selectedTargets=targets;
#endif
  std::vector<EiemTargetModPrecedence::Claim> claims;claims.reserve(selectedTargets.size());for(const auto& target:selectedTargets)claims.push_back({{target.source.path,target.source.asset},target.mod});
  auto selection=EiemTargetModPrecedence::Resolve(claims);
  Log("[DEMAND-PROBE-DECLARATIONS] mods=%zu targets=%zu overlappingTargets=%zu overlapPolicy=combine-parts-mod-id-last-fields ms=%.3f authorPayloadBytes=0 compiledInputsRead=0 consumerPfbEnumeration=0",mods,selectedTargets.size(),selection.overlappingTargets,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count());}
void Install(void** assemblies,size_t count){try{
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  Require(NativeBundle::enabled&&NativeBundle::viewCallbacksReady,"demand native acceptance stream lifecycle bindings absent");
#endif
  Require(StartupDependencies::enabled&&FullResourceReload::enabled,"creation-before probe requires directory/loader metadata");auto klass=FindClass("Beyond.ManifestBinary","RuntimeManifestBinary",assemblies,count);void* iterator=nullptr;
  while(auto method=il2cpp_class_get_methods(klass,&iterator)){if(strcmp(il2cpp_method_get_name(method),"TryGetAssetInfoFromPath")||il2cpp_method_get_param_count(method)!=2)continue;
    auto first=StartupDependencies::TypeName(il2cpp_method_get_param(method,0));if(first!="System.UInt64"&&first!="System.Int64")continue;
    Require(!api.lookup&&il2cpp_type_is_byref(il2cpp_method_get_param(method,1)),"demand directory lookup ABI differs");api.lookup=method;api.packClass=il2cpp_class_from_type(il2cpp_method_get_param(method,1));}
  Require(api.lookup&&api.packClass,"demand directory lookup absent");api.packSize=StartupDependencies::ValueSize(api.packClass);
  auto field=StartupDependencies::Field(api.packClass,"bundleData");auto bundleClass=il2cpp_class_from_type(il2cpp_field_get_type(field));
  api.bundleOffset=StartupDependencies::ValueOffset(api.packClass,"bundleData",StartupDependencies::ValueSize(bundleClass))+StartupDependencies::ValueOffset(bundleClass,"hashName",8);
  field=StartupDependencies::Field(api.packClass,"assetData");auto assetClass=il2cpp_class_from_type(il2cpp_field_get_type(field));
  api.assetOffset=StartupDependencies::ValueOffset(api.packClass,"assetData",StartupDependencies::ValueSize(assetClass))+StartupDependencies::ValueOffset(assetClass,"pathHashHead",8);
  Require(api.bundleOffset+8<=api.packSize&&api.assetOffset+8<=api.packSize,"demand directory pack range differs");
  auto pack=StartupDependencies::TypeName(il2cpp_class_get_type(api.packClass))+"&";
  api.subLookup=FullResourceReload::Method(klass,"TryGetAssetInfoFromPath",{"System.String",pack.c_str(),"System.String"},"System.Boolean",false);
  auto assetProxy=FindClass("","AssetProxy",assemblies,count);Require(assetProxy,"demand Prefab AssetProxy class absent");
  api.proxyInfo=FullResourceReload::Method(assetProxy,"GetAssetInfo",{},StartupDependencies::TypeName(il2cpp_class_get_type(api.packClass)).c_str(),false);
  api.assetPath=FullResourceReload::Method(api.packClass,"get_assetPath",{},"System.String",false);
  auto bundle=FindClass("UnityEngine","AssetBundle",assemblies,count);auto request=FindClass("UnityEngine","AssetBundleCreateRequest",assemblies,count);auto assetRequest=FindClass("UnityEngine","AssetBundleRequest",assemblies,count);
  auto hook=[&](void* type,const char* method,std::initializer_list<const char*> args,const char* result,const char* icall,void* detour,void** original,bool isStatic=false){Require(Exact(type,method,args,result,isStatic),std::string("demand native ABI absent: ")+method);Require(LoadingObservation::Hook(icall,detour,original),std::string("demand native hook absent: ")+method);};
  hook(bundle,"LoadAssetByHash_Internal",{"System.Int64","System.Type"},"UnityEngine.Object","UnityEngine.AssetBundle::LoadAssetByHash_Internal(System.Int64,System.Type)",(void*)HashAsset,(void**)&hashAsset);
  hook(bundle,"LoadAsset_Internal",{"System.String","System.Type"},"UnityEngine.Object","UnityEngine.AssetBundle::LoadAsset_Internal(System.String,System.Type)",(void*)StringAsset,(void**)&stringAsset);
  hook(bundle,"LoadAssetAsyncByHash_Internal",{"System.Int64","System.Type"},"UnityEngine.AssetBundleRequest","UnityEngine.AssetBundle::LoadAssetAsyncByHash_Internal(System.Int64,System.Type)",(void*)HashAsync,(void**)&hashAsync);
  hook(bundle,"LoadAssetAsync_Internal",{"System.String","System.Type"},"UnityEngine.AssetBundleRequest","UnityEngine.AssetBundle::LoadAssetAsync_Internal(System.String,System.Type)",(void*)StringAsync,(void**)&stringAsync);
  hook(request,"get_assetBundle",{},"UnityEngine.AssetBundle","UnityEngine.AssetBundleCreateRequest::get_assetBundle()",(void*)BundleGetter,(void**)&bundleGetter);
  hook(assetRequest,"GetResult",{},"UnityEngine.Object","UnityEngine.AssetBundleRequest::GetResult()",(void*)AssetGetter,(void**)&assetGetter);
  hook(bundle,"LoadFromFile_Internal",{"System.String","System.UInt32","System.UInt64"},"UnityEngine.AssetBundle","UnityEngine.AssetBundle::LoadFromFile_Internal(System.String,System.UInt32,System.UInt64)",(void*)NativeFile,(void**)&nativeFile,true);
  hook(bundle,"LoadFromFileAsync_Internal",{"System.String","System.UInt32","System.UInt64"},"UnityEngine.AssetBundleCreateRequest","UnityEngine.AssetBundle::LoadFromFileAsync_Internal(System.String,System.UInt32,System.UInt64)",(void*)NativeFileAsync,(void**)&nativeFileAsync,true);
  enabled=true;Log("[DEMAND-PROBE-READY] beforeNativeBundle=1 beforeNativeAsset=1 partialBlockReader=1 compiledBackendDisabled=1 nativeObjectsCreatedByEff=0");
  Log("[DEMAND-TIMING-BUDGET] detailed=%d eventLimit=%llu gapLimit=64 matchedVfsBeginLimit=128 candidateAssetLimit=256 phase=route-submit-async-completion-asset-call",int(settings.Get().detailedDiagnostics),timingEventLimit);
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  ReadInstalledTargets();InstallSharedInputs(assemblies,count);
  Log("[DEMAND-NATIVE-READY] targets=declarationDriven carrier=originalCabAndPathId consumerBones=creationBefore nativeDeserializerOwnsCreation=1 materialOverrides=shared-native-dependencies effects=lazy-native-inputs controls=author-declarations f10=immutable-generation");
#endif
 }catch(const std::exception& e){enabled=false;Log("[DEMAND-PROBE-GAP] phase=bind reason=%s",e.what());}}
} // namespace DemandLoadingProbe

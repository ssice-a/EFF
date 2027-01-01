#pragma once
#include "eiem_demand_author_resources.h"
#include "eiem_composed_package.h"
#include "eiem_renderer_input_builder.h"
#include "eiem_native_edit_transaction.h"
#include "eiem_native_preload_closure.h"
#include "eiem_author_controls_ini.h"
#include "eiem_material_switch_plan.h"

// Byte plans for one actual native input. Geometry stays in author file
// ranges; only current metadata, preload tables and instance bindings change.
namespace EiemDemandNativeAssembly {
using namespace EiemNativeInput;
namespace A=EiemDemandAuthorResources;namespace R=EiemNativeRandomAccess;
namespace G=EiemNativeObjectGraft;namespace P=EiemNativeSerializedSplice;
inline std::vector<EiemPhysicsInput::Document> ComposePhysicsDocuments(
    std::vector<std::pair<std::string,EiemPhysicsInput::Document>>& loaded,const std::set<Identity>& relevant) {
  std::vector<EiemPhysicsInput::Document> result;
  for(auto& owned:loaded){const auto& mod=owned.first;auto document=std::move(owned.second);
    for(auto it=document.groups.begin();it!=document.groups.end();){
      for(auto target=it->targets.begin();target!=it->targets.end();)if(!relevant.count(*target))target=it->targets.erase(target);else ++target;
      if(it->targets.empty())it=document.groups.erase(it);else ++it;
    }
    if(document.groups.empty())continue;
    const auto prefix=EiemComposedPackage::Prefix(mod);document.id=prefix+document.id;
    if(!document.animationSkeleton.empty())document.animationSkeleton=prefix+document.animationSkeleton;
    std::map<std::string,std::string> colliderIds,templateIds;
    std::map<std::string,EiemPhysicsInput::Template> templates;
    for(auto& row:document.templates){auto name=prefix+row.first;templateIds.emplace(row.first,name);row.second.cab=name;templates.emplace(name,std::move(row.second));}
    document.templates=std::move(templates);
    std::map<std::string,EiemPhysicsInput::Collider> colliders;
    for(auto& row:document.colliders){auto name=prefix+row.first;colliderIds.emplace(row.first,name);row.second.id=name;row.second.cab=templateIds.at(row.second.cab);colliders.emplace(name,std::move(row.second));}
    document.colliders=std::move(colliders);
    for(auto& group:document.groups){group.id=prefix+group.id;group.cab=templateIds.at(group.cab);for(auto& collider:group.colliders)collider=colliderIds.at(collider);}
    for(auto& group:document.groups){
      decltype(group.meshParts) parts;
      for(auto& [part,points]:group.meshParts)parts.emplace(prefix+part,std::move(points));
      group.meshParts=std::move(parts);
    }
    result.push_back(std::move(document));
  }
  return result;
}
struct Author {
  std::shared_ptr<A::Catalog> catalog;
  std::vector<std::shared_ptr<A::Catalog>> catalogs;
  std::map<std::filesystem::path,std::string> catalogInstances;
  Package package;
  std::map<std::string,EiemMeshBindingMetadata::Mesh> bindings;
  std::map<std::string,std::string> markers;
  std::map<std::string,std::pair<std::shared_ptr<A::Catalog>,std::string>> meshSources;
  std::map<std::string,std::pair<std::shared_ptr<A::Catalog>,std::string>> materialSources;
  std::map<Identity,EiemMaterialSwitch::Assembly> materialSwitches;
  EiemCharacterMods::Choices appearance;
  explicit Author(std::shared_ptr<A::Catalog> input):catalog(std::move(input)) {
    catalogs.push_back(catalog);const auto& directory=catalog->Directory();package.id=directory.mod;package.root=catalog->Root();
    for(const auto& asset:directory.meshes){
      package.parts[asset.part].mesh=asset.part;package.parts[asset.part].material=asset.material;
      package.parts[asset.part].materialSlot=asset.materialSlot;
      const auto& part=catalog->PartDeclaration(asset.part);
      package.parts[asset.part].afterimage=part.afterimage;
      package.parts[asset.part].additive=part.additive;
      package.parts[asset.part].gameSkeleton=part.gameSkeleton;
      package.parts[asset.part].sourceShapes=part.sourceShapes;
      package.parts[asset.part].materialScope=part.materialScope;
      package.parts[asset.part].materialBindings=part.materialBindings;
      package.meshes[asset.part]={asset.file,asset.vertices,asset.indices,asset.bones,asset.shapes,asset.skeleton};
      package.resources.emplace(asset.file,std::make_shared<const Resource>());
      meshSources.emplace(asset.part,std::make_pair(catalog,asset.part));
    }
    for(const auto& [id,part]:catalog->Parts())if(part.mesh.empty()){
      auto& binding=package.parts[id];
      binding.additive=true;
      binding.gameSkeleton=part.gameSkeleton;
      binding.sourceShapes=part.sourceShapes;
    }
    for(const auto& material:directory.materials){auto& value=package.materials[material.id];value.source=material.source;value.resource=material.file;value.hasTextureOverrides=!material.textures.empty();
      package.resources.emplace(value.resource,std::make_shared<const Resource>());materialSources.emplace(material.id,std::make_pair(catalog,material.id));}
    for(const auto& rule:directory.rules){package.rules[rule.id]={rule.parts,rule.targets,rule.skip};
      for(const auto& target:rule.targets)Require(package.targetIndex.emplace(target.second,rule.id).second,"native target belongs to multiple rules");}
    EiemAuthorControlMetadata::Apply(directory.runtime,package);catalog->BindEffects(package);
    for(const auto& [target,id]:package.targetIndex){
      const auto& rule=package.rules.at(id);
      if(auto group=EiemMaterialSwitch::Plan(package,rule,target))
        materialSwitches.emplace(target,EiemMaterialSwitch::AssemblyFor(*group));
    }
    package.customGui=catalog->CustomGui();
    package.functional=catalog->Functional();
    package.requiresMods=catalog->Manifest().requiresMods;
    catalogInstances[catalog->Root()]=package.id;
  }
  void InstallInstance(){EiemComposedPackage::AssignInstalledIdentity(package);catalogInstances[catalog->Root()]=package.id;}
private:
  Author()=default;
public:
  static std::shared_ptr<Author> Compose(const std::vector<std::shared_ptr<Author>>& authors,
                                         const EiemCharacterMods::Choices& appearance={}) {
    Require(!authors.empty(),"native author composition is empty");auto result=std::shared_ptr<Author>(new Author());
    std::vector<Package> packages;packages.reserve(authors.size());for(const auto& author:authors)packages.push_back(author->package);
    // Material payloads are immutable native assets. Their content-addressed
    // CABs can be shared while each Renderer/Part keeps its explicit mapping.
    result->package=EiemComposedPackage::Compose(packages,true,false,appearance);result->catalog=authors.front()->catalog;
    result->appearance=appearance;result->catalogs.reserve(authors.size());
    for(const auto& author:authors){const auto& mod=author->package.id;const auto prefix=EiemComposedPackage::Prefix(mod);
      result->catalogs.push_back(author->catalog);
      result->catalogInstances.insert(author->catalogInstances.begin(),author->catalogInstances.end());
      for(const auto& [target,group]:author->materialSwitches){
        auto rule=result->package.targetIndex.find(target);
        if(rule==result->package.targetIndex.end())continue;
        const auto& active=result->package.rules.at(rule->second);
        if(active.skip)continue;
        const auto primary=std::find_if(active.parts.begin(),active.parts.end(),[&](const auto& part){
          return EiemMaterialSwitch::ReplacesSource(result->package.parts.at(part));
        });
        if(primary==active.parts.end()||*primary!=prefix+group.primary)continue;
        EiemMaterialSwitch::Assembly composed{*primary,{}};
        for(const auto& part:group.parts)composed.parts.insert(prefix+part);
        if(size_t(std::count_if(active.parts.begin(),active.parts.end(),[&](const auto& part){
          return composed.parts.count(part)!=0;
        }))==composed.parts.size())result->materialSwitches.emplace(target,std::move(composed));
      }
      for(const auto& source:author->materialSources)result->materialSources.emplace(prefix+source.first,source.second);
      for(const auto& source:author->meshSources){auto part=prefix+source.first;
        Require(result->package.meshes.count(part),"composed native Mesh part is absent");
        result->meshSources.emplace(part,source.second);}
    }
    return result;
  }
  void ApplyMeshMetadata(const std::string& part,const A::D::MeshAsset& data){
    auto& declaration=package.meshes.at(part);declaration.vertices=data.vertices;
    declaration.indices=data.indices;declaration.bones=data.bones;
    declaration.shapes=data.shapes;bindings[declaration.resource]=data.binding;
    markers[part]=data.marker;
  }
  std::shared_ptr<const A::Mesh> GetMesh(const std::string& part,A::MeshReadBatch* batch=nullptr) {
    const auto& source=meshSources.at(part);auto asset=source.first->GetMesh(source.second,batch);
    ApplyMeshMetadata(part,asset->declaration);return asset;
  }
  std::shared_ptr<const A::Material> GetMaterial(const std::string& material,const A::TextureResolver& resolve={})const {
    const auto& source=materialSources.at(material);return source.first->GetMaterial(source.second,resolve);
  }
  void CollectUnresolvedDdsTextures(const std::string& material,std::vector<std::shared_ptr<const A::Texture>>& out)const {
    auto it=materialSources.find(material);
    if(it!=materialSources.end()&&it->second.first)it->second.first->CollectUnresolvedDdsTextures(it->second.second,out);
  }
  std::vector<EiemPhysicsInput::Document> PhysicsDocuments(const std::set<Identity>& relevant)const {
    std::vector<std::pair<std::string,EiemPhysicsInput::Document>> loaded;
    for(const auto& source:catalogs){
      const auto& mod=catalogInstances.at(source->Root());
      std::set<Identity> filtered;
      if(!appearance.empty())for(const auto& target:relevant){
        if(EiemCharacterMods::AllowsBase(appearance,target,mod)){filtered.insert(target);continue;}
        const auto& rule=package.rules.at(package.targetIndex.at(target));
        if(std::any_of(rule.parts.begin(),rule.parts.end(),[&](const auto& part){
          return package.parts.at(part).additive&&package.partOwners.at(part).first==mod;
        }))filtered.insert(target);
      }
      const auto& selected=appearance.empty()?relevant:filtered;
      for(const auto& input:source->GetPhysics(selected)){
        auto document=input->document;
        if(!appearance.empty())for(auto& group:document.groups)
          for(auto it=group.targets.begin();it!=group.targets.end();)
            if(!selected.count(*it))it=group.targets.erase(it);else ++it;
        loaded.emplace_back(mod,std::move(document));
      }
    }
    return ComposePhysicsDocuments(loaded,relevant);
  }
};
inline void EnsureStagedMeshMetadata(Author& author,const std::vector<BuiltMeshPart>& parts,
    const RendererTargetMatches& matches) {
  std::set<Identity> relevant;
  for(const auto& consumer:matches.consumers)
    relevant.insert(matches.identities.at(CanonicalSerializedAssetReference(consumer.mesh)));
  std::set<std::string> checked;
  for(const auto& part:parts){
    if(!relevant.count(part.target)||!checked.insert(part.part).second)continue;
    const auto& declaration=author.package.meshes.at(author.package.parts.at(part.part).mesh);
    if(author.bindings.count(declaration.resource)&&author.markers.count(part.part))continue;
    const auto& source=author.meshSources.at(part.part);
    if(auto data=source.first->StagedMetadata(source.second))author.ApplyMeshMetadata(part.part,*data);
    else author.GetMesh(part.part);
  }
}
struct Carrier {
  P::Plan plan;
  std::vector<BuiltMeshPart> parts;
  size_t changedObjects=0,addedObjects=0;
};
inline Carrier StageCarrier(EiemNativeEditTransaction::Member& transaction,R::Reader& reader,size_t memberIndex,
    Author& author,const AssetIndex& targets) {
  const auto& member=reader.directory.members.at(memberIndex);const auto& layout=transaction.SourceLayout();Carrier result;
  Require(member.name==transaction.Cab(),"native carrier transaction belongs to another member");
  std::map<int64_t,P::RangePayload> changed;std::vector<P::AddedRanges> added;
  NativePreloadExpansion expansion;
  // Only prefetch parts this matched member is actually about to consume.
  // Do not use the dependency closure, disabled rules or unrelated Mods.
  std::vector<const AssetIndex::value_type*> selectedTargets;
  for(const auto& target:targets){
    const auto& asset=target.second;
    if(asset.cab==member.name&&layout.objects.count(asset.pathId)&&author.package.targetIndex.count(target.first))
      selectedTargets.push_back(&target);
  }
  A::MeshReadBatch batch;
  for(const auto* entry:selectedTargets){
    if(batch.Full())break;
    const auto& object=layout.objects.at(entry->second.pathId);
    Require(layout.types.at(object.type).classId==43,"native carrier target class differs");
    const auto& rule=author.package.rules.at(author.package.targetIndex.at(entry->first));
    if(selectedTargets.size()==1&&rule.parts.size()<2)break;
    for(const auto& part:rule.parts){
      if(batch.Full())break;
      if(author.package.parts.at(part).mesh.empty())continue;
      const auto& source=author.meshSources.at(part);
      source.first->PlanMeshRead(source.second,batch);
    }
  }
  batch.Start();
  for(const auto* selectedTarget:selectedTargets){
    const auto& target=*selectedTarget;
    const auto selected=author.package.targetIndex.find(target.first);
    const auto& asset=target.second;
    const auto& object=layout.objects.at(asset.pathId);const auto& type=layout.types.at(object.type);Require(type.classId==43,"native carrier target class differs");
    const auto& rule=author.package.rules.at(selected->second);if(rule.parts.empty())continue;
    const auto hasMesh=[&](const auto& part){return !author.package.parts.at(part).mesh.empty();};
    if(std::none_of(rule.parts.begin(),rule.parts.end(),hasMesh))continue;
    std::vector<uint32_t> sourceHashes;
    unsigned sourceSubMeshes = 0;
    std::set<std::string> carrierFields;
    for (size_t n : type.nodes[0].children) {
      const auto& fname = type.nodes[n].name;
      if (fname == "m_BoneNameHashes" || fname == "m_SubMeshes") carrierFields.insert(fname);
    }
    if (!carrierFields.empty()) {
      auto fields = reader.Fields(member, layout, asset.pathId, carrierFields);
      if (auto it = fields.find("m_BoneNameHashes"); it != fields.end()) sourceHashes = BoneHashes(type, it->second);
      if (auto it = fields.find("m_SubMeshes"); it != fields.end()) sourceSubMeshes = unsigned(ConstArray(type, it->second).count);
    }
    const auto replacement=std::find_if(rule.parts.begin(),rule.parts.end(),
      [&](const auto& part){return hasMesh(part)&&!author.package.parts.at(part).additive;});
    auto resourceOf=[&](const auto& part){return author.package.meshes.at(author.package.parts.at(part).mesh).resource;};
    const auto sourceResource=replacement==rule.parts.end()?std::string():resourceOf(*replacement);
    std::map<std::string,int64_t> meshIds;
    for(const auto& part:rule.parts){
      if(!hasMesh(part))continue;
      auto mesh=author.GetMesh(part,&batch);
      auto [entry,inserted]=meshIds.try_emplace(resourceOf(part),0);
      auto& id=entry->second;
      if(inserted){
        const bool replacesSource=entry->first==sourceResource;
        std::set<std::string> fields(mesh->declaration.fields.begin(),mesh->declaration.fields.end());
        std::map<std::string,Value> overrides;
        if(replacesSource){
          // NPC PostModel construction finds the source Renderer by Mesh.name.
          // The consumer carries the EFF part identity in its own hierarchy.
          fields.erase("m_Name");
        }else{
          auto node=std::find_if(type.nodes[0].children.begin(),type.nodes[0].children.end(),[&](size_t n){return type.nodes[n].name=="m_Name";});
          Require(node!=type.nodes[0].children.end(),"current Mesh name field absent");
          auto marker=EmptyValue(type,*node);
          SetString(type,marker,RuntimePartName(author.package,part,target.first));
          overrides.emplace("m_Name",std::move(marker));
        }
        auto payload=G::Compose(reader,memberIndex,layout,asset.pathId,mesh->object,fields,overrides);
        id=replacesSource?asset.pathId:AllocateMeshId(member.name,author.package,target.first,part);
        if(replacesSource){
          Require(changed.emplace(id,std::move(payload)).second,"native Mesh replacement aliases another target");
        }else{
          Require(!transaction.Layout().objects.count(id),"native Mesh added identity collides");
          added.push_back({id,object.type,std::move(payload)});
          expansion[{member.name,asset.pathId}].push_back({member.name,id});
        }
      }
      result.parts.push_back({target.first,selected->second,part,member.name,asset.pathId,id,mesh->declaration.vertices,mesh->declaration.indices,sourceHashes,sourceSubMeshes});
    }
  }
  if(changed.empty()&&added.empty())return result;
  auto output=transaction.Layout();std::set<NativeReference> covered;
  if(!expansion.empty())for(auto id:output.order){const auto& type=output.types.at(output.objects.at(id).type);if(type.classId!=142)continue;
    auto bundle=transaction.Object(id);if(ExpandNativePreloads(type,bundle,output,member.name,expansion,covered)){
      auto bytes=std::make_shared<const Bytes>(EncodeValue(type,bundle));changed[id].pieces.push_back({0,bytes->size(),bytes,{}});}}
  Require(covered.size()==expansion.size(),"native Mesh carrier absent from preload closure");
  result.changedObjects=changed.size();result.addedObjects=added.size();transaction.StageRanges(output,std::move(changed),std::move(added));return result;
}
inline Carrier PrepareCarrier(R::Reader& reader,size_t memberIndex,const SerializedLayout& layout,
    Author& author,const AssetIndex& targets) {
  EiemNativeEditTransaction::Member transaction(reader,memberIndex,layout);
  auto result=StageCarrier(transaction,reader,memberIndex,author,targets);result.plan=transaction.Commit();return result;
}
struct Consumer {P::Plan plan;RendererInputBuild result;size_t physicsDocuments=0;};
inline RendererTargetMatches MatchConsumers(EiemNativeEditTransaction::Member& transaction,
    const Author& author,const AssetIndex& targets) {
  return MatchRendererTargets(transaction.Layout(),transaction.Cab(),author.package,targets,
    [&](int64_t id,const std::set<std::string>& fields){return transaction.Project(id,fields);});
}
using MaterialSwitchNeedsOutgoing=std::function<bool(const Author&,const EiemMaterialSwitch::Assembly&)>;
using MatchMaterial=std::function<bool(const NativeReference&,const std::set<Identity>&)>;
inline EiemMaterialSwitch::Consumers MaterialSwitchConsumers(EiemNativeEditTransaction::Member& transaction,
    const Author& author,const RendererTargetMatches& matches,const std::set<Identity>& effectTargets={},
    const MaterialSwitchNeedsOutgoing& needsOutgoing={},const MatchMaterial& matchMaterial={}) {
  EiemMaterialSwitch::Consumers result;
  std::set<Identity> relevant;
  for(const auto& consumer:matches.consumers){
    const auto& target=matches.identities.at(CanonicalSerializedAssetReference(consumer.mesh));
    const auto plan=author.materialSwitches.find(target);
    if(plan==author.materialSwitches.end()||effectTargets.count(target))continue;
    const auto& layout=transaction.Layout();
    const auto& type=layout.types.at(layout.objects.at(consumer.renderer).type);
    const auto& part=author.package.parts.at(plan->second.primary);
    if(!author.package.meshes.at(part.mesh).shapes.empty())continue;
    const auto projected=transaction.Project(consumer.renderer,{"m_CastShadows","m_Materials"});
    const auto* shadows=EiemAuthorMaterialEdits::Find(type,projected,"m_CastShadows");
    constexpr unsigned shadowsOnly=3;
    if(shadows&&Integer(*shadows)==shadowsOnly)continue;
    const auto slots=RendererMaterialSlots(type,projected,layout,transaction.Cab());
    const auto slot=SourceRendererMaterial(slots,part.materialSlot);
    if(!slot.second)continue;
    if(const auto* allowed=EiemMaterialSwitch::SourceMaterials(part,target);
       allowed&&(!matchMaterial||!matchMaterial(slot,*allowed)))continue;
    relevant.insert(target);
    result.emplace(consumer.renderer,EiemMaterialSwitch::Consumer{&plan->second});
  }
  if(result.empty())return result;
  std::set<Identity> clothTargets;
  for(const auto& doc:author.PhysicsDocuments(relevant))
    for(const auto& group:doc.groups)if(group.MeshCloth())
      clothTargets.insert(group.targets.begin(),group.targets.end());
  for(const auto& consumer:matches.consumers){
    auto found=result.find(consumer.renderer);
    if(found==result.end())continue;
    const auto& target=matches.identities.at(CanonicalSerializedAssetReference(consumer.mesh));
    if(clothTargets.count(target))result.erase(found);
    else if(needsOutgoing)found->second.outgoing=needsOutgoing(author,*found->second.group);
  }
  return result;
}
inline Consumer StageConsumer(EiemNativeEditTransaction::Member& transaction,
    const Author& author,const AssetIndex& targets,const std::vector<BuiltMeshPart>& parts,
    const RendererMaterialReferences* materials=nullptr,const MaterialPreloadIndex* materialClosures=nullptr,
    const RendererTargetMatches* matchedTargets=nullptr,
    const EiemMaterialSwitch::Consumers* switches=nullptr,uint64_t switchScope=0,
    const std::function<void(const char*,double)>& cost={},
    const std::set<RendererMaterialKey>* lazyMaterialParts=nullptr) {
  const auto& cab=transaction.Cab();Consumer result;
  RendererTargetMatches local;
  if(!matchedTargets){local=MatchConsumers(transaction,author,targets);matchedTargets=&local;}
  const auto& consumers=matchedTargets->consumers;
  const auto& identities=matchedTargets->identities;
  if(consumers.empty()){
    result.result.changedObjects=transaction.ChangedObjects();
    result.result.addedObjects=transaction.AddedObjects();
    return result;
  }
  std::set<Identity> relevant;for(const auto& consumer:consumers)relevant.insert(identities.at(CanonicalSerializedAssetReference(consumer.mesh)));
  auto documents=author.PhysicsDocuments(relevant);result.physicsDocuments=documents.size();
  EiemPhysicsInput::SkeletonUses skeletons;
  for(const auto& consumer:consumers){
    const auto& target=identities.at(CanonicalSerializedAssetReference(consumer.mesh));
    const auto& rule=author.package.rules.at(author.package.targetIndex.at(target));
    if(consumer.filter)continue;
    for(const auto& part:rule.parts){
      if(switches)if(const auto merged=switches->find(consumer.renderer);
        merged!=switches->end()&&merged->second.Replaces(part))continue;
      const auto& declaration=author.package.parts.at(part);
      if(declaration.mesh.empty())continue;
      const auto& mesh=author.package.meshes.at(declaration.mesh);
      if(mesh.skeleton.empty()||mesh.bones.empty())continue;
      const auto& source=author.meshSources.at(part);
      auto skeleton=source.first->GetSkeleton(mesh.skeleton);
      if(std::any_of(skeleton->nodes.begin(),skeleton->nodes.end(),[](const auto& node){return !node.source;}))
        skeletons[consumer.renderer].push_back({EiemComposedPackage::Prefix(author.catalogInstances.at(source.first->Root()))+mesh.skeleton,
                                               part,std::move(skeleton),&mesh.bones,declaration.additive});
    }
  }
  AuthorBoneSlots authorBoneSlots;
  AuthorRigRoots authorRigRoots;
  const auto hasCloth=[&](bool mesh){
    return std::any_of(documents.begin(),documents.end(),[&](const auto& doc){
      return std::any_of(doc.groups.begin(),doc.groups.end(),[&](const auto& group){return group.MeshCloth()==mesh;});
    });
  };
  if(hasCloth(false)||!skeletons.empty()){
    const auto start=std::chrono::steady_clock::now();
    EiemPhysicsInput::MemberBuilder builder(transaction.Layout(),cab,author.package,targets,documents,
      [&](int64_t id,const std::set<std::string>& fields){return transaction.Project(id,fields);},[&](int64_t id){return transaction.Object(id);},&relevant);
    builder.SetSkeletonUses(skeletons);
    builder.SetRetargetPalettes(consumers,parts);
    Require(builder.Build(nullptr,nullptr,&consumers).empty(),"native skeleton assembly returned a complete member");
    authorBoneSlots=builder.TakeAuthorBoneSlots();
    authorRigRoots=builder.TakeAuthorRigRoots();
    transaction.Stage(builder.OutputLayout(),builder.TakeChanges(),builder.TakeAdded(),builder.AddedTypes(),builder.AddedScripts());
    if(cost)cost("consumer-physics",std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
  }
  RendererMemberBuilder builder(transaction.Layout(),cab,author.package,targets,parts,
    [&](int64_t id,const std::set<std::string>& fields){return transaction.Project(id,fields);},
    [&](int64_t id){return transaction.Object(id);});
  builder.SetCost(cost);
  builder.SetAuthorMetadata(author.bindings);
  builder.SetAuthorBoneSlots(authorBoneSlots);
  builder.SetAuthorRigRoots(authorRigRoots);
  if(materials)builder.SetMaterialReferences(*materials);else builder.UseSourceMaterials();
  if(materialClosures)builder.SetMaterialClosures(*materialClosures);
  if(switches)builder.SetMaterialSwitches(*switches,switchScope);
  if(lazyMaterialParts&&!lazyMaterialParts->empty())builder.SetLazyMaterialParts(*lazyMaterialParts,switchScope);
  // Physics adds auxiliary components and bones without changing consumer Mesh references.
  result.result=builder.Build(nullptr,nullptr,matchedTargets);transaction.Stage(builder.OutputLayout(),builder.TakeChanges(),builder.TakeAdded());
  if(!result.result.parts.empty()&&hasCloth(true)){
    EiemPhysicsInput::MemberBuilder cloth(transaction.Layout(),cab,author.package,targets,documents,
      [&](int64_t id,const std::set<std::string>& fields){return transaction.Project(id,fields);},
      [&](int64_t id){return transaction.Object(id);},&relevant);
    Require(cloth.Build(nullptr,nullptr,nullptr,&result.result.parts).empty(),"native MeshCloth assembly returned a complete member");
    transaction.Stage(cloth.OutputLayout(),cloth.TakeChanges(),cloth.TakeAdded(),cloth.AddedTypes(),cloth.AddedScripts());
  }
  result.result.changedObjects=transaction.ChangedObjects();result.result.addedObjects=transaction.AddedObjects();return result;
}
inline Consumer PrepareConsumer(R::Reader& reader,size_t memberIndex,const SerializedLayout& layout,
    const Author& author,const AssetIndex& targets,const std::vector<BuiltMeshPart>& parts,
    const RendererMaterialReferences* materials=nullptr,const MaterialPreloadIndex* materialClosures=nullptr) {
  EiemNativeEditTransaction::Member transaction(reader,memberIndex,layout);
  auto result=StageConsumer(transaction,author,targets,parts,materials,materialClosures);result.plan=transaction.Commit();return result;
}
} // namespace EiemDemandNativeAssembly

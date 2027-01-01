#define NOMINMAX
#include "../../src/eiem_character_mods.h"
#include "../../src/eiem_demand_author_resources.h"
#include "../../src/eiem_demand_material_assembly.h"
#include "../../src/eiem_demand_shared_graph.h"
#include "../../src/eiem_demand_texture_build.h"
#include "../../src/eiem_native_generation_identity.h"
#include "../../src/eiem_runtime_shape_identity.h"
#include "../../src/eiem_shape_animation_player.h"
#include "../../src/eiem_effect_relocation.h"
#include <fstream>
#include <iostream>
#include <cstring>

using namespace EiemDirectory;
namespace D=EiemRuntimeAuthorDirectory;
namespace M=EiemAuthorResourceMetadata;
namespace F=EiemAuthorResourceFile;
namespace A=EiemDemandAuthorResources;
namespace R=EiemNativeRandomAccess;
namespace Native=EiemDemandNativeAssembly;
namespace MatAsm=EiemDemandMaterialAssembly;

static EiemNativeStandaloneInput::Input DummyMaterialInput(const EiemDemandAuthorResources::Material& material){
  auto bytes=Bytes(material.declaration.id.begin(),material.declaration.id.end());auto digest=Sha(bytes.data(),bytes.size());
  auto token=Hex(digest.data(),digest.size());EiemNativeStandaloneInput::Input input;
  input.cab="CAB-"+token.substr(0,32);input.bundle="eff/"+token+".ab";input.path="assets/eff/"+token;
  input.asset={input.cab,1};auto literal=std::make_shared<const Bytes>(Bytes{1});
  input.view=std::make_shared<const EiemInputSpanView::View>(
    std::vector<EiemInputSpanView::Span>{{EiemInputSpanView::literalSource,0,literal->size(),literal}},
    std::vector<size_t>{},EiemInputSpanView::ReadRange{});
  return input;
}
static EiemNativeStandaloneInput::Input DummyMaterialInput(const std::string& cab,int64_t pathId,const Bytes& bytes){
  EiemNativeStandaloneInput::Input input;input.cab=cab;input.bundle="eff/shared.ab";input.path="assets/eff/shared";
  input.asset={cab,pathId};auto literal=std::make_shared<const Bytes>(bytes);
  input.view=std::make_shared<const EiemInputSpanView::View>(
    std::vector<EiemInputSpanView::Span>{{EiemInputSpanView::literalSource,0,literal->size(),literal}},
    std::vector<size_t>{},EiemInputSpanView::ReadRange{});
  return input;
}

static void Save(const std::filesystem::path& path,const Bytes& bytes){
  std::filesystem::create_directories(path.parent_path());
  std::ofstream output(path,std::ios::binary|std::ios::trunc);
  Require(bool(output),"smoke resource output open failed");
  output.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
  Require(bool(output),"smoke resource output write failed");
}
static void SaveText(const std::filesystem::path& path,const std::string& value){
  std::filesystem::create_directories(path.parent_path());
  std::ofstream output(path,std::ios::binary|std::ios::trunc);
  output<<value;Require(bool(output),"smoke Mod INI output failed");
}
#if defined(EIEM_LOAD_PERF)
static uint64_t NativeReadBytes(){
  const auto& counters=EiemLoadPerformance::counters[EiemLoadPerformance::NativeRead];
  return counters[0].bytes.load(std::memory_order_relaxed)+counters[1].bytes.load(std::memory_order_relaxed);
}
static uint64_t SnapshotBytes(){
  return EiemLoadPerformance::counters[EiemLoadPerformance::AuthorSnapshot][1].bytes.load(std::memory_order_relaxed);
}
#endif
static void CheckCatalogLeavesLargeUnmatchedPayloadUnread(const std::filesystem::path& root){
  auto ddsPath=root/"artist/albedo-final.dds";
  const auto original=Read(ddsPath);
  auto padded=original;padded.resize(original.size()+32*1024*1024,0x5a);Save(ddsPath,padded);
  const auto before=NativeReadBytes();
  try{
    A::Catalog catalog(root);
    Require(catalog.OpenMeshes()==0&&catalog.OpenMaterials()==0&&catalog.OpenTextures()==0&&
      catalog.OpenPhysics()==0&&catalog.OpenSkeletons()==0,
      "building the target Catalog opened an unmatched author payload");
  }catch(...){Save(ddsPath,original);throw;}
  const auto readBytes=NativeReadBytes()-before;
  Save(ddsPath,original);
  Require(readBytes<256*1024,
    "building the target Catalog read a large unmatched DDS payload: bytes="+std::to_string(readBytes));
  std::cout<<"PASS target Catalog reads declarations/metadata only and leaves a 32 MiB unmatched DDS payload unread"
    <<" catalogNativeReadBytes="<<readBytes<<"\n";
}
template<class F> static bool Fails(F&& action){try{action();return false;}catch(const std::exception&){return true;}}
static void PutU32(Bytes& bytes,uint32_t value){for(unsigned i=0;i<4;++i)bytes.push_back(static_cast<unsigned char>(value>>(i*8)));}
static void PutI32(Bytes& bytes,int32_t value){PutU32(bytes,static_cast<uint32_t>(value));}
static void PutF32(Bytes& bytes,float value){uint32_t bits=0;std::memcpy(&bits,&value,sizeof(bits));PutU32(bytes,bits);}
static void PutString16(Bytes& bytes,const std::string& value){Require(!value.empty()&&value.size()<=65535,"smoke animation string invalid");bytes.push_back(static_cast<unsigned char>(value.size()));bytes.push_back(static_cast<unsigned char>(value.size()>>8));bytes.insert(bytes.end(),value.begin(),value.end());}

static int SmokeStagedMeshMetadata(const std::filesystem::path& root){
  auto catalog=std::make_shared<A::Catalog>(root);const auto& directory=catalog->Directory();
  Require(!directory.meshes.empty(),"metadata regression Mod has no Mesh resources");
  auto source=std::make_shared<Native::Author>(catalog);
  auto carrier=Native::Author::Compose({source});
  auto part=EiemComposedPackage::Name(directory.mod,"PartS_actor_chen_cloth_01_lod0_1.001");
  const auto& targets=carrier->package.targetIndex;
  const auto& rules=carrier->package.rules;
  auto target=std::find_if(targets.begin(),targets.end(),
    [&](const auto& entry){
      const auto& parts=rules.at(entry.second).parts;
      return std::find(parts.begin(),parts.end(),part)!=parts.end();
    });
  if(target==targets.end()){
    const auto hasMesh=[&](const auto& id){return !carrier->package.parts.at(id).mesh.empty();};
    target=std::find_if(targets.begin(),targets.end(),[&](const auto& entry){
      const auto& parts=rules.at(entry.second).parts;
      return std::any_of(parts.begin(),parts.end(),hasMesh);
    });
    Require(target!=targets.end(),"metadata regression Mod has no Mesh replacement target");
    const auto& parts=rules.at(target->second).parts;
    part=*std::find_if(parts.begin(),parts.end(),hasMesh);
  }
  auto carrierMesh=carrier->GetMesh(part);
  EiemNativeInput::BuiltMeshPart staged;
  staged.target=target->first;staged.rule=target->second;staged.part=part;
  const auto resource=carrier->package.meshes.at(part).resource;
  Require(carrier->bindings.count(resource)&&carrier->markers.count(part),
    "carrier request did not register the selected Mesh metadata");
  auto consumer=Native::Author::Compose({source});
  Require(consumer->bindings.empty()&&consumer->markers.empty(),
    "new consumer composition unexpectedly retained carrier-local metadata");
  EiemNativeInput::RendererTargetMatches matches;
  const EiemNativeInput::NativeReference nativeMesh{"cab-metadata-fixture",1};
  matches.identities.emplace(EiemNativeInput::CanonicalSerializedAssetReference(nativeMesh),staged.target);
  Native::EnsureStagedMeshMetadata(*consumer,{staged},matches);
  Require(consumer->bindings.empty()&&consumer->markers.empty(),
    "consumer request restored staged Mesh metadata without a matching renderer");
  matches.consumers.push_back({2,0,nativeMesh});
  Native::EnsureStagedMeshMetadata(*consumer,{staged},matches);
  Require(consumer->bindings.count(resource)&&consumer->markers.at(part)==carrierMesh->declaration.marker&&
    catalog->OpenMeshes()==1,
    "consumer request did not restore only the staged Mesh metadata from the shared catalog");
  const auto marker=carrierMesh->declaration.marker;
  const auto hashes=carrierMesh->declaration.binding.hashes;
  carrierMesh.reset();catalog->TrimUnusedAssetCaches();
  Require(!catalog->OpenMeshes(),"carrier lease was not released");
  auto later=Native::Author::Compose({source});
  Native::EnsureStagedMeshMetadata(*later,{staged},matches);
  Require(!catalog->OpenMeshes()&&later->markers.at(part)==marker&&
    later->bindings.at(resource).hashes==hashes,
    "trimmed metadata did not reproduce the carrier binding");
  std::cout<<"PASS staged Mesh metadata restored across request compositions mod="<<directory.mod
    <<" part="<<part<<" openMeshResources="<<catalog->OpenMeshes()<<"\n";
  return 0;
}

static int SmokeRealMod(const std::filesystem::path& root){
  auto begin=std::chrono::steady_clock::now();auto catalog=std::make_shared<A::Catalog>(root);const auto& directory=catalog->Directory();
  Require(catalog->OpenMeshes()==0&&catalog->OpenMaterials()==0&&catalog->OpenTextures()==0&&
    catalog->OpenPhysics()==0&&catalog->OpenSkeletons()==0,
    "format 3 startup opened a native resource payload");
  Native::Author controlAuthor(catalog);const auto published=controlAuthor.package;
  if(directory.meshes.empty()){
    Require(!published.shapeAnimations.empty(),"real Mod has neither Mesh resources nor animation clips");
    Require(std::any_of(published.parts.begin(),published.parts.end(),[](const auto& row){
      return row.second.additive&&!row.second.gameSkeleton.empty();
    }),"real animation-only Mod has no game rig binding");
  }else Require(!directory.materials.empty()&&!directory.textures.empty(),
    "real format 3 Mod lacks Material/Texture resources");
  EiemShapeAnimation::Player animation;
  animation.Prepare(published);
  Require(catalog->OpenAnimationSamples()==0,"real Mod eagerly decoded animation samples");
  for(const auto& row:published.shapeAnimations){
    const auto& clip=row.second;
    if(!clip.sampleSource)continue;
    animation.Play(clip);
    Require(catalog->OpenAnimationSamples()==0,"unmatched real animation decoded samples");
    auto owner=catalog->AcquireAnimationOwner();
    Require(clip.SamplesActive(),"matched real animation has no owner");
    const auto* data=animation.Samples(clip);
    Require(data&&catalog->OpenAnimationSamples()==1,"matched real animation failed to decode");
    Require(clip.sampleSource->Open().get()==data,"real animation decoded a second copy");
    if(!clip.faceTracks.empty()){
      const auto& face=clip.FaceSamples(clip.faceTracks.front(),data);
      Require(face.size()>=2,"real facial animation samples absent");
    }
    animation.Stop(clip);
    Require(catalog->OpenAnimationSamples()==0,"stopped real animation retained decoded samples");
    std::cout<<"PASS real animation samples id="<<clip.id<<" scalar="<<clip.scalarChannels.size()<<
      " face="<<clip.faceTracks.size()<<" bone="<<clip.boneTracks.size()<<"\n";
  }
  for(const auto& row:published.effects){const auto& effect=row.second;
    if(effect.part.empty()||effect.bone.empty())continue;
    const auto& owner=published.meshes.at(published.parts.at(effect.part).mesh);
    auto declaration=std::find_if(directory.meshes.begin(),directory.meshes.end(),[&](const auto& mesh){return mesh.part==effect.part;});
    Require(declaration!=directory.meshes.end(),"real effect owner Mesh declaration is missing");
    auto metadata=A::ReadMeshMetadata(root,*declaration,effect.part);
    Require(!owner.bones.empty()&&owner.bones==metadata.declaration.bones&&catalog->OpenMeshes()==0,
      "real effect control publication lost its ordered owner palette or opened native payload");
    std::cout<<"PASS real effect owner metadata mod="<<published.id<<" part="<<effect.part
      <<" bones="<<owner.bones.size()<<" openMeshResources=0\n";
  }
  size_t meshBytes=0,materialBytes=0,textureBytes=0,physicsBytes=0;
  for(const auto& declaration:directory.meshes){try{auto mesh=catalog->GetMesh(declaration.part);
    auto manifest=EiemRuntimeAuthorManifest::Read(root);const auto& resourceId=manifest.parts.at(declaration.part).mesh;
    auto resource=catalog->GetMeshResource(resourceId);
    Require(resource->input==mesh->input&&resource==mesh->resourceOwner&&resource->native==mesh->native,
      "Part and effect Resource ID opened duplicate native Mesh inputs");
    Require(mesh->object.fields.size()>=declaration.fields.size(),"real Mesh selected fields are absent");meshBytes+=mesh->metadataReadBytes;
  }catch(const std::exception& error){throw std::runtime_error("real Mesh "+declaration.part+" ("+declaration.file+"): "+error.what());}}
  std::map<std::string,std::shared_ptr<const A::Texture>> texturesById;
  for(const auto& declaration:directory.textures){try{auto texture=catalog->GetTexture(declaration.id);
    texturesById.emplace(declaration.id,texture);
    const bool keepsLogicalSource=!declaration.source.path.empty()&&
      texture->source.path==declaration.source.path&&texture->source.asset==declaration.source.asset;
    if(declaration.ddsFile.empty()){
      Require(texture->GameOwned()&&!texture->input&&!texture->dds&&keepsLogicalSource,
        "game-owned Texture lost its logical source or opened an author payload");
      continue;
    }
    auto dds=std::make_shared<R::File>(A::AssetPath(root,declaration.ddsFile),0);Bytes header(std::min(dds->Size(),size_t(148)));
    dds->ReadAt(0,header.data(),header.size());auto layout=EiemDdsTexture::Parse(header,dds->Size());
    Require(texture->replacement.width==layout.width&&texture->replacement.height==layout.height&&
      texture->replacement.mips==layout.mips&&texture->replacement.format==layout.format,
      "runtime Texture layout did not come from the DDS header");
    textureBytes+=texture->metadataReadBytes;
    if(declaration.file.empty()){
      Require(!texture->input&&texture->dds&&texture->dds->Size()==dds->Size()&&
        keepsLogicalSource,
        "DDS-only Texture lost its snapshot or logical game template");
      continue;
    }
    Require(texture->input&&texture->input->Size()>0,"scaffolded Texture native view is empty");
    R::Reader native(texture->input->Size(),[view=texture->input](size_t at,unsigned char* out,size_t n){
      Require(view->ReadAt(at,out,n)==n,"runtime Texture view read was truncated");});
    const auto& member=native.directory.members.front();auto nativeLayout=native.Layout(member);
    auto assets=native.Assets(member,nativeLayout);Require(assets.size()==1,"runtime Texture output asset is ambiguous");
    const auto& asset=assets.front();
    auto fields=native.Fields(member,nativeLayout,asset.pathId,
      {"m_Width","m_Height","m_MipCount","m_TextureFormat","m_CompleteImageSize"});
    Require(Integer(fields.at("m_Width"))==layout.width&&Integer(fields.at("m_Height"))==layout.height&&
      Integer(fields.at("m_MipCount"))==layout.mips&&Integer(fields.at("m_TextureFormat"))==layout.format&&
      Integer(fields.at("m_CompleteImageSize"))==layout.bytes,
      "native Texture2D fields do not match the replacement DDS");
    const auto& image=native.Ranges(member,nativeLayout,asset.pathId).at("image data");
    Bytes imageLength(4);native.ReadAt(image.offset,imageLength.data(),imageLength.size());
    Require(Le(imageLength,0,4)==layout.bytes,"native Texture2D image length differs from DDS");
    size_t count=std::min(layout.bytes,size_t(64));Bytes expected(count),actual(count);
    dds->ReadAt(layout.offset,expected.data(),count);native.ReadAt(image.offset+4,actual.data(),count);
    auto mismatch=std::mismatch(expected.begin(),expected.end(),actual.begin());
    Require(mismatch.first==expected.end(),"real DDS pixel differs from native game view at byte "+
      std::to_string(size_t(mismatch.first-expected.begin()))+" (expected="+
      std::to_string(*mismatch.first)+", actual="+std::to_string(*mismatch.second)+")");
  }catch(const std::exception& error){throw std::runtime_error("real Texture "+declaration.id+" ("+declaration.file+"): "+error.what());}}
  for(const auto& declaration:directory.materials){try{
    const auto source=catalog->MaterialSource(declaration.id).first;
    auto material=catalog->GetMaterial(declaration.id);
    Require(!source.path.empty()&&!source.asset.empty()&&material->authored.source==source.path&&
      material->declaration.source.path==source.path&&material->declaration.source.asset==source.asset,
      "real sparse Material source identity differs");
    std::map<std::string,std::string> bindings;for(const auto& row:material->authored.textures)bindings.emplace(row.first,row.second);
    Require(bindings==declaration.textures,"real sparse Material texture bindings differ");materialBytes+=material->metadataReadBytes;
    for(const auto& binding:declaration.textures)
      Require(material->textureAssets.at(binding.first)==texturesById.at(binding.second),
        "Material reopened or failed to retain its cached Texture dependency");
  }catch(const std::exception& error){throw std::runtime_error("real Material "+declaration.id+" ("+declaration.file+"): "+error.what());}}
  std::set<Identity> targets;for(const auto& rule:directory.rules)for(const auto& target:rule.targets)targets.insert(target.second);
  for(const auto& physics:catalog->GetPhysics(targets))
    for(const auto& native:physics->document.templates)physicsBytes+=native.second.bytes.size();
  for(const auto& declaration:directory.skeletons){try{
    const auto skeleton=catalog->GetSkeleton(declaration.id);
    Require(!skeleton->nodes.empty()&&skeleton->nodes.front().parent==-1,"real Skeleton root differs");
  }catch(const std::exception& error){throw std::runtime_error("real Skeleton "+declaration.id+" ("+declaration.file+"): "+error.what());}}
  if(!directory.meshes.empty())SmokeStagedMeshMetadata(root);
  Native::Author author(catalog);std::vector<MatAsm::Use> uses;size_t renderer=1;
  for(const auto& row:author.package.parts){
    if(!row.second.material.empty())uses.push_back({{int64_t(renderer++),row.first},row.second.material});
  }
  if(!uses.empty())uses.push_back({{int64_t(renderer++),uses.front().key.second},uses.front().material});
  size_t prepareCalls=0;auto shared=MatAsm::PrepareShared(author,uses,[&](const auto& material,const auto&){
    ++prepareCalls;return DummyMaterialInput(material);});
  std::set<std::string> usedMaterials;for(const auto& use:uses)usedMaterials.insert(use.material);
  Require(shared.references.size()==uses.size()&&shared.inputs.size()==usedMaterials.size()&&
    prepareCalls==usedMaterials.size(),"real Format 3 Material variant sharing differs by authored Material ID");
  Require(catalog->OpenMeshes()==directory.meshes.size()&&catalog->OpenMaterials()==directory.materials.size()&&
    catalog->OpenTextures()==directory.textures.size(),"real format 3 resource cache counts differ");
  size_t effectBundles=0,effectBytes=0;
  if(!directory.runtime.effects.empty()){
    Package package;EiemAuthorControlMetadata::Apply(directory.runtime,package);catalog->BindEffects(package);
    for(const auto& effect:package.effects)for(const auto& bundle:effect.second.native->bundles){
      Require(bool(bundle.open),"real format 3 Effect bundle is not demand-openable");
      auto view=bundle.open();Require(view&&view->Size()==bundle.Size(),"real format 3 Effect view extent differs");
      Bytes header(48);Require(view->ReadAt(0,header.data(),header.size())==header.size()&&
        EiemEffectNative::Archive(header.data(),view->Size()),"real format 3 Effect view is not a native game archive");
      ++effectBundles;effectBytes+=view->Size();
    }
  }
  std::cout<<"PASS real format 3 Catalog mod="<<directory.mod<<" meshes="<<directory.meshes.size()<<
    " materials="<<directory.materials.size()<<" textures="<<directory.textures.size()<<" rules="<<directory.rules.size()<<
    " skeletons="<<catalog->OpenSkeletons()<<
    " physics="<<catalog->OpenPhysics()<<" rendererMaterialUses="<<shared.references.size()<<" materialVariants="<<shared.inputs.size()<<" prepareCalls="<<prepareCalls<<" meshMetadataBytes="<<meshBytes<<" materialMetadataBytes="<<materialBytes<<
    " textureMetadataBytes="<<textureBytes<<" physicsBytes="<<physicsBytes<<" effectBundles="<<effectBundles<<" effectBytes="<<effectBytes<<" ms="<<
    std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count()<<"\n";
  return 0;
}

static int SmokeUnifiedEffectResources(const std::filesystem::path& root){
 auto catalog=std::make_shared<A::Catalog>(root);
 Require(!catalog->OpenMeshes()&&!catalog->OpenMaterials()&&!catalog->OpenTextures(),"effect Catalog eagerly opened author payloads");
 Package package;EiemAuthorControlMetadata::Apply(catalog->Directory().runtime,package);catalog->BindEffects(package);
 Require(!package.effects.empty(),"unified effect fixture has no effect relationship");
 size_t materials=0,meshes=0,textures=0,bundles=0,patches=0;
 auto declarations=EiemRuntimeAuthorManifest::Read(root);
 for(const auto& row:declarations.resources){const auto& resource=row.second;
  if(resource.kind==1){auto input=catalog->GetMeshResource(row.first);Require(input==catalog->GetMeshResource(row.first)&&input->input&&input->native.second,
    "effect Mesh did not use the shared Catalog resource input");++meshes;}
  if(resource.kind==2){auto material=catalog->GetMaterial(row.first);Require(material==catalog->GetMaterial(row.first),"effect Material reopened its sparse edit");
   for(const auto& binding:resource.textureBindings)Require(material->textureAssets.at(binding.first)==catalog->GetTexture(binding.second),"effect Material did not reuse its independently declared Texture");++materials;}
  if(resource.kind==3){auto texture=catalog->GetTexture(row.first);if(resource.dds.empty()&&resource.path.empty())
    Require(texture->GameOwned()&&!texture->dds&&!texture->input&&!texture->source.path.empty(),"logical game Texture created an author carrier");++textures;}
 }
 for(const auto& effect:package.effects){const auto& manifest=*effect.second.native;
  Require(manifest.unifiedResources&&manifest.authorRoot==catalog->Root().u8string(),"new effect relationship did not select unified resource assembly");
  for(const auto& resource:manifest.authorResources)Require(!resource.patches.empty(),"effect author Resource has no native reference sites");
  for(size_t i=0;i<manifest.bundles.size();++i){auto source=manifest.bundles[i].open();
   auto bound=EiemEffectRelocation::Bind(source,i,manifest.gameResources,[](const auto&)->EiemEffectRelocation::Reference{return {"CAB-11111111111111111111111111111111",11};},
    manifest.authorResources,[](const auto&)->EiemEffectRelocation::Reference{return {"CAB-22222222222222222222222222222222",22};});
   Require(bound&&bound->Size()==source->Size(),"unified effect relocation changed its Bundle extent");
   for(const auto& resource:manifest.authorResources)for(const auto& patch:resource.patches)if(patch.bundle==i){
    Bytes bytes(patch.kind?8:36);bound->ReadAt(patch.offset,bytes.data(),bytes.size());
    if(patch.kind)Require(Le(bytes,0,8)==22,"effect author PPtr did not bind to its Resource");
    else Require(std::string(bytes.begin(),bytes.end())=="CAB-22222222222222222222222222222222","effect author CAB did not bind to its Resource");++patches;}
   ++bundles;
  }
 }
 std::cout<<"PASS real unified effect Catalog: materials="<<materials<<" meshes="<<meshes<<" textures="<<textures<<" bundles="<<bundles<<" authorPatches="<<patches<<" sourcePrefabLoad=0\n";return 0;
}
static void PhysicsRetargetChecks(){
 const Identity oldA{"assets/old.mesh","OldA"},oldB{"assets/old.mesh","OldB"};
 const Identity newA{"assets/new.mesh","NewA"},newB{"assets/new.mesh","NewB"};
 EiemPhysicsInput::Document document;document.groups.resize(2);document.groups[0].targets={oldA};document.groups[1].targets={oldB};
 EiemRuntimeAuthorManifest::Resource declaration;declaration.targetRules={"ReplaceA","ReplaceB"};declaration.targetBindings[oldA]={"ReplaceA",0};declaration.targetBindings[oldB]={"ReplaceB",0};
 std::vector<EiemMeshTargetDirectory::Target> targets(2);targets[0].rule="ReplaceA";targets[0].source=newA;targets[1].rule="ReplaceB";targets[1].source=newB;
 auto mapped=document;A::RebindPhysics(mapped,{oldA,oldB},declaration,targets);
 Require(mapped.groups.size()==2&&mapped.groups[0].targets.count(newA)&&!mapped.groups[0].targets.count(newB)&&mapped.groups[1].targets.count(newB),"Physics retarget crossed independent group/Replace bindings");
 declaration.targetBindings.erase(oldB);Require(Fails([&]{auto copy=document;A::RebindPhysics(copy,{oldA,oldB},declaration,targets);}),"incomplete Physics source proof was accepted");
 declaration.targetBindings.clear();Require(Fails([&]{auto copy=document;A::RebindPhysics(copy,{oldA,oldB},declaration,targets);}),"ambiguous legacy multi-rule Physics was guessed");
 declaration.targetRules={"ReplaceA"};mapped=document;A::RebindPhysics(mapped,{oldA,oldB},declaration,targets);
 Require(mapped.groups.size()==2&&mapped.groups[0].targets.count(newA)&&mapped.groups[1].targets.count(newA),"legacy single-rule Physics did not follow INI target");
 std::cout<<"PASS Physics source integrity separated from current INI targets: per-group rule/LOD bindings, legacy single-rule retarget and ambiguous binding rejection\n";
}
static void CrossCharacterTextureDedupChecks(const std::filesystem::path& baseRoot){
  using namespace EiemNativeInput;
  namespace Dds=EiemDdsTexture;
  namespace G=EiemNativeGenerationIdentity;
  struct FieldSpec {std::string type,name;std::vector<FieldSpec> children;};
  auto refSpec=[](const char* name)->FieldSpec{return {"PPtr<Object>",name,{{"int","m_FileID",{}},{"SInt64","m_PathID",{}}}};} ;
  auto arrSpec=[](const char* name,FieldSpec item)->FieldSpec{item.name="data";return {"vector",name,{{"Array","Array",{{"int","size",{}},item}}}};} ;
  auto schema=[](int kind,std::initializer_list<FieldSpec> fields){
    Type t;t.classId=kind;t.hash[0]=static_cast<unsigned char>(kind);
    auto add=[&](auto&& self,const FieldSpec& f)->size_t{
      auto n=t.nodes.size();t.nodes.push_back({f.type,f.name,false,{}});
      for(const auto& c:f.children){auto ch=self(self,c);t.nodes[n].children.push_back(ch);}
      return n;
    };
    add(add,{"Object","Base",fields});
    return t;
  };
  auto putN=[](Bytes& b,uint64_t v,size_t n){for(size_t i=0;i<n;++i)b.push_back(static_cast<unsigned char>(v>>(i*8)));};
  auto putZ=[](Bytes& b,const std::string& s){b.insert(b.end(),s.begin(),s.end());b.push_back(0);};
  auto putBe=[](Bytes& b,size_t at,uint64_t v,size_t n){for(size_t i=0;i<n;++i)b[at+i]=static_cast<unsigned char>(v>>((n-1-i)*8));};
  auto infoSpec=FieldSpec{"AssetInfo","second",{{"int","preloadIndex",{}},{"int","preloadSize",{}},refSpec("asset")}};
  const Type bundleType=schema(142,{{"string","m_Name",{}},{"string","m_AssetBundleName",{}},
    arrSpec("m_Dependencies",{"string","data",{}}),arrSpec("m_PreloadTable",refSpec("data")),
    arrSpec("m_Container",{"pair","data",{{"string","first",{}},infoSpec}}),
    arrSpec("m_HashContainer",{"pair","data",{{"int","first",{}},infoSpec}}),
    {"AssetInfo","m_MainAsset",infoSpec.children},{"UInt32","m_RuntimeCompatibility",{}}});
  const Type textureType=schema(28,{{"string","m_Name",{}},arrSpec("m_PlatformBlob",{"UInt8","data",{}}),
    {"TypelessData","image data",{}},{"int","m_ImageCount",{}},{"int","m_TextureDimension",{}},
    {"StreamingInfo","m_StreamData",{{"UInt64","offset",{}},{"UInt32","size",{}},{"string","path",{}}}},
    {"int","m_Width",{}},{"int","m_Height",{}},{"int","m_CompleteImageSize",{}},{"int","m_MipsStripped",{}},
    {"int","m_TextureFormat",{}},{"int","m_MipCount",{}},{"bool","m_IsPreProcessed",{}},{"bool","m_IsReadable",{}},
    {"bool","m_StreamingMipmaps",{}},{"int","m_StreamingMipmapsPriority",{}},{"int","m_ColorSpace",{}},
    {"TextureSettings","m_TextureSettings",{{"int","m_FilterMode",{}},{"int","m_Aniso",{}},{"float","m_MipBias",{}},
      {"int","m_WrapU",{}},{"int","m_WrapV",{}},{"int","m_WrapW",{}}}}});
  const Type extraType=schema(48,{{"string","m_Name",{}}});

  auto makeDonor=[&](const std::string& cab,int64_t texId,const std::string& texName,
                     bool addExtraType,const std::vector<std::string>& externals,uint32_t fmtVersion,
                     const Bytes& tailBytes){
    std::vector<Type> types;
    if(addExtraType)types.push_back(extraType);
    const size_t bIdx=types.size();types.push_back(bundleType);
    const size_t tIdx=types.size();types.push_back(textureType);
    Value bv=EmptyValue(bundleType,0);
    SetString(bundleType,Child(bundleType,bv,"m_Name"),cab+".ab");
    SetString(bundleType,Child(bundleType,bv,"m_AssetBundleName"),cab+".ab");
    SetInteger(bundleType,Child(bundleType,bv,"m_RuntimeCompatibility"),1);
    Value tv=EmptyValue(textureType,0);
    SetString(textureType,Child(textureType,tv,"m_Name"),texName);
    SetInteger(textureType,Child(textureType,tv,"m_ImageCount"),1);
    SetInteger(textureType,Child(textureType,tv,"m_TextureDimension"),2);
    SetInteger(textureType,Child(textureType,tv,"m_ColorSpace"),1);
    SetInteger(textureType,Child(textureType,tv,"m_StreamingMipmaps"),1);
    SetInteger(textureType,Child(textureType,tv,"m_StreamingMipmapsPriority"),2);
    auto& st=Child(textureType,tv,"m_StreamData");
    SetString(textureType,Child(textureType,st,"path"),"archive:/"+cab+"/"+cab+".resS");
    SetInteger(textureType,Child(textureType,st,"size"),4);
    Bytes m;putZ(m,"2021.3.34f5");putN(m,19,4);putN(m,1,1);putN(m,types.size(),4);
    for(const auto& t:types){
      putN(m,t.classId,4);putN(m,0,1);putN(m,65535,2);
      m.insert(m.end(),t.hash.begin(),t.hash.end());
      Bytes strings,nodes;
      auto emit=[&](auto&& self,size_t n,unsigned depth)->void{
        const auto& f=t.nodes[n];
        auto ot=strings.size();putZ(strings,f.type);auto on=strings.size();putZ(strings,f.name);
        putN(nodes,1,2);putN(nodes,depth,1);putN(nodes,0,1);putN(nodes,ot,4);putN(nodes,on,4);
        putN(nodes,0,8);putN(nodes,f.align?0x4000:0,4);putN(nodes,0,8);
        for(auto c:f.children)self(self,c,depth+1);
      };
      emit(emit,0,0);
      putN(m,t.nodes.size(),4);putN(m,strings.size(),4);
      m.insert(m.end(),nodes.begin(),nodes.end());m.insert(m.end(),strings.begin(),strings.end());
      putN(m,0,4);
    }
    std::map<int64_t,std::pair<size_t,Bytes>> objs;
    objs.emplace(1,std::make_pair(bIdx,EncodeValue(bundleType,bv)));
    objs.emplace(texId,std::make_pair(tIdx,EncodeValue(textureType,tv)));
    putN(m,objs.size(),4);while(m.size()%4)m.push_back(0);
    Bytes data;
    for(const auto& row:objs){
      while(data.size()%8)data.push_back(0);
      putN(m,uint64_t(row.first),8);putN(m,data.size(),8);putN(m,row.second.second.size(),4);putN(m,row.second.first,4);
      data.insert(data.end(),row.second.second.begin(),row.second.second.end());
    }
    putN(m,0,4);putN(m,externals.size(),4);
    for(const auto& e:externals){putZ(m,"");m.insert(m.end(),20,0);putZ(m,"archive:/"+e+"/"+e);}
    m.insert(m.end(),tailBytes.begin(),tailBytes.end());
    Bytes sf(48,0);putBe(sf,8,fmtVersion,4);sf.insert(sf.end(),m.begin(),m.end());
    while(sf.size()%16)sf.push_back(0);
    putBe(sf,20,m.size(),4);putBe(sf,32,sf.size(),8);
    sf.insert(sf.end(),data.begin(),data.end());putBe(sf,24,sf.size(),8);
    ParseSerialized(sf);
    Bytes resS(4,0xAB);
    std::vector<EiemNativeViewWriter::Member> members{{cab,4,0,sf.size()},{cab+".resS",0,sf.size(),resS.size()}};
    auto env=EiemNativeViewWriter::Prefix(EiemAuthorMeshBundle::EnvelopeHeader(),{{sf.size()+resS.size(),sf.size()+resS.size(),0}},members);
    env.insert(env.end(),sf.begin(),sf.end());env.insert(env.end(),resS.begin(),resS.end());
    return env;
  };

  const auto root=baseRoot/"cross-char-dds";
  std::filesystem::create_directories(root);
  // Donor A: CAB-aaa, PathID 400, 1 external, 5-byte normal tail.
  const Bytes donorA=makeDonor("CAB-aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",400,"T_CharA_Body_D",false,{"CAB-e1111111111111111111111111111111"},22,Bytes(5,0));
  // Donor B: CAB-bbb, PathID 9421, 2 externals, extra Shader type, non-empty refTypes tail (9 bytes).
  const Bytes donorB=makeDonor("CAB-bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb",9421,"T_CharB_Cloth_D",true,{"CAB-e2222222222222222222222222222222","CAB-e3333333333333333333333333333333"},22,Bytes{1,0,0,0,0,0,0,0,0});

  R::ReadRange readA=[&](size_t at,unsigned char* out,size_t n){memcpy(out,donorA.data()+at,n);};
  R::ReadRange readB=[&](size_t at,unsigned char* out,size_t n){memcpy(out,donorB.data()+at,n);};
  R::Reader readerA(donorA.size(),readA), readerB(donorB.size(),readB);
  const auto layoutA=readerA.Layout(readerA.directory.members.front());
  const auto layoutB=readerB.Layout(readerB.directory.members.front());

  auto dds=Dds::Header(16,16,5,25,true);
  Bytes pixels(Dds::MipBytes(16,16,5,25));
  for(size_t i=0;i<pixels.size();++i)pixels[i]=static_cast<unsigned char>((i*37+91)&0xFF);
  dds.insert(dds.end(),pixels.begin(),pixels.end());
  Save(root/"charA_skin.dds",dds);
  Save(root/"charB_shared_skin.dds",dds);
  auto ddsDiff=dds; ddsDiff.back()^=0x01;
  Save(root/"charB_unique.dds",ddsDiff);

  D::TextureAsset declA,declB,declDiff;
  declA.id="TexCharA";declA.ddsFile="charA_skin.dds";declA.source={"assets/char_a/body.png","T_CharA_Body_D"};
  declB.id="TexCharB";declB.ddsFile="charB_shared_skin.dds";declB.source={"assets/char_b/cloth.png","T_CharB_Cloth_D"};
  declDiff.id="TexCharDiff";declDiff.ddsFile="charB_unique.dds";declDiff.source=declB.source;

  const auto authA=A::OpenTexture(root,declA,{},0);
  const auto authB=A::OpenTexture(root,declB,{},0);
  const auto builtA=EiemDemandTextureBuild::Build(*authA,readerA,0,layoutA,400,readA);
  const auto builtB=EiemDemandTextureBuild::Build(*authB,readerB,0,layoutB,9421,readB);

  Require(builtA->cab==builtB->cab&&builtA->id==builtB->id&&builtA->contentHash==builtB->contentHash,
    "identical DDS across different characters/donors failed to merge into one canonical CAB/PathID");
  Require(EiemInputSpanView::SameBytes(*builtA->input,*builtB->input),
    "cross-character merged DDS bundles are not bit-identical");

  R::Reader checkR(builtA->input->Size(),[v=builtA->input](size_t at,unsigned char* out,size_t n){Require(v->ReadAt(at,out,n)==n,"checkR");});
  const auto& cm=checkR.directory.members.at(0);
  const auto cl=checkR.Layout(cm);
  Require(cl.types.size()==2&&cl.objects.size()==2&&cl.externals.empty()&&cl.scriptCount==0&&
    checkR.directory.members.size()==2&&checkR.directory.members.at(1).name==cm.name+".resS",
    "canonical Texture2D bundle retained donor types/scripts/externals or lost .resS");

  const auto namesA=G::Collect(77,{builtA->input});
  const auto namesB=G::Collect(77,{builtB->input});
  Require(namesA==namesB,"generation member mapping diverged for merged cross-character DDS");
  const auto isoA=G::Isolate(builtA->input,namesA,"eff/77/res/"+builtA->cab+".ab");
  const auto isoB=G::Isolate(builtB->input,namesB,"eff/77/res/"+builtB->cab+".ab");
  Require(EiemInputSpanView::SameBytes(*isoA,*isoB),"isolated merged cross-character DDS views diverged");

  EiemDemandSharedGraph::Graph graph;
  EiemDemandSharedGraph::Input inA{5001,100,"eff/77/res/"+builtA->cab+".ab",builtA->cab,isoA,{}};
  inA.generationIsolated=true;inA.texture=builtA;
  EiemDemandSharedGraph::Input inB{5001,200,"eff/77/res/"+builtB->cab+".ab",builtB->cab,isoB,{}};
  inB.generationIsolated=true;inB.texture=builtB;
  graph.Commit({inA},{{100,{5001}}},{});
  graph.Commit({inB},{{200,{5001}}},{});
  Require(graph.Size()==1,"cross-character shared DDS created multiple graph entries");
  graph.RetireUnreachable({200});
  Require(graph.Contains(5001),"retiring Character A prematurely evicted shared DDS still used by Character B");
  graph.RetireUnreachable({});
  Require(graph.Size()==0,"shared DDS leaked after last character retired");

  EiemRuntimeAuthorManifest::TextureSettings linearSettings;
  linearSettings.hasLinear=true;linearSettings.linear=true;
  const auto authLinear=A::OpenTexture(root,declB,linearSettings,0);
  const auto builtLinear=EiemDemandTextureBuild::Build(*authLinear,readerB,0,layoutB,9421,readB);
  Require(builtLinear->cab!=builtA->cab,"Linear and sRGB Texture2D with identical pixels wrongly merged");

  const auto authDiff=A::OpenTexture(root,declDiff,{},0);
  const auto builtDiff=EiemDemandTextureBuild::Build(*authDiff,readerB,0,layoutB,9421,readB);
  Require(builtDiff->cab!=builtA->cab,"1-bit different DDS pixels wrongly merged");

  std::cout<<"PASS cross-character global content-hash DDS dedup: identical CAB/PathID/bytes/graph across distinct donors, isolated colorSpace/pixels\n";
}
// Character names are available to the ordinary Ins panel without a Stage or
// a prefab lookup. Keep the short alias and full game ID on the same revision.
static void OperatorNameChecks() {
  namespace C = EiemCharacterMods;
  using Names = std::map<std::string, std::string>;
  Require(C::TargetDisplayLabel("lizhiyan", false) == u8"诀 (lizhiyan)" &&
          C::TargetDisplayLabel("chr_0032_lizhiyan", true) == "Arcane (chr_0032_lizhiyan)",
          "operator fallback differs from CharacterTable");
  C::OperatorNameCatalog catalog;
  Names labels{{"wpn_sword_0022",u8"宏愿"},{"npc_major_demo",u8"路人"}};
  unsigned reads=0;
  auto lookup=[&](auto& ids, auto& names) {
    ++reads;
    ids={"chr_0032_lizhiyan","chr_9999_future"};
    if (reads>=2) names["chr_0032_lizhiyan"]=reads==2?u8"新译名":u8"更新译名";
    if (reads>=3) names["chr_9999_future"]=u8"新干员";
  };
  Require(!catalog.Refresh(1,0,labels,lookup) && reads==1 && catalog.stems.size()==2,
          "operator IDs must be available before translations");
  Require(!catalog.Refresh(1,20,labels,lookup) && reads==1,"name lookup ran every frame");
  Require(catalog.Refresh(1,1500,labels,lookup) &&
          C::TargetDisplayLabel("lizhiyan",false,&labels)==u8"新译名 (lizhiyan)",
          "first live translation must override the fallback");
  Require(catalog.Refresh(1,7500,labels,lookup) &&
          C::TargetDisplayLabel("CHR_0032_LIZHIYAN",false,&labels)==u8"更新译名 (CHR_0032_LIZHIYAN)" &&
          C::TargetDisplayLabel("lizhiyan",false,&labels)==u8"更新译名 (lizhiyan)" &&
          C::TargetDisplayLabel("future",false,&labels)==u8"新干员 (future)",
          "partial table retry did not update both IDs and aliases");
  Require(!catalog.Refresh(1,30000,labels,lookup) && reads==3,"ready table scanned again");
  Require(!catalog.Refresh(2,31000,labels,lookup) && reads==4,"unchanged table republished");
  auto conflict=[](auto& ids, auto& names) {
    ids={"chr_9999_future","chr_9998_future"};
    names={{"chr_9999_future",u8"甲"},{"chr_9998_future",u8"乙"}};
  };
  Require(catalog.Refresh(3,32000,labels,conflict) && !labels.count("future") &&
          labels.at("chr_9999_future")==u8"甲" && labels.at("chr_9998_future")==u8"乙",
          "ambiguous short name guessed a character");
  Require(labels.at("wpn_sword_0022")==u8"宏愿" && labels.at("npc_major_demo")==u8"路人" &&
          C::TargetDisplayLabel("endminf",false,&labels)==u8"管理员（女） (endminf)",
          "operator refresh changed a different label category");
  std::cout<<"PASS CharacterTable names: delayed translations, new IDs, rename, ambiguity, cache and fallback\n";
}
static int SmokeMeshPreparation(const std::filesystem::path& root){
  using Clock=std::chrono::steady_clock;
  const auto catalog=std::make_shared<A::Catalog>(root);
  std::vector<std::string> parts;
  std::set<std::string> seen;
  for(const auto& mesh:catalog->Directory().meshes){
    if(seen.emplace(mesh.file).second)parts.push_back(mesh.part);
    if(parts.size()==24)break;
  }
  Require(parts.size()>=2,"need two distinct meshes");
  Require(!catalog->OpenMeshes()&&!catalog->StagedMetadata(parts.front()),"metadata was speculated");
  {
    A::MeshReadBatch single;
    catalog->PlanMeshRead(parts.front(),single);
    catalog->PlanMeshRead(parts.front(),single);
    Require(single.Size()==1&&!single.Start()&&!catalog->OpenMeshes(),"single/duplicate opened a payload");
  }
  std::vector<std::shared_ptr<const A::Mesh>> expected;
  auto reference=std::make_shared<A::Catalog>(root);
  for(const auto& p:parts)expected.push_back(reference->GetMesh(p));
  {
    A::MeshReadBatch batch;
    for(const auto& p:parts)catalog->PlanMeshRead(p,batch);
    Require(batch.Size()==parts.size()&&batch.Start(),"cold batch was not scheduled");
    for(size_t i=0;i<parts.size();++i){
      const auto mesh=catalog->GetMesh(parts[i],&batch);
      Require(mesh->declaration.marker==expected[i]->declaration.marker&&
        mesh->declaration.bones==expected[i]->declaration.bones&&
        mesh->declaration.shapes==expected[i]->declaration.shapes&&
        mesh->declaration.binding.hashes==expected[i]->declaration.binding.hashes&&
        mesh->declaration.binding.boneBounds==expected[i]->declaration.binding.boneBounds&&
        EiemInputSpanView::SameBytes(*mesh->input,*expected[i]->input),"parallel input differs from serial");
    }
    A::MeshReadBatch warm;
    for(const auto& p:parts)catalog->PlanMeshRead(p,warm);
    Require(!warm.Size()&&!warm.Start(),"warm cache scheduled redundant work");
  }
  std::cout<<"PASS parallel vs serial bytes, bindings, names, duplicate and warm paths; meshes="<<parts.size()<<"\n";
  auto selected=catalog->GetMesh(parts.front());
  std::weak_ptr<const A::Mesh> released=selected;
  selected.reset();catalog->TrimUnusedAssetCaches();
  Require(catalog->OpenMeshes()==0&&released.expired(),"metadata cache retained payload");
  auto meta=catalog->StagedMetadata(parts.front());
  Require(meta&&meta->marker==expected.front()->declaration.marker&&
    meta->binding.hashes==expected.front()->declaration.binding.hashes&&!catalog->OpenMeshes(),"staged metadata required a payload");
  catalog->ClearAssetCaches();
  Require(!catalog->StagedMetadata(parts.front()),"cache survived explicit clear");
  {
    A::MeshReadBatch abandoned;
    for(const auto& p:parts)catalog->PlanMeshRead(p,abandoned);
    Require(abandoned.Start(),"unable to test cancellation");
  }
  Require(!catalog->OpenMeshes()&&!catalog->StagedMetadata(parts.front()),"cancelled job published inputs");
  std::cout<<"PASS metadata survives trim without mesh lease, explicit clear, cancel without publication\n";
  expected.clear();reference.reset();
  std::vector<double> serial,parallel;
  for(int i=0;i<12;++i){
    catalog->ClearAssetCaches();
    const bool async=(i%4==1||i%4==2);
    const auto begin=Clock::now();
    {
      A::MeshReadBatch batch;
      if(async){for(const auto& p:parts)catalog->PlanMeshRead(p,batch);batch.Start();}
      for(const auto& p:parts)catalog->GetMesh(p,async?&batch:nullptr);
    }
    const auto ms=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
    (async?parallel:serial).push_back(ms);
  }
  auto median=[](std::vector<double> times){
    std::sort(times.begin(),times.end());return (times[2]+times[3])/2;
  };
  std::cout<<"BENCH meshes="<<parts.size()<<" serialMs="<<median(serial)<<" parallelMs="<<median(parallel)<<"\n";
  return 0;
}
int main(int argc,char** argv){
  if(argc==3&&std::string(argv[1])=="--mesh-preparation"){
    try{return SmokeMeshPreparation(std::filesystem::u8path(argv[2]));}
    catch(const std::exception& error){std::cerr<<"FAIL mesh preparation: "<<error.what()<<'\n';return 1;}}
  if(argc==3&&std::string(argv[1])=="--effect-resources"){
    try{return SmokeUnifiedEffectResources(std::filesystem::u8path(argv[2]));}
    catch(const std::exception& error){std::cerr<<"FAIL unified effect resources: "<<error.what()<<'\n';return 1;}}
  if(argc==3&&std::string(argv[1])=="--staged-metadata"){
    try{return SmokeStagedMeshMetadata(std::filesystem::u8path(argv[2]));}
    catch(const std::exception& error){std::cerr<<"FAIL staged Mesh metadata: "<<error.what()<<'\n';return 1;}}
  if(argc==2){try{return SmokeRealMod(std::filesystem::u8path(argv[1]));}
    catch(const std::exception& error){std::cerr<<"FAIL real format 3 Mod: "<<error.what()<<'\n';return 1;}}
  if(argc!=1){std::cerr<<"usage: runtime_author_catalog_smoke [format-3-Mod]\n";return 2;}
  PhysicsRetargetChecks();auto root=std::filesystem::current_path()/"bin/runtime-author-catalog"/
    ("fixture-"+std::to_string(GetTickCount64()));
  R::snapshotDirectory=root/"snapshots";
  try{
    OperatorNameChecks();
    CrossCharacterTextureDedupChecks(root);
    D::MeshAsset mesh;mesh.part="PartBody";mesh.file="meshes/body.mesh";mesh.path="assets/body.mesh";
    mesh.marker="Body";mesh.hash=std::string(64,'A');mesh.material="MaterialBody";
    mesh.vertices=3;mesh.indices=3;mesh.shapes={"Smile"};mesh.fields={"m_IndexBuffer","m_Name","m_VertexData"};
    Bytes nativeMesh{1,2,3};Bytes authorMesh{'E','F','F','M','E','S','H',0,6,0,0,0};
    mesh.nativeBytes=nativeMesh.size();mesh.authorBytes=authorMesh.size();auto authorMeshHash=Sha(authorMesh.data(),authorMesh.size());mesh.authorHash=Hex(authorMeshHash.data(),authorMeshHash.size());
    D::MaterialEntry material;material.id="MaterialBody";material.file="custom/materials/body.author";
    material.hash=std::string(64,'B');material.source={"assets/edited/body.mat","EditedMaterial"};
    std::string authorText="format=EFFMAT\nversion=1\noverrides=true\nsource=assets/edited/body.mat\n"
      "name=EditedMaterial\n";
    Bytes authorMaterial(authorText.begin(),authorText.end());material.authorBytes=authorMaterial.size();
    auto authorMaterialHash=Sha(authorMaterial.data(),authorMaterial.size());material.hash=Hex(authorMaterialHash.data(),authorMaterialHash.size());
    D::TextureAsset texture;texture.id="TextureBody";texture.source={"assets/edited/body.tex","EditedTexture"};
    texture.ddsFile="editable/body.dds";
    nativeMesh.insert(nativeMesh.end(),authorMesh.begin(),authorMesh.end());
    Save(root/mesh.file,F::Encode(1,M::EncodeMesh(mesh),nativeMesh));
    Require(A::ReadMeshMetadata(root,mesh,"PartRenamed").declaration.part==mesh.part,
      "Mesh author identity was incorrectly coupled to assembly Part name");
    Save(root/material.file,F::Encode(2,M::EncodeMaterial(material),authorMaterial));
    D::MaterialEntry twin=material;twin.id="MaterialTwin";twin.file="custom/materials/twin.author";
    Save(root/twin.file,F::Encode(2,M::EncodeMaterial(twin),authorMaterial));
    auto dds=EiemDdsTexture::Header(2,2,2,4,false);dds.insert(dds.end(),16,0x80);dds.insert(dds.end(),{1,2,3,4});
    Save(root/"artist/albedo-final.dds",dds);
    D::Writer samples;samples.S("EFF_ANIMATION_SAMPLES/1");samples.N(2);
    samples.N(3);for(double value:{0.0,0.5,1.0})samples.D(value);
    samples.N(3);for(double value:{0.0,0.5,1.0})samples.D(value);
    samples.N(1);samples.N(3);
    for(double offset:{0.0,0.25,0.5})for(double value:{offset,0.0,0.0,0.0,0.0,0.0,1.0,1.0,1.0,1.0})samples.D(value);
    Save(root/"animations/shared.effanim",samples.b);
    Bytes skeletonPayload{'E','F','F','S','K','A','1',0};PutU32(skeletonPayload,1);PutU32(skeletonPayload,2);
    PutString16(skeletonPayload,"unity-y-up-left-handed");
    skeletonPayload.insert(skeletonPayload.end(),{0,0}); // The root path is relative to the Prefab root.
    PutI32(skeletonPayload,-1);
    for(float value:{0.f,0.f,0.f,0.f,0.f,0.f,1.f,1.f,1.f,1.f})PutF32(skeletonPayload,value);
    PutString16(skeletonPayload,"FxAnchor");PutI32(skeletonPayload,0);
    for(float value:{0.f,0.f,1.f,0.f,0.f,0.f,1.f,1.f,1.f,1.f})PutF32(skeletonPayload,value);
    D::Writer skeletonMetadata;skeletonMetadata.S(M::structure);skeletonMetadata.N(8);
    skeletonMetadata.S("WeaponRig");skeletonMetadata.S("skeletons/rig.effres");
    skeletonMetadata.N(skeletonPayload.size());auto skeletonHash=Sha(skeletonPayload.data(),skeletonPayload.size());
    skeletonMetadata.S(Hex(skeletonHash.data(),skeletonHash.size()));
    Save(root/"skeletons/rig.effres",F::Encode(8,skeletonMetadata.b,skeletonPayload));
    SaveText(root/"mod.ini",
      "[Mod]\nformat=3\nid=CatalogSmoke\ncontrols=ini\nkey_switch_enabled=1\n\n"
      "[Constants]\npersist $anim_speed_shared=1\n$smile=0\n$mat=0\n\n"
      "[MeshBody]\npath=custom/geometry/body.author\nskeleton=WeaponRig\n\n"
      "[MaterialBody]\npath=custom/materials/body.author\nsource.path=assets/edited/body.mat\nsource.asset=EditedMaterial\ntexture._BaseMap=TextureBody\n\n"
      "[MaterialTwin]\npath=custom/materials/twin.author\nsource.path=assets/edited/body.mat\nsource.asset=EditedMaterial\n\n"
      "[TextureBody]\ndds=artist/albedo-final.dds\nsource.path=assets/edited/body.tex\nsource.asset=EditedTexture\n\n"
      "[TextureAlt]\ndds=artist/albedo-final.dds\nsource.path=assets/edited/body.tex\nsource.asset=EditedTexture\n\n"
      "[MeshUnhit]\npath=missing/geometry/unhit.author\n\n"
      "[MaterialUnhit]\npath=missing/materials/unhit.author\nsource.path=assets/unhit/material.mat\nsource.asset=UnhitMaterial\ntexture._BaseMap=TextureUnhit\n\n"
      "[TextureUnhit]\ndds=missing/textures/unhit.dds\nsource.path=assets/unhit/texture.tex\nsource.asset=UnhitTexture\n\n"
      "[SkeletonWeaponRig]\ntype=skeleton\npath=skeletons/rig.effres\n\n"
      "[ResourceSamples_shared]\ntype=animation-samples\npath=animations/shared.effanim\n\n"
      "[ControlSmile]\nvariable=$smile\nlabel=Smile\nmin=0\nmax=1\n\n"
      "[ControlMaterial]\nvariable=$mat\nlabel=Material\nmin=0\nmax=1\n\n"
      "[KeyAnimationShared]\nkey=F6\ntype=press\n$anim_speed_shared=1\nlabel=Shared\n\n"
      "[MaterialTrack1]\nvariable=$mat\nmaterial=MaterialBody\nproperty=_Color\nkind=COLOR\ncomponent=3\n\n"
      "[Animationshared]\nlabel=Shared\nduration=1\nspeed_variable=$anim_speed_shared\nspeed=1\nloop=1\nautoplay=0\nkey=F6\ntrack.0=$mat\ntrack.1=$smile\nbone.0.skeleton=WeaponRig\nbone.0.path=FxAnchor\nsamples=ResourceSamples_shared\n\n"
      "[PartBody]\nmesh=MeshBody\nmaterial=MaterialBody\nmaterial_scope=visible\nvisible=1\nshape.Smile=$smile\n\n"
      "[PartUnhit]\nmesh=MeshUnhit\nmaterial_slot=2\nvisible=1\nafterimage=false\n\n"
      "[ReplaceBody]\ntarget.path=assets/base/body.mesh\ntarget.asset=Body\nparts=PartBody\n\n"
      "[ReplaceUnhit]\ntarget.path=assets/unhit/mesh.mesh\ntarget.asset=Unhit\nparts=PartUnhit\n"
      "lod.1.path=assets/unhit/lods.fbx\nlod.1.asset=UnhitLod1\nlod.2.path=assets/unhit/lods.fbx\nlod.2.asset=UnhitLod2\n\n"
      "[ResourceUnhitPhysics]\ntype=physics\npath=missing/physics/unhit.author\ntargets=ReplaceUnhit\n"
      "bind.0.rule=ReplaceUnhit\nbind.0.lod=1\nbind.0.source.path=assets/unhit/lods.fbx\nbind.0.source.asset=UnhitLod1\n");
    SaveText(root/"assets.bin","must not be opened by format 3");

    std::filesystem::create_directories(root/"custom/geometry");
    std::filesystem::create_directories(root/"custom/materials");
    std::filesystem::rename(root/mesh.file,root/"custom/geometry/body.author");
    std::filesystem::rename(root/material.file,root/"custom/materials/body.author");

    CheckCatalogLeavesLargeUnmatchedPayloadUnread(root);
    A::Catalog catalog(root);const auto& directory=catalog.Directory();
    Require(directory.mod=="CatalogSmoke"&&directory.meshes.size()==2&&
      directory.materials.size()==3&&directory.textures.size()==3&&directory.rules.size()==2,
      "format 3 Catalog relationships differ");
    Require(directory.meshes[0].shapes==std::vector<std::string>{"Smile"},
      "format 3 Catalog did not read the controlled Mesh channel descriptor");
    Require(directory.skeletons.size()==1&&directory.runtime.animations.count("shared")&&
      directory.runtime.animations.at("shared").tracks.count("$smile")&&
      directory.runtime.animations.at("shared").tracks.count("$mat")&&
      directory.runtime.materialAnimations.count("shared")&&
      directory.runtime.materialTracks.count("$mat")&&
      directory.runtime.animations.at("shared").boneTracks.size()==1&&
      directory.runtime.animations.at("shared").sampleSource&&catalog.OpenAnimationSamples()==0,
      "format 3 Catalog did not keep Shape and Bone tracks in one sampled clip");
    Package animationPackage;EiemAuthorControlMetadata::Apply(directory.runtime,animationPackage);
    EiemShapeAnimation::Player animationPlayer;animationPlayer.Prepare(animationPackage);const auto& lazyClip=animationPackage.shapeAnimations.at("shared");
    animationPlayer.Play(lazyClip);Require(catalog.OpenAnimationSamples()==0,"unmatched animation Play opened payload");
    auto animationOwner=catalog.AcquireAnimationOwner();animationPlayer.Advance(animationPackage,animationPackage.defaults,.5);
    Require(catalog.OpenAnimationSamples()==1&&std::abs(animationPlayer.output.at("$smile")-.5)<1e-6,"matched animation failed to load/sample shared payload");
    auto lease=lazyClip.sampleSource->Open();Require(lease==lazyClip.sampleSource->Open(),"shared animation sample payload decoded twice");lease.reset();
    animationOwner.reset();animationPlayer.Advance(animationPackage,animationPackage.defaults,.1);
    Require(catalog.OpenAnimationSamples()==0&&animationPlayer.output.empty(),"retired animation retained payload/output");
    auto skeleton=catalog.GetSkeleton("WeaponRig");
    Require(skeleton->nodes.front().path.empty()&&skeleton->paths.count("FxAnchor")&&catalog.OpenSkeletons()==1,
      "format 3 Catalog did not resolve the mixed clip Bone path through a root-relative Skeleton");
    Require(directory.meshes[0].part=="PartBody"&&directory.meshes[0].material=="MaterialBody"&&
      directory.meshes[0].file=="custom/geometry/body.author"&&
      directory.meshes[0].vertices==3&&directory.meshes[0].shapes==std::vector<std::string>{"Smile"}&&
      directory.materials[0].file=="custom/materials/body.author"&&
      directory.materials[0].source.path=="assets/edited/body.mat"&&
      directory.materials[0].textures==std::map<std::string,std::string>{{"_BaseMap","TextureBody"}}&&
      directory.textures[0].file.empty()&&
      directory.textures[0].ddsFile=="artist/albedo-final.dds"&&directory.runtime.parts.count("PartBody"),
      "format 3 Catalog resource metadata differs");
    Require(catalog.OpenMeshes()==0&&catalog.OpenMaterials()==0&&catalog.OpenTextures()==0&&catalog.OpenPhysics()==0,
      "format 3 startup opened resource payloads");
    Native::Author shapeAuthor(std::make_shared<A::Catalog>(root));
    const auto& shapePackage=shapeAuthor.package;
    const auto& shapeMesh=shapePackage.meshes.at("PartBody");
    const auto& shapePart=shapePackage.parts.at("PartBody");
    const auto& inheritedPart=shapePackage.parts.at("PartUnhit");
    auto shapeMarker=RuntimePartName(shapePackage,"PartBody",Identity{"assets/base/body.mesh","Body"});
    Require(shapeMesh.shapes==std::vector<std::string>{"Smile"}&&shapeMesh.vertices==3&&
      shapePart.shapes.at("Smile")=="$smile"&&shapeMarker.find("__EFF_SHAPE_")!=std::string::npos&&
      inheritedPart.material.empty()&&inheritedPart.materialSlot==2&&
      shapeAuthor.catalog->OpenMeshes()==0,
      "startup author metadata lost source Material slot or opened native Mesh payload");
    Require(Fails([&]{catalog.GetMesh("PartUnhit");})&&
      Fails([&]{catalog.GetMaterial("MaterialUnhit");})&&
      Fails([&]{catalog.GetTexture("TextureUnhit");})&&
      Fails([&]{catalog.GetPhysics({Identity{"assets/unhit/mesh.mesh","Unhit"}});}),
      "missing unhit resources were not deferred until their own request");
    Require(catalog.OpenMeshes()==0&&catalog.OpenMaterials()==0&&catalog.OpenTextures()==0&&catalog.OpenPhysics()==0,
      "failed unhit resource requests polluted the asset caches");
    auto opened=catalog.GetMaterial("MaterialBody");
    Require(opened->authored.source=="assets/edited/body.mat"&&
      opened->authored.textures==std::map<std::string,std::string>{{"_BaseMap","TextureBody"}}&&
      opened->textureAssets.count("_BaseMap")&&opened->textureAssets.at("_BaseMap")->declaration.ddsFile=="artist/albedo-final.dds",
      "format 3 Catalog did not assemble Material Texture bindings from INI and DDS without a scaffold");
    A::Catalog capped(root,1);
    Require(capped.OpenTextures()==0&&capped.ResourceDeclarations()!=catalog.ResourceDeclarations(),
      "texture limit eagerly opened pixels or did not change the generation identity");
    const auto limited=capped.GetTexture("TextureBody");
    const auto original=catalog.GetTexture("TextureBody");
    Bytes retainedMip(4);limited->dds->ReadAt(limited->ddsReadOffset,retainedMip.data(),retainedMip.size());
    Require(original->replacement.width==2&&limited->replacement.width==1&&
      limited->replacement.height==1&&limited->replacement.mips==1&&limited->replacement.bytes==4&&
      limited->replacement.offset==164&&limited->dds->Size()==4&&retainedMip==Bytes{1,2,3,4}&&
      Read(root/"artist/albedo-final.dds")==dds,
      "native texture catalog did not select the retained mip range without changing the DDS");
    auto materialBefore=Read(root/material.file);auto iniBefore=Read(root/"mod.ini");
    std::string editedIni(iniBefore.begin(),iniBefore.end());
    auto replace=[&](const std::string& old,const std::string& value){
      const auto at=editedIni.find(old);Require(at!=editedIni.npos,"compact INI fixture field absent");
      editedIni.replace(at,old.size(),value);
    };
    replace("source.path=assets/edited/body.mat\nsource.asset=EditedMaterial\n","");
    replace("id=CatalogSmoke\n","id=CatalogSmoke\nassembly_version=1\n");
    replace("visible=1\n","");
    replace("lod.1.path=assets/unhit/lods.fbx\n","lod.path=assets/unhit/lods.fbx\n");
    replace("lod.2.path=assets/unhit/lods.fbx\n","");
    replace("targets=ReplaceUnhit\n","");
    replace("bind.0.source.path=assets/unhit/lods.fbx\nbind.0.source.asset=UnhitLod1\n","");
    replace("dds=artist/albedo-final.dds\n","dds=artist/albedo-final.dds\nfilter=1\n");
    SaveText(root/"mod.ini",editedIni);
    A::Catalog compact(root);
    Require(compact.ResourceDeclarations()==catalog.ResourceDeclarations()&&compact.OpenMaterials()==0&&
      compact.GetMaterial("MaterialBody")->declaration.source.asset=="EditedMaterial",
      "equivalent compact declarations rebuilt resources or lost the lazy Material template");
    auto binding=editedIni.find("texture._BaseMap=TextureBody");Require(binding!=editedIni.npos,"smoke Material binding absent");
    editedIni.replace(binding,strlen("texture._BaseMap=TextureBody"),"texture._BaseMap=TextureAlt");
    SaveText(root/"mod.ini",editedIni);
    A::Catalog rebound(root);auto reboundMaterial=rebound.GetMaterial("MaterialBody");
    Require(rebound.ResourceDeclarations()!=compact.ResourceDeclarations()&&
      reboundMaterial->authored.textures==std::map<std::string,std::string>{{"_BaseMap","TextureAlt"}}&&
      reboundMaterial->textureAssets.at("_BaseMap")==rebound.GetTexture("TextureAlt")&&
      Read(root/material.file)==materialBefore,
      "changing only the INI Material binding required rewriting its author resource");
    Native::Author nativeAuthor(std::make_shared<A::Catalog>(root));
    size_t prepareCalls=0;std::vector<MatAsm::Use> uses{{{1,"PartBody"},"MaterialBody"},{{2,"PartBody"},"MaterialBody"}};
    auto shared=MatAsm::PrepareShared(nativeAuthor,uses,[&](const auto& material,const auto&){++prepareCalls;return DummyMaterialInput(material);});
    Require(shared.references.size()==2&&shared.inputs.size()==1&&prepareCalls==1,
      "one sparse Material edit generated duplicate variants for multiple Renderer uses");
    size_t hitPrepareCalls=0;auto hitOnly=MatAsm::PrepareShared(nativeAuthor,{uses.front()},
      [&](const auto& material,const auto&){++hitPrepareCalls;return DummyMaterialInput(material);});
    Require(hitOnly.references.size()==1&&hitOnly.inputs.size()==1&&hitPrepareCalls==1&&
        hitOnly.references.at(uses.front().key)==hitOnly.inputs.begin()->second.asset,
      "matched PFB material preparation opened resources outside its Renderer uses");
    std::vector<MatAsm::Use> equivalentUses{{{3,"PartBody"},"MaterialBody"},{{4,"PartBody"},"MaterialTwin"}};
    auto equivalentBuilder=[](const auto&,const auto&){return DummyMaterialInput("CAB-equivalent",7,Bytes{4,5,6});};
    auto equivalent=MatAsm::PrepareShared(nativeAuthor,equivalentUses,equivalentBuilder);
    Require(equivalent.references.size()==2&&equivalent.inputs.size()==1&&equivalent.variants==1,
      "equivalent Material inputs with distinct View objects were not deduplicated");
    auto conflictingBytes=[](const auto& material,const auto&){
      return DummyMaterialInput("CAB-equivalent",7,material.declaration.id=="MaterialBody"?Bytes{4,5,6}:Bytes{4,5,7});};
    Require(Fails([&]{MatAsm::PrepareShared(nativeAuthor,equivalentUses,conflictingBytes);}),
      "different Material bytes with the same CAB were accepted");
    auto conflictingIdentity=[](const auto& material,const auto&){
      return DummyMaterialInput("CAB-equivalent",material.declaration.id=="MaterialBody"?7:8,Bytes{4,5,6});};
    Require(Fails([&]{MatAsm::PrepareShared(nativeAuthor,equivalentUses,conflictingIdentity);}),
      "different Material assets with the same CAB were accepted");
    auto left=MatAsm::PrepareShared(nativeAuthor,{equivalentUses[0]},equivalentBuilder);
    auto right=MatAsm::PrepareShared(nativeAuthor,{equivalentUses[1]},equivalentBuilder);
    MatAsm::Merge(left,std::move(right));
    Require(left.references.size()==2&&left.inputs.size()==1,
      "equivalent Material inputs failed to merge across dependency groups");
    auto conflictLeft=MatAsm::PrepareShared(nativeAuthor,{equivalentUses[0]},equivalentBuilder);
    auto conflictRight=MatAsm::PrepareShared(nativeAuthor,{equivalentUses[1]},conflictingBytes);
    Require(Fails([&]{MatAsm::Merge(conflictLeft,std::move(conflictRight));}),
      "different Material bytes with the same CAB were merged across dependency groups");
    {auto cloneIni=editedIni;auto marker=cloneIni.find("persist $anim_speed_shared=1");Require(marker!=cloneIni.npos,"sample clone default marker absent");
      cloneIni.insert(marker,"persist $anim_speed_clone=1\n");
      cloneIni+="\n[Animationclone]\nlabel=Clone\nduration=1\nspeed_variable=$anim_speed_clone\nspeed=1\nloop=1\nautoplay=0\ntrack.0=$mat\ntrack.1=$smile\nbone.0.skeleton=WeaponRig\nbone.0.path=WeaponRoot/FxAnchor\nsamples=ResourceSamples_shared\n";
      SaveText(root/"mod.ini",cloneIni);A::Catalog samplesCatalog(root);const auto& clips=samplesCatalog.Directory().runtime.animations;
      Require(samplesCatalog.OpenAnimationSamples()==0&&clips.at("shared").sampleSource==clips.at("clone").sampleSource,"two clips eagerly loaded or duplicated a shared sample source");
      auto held=clips.at("shared").sampleSource->Open();Require(held==clips.at("clone").sampleSource->Open()&&samplesCatalog.OpenAnimationSamples()==1,"two clips decoded separate sample payloads");
      held.reset();Require(samplesCatalog.OpenAnimationSamples()==0,"sample cache retained unused payload");SaveText(root/"mod.ini",editedIni);}
    {EiemAnimationSamples::Source broken;size_t attempts=0;broken.read=[&]()->EiemAnimationSamples::Data{++attempts;throw std::runtime_error("invalid fixture samples");};
      Require(Fails([&]{broken.Open();})&&Fails([&]{broken.Open();})&&attempts==1,"invalid animation payload was repeatedly read every frame");}
    {
      auto bindingIni=editedIni;
      const std::string oldBinding="bone.0.skeleton=WeaponRig\nbone.0.path=FxAnchor\n";
      auto position=bindingIni.find(oldBinding);Require(position!=bindingIni.npos,"animation binding fixture absent");
      bindingIni.erase(position,oldBinding.size());
      D::Writer bindings;bindings.N(1);bindings.N(0);bindings.N(1);bindings.S("WeaponRig");bindings.S("FxAnchor");
      Bytes wrapped{'E','F','F','A','N','M','2',0};PutU32(wrapped,unsigned(bindings.b.size()));
      wrapped.insert(wrapped.end(),bindings.b.begin(),bindings.b.end());wrapped.insert(wrapped.end(),samples.b.begin(),samples.b.end());
      Save(root/"animations/shared.effanim",wrapped);SaveText(root/"mod.ini",bindingIni);
      const auto scanSnapshotBytes=SnapshotBytes();
      A::Catalog indexed(root);const auto& clip=indexed.Directory().runtime.animations.at("shared");
      Require(SnapshotBytes()==scanSnapshotBytes,"binding scan copied the sampled animation payload to a temporary snapshot");
      Require(clip.boneTracks.size()==1&&clip.boneTracks.front().node==1&&indexed.OpenAnimationSamples()==0,
        "animation resource bindings were not read independently of samples");
      Require(indexed.GetSkeleton("WeaponRig")->paths.count("FxAnchor"),"animation Skeleton binding did not resolve");
      auto decoded=clip.sampleSource->Open();Require(decoded->bone.size()==1,"animation payload did not decode");
      bindings.b[16]=0;Bytes wrong{'E','F','F','A','N','M','2',0};PutU32(wrong,unsigned(bindings.b.size()));
      wrong.insert(wrong.end(),bindings.b.begin(),bindings.b.end());wrong.insert(wrong.end(),samples.b.begin(),samples.b.end());
      Save(root/"animations/shared.effanim",wrong);A::Catalog mismatch(root);
      Require(Fails([&]{mismatch.GetSkeleton("WeaponRig");}),"changed Skeleton node index silently bound to a different node");
      Save(root/"animations/shared.effanim",samples.b);SaveText(root/"mod.ini",editedIni);
    }
    {A::Catalog cache(root);auto kept=cache.GetMaterial("MaterialBody");auto idle=cache.GetMaterial("MaterialTwin");idle.reset();
      auto trimmed=cache.TrimUnusedAssetCaches();Require(trimmed.materials==1&&cache.OpenMaterials()==1&&cache.OpenTextures()==1,"retiring one target failed to trim only unleased assets");
      auto textureLease=kept->textureAssets.at("_BaseMap");kept.reset();trimmed=cache.TrimUnusedAssetCaches();
      Require(trimmed.materials==1&&cache.OpenTextures()==1&&textureLease->dds,"active Texture lease was evicted");
      textureLease.reset();cache.TrimUnusedAssetCaches();Require(cache.OpenMaterials()==0&&cache.OpenTextures()==0,"unused Texture/DDS retained until entire Mod retirement");
      const auto ddsFile=root/"artist/albedo-final.dds";const auto written=std::filesystem::last_write_time(ddsFile);
      const auto changedByte=static_cast<unsigned char>(dds.back()^0x7f);
      {std::fstream stream(ddsFile,std::ios::binary|std::ios::in|std::ios::out);stream.seekp(-1,std::ios::end);
        stream.put(static_cast<char>(changedByte));stream.close();Require(bool(stream),"cannot overwrite DDS fixture");}
      std::filesystem::last_write_time(ddsFile,written);
      Require(Fails([&]{cache.GetTexture("TextureAlt");}),"trimmed cache silently mixed changed DDS into the old generation");
      A::Catalog next(root);auto replacement=next.GetTexture("TextureAlt");
      unsigned char readBack=0;replacement->dds->ReadAt(replacement->dds->Size()-1,&readBack,1);
      Require(readBack==changedByte,"new generation did not read the overwritten DDS bytes");}
    {A::Catalog cache(root);size_t preparations=0;
      auto resolve=[&](const A::Texture& texture){++preparations;
        auto native=std::make_shared<A::Texture>(texture);
        native->cab="CAB-author-texture";native->id=7;
        auto size=texture.dds->Size();
        native->input=std::make_shared<const EiemInputSpanView::View>(
          std::vector<EiemInputSpanView::Span>{{0,0,size,{}}},std::vector<size_t>{size},
          [dds=texture.dds](size_t,size_t at,unsigned char* out,size_t n){dds->ReadAt(at,out,n);});
        return native;};
      auto firstTexture=cache.GetTexture("TextureAlt",resolve);
      Require(cache.GetTexture("TextureBody",resolve)==firstTexture&&cache.OpenTextures()==1,
        "two DDS declarations with the same source and sampler created separate native textures");
      std::weak_ptr<const A::Texture> published=firstTexture;
      auto view=firstTexture->input;
      EiemDemandSharedGraph::Graph graph;
      {EiemDemandSharedGraph::Input input{100,1,"eff/texture.ab",firstTexture->cab,view,{}};
       input.texture=firstTexture;
       graph.Commit({input},{{1,{100}},{2,{100}}},{});}
      firstTexture.reset();
      graph.RetireUnreachable({2});
      cache.TrimUnusedAssetCaches();
      auto reopened=cache.GetTexture("TextureBody",resolve);
      Require(preparations==1&&reopened==published.lock()&&reopened->input==view,
        "active Texture was copied and prepared again after one Prefab retired");
      reopened.reset();view.reset();
      graph.RetireUnreachable({});
      cache.TrimUnusedAssetCaches();
      Require(published.expired()&&cache.OpenTextures()==0,"last Prefab left the Texture cached");
      std::cout<<"PASS live Texture input: DDS aliases share one preparation across two Prefabs and release after the last owner\n";}
    {
      auto distinct=editedIni;
      const std::string sameTexture="[TextureAlt]\ndds=artist/albedo-final.dds\n";
      const auto position=distinct.find(sameTexture);
      Require(position!=distinct.npos,"DDS alias fixture is absent");
      distinct.insert(position+sameTexture.size(),"wrap=1\n");
      distinct+="\n[TextureOtherSource]\ndds=artist/albedo-final.dds\n"
        "source.path=assets/edited/other.tex\nsource.asset=OtherTexture\n";
      SaveText(root/"mod.ini",distinct);
      A::Catalog cache(root);
      auto body=cache.GetTexture("TextureBody");
      auto clamped=cache.GetTexture("TextureAlt");
      auto another=cache.GetTexture("TextureOtherSource");
      Require(body!=clamped&&body!=another&&clamped->settings.wrap==1&&
        another->source.asset=="OtherTexture"&&cache.OpenTextures()==3,
        "different DDS sampling or native templates shared one Texture");
      Require(body->dds==clamped->dds&&body->dds==another->dds,
        "DDS sampling variants copied the same immutable pixel source");
      SaveText(root/"mod.ini",editedIni);
    }
    {auto gameRoot=root/"game-reference";auto source=material;source.id="MaterialGame";source.file="materials/game.effmat";
      Save(gameRoot/source.file,F::Encode(2,M::EncodeMaterial(source),authorMaterial));
      SaveText(gameRoot/"mod.ini","[Mod]\nformat=3\nid=GameTexture\ncontrols=ini\n[MaterialGame]\npath=materials/game.effmat\nsource.path=assets/edited/body.mat\nsource.asset=EditedMaterial\ntexture._BaseMap=TextureGame\n[TextureGame]\nsource.path=assets/game/star.png\nsource.asset=Star\n");
      auto sourceCatalog=std::make_shared<A::Catalog>(gameRoot);Native::Author sourceAuthor(sourceCatalog);size_t resolves=0;
      auto resolver=[&](const A::Texture& input)->std::shared_ptr<const A::Texture>{++resolves;Require(input.GameOwned()&&!input.dds&&!input.input,"game Texture opened an author payload");
        auto resolved=std::make_shared<A::Texture>(input);resolved->cab="CAB-11111111111111111111111111111111";resolved->id=7;return resolved;};
      auto result=MatAsm::PrepareShared(sourceAuthor,{{{1,"Part"},"MaterialGame"}},[&](const auto& material,const auto&){auto input=DummyMaterialInput(material);input.dependencies.insert(material.textures.at("_BaseMap"));return input;},resolver);
      Require(result.inputs.size()==1&&result.textures.inputs.empty()&&resolves==1,"logical game Texture was copied into an author carrier");
      auto resolved=sourceCatalog->GetTexture("TextureGame",resolver);Require(resolves==1&&resolved->id==7&&!resolved->input&&!resolved->dds,"logical game Texture reference was reloaded");
      const auto originalIni=Read(gameRoot/"mod.ini");
      const std::string gameIni(originalIni.begin(),originalIni.end());
      const auto oversizedHeader=EiemDdsTexture::Header(128,128,1,25,false);
      auto oversizedDds=oversizedHeader;
      oversizedDds.resize(oversizedHeader.size()+EiemDdsTexture::MipBytes(128,128,1,25));
      Save(gameRoot/"textures/oversized.dds",oversizedDds);
      SaveText(gameRoot/"mod.ini",gameIni+"dds=textures/oversized.dds\n");
      auto cappedCatalog=std::make_shared<A::Catalog>(gameRoot,64);
      Native::Author cappedAuthor(cappedCatalog);
      auto capped=MatAsm::PrepareShared(cappedAuthor,{{{1,"Part"},"MaterialGame"}},[&](const auto& material,const auto&){
        auto input=DummyMaterialInput(material);
        Require(material.textures.at("_BaseMap")==EiemNativeInput::NativeReference{resolved->cab,resolved->id},
          "capped DDS lost the logical game Texture binding");
        input.dependencies.insert(material.textures.at("_BaseMap"));return input;},resolver);
      Require(capped.inputs.size()==1&&capped.textures.inputs.empty()&&resolves==2,
        "capped DDS scheduled an author texture carrier instead of its game Texture");
      SaveText(gameRoot/"mod.ini",gameIni);
      Require(Fails([&]{auto ini=Read(gameRoot/"mod.ini");std::string text(ini.begin(),ini.end());text+="filter=2\n";SaveText(gameRoot/"mod.ini",text);A::Catalog invalid(gameRoot);}),"game Texture declaration accepted author sampling edits without DDS");
      std::cout<<"PASS independent Material game Texture binding: logical identity only, no DDS/scaffold/carrier, shared native reference and oversized single-mip fallback\n";
    }
    // Issue #35 regression: EiemComposedPackage::Compose preserves materialTracks and material.* program bindings
    // so conditional hidden parts with explicit material tracks are not classified as lazyParts.
    {
      auto makeAuthor = [](const std::string& id, bool useProgramBinding) {
        Package p;
        p.id = id;
        p.root = std::filesystem::u8path("mods/" + id);
        auto res = std::make_shared<Resource>();
        res->bytes = Bytes{'m', 'a', 't'};
        p.resources.emplace("materials/matx.effmat", res);
        p.resources.emplace("materials/lazy.effmat", res);
        p.resources.emplace("meshes/body.effres", res);
        Mesh m; m.resource = "meshes/body.effres"; m.vertices = 1234;
        p.meshes.emplace("MeshBody", m);
        Material mx; mx.resource = "materials/matx.effmat"; mx.source = {"assets/body.mat", "MatX"};
        Material ml; ml.resource = "materials/lazy.effmat"; ml.source = {"assets/lazy.mat", "MatLazy"};
        p.materials.emplace("MaterialX", mx);
        p.materials.emplace("MaterialLazy", ml);
        p.defaults["$flag"] = 0.0;
        p.defaults["$warm"] = 0.0;
        std::string parseErr;
        auto hiddenExpr = EiemExpressionParser("$flag == 1", parseErr).Parse();
        Require(hiddenExpr && parseErr.empty(), "Issue #35 test expression parse failed");
        Part trackedPart; trackedPart.mesh = "MeshBody"; trackedPart.material = "MaterialX"; trackedPart.visible = hiddenExpr;
        Part lazyPart; lazyPart.mesh = "MeshBody"; lazyPart.material = "MaterialLazy"; lazyPart.visible = hiddenExpr;
        p.parts.emplace("PartTracked", trackedPart);
        p.parts.emplace("PartLazy", lazyPart);
        Rule rule; rule.targets.emplace(0, Identity{"assets/" + id + "/body.asset", "body"});
        rule.parts = {"PartTracked", "PartLazy"};
        p.rules.emplace("RuleBody", rule);
        if (!useProgramBinding) {
          MaterialTrack tr;
          tr.material = "MaterialX";
          tr.property = "_UseEmission";
          tr.kind = "FLOAT";
          tr.component = 0;
          tr.part = "PartTracked";
          tr.sampleVariable = "$sample_in";
          tr.dependencies = {"$dep_a", "$flag"};
          p.materialTracks.emplace("$warm", tr);
        } else {
          auto prog = std::make_shared<EiemControlProgram::Program>();
          EiemControlProgram::Binding b;
          b.id = "BindMat";
          b.target = "material.float._Glow";
          b.material = "MaterialX";
          b.part = "PartTracked";
          b.variable = "$warm";
          prog->bindings.push_back(b);
          p.program = prog;
        }
        return p;
      };
      const auto pkgA = makeAuthor("ModTrackA", false);
      const auto pkgB = makeAuthor("ModTrackB", true);
      const auto composed = EiemComposedPackage::Compose({pkgA, pkgB}, true, false);
      const auto prefA = EiemComposedPackage::Prefix(pkgA.id);
      const auto prefB = EiemComposedPackage::Prefix(pkgB.id);
      const std::string warmKeyA = "$" + prefA + "warm";
      Require(composed.materialTracks.count(warmKeyA) == 1,
              "Compose dropped MaterialTrack entry (Issue #35)");
      const auto& trA = composed.materialTracks.at(warmKeyA);
      const std::string trackedPartA = prefA + "PartTracked";
      const std::string lazyPartA = prefA + "PartLazy";
      Require(trA.material == composed.parts.at(trackedPartA).material &&
              trA.part == trackedPartA &&
              trA.sampleVariable == "$" + prefA + "sample_in" &&
              trA.dependencies.count("$" + prefA + "dep_a") == 1 &&
              trA.dependencies.count("$" + prefA + "flag") == 1,
              "Compose mis-mapped MaterialTrack material/part/variables");
      Require(!EiemMaterialSwitch::IsLazyMaterialPart(composed, trackedPartA, composed.parts.at(trackedPartA)),
              "Tracked conditional hidden part was still classified as lazy");
      Require(EiemMaterialSwitch::IsLazyMaterialPart(composed, lazyPartA, composed.parts.at(lazyPartA)),
              "Untracked conditional hidden part lost lazy classification");
      const std::string trackedPartB = prefB + "PartTracked";
      const std::string lazyPartB = prefB + "PartLazy";
      Require(!EiemMaterialSwitch::IsLazyMaterialPart(composed, trackedPartB, composed.parts.at(trackedPartB)),
              "Program material.* binding did not exempt conditional hidden part in composed package");
      Require(EiemMaterialSwitch::IsLazyMaterialPart(composed, lazyPartB, composed.parts.at(lazyPartB)),
              "Untracked conditional hidden part in Mod B lost lazy classification");
      // Also verify ternary expression third-child rewriting (clamp/lerp/smoothstep),
      // RuntimeVisibility on ternary third operand, and p.effects preservation in Compose().
      {
        Package pkgFx = pkgA;
        pkgFx.id = "ModTernaryFx";
        std::string err3;
        auto clampExpr = EiemExpressionParser("clamp(0.5, 0, $flag) > 0", err3, nullptr, true).Parse();
        Require(clampExpr && err3.empty(), "Ternary clamp expression parse failed");
        Require(RuntimeVisibility(*clampExpr),
                "RuntimeVisibility missed variable in ternary expression third child");
        pkgFx.parts.at("PartLazy").visible = clampExpr;
        EffectAttachment eff{};
        eff.id = "FxAura";
        eff.part = "PartLazy";
        eff.variable = "$flag";
        eff.audioLoop = "AudioAura";
        eff.autoplay = true;
        pkgFx.effects.emplace("FxAura", eff);
        const auto compFx = EiemComposedPackage::Compose({pkgFx, pkgB}, true, false);
        const auto prefFx = EiemComposedPackage::Prefix(pkgFx.id);
        const std::string compPart = prefFx + "PartLazy";
        Require(RuntimeVisibility(*compFx.parts.at(compPart).visible),
                "Composed ternary visibility expression lost RuntimeVisibility");
        EiemVariables evOn{{"$" + prefFx + "flag", 1.0}};
        EiemVariables evOff{{"$" + prefFx + "flag", 0.0}};
        Require(compFx.parts.at(compPart).visible->Evaluate(evOn) != 0.0 &&
                compFx.parts.at(compPart).visible->Evaluate(evOff) == 0.0,
                "Composed ternary visibility expression did not rewrite third-child variable prefix");
        const std::string compFxKey = prefFx + "FxAura";
        Require(compFx.effects.count(compFxKey) == 1 &&
                compFx.effects.at(compFxKey).id == compFxKey &&
                compFx.effects.at(compFxKey).part == compPart &&
                compFx.effects.at(compFxKey).variable == "$" + prefFx + "flag" &&
                compFx.effects.at(compFxKey).audioLoop == "AudioAura",
                "Compose dropped or mis-prefixed package effects");
      }
      std::cout << "PASS Issue #35: Compose preserves materialTracks, material.* bindings, ternary expr third child, and effects\n";
    }
    // Issue #36 regression: Catalog::CollectTelemetry retains vertex/shape counts after TrimUnusedAssetCaches(),
    // ignores unbuilt pre-warm textures (!input), and deduplicates shared texture VRAM across Mods.
    {
      A::Catalog cat1(root);
      A::Catalog cat2(root);
      // 1) Pre-warm unbuilt DDS texture (input == nullptr) must NOT be counted as loaded VRAM.
      auto prewarm = cat1.GetTexture("TextureBody");
      Require(prewarm && !prewarm->input, "DDS pre-warm texture unexpectedly had native input");
      uint32_t declTex = 0, loadedTex = 0, maxDim = 0, k4 = 0, k8 = 0, nonStream = 0, shapes = 0, uniqueMeshes = 0;
      uint64_t loadedVram = 0, uniqInstVram = 0, uniqActVram = 0, verts = 0;
      Require(cat1.CollectTelemetry(declTex, loadedTex, maxDim, k4, k8, nonStream,
                                    loadedVram, uniqInstVram, uniqActVram, verts, shapes, uniqueMeshes),
              "CollectTelemetry failed on uncontended catalog");
      Require(loadedTex == 0 && loadedVram == 0,
              "Unbuilt pre-warm DDS texture was counted as loaded VRAM (Issue #36)");
      prewarm.reset();
      cat1.TrimUnusedAssetCaches();

      // 2) Vertex & shape counts for non-shape-controlled plain meshes survive TrimUnusedAssetCaches().
      {
        auto plainRoot = root / "telemetry-plain";
        D::MeshAsset plainMesh = mesh;
        plainMesh.part = "PartPlain";
        plainMesh.file = "meshes/plain.effres";
        plainMesh.vertices = 4567;
        plainMesh.indices = 9000;
        plainMesh.shapes = {"Blink"};
        Bytes plainNative{1, 2, 3};
        Bytes plainAuthor{'E', 'F', 'F', 'M', 'E', 'S', 'H', 0, 6, 0, 0, 0};
        plainMesh.nativeBytes = plainNative.size();
        plainMesh.authorBytes = plainAuthor.size();
        auto plainAuthHash = Sha(plainAuthor.data(), plainAuthor.size());
        plainMesh.authorHash = Hex(plainAuthHash.data(), plainAuthHash.size());
        plainNative.insert(plainNative.end(), plainAuthor.begin(), plainAuthor.end());
        Save(plainRoot / plainMesh.file, F::Encode(1, M::EncodeMesh(plainMesh), plainNative));
        Save(plainRoot / "materials/body.author", F::Encode(2, M::EncodeMaterial(material), authorMaterial));
        Save(plainRoot / "artist/albedo-final.dds", dds);
        SaveText(plainRoot / "mod.ini",
                 "[Mod]\nformat=3\nid=PlainTelemetry\ncontrols=ini\n"
                 "[MeshPlain]\npath=meshes/plain.effres\n"
                 "[MaterialBody]\npath=materials/body.author\nsource.path=assets/edited/body.mat\nsource.asset=EditedMaterial\n"
                 "[PartPlain]\nmesh=MeshPlain\nmaterial=MaterialBody\nvisible=1\n"
                 "[ReplacePlain]\ntarget.path=assets/base/plain.mesh\ntarget.asset=Plain\nparts=PartPlain\n");
        A::Catalog plainCat(plainRoot);
        uint32_t pDecl = 0, pLoad = 0, pMax = 0, p4k = 0, p8k = 0, pNs = 0, pShapes = 0, pUniq = 0;
        uint64_t pVram = 0, pUi = 0, pUa = 0, pVerts = 0;
        Require(plainCat.CollectTelemetry(pDecl, pLoad, pMax, p4k, p8k, pNs, pVram, pUi, pUa, pVerts, pShapes, pUniq),
                "Plain catalog CollectTelemetry failed");
        Require(pVerts == 0 && pUniq == 1, "Unopened plain mesh should start at 0 verts with 1 unique mesh file");
        auto bones = plainCat.BonePalette("PartPlain");
        Require(bones.empty(), "Plain mesh BonePalette unexpected bones");
        plainCat.TrimUnusedAssetCaches();
        Require(plainCat.OpenMeshes() == 0, "TrimUnusedAssetCaches did not release mesh cache");
        Require(plainCat.CollectTelemetry(pDecl, pLoad, pMax, p4k, p8k, pNs, pVram, pUi, pUa, pVerts, pShapes, pUniq),
                "Plain catalog CollectTelemetry failed after trim");
        Require(pVerts == 4567 && pShapes == 1 && pUniq == 1,
                "CollectTelemetry zeroed vertex/shape count after TrimUnusedAssetCaches (Issue #36)");
      }

      // 3) Cross-Mod shared texture VRAM deduplication by contentHash.
      auto buildSharedTex = [&](const A::Texture& tex) -> std::shared_ptr<const A::Texture> {
        auto built = std::make_shared<A::Texture>(tex);
        built->cab = "CAB-shared-vram-test";
        built->id = 42;
        built->contentHash = "shared_content_hash_abcdef";
        auto size = tex.dds ? tex.dds->Size() : size_t(16);
        built->input = std::make_shared<const EiemInputSpanView::View>(
            std::vector<EiemInputSpanView::Span>{{0, 0, size, {}}}, std::vector<size_t>{size},
            [](size_t, size_t, unsigned char*, size_t) {});
        return built;
      };
      auto t1 = cat1.GetTexture("TextureBody", buildSharedTex);
      auto t2 = cat2.GetTexture("TextureBody", buildSharedTex);
      Require(t1 && t1->input && t2 && t2->input, "Shared texture fixtures failed to build");
      std::unordered_set<std::string> seenInst, seenAct;
      uint64_t lv1 = 0, ui1 = 0, ua1 = 0, lv2 = 0, ui2 = 0, ua2 = 0;
      // Mod 1 idle (not active in scene), Mod 2 active in scene:
      // Installed total must count shared texture ONCE (on Mod 1); Active total must STILL count it on Mod 2!
      Require(cat1.CollectTelemetry(declTex, loadedTex, maxDim, k4, k8, nonStream,
                                    lv1, ui1, ua1, verts, shapes, uniqueMeshes, &seenInst, nullptr),
              "CollectTelemetry failed on cat1");
      Require(cat2.CollectTelemetry(declTex, loadedTex, maxDim, k4, k8, nonStream,
                                    lv2, ui2, ua2, verts, shapes, uniqueMeshes, &seenInst, &seenAct),
              "CollectTelemetry failed on cat2");
      Require(lv1 > 0 && lv2 == lv1 && ui1 == lv1 && ui2 == 0 && ua1 == 0 && ua2 == lv2,
              "Cross-Mod texture VRAM deduplication mismatch (Issue #36)");
      // 4) Distinct native CAB/PathID textures sharing identical contentHash (e.g. different sRGB/sampler)
      //    must NOT be over-deduplicated in VRAM totals.
      {
        A::Catalog cat3(root);
        auto buildDistinctCabTex = [&](const A::Texture& tex) -> std::shared_ptr<const A::Texture> {
          auto built = std::make_shared<A::Texture>(tex);
          built->cab = "CAB-distinct-sampler-build";
          built->id = 99;
          built->contentHash = "shared_content_hash_abcdef";
          auto size = tex.dds ? tex.dds->Size() : size_t(16);
          built->input = std::make_shared<const EiemInputSpanView::View>(
              std::vector<EiemInputSpanView::Span>{{0, 0, size, {}}}, std::vector<size_t>{size},
              [](size_t, size_t, unsigned char*, size_t) {});
          return built;
        };
        auto t3 = cat3.GetTexture("TextureBody", buildDistinctCabTex);
        Require(t3 && t3->input, "Distinct CAB texture fixture failed to build");
        uint64_t lv3 = 0, ui3 = 0, ua3 = 0;
        Require(cat3.CollectTelemetry(declTex, loadedTex, maxDim, k4, k8, nonStream,
                                      lv3, ui3, ua3, verts, shapes, uniqueMeshes, &seenInst, &seenAct),
                "CollectTelemetry failed on cat3");
        Require(lv3 == lv1 && ui3 == lv3 && ua3 == lv3,
                "Distinct CAB/PathID texture with matching contentHash was over-deduplicated");
      }
      std::cout << "PASS Issue #36: persistent mesh vertex telemetry across Trim, unbuilt texture filter, and CAB-first cross-Mod VRAM dedup\n";
    }
    std::filesystem::remove_all(root);
    std::cout<<"PASS format 3 Catalog defers missing unhit Mesh/Material/Texture/Physics files and reads mod.ini without assets.bin\n";
    return 0;
  }catch(const std::exception& error){std::error_code ignored;std::filesystem::remove_all(root,ignored);
    std::cerr<<"FAIL: "<<error.what()<<'\n';return 1;}
}

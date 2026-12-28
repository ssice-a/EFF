#define main StaticAssemblyFixtureMain
#include "static_mesh_assembly_smoke.cpp"
#undef main
#include "../../src/eiem_native_random_access.h"
#include "../../src/eiem_demand_target_lookup.h"
#include "../../src/eiem_native_serialized_splice.h"
#include "../../src/eiem_mesh_target_directory.h"
#include "../../src/eiem_demand_mesh_preparation.h"
#include "../../src/eiem_author_mesh_bundle.h"
#include "../../src/eiem_native_splice_view.h"
#include "../../src/eiem_native_object_graft.h"
#include "../../src/eiem_demand_native_assembly.h"
#include "../../src/eiem_demand_material_assembly.h"
#include "../../src/eiem_demand_material_build.h"
#include <chrono>
#include <random>

namespace R=EiemNativeRandomAccess;
namespace S=EiemNativeSpliceView;
template<class F> void RejectRead(F&& f,const char* label) {
  bool rejected=false;try{f();}catch(const std::exception&){rejected=true;}
  Require(rejected,std::string("invalid partial input accepted: ")+label);
}
void ExactContainerPreloads() {
  Fixture fixture;SetString(fixture.T(200),Child(fixture.T(200),fixture.V(200),"m_Name"),"Water");
  for(int64_t id:{201,202}){fixture.Add(id,6);SetString(fixture.T(id),Child(fixture.T(id),fixture.V(id),"m_Name"),"Water");}
  fixture.SetList(300,"m_PreloadTable",{10,200,200,20,201});
  auto& container=ArrayValue(fixture.T(300),Child(fixture.T(300),fixture.V(300),"m_Container"));
  for(auto& row:container.children){auto& info=Child(fixture.T(300),row,"second");const auto& name=Child(fixture.T(300),row,"first");
    auto path=Text(name.raw.data(),name.raw.size());
    SetInteger(fixture.T(300),Child(fixture.T(300),info,"preloadIndex"),path=="assets/a.prefab"?0:3);
    SetInteger(fixture.T(300),Child(fixture.T(300),info,"preloadSize"),path=="assets/a.prefab"?3:path=="assets/b.prefab"?2:0);
  }
  auto inspect=[&](const char* path){auto input=Bundle(fixture.BytesOf(),fixture.cab);
    R::Reader reader(input.size(),[&](size_t at,unsigned char* out,size_t size){std::memcpy(out,input.data()+at,size);});
    const auto& member=reader.directory.members.at(0);auto layout=reader.Layout(member);
    return reader.ContainerPreloads(member,layout,path);
  };
  Require(inspect("assets/a.prefab")==std::vector<NativeReference>{{fixture.cab,10},{fixture.cab,200}},
    "prefab preload lookup lost exact path ownership or failed to deduplicate repeated Material references");
  Require(inspect("assets/b.prefab")==std::vector<NativeReference>{{fixture.cab,20},{fixture.cab,201}},
    "same-name Material from another prefab entered the requested container scope");
  Require(inspect("assets/missing.prefab").empty(),"missing prefab fell back to unrelated named objects");
  {
    auto input=Bundle(fixture.BytesOf(),fixture.cab);
    R::Reader reader(input.size(),[&](size_t at,unsigned char* out,size_t size){std::memcpy(out,input.data()+at,size);});
    const auto& member=reader.directory.members.at(0);
    EiemDemandTargetLookup::Inspection inspection;
    Require(!inspection.ContainerRows(reader,member,"assets/a.prefab").empty(),"direct resource address missing from the native container");
    Require(inspection.ContainerPreloads(reader,member,"assets/a.prefab").count({fixture.cab,200}),"first embedded resource missing");
    reader.DiscardDecodedCache();const auto bytes=reader.stats.encodedBytes;
    Require(inspection.ContainerPreloads(reader,member,"assets/b.prefab")==std::set<NativeReference>{{fixture.cab,20},{fixture.cab,201}},
      "shared container table leaked references from another Prefab");
    Require(inspection.ContainerRows(reader,member,"assets/missing.prefab").empty(),"missing direct resource gained a container record");
    Require(reader.stats.encodedBytes==bytes,"second resource in the same Bundle reread the native container or preload table");
  }
  auto& info=Child(fixture.T(300),container.children[0],"second");
  SetInteger(fixture.T(300),Child(fixture.T(300),info,"preloadSize"),6);
  RejectRead([&]{inspect("assets/a.prefab");},"container preload size");
  Require(inspect("assets/b.prefab").size()==2,"invalid unrelated container blocked an exact valid preload range");
  SetInteger(fixture.T(300),Child(fixture.T(300),info,"preloadSize"),0);
  SetInteger(fixture.T(300),Child(fixture.T(300),info,"preloadIndex"),uint64_t(-1));
  RejectRead([&]{inspect("assets/a.prefab");},"negative container preload index");
  std::cout<<"PASS exact container preload ownership, same-name prefab isolation, duplicate references and invalid ranges\n";
}
void SharedTargetInspection(){
  Fixture fixture;fixture.SetList(300,"m_PreloadTable",{100,100});
  auto& preload=ArrayValue(fixture.T(300),Child(fixture.T(300),fixture.V(300),"m_PreloadTable"));
  SetReference(fixture.T(300),preload.children.back(),{"unity_builtin_extra",101},fixture.refs,fixture.cab);
  auto& rows=ArrayValue(fixture.T(300),Child(fixture.T(300),fixture.V(300),"m_Container"));
  for(auto& row:rows.children){auto& info=Child(fixture.T(300),row,"second");SetInteger(fixture.T(300),Child(fixture.T(300),info,"preloadIndex"),0);SetInteger(fixture.T(300),Child(fixture.T(300),info,"preloadSize"),2);}
  auto input=EndfieldInput::Encode(EiemAuthorMeshBundle::EnvelopeHeader(),{{fixture.cab,4,fixture.BytesOf()}});R::Limits limits;limits.cacheBytes=0;
  R::Reader reader(input.size(),[&](size_t at,unsigned char* out,size_t n){std::memcpy(out,input.data()+at,n);},limits);
  EiemDemandTargetLookup::Inspection inspection;
  for(unsigned i=0;i<325;++i){Require(inspection.Find(reader,{"assets/missing"+std::to_string(i),"Mesh"},[](const auto&,const auto&,auto&){return false;}).empty(),"missing target gained unrelated Mesh");if(!i)limits.readBytes=reader.stats.encodedBytes;}
  // No extra encoded reads for another missing path, even with no decoded cache.
  Require(reader.stats.encodedBytes==limits.readBytes,"multi-target discovery reread native container fields");
  auto target=inspection.Find(reader,{"assets/a.prefab","Static"},[](const auto&,const auto&,auto&)->bool{
    throw std::runtime_error("engine preload was treated as a game Mesh dependency");});
  Require(!target.empty(),"preload Mesh target missing after absent queries");
  auto bytes=reader.stats.encodedBytes;
  auto again=inspection.Find(reader,{"assets/a.prefab","Static"},[](const auto&,const auto&,auto&){return false;});
  Require(again.size()==target.size()&&reader.stats.encodedBytes==bytes,"positive target reread preload table or Mesh name");
  Require(inspection.Find(reader,{"assets/a.prefab","WrongName"},[](const auto&,const auto&,auto&){return false;}).empty(),"cached Mesh bypassed requested asset identity");
  Fixture external;external.cab="CAB-external";
  auto nativeExternal=EndfieldInput::Encode(EiemAuthorMeshBundle::EnvelopeHeader(),{{external.cab,4,external.BytesOf()}});
  R::Reader second(nativeExternal.size(),[&](size_t at,unsigned char* out,size_t n){std::memcpy(out,nativeExternal.data()+at,n);});
  Fixture carrier;
  auto& entries=ArrayValue(carrier.T(300),Child(carrier.T(300),carrier.V(300),"m_Container"));
  auto& info=Child(carrier.T(300),entries.children.back(),"second");
  SetReference(carrier.T(300),Child(carrier.T(300),info,"asset"),{external.cab,100},carrier.refs,carrier.cab);
  SetInteger(carrier.T(300),Child(carrier.T(300),info,"preloadSize"),0);
  auto nativeCarrier=EndfieldInput::Encode(EiemAuthorMeshBundle::EnvelopeHeader(),{{carrier.cab,4,carrier.BytesOf()}});
  R::Reader first(nativeCarrier.size(),[&](size_t at,unsigned char* out,size_t n){std::memcpy(out,nativeCarrier.data()+at,n);});
  EiemDemandTargetLookup::Inspection across;
  auto resolve=[&](const NativeReference& ref,const Identity& identity,Asset& asset){return across.ReferencedMesh(second,ref,identity,asset);};
  auto externalMesh=across.Find(first,{"assets/static.mesh","Static"},resolve);
  Require(externalMesh.size()==1&&externalMesh[0].cab==external.cab,"cross-input direct container Mesh resolved to wrong same-name local Mesh");
  Require(across.Find(first,{"assets/static.mesh","Different"},resolve).empty(),"external object cache ignored target name");
  std::cout<<"PASS request-local target inspection: 325 absent paths, positive preload Mesh, repeated positive/name separation and no container rereads\n";
}
void MeshSourceReachability(){
 Fixture fixture;
 {
  auto local=EndfieldInput::Encode(EiemAuthorMeshBundle::EnvelopeHeader(),{{fixture.cab,4,fixture.BytesOf()}});
  auto read=[&](size_t at,unsigned char* out,size_t size){memcpy(out,local.data()+at,size);};
  R::Limits limits;limits.cacheBytes=0;
  R::Reader baseline(local.size(),read,limits);
  Require(baseline.Layout(baseline.directory.members.front()).externals.empty(),"local Mesh fixture has external references");
  R::Reader reader(local.size(),read,limits);EiemDemandTargetLookup::Inspection inspection;
  Require(inspection.MeshSources(reader).empty()&&reader.stats.encodedBytes==baseline.stats.encodedBytes,
    "Mesh source search read object fields in a fully local serialized member");
  Require(inspection.MayContainMeshRoutes(reader),"static Mesh route did not pass preflight");
  const auto reads=reader.stats.reads;
  const auto layout=inspection.TakeLayout(reader,reader.directory.members.front());
  Require(layout.objects.count(12)&&reader.stats.reads==reads,"assembly reread metadata already inspected for this Bundle");
  std::set<NativeReference> observed;
  const auto& member=reader.directory.members.front();
  auto matches=ProjectedMeshConsumers(layout,member.name,{},
    [&](int64_t id,const std::set<std::string>& fields){return reader.Project(member,layout,id,fields);},
    SerializedAssetCabKey,&observed);
  Require(matches.empty()&&observed==std::set<NativeReference>{{SerializedAssetCabKey(member.name),100}},
    "a root without resolved targets lost its serialized Mesh references before caching discovery");
 }
 // A settings Bundle may also publish a local Mesh and point to many native
 // resources. That does not make the settings request a prefab consumer.
 {
  auto carrier=fixture;
  for(auto object=carrier.objects.begin();object!=carrier.objects.end();){
   if(object->first==100||object->first==200||object->first==300)++object;
   else object=carrier.objects.erase(object);
  }
  auto& entries=ArrayValue(carrier.T(300),Child(carrier.T(300),carrier.V(300),"m_Container"));
  entries.children={entries.children.front()};entries.count=1;
  auto& info=Child(carrier.T(300),entries.children.front(),"second");
  SetReference(carrier.T(300),Child(carrier.T(300),info,"asset"),{carrier.cab,200},carrier.refs,carrier.cab);
  SetInteger(carrier.T(300),Child(carrier.T(300),info,"preloadIndex"),0);
  SetInteger(carrier.T(300),Child(carrier.T(300),info,"preloadSize"),1);
  carrier.SetList(300,"m_PreloadTable",{100,100});
  auto& table=ArrayValue(carrier.T(300),Child(carrier.T(300),carrier.V(300),"m_PreloadTable"));
  SetReference(carrier.T(300),table.children.back(),{"CAB-settings-dependency",1},carrier.refs,carrier.cab);
  auto input=EndfieldInput::Encode(EiemAuthorMeshBundle::EnvelopeHeader(),{{carrier.cab,4,carrier.BytesOf()}});
  R::Reader reader(input.size(),[&](size_t at,unsigned char* out,size_t n){memcpy(out,input.data()+at,n);});
  EiemDemandTargetLookup::Inspection inspection;
  Require(!inspection.NeedsRootMeshDiscovery(reader,[](const std::string& path){return path=="assets/missing.mesh";}),
    "a non-prefab input with a Mesh or unused external table entered consumer discovery");
  Require(inspection.NeedsRootMeshDiscovery(reader,[](const std::string& path){return path=="assets/a.prefab";}),
    "a route-only Bundle with the exact consumer path lost its Mesh preload discovery");
 }
 SetReference(fixture.T(12),Child(fixture.T(12),fixture.V(12),"m_Mesh"),{"CAB-static-mesh",100},fixture.refs,fixture.cab);
 auto skin=fixture.types.size();fixture.types.push_back(Schema(137,{Ref("m_Mesh")}));fixture.Add(40,skin);
 SetReference(fixture.T(40),Child(fixture.T(40),fixture.V(40),"m_Mesh"),{"CAB-skin-mesh",101},fixture.refs,fixture.cab);
 auto& children=ArrayValue(fixture.T(11),Child(fixture.T(11),fixture.V(11),"m_Children"));
 auto child=ArrayElement(fixture.T(11),children);SetReference(fixture.T(11),child,{"CAB-child",21},fixture.refs,fixture.cab);children.children={child};children.count=1;
 auto nested=fixture.types.size();fixture.types.push_back(Schema(1001,{Ref("m_SourcePrefab")}));fixture.Add(41,nested);
 SetReference(fixture.T(41),Child(fixture.T(41),fixture.V(41),"m_SourcePrefab"),{"CAB-prefab",10},fixture.refs,fixture.cab);
 auto unknown=fixture.types.size();fixture.types.push_back(Schema(114,{Ref("customMeshOwner")}));fixture.Add(42,unknown);
 SetReference(fixture.T(42),Child(fixture.T(42),fixture.V(42),"customMeshOwner"),{"CAB-custom",15},fixture.refs,fixture.cab);
 fixture.Add(44,unknown);fixture.Add(45,unknown);
 SetReference(fixture.T(44),Child(fixture.T(44),fixture.V(44),"customMeshOwner"),{"unity default resources",100},fixture.refs,fixture.cab);
 SetReference(fixture.T(45),Child(fixture.T(45),fixture.V(45),"customMeshOwner"),{"unity_builtin_extra",101},fixture.refs,fixture.cab);
 // Typed terminal pointers and even generic pointers inside a Material cannot
 // turn unrelated texture/shader dependency closures into Mesh searches.
 auto materialRef=Ref("material");materialRef.type="PPtr<Material>";
 auto spriteRef=Ref("sprite");spriteRef.type="PPtr<Sprite>";
 auto typed=fixture.types.size();fixture.types.push_back(Schema(23,{materialRef,spriteRef}));fixture.Add(43,typed);
 SetReference(fixture.T(43),Child(fixture.T(43),fixture.V(43),"material"),{"CAB-material",200},fixture.refs,fixture.cab);
 SetReference(fixture.T(43),Child(fixture.T(43),fixture.V(43),"sprite"),{"CAB-sprite",210},fixture.refs,fixture.cab);
 fixture.types[6]=Schema(21,{Ref("texture")});fixture.objects.erase(200);fixture.Add(200,6);
 SetReference(fixture.T(200),Child(fixture.T(200),fixture.V(200),"texture"),{"CAB-texture",201},fixture.refs,fixture.cab);
 auto& preloads=ArrayValue(fixture.T(300),Child(fixture.T(300),fixture.V(300),"m_PreloadTable"));
 auto unused=ArrayElement(fixture.T(300),preloads);SetReference(fixture.T(300),unused,{"CAB-unused-preload",55},fixture.refs,fixture.cab);preloads.children.push_back(unused);preloads.count=preloads.children.size();
 auto input=EndfieldInput::Encode(EiemAuthorMeshBundle::EnvelopeHeader(),{{fixture.cab,4,fixture.BytesOf()}});R::Limits limits;limits.cacheBytes=0;
 R::Reader reader(input.size(),[&](size_t at,unsigned char* out,size_t size){memcpy(out,input.data()+at,size);},limits);
 EiemDemandTargetLookup::Inspection inspection;
 auto links=inspection.MeshSources(reader);
 Require(links==std::set<std::string>{"CAB-static-mesh","CAB-skin-mesh","CAB-child","CAB-prefab","CAB-custom"},
   "Mesh source traversal lost structural/custom references or followed terminal/unrelated preload resources");
 auto bytes=reader.stats.encodedBytes;Require(inspection.MeshSources(reader)==links&&reader.stats.encodedBytes==bytes,"Mesh source links reread serialized fields");
 // An external logical container is itself proof of a structural source even
 // when there is no local Renderer in this wrapper input.
 auto& rows=ArrayValue(fixture.T(300),Child(fixture.T(300),fixture.V(300),"m_Container"));
 SetReference(fixture.T(300),Child(fixture.T(300),Child(fixture.T(300),rows.children[0],"second"),"asset"),{"CAB-external-root",10},fixture.refs,fixture.cab);
 auto wrapper=EndfieldInput::Encode(EiemAuthorMeshBundle::EnvelopeHeader(),{{fixture.cab,4,fixture.BytesOf()}});
 R::Reader second(wrapper.size(),[&](size_t at,unsigned char* out,size_t size){memcpy(out,wrapper.data()+at,size);});
 EiemDemandTargetLookup::Inspection fresh;Require(fresh.MeshSources(second).count("CAB-external-root"),"external container root omitted from Mesh traversal");
 Require(fresh.NeedsRootMeshDiscovery(second,[](const std::string&){return false;}),
   "nested or external prefab root was rejected before dependency discovery");
 auto nativeBytes=fixture.BytesOf();
 Require(SerializedMayContainMeshRoutes(nativeBytes,nativeBytes.size()),"external Mesh route was excluded by object preflight");
 fixture.refs.externals.clear();fixture.objects.clear();nativeBytes=fixture.BytesOf();
 Require(!SerializedMayContainMeshRoutes(nativeBytes,nativeBytes.size()),"terminal input required full Mesh discovery");
 fixture.Add(100,5);nativeBytes=fixture.BytesOf();
 Require(SerializedMayContainMeshRoutes(nativeBytes,nativeBytes.size()),"local Mesh without a Renderer was excluded by object preflight");
 std::cout<<"PASS Mesh source reachability: static/skinned Mesh, external hierarchy, nested Prefab, unknown component, terminal resources, unrelated preloads and no rereads\n";
}
void TextureOnlyBundleMeshDiscovery(){
 Fixture fixture;
 fixture.objects.erase(100);
 fixture.types[6]=Schema(28,{{"string","m_Name",{}}});
 fixture.objects.at(200).second=EmptyValue(fixture.types[6],0);
 SetString(fixture.T(200),Child(fixture.T(200),fixture.V(200),"m_Name"),"Texture");
 auto raw=fixture.BytesOf();const auto metadata=ParseSerialized(raw).dataOffset;
 const Bytes opaque(32,0xA6);
 auto input=EiemNativeViewWriter::Prefix(EiemAuthorMeshBundle::EnvelopeHeader(),
   {{metadata,metadata,0},{raw.size()-metadata,opaque.size(),EiemNativeViewWriter::ExtendedBlock,1}},
   {{fixture.cab,4,0,raw.size()}});
 input.insert(input.end(),raw.begin(),raw.begin()+metadata);
 const auto payload=input.size();input.insert(input.end(),opaque.begin(),opaque.end());
 R::Reader reader(input.size(),[&](size_t at,unsigned char* out,size_t n){
   Require(at<=payload&&n<=payload-at,"Mesh discovery read a terminal asset block");
   memcpy(out,input.data()+at,n);
 });
 EiemDemandTargetLookup::Inspection inspection;
 const auto missing=inspection.Find(reader,{"assets/static.mesh","Static"},
   [](const auto&,const auto&,auto&)->bool{throw std::runtime_error("terminal input followed a Mesh source");});
 Require(missing.empty()&&inspection.MeshSources(reader).empty(),"texture-only Bundle became a Mesh source");
 std::cout<<"PASS texture-only extended Bundle classified by metadata without reading an unsupported asset block\n";

 Fixture mesh;
 auto mixed=EndfieldInput::Encode(EiemAuthorMeshBundle::EnvelopeHeader(),
   {{"CAB-terminal-texture",4,raw},{mesh.cab,4,mesh.BytesOf()}});
 R::Limits limits;limits.cacheBytes=0;
 R::Reader mixedReader(mixed.size(),[&](size_t at,unsigned char* out,size_t n){memcpy(out,mixed.data()+at,n);},limits);
 EiemDemandTargetLookup::Inspection mixedInspection;
 Require(mixedInspection.MayContainMeshRoutes(mixedReader),"mixed Bundle lost its Mesh member");
 const auto inspectedBytes=mixedReader.stats.encodedBytes;
 const auto noMatch=[](const std::string&){return false;};
 Require(mixedInspection.NeedsRootMeshDiscovery(mixedReader,noMatch)&&
         mixedReader.stats.encodedBytes==inspectedBytes,
   "root preflight reread the terminal member of a mixed Bundle");
 auto findMesh=[&]{return mixedInspection.Find(mixedReader,{"assets/static.mesh","Static"},
   [](const auto&,const auto&,auto&){return false;});};
 const auto result=findMesh();
 Require(result.size()==1&&result.front().pathId==100,"mixed Bundle did not resolve the exact Mesh");
 const auto resolvedBytes=mixedReader.stats.encodedBytes;
 Require(findMesh().size()==1&&mixedInspection.MeshSources(mixedReader).empty()&&
         mixedReader.stats.encodedBytes==resolvedBytes,
   "repeated Mesh discovery reread a mixed Bundle member");
 const auto& terminal=mixedReader.directory.members.front();
 const auto& terminalLayout=mixedInspection.Layout(mixedReader,terminal);
 Require(terminalLayout.types.at(terminalLayout.objects.at(200).type).classId==28,
   "explicit layout request could not inspect a terminal member");
 std::cout<<"PASS mixed Mesh/Texture Bundle: terminal metadata classified once per request; exact Mesh and explicit layout still resolve\n";
}
void EmbeddedMaterialClosure() {
  Fixture fixture;fixture.types[6]=Schema(21,{{"string","m_Name",{}},Ref("m_Shader"),
    {"Properties","m_SavedProperties",{Arr("m_TexEnvs",{"pair","data",{{"string","first",{}},{"TexEnv","second",{Ref("m_Texture")}}}})}}});
  fixture.objects.at(200).second=EmptyValue(fixture.types[6],0);
  SetString(fixture.T(200),Child(fixture.T(200),fixture.V(200),"m_Name"),"Water");
  SetReference(fixture.T(200),Child(fixture.T(200),fixture.V(200),"m_Shader"),{"CAB-shader",700},fixture.refs,fixture.cab);
  auto textureType=fixture.types.size();fixture.types.push_back(Schema(28,{{"string","m_Name",{}},
    {"StreamingInfo","m_StreamData",{{"UInt64","offset",{}},{"UInt32","size",{}},{"string","path",{}}}}}));
  for(int64_t id:{201,202}){fixture.Add(id,textureType);SetString(fixture.T(id),Child(fixture.T(id),fixture.V(id),"m_Name"),"NativeWater");}
  const auto& type=fixture.T(201);auto& stream=Child(type,fixture.V(201),"m_StreamData");
  SetInteger(type,Child(type,stream,"offset"),5);SetInteger(type,Child(type,stream,"size"),11);
  SetString(type,Child(type,stream,"path"),"archive:/"+fixture.cab+"/"+fixture.cab+".resS");
  const auto& materialType=fixture.T(200);auto& list=ArrayValue(materialType,Child(materialType,Child(materialType,fixture.V(200),"m_SavedProperties"),"m_TexEnvs"));
  auto texture=ArrayElement(materialType,list);SetString(materialType,Child(materialType,texture,"first"),"_MainTex");
  SetReference(materialType,Child(materialType,Child(materialType,texture,"second"),"m_Texture"),{fixture.cab,201},fixture.refs,fixture.cab);list.children={texture};list.count=1;
  Bytes pixels(1024*1024);for(size_t i=0;i<pixels.size();++i)pixels[i]=uint8_t(i*7);
  auto source=EndfieldInput::Encode(EiemAuthorMeshBundle::EnvelopeHeader(),{{fixture.cab,4,fixture.BytesOf()},{fixture.cab+".resS",0,pixels}});
  R::Reader reader(source.size(),[&](size_t at,unsigned char* out,size_t size){std::memcpy(out,source.data()+at,size);});
  auto layout=reader.Layout(reader.directory.members.at(0));EiemAuthorMaterialEdits::Author author;author.source="assets/a.prefab";
  auto input=EiemDemandMaterialBuild::Build(reader,0,layout,200,{author.source,"Water"},author,{},
    [&](size_t at,unsigned char* out,size_t size){std::memcpy(out,source.data()+at,size);});
  Require(input.dependencies==std::set<NativeReference>{{"CAB-shader",700}},"embedded Texture created a dependency back to the donor PFB");
  Require(reader.stats.encodedBytes<65536&&input.view->Size()<65536,"Material preparation materialized unrelated pixel data");
  R::Reader output(input.view->Size(),[view=input.view](size_t at,unsigned char* out,size_t size){Require(view->ReadAt(at,out,size)==size,"standalone fixture view truncated");});
  Require(output.directory.members.size()==2,"embedded Texture resource stream was not retained");
  const auto& member=output.directory.members.at(0);auto current=output.Layout(member);
  Require(current.objects.size()==3&&current.objects.count(200)&&current.objects.count(201)&&!current.objects.count(202),"standalone Material retained unrelated source objects or lost its exact local Texture");
  auto material=output.Object(member,current,200);auto refs=EiemDemandAuthorResources::MaterialReferences(current.types.at(current.objects.at(200).type),material,current,input.cab);
  Require(refs==std::set<NativeReference>{{"CAB-shader",700},{input.cab,201}},"standalone Material contains dangling or incorrectly rebased pointers");
  auto fields=output.Fields(member,current,201,{"m_StreamData"});const auto& descriptor=fields.at("m_StreamData");const auto& currentType=current.types.at(current.objects.at(201).type);
  const auto& path=Child(currentType,descriptor,"path");Require(Text(path.raw.data(),path.raw.size())=="archive:/"+input.cab+"/"+input.cab+".resS"&&Integer(Child(currentType,descriptor,"offset"))==0&&Integer(Child(currentType,descriptor,"size"))==11,"embedded Texture stream was not rebased to its actual native carrier");
  const auto& resource=output.directory.members.at(1);auto bytes=output.ReadAt(resource.offset,resource.size,32);
  Require(resource.size==11&&bytes==Bytes(pixels.begin()+5,pixels.begin()+16),"standalone Texture selected the wrong source pixel range");
  std::cout<<"PASS embedded Material closure: exact local Texture, rebased pointers and lazy 11-byte stream; unrelated 1MiB pixels not prepared\n";
}
void SparseInput() {
  constexpr size_t size=size_t(1024)*1024*1024;
  auto prefix=EiemNativeViewWriter::Prefix(EiemAuthorMeshBundle::EnvelopeHeader(),
      {{size,size,0}},{{"CAB-small",4,0,128},{"unrelated.resS",0,128,size-128}});
  size_t bytes=0;
  R::Reader reader(prefix.size()+size,[&](size_t at,unsigned char* out,size_t n){
    bytes+=n;for(size_t i=0;i<n;++i)out[i]=at+i<prefix.size()?prefix[at+i]:static_cast<unsigned char>(((at+i-prefix.size())*7)&255);
  });
  Require(bytes==48+reader.header.compressedInfo,"opening input read data blocks");
  auto value=reader.ReadAt(0,128,128);for(size_t i=0;i<value.size();++i)Require(value[i]==static_cast<unsigned char>((i*7)&255),"sparse input bytes differ");
  auto before=bytes;
  RejectRead([&]{reader.ReadAt(size-1,2,2);},"decoded bounds");
  RejectRead([&]{reader.ReadAt(0,4096,32);},"allocation budget");
  Require(bytes==before&&!reader.stats.inflatedBlocks&&bytes<1024,"1 GiB source was read/materialized for a 128-byte request");
  std::cout<<"PASS sparse 1GiB input bytesRead="<<bytes<<" requestedPayload=128 inflatedBlocks=0\n";
}
Bytes LiteralBlock(const Bytes& raw) {
  Bytes encoded;auto n=std::min(size_t(15),raw.size());encoded.push_back(static_cast<unsigned char>((n&3)|((n&12)<<2)));
  if(n==15){auto remaining=raw.size()-15;while(remaining>=255){encoded.push_back(255);remaining-=255;}encoded.push_back(static_cast<unsigned char>(remaining));}
  encoded.insert(encoded.end(),raw.begin(),raw.end());EndfieldInput::CryptBlock(encoded);return encoded;
}
void CompressedRanges() {
  Bytes first(4096),second(4096),third(4096);for(size_t i=0;i<4096;++i){first[i]=static_cast<unsigned char>(i);second[i]=static_cast<unsigned char>(i*3);third[i]=static_cast<unsigned char>(i*11);}
  auto a=LiteralBlock(first),b=LiteralBlock(third);
  auto input=EiemNativeViewWriter::Prefix(EiemAuthorMeshBundle::EnvelopeHeader(),
      {{first.size(),a.size(),5},{second.size(),second.size(),0},{third.size(),b.size(),5}},{{"CAB-ranges",4,0,12288}});
  auto prefix=input.size();input.insert(input.end(),a.begin(),a.end());input.insert(input.end(),second.begin(),second.end());input.insert(input.end(),b.begin(),b.end());
  R::Limits limits;limits.cacheBytes=64;
  R::Reader reader(input.size(),[&](size_t p,unsigned char* out,size_t n){std::memcpy(out,input.data()+p,n);},limits);
  auto v=reader.ReadAt(4090,20,20);Bytes expected(first.end()-6,first.end());expected.insert(expected.end(),second.begin(),second.begin()+14);
  Require(v==expected&&reader.stats.inflatedBlocks==1,"cross-block request decoded unrelated compressed block");
  auto before=reader.stats.encodedBytes;reader.ReadAt(1,7,7);
  Require(reader.stats.encodedBytes==before&&reader.stats.inflatedBlocks==1,"large current block was re-inflated for every field");
  reader.ReadAt(8192,9,9);Require(reader.stats.inflatedBlocks==2&&reader.stats.pinnedBytes==4096,"bounded pinned block did not rotate");
  auto decoded=EndfieldInput::Decode(input);Bytes all=first;all.insert(all.end(),second.begin(),second.end());all.insert(all.end(),third.begin(),third.end());
  Require(decoded.members.at(0).bytes==all,"compressed fixture differs from production decoder");
  R::Limits tight;tight.blockBytes=100;
  R::Reader limited(input.size(),[&](size_t p,unsigned char* out,size_t n){std::memcpy(out,input.data()+p,n);},tight);
  RejectRead([&]{limited.ReadAt(0,1,1);},"compression working budget");
  auto truncated=input;truncated.resize(prefix+1);
  RejectRead([&]{R::Reader invalid(truncated.size(),[&](size_t p,unsigned char* out,size_t n){std::memcpy(out,truncated.data()+p,n);});},"truncated source");
  std::cout<<"PASS compressed cross-block reads, bounded cache, malformed input, production decode agreement\n";
}
void CutsceneHierarchyReadOrder() {
  Fixture fixture;
  auto& children=ArrayValue(fixture.T(11),Child(fixture.T(11),fixture.V(11),"m_Children"));
  for(int64_t i=0;i<300;++i){const auto go=1000+i*2,transform=go+1;
    fixture.Add(go,0);SetString(fixture.T(go),Child(fixture.T(go),fixture.V(go),"m_Name"),std::to_string(i)+std::string(800,'x'));
    fixture.Add(transform,1);fixture.Pointer(transform,"m_GameObject",go);fixture.Pointer(transform,"m_Father",11);
    fixture.List(go,"m_Component",{transform},"component");
    auto child=ArrayElement(fixture.T(11),children);SetReference(fixture.T(11),child,{fixture.cab,transform},fixture.refs,fixture.cab);
    children.children.push_back(std::move(child));
  }
  children.count=children.children.size();auto raw=fixture.BytesOf();auto original=ParseSerialized(raw);
  // The object table's PathID order need not match physical payload order.
  std::vector<size_t> order(original.order.size());for(size_t i=0;i<order.size();++i)order[i]=i;
  std::mt19937 random(0xEFF);std::shuffle(order.begin(),order.end(),random);auto before=raw;
  for(size_t i=0;i<order.size();++i)std::copy_n(before.data()+original.tableStart+order[i]*24,24,raw.data()+original.tableStart+i*24);
  std::vector<EiemNativeViewWriter::Block> blocks;std::vector<Bytes> encoded;
  for(size_t at=0;at<raw.size();at+=8192){auto n=std::min(size_t(8192),raw.size()-at);encoded.push_back(LiteralBlock(Bytes(raw.begin()+at,raw.begin()+at+n)));blocks.push_back({n,encoded.back().size(),5});}
  auto input=std::make_shared<Bytes>(EiemNativeViewWriter::Prefix(EiemAuthorMeshBundle::EnvelopeHeader(),blocks,{{fixture.cab,4,0,raw.size()}}));
  for(const auto& block:encoded)input->insert(input->end(),block.begin(),block.end());
  R::Limits limits;limits.cacheBytes=16384;limits.readBytes=input->size()*4;
  R::Reader reader(input->size(),[input](size_t at,unsigned char* out,size_t n){std::memcpy(out,input->data()+at,n);},limits);
  const auto& member=reader.directory.members[0];auto layout=reader.Layout(member);Package package;package.id="cutscene-read-order";
  Identity target{"assets/static.mesh","Static"};package.targetIndex[target]="R";package.rules["R"].skip=true;
  AssetIndex assets;assets[target].cab=fixture.cab;assets[target].pathId=100;assets[target].classId=43;
  const std::vector<BuiltMeshPart> parts;
  RendererMemberBuilder oracle(raw,fixture.cab,package,assets,parts);auto full=oracle.Build();
  RendererMemberBuilder sparse(layout,member.name,package,assets,parts,
    [&](int64_t id,const std::set<std::string>& fields){return reader.Project(member,layout,id,fields);},
    [&](int64_t id){return reader.Object(member,layout,id);});
  auto actual=sparse.Build();Require(actual.matches==full.matches&&sparse.TakeChanges()==oracle.TakeChanges(),"cutscene locality changed native renderer edits");
  Require(reader.stats.cachePeak<=limits.cacheBytes&&reader.stats.encodedBytes<limits.readBytes,"cutscene projections exceeded bounded IO/cache");
  std::cout<<"PASS shuffled cutscene hierarchy: objects="<<layout.objects.size()<<" inputBytes="<<input->size()<<" readBytes="<<reader.stats.encodedBytes<<" cachePeak="<<reader.stats.cachePeak<<" nativeEditsMatch=1\n";
}
void CompressedDecodedView() {
  Bytes first(4096),middle(4096),last(4096);
  for(size_t i=0;i<first.size();++i){first[i]=static_cast<unsigned char>(i*5);middle[i]=static_cast<unsigned char>(i*7);last[i]=static_cast<unsigned char>(i*11);}
  auto a=LiteralBlock(first),b=LiteralBlock(last);
  auto input=std::make_shared<Bytes>(EiemNativeViewWriter::Prefix(EiemAuthorMeshBundle::EnvelopeHeader(),
      {{first.size(),a.size(),5},{middle.size(),middle.size(),0},{last.size(),b.size(),5}},
      {{"CAB-decoded-view",4,0,first.size()+middle.size()+last.size()}}));
  auto prefix=input->size();input->insert(input->end(),a.begin(),a.end());input->insert(input->end(),middle.begin(),middle.end());input->insert(input->end(),b.begin(),b.end());
  size_t sourceReads=0,sourceBytes=0;
  auto read=[input,&sourceReads,&sourceBytes](size_t at,unsigned char* out,size_t n){
    Require(at<=input->size()&&n<=input->size()-at,"decoded view source read invalid");
    ++sourceReads;sourceBytes+=n;std::memcpy(out,input->data()+at,n);
  };
  R::Limits limits;limits.cacheBytes=first.size();R::Reader reader(input->size(),read,limits);
  auto beforeBytes=sourceBytes;auto view=reader.UncompressedView(read);
  Require(view->Size()==first.size()+middle.size()+last.size()&&sourceBytes==beforeBytes,
    "compressed decoded view eagerly read payload");
  Bytes expected=first;expected.insert(expected.end(),middle.begin(),middle.end());expected.insert(expected.end(),last.begin(),last.end());
  Bytes actual(32);Require(view->ReadAt(12,actual.data(),actual.size())==actual.size()&&
      std::equal(actual.begin(),actual.end(),expected.begin()+12),"compressed decoded view first block differs");
  auto afterFirst=sourceBytes;auto afterFirstReads=sourceReads;
  view->ReadAt(64,actual.data(),actual.size());
  Require(sourceBytes==afterFirst&&sourceReads==afterFirstReads,"compressed decoded view did not reuse cached block");
  Bytes crossing(32);view->ReadAt(first.size()-8,crossing.data(),crossing.size());
  Require(std::equal(crossing.begin(),crossing.end(),expected.begin()+first.size()-8),
    "compressed decoded view cross-block read differs");
  Bytes tail(64);view->ReadAt(first.size()+middle.size()+17,tail.data(),tail.size());
  Require(std::equal(tail.begin(),tail.end(),expected.begin()+first.size()+middle.size()+17),
    "compressed decoded view tail differs");
  auto afterTail=sourceBytes;view->ReadAt(128,actual.data(),actual.size());
  Require(sourceBytes>afterFirst&&sourceBytes==afterTail+a.size(),
    "compressed decoded view did not keep bounded LRU behavior");
  std::atomic<bool> same{true};std::vector<std::thread> threads;
  for(size_t i=0;i<6;++i)threads.emplace_back([&,i]{Bytes chunk(96);for(size_t n=0;n<20;++n){
    auto at=(i*113+n*17)%(first.size()-chunk.size());view->ReadAt(at,chunk.data(),chunk.size());
    if(!std::equal(chunk.begin(),chunk.end(),first.begin()+at))same=false;}});
  for(auto& thread:threads)thread.join();Require(same,"compressed decoded view concurrent read differs");
  std::cout<<"PASS demand-decoded compressed view: lazy block reads, bounded shared cache, cross-block reads and concurrent access\n";
}
Bytes Materialize(const std::shared_ptr<const EiemInputSpanView::View>& view) {
  Bytes bytes(view->Size());Require(view->ReadAt(0,bytes.data(),bytes.size())==bytes.size(),"splice view truncated");return bytes;
}
void SpliceCompressed() {
  auto first=Bytes(4096,3),middle=Bytes(4096,5),last=Bytes(4096,7);
  auto a=LiteralBlock(first),b=LiteralBlock(last);
  auto input=std::make_shared<Bytes>(EiemNativeViewWriter::Prefix(EiemAuthorMeshBundle::EnvelopeHeader(),
    {{4096,a.size(),5},{4096,4096,0},{4096,b.size(),5}},{{"CAB-edit",4,0,12288}}));
  input->insert(input->end(),a.begin(),a.end());input->insert(input->end(),middle.begin(),middle.end());input->insert(input->end(),b.begin(),b.end());
  auto read=[input](size_t at,unsigned char* out,size_t n){Require(at<=input->size()&&n<=input->size()-at,"splice source read invalid");std::memcpy(out,input->data()+at,n);};
  R::Reader reader(input->size(),read);auto before=reader.stats.encodedBytes;
  auto unchanged=S::Build(reader,{});Require(reader.stats.encodedBytes==before&&Materialize(unchanged.Bind(read))==*input,"no-op splice read/changed original blocks");
  auto one=std::make_shared<const Bytes>(Bytes{11,12,13,14});auto two=std::make_shared<const Bytes>(Bytes{21,22,23,24,25,26,27});
  auto changed=S::Build(reader,{{0,30,2,one},{0,100,3,two}});
  Require(reader.stats.inflatedBlocks==1&&changed.reusedEncoded>=4096+b.size(),"splice inflated/copied untouched compressed data");
  auto expected=first;expected.insert(expected.end(),middle.begin(),middle.end());expected.insert(expected.end(),last.begin(),last.end());
  expected.erase(expected.begin()+100,expected.begin()+103);expected.insert(expected.begin()+100,two->begin(),two->end());
  expected.erase(expected.begin()+30,expected.begin()+32);expected.insert(expected.begin()+30,one->begin(),one->end());
  auto decoded=EndfieldInput::Decode(Materialize(changed.Bind(read)));
  Require(decoded.members.size()==1&&decoded.members[0].bytes==expected,"variable splice differs from full decode oracle");
  RejectRead([&]{S::Build(reader,{{0,30,4,one},{0,31,2,two}});},"overlapping splice");
  RejectRead([&]{S::Build(reader,{{0,30,0,one},{0,30,0,two}});},"ambiguous insertions");
  RejectRead([&]{S::Build(reader,{{0,12288,1,one}});},"splice member bound");
  RejectRead([&]{S::Build(reader,{{0,30,2,one}},1);},"splice literal budget");
  std::cout<<"PASS compressed splice: changed-block-only decode, native original blocks retained, variable-size edits and invalid ranges\n";
}
void SpliceMetadata() {
  Fixture fixture;auto raw=fixture.BytesOf();auto layout=ParseSerialized(raw);
  auto source=std::make_shared<Bytes>(Bundle(raw,fixture.cab));
  auto read=[source](size_t at,unsigned char* out,size_t n){std::memcpy(out,source->data()+at,n);};
  R::Reader reader(source->size(),read);
  auto value=ObjectValue(raw,layout,10);const auto& type=layout.types.at(layout.objects.at(10).type);
  auto old=Child(type,value,"m_Name").raw;SetString(type,Child(type,value,"m_Name"),std::string(old.begin(),old.end())+std::string(16,'x'));
  auto object=std::make_shared<const Bytes>(EncodeValue(type,value));
  auto oracle=BuildSerialized(raw,layout,{{10,*object}});auto after=ParseSerialized(oracle);
  auto metadata=std::make_shared<const Bytes>(oracle.begin(),oracle.begin()+after.dataOffset);
  auto prepared=S::Build(reader,{{0,0,layout.dataOffset,metadata},{0,layout.objects.at(10).offset,layout.objects.at(10).size,object}});
  auto decoded=EndfieldInput::Decode(Materialize(prepared.Bind(read)));
  Require(decoded.members.at(0).bytes==oracle,"spliced native metadata/object bytes differ from existing writer");
  auto checked=ParseSerialized(decoded.members.at(0).bytes);Require(checked.externals==layout.externals&&checked.types.size()==layout.types.size(),"splice lost native externals/types");
  for(size_t i=0;i<layout.types.size();++i)Require(checked.types[i].nativeRecord==layout.types[i].nativeRecord,"splice lost native type metadata");
  for(const auto& row:layout.objects)if(row.first!=10){const auto& out=checked.objects.at(row.first);Require(row.second.size==out.size&&std::equal(raw.begin()+row.second.offset,raw.begin()+row.second.offset+row.second.size,decoded.members[0].bytes.begin()+out.offset),"splice changed unrelated serialized object");}
  std::cout<<"PASS variable native object edit: metadata, signed object table, payloads and native type records match existing writer\n";
}
void SpliceSparse() {
  constexpr size_t size=size_t(1024)*1024*1024;
  auto prefix=std::make_shared<const Bytes>(EiemNativeViewWriter::Prefix(EiemAuthorMeshBundle::EnvelopeHeader(),{{size,size,0}},{{"tiny",0,0,128},{"large.resS",0,128,size-128}}));
  size_t bytes=0;auto read=[prefix,&bytes](size_t at,unsigned char* out,size_t n){bytes+=n;for(size_t i=0;i<n;++i)out[i]=at+i<prefix->size()?(*prefix)[at+i]:static_cast<unsigned char>((at+i-prefix->size())&255);};
  R::Reader reader(prefix->size()+size,read);auto before=bytes;
  auto edit=std::make_shared<const Bytes>(Bytes{99});auto prepared=S::Build(reader,{{0,16,1,edit}});auto view=prepared.Bind(read);
  Require(bytes==before&&!reader.stats.inflatedBlocks&&prepared.literalBytes==1&&prepared.reusedEncoded==size-1,"1 GiB splice eagerly read/copied unchanged data");
  auto outputHeader=Bytes(48);view->ReadAt(0,outputHeader.data(),48);auto h=EndfieldInput::ReadHeader(outputHeader);auto data=48+AlignSize(h.compressedInfo,16);
  Bytes value(32);view->ReadAt(data,value.data(),value.size());for(size_t i=0;i<value.size();++i)Require(value[i]==(i==16?99:static_cast<unsigned char>(i)),"sparse splice bytes differ");
  Require(bytes-before<128,"sparse view read unrelated payload");
  std::cout<<"PASS 1GiB splice: preparePayloadReads=0 replacementBytes=1 originalSourceRanges="<<prepared.reusedEncoded<<"\n";
}
void SpliceDifferential() {
  uint32_t state=72341;auto random=[&](){state^=state<<13;state^=state>>17;state^=state<<5;return state;};
  for(size_t trial=0;trial<64;++trial){Bytes decoded(12288);for(auto& b:decoded)b=static_cast<unsigned char>(random());
    std::vector<Bytes> encoded;std::vector<EiemNativeViewWriter::Block> blocks;
    for(size_t i=0;i<6;++i){Bytes part(decoded.begin()+i*2048,decoded.begin()+(i+1)*2048);bool compressed=(random()&1)!=0;auto b=compressed?LiteralBlock(part):part;blocks.push_back({2048,b.size(),uint16_t(compressed?5:0)});encoded.push_back(std::move(b));}
    std::vector<EiemNativeViewWriter::Member> members{{"one",0,0,3000},{"two",0,4096,3000},{"three",0,8192,3000}};
    auto input=std::make_shared<Bytes>(EiemNativeViewWriter::Prefix(EiemAuthorMeshBundle::EnvelopeHeader(),blocks,members));for(const auto& b:encoded)input->insert(input->end(),b.begin(),b.end());
    auto read=[input](size_t at,unsigned char* out,size_t n){std::memcpy(out,input->data()+at,n);};R::Reader reader(input->size(),read);
    std::vector<S::Edit> edits;std::vector<Bytes> expected;
    for(size_t i=0;i<3;++i){const auto& member=members[i];Bytes data(decoded.begin()+member.offset,decoded.begin()+member.offset+member.size);auto at=random()%2990,erase=random()%10;auto added=std::make_shared<Bytes>(random()%24);for(auto& b:*added)b=static_cast<unsigned char>(random());
      data.erase(data.begin()+at,data.begin()+at+erase);data.insert(data.begin()+at,added->begin(),added->end());edits.push_back({i,at,erase,added});expected.push_back(std::move(data));}
    auto prepared=S::Build(reader,edits);auto output=EndfieldInput::Decode(Materialize(prepared.Bind(read)));Require(output.members.size()==3,"splice lost native members");
    for(size_t i=0;i<3;++i)Require(output.members[i].bytes==expected[i]&&output.members[i].name==members[i].name,"randomized splice differs from independent vector oracle");
  }
  std::cout<<"PASS 64 deterministic differential splice inputs: mixed compressed blocks, gaps, multiple members and variable edits\n";
}
void SerializedPlanDifferential() {
  namespace P=EiemNativeSerializedSplice;
  Fixture fixture;auto raw=fixture.BytesOf();auto native=ParseSerialized(raw);
  uint32_t state=94621;auto random=[&](){state^=state<<13;state^=state>>17;state^=state<<5;return state;};
  auto source=std::make_shared<const Bytes>(Bundle(raw,fixture.cab));
  auto read=[source](size_t at,unsigned char* out,size_t n){std::memcpy(out,source->data()+at,n);};
  for(size_t trial=0;trial<96;++trial){R::Reader reader(source->size(),read);auto layout=reader.Layout(reader.directory.members[0]);
    std::map<int64_t,Bytes> changes;std::map<int64_t,P::Payload> shared;std::set<int64_t> removed;
    std::vector<AddedObject> added;std::vector<P::Added> sharedAdded;std::vector<Bytes> types,scripts;
    if(trial%4!=0){auto value=ObjectValue(raw,native,10);const auto& type=layout.types[layout.objects.at(10).type];
      SetString(type,Child(type,value,"m_Name"),std::string(random()%73,'x'));changes.emplace(10,EncodeValue(type,value));}
    if(trial%3==0)removed.insert(23);
    if(trial%5==0){auto type=layout.types[0];type.nativeRecord[7]^=17;type.hash[0]^=17;types.push_back(type.nativeRecord);layout.types.push_back(std::move(type));}
    if(trial%7==0)scripts.push_back(Bytes(12,static_cast<unsigned char>(trial)));
    if(trial%2==0)layout.externals.push_back("CAB-added-external");
    if(trial%3!=1){auto value=ObjectValue(raw,native,20);SetString(layout.types[0],Child(layout.types[0],value,"m_Name"),"added");
      added.push_back({-int64_t(trial)-1,types.empty()?size_t(0):layout.types.size()-1,EncodeValue(layout.types[0],value)});}
    for(const auto& row:changes)shared.emplace(row.first,std::make_shared<const Bytes>(row.second));
    for(const auto& row:added)sharedAdded.push_back({row.id,row.type,std::make_shared<const Bytes>(row.bytes)});
    auto plan=P::Build(reader,0,layout,shared,sharedAdded,removed,types,scripts);
    auto prepared=S::BuildRanges(reader,{plan.rewrite});auto actual=EndfieldInput::Decode(Materialize(prepared.Bind(read))).members[0].bytes;
    auto expected=BuildSerialized(raw,layout,changes,added,removed,types,scripts);
    Require(actual==expected,"metadata/object range plan differs from complete writer");
    auto checked=ParseSerialized(actual);Require(checked.externals==layout.externals,"object plan lost external references");
    for(size_t i=0;i<native.types.size();++i)Require(native.types[i].nativeRecord==checked.types[i].nativeRecord,"object plan changed original native type record");
    for(const auto& row:native.objects)if(!changes.count(row.first)&&!removed.count(row.first)){const auto& out=checked.objects.at(row.first);Require(row.second.size==out.size&&std::equal(raw.begin()+row.second.offset,raw.begin()+row.second.offset+row.second.size,actual.begin()+out.offset),"object plan changed unrelated payload");}
  }
  R::Reader reader(source->size(),read);auto owned=std::make_shared<const Bytes>(Bytes{1});
  RejectRead([&]{P::Build(reader,0,native,{{999,owned}});},"object plan absent replacement");
  RejectRead([&]{P::Build(reader,0,native,{{10,owned}},{},{10});},"object plan replace/remove conflict");
  RejectRead([&]{P::Build(reader,0,native,{},{{10,0,owned}});},"object plan added collision");
  RejectRead([&]{P::Build(reader,0,native,{},{{-1,0,owned},{-1,0,owned}});},"object plan repeated added identity");
  RejectRead([&]{P::Build(reader,0,native,{},{},{999});},"object plan absent deletion");
  auto wrong=native;++wrong.objects.at(10).size;RejectRead([&]{P::Build(reader,0,wrong,{{10,owned}});},"object plan stale source extent");
  auto noChange=P::Build(reader,0,native,{});Require(noChange.changedBytes==0&&noChange.retainedBytes==raw.size(),"empty object plan did work");
  auto passthrough=S::BuildRanges(reader,{}).Bind(read);Bytes passthroughBytes(passthrough->Size());
  Require(passthrough->ReadAt(0,passthroughBytes.data(),passthroughBytes.size())==passthroughBytes.size()&&
          passthroughBytes==*source,"no-op native input view did not preserve the original Bundle bytes");
  std::set<int64_t> all(native.order.begin(),native.order.end());auto empty=P::Build(reader,0,native,{},{},all);
  auto emptyInput=EndfieldInput::Decode(Materialize(S::BuildRanges(reader,{empty.rewrite}).Bind(read)));
  Require(ParseSerialized(emptyInput.members[0].bytes).objects.empty(),"object plan failed zero-object output");
  std::cout<<"PASS 96 serialized range/full-writer differentials: grow/shrink/add/delete, signed IDs, native types/scripts/externals, collision and stale-layout rejection\n";
}
void SerializedPlanSparse() {
  namespace P=EiemNativeSerializedSplice;
  Fixture fixture;auto raw=fixture.BytesOf();auto layout=ParseSerialized(raw);auto last=std::max_element(layout.objects.begin(),layout.objects.end(),[](const auto& a,const auto& b){return a.second.offset<b.second.offset;});
  constexpr size_t huge=size_t(1024)*1024*1024;auto logicalSize=AddSize(last->second.offset,huge);
  auto metadata=std::make_shared<Bytes>(raw.begin(),raw.begin()+layout.dataOffset);
  auto slot=std::find(layout.order.begin(),layout.order.end(),last->first)-layout.order.begin();
  WriteInteger(*metadata,layout.tableStart+size_t(slot)*24+16,huge,4);WriteInteger(*metadata,24,logicalSize,8,true);
  auto envelope=std::make_shared<const Bytes>(EiemNativeViewWriter::Prefix(EiemAuthorMeshBundle::EnvelopeHeader(),{{logicalSize,logicalSize,0}},{{fixture.cab,4,0,logicalSize}}));
  size_t reads=0,payloadReads=0;
  auto read=[envelope,metadata,&reads,&payloadReads](size_t at,unsigned char* out,size_t n){reads+=n;
    for(size_t i=0;i<n;++i){auto p=at+i;if(p<envelope->size())out[i]=(*envelope)[p];else{p-=envelope->size();if(p<metadata->size())out[i]=(*metadata)[p];else{++payloadReads;out[i]=static_cast<unsigned char>(p&255);}}}};
  R::Reader reader(envelope->size()+logicalSize,read);auto actual=reader.Layout(reader.directory.members[0]);
  auto value=ObjectValue(raw,layout,10);const auto& type=layout.types[layout.objects.at(10).type];SetString(type,Child(type,value,"m_Name"),"longer-range-test-name");auto object=std::make_shared<const Bytes>(EncodeValue(type,value));
  auto plan=P::Build(reader,0,actual,{{10,object}});auto prepared=S::BuildRanges(reader,{plan.rewrite});
  Require(!payloadReads&&!reader.stats.inflatedBlocks&&reads<128*1024&&prepared.literalBytes<128*1024&&plan.retainedBytes>=huge,"serialized range preparation touched/copied huge unrelated payload");
  auto view=prepared.Bind(read);auto header=Bytes(48);view->ReadAt(0,header.data(),header.size());
  Require(EndfieldInput::ReadHeader(header).bytes==view->Size(),"serialized range view header extent differs");
  std::cout<<"PASS 1GiB serialized input: unchangedPayloadPrepareReads="<<payloadReads<<" totalPrepareReadBytes="<<reads<<" ownedLiteralBytes="<<prepared.literalBytes<<"\n";
}
void ProjectedRendererAssembly() {
  namespace P=EiemNativeSerializedSplice;
  Fixture fixture;auto raw=fixture.BytesOf();auto encoded=std::make_shared<const Bytes>(Bundle(raw,fixture.cab));
  auto read=[encoded](size_t at,unsigned char* out,size_t n){std::memcpy(out,encoded->data()+at,n);};
  Identity target{"assets/static.mesh","Static"},material{"assets/material.mat","Mat"};
  for(size_t count:{size_t(0),size_t(1),size_t(3)})for(bool borrowed:{false,true})for(bool external:{false,true}) {
    Package package;package.id="projected";package.targetIndex[target]="R";auto& rule=package.rules["R"];rule.skip=!count;
    auto resource=std::make_shared<Resource>();resource->type=fixture.types[5].hash;
    package.resources["mesh"]=resource;package.meshes["M"]={"mesh",3,3,{},{}};package.materials["A"].source=material;
    AssetIndex assets;assets[target].cab=fixture.cab;assets[target].pathId=100;assets[target].type=resource->type;assets[target].classId=43;
    assets[material].cab=external?"CAB-cccccccccccccccccccccccccccccccc":fixture.cab;assets[material].pathId=200;assets[material].classId=21;
    std::vector<BuiltMeshPart> parts;
    for(size_t i=0;i<count;++i){auto id="P"+std::to_string(i);rule.parts.push_back(id);package.parts[id].mesh="M";package.parts[id].material="A";
      parts.push_back({target,"R",id,fixture.cab,100,int64_t(100+i),3,3,{}});}
    RendererMemberBuilder oracle(raw,fixture.cab,package,assets,parts);if(borrowed)oracle.UseSourceMaterials();auto full=oracle.Build();
    R::Reader reader(encoded->size(),read);const auto& member=reader.directory.members[0];auto layout=reader.Layout(member);
    RendererMemberBuilder sparse(layout,member.name,package,assets,parts,
      [&](int64_t id,const std::set<std::string>& fields){return reader.Project(member,layout,id,fields);},
      [&](int64_t id){return reader.Object(member,layout,id);});
    if(borrowed)sparse.UseSourceMaterials();auto built=sparse.Build();Require(built.bytes.empty(),"projected Renderer allocated a complete member");
    std::map<int64_t,P::Payload> changes;for(auto& row:sparse.TakeChanges())changes.emplace(row.first,std::make_shared<const Bytes>(std::move(row.second)));
    std::vector<P::Added> added;for(auto& object:sparse.TakeAdded())added.push_back({object.id,object.type,std::make_shared<const Bytes>(std::move(object.bytes))});
    auto plan=P::Build(reader,0,sparse.OutputLayout(),changes,added);auto output=EndfieldInput::Decode(Materialize(S::BuildRanges(reader,{plan.rewrite}).Bind(read)));
    Require(output.members[0].bytes==full.bytes&&built.parts.size()==full.parts.size()&&built.matches==2&&built.addedObjects==full.addedObjects,"projected Renderer changed 0/1/N assembly, static component pairing, LOD/helper/preload expansion or external Material references");
    RejectRead([&]{sparse.Build();},"Renderer builder reuse");
  }
  // An unrelated inline Texture in the SAME SerializedFile must not be read,
  // decoded or copied just because another object references a selected Mesh.
  fixture.types.push_back(Schema(28,{{"TypelessData","image data",{}}}));fixture.Add(400,fixture.types.size()-1);
  raw=fixture.BytesOf();auto original=ParseSerialized(raw);auto logicalSize=original.objects.at(400).offset+size_t(1024)*1024*1024;
  auto metadata=std::make_shared<Bytes>(raw.begin(),raw.begin()+original.dataOffset);auto slot=std::find(original.order.begin(),original.order.end(),400)-original.order.begin();
  WriteInteger(*metadata,original.tableStart+size_t(slot)*24+16,size_t(1024)*1024*1024,4);WriteInteger(*metadata,24,logicalSize,8,true);
  auto envelope=std::make_shared<const Bytes>(EiemNativeViewWriter::Prefix(EiemAuthorMeshBundle::EnvelopeHeader(),{{logicalSize,logicalSize,0}},{{fixture.cab,4,0,logicalSize}}));
  size_t untouchedReads=0;auto pixelStart=original.objects.at(400).offset;
  auto source=[&,metadata,envelope](size_t at,unsigned char* out,size_t n){for(size_t i=0;i<n;++i){auto p=at+i;if(p<envelope->size())out[i]=(*envelope)[p];else{p-=envelope->size();
    if(p<metadata->size())out[i]=(*metadata)[p];else if(p<pixelStart)out[i]=raw[p];else{++untouchedReads;out[i]=0;}}}};
  R::Reader reader(envelope->size()+logicalSize,source);const auto& member=reader.directory.members[0];auto layout=reader.Layout(member);
  Package package;package.id="sparse";package.targetIndex[target]="R";package.rules["R"].skip=true;AssetIndex assets;assets[target].cab=fixture.cab;assets[target].pathId=100;assets[target].classId=43;
  std::vector<BuiltMeshPart> parts;RendererMemberBuilder builder(layout,member.name,package,assets,parts,
    [&](int64_t id,const std::set<std::string>& fields){return reader.Project(member,layout,id,fields);},[&](int64_t id){return reader.Object(member,layout,id);});
  auto result=builder.Build();std::map<int64_t,P::Payload> changes;for(auto& row:builder.TakeChanges())changes.emplace(row.first,std::make_shared<const Bytes>(std::move(row.second)));
  auto plan=P::Build(reader,0,builder.OutputLayout(),changes);auto view=S::BuildRanges(reader,{plan.rewrite});
  Require(result.matches==2&&changes.size()==4&&result.bytes.empty()&&!untouchedReads&&reader.stats.encodedBytes<128*1024&&view.literalBytes<128*1024,"projected Renderer touched an unrelated 1GiB Texture or allocated a complete consumer member");
  std::cout<<"PASS projected Renderer: 12 full-writer differentials, 0/1/N, LOD/helper/preloads, static pairing, cross-CAB Materials; 1GiB unrelated inline Texture bytesRead="<<untouchedReads<<" prepareBytes="<<reader.stats.encodedBytes<<'\n';
}
void StreamedAuthorGraft() {
  namespace G=EiemNativeObjectGraft;namespace P=EiemNativeSerializedSplice;
  size_t streamed=0;
  for(size_t trial=0;trial<64;++trial){
    Fixture af,cf;
    af.types[5]=Schema(43,{{"UInt8","flag",{}},{"string","m_Name",{}},
      {"TypelessData","geometry",{}},{"UInt8","tail",{}}});
    cf.types[5]=Schema(43,{{"UInt8","gameAdded",{}},{"UInt8","flag",{}},
      {"string","m_Name",{}},{"TypelessData","geometry",{}},{"UInt8","tail",{}}});
    af.types[5].nodes[0].align=cf.types[5].nodes[0].align=bool(trial&1);
    af.objects.at(100)={5,EmptyValue(af.types[5],0)};cf.objects.at(100)={5,EmptyValue(cf.types[5],0)};
    auto fill=[&](Fixture& f,bool authored){auto& t=f.types[5];auto& v=f.V(100);
      SetString(t,Child(t,v,"m_Name"),std::string(trial%13+(authored?2:5),authored?'a':'g'));
      SetInteger(t,Child(t,v,"flag"),authored?19:27);SetInteger(t,Child(t,v,"tail"),authored?33:47);
      Child(t,v,"geometry").raw=Bytes(trial*7+3,authored?61:72);
      if(!authored)SetInteger(t,Child(t,v,"gameAdded"),99);
    };fill(af,true);fill(cf,false);
    auto ab=af.BytesOf(),cb=cf.BytesOf();auto author=std::make_shared<const Bytes>(Bundle(ab,af.cab));auto current=std::make_shared<const Bytes>(Bundle(cb,cf.cab));
    auto ar=[author](size_t at,unsigned char* out,size_t n){std::memcpy(out,author->data()+at,n);};
    auto cr=[current](size_t at,unsigned char* out,size_t n){std::memcpy(out,current->data()+at,n);};
    R::Reader a(author->size(),ar),c(current->size(),cr);auto al=a.Layout(a.directory.members[0]),cl=c.Layout(c.directory.members[0]);
    auto described=G::Describe(a,0,al,100,ar);std::set<std::string> selected{"geometry","flag"};if(trial&2)selected.insert("m_Name");
    std::map<std::string,Value> overrides;
    auto expected=cf.V(100);const auto& type=cl.types[cl.objects.at(100).type];
    for(const auto& name:selected){auto copy=Child(af.types[5],af.V(100),name);copy.node=Child(type,expected,name).node;Child(type,expected,name)=std::move(copy);}
    if(trial&4){auto name=Child(type,expected,"m_Name");SetString(type,name,"override");Child(type,expected,"m_Name")=name;overrides["m_Name"]=name;}
    auto payload=G::Compose(c,0,cl,100,described,selected,overrides);
    auto plan=P::BuildRanges(c,0,cl,{{100,payload}});auto prepared=S::BuildRanges(c,{plan.rewrite});
    auto actual=EndfieldInput::Decode(Materialize(prepared.Bind(cr))).members[0].bytes;
    auto oracle=BuildSerialized(cb,cl,{{100,EncodeValue(type,expected)}});
    Require(actual==oracle,"streamed author graft changed padding, native metadata, overrides or undeclared current fields");streamed+=prepared.streamedAuthorBytes;
    RejectRead([&]{G::Compose(c,0,cl,100,described,{"absent"});},"absent selected field");
    auto wrong=described;wrong.type.classId=28;RejectRead([&]{G::Compose(c,0,cl,100,wrong,selected);},"graft class mismatch");
  }
  // A virtual author payload larger than a native uint32 block must be split
  // without reading or owning it. Concurrent cursors retain the author lease.
  auto source=std::make_shared<const Bytes>(Bundle(Bytes{1,2,3},"CAB-host"));
  auto read=[source](size_t at,unsigned char* out,size_t n){std::memcpy(out,source->data()+at,n);};R::Reader reader(source->size(),read);
  constexpr size_t huge=size_t(UINT32_MAX)+4097;auto counter=std::make_shared<std::atomic<size_t>>(0);std::weak_ptr<std::atomic<size_t>> weak=counter;
  auto external=std::make_shared<const EiemInputSpanView::View>(std::vector<EiemInputSpanView::Span>{{0,0,huge,{}}},std::vector<size_t>{huge},
    [counter](size_t,size_t at,unsigned char* out,size_t n){*counter+=n;for(size_t i=0;i<n;++i)out[i]=static_cast<unsigned char>((at+i)*13);});
  S::Rewrite rewrite{0,{{0,huge,{},external}}};auto prepared=S::BuildRanges(reader,{rewrite});
  Require(!counter->load()&&prepared.streamedAuthorBytes==huge&&prepared.literalBytes==0&&prepared.blocks.size()==2&&prepared.authorViews.size()==1,
      "large author source was prepared eagerly or not split by native width");
  auto view=prepared.Bind(read);auto prefix=view->Size()-huge;prepared={};rewrite={};external.reset();counter.reset();Require(!weak.expired(),"streamed author lease lost at preparation return");
  std::atomic<bool> correct{true};std::vector<std::thread> threads;
  for(size_t t=0;t<4;++t)threads.emplace_back([&,t]{try{EiemInputSpanView::Cursor cursor(view);for(size_t k=0;k<32;++k){auto at=size_t(UINT32_MAX)-33+t*47+k*71;cursor.Seek(int64_t(prefix+at),0);Bytes bytes(32);Require(cursor.Read(bytes.data(),bytes.size())==bytes.size(),"author cursor truncated");for(size_t i=0;i<bytes.size();++i)if(bytes[i]!=static_cast<unsigned char>((at+i)*13))correct=false;}}catch(...){correct=false;}});
  for(auto& thread:threads)thread.join();Require(correct,"streamed author concurrent cursors differ");view.reset();Require(weak.expired(),"streamed author lease not retired with final view");
  std::cout<<"PASS 64 native author graft differentials: current added fields, source hash independence, field alignment/overrides; streamedBytes="<<streamed<<" virtualAuthorBytes="<<huge<<" preparePayloadReads=0 concurrentCursors=4 finalLeaseReleased=1\n";
}
void PreloadIntervals() {
  Fixture f;const auto& type=f.T(300);auto& bundle=f.V(300);auto& preloads=ArrayValue(type,Child(type,bundle,"m_PreloadTable"));
  const NativeReference anchor{f.cab,100},a{"CAB-shader",501},b{"CAB-texture",602},local{f.cab,777};
  std::vector<NativeReference> input{anchor,a,anchor,b,{f.cab,20},anchor};preloads.children.clear();
  for(const auto& ref:input){auto value=ArrayElement(type,preloads);SetReference(type,value,ref,f.refs,f.cab);preloads.children.push_back(std::move(value));}preloads.count=input.size();
  std::vector<std::pair<size_t,size_t>> ranges{{0,2},{1,3},{2,4},{6,0},{0,0},{0,6},{1,1}};
  auto& container=ArrayValue(type,Child(type,bundle,"m_Container"));container.children.clear();
  for(size_t i=0;i<ranges.size();++i){auto entry=ArrayElement(type,container);SetString(type,Child(type,entry,"first"),"assets/interval-"+std::to_string(i));auto& info=Child(type,entry,"second");
    SetInteger(type,Child(type,info,"preloadIndex"),ranges[i].first);SetInteger(type,Child(type,info,"preloadSize"),ranges[i].second);container.children.push_back(std::move(entry));}container.count=container.children.size();
  auto& main=Child(type,bundle,"m_MainAsset");SetInteger(type,Child(type,main,"preloadIndex"),6);SetInteger(type,Child(type,main,"preloadSize"),0);
  auto raw=f.BytesOf();auto layout=ParseSerialized(raw);Require(layout.externals==f.refs.externals,"fixture lost cross-CAB references");
  const auto originalExternals=layout.externals;std::set<NativeReference> referenced;NativePreloadExpansion expansion{{anchor,{a,b,local,local,anchor}}};
  auto orderedBundle=bundle;
  auto orderedLayout=layout;
  Require(ExpandNativePreloads(type,orderedBundle,orderedLayout,f.cab,expansion,referenced,NativePreloadPlacement::BeforeAnchor),
    "native preload prerequisites were not inserted");
  const auto& ordered=ConstArray(type,Child(type,orderedBundle,"m_PreloadTable"));
  for(const auto& entry:ConstArray(type,Child(type,orderedBundle,"m_Container")).children){
    const auto& info=Child(type,entry,"second");
    const auto first=Integer(Child(type,info,"preloadIndex")),count=Integer(Child(type,info,"preloadSize"));
    std::set<NativeReference> seen;
    for(size_t i=first;i<first+count;++i){
      const auto current=NullableReference(type,ordered.children.at(i),orderedLayout,f.cab);
      if(current==anchor)Require(seen.count(a)&&seen.count(b)&&seen.count(local),"preload prerequisite appears after its anchor");
      seen.insert(current);
    }
  }
  auto orderedBytes=EncodeValue(type,orderedBundle);
  Require(!ExpandNativePreloads(type,orderedBundle,orderedLayout,f.cab,expansion,referenced,NativePreloadPlacement::BeforeAnchor)&&
    orderedBytes==EncodeValue(type,orderedBundle),"native preload prerequisite replay grew the table");
  Require(ExpandNativePreloads(type,bundle,layout,f.cab,expansion,referenced)&&referenced==std::set<NativeReference>{anchor},"native preload expansion missed repeated anchor");
  const auto& output=ConstArray(type,Child(type,bundle,"m_PreloadTable"));
  for(size_t i=0;i<ranges.size();++i){const auto& info=Child(type,container.children[i],"second");auto first=Integer(Child(type,info,"preloadIndex")),count=Integer(Child(type,info,"preloadSize"));
    Require(first<=output.count&&count<=output.count-first,"native expanded interval exceeds table");
    std::set<NativeReference> actual;for(size_t j=size_t(first);j<first+count;++j)actual.insert(NullableReference(type,output.children[j],layout,f.cab));
    std::set<NativeReference> expected;for(size_t j=ranges[i].first;j<ranges[i].first+ranges[i].second;++j)expected.insert(input[j]);
    if(expected.count(anchor))expected.insert({a,b,local});Require(actual==expected,"native overlapping preload interval lost or added unrelated dependency");
  }
  auto once=EncodeValue(type,bundle);Require(!ExpandNativePreloads(type,bundle,layout,f.cab,expansion,referenced)&&once==EncodeValue(type,bundle)&&layout.externals==originalExternals,"native preload replay grows table or changes external prefix");
  auto invalid=bundle;SetInteger(type,Child(type,Child(type,invalid,"m_MainAsset"),"preloadSize"),1);Rejected([&]{ExpandNativePreloads(type,invalid,layout,f.cab,{},referenced);});
  Rejected([&]{ExpandNativePreloads(type,bundle,layout,f.cab,{{anchor,{{"",1}}}},referenced);});
  std::cout<<"PASS native preload intervals: cross-CAB references, overlapping/nested/empty ranges, repeated anchors, minimal closure and idempotent replay\n";
}
void RetainedEffectSnapshot() {
  namespace A=EiemDemandAuthorResources;namespace F=EiemAuthorResourceFile;namespace M=EiemAuthorResourceMetadata;
  auto folder=std::filesystem::temp_directory_path()/("eff-effect-snapshot-"+std::to_string(GetCurrentProcessId()));
  Require(!std::filesystem::exists(folder),"effect snapshot fixture exists");std::filesystem::create_directory(folder);
  struct Cleanup{std::filesystem::path root;~Cleanup(){std::error_code ignored;std::filesystem::remove_all(root,ignored);}}cleanup{folder};
  auto path=folder/"effect.effres";
  auto publish=[&](const Bytes& native){EiemEffectNative::Bundle declaration;declaration.file="effect.effres";declaration.size=native.size();
    auto digest=Sha(native.data(),native.size());declaration.hash=Hex(digest.data(),digest.size());
    EiemResourceReloadPlan::Save(path,F::Encode(5,M::EncodeEffect("ResourceEffect",declaration.file,declaration.hash,native.size()),native));return declaration;};
  auto original=Bundle(Bytes(4096,17),"CAB-original"),replacement=Bundle(Bytes(6144,51),"CAB-replacement");
  auto declaration=publish(original);auto first=A::OpenEffectInput(folder,declaration);
  auto nextDeclaration=publish(replacement);
  Require(Materialize(first)==original,"in-place Effect replacement changed a published native archive");
  auto second=A::OpenEffectInput(folder,nextDeclaration);Require(Materialize(second)==replacement,"new Effect generation missed replacement");
  EiemResourceReloadPlan::Save(path,{});
  std::atomic<bool> correct{true};std::vector<std::thread> readers;
  for(size_t i=0;i<4;++i)readers.emplace_back([&,i]{try{const auto& expected=i&1?replacement:original;
    EiemInputSpanView::Cursor cursor(i&1?second:first);Bytes bytes(63);
    for(size_t at=0;at+bytes.size()<expected.size();at+=97){cursor.Seek(int64_t(at),0);
      if(cursor.Read(bytes.data(),bytes.size())!=bytes.size()||!std::equal(bytes.begin(),bytes.end(),expected.begin()+at))correct=false;}
  }catch(...){correct=false;}});
  for(auto& reader:readers)reader.join();Require(correct,"truncated author file changed concurrent old/new native Effect streams");
  std::cout<<"PASS Effect overwrite: growing replacement and truncation, old/new native archives byte-exact through four concurrent cursors\n";
}
void NativeCatalogAssembly() {
  RetainedEffectSnapshot();
  namespace D=EiemRuntimeAuthorDirectory;namespace N=EiemDemandNativeAssembly;
  namespace M=EiemAuthorResourceMetadata;namespace F=EiemAuthorResourceFile;
  auto folder=std::filesystem::temp_directory_path()/("eff-native-catalog-"+std::to_string(GetCurrentProcessId()));
  Require(!std::filesystem::exists(folder),"native catalog fixture exists");std::filesystem::create_directories(folder/"materials");std::filesystem::create_directories(folder/"meshes");
  struct Cleanup{std::filesystem::path root;~Cleanup(){std::error_code ignored;std::filesystem::remove_all(root,ignored);}}cleanup{folder};
  Fixture fixture;fixture.types[5]=Schema(43,{{"string","m_Name",{}},{"TypelessData","m_VertexData",{}},{"TypelessData","m_IndexBuffer",{}}});
  fixture.objects.at(100)={5,EmptyValue(fixture.types[5],0)};auto& mt=fixture.types[5];SetString(mt,Child(mt,fixture.V(100),"m_Name"),"Static");
  Child(mt,fixture.V(100),"m_VertexData").raw=Bytes(4096,17);Child(mt,fixture.V(100),"m_IndexBuffer").raw=Bytes(6,1);
  auto& bt=fixture.types[4];
  auto& hashes=ArrayValue(bt,Child(bt,fixture.V(300),"m_HashContainer"));auto hashEntry=ArrayElement(bt,hashes);SetInteger(bt,Child(bt,hashEntry,"first"),42);SetReference(bt,Child(bt,Child(bt,hashEntry,"second"),"asset"),{fixture.cab,100},fixture.refs,fixture.cab);hashes.children={hashEntry};hashes.count=1;
  // The two native renderers intentionally select different original materials.
  fixture.Add(201,6);auto& secondMaterials=ArrayValue(fixture.T(23),Child(fixture.T(23),fixture.V(23),"m_Materials"));secondMaterials.children.clear();secondMaterials.count=0;
  fixture.List(23,"m_Materials",{201});auto raw=fixture.BytesOf();auto source=std::make_shared<const Bytes>(Bundle(raw,fixture.cab));
  auto read=[source](size_t at,unsigned char* out,size_t n){memcpy(out,source->data()+at,n);};
  for(size_t count:{size_t(0),size_t(1),size_t(3)}){
    D::Directory directory;directory.mod="native-fixture";directory.rules.push_back({"ReplaceStatic",{{0,{"assets/static.mesh","Static"}}},{},!count});
    D::MaterialEntry material;material.id="MaterialBody";material.file="materials/material.effres";material.source={"assets/game/material.mat","GameMaterial"};
    Bytes authorMaterial{'f','o','r','m','a','t','=','E','F','F','M','A','T','\n'};material.authorBytes=authorMaterial.size();auto materialAuthorHash=Sha(authorMaterial.data(),authorMaterial.size());material.hash=Hex(materialAuthorHash.data(),materialAuthorHash.size());directory.materials.push_back(material);
    EiemResourceReloadPlan::Save(folder/std::filesystem::u8path(material.file),F::Encode(2,M::EncodeMaterial(material),authorMaterial));
    for(size_t i=0;i<count;++i){D::MeshAsset mesh;mesh.part="PartP"+std::to_string(i);mesh.file="meshes/"+mesh.part+".effres";mesh.path="assets/static.mesh";mesh.marker="native-P"+std::to_string(i);mesh.material="MaterialBody";mesh.vertices=3;mesh.indices=3;mesh.fields={"m_Name","m_VertexData","m_IndexBuffer"};
      auto value=fixture.V(100);SetString(mt,Child(mt,value,"m_Name"),mesh.marker);Child(mt,value,"m_VertexData").raw.assign(1024*1024+37,static_cast<unsigned char>(i+3));
      auto asset=EiemAuthorMeshBundle::Isolate(raw,fixture.cab,100,mesh.path,value,std::string(64,static_cast<char>('a'+i)));auto digest=Sha(asset.bytes.data(),asset.bytes.size());mesh.hash=Hex(digest.data(),digest.size());
      Bytes editable{'E','F','F','M','E','S','H',0,6,0,0,0};mesh.nativeBytes=asset.bytes.size();mesh.authorBytes=editable.size();auto editableHash=Sha(editable.data(),editable.size());mesh.authorHash=Hex(editableHash.data(),editableHash.size());
      Bytes payload=asset.bytes;payload.insert(payload.end(),editable.begin(),editable.end());EiemResourceReloadPlan::Save(folder/std::filesystem::u8path(mesh.file),F::Encode(1,M::EncodeMesh(mesh),payload));directory.meshes.push_back(mesh);directory.rules.front().parts.push_back(mesh.part);
    }
    EiemAuthorControlMetadata::State controls;EiemResourceReloadPlan::Save(folder/"controls.effres",F::Encode(6,M::EncodeControls(controls),{}));
    std::ostringstream ini;ini<<"[Mod]\nformat=3\nid=native-fixture\nkey_switch_enabled=1\n\n[Constants]\n\n"
      <<"[MaterialBody]\npath="<<material.file<<"\nsource.path="<<material.source.path<<"\nsource.asset="<<material.source.asset<<"\n\n";
    ini<<"[ResourceControls]\ntype=controls\npath=controls.effres\n\n";
    for(const auto& mesh:directory.meshes){auto suffix=mesh.part.substr(strlen("Part"));ini<<"[Mesh"<<suffix<<"]\npath="<<mesh.file<<"\n\n["<<mesh.part<<"]\nmesh=Mesh"<<suffix<<"\nmaterial=MaterialBody\nvisible=1\n\n";}
    ini<<"[MeshUnhit]\npath=missing/unhit.mesh.effres\n\n"
      <<"[PartUnhit]\nmesh=MeshUnhit\nmaterial=MaterialBody\nvisible=1\n\n";
    ini<<"[ReplaceStatic]\ntarget.path=assets/static.mesh\ntarget.asset=Static\n";
    if(count){ini<<"parts=";for(size_t i=0;i<count;++i){if(i)ini<<',';ini<<"PartP"<<i;}ini<<'\n';}else ini<<"handling=skip\n";
    ini<<"\n[ReplaceUnhit]\ntarget.path=assets/unhit.mesh\ntarget.asset=Unhit\nparts=PartUnhit\n";
    {std::ofstream output(folder/"mod.ini",std::ios::binary|std::ios::trunc);output<<ini.str();Require(bool(output),"native Catalog Mod INI output failed");}
    EiemResourceReloadPlan::Save(folder/"assets.bin",Bytes{'o','l','d'});auto catalog=std::make_shared<EiemDemandAuthorResources::Catalog>(folder);
    Require(!catalog->OpenMeshes(),"native catalog eagerly opened an authored asset");N::Author author(catalog);R::Reader current(source->size(),read);auto layout=current.Layout(current.directory.members[0]);
    AssetIndex targets;targets[{"assets/static.mesh","Static"}]={};auto& target=targets.begin()->second;target.cab=fixture.cab;target.pathId=100;target.classId=43;
    auto carrier=N::PrepareCarrier(current,0,layout,author,targets);auto prepared=S::BuildRanges(current,{carrier.plan.rewrite});auto view=prepared.Bind(read);
    Require(carrier.parts.size()==count&&carrier.addedObjects==(count?count-1:0)&&catalog->OpenMeshes()==count,"native 0/1/N carrier resource count differs");
    if(count){auto first=catalog->GetMesh("PartP0");Require(first->metadataReadBytes<64*1024&&first->object.size>1024*1024,"native metadata read includes authored vertex payload");
      std::vector<std::thread> threads;std::atomic<bool> same{true};for(size_t i=0;i<4;++i)threads.emplace_back([&]{if(catalog->GetMesh("PartP0")!=first)same=false;});for(auto& thread:threads)thread.join();Require(same,"concurrent author asset requests duplicated a native input");}
    if(count){std::ostringstream aliases;aliases<<ini.str()<<"\n[PartAlias]\nmesh=MeshP0\nmaterial_slot=2\nvisible=1\n";
      // A second assembly name must reuse author geometry without rewriting it.
      auto text=aliases.str();{std::ofstream out(folder/"mod.ini",std::ios::binary|std::ios::trunc);out<<text;}
      EiemDemandAuthorResources::Catalog aliasesCatalog(folder);auto originalMesh=aliasesCatalog.GetMesh("PartP0");auto aliasMesh=aliasesCatalog.GetMesh("PartAlias");
      Require(aliasMesh->declaration.part=="PartAlias"&&aliasMesh->declaration.materialSlot==2&&aliasMesh->declaration.material.empty()&&aliasMesh->object.size==originalMesh->object.size,"Mesh resource could not be independently assembled by multiple Part names");}
    if(count==3){
      auto text=ini.str();
      const auto parts=text.find("parts=PartP0,PartP1,PartP2");
      text.replace(parts,strlen("parts=PartP0,PartP1,PartP2"),"parts=PartAlias,PartP0,PartP1,PartP2");
      text+="\n[PartAlias]\nmesh=MeshP0\nmaterial=MaterialAlternate\nadditive=1\nvisible=0\n";
      text+="\n[MaterialAlternate]\npath=materials/alternate.effres\nsource.path=assets/game/material.mat\nsource.asset=GameMaterial\n";
      {std::ofstream out(folder/"mod.ini",std::ios::binary|std::ios::trunc);out<<text;}
      N::Author aliases(std::make_shared<EiemDemandAuthorResources::Catalog>(folder));
      EiemNativeEditTransaction::Member shared(current,0,layout);
      auto sharedCarrier=N::StageCarrier(shared,current,0,aliases,targets);
      Require(sharedCarrier.parts.size()==4&&sharedCarrier.addedObjects==2&&
        sharedCarrier.parts[0].id==100&&sharedCarrier.parts[1].id==100,"one shared Mesh was emitted per Part");
      auto mesh=shared.Project(100,{"m_Name"});const auto& meshName=Child(mt,mesh,"m_Name").raw;
      const auto& targetIdentity=targets.begin()->first;
      Require(Text(meshName.data(),meshName.size())==targetIdentity.asset,
        "native name lookup cannot find the replaced Mesh");
      const auto matches=N::MatchConsumers(shared,aliases,targets);
      const auto uses=EiemDemandMaterialAssembly::CollectUses(aliases,matches);
      Require(std::count_if(uses.begin(),uses.end(),[](const auto& use){return use.material=="MaterialAlternate";})==2&&
        !aliases.catalog->OpenMaterials(),"material discovery changed the hidden variant's matched PFB dependencies");
      auto consumers=N::StageConsumer(shared,aliases,targets,sharedCarrier.parts);
      Require(consumers.result.parts.size()==8,"sharing a Mesh removed distinct Renderer Parts");
      for(const auto& part:consumers.result.parts)if(part.part=="PartAlias"){
        const auto& goType=shared.Layout().types.at(shared.Layout().objects.at(part.owner).type);
        auto go=shared.Object(part.owner);const auto& name=Child(goType,go,"m_Name").raw;
        Require(part.mesh==100&&RendererPartMarker(Text(name.data(),name.size()))==RuntimePartName(aliases.package,"PartAlias",targetIdentity),
          "the shared Mesh Renderer lost its independent Part provenance");
      }
      auto variants=ini.str();
      variants.replace(variants.find("[Constants]\n"),12,"[Constants]\npersist $outfit=0\n");
      for(size_t i=0;i<3;++i){
        const auto suffix=std::to_string(i);
        const auto section=variants.find("[PartP"+suffix+"]");
        const auto end=variants.find("\n\n",section);
        variants.replace(section,end-section,"[PartP"+suffix+"]\nmesh=MeshP0\nmaterial=MaterialP"+suffix+"\nvisible=$outfit == "+suffix);
        variants+="\n[MaterialP"+suffix+"]\npath=materials/unique"+suffix+".effres\nsource.path=assets/game/material.mat\nsource.asset=GameMaterial\n";
        const auto variable=std::string("$outfit");
        auto visible=EiemExpression::Make();visible->op=EiemExpression::Equal;
        visible->left=EiemExpression::Make();visible->left->op=EiemExpression::Variable;visible->left->variable=variable;
        visible->right=EiemExpression::Make();visible->right->number=double(i);
        controls.defaults[variable]=0;controls.parts["PartP"+suffix]={std::move(visible),{}};
      }
      EiemResourceReloadPlan::Save(folder/"controls.effres",F::Encode(6,M::EncodeControls(controls),{}));
      {std::ofstream out(folder/"mod.ini",std::ios::binary|std::ios::trunc);out<<variants;}
      N::Author options(std::make_shared<EiemDemandAuthorResources::Catalog>(folder));
      EiemNativeEditTransaction::Member merged(current,0,layout);
      auto mergedCarrier=N::StageCarrier(merged,current,0,options,targets);
      auto owners=N::MatchConsumers(merged,options,targets);
      auto switches=N::MaterialSwitchConsumers(merged,options,owners);
      Require(options.materialSwitches.size()==1,"material Parts could not be planned");
      Require(switches.size()==2,"material Parts could not merge every source Renderer: "+std::to_string(switches.size()));
      Require(mergedCarrier.addedObjects==0,"material Parts kept extra Meshes");
      Require(EiemDemandMaterialAssembly::CollectUses(options,owners,&merged,{},&switches).empty(),
        "material Parts entered Prefab material requests");
      const RendererMaterialReferences authored;
      auto output=N::StageConsumer(merged,options,targets,mergedCarrier.parts,&authored,nullptr,&owners,&switches,42);
      Require(output.result.parts.size()==2&&!options.catalog->OpenMaterials()&&!options.catalog->OpenTextures(),
        "merged Renderer assembly opened an unselected author resource or lost a native owner");
      for(const auto& part:output.result.parts)
        Require(part.sourceRenderer==part.renderer&&part.material==(part.sourceRenderer==13?200:201),
          "merged Renderer lost its source slot or created a copy");
      auto invalid=options.package;
      invalid.parts.at("PartP1").visible=invalid.parts.at("PartP0").visible;
      Require(!EiemMaterialSwitch::Plan(invalid,invalid.rules.at("ReplaceStatic"),targetIdentity),
        "overlapping options lost their independent Renderers");
      size_t base=0;
      auto marker=EiemMaterialSwitch::Marker(RuntimePartName(options.package,"PartP0",targetIdentity));
      auto scoped=EiemMaterialSwitch::ScopedMarker(marker,42);
      Require(EiemMaterialSwitch::MarkerScope(scoped,base)==42&&scoped.substr(0,base)==marker,
        "merged Renderer anchor lost its owning manifest");
      EiemNativeEditTransaction::Member fading(current,0,layout);
      auto fadingCarrier=N::StageCarrier(fading,current,0,options,targets);
      auto fadingOwners=N::MatchConsumers(fading,options,targets);
      auto fadingSwitches=N::MaterialSwitchConsumers(fading,options,fadingOwners,{},
        [](const N::Author&,const EiemMaterialSwitch::Assembly&){return true;});
      Require(EiemDemandMaterialAssembly::CollectUses(options,fadingOwners,&fading,{},&fadingSwitches).empty(),
        "adding a dissolve draw restored eager material requests");
      auto fadingOutput=N::StageConsumer(fading,options,targets,fadingCarrier.parts,&authored,nullptr,
        &fadingOwners,&fadingSwitches,42);
      const auto& fadingLayout=fading.Layout();
      auto typeOf=[&](int64_t id)->const Type&{return fadingLayout.types.at(fadingLayout.objects.at(id).type);};
      Require(fadingOutput.result.parts.size()==2&&fadingOutput.result.switchOutgoing.size()==2,
        "dissolve changed the number of authored Renderer bindings");
      for(const auto& [primary,outgoing]:fadingOutput.result.switchOutgoing){
        const auto value=fading.Object(outgoing);
        const auto& type=typeOf(outgoing);
        const auto owner=NullableReference(type,Child(type,value,"m_GameObject"),fadingLayout,fixture.cab).second;
        const auto object=fading.Object(owner);
        const auto& goType=typeOf(owner);
        const auto& name=Child(goType,object,"m_Name").raw;
        Require(!Integer(Child(type,value,"m_Enabled"))&&!Integer(Child(goType,object,"m_IsActive"))&&
          RendererPartMarker(Text(name.data(),name.size()))==scoped+std::string(EiemMaterialSwitch::outgoingSuffix),
          "outgoing Renderer is active in the Prefab or is missing exact switch identity");
        const auto& slots=ConstArray(type,Child(type,value,"m_Materials"));
        Require(slots.count==1&&NullableReference(type,slots.children.front(),fadingLayout,fixture.cab).second==(primary==13?200:201),
          "outgoing draw added an authored material to the Prefab");
      }
      const auto helper=fading.Object(15),lod=fading.Object(14);
      const auto& scripted=ConstArray(typeOf(15),Child(typeOf(15),helper,"customRenderers"));
      Require(scripted.count==1&&NullableReference(typeOf(15),scripted.children.front(),fadingLayout,fixture.cab).second==13,
        "outgoing Renderer entered the game's scripted part list");
      const auto& levels=ConstArray(typeOf(14),Child(typeOf(14),lod,"m_LODs"));
      const auto& lodRenderers=ConstArray(typeOf(14),Child(typeOf(14),levels.children.front(),"renderers"));
      Require(lodRenderers.count==2&&
        NullableReference(typeOf(14),Child(typeOf(14),lodRenderers.children.back(),"renderer"),fadingLayout,fixture.cab).second==
          fadingOutput.result.switchOutgoing.at(13),"outgoing Renderer lost primary LOD membership");

      auto mixedIni=variants;
      const std::string originalParts="parts=PartP0,PartP1,PartP2";
      mixedIni.replace(mixedIni.find(originalParts),originalParts.size(),"parts=PartPTrim,PartP0,PartP1,PartPPanel,PartP2");
      mixedIni+="\n[PartPTrim]\nmesh=MeshP1\nmaterial=MaterialBody\nadditive=1\nvisible=1\n"
        "\n[PartPPanel]\nmesh=MeshP1\nmaterial=MaterialBody\nvisible=1\n";
      {std::ofstream out(folder/"mod.ini",std::ios::binary|std::ios::trunc);out<<mixedIni;}
      auto installed=std::make_shared<N::Author>(std::make_shared<EiemDemandAuthorResources::Catalog>(folder));
      auto mixed=N::Author::Compose({installed});
      EiemNativeEditTransaction::Member mixedTransaction(current,0,layout);
      const auto mixedCarrier=N::StageCarrier(mixedTransaction,current,0,*mixed,targets);
      const auto mixedOwners=N::MatchConsumers(mixedTransaction,*mixed,targets);
      const auto mixedSwitches=N::MaterialSwitchConsumers(mixedTransaction,*mixed,mixedOwners,{},
        [](const N::Author&,const EiemMaterialSwitch::Assembly&){return true;});
      const auto mixedUses=EiemDemandMaterialAssembly::CollectUses(*mixed,mixedOwners,&mixedTransaction,{},&mixedSwitches);
      const auto partPrefix=EiemComposedPackage::Prefix(installed->package.id);
      Require(mixedSwitches.size()==2&&mixedUses.size()==4&&mixedCarrier.addedObjects==1,
        "independent Parts disabled material switching, duplicated a Mesh, or loaded the inactive option's Materials");
      RendererMaterialReferences mixedMaterials;
      for(const auto& use:mixedUses){
        Require(use.key.second==partPrefix+"PartPTrim"||use.key.second==partPrefix+"PartPPanel",
          "mixed Prefab preloaded a material switch variant");
        mixedMaterials.emplace(use.key,NativeReference{fixture.cab,201});
      }
      const auto mixedOutput=N::StageConsumer(mixedTransaction,*mixed,targets,mixedCarrier.parts,
        &mixedMaterials,nullptr,&mixedOwners,&mixedSwitches,42);
      Require(mixedOutput.result.parts.size()==6&&mixedOutput.result.switchOutgoing.size()==2&&
        !mixed->catalog->OpenMaterials()&&!mixed->catalog->OpenTextures(),
        "mixed Prefab lost independent Parts or expanded one Renderer per variant");
      for(const auto& part:mixedOutput.result.parts){
        const bool primary=part.part==partPrefix+"PartP0";
        Require((part.renderer==part.sourceRenderer)==primary&&
          part.material==(primary&&part.sourceRenderer==13?200:201),
          "mixed Prefab changed native Renderer ownership or a separate Part's material");
      }
      const auto& mixedLayout=mixedTransaction.Layout();
      const auto& mixedHelperType=mixedLayout.types.at(mixedLayout.objects.at(15).type);
      const auto mixedHelper=mixedTransaction.Object(15);
      const auto& mixedScripted=ConstArray(mixedHelperType,Child(mixedHelperType,mixedHelper,"customRenderers"));
      std::vector<int64_t> expectedScripted;
      for(const auto& part:mixedOutput.result.parts)if(part.sourceRenderer==13)expectedScripted.push_back(part.renderer);
      Require(mixedScripted.count==expectedScripted.size(),"mixed native helper lost independent renders");
      for(size_t i=0;i<expectedScripted.size();++i)
        Require(NullableReference(mixedHelperType,mixedScripted.children.at(i),mixedLayout,fixture.cab).second==expectedScripted[i],
          "material switching reordered the surviving scripted Renderers");
      Require(EiemMaterialSwitch::Topology(installed->package)!=EiemMaterialSwitch::Topology(invalid),
        "F10 could keep a Prefab after the switch topology changed");
      std::cout<<"PASS mixed Parts: original Renderer shared, two independent Parts retained per owner, only independent Materials collected\n";

      auto scopedIni=variants;
      const std::set<Identity> allowed{{"assets/game/material.mat","GameMaterial"}};
      for(size_t i=0;i<3;++i){
        const auto suffix=std::to_string(i);
        const auto section=scopedIni.find("[PartP"+suffix+"]");
        const auto end=scopedIni.find("\n\n",section);
        scopedIni.insert(end,"\nmaterial_scope=visible\nmaterial_binding.0.mesh.path=assets/static.mesh"
          "\nmaterial_binding.0.mesh.asset=Static\nmaterial_binding.0.material.path=assets/game/material.mat"
          "\nmaterial_binding.0.material.asset=GameMaterial");
      }
      {std::ofstream out(folder/"mod.ini",std::ios::binary|std::ios::trunc);out<<scopedIni;}
      auto scopedAuthor=std::make_shared<N::Author>(std::make_shared<EiemDemandAuthorResources::Catalog>(folder));
      auto eligible=N::Author::Compose({scopedAuthor});
      EiemNativeEditTransaction::Member scopedTransaction(current,0,layout);
      const auto scopedCarrier=N::StageCarrier(scopedTransaction,current,0,*eligible,targets);
      const auto scopedOwners=N::MatchConsumers(scopedTransaction,*eligible,targets);
      const auto matchSlot=[&](const NativeReference& material,const std::set<Identity>& identities){
        Require(EiemMaterialSwitch::SameTargets(identities,allowed),"merged selection changed the source Material identity");
        return material==NativeReference{fixture.cab,200};
      };
      const auto eligibleSwitches=N::MaterialSwitchConsumers(scopedTransaction,*eligible,scopedOwners,{},{},matchSlot);
      Require(eligibleSwitches.size()==1&&eligibleSwitches.count(13),
        "only the Renderer with the required source Material should share its variants");
      Require(EiemDemandMaterialAssembly::CollectUses(*eligible,scopedOwners,&scopedTransaction,matchSlot,&eligibleSwitches).empty(),
        "merged or unmatched source Material variants entered the Prefab's eager dependencies");
      const auto scopedOutput=N::StageConsumer(scopedTransaction,*eligible,targets,scopedCarrier.parts,
        &authored,nullptr,&scopedOwners,&eligibleSwitches,42);
      Require(scopedOutput.result.parts.size()==4&&
        std::all_of(scopedOutput.result.parts.begin(),scopedOutput.result.parts.end(),[&](const auto& part){
          return part.material==(part.sourceRenderer==13?200:201);
        }),"scoped merge lost the original slot or visibility Parts of the unmatched Renderer");
      auto differentFilter=scopedAuthor->package;
      differentFilter.parts.at("PartP1").materialBindings[targetIdentity]={{"assets/game/other.mat","OtherMaterial"}};
      differentFilter.parts.at("PartP2").materialBindings.clear();
      Require(!EiemMaterialSwitch::Plan(differentFilter,differentFilter.rules.at("ReplaceStatic"),targetIdentity),
        "variants with different source Material filters shared a Renderer");
      std::cout<<"PASS source Material filters preserve matching, unmatched Parts and native slots\n";

      controls={};
      EiemResourceReloadPlan::Save(folder/"controls.effres",F::Encode(6,M::EncodeControls(controls),{}));
      {std::ofstream out(folder/"mod.ini",std::ios::binary|std::ios::trunc);out<<ini.str();}
      std::cout<<"PASS material switch assembly: three variants, two native owners, inactive LOD dissolve draws, zero authored Material/Texture prefab preloads\n";

      constexpr size_t heavyOptions=901;
      std::ostringstream heavy;
      heavy<<"[Mod]\nformat=3\nid=heavy-switch\ncontrols=ini\n\n[Constants]\npersist $outfit=0\n"
        <<"\n[MeshP0]\npath=meshes/PartP0.effres\n"
        <<"\n[ReplaceStatic]\ntarget.path=assets/static.mesh\ntarget.asset=Static\nparts=";
      for(size_t i=0;i<heavyOptions;++i)heavy<<(i?",":"")<<"PartStyle"<<i;
      for(size_t i=0;i<heavyOptions;++i)
        heavy<<"\n\n[PartStyle"<<i<<"]\nmesh=MeshP0\nmaterial=MaterialStyle"<<i<<"\nvisible=$outfit == "<<i
          <<"\n\n[MaterialStyle"<<i<<"]\npath=materials/style"<<i<<".effres\n"
          <<"source.path=assets/game/material.mat\nsource.asset=GameMaterial";
      {std::ofstream out(folder/"mod.ini",std::ios::binary|std::ios::trunc);out<<heavy.str()<<'\n';}
      N::Author heavyAuthor(std::make_shared<EiemDemandAuthorResources::Catalog>(folder));
      EiemNativeEditTransaction::Member heavyTransaction(current,0,layout);
      const auto heavyCarrier=N::StageCarrier(heavyTransaction,current,0,heavyAuthor,targets);
      const auto heavyOwners=N::MatchConsumers(heavyTransaction,heavyAuthor,targets);
      const auto heavySwitches=N::MaterialSwitchConsumers(heavyTransaction,heavyAuthor,heavyOwners);
      const auto eagerUses=EiemDemandMaterialAssembly::CollectUses(heavyAuthor,heavyOwners,&heavyTransaction);
      const auto lazyUses=EiemDemandMaterialAssembly::CollectUses(heavyAuthor,heavyOwners,&heavyTransaction,{},&heavySwitches);
      const auto heavyOutput=N::StageConsumer(heavyTransaction,heavyAuthor,targets,heavyCarrier.parts,
        &authored,nullptr,&heavyOwners,&heavySwitches,42);
      Require(heavyOwners.consumers.size()==2&&heavySwitches.size()==2&&heavyOutput.result.parts.size()==2&&
        eagerUses.size()==heavyOptions*2&&lazyUses.empty()&&heavyCarrier.addedObjects==0&&
        !heavyAuthor.catalog->OpenMaterials()&&!heavyAuthor.catalog->OpenTextures(),
        "high-count material switch expanded renderers, Meshes or authored preload dependencies");
      std::cout<<"PASS 901 choices: sourceRenderers="<<heavyOwners.consumers.size()<<" eagerMaterialUses="<<eagerUses.size()
        <<" lazyMaterialUses="<<lazyUses.size()<<" assembledRenderers="<<heavyOutput.result.parts.size()<<"\n";
      {std::ofstream out(folder/"mod.ini",std::ios::binary|std::ios::trunc);out<<ini.str();}
    }
    // Reopen the carrier VIEW, without serializing a temporary complete input.
    auto viewRead=[view](size_t at,unsigned char* out,size_t n){Require(view->ReadAt(at,out,n)==n,"carrier view read truncated");};R::Reader consumer(view->Size(),viewRead);auto updated=consumer.Layout(consumer.directory.members[0]);
    auto built=N::PrepareConsumer(consumer,0,updated,author,targets,carrier.parts);auto output=S::BuildRanges(consumer,{built.plan.rewrite});auto actual=EndfieldInput::Decode(Materialize(output.Bind(viewRead)));auto after=ParseSerialized(actual.members[0].bytes);
    // Carrier and consumer may live in the same actual native input. Publish
    // one object table without materializing/reopening a full intermediate.
    EiemNativeEditTransaction::Member transaction(current,0,layout);
    auto stagedCarrier=N::StageCarrier(transaction,current,0,author,targets);
    if(count){auto projected=transaction.Project(100,{"m_Name"});
      const auto& replacedName=Child(mt,projected,"m_Name").raw;
      Require(Text(replacedName.data(),replacedName.size())==targets.begin()->first.asset,
        "primary replacement changed the native Mesh name");
      auto bounded=current.limits.fieldBytes;current.limits.fieldBytes=1024;
      Rejected([&]{transaction.Object(100);});current.limits.fieldBytes=bounded;
    }
    auto matches=N::MatchConsumers(transaction,author,targets);
    auto uses=EiemDemandMaterialAssembly::CollectUses(author,matches);
    Require(matches.consumers.size()==2&&uses.size()==count*2&&!catalog->OpenMaterials(),
      "shared discovery lost native owners/material uses or eagerly opened material files");
    auto previousParts=stagedCarrier.parts;
    previousParts.push_back({{"assets/unhit.mesh","Unhit"},"ReplaceUnhit","PartUnhit"});
    N::Author restored(catalog);
    N::EnsureStagedMeshMetadata(restored,previousParts,matches);
    Require(restored.bindings.size()==count&&catalog->OpenMeshes()==count,
      "native consumer did not restore exactly the matched Mesh metadata");
    auto stagedConsumer=N::StageConsumer(transaction,restored,targets,previousParts,nullptr,nullptr,&matches);
    auto single=S::BuildRanges(current,{transaction.Commit().rewrite});
    auto combined=EndfieldInput::Decode(Materialize(single.Bind(read)));auto cl=ParseSerialized(combined.members[0].bytes);
    Require(cl.order==after.order&&cl.externals==after.externals&&stagedConsumer.result.matches==built.result.matches,"single native assembly transaction lost objects or dependencies");
    for(auto id:after.order){const auto& a=after.objects.at(id);const auto& c=cl.objects.at(id);
      Require(a.type==c.type&&a.size==c.size&&std::equal(actual.members[0].bytes.begin()+a.offset,actual.members[0].bytes.begin()+a.offset+a.size,combined.members[0].bytes.begin()+c.offset),"single native transaction differs from staged oracle");}
    Require(built.result.matches==2&&built.result.parts.size()==count*2,"native consumer 0/1/N did not cover both Prefab roots");
    std::map<std::string,NativeReference> shared;
    for(const auto& part:built.result.parts){auto inserted=shared.emplace(part.part,NativeReference{part.meshCab,part.mesh});Require(inserted.second||inserted.first->second==NativeReference{part.meshCab,part.mesh},"native consumers duplicated an authored Mesh");
      if(part.renderer==part.sourceRenderer){
        const auto& bytes=actual.members[0].bytes;
        const auto& transformType=after.types.at(after.objects.at(part.transform).type);
        const auto transform=ObjectValue(bytes,after,part.transform);
        size_t markers=0;
        for(const auto& ref:ConstArray(transformType,Child(transformType,transform,"m_Children")).children){
          const auto child=NullableReference(transformType,ref,after,fixture.cab).second;
          const auto& childType=after.types.at(after.objects.at(child).type);
          const auto childTransform=ObjectValue(bytes,after,child);
          const auto owner=NullableReference(childType,Child(childType,childTransform,"m_GameObject"),after,fixture.cab).second;
          const auto& ownerType=after.types.at(after.objects.at(owner).type);
          const auto go=ObjectValue(bytes,after,owner);
          const auto& name=Child(ownerType,go,"m_Name").raw;
          if(Text(name.data(),name.size())==RendererPartTag("",RuntimePartName(author.package,part.part,targets.begin()->first)))++markers;
        }
        Require(markers==1,"in-place replacement lost its exact Renderer part binding");
      }
      const auto& type=after.types.at(after.objects.at(part.renderer).type);auto value=ObjectValue(actual.members[0].bytes,after,part.renderer);const auto& materials=ConstArray(type,Child(type,value,"m_Materials"));
      Require(NullableReference(type,materials.children[0],after,fixture.cab).second==(part.sourceRenderer==13?200:201),"source-material mode reused another renderer's Material: source="+std::to_string(part.sourceRenderer)+" renderer="+std::to_string(part.renderer)+" material="+std::to_string(NullableReference(type,materials.children[0],after,fixture.cab).second));}
    Require(shared.size()==count,"native carrier generated duplicate resources per consumer");
    if(count==1){
      // The game can deserialize a prepared carrier again when its UI model
      // is reopened, before F10. Explorer-style overwrites must not alter its
      // deferred author spans, even when the replacement has the same size.
      auto pinnedView=single.Bind(read);auto before=Materialize(pinnedView);
      const auto path=folder/std::filesystem::u8path(directory.meshes.front().file);
      auto original=EiemDirectory::Read(path);auto replacementMesh=directory.meshes.front();
      auto metadataOnly=EiemDemandAuthorResources::ReadMeshMetadata(folder,replacementMesh,replacementMesh.part);
      Require(!metadataOnly.file->SnapshotBytes(),"control metadata eagerly copied Mesh payload");
      auto value=fixture.V(100);SetString(mt,Child(mt,value,"m_Name"),replacementMesh.marker);
      Child(mt,value,"m_VertexData").raw.assign(1024*1024+37,0x5a);
      auto asset=EiemAuthorMeshBundle::Isolate(raw,fixture.cab,100,replacementMesh.path,value,std::string(64,'f'));
      replacementMesh.nativeBytes=asset.bytes.size();auto digest=Sha(asset.bytes.data(),asset.bytes.size());replacementMesh.hash=Hex(digest.data(),digest.size());
      Bytes editable{'E','F','F','M','E','S','H',0,6,0,0,0};auto payload=asset.bytes;payload.insert(payload.end(),editable.begin(),editable.end());
      auto replacement=F::Encode(1,M::EncodeMesh(replacementMesh),payload);
      Require(replacement.size()==original.size(),"valid overwrite fixture does not preserve file size");
      EiemResourceReloadPlan::Save(path,replacement);
      Require(Materialize(pinnedView)==before,"in-place Mod overwrite changed a published native carrier before F10");
      Rejected([&]{EiemDemandAuthorResources::OpenMesh(folder,replacementMesh,&metadataOnly);});
      auto nextCatalog=std::make_shared<EiemDemandAuthorResources::Catalog>(folder);N::Author nextAuthor(nextCatalog);
      R::Reader nextCurrent(source->size(),read);auto nextCarrier=N::PrepareCarrier(nextCurrent,0,nextCurrent.Layout(nextCurrent.directory.members[0]),nextAuthor,targets);
      auto nextView=S::BuildRanges(nextCurrent,{nextCarrier.plan.rewrite}).Bind(read);
      Require(Materialize(nextView)!=Materialize(view),"new author generation did not observe replacement Mesh");
      auto nextNative=EndfieldInput::Decode(Materialize(nextView));auto nextLayout=ParseSerialized(nextNative.members.front().bytes);
      auto nextValue=ObjectValue(nextNative.members.front().bytes,nextLayout,100);
      Require(Child(nextLayout.types.at(nextLayout.objects.at(100).type),nextValue,"m_VertexData").raw==Bytes(1024*1024+37,0x5a),
        "new Mesh generation did not deserialize the replacement vertex field");
      Require(!nextCatalog->OpenTextures()&&nextCatalog->OpenMeshes()==1,"Mesh overwrite opened unrelated resources");
      EiemResourceReloadPlan::Save(path,original);
      std::cout<<"PASS live author overwrite: valid same-size replacement, immutable old Mesh stream, changed metadata refused, new generation reads replacement, unhit resources unopened\n";
    }
    if(count){
      EiemNativeEditTransaction::Member variants(current,0,layout);auto variantCarrier=N::StageCarrier(variants,current,0,author,targets);
      auto materialType=layout.objects.at(200).type;auto variant200=EncodeValue(layout.types.at(materialType),variants.Object(200));
      auto variant201=EncodeValue(layout.types.at(materialType),variants.Object(201));
      variants.Stage(variants.Layout(),{},{{210,materialType,std::move(variant200)},{211,materialType,std::move(variant201)}});
      RendererMaterialReferences references;MaterialPreloadIndex closures;
      const NativeReference sharedShader{"CAB-shared-shader", 700};
      for(const auto& part:variantCarrier.parts)for(auto sourceRenderer:{int64_t(13),int64_t(23)}){
        NativeReference selected{fixture.cab,sourceRenderer==13?210:211};
        references.emplace(RendererMaterialKey{sourceRenderer,part.part},selected);
        closures[selected].insert({selected, sharedShader, {fixture.cab, 200}});
      }
      auto assembled=N::StageConsumer(variants,author,targets,variantCarrier.parts,&references,&closures);
      auto variantView=S::BuildRanges(current,{variants.Commit().rewrite}).Bind(read);Bytes bytes(variantView->Size());
      Require(variantView->ReadAt(0,bytes.data(),bytes.size())==bytes.size(),"per-Renderer material variant view truncated");
      auto result=EndfieldInput::Decode(bytes);auto variantLayout=ParseSerialized(result.members[0].bytes);
      Require(assembled.result.parts.size()==count*2,"per-Renderer material mapping lost an authored Part");
      for(const auto& part:assembled.result.parts){const auto& type=variantLayout.types.at(variantLayout.objects.at(part.renderer).type);
        auto renderer=ObjectValue(result.members[0].bytes,variantLayout,part.renderer);const auto& materials=ConstArray(type,Child(type,renderer,"m_Materials"));
        const auto expected=part.sourceRenderer==13?210:211;
        Require(NullableReference(type,materials.children.front(),variantLayout,fixture.cab)==NativeReference{fixture.cab,expected},
          "per-Renderer material variant crossed source donor: source="+std::to_string(part.sourceRenderer)+" actual="+
          std::to_string(NullableReference(type,materials.children.front(),variantLayout,fixture.cab).second)+" expected="+std::to_string(expected));
      }
      std::multiset<NativeReference> preloadReferences;bool foundBundle=false;
      for(auto id:variantLayout.order){const auto& type=variantLayout.types.at(variantLayout.objects.at(id).type);if(type.classId!=142)continue;
        foundBundle=true;auto bundle=ObjectValue(result.members[0].bytes,variantLayout,id);
        for(const auto& reference:ConstArray(type,Child(type,bundle,"m_PreloadTable")).children)
          preloadReferences.insert(NullableReference(type,reference,variantLayout,fixture.cab));
      }
      Require(foundBundle&&preloadReferences.count({fixture.cab,210})&&preloadReferences.count({fixture.cab,211}),
        "per-Renderer Material variants are absent from native preload closure");
      Require(preloadReferences.count(sharedShader)==1&&preloadReferences.count({fixture.cab,200})==1&&
          preloadReferences.count({fixture.cab,100})==1,
        "shared or already-preloaded Renderer dependencies were appended again");
      for (const auto& part : assembled.result.parts) {
        for (auto id : {part.renderer, part.owner, part.transform, part.mesh})
          Require(preloadReferences.count({fixture.cab,id})==1,"multi-Mesh Renderer preload is missing or duplicated");
      }
    }
  }
  std::cout<<"PASS native catalog/assembly: lazy file metadata, 0/1/N shared Meshes, two Prefab roots, original per-renderer Materials, LOD/helper/preload expansion and concurrent asset deduplication\n";
}
// Warm filesystem caches still pay for creating one temporary file per part.
// Count backing files rather than relying on a wall-clock threshold.
void SmallMeshLeases() {
  namespace fs = std::filesystem;
  const auto root = fs::temp_directory_path() / ("eff-small-lease-" + std::to_string(GetCurrentProcessId()));
  Require(fs::create_directory(root), "small lease fixture directory exists");
  struct Cleanup {
    fs::path root, previous;
    ~Cleanup() {
      R::snapshotDirectory = std::move(previous);
      std::error_code error;
      fs::remove(root / "input", error);
      fs::remove(root / "cache", error);
      fs::remove(root, error);
    }
  } cleanup{root, R::snapshotDirectory};
  R::snapshotDirectory = root / "cache";
  fs::create_directory(R::snapshotDirectory);
  constexpr size_t chunk = 512 * 1024, count = 128;
  Bytes input(chunk + count + 1);
  for (size_t i=0; i<input.size(); ++i) input[i]=static_cast<unsigned char>(i * 17);
  { std::ofstream out(root / "input", std::ios::binary);
    out.write(reinterpret_cast<const char*>(input.data()), input.size());
    Require(bool(out), "cannot write small lease fixture"); }
  R::File source(root / "input", 0);
  auto files=[] {return std::distance(fs::directory_iterator(R::snapshotDirectory), fs::directory_iterator{});};
  auto first=source.LeaseSnapshot(0, chunk);
  Require(files()==0, "small mesh leases create synchronous temporary files");
  auto check=[&](const auto& lease, size_t start) {
    Bytes actual(chunk);
    lease->ReadAt(0,actual.data(),actual.size());
    Require(std::equal(actual.begin(),actual.end(),input.begin()+start),"mesh lease bytes differ");
    bool rejected=false;
    try { lease->ReadAt(lease->Size(),actual.data(),1); } catch(const std::exception&) { rejected=true; }
    Require(rejected,"mesh lease read past end accepted");
  };
  check(first,0);
  { auto large=source.LeaseSnapshot(0,chunk+1);
    Require(files()==1,"oversized mesh did not retain disk fallback");
    check(large,0); }
  std::vector<decltype(first)> leases;
  for(size_t i=1;i<count;++i) leases.push_back(source.LeaseSnapshot(i,chunk));
  Require(files()==0,"small mesh budget charged more than live payload");
  auto overflow=source.LeaseSnapshot(count,chunk);
  Require(files()==1,"mesh lease budget not enforced");
  check(overflow,count);
  first.reset();
  auto reused=source.LeaseSnapshot(count+1,chunk);
  Require(files()==1,"retired mesh did not return budget");
  check(reused,count+1);
  std::cout<<"PASS small mesh leases: bytes, bounds, size limit, aggregate cap, retirement\n";
}
void RetainedSourceLease() {
  SmallMeshLeases();
  auto folder=std::filesystem::temp_directory_path()/("eff-demand-source-lease-"+std::to_string(GetCurrentProcessId()));Require(!std::filesystem::exists(folder),"source lease fixture directory exists");std::filesystem::create_directory(folder);
  struct RestoreSnapshotDirectory {
    std::filesystem::path prior;
    ~RestoreSnapshotDirectory(){R::snapshotDirectory=std::move(prior);}
  } restore{R::snapshotDirectory};
  R::snapshotDirectory=folder/"runtime-storage"/"snapshots";
  auto path=folder/"source.bundle",retired=folder/"retired.bundle";Bytes data(4096);for(size_t i=0;i<data.size();++i)data[i]=static_cast<unsigned char>(i&255);
  auto input=Bundle(data,"lease");{std::ofstream out(path,std::ios::binary);out.write(reinterpret_cast<const char*>(input.data()),input.size());}
  constexpr size_t fileOffset=17, rangeOffset=23, rangeBytes=101;
  std::unique_ptr<R::File> snapshot;
  std::shared_ptr<R::File::SnapshotLease> shared,changed;
  {
    R::File file(path,fileOffset);
    Rejected([&]{file.SnapshotRange(file.Size()-1,2);});
    snapshot=file.SnapshotRange(rangeOffset,rangeBytes);
    Require(!file.SnapshotBytes()&&snapshot->Size()==rangeBytes&&snapshot->SnapshotBytes()==rangeBytes,
      "native author range copied bytes outside the leased range");
    Require(!std::filesystem::is_empty(R::snapshotDirectory),"runtime snapshot used the caller's TEMP directory");
    shared=file.LeaseSnapshot(rangeOffset,rangeBytes);
    R::File another(path,0);
    Require(another.LeaseSnapshot(fileOffset+rangeOffset,rangeBytes)==shared,
      "an active unchanged author range was copied again");
    auto fileTimes=[&](FILE_BASIC_INFO* restore=nullptr){
      struct Handle {HANDLE value;~Handle(){if(value!=INVALID_HANDLE_VALUE)CloseHandle(value);}};
      Handle handle{CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES|(restore?FILE_WRITE_ATTRIBUTES:0),
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr)};
      Require(handle.value!=INVALID_HANDLE_VALUE,"cannot open snapshot fixture attributes");
      if(restore)Require(SetFileInformationByHandle(handle.value,FileBasicInfo,restore,sizeof(*restore)),
        "cannot restore snapshot fixture timestamps");
      FILE_BASIC_INFO info{};
      Require(GetFileInformationByHandleEx(handle.value,FileBasicInfo,&info,sizeof(info)),
        "cannot read snapshot fixture timestamps");
      return info;
    };
    auto originalTimes=fileTimes();
    {
      std::fstream edit(path,std::ios::binary|std::ios::in|std::ios::out);
      edit.seekp(fileOffset+rangeOffset);
      edit.put(char(input[fileOffset+rangeOffset]^255));
      Require(bool(edit),"cannot modify snapshot reuse fixture");
    }
    fileTimes(&originalTimes);
    const auto revisedTimes=fileTimes();
    Require(originalTimes.ChangeTime.QuadPart==revisedTimes.ChangeTime.QuadPart&&
      originalTimes.LastWriteTime.QuadPart==revisedTimes.LastWriteTime.QuadPart,
      "snapshot fixture did not retain the same cache timestamps");
    R::File revised(path,0);
    changed=revised.LeaseSnapshot(fileOffset+rangeOffset,rangeBytes);
    Bytes previous(1),current(1);
    shared->ReadAt(0,previous.data(),1);
    changed->ReadAt(0,current.data(),1);
    Require(changed!=shared&&previous[0]==input[fileOffset+rangeOffset]&&current[0]==(previous[0]^255),
      "in-place overwrite reused an old snapshot or changed the bytes held by the old input");
    R::File unchangedRevision(path,0);
    Require(unchangedRevision.LeaseSnapshot(fileOffset+rangeOffset,rangeBytes)==changed,
      "the verified replacement snapshot was not reused");
    {
      std::fstream edit(path,std::ios::binary|std::ios::in|std::ios::out);
      edit.seekp(fileOffset+rangeOffset);
      edit.put(char(previous[0]));
    }
  }
  {
    auto preferred = R::snapshotDirectory;
    auto fallbackTemp = folder / "user-temp";
    auto fallback = fallbackTemp / "EFF-demand-snapshots";
    std::filesystem::create_directory(fallbackTemp);
    wchar_t previousTemp[32768]{};
    GetEnvironmentVariableW(L"TMP", previousTemp, _countof(previousTemp));
    struct RestoreTemp {
      const wchar_t* path;
      ~RestoreTemp() { SetEnvironmentVariableW(L"TMP", *path ? path : nullptr); }
    } restoreTemp{previousTemp};
    Require(SetEnvironmentVariableW(L"TMP", fallbackTemp.c_str()), "cannot set fallback TEMP fixture");
    R::snapshotDirectory = folder / "unavailable-storage";
    { std::ofstream blocker(R::snapshotDirectory); blocker << "not a directory"; }

    R::File file(path, fileOffset);
    auto copied = file.SnapshotRange(rangeOffset, rangeBytes);
    Bytes bytes(rangeBytes);
    Require(copied->SnapshotBytes() == rangeBytes, "fallback snapshot extent differs");
    copied->ReadAt(0, bytes.data(), bytes.size());
    Require(std::equal(bytes.begin(), bytes.end(), input.begin() + fileOffset + rangeOffset),
        "fallback snapshot copied the wrong source range");
    Require(!std::filesystem::is_empty(fallback), "snapshot did not use the Windows fallback directory");
    copied.reset();
    Require(std::filesystem::is_empty(fallback), "fallback snapshot persisted after final close");
    std::filesystem::remove(fallback);

    { std::ofstream blocker(fallback); blocker << "not a directory"; }
    std::string error;
    try { file.SnapshotRange(rangeOffset, rangeBytes); }
    catch (const std::exception& failure) { error = failure.what(); }
    Require(error.find(R::snapshotDirectory.u8string()) != std::string::npos &&
        error.find(fallback.u8string()) != std::string::npos,
        "snapshot storage failure did not report both attempted directories");
    std::filesystem::remove(fallback);
    std::filesystem::remove(fallbackTemp);
    std::filesystem::remove(R::snapshotDirectory);
    R::snapshotDirectory = std::move(preferred);
  }
  std::shared_ptr<const EiemInputSpanView::View> view;std::weak_ptr<R::File> weak;
  {auto file=std::make_shared<R::File>(path,0);weak=file;auto read=[file](size_t at,unsigned char* out,size_t n){file->ReadAt(at,out,n);};R::Reader reader(file->Size(),read);auto prepared=S::Build(reader,{});view=prepared.Bind(read);}
  Require(!weak.expired(),"native view lost its source lease after preparation");
  std::filesystem::rename(path,retired);{std::ofstream out(path,std::ios::binary);out<<"new generation";}std::filesystem::remove(retired);
  Bytes copied(rangeBytes);snapshot->ReadAt(0,copied.data(),copied.size());
  Require(std::equal(copied.begin(),copied.end(),input.begin()+fileOffset+rangeOffset),"native author snapshot lost the original subrange");
  std::atomic<bool> correct{true};std::vector<std::thread> threads;
  for(size_t ti=0;ti<4;++ti)threads.emplace_back([&,ti]{try{EiemInputSpanView::Cursor cursor(view);for(size_t k=0;k<40;++k){auto at=(ti*977+k*67)%(input.size()-64);cursor.Seek(int64_t(at),0);Bytes bytes(64);Require(cursor.Read(bytes.data(),bytes.size())==bytes.size(),"retained source short read");if(!std::equal(bytes.begin(),bytes.end(),input.begin()+at))correct=false;}}catch(...){correct=false;}});
  for(auto& thread:threads)thread.join();Require(correct,"concurrent streams reopened the changed path or lost source position isolation");
  view.reset();Require(weak.expired(),"native view source lease survived final cursor retirement");
  shared.reset();changed.reset();
  snapshot.reset();Require(std::filesystem::is_empty(R::snapshotDirectory),"runtime snapshot was not deleted on final close");
  std::filesystem::remove(R::snapshotDirectory);std::filesystem::remove(R::snapshotDirectory.parent_path());
  std::filesystem::remove(path);std::filesystem::remove(folder);
  std::cout<<"PASS source lifetime: preferred and fallback snapshot storage, rename/delete/replace, independent cursors, and final handle release\n";
}
void InspectObserved(const std::filesystem::path& path,uint64_t offset) {
  R::File file(path,offset);R::Reader reader(file.Size(),[&](size_t at,unsigned char* out,size_t n){file.ReadAt(at,out,n);});
  for(const auto& member:reader.directory.members){if(!(member.flags&4))continue;auto layout=reader.Layout(member);for(const auto& asset:reader.Assets(member,layout))std::cout<<"OBSERVED asset="<<asset.path<<" name="<<asset.asset<<" class="<<asset.classId<<" cab="<<asset.cab<<" pathId="<<asset.pathId<<'\n';}
  file.VerifyStable();std::cout<<"OBSERVED inputBytes="<<reader.header.bytes<<" readBytes="<<reader.stats.encodedBytes<<" decodedBlocks="<<reader.stats.inflatedBlocks<<'\n';
}
void InspectNativeAuthor(const std::filesystem::path& path,uint64_t offset,const std::filesystem::path& nativeRoot,
    const std::string& assetName,const std::filesystem::path& consumerPath,uint64_t consumerOffset) {
  namespace N=EiemDemandNativeAssembly;
  auto begin=std::chrono::steady_clock::now();auto catalog=std::make_shared<EiemDemandAuthorResources::Catalog>(nativeRoot);N::Author author(catalog);
  auto declarationMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();Require(!catalog->OpenMeshes(),"catalog eagerly opened native Mesh payloads");
  auto file=std::make_shared<R::File>(path,offset);auto read=[file](size_t at,unsigned char* out,size_t n){file->ReadAt(at,out,n);};R::Reader reader(file->Size(),read);
  AssetIndex targets;std::vector<BuiltMeshPart> parts;size_t matches=0;
  for(size_t mi=0;mi<reader.directory.members.size();++mi){const auto& member=reader.directory.members[mi];if(!(member.flags&4))continue;auto layout=reader.Layout(member);
    for(const auto& asset:reader.Assets(member,layout))if(asset.asset==assetName&&author.package.targetIndex.count({asset.path,asset.asset}))targets.emplace(Identity{asset.path,asset.asset},asset);
    if(targets.empty())continue;auto started=std::chrono::steady_clock::now();auto carrier=N::PrepareCarrier(reader,mi,layout,author,targets);
    auto prepared=S::BuildRanges(reader,{carrier.plan.rewrite});auto elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();
    Require(!carrier.parts.empty()&&prepared.streamedAuthorBytes,"native carrier did not stream author data");
    auto actual=EndfieldInput::Decode(Materialize(prepared.Bind(read)));auto after=ParseSerialized(actual.members[mi].bytes);
    std::map<int64_t,std::string> expectedNames;
    for(const auto& part:carrier.parts){auto mesh=catalog->GetMesh(part.part);const auto& type=after.types.at(after.objects.at(part.id).type);auto value=ObjectValue(actual.members[mi].bytes,after,part.id);
      const bool primary=part.id==part.sourceId;
      auto [name,first]=expectedNames.try_emplace(part.id);
      if(first)name->second=primary?part.target.asset:RuntimePartName(author.package,part.part,part.target);
      const auto& actualName=Child(type,value,"m_Name").raw;
      Require(Text(actualName.data(),actualName.size())==name->second,"native carrier changed Mesh identity");
      Require(type.nativeRecord==layout.types.at(layout.objects.at(part.sourceId).type).nativeRecord,"native carrier changed current game metadata");
      auto originalRanges=reader.Ranges(member,layout,part.sourceId);std::set<std::string> selected(mesh->declaration.fields.begin(),mesh->declaration.fields.end());
      if(primary)selected.erase("m_Name");else selected.insert("m_Name");
      for(const auto& field:originalRanges)if(!selected.count(field.first)){
        auto original=reader.Fields(member,layout,part.sourceId,{field.first});
        Bytes a,e;WriteValue(type,Child(type,value,field.first),a);WriteValue(type,original.at(field.first),e);
        Require(a==e,"native carrier changed an unselected current field");
      }
      std::cout<<"NATIVE-AUTHOR part="<<part.part<<" authorMetadataReadBytes="<<mesh->metadataReadBytes<<" authorObjectBytes="<<mesh->object.size<<" bones="<<mesh->declaration.bones.size()<<'\n';
    }
    std::cout<<"NATIVE-CARRIER parts="<<carrier.parts.size()<<" changedObjects="<<carrier.changedObjects<<" addedObjects="<<carrier.addedObjects<<" streamedAuthorBytes="<<prepared.streamedAuthorBytes<<" literalBytes="<<prepared.literalBytes<<" catalogMs="<<declarationMs<<" prepareMs="<<elapsed<<" payloadDecodedByEff=0 oracleExcluded=1\n";
    parts.insert(parts.end(),carrier.parts.begin(),carrier.parts.end());++matches;
  }
  Require(matches==1,"native author fixture did not resolve one actual target member");file->VerifyStable();
  if(consumerPath.empty())return;auto consumerFile=std::make_shared<R::File>(consumerPath,consumerOffset);
  auto consumerRead=[consumerFile](size_t at,unsigned char* out,size_t n){consumerFile->ReadAt(at,out,n);};R::Reader consumer(consumerFile->Size(),consumerRead);size_t rendererMatches=0;
  for(size_t mi=0;mi<consumer.directory.members.size();++mi){const auto& member=consumer.directory.members[mi];if(!(member.flags&4))continue;auto layout=consumer.Layout(member);auto started=std::chrono::steady_clock::now();
    auto built=N::PrepareConsumer(consumer,mi,layout,author,targets,parts);if(!built.result.matches)continue;auto prepared=S::BuildRanges(consumer,{built.plan.rewrite});
    auto elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();
    auto actual=EndfieldInput::Decode(Materialize(prepared.Bind(consumerRead)));auto after=ParseSerialized(actual.members[mi].bytes);
    for(const auto& bound:built.result.parts){const auto& type=after.types.at(after.objects.at(bound.renderer).type);auto value=ObjectValue(actual.members[mi].bytes,after,bound.renderer);
      Require(NullableReference(type,Child(type,value,"m_Mesh"),after,member.name)==NativeReference{bound.meshCab,bound.mesh},"native consumer shared Mesh reference differs");
      Require(ConstArray(type,Child(type,value,"m_Bones")).count==author.package.meshes.at(author.package.parts.at(bound.part).mesh).bones.size(),"native consumer bone palette incomplete");
    }
    rendererMatches+=built.result.matches;
    std::cout<<"NATIVE-CONSUMER matches="<<built.result.matches<<" parts="<<built.result.parts.size()<<" changedObjects="<<built.result.changedObjects<<" addedObjects="<<built.result.addedObjects<<" literalBytes="<<prepared.literalBytes<<" retainedEncodedBytes="<<prepared.reusedEncoded<<" prepareMs="<<elapsed<<" vertexBoundsComputed=0 authorPayloadDecoded=0 oracleExcluded=1\n";
  }
  consumerFile->VerifyStable();Require(rendererMatches,"native consumer did not match actual target references");
}
void InspectAuthorObserved(const std::filesystem::path& path,uint64_t offset,const std::filesystem::path& mod,const std::string& assetName,
    const std::filesystem::path& consumerPath={},uint64_t consumerOffset=0) {
  namespace P=EiemNativeSerializedSplice;
  auto begin=std::chrono::steady_clock::now();auto file=std::make_shared<R::File>(path,offset);
  auto read=[file](size_t at,unsigned char* out,size_t n){file->ReadAt(at,out,n);};R::Reader reader(file->Size(),read);
  auto targets=EiemMeshTargetDirectory::Read(mod);auto target=std::find_if(targets.begin(),targets.end(),[&](const auto& value){return value.source.asset==assetName;});
  Require(target!=targets.end()&&!target->skip&&target->parts==1,"observed author fixture requires exactly one declared Mesh part");
  size_t matches=0;
  for(size_t index=0;index<reader.directory.members.size();++index){const auto& member=reader.directory.members[index];if(!(member.flags&4))continue;
    auto layout=reader.Layout(member);auto assets=reader.Assets(member,layout);
    for(const auto& asset:assets){if(asset.cab!=member.name||asset.path!=target->source.path||asset.asset!=target->source.asset||asset.classId!=43)continue;
      const auto& object=layout.objects.at(asset.pathId);const auto& type=layout.types.at(object.type);
      auto original=reader.ReadAt(member.offset+object.offset,object.size,reader.limits.fieldBytes);auto value=DecodeValue(type,0,original);
      auto author=EiemDemandMeshPreparation::ReadAuthor(reader,index,layout,*target,asset);
      const auto& resource=*author->resource;const auto& mesh=author->mesh;auto modified=DecodeValue(type,0,*author->object);
      auto& sourcePalette=ArrayValue(type,Child(type,value,"m_BoneNameHashes"));auto& authorPalette=ArrayValue(type,Child(type,modified,"m_BoneNameHashes"));
      std::set<uint32_t> sourceHashes;for(size_t i=0;i<sourcePalette.raw.size();i+=4)sourceHashes.insert(uint32_t(Le(sourcePalette.raw,i,4)));
      size_t absent=0;for(size_t i=0;i<authorPalette.raw.size();i+=4)absent+=!sourceHashes.count(uint32_t(Le(authorPalette.raw,i,4)));
      auto encoded=author->object;auto plan=EiemDemandMeshPreparation::MeshPlan(reader,index,layout,*author);auto prepared=S::BuildRanges(reader,{plan.rewrite});
      file->VerifyStable();auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
      auto view=prepared.Bind(read);auto rewritten=EndfieldInput::Decode(Materialize(view));auto checked=ParseSerialized(rewritten.members[index].bytes);
      auto actual=ObjectValue(rewritten.members[index].bytes,checked,asset.pathId);
      Require(EncodeValue(type,actual)==*encoded&&checked.types.at(object.type).nativeRecord==type.nativeRecord,"observed author native payload/metadata differs");
      std::cout<<"AUTHOR-OBSERVED asset="<<asset.asset<<" pathId="<<asset.pathId<<" vertices="<<mesh.vertices<<" sourceBones="<<sourcePalette.count<<" authorBones="<<authorPalette.count<<" authorBonesAbsentFromOriginalPalette="<<absent
          <<" inputReadBytes="<<reader.stats.encodedBytes<<" authorResourceBytes="<<resource.bytes.size()<<" viewLiteralBytes="<<prepared.literalBytes<<" retainedEncodedBytes="<<prepared.reusedEncoded<<" prepareMs="<<ms<<" oracleExcluded=1 nativeSubmit=0 rendererBoneRebindingStillRequired=1\n";++matches;
      if(!consumerPath.empty()){
        auto consumerFile=std::make_shared<R::File>(consumerPath,consumerOffset);auto consumerRead=[consumerFile](size_t at,unsigned char* out,size_t n){consumerFile->ReadAt(at,out,n);};R::Reader consumer(consumerFile->Size(),consumerRead);
        size_t rendererCount=0;
        for(size_t mi=0;mi<consumer.directory.members.size();++mi){const auto& cm=consumer.directory.members[mi];if(!(cm.flags&4))continue;
          auto cl=consumer.Layout(cm);auto consumerBegin=std::chrono::steady_clock::now();
          auto preparedConsumer=EiemDemandMeshPreparation::PrepareConsumer(consumer,mi,cl,*author);if(!preparedConsumer.matches)continue;
          auto consumerPrepared=S::BuildRanges(consumer,{preparedConsumer.plan.rewrite});
          auto consumerMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-consumerBegin).count();
          auto actualInput=EndfieldInput::Decode(Materialize(consumerPrepared.Bind(consumerRead)));auto after=ParseSerialized(actualInput.members[mi].bytes);
          auto bytes=consumer.ReadAt(cm.offset,cm.size,consumer.limits.readBytes);auto refs=MeshConsumers(bytes,cl,cm.name,{{asset.cab,asset.pathId}});
          Require(refs.size()==preparedConsumer.matches&&after.order==cl.order,"observed consumer lost exact matches or changed object identities");
          for(const auto& reference:refs){const auto& rt=cl.types.at(cl.objects.at(reference.renderer).type);auto original=ObjectValue(bytes,cl,reference.renderer);auto changed=ObjectValue(actualInput.members[mi].bytes,after,reference.renderer);
            Require(ConstArray(rt,Child(rt,changed,"m_Bones")).count==mesh.bones.size(),"observed renderer bone count differs");
            Require(NullableReference(rt,Child(rt,changed,"m_Mesh"),after,cm.name)==NativeReference{asset.cab,asset.pathId},"observed renderer lost shared native Mesh identity");
            const auto& oldMaterials=ConstArray(rt,Child(rt,original,"m_Materials"));const auto& newMaterials=ConstArray(rt,Child(rt,changed,"m_Materials"));
            Require(newMaterials.count==1&&!oldMaterials.children.empty()&&NullableReference(rt,newMaterials.children[0],after,cm.name)==NullableReference(rt,oldMaterials.children[0],cl,cm.name),"acceptance changed selected original material reference");
          }
          for(size_t ti=0;ti<cl.types.size();++ti)Require(cl.types[ti].nativeRecord==after.types[ti].nativeRecord,"consumer lost native type metadata");
          std::cout<<"CONSUMER-OBSERVED cab="<<cm.name<<" rendererMatches="<<preparedConsumer.matches<<" authorBones="<<mesh.bones.size()<<" changedObjects="<<preparedConsumer.changedObjects<<" ownedLiteralBytes="<<consumerPrepared.literalBytes<<" retainedEncodedBytes="<<consumerPrepared.reusedEncoded<<" prepareMs="<<consumerMs<<" nativeSubmit=0 sharedMeshIdentityPreserved=1\n";rendererCount+=preparedConsumer.matches;
        }
        consumerFile->VerifyStable();Require(rendererCount,"observed consumer did not reference author Mesh");
      }
    }
  }
  Require(matches==1,"observed input did not contain exactly one requested Mesh identity");
}
void RealInputs(const std::filesystem::path& game,const std::filesystem::path& mod) {
  auto selection=EiemStaticSources::LoadMod(mod,game);size_t count=0;
  std::vector<std::string> chosen;
  auto choose=[&](const std::string& key){if(std::find(chosen.begin(),chosen.end(),key)==chosen.end())chosen.push_back(key);};
  for(const auto& asset:selection.assets)if(asset.first.find("chen/models/s_actor_chen_body_01_lod0.asset")!=std::string::npos)choose(asset.second);
  for(const auto& key:selection.candidates){choose(key);if(chosen.size()>=3)break;}
  if(chosen.size()<3)for(const auto& row:selection.inputs){choose(row.first);if(chosen.size()>=3)break;}
  // Only fixture selection uses the old source table. The reader takes the
  // observed file range and never reads this table or discovers consumers.
  for(const auto& key:chosen) {
    const auto& source=selection.inputs.at(key);auto begin=std::chrono::steady_clock::now();R::File file(source.physical,source.offset);
    R::Limits limits;limits.readBytes=128*1024*1024;
    R::Reader reader(file.Size(),[&](size_t at,unsigned char* out,size_t n){file.ReadAt(at,out,n);},limits);
    auto opened=std::chrono::steady_clock::now();auto directoryBytes=reader.stats.encodedBytes;
    size_t layouts=0,refs=0,assets=0;std::vector<std::pair<size_t,SerializedLayout>> parsed;
    for(size_t i=0;i<reader.directory.members.size();++i){const auto& m=reader.directory.members[i];if(!(m.flags&4))continue;
      auto layout=reader.Layout(m);auto names=reader.Assets(m,layout);auto hashes=reader.HashAssets(m,layout);assets+=names.size();++layouts;
      for(size_t a=0;a<std::min(names.size(),size_t(2));++a)std::cout<<"ASSET path="<<names[a].path<<" name="<<names[a].asset<<" id="<<names[a].pathId<<" class="<<names[a].classId<<'\n';
      if(!hashes.empty())std::cout<<"HASH entries="<<hashes.size()<<" first="<<hashes.begin()->first<<" id="<<hashes.begin()->second.pathId<<'\n';
      for(auto id:layout.order){const auto& t=layout.types.at(layout.objects.at(id).type);if(t.classId!=137&&t.classId!=33)continue;
        auto fields=reader.Fields(m,layout,id,{"m_Mesh","m_GameObject"});Require(fields.size()==2,"real Mesh reference projection incomplete");++refs;}
      parsed.emplace_back(i,std::move(layout));
    }
    file.VerifyStable();auto inspected=std::chrono::steady_clock::now();auto stats=reader.stats;
    // Read the full reference AFTER measuring partial access. This is a
    // differential oracle, never part of runtime preparation.
    auto encoded=EndfieldInput::Snapshot(source.physical,source.offset);auto full=EndfieldInput::Decode(encoded);
    for(const auto& p:parsed){const auto& m=reader.directory.members[p.first];auto complete=ParseSerialized(full.members[p.first].bytes);const auto& partial=p.second;
      Require(partial.order==complete.order&&partial.externals==complete.externals&&partial.types.size()==complete.types.size()&&partial.dataOffset==complete.dataOffset,"real metadata prefix differs from full decoder");
      for(size_t t=0;t<partial.types.size();++t)Require(partial.types[t].nativeRecord==complete.types[t].nativeRecord,"metadata native record was lost");
      auto hashes=reader.HashAssets(m,partial);size_t expectedHashes=0;
      for(auto id:complete.order){const auto& t=complete.types.at(complete.objects.at(id).type);if(t.classId!=142)continue;
        if(!std::any_of(t.nodes[0].children.begin(),t.nodes[0].children.end(),[&](size_t n){return t.nodes[n].name=="m_HashContainer";}))continue;
        auto container=ObjectFields(full.members[p.first].bytes,complete,id,{"m_HashContainer"});
        for(const auto& row:ArrayValue(t,Child(t,container,"m_HashContainer")).children){auto assetKey=Integer(Child(t,row,"first"));const auto& ptr=Child(t,Child(t,row,"second"),"asset");auto external=Integer(Child(t,ptr,"m_FileID"));
          auto found=hashes.find(assetKey);Require(found!=hashes.end()&&found->second.pathId==int64_t(Integer(Child(t,ptr,"m_PathID")))&&found->second.cab==(external?complete.externals.at(size_t(external)-1):m.name),"partial native asset-key mapping differs from full parser");++expectedHashes;}
      }
      Require(hashes.size()==expectedHashes,"partial hash container count differs");
      for(auto id:partial.order){const auto& o=partial.objects.at(id);const auto& q=complete.objects.at(id);Require(o.offset==q.offset&&o.size==q.size&&o.type==q.type,"partial object table differs");
        const auto& t=partial.types[o.type];if(t.classId!=137&&t.classId!=33)continue;
        auto fields=reader.Fields(m,partial,id,{"m_Mesh","m_GameObject"});auto expected=ObjectFields(full.members[p.first].bytes,complete,id,{"m_Mesh","m_GameObject"});
        for(const auto& f:fields)Require(EncodeValue(t,f.second)==EncodeValue(t,Child(t,expected,f.first)),"partial Renderer reference differs from full parser");
      }
    }
    auto ms=[](auto a,auto b){return std::chrono::duration<double,std::milli>(b-a).count();};
    std::cout<<"REAL "<<key<<" inputBytes="<<reader.header.bytes<<" directoryReadBytes="<<directoryBytes<<" partialReadBytes="<<stats.encodedBytes<<" inflatedBlocks="<<stats.inflatedBlocks<<" totalBlocks="<<reader.directory.blocks.size()<<" inflatedBytes="<<stats.inflatedBytes<<" layouts="<<layouts<<" assets="<<assets<<" renderers="<<refs<<" openMs="<<ms(begin,opened)<<" inspectMs="<<ms(opened,inspected)<<" oracleExcluded=1\n";
    if(++count==3)break;
  }
  Require(count,"no real input fixtures inspected");
}
int main(int argc,char** argv) {try{if(argc==8&&std::string(argv[1])=="--native-author-observed"){InspectNativeAuthor(std::filesystem::u8path(argv[2]),std::stoull(argv[3]),std::filesystem::u8path(argv[6]),argv[7],std::filesystem::u8path(argv[4]),std::stoull(argv[5]));return 0;}if(argc==4&&std::string(argv[1])=="--inspect"){InspectObserved(std::filesystem::u8path(argv[2]),std::stoull(argv[3]));return 0;}if(argc==6&&std::string(argv[1])=="--author-observed"){InspectAuthorObserved(std::filesystem::u8path(argv[2]),std::stoull(argv[3]),std::filesystem::u8path(argv[4]),argv[5]);return 0;}if(argc==8&&std::string(argv[1])=="--author-consumer-observed"){InspectAuthorObserved(std::filesystem::u8path(argv[2]),std::stoull(argv[3]),std::filesystem::u8path(argv[6]),argv[7],std::filesystem::u8path(argv[4]),std::stoull(argv[5]));return 0;}ExactContainerPreloads();SharedTargetInspection();MeshSourceReachability();TextureOnlyBundleMeshDiscovery();EmbeddedMaterialClosure();SparseInput();CompressedRanges();CutsceneHierarchyReadOrder();CompressedDecodedView();SpliceCompressed();SpliceMetadata();SpliceSparse();SpliceDifferential();SerializedPlanDifferential();SerializedPlanSparse();ProjectedRendererAssembly();StreamedAuthorGraft();PreloadIntervals();NativeCatalogAssembly();RetainedSourceLease();if(argc==3)RealInputs(std::filesystem::u8path(argv[1]),std::filesystem::u8path(argv[2]));else Require(argc==1,"usage: native_random_access_smoke [game mod]");std::cout<<"PASS native random access; no author payloads or native game objects created\n";return 0;}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}


#define EIEM_AUTHOR_BUILDER_FIXTURE_ONLY
#include "author_builder_origins_smoke.cpp"
#include "../../src/legacy/eiem_addressed_resource_update.h"
#include "../../src/eiem_author_texture_bundle.h"
#include "../../src/eiem_demand_author_resources.h"
#include "../../src/eiem_demand_texture_build.h"
#include "../../src/eiem_native_generation_identity.h"
#include <fstream>

namespace AddressedTest {
using namespace EiemAddressedResources;
std::shared_ptr<Resource> ResourceOf(unsigned kind,const std::array<unsigned char,16>& type,const std::map<std::string,Bytes>& blocks){
 Bytes bytes(80);memcpy(bytes.data(),"EFFRES",6);WriteInteger(bytes,12,kind,4);WriteInteger(bytes,16,blocks.size(),4);std::copy(type.begin(),type.end(),bytes.begin()+24);
 size_t directory=0;for(const auto& block:blocks)directory+=50+block.first.size();WriteInteger(bytes,20,directory,4);bytes.resize(80+directory);size_t row=80;
 for(const auto& block:blocks){WriteInteger(bytes,row,block.first.size(),2);row+=2;std::copy(block.first.begin(),block.first.end(),bytes.begin()+row);row+=block.first.size();bytes.resize(AlignSize(bytes.size(),16));WriteInteger(bytes,row,bytes.size(),8);WriteInteger(bytes,row+8,block.second.size(),8);auto digest=Sha(block.second.data(),block.second.size());std::copy(digest.begin(),digest.end(),bytes.begin()+row+16);row+=48;bytes.insert(bytes.end(),block.second.begin(),block.second.end());}
 WriteInteger(bytes,40,bytes.size(),8);auto digest=Sha(bytes.data()+80,bytes.size()-80);std::copy(digest.begin(),digest.end(),bytes.begin()+48);return std::make_shared<Resource>(EiemDirectory::Decode(std::move(bytes),kind));
}
std::shared_ptr<Resource> Repack(const Resource& resource,const std::function<void(std::map<std::string,Bytes>&)>& edit){
 std::map<std::string,Bytes> blocks;for(const auto& row:resource.blocks)blocks[row.first]=Bytes(resource.bytes.begin()+row.second.offset,resource.bytes.begin()+row.second.offset+row.second.size);edit(blocks);return ResourceOf(resource.kind,resource.type,blocks);
}
FieldSpec Matrix(){FieldSpec result{"Matrix4x4f","data",{}};for(int row=0;row<4;++row)for(int col=0;col<4;++col)result.children.push_back({"float","e"+std::to_string(row)+std::to_string(col),{}});return result;}
Type MeshType(){return Schema(43,{{"string","m_Name",{}},
 {"VertexData","m_VertexData",{{"UInt32","m_VertexCount",{}},Arr("m_Channels",{"Channel","data",{{"UInt8","stream",{}},{"UInt8","offset",{}},{"UInt8","format",{}},{"UInt8","dimension",{}}}}),{"TypelessData","m_DataSize",{}}}},
 {"Shapes","m_Shapes",{Arr("vertices",{"ShapeVertex","data",{Vec("vertex"),{"UInt32","index",{}}}}),Arr("shapes",{"ShapeFrame","data",{{"UInt32","firstVertex",{}},{"UInt32","vertexCount",{}}}}),Arr("fullWeights",{"float","data",{}}),Arr("channels",{"ShapeChannel","data",{{"string","name",{}},{"UInt32","frameIndex",{}},{"UInt32","frameCount",{}}}})}},
 Arr("m_BindPose",Matrix()),Arr("m_BoneNameHashes",{"UInt32","data",{}}),{"UInt32","m_BonesPerVertex",{}},Arr("m_BonesAABB",{"AABB","data",{Vec("m_Center"),Vec("m_Extent")}}),
 Arr("m_SubMeshes",{"SubMesh","data",{{"UInt32","indexCount",{}},{"UInt32","vertexCount",{}},{"UInt32","firstByte",{}},{"UInt32","firstVertex",{}},{"UInt32","baseVertex",{}},{"UInt32","topology",{}}}}),
 {"int","m_IndexFormat",{}},Arr("m_IndexBuffer",{"UInt8","data",{}}),{"bool","m_IsReadable",{}},{"int","m_MeshCompression",{}},{"StreamingInfo","m_StreamData",{{"UInt64","offset",{}},{"UInt32","size",{}},{"string","path",{}}}}});}
Value MeshValue(const Type& type){
 auto mesh=EmptyValue(type,0);SetString(type,Child(type,mesh,"m_Name"),"Static");auto& vertex=Child(type,mesh,"m_VertexData");SetInteger(type,Child(type,vertex,"m_VertexCount"),3);
 auto& channels=ArrayValue(type,Child(type,vertex,"m_Channels"));for(size_t i=0;i<14;++i){auto channel=ArrayElement(type,channels);if(i==0)SetInteger(type,Child(type,channel,"dimension"),3);if(i==1){SetInteger(type,Child(type,channel,"offset"),12);SetInteger(type,Child(type,channel,"dimension"),0x31);}channels.children.push_back(std::move(channel));}channels.count=14;
 auto& data=Child(type,vertex,"m_DataSize").raw;data.resize(48);for(size_t i=0;i<3;++i){float position[3]={float(i==1),float(i==2),float(i)*0.25f};memcpy(data.data()+i*16,position,12);WriteInteger(data,i*16+12,0x40000000,4);}
 auto& shapes=Child(type,mesh,"m_Shapes");auto& frames=ArrayValue(type,Child(type,shapes,"shapes"));frames.children.push_back(ArrayElement(type,frames));frames.count=1;
 auto& weights=ArrayValue(type,Child(type,shapes,"fullWeights"));float weight=100;weights.raw.resize(4);memcpy(weights.raw.data(),&weight,4);weights.count=1;
 auto& shapeChannels=ArrayValue(type,Child(type,shapes,"channels"));auto channel=ArrayElement(type,shapeChannels);SetString(type,Child(type,channel,"name"),"Shape");SetInteger(type,Child(type,channel,"frameCount"),1);shapeChannels.children.push_back(std::move(channel));shapeChannels.count=1;
 auto& bindposes=ArrayValue(type,Child(type,mesh,"m_BindPose"));auto matrix=ArrayElement(type,bindposes);for(int i=0;i<4;++i)SetFloat(type,Child(type,matrix,"e"+std::to_string(i)+std::to_string(i)),1);bindposes.children.push_back(std::move(matrix));bindposes.count=1;
 auto& hashes=ArrayValue(type,Child(type,mesh,"m_BoneNameHashes"));hashes.count=1;N(hashes.raw,123,4);
 auto& submeshes=ArrayValue(type,Child(type,mesh,"m_SubMeshes"));auto submesh=ArrayElement(type,submeshes);SetInteger(type,Child(type,submesh,"indexCount"),3);SetInteger(type,Child(type,submesh,"vertexCount"),3);submeshes.children.push_back(std::move(submesh));submeshes.count=1;
 auto& indices=ArrayValue(type,Child(type,mesh,"m_IndexBuffer"));indices.raw={0,0,1,0,2,0};indices.count=6;return mesh;
}
Type MaterialType(){return Schema(21,{{"string","m_Name",{}},{"float","m_Custom",{}},{"SavedProperties","m_SavedProperties",{Arr("m_TexEnvs",{"TexEnvPair","data",{{"string","first",{}},{"TexEnv","second",{Ref("m_Texture")}}}})}}});}
Type TextureType(){return Schema(28,{{"string","m_Name",{}},Arr("m_PlatformBlob",{"UInt8","data",{}}),{"TypelessData","image data",{}},{"int","m_ImageCount",{}},{"int","m_TextureDimension",{}},
 {"StreamingInfo","m_StreamData",{{"UInt64","offset",{}},{"UInt32","size",{}},{"string","path",{}}}},
 {"int","m_Width",{}},{"int","m_Height",{}},{"int","m_CompleteImageSize",{}},{"int","m_MipsStripped",{}},{"int","m_TextureFormat",{}},{"int","m_MipCount",{}},{"bool","m_IsPreProcessed",{}},{"bool","m_IsReadable",{}},{"bool","m_StreamingMipmaps",{}},{"int","m_StreamingMipmapsPriority",{}},{"int","m_ColorSpace",{}},
 {"TextureSettings","m_TextureSettings",{{"int","m_FilterMode",{}},{"int","m_Aniso",{}},{"float","m_MipBias",{}},{"int","m_WrapU",{}},{"int","m_WrapV",{}},{"int","m_WrapW",{}}}}});}
struct Setup {
 Fixture fixture;Package package;AssetIndex assets;Bytes pristine;std::vector<BuiltMeshPart> parts;MeshSchemaIndex schemas;
 const Identity meshTarget{"assets/static.mesh","Static"},materialTarget{"assets/material.mat","Mat"},textureTarget{"assets/texture.tex","Texture"};
 Setup(){
  fixture.types[5]=MeshType();fixture.objects.at(100)={5,MeshValue(fixture.types[5])};fixture.types[6]=MaterialType();fixture.objects.at(200)={6,EmptyValue(fixture.types[6],0)};
  SetString(fixture.T(200),Child(fixture.T(200),fixture.V(200),"m_Name"),"Mat");SetFloat(fixture.T(200),Child(fixture.T(200),fixture.V(200),"m_Custom"),0.125);
  auto& envs=ArrayValue(fixture.T(200),Child(fixture.T(200),Child(fixture.T(200),fixture.V(200),"m_SavedProperties"),"m_TexEnvs"));auto env=ArrayElement(fixture.T(200),envs);SetString(fixture.T(200),Child(fixture.T(200),env,"first"),"_MainTex");SetReference(fixture.T(200),Child(fixture.T(200),Child(fixture.T(200),env,"second"),"m_Texture"),{fixture.cab,400},fixture.refs,fixture.cab);envs.children.push_back(std::move(env));envs.count=1;
  fixture.types.push_back(TextureType());fixture.Add(400,fixture.types.size()-1);auto& texture=fixture.V(400);const auto& tt=fixture.T(400);SetString(tt,Child(tt,texture,"m_Name"),"Texture");SetInteger(tt,Child(tt,texture,"m_ImageCount"),1);SetInteger(tt,Child(tt,texture,"m_TextureDimension"),2);SetString(tt,Child(tt,Child(tt,texture,"m_StreamData"),"path"),fixture.cab+".resS");SetInteger(tt,Child(tt,Child(tt,texture,"m_StreamData"),"size"),4);
  auto appendTextureAsset=[&](const char* field){auto& entries=ArrayValue(fixture.T(300),Child(fixture.T(300),fixture.V(300),field));auto entry=ArrayElement(fixture.T(300),entries);
   if(!strcmp(field,"m_Container"))SetString(fixture.T(300),Child(fixture.T(300),entry,"first"),textureTarget.path);
   else SetInteger(fixture.T(300),Child(fixture.T(300),entry,"first"),400);
   auto& info=Child(fixture.T(300),entry,"second");SetReference(fixture.T(300),Child(fixture.T(300),info,"asset"),{fixture.cab,400},fixture.refs,fixture.cab);
   entries.children.push_back(std::move(entry));entries.count=entries.children.size();};
  appendTextureAsset("m_Container");appendTextureAsset("m_HashContainer");
  fixture.types[3]=Schema(137,{Ref("m_GameObject"),Ref("m_Mesh"),{"bool","m_Enabled",{}},Arr("m_Materials",Ref("data")),Arr("m_Bones",Ref("data")),Ref("m_RootBone"),Ref("m_SkinningRoot"),Arr("m_BlendShapeWeights",{"float","data",{}}),{"bool","m_DirtyAABB",{}},{"AABB","m_AABB",{Vec("m_Center"),Vec("m_Extent")}}});
  for(int64_t id:{13,23}){auto bone=id+28;fixture.Add(bone-1,0);SetString(fixture.T(bone-1),Child(fixture.T(bone-1),fixture.V(bone-1),"m_Name"),"spine");fixture.Add(bone,1);fixture.Pointer(bone,"m_GameObject",bone-1);fixture.Pointer(bone,"m_Father",id-2);fixture.List(id-2,"m_Children",{bone});SetVector(fixture.T(bone),Child(fixture.T(bone),fixture.V(bone),"m_LocalScale"),{1,1,1});SetFloat(fixture.T(bone),Child(fixture.T(bone),Child(fixture.T(bone),fixture.V(bone),"m_LocalRotation"),"w"),1);fixture.List(bone-1,"m_Component",{bone},"component");fixture.objects.at(id)={3,EmptyValue(fixture.types[3],0)};fixture.Pointer(id,"m_GameObject",id-3);fixture.Pointer(id,"m_Mesh",100);fixture.Pointer(id,"m_RootBone",bone);fixture.List(id,"m_Bones",{bone});fixture.List(id,"m_Materials",{200});}
  pristine=fixture.BytesOf();package.id="addressed-resources";package.targetIndex[meshTarget]="R";package.rules["R"].parts={"P"};package.parts["P"].mesh="M";package.parts["P"].material="A";
  auto& mesh=package.meshes["M"];mesh.resource="resources/mesh.bin";mesh.vertices=3;mesh.indices=3;mesh.bones={"spine"};mesh.shapes={"Shape"};std::map<std::string,Bytes> meshBlocks;
  for(const auto& field:fixture.V(100).children)if(fixture.T(100).nodes[field.node].name!="m_Name")meshBlocks[fixture.T(100).nodes[field.node].name]=EncodeValue(fixture.T(100),field);package.resources[mesh.resource]=ResourceOf(1,fixture.T(100).hash,meshBlocks);
  auto& material=package.materials["A"];material.resource="resources/material.bin";material.source=materialTarget;material.textures["_MainTex"]="T";package.resources[material.resource]=ResourceOf(2,fixture.T(200).hash,{{"m_Custom",EncodeValue(fixture.T(200),Child(fixture.T(200),fixture.V(200),"m_Custom"))},{"m_SavedProperties",EncodeValue(fixture.T(200),Child(fixture.T(200),fixture.V(200),"m_SavedProperties"))}});
  auto& tex=package.textures["T"];tex.resource="resources/texture.bin";tex.source=textureTarget;tex.width=tex.height=tex.mips=1;package.resources[tex.resource]=ResourceOf(4,tt.hash,{{"pixels",{100,120,140,255}}});
  auto rawPhysics=PhysicsResource(meshTarget);auto block=rawPhysics->blocks.at("@physics");package.resources["resources/physics.bin"]=ResourceOf(5,{},{{"@physics",Bytes(rawPhysics->bytes.begin()+block.offset,rawPhysics->bytes.begin()+block.offset+block.size)}});
  package.resources["resources/effect.bin"]=ResourceOf(10,{},{{"@effect",Bytes(64,0x5a)}});
  package.resources["resources/unused.bin"]=ResourceOf(37,{},{{"payload",EncodeValue(fixture.T(200),Child(fixture.T(200),fixture.V(200),"m_Custom"))}});
  for(auto row:std::vector<std::tuple<Identity,int64_t,int>>{{meshTarget,100,43},{materialTarget,200,21},{textureTarget,400,28}}){auto& asset=assets[std::get<0>(row)];asset.cab=fixture.cab;asset.pathId=std::get<1>(row);asset.classId=std::get<2>(row);asset.type=fixture.T(asset.pathId).hash;}
  parts={{meshTarget,"R","P",fixture.cab,100,100,3,3,{}}};schemas.emplace(fixture.T(100).hash,fixture.T(100));
 }
 EndfieldInput::Bundle Full(const Package& author)const{
  auto layout=ParseSerialized(pristine);EndfieldInput::Bundle bundle;bundle.members={{fixture.cab,4,pristine},{fixture.cab+".resS",0,Bytes{1,2,3,4}}};
  std::map<int64_t,Bytes> replacements;std::map<int64_t,AuthorByteSpans> origins;std::vector<AddedObject> added;
  auto mesh=ApplyMesh(layout.types.at(layout.objects.at(100).type),ObjectValue(pristine,layout,100),*author.resources.at(author.meshes.at("M").resource),author.meshes.at("M"),"GeneratedMesh",true);replacements[100]=EncodeValue(layout.types.at(layout.objects.at(100).type),mesh,&origins[100]);
  auto materialId=AllocateMaterialId(fixture.cab,author,"A");auto& mt=layout.types.at(layout.objects.at(200).type);size_t bindings=0;auto material=ApplyMaterial(mt,ObjectValue(pristine,layout,200),*author.resources.at(author.materials.at("A").resource),author.materials.at("A"),author,assets,layout,fixture.cab,bindings);added.push_back({materialId,layout.objects.at(200).type,EncodeValue(mt,material,&origins[materialId])});
  const auto& texture=author.textures.at("T");auto textureId=AllocateTextureId(fixture.cab,author,"T",texture);const auto& tt=layout.types.at(layout.objects.at(400).type);TextureWrite record;auto value=ApplyTexture(tt,ObjectValue(pristine,layout,400),texture,*author.resources.at(texture.resource),fixture.cab,bundle.members,{{fixture.cab+".resS",4}},record);added.push_back({textureId,layout.objects.at(400).type,EncodeValue(tt,value,&origins[textureId])});
  bundle.members.front().bytes=BuildSerialized(pristine,layout,replacements,added,{},{},{},nullptr,&origins,&bundle.members.front().origins);
  EiemPhysicsInput::Build(bundle,author,assets);BuildRendererInput(bundle,author,assets,parts,schemas);
  size_t marked=0;EiemResourceReloadPlan::Mark(bundle,{{{fixture.cab,100},RuntimePartName(author,"P",meshTarget)}},marked);Require(marked==1,"addressed fixture marker not applied");return bundle;
 }
 Artifact Compiled(const EndfieldInput::Bundle& edited)const{
  Artifact artifact;artifact.manifest.package=package;artifact.members[fixture.cab].before=ParseSerialized(pristine);artifact.manifest.plan.frameRecipes=EiemResourceRecipe::DescribeFrames(package,schemas);
  for(const auto& frame:artifact.manifest.plan.frameRecipes)artifact.preparedFrames[frame.resource]=EiemResourceRecipe::ExpandFrame(frame,package.resources.at(frame.resource)->bytes);
  std::vector<Bindings> bindings(1);Capture(bindings.front(),edited);Finalize(artifact,bindings);return artifact;
 }
};
std::vector<EiemResourceRecipe::Member> Recipes(const Setup& setup,const EndfieldInput::Bundle& edited){
 Bytes stream{1,2,3,4};EiemResourceRecipe::Dictionary originals({{EiemResourceRecipe::Original,setup.fixture.cab,&setup.pristine},{EiemResourceRecipe::Original,setup.fixture.cab+".resS",&stream}}),authors({});std::vector<EiemResourceRecipe::Member> result;
 for(const auto& member:edited.members)result.push_back(EiemResourceRecipe::Describe(member,originals,authors,{},true));return result;
}
void EqualReplay(const Setup& setup,const Artifact& artifact,const std::vector<EiemResourceRecipe::Member>& recipes,const EndfieldInput::Bundle& full){
 Bytes stream{1,2,3,4};std::map<std::string,const Bytes*> originals{{setup.fixture.cab,&setup.pristine},{setup.fixture.cab+".resS",&stream}};
 Require(recipes.size()==full.members.size(),"replay member count differs");for(size_t i=0;i<recipes.size();++i)Require(EiemResourceRecipe::Apply(recipes[i],originals,artifact.manifest.package,artifact.preparedFrames,false)==full.members[i].bytes,"addressed replay differs from complete Mesh/Material/Texture/Physics/Renderer compilation");
}
void ChangePhysics(Package& package){auto name=std::string("resources/physics.bin");auto document=EiemPhysicsInput::Decode(*package.resources.at(name),name);const auto& donor=document.templates.begin()->second;auto type=donor.layout.types.at(donor.layout.objects.at(900).type);auto value=ObjectValue(donor.bytes,donor.layout,900,&donor.origins);auto span=Child(type,value,"damping").rawOrigins.front();auto original=package.resources.at(name);package.resources[name]=Repack(*original,[&](auto& blocks){float changed=0.75f;auto offset=span.offset-original->blocks.at("@physics").offset;memcpy(blocks.at("@physics").data()+offset,&changed,4);});}
void MixedReplay(){
 Setup setup;auto edited=setup.Full(setup.package);auto artifact=setup.Compiled(edited);auto recipes=Recipes(setup,edited);EqualReplay(setup,artifact,recipes,edited);
 auto bindings=Decode(artifact.resourceBindingBytes,setup.package);Require(!bindings.ranges.count("resources/unused.bin")&&!bindings.ranges.count("resources/effect.bin"),"unreferenced identical bytes acquired a guessed author dependency");
 auto next=setup.package;
 next.resources["resources/material.bin"]=Repack(*next.resources.at("resources/material.bin"),[](auto& blocks){float value=0.5f;memcpy(blocks.at("m_Custom").data(),&value,4);});
 next.resources["resources/texture.bin"]=Repack(*next.resources.at("resources/texture.bin"),[](auto& blocks){blocks.at("pixels")={200,30,80,255};});
 next.resources["resources/mesh.bin"]=Repack(*next.resources.at("resources/mesh.bin"),[&](auto& blocks){auto type=setup.fixture.T(100);auto field=Child(type,setup.fixture.V(100),"m_VertexData");field=DecodeValue(type,field.node,blocks.at("m_VertexData"));float value=3.5f;memcpy(Child(type,field,"m_DataSize").raw.data()+16,&value,4);blocks.at("m_VertexData")=EncodeValue(type,field);});
 ChangePhysics(next);next.resources["resources/effect.bin"]=ResourceOf(10,{},{{"@effect",Bytes(111,0xa7)}});
 std::map<std::string,double> costs;auto update=Rebind(artifact,next,[&](const char* stage,double value){costs[stage]+=value;});Require(update.compatible&&update.resources.size()==5&&update.generated.size()==2,"mixed update did not rebind all changed resources and both generated streams");
 EqualReplay(setup,artifact,recipes,setup.Full(next));Require(artifact.manifest.plan.author==PackageDigest(next)&&artifact.manifest.plan.contract==InputContractDigest(next),"mixed author seal was not updated");
 Require(costs["resource-rebind-resources"]==5&&costs["resource-rebind-generated"]==2,"resource update cost counts differ");
 // Equal old float bytes belong independently to Material and Physics.
 auto single=setup.Compiled(edited);auto materialOnly=setup.package;materialOnly.resources["resources/material.bin"]=next.resources.at("resources/material.bin");auto materialUpdate=Rebind(single,materialOnly);Require(materialUpdate.compatible&&materialUpdate.resources==std::set<std::string>{"resources/material.bin"}&&materialUpdate.generated.empty(),"same-byte unrelated resources were rebound");EqualReplay(setup,single,recipes,setup.Full(materialOnly));
 std::cout<<"PASS addressed mixed resources: Mesh/Material/Texture/Physics/Effects, explicit identity and full-build byte equality including bounds/frame\n";
}
void Fallbacks(){
 Setup setup;auto edited=setup.Full(setup.package);auto artifact=setup.Compiled(edited);auto reject=[&](const Package& next){auto copy=artifact;auto update=Rebind(copy,next);Require(!update.compatible&&PackageDigest(copy.manifest.package)==PackageDigest(artifact.manifest.package)&&copy.preparedFrames==artifact.preparedFrames,"incompatible update mutated its compiled snapshot");};
 auto next=setup.package;next.resources["resources/unused.bin"]=Repack(*next.resources.at("resources/unused.bin"),[](auto& blocks){blocks.at("payload")[0]^=1;});reject(next);
 next=setup.package;next.resources["resources/material.bin"]=Repack(*next.resources.at("resources/material.bin"),[](auto& blocks){WriteInteger(blocks.at("m_SavedProperties"),0,0,4);});reject(next);
 next=setup.package;next.resources["resources/physics.bin"]=Repack(*next.resources.at("resources/physics.bin"),[](auto& blocks){EiemPhysicsInput::Reader reader{blocks.at("@physics")};reader.S();reader.S();reader.Count();reader.S();reader.S();reader.B();reader.B();double value=0.9;memcpy(blocks.at("@physics").data()+reader.p,&value,8);});reject(next);
 next=setup.package;++next.meshes.at("M").vertices;reject(next);next=setup.package;++next.textures.at("T").width;reject(next);next=setup.package;next.parts.at("P").material="changed";reject(next);
 next=setup.package;next.resources["resources/material.bin"]=Repack(*next.resources.at("resources/material.bin"),[](auto& blocks){blocks["extra"]={1};});reject(next);
 auto legacy=artifact;legacy.explicitResources=false;Require(!Rebind(legacy,setup.package).compatible,"legacy artifact used unproven author bindings");
 auto prototype=artifact;Writer oldBinding;oldBinding.S("EFF_RESOURCE_BINDINGS/explicit-fields+mesh-schemas/le64");prototype.resourceBindingBytes=std::move(oldBinding.b);
 Require(!Rebind(prototype,setup.package).compatible,"old content-dependent marker template bypassed stable identity migration");
 auto untouched=artifact;auto same=Rebind(untouched,setup.package);Require(same.compatible&&same.resources.empty()&&same.generated.empty(),"unchanged package did unnecessary resource regeneration");
 std::cout<<"PASS addressed fallback: unbound bytes, array count, generated TRS, layout, geometry/texture declarations and legacy artifact\n";
}
void MappedAuthorResources(){
 Setup setup;auto edited=setup.Full(setup.package);auto artifact=setup.Compiled(edited);const auto name=std::string("resources/material.bin");
 auto original=artifact.manifest.package.resources.at(name);auto backing=std::make_shared<Bytes>(original->bytes);auto mapped=std::make_shared<Resource>(*original);
 Bytes{}.swap(mapped->bytes);mapped->mappedBytes=backing->data();mapped->byteSize=backing->size();artifact.manifest.package.resources[name]=mapped;
 auto bindings=Decode(artifact.resourceBindingBytes,artifact.manifest.package);Require(bindings.ranges.count(name),"mapped author resource lost its explicit bindings");
 auto incompatibleArtifact=artifact;auto layoutChange=setup.package;layoutChange.resources[name]=Repack(*layoutChange.resources.at(name),[](auto& blocks){blocks.emplace("new_field",Bytes{1,2,3,4});});
 auto incompatible=Rebind(incompatibleArtifact,layoutChange);Require(!incompatible.compatible,"mapped resource layout change did not request a full rebuild");
 auto next=setup.package;next.resources[name]=Repack(*next.resources.at(name),[](auto& blocks){float value=0.5f;memcpy(blocks.at("m_Custom").data(),&value,4);});
 auto update=Rebind(artifact,next);Require(update.compatible&&update.resources==std::set<std::string>{name},"mapped author resource did not take the addressed update path");
 std::cout<<"PASS mapped author resources: binding bounds, layout and uncovered-byte comparison use mapped storage\n";
}
void DuplicateGeneratedContexts(){
 Setup setup;auto edited=setup.Full(setup.package);auto artifact=setup.Compiled(edited);auto bindings=Decode(artifact.resourceBindingBytes,setup.package);Require(!bindings.meshes.empty(),"Mesh schema not persisted");
 std::vector<Bindings> inputs(2);Capture(inputs[0],edited);Capture(inputs[1],edited);auto duplicate=setup.Compiled(edited);Finalize(duplicate,inputs);
 Require(Decode(duplicate.resourceBindingBytes,setup.package).ranges==bindings.ranges,"duplicate native consumers changed resource dependency ranges");
 std::cout<<"PASS duplicate generated contexts: shared bounds across native inputs retain one deterministic payload\n";
}
void SplitBoundsReplay(){
 Setup setup;
 setup.package.rules["R"].parts.push_back("Q");
 setup.package.parts["Q"]=setup.package.parts.at("P");
 setup.parts.push_back(setup.parts.front());
 setup.parts.back().part="Q";
 for(int64_t id:{13,23}){
  const auto& type=setup.fixture.T(id);
  auto& aabb=Child(type,setup.fixture.V(id),"m_AABB");
  SetVector(type,Child(type,aabb,"m_Center"),{double(id),0,0});
  SetVector(type,Child(type,aabb,"m_Extent"),{2,3,4});
 }
 setup.pristine=setup.fixture.BytesOf();
 auto artifact=setup.Compiled(setup.Full(setup.package));
 const auto resource=setup.package.meshes.at("M").resource;
 auto next=setup.package;
 next.resources[resource]=Repack(*next.resources.at(resource),[&](auto& blocks){
  const auto& type=setup.fixture.T(100);
  auto field=DecodeValue(type,Child(type,setup.fixture.V(100),"m_VertexData").node,blocks.at("m_VertexData"));
  const float x=-5;
  memcpy(Child(type,field,"m_DataSize").raw.data()+16,&x,sizeof(x));
  blocks.at("m_VertexData")=EncodeValue(type,field);
 });
 auto update=Rebind(artifact,next);
 Require(update.compatible&&std::count_if(update.generated.begin(),update.generated.end(),
          [](const auto& name){return name.rfind("@bounds:",0)==0;})==2,
          "distinct native Renderer boxes shared one incremental bounds record");
 Bindings rebuilt;
 Capture(rebuilt,setup.Full(next));
 Require(rebuilt.generated.size()==2,"full rebuild lost a native Renderer box");
 for(const auto& [name,bytes]:rebuilt.generated)
  Require(update.generated.count(name)&&artifact.preparedFrames.at(name)==bytes,
          "incremental culling bounds differ from complete rebuild");
 std::cout<<"PASS split skin culling bounds: incremental Mesh updates retain each original Renderer box\n";
}
void TextureDdsResize(){
 namespace TextureBundle=EiemAuthorTextureBundle;
 namespace File=EiemAuthorResourceFile;namespace Demand=EiemDemandAuthorResources;
 Setup setup;const auto& source=setup.assets.at(setup.textureTarget);
 auto sourceLayout=ParseSerialized(setup.pristine);const auto& sourceTextureType=sourceLayout.types.at(sourceLayout.objects.at(source.pathId).type);
 Require(sourceTextureType.classId==28&&std::any_of(sourceTextureType.nodes.begin(),sourceTextureType.nodes.end(),
   [](const auto& node){return node.name=="m_Name";}),"Texture resize fixture lacks the Texture2D name field");
 auto scaffold=TextureBundle::BuildScaffold(setup.pristine,source.cab,source.pathId,
                           setup.textureTarget.path,setup.package.id+"/T");
 auto scaffoldBundle=EndfieldInput::Decode(scaffold.bytes);
 Require(scaffoldBundle.members.size()==1,"Texture scaffold member count differs");
 const auto& scaffoldMember=scaffoldBundle.members.front();
 auto scaffoldLayout=ParseSerialized(scaffoldMember.bytes);
 auto scaffoldAssets=SerializedAssets(scaffoldMember.bytes,scaffoldMember.name,scaffoldLayout);
 Require(scaffoldAssets.size()==1&&scaffoldAssets.front().classId==28&&
   scaffoldAssets.front().path==setup.textureTarget.path&&
   scaffoldAssets.front().asset==setup.package.id+"/T"&&
   scaffoldAssets.front().cab==scaffoldMember.name,
   "Texture scaffold must preserve its source logical path and use its generated Mod identity");
 const auto output=std::filesystem::current_path()/"bin"/"resource-pack"/
   ("dds-resize-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
 Require(std::filesystem::create_directories(output/"textures"),"could not create DDS resize fixture directory");
 struct Cleanup {
  std::filesystem::path root;
  ~Cleanup(){std::error_code ignored;std::filesystem::remove_all(root,ignored);}
 } cleanup{output};
 auto save=[](const std::filesystem::path& path,const Bytes& bytes){
  std::ofstream file(path,std::ios::binary|std::ios::trunc);Require(bool(file),"Texture smoke output open failed");
  file.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));Require(bool(file),"Texture smoke output write failed");};
 EiemRuntimeAuthorDirectory::TextureAsset ramp;
 ramp.id="TextureRamp";ramp.ddsFile="textures/ramp.dds";ramp.source=setup.textureTarget;
 for(unsigned format:{25u,27u,4u}){
  auto data=EiemDdsTexture::Header(256,1,9,format,true);
  data.resize(data.size()+EiemDdsTexture::MipBytes(256,1,9,format));
  save(output/ramp.ddsFile,data);
  auto opened=Demand::OpenTexture(output,ramp);
  if(format==4)Require(opened->dds&&!opened->GameOwned()&&opened->replacement.mips==9,
    "safe narrow RGBA8 DDS lost its mip chain");
  else Require(opened->GameOwned()&&!opened->input&&!opened->dds&&
    opened->source.path==ramp.source.path&&opened->source.asset==ramp.source.asset,
    "narrow BC DDS reached native Texture2D instead of reusing the logical game source");
 }
 const auto bc=EiemDdsTexture::Header(256,4,9,25,true);
 const auto layoutAtCap=EiemDdsTexture::LimitSize(EiemDdsTexture::Parse(bc,
  bc.size()+EiemDdsTexture::MipBytes(256,4,9,25)),128);
 Require(layoutAtCap.width==256&&layoutAtCap.height==4,
  "DDS size cap made a sub-block BC mip the new base texture");
 save(output/"textures/body.effres",File::Encode(3,{},scaffold.bytes));
 auto dds=EiemDdsTexture::Header(8,8,1,25,false);Bytes ddsPixels(64,0x5A);dds.insert(dds.end(),ddsPixels.begin(),ddsPixels.end());
 save(output/"textures/body.dds",dds);
 EiemRuntimeAuthorDirectory::TextureAsset declaration;declaration.id="TextureBody";
 declaration.file="textures/body.effres";declaration.ddsFile="textures/body.dds";
 EiemRuntimeAuthorManifest::TextureSettings settings;settings.linear=true;settings.filter=2;
 settings.wrap=1;settings.aniso=8;settings.mipBias=-0.5;
 auto prepared=Demand::OpenTexture(output,declaration,settings);
 Bytes encoded(prepared->input->Size());Require(prepared->input->ReadAt(0,encoded.data(),encoded.size())==encoded.size(),
   "resized Texture2D input view was truncated");
 auto archive=EndfieldInput::Decode(encoded);Require(archive.members.size()==1,"resized Texture2D archive member count differs");
 auto layout=ParseSerialized(archive.members.front().bytes);auto object=layout.objects.at(prepared->id);
 const auto& type=layout.types.at(object.type);auto value=ObjectValue(archive.members.front().bytes,layout,prepared->id);
 const auto& sampling=Child(type,value,"m_TextureSettings");
 Require(Integer(Child(type,value,"m_Width"))==8&&Integer(Child(type,value,"m_Height"))==8&&
   Integer(Child(type,value,"m_TextureFormat"))==25&&Integer(Child(type,value,"m_MipCount"))==1&&
   Integer(Child(type,value,"m_CompleteImageSize"))==64&&Child(type,value,"image data").raw==ddsPixels&&
   Integer(Child(type,value,"m_ColorSpace"))==0&&
   Integer(Child(type,sampling,"m_FilterMode"))==2&&Integer(Child(type,sampling,"m_WrapU"))==1&&
   Integer(Child(type,sampling,"m_Aniso"))==8,
   "Format 3 DDS/settings did not update the native Texture2D fields");
 std::cout<<"PASS Format 3 Texture scaffold accepts resized DDS and rewrites native Texture2D fields/pixels\n";
}
void TextureStreamingLayout(){
 namespace Dds=EiemDdsTexture;
 namespace Demand=EiemDemandAuthorResources;
 namespace Random=EiemNativeRandomAccess;
 namespace Generation=EiemNativeGenerationIdentity;
 const auto root=std::filesystem::current_path()/"bin"/"resource-pack"/
   ("dds-stream-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
 Require(std::filesystem::create_directory(root),"could not create DDS streaming fixture directory");
 struct Cleanup {
  std::filesystem::path root;
  std::filesystem::path previousSnapshotDirectory;
  ~Cleanup(){Random::snapshotDirectory=std::move(previousSnapshotDirectory);
   std::error_code ignored;std::filesystem::remove_all(root,ignored);}
 } cleanup{root,Random::snapshotDirectory};
 Random::snapshotDirectory=root/"snapshots";
 Setup setup;
 const auto& type=setup.fixture.T(400);
 auto& donorTexture=setup.fixture.V(400);
 SetInteger(type,Child(type,donorTexture,"m_StreamingMipmapsPriority"),3);
 struct Case {unsigned width,height,format,mips,cap;bool donorExternal,sourceStream,readable,expectedExternal,expectedStream;};
 for(const Case& test:std::vector<Case>{
     {16,16,25,5,0,true,true,false,true,true},{16,16,27,5,8,true,true,false,true,true},
     {16,16,25,1,0,true,true,false,true,false},{16,16,25,3,0,true,true,false,true,false},
     {16,16,4,5,0,true,true,false,true,true},
     {16,16,25,5,0,true,false,false,true,false},{16,16,25,5,0,true,true,true,true,false},
     {16,16,25,5,0,false,false,false,false,false},{16,16,25,5,0,false,true,false,false,false},
     {251,384,25,9,0,true,true,false,false,false},{251,384,25,9,0,true,false,false,false,false},
     {251,384,27,9,0,true,true,false,false,false},{251,384,4,9,0,true,true,false,true,true}}){
  SetInteger(type,Child(type,donorTexture,"m_StreamingMipmaps"),test.sourceStream);
  SetInteger(type,Child(type,donorTexture,"m_IsReadable"),test.readable);
  auto& donorStream=Child(type,donorTexture,"m_StreamData");
  SetString(type,Child(type,donorStream,"path"),test.donorExternal?"archive:/"+setup.fixture.cab+"/"+setup.fixture.cab+".resS":"");
  SetInteger(type,Child(type,donorStream,"size"),test.donorExternal?4:0);
  auto donor=EndfieldInput::Encode(EiemAuthorMeshBundle::EnvelopeHeader(),
    {{setup.fixture.cab,4,setup.fixture.BytesOf()}, {setup.fixture.cab+".resS",0,Bytes(4,0xCD)}});
  Random::ReadRange read=[&](size_t at,unsigned char* out,size_t size){memcpy(out,donor.data()+at,size);};
  Random::Reader reader(donor.size(),read);
  auto layout=reader.Layout(reader.directory.members.front());
  auto dds=Dds::Header(test.width,test.height,test.mips,test.format,true);
  const auto originalBytes=Dds::MipBytes(test.width,test.height,test.mips,test.format);
  Bytes payload(originalBytes);
  for(size_t i=0;i<payload.size();++i)payload[i]=static_cast<unsigned char>(i*11+17);
  dds.insert(dds.end(),payload.begin(),payload.end());
  Demand::D::TextureAsset declaration;
  declaration.id="TextureStreaming";declaration.ddsFile="texture.dds";
  {std::ofstream file(root/"texture.dds",std::ios::binary|std::ios::trunc);
   file.write(reinterpret_cast<const char*>(dds.data()),std::streamsize(dds.size()));
   Require(bool(file),"could not write streaming DDS fixture");}
  const auto author=Demand::OpenTexture(root,declaration,{},test.cap);
  const auto native=EiemDemandTextureBuild::Build(*author,reader,0,layout,400,read);
  const auto repeated=EiemDemandTextureBuild::Build(*author,reader,0,layout,400,read);
  Require(repeated->cab==native->cab,"unchanged Texture gets a different generated identity");
  const auto names=Generation::Collect(12,{native->input});
  const auto isolated=Generation::Isolate(native->input,names);
  for(const auto& view:{native->input,isolated}){
   Bytes bytes(view->Size());Require(view->ReadAt(0,bytes.data(),bytes.size())==bytes.size(),"Texture archive read truncated");
   const auto bundle=EndfieldInput::Decode(bytes);
   Require(bundle.members.size()==(test.expectedExternal?2:1),"Texture archive has the wrong resource members");
   const auto& member=bundle.members.front();
   const auto emittedLayout=ParseSerialized(member.bytes);
   const auto& textureType=emittedLayout.types.at(emittedLayout.objects.at(native->id).type);
   const auto texture=ObjectValue(member.bytes,emittedLayout,native->id);
   const auto& stream=Child(textureType,texture,"m_StreamData");
   const auto& path=Child(textureType,stream,"path").raw;
   const auto& inlinePixels=Child(textureType,texture,"image data").raw;
   const auto effective=Dds::LimitSize(Dds::Parse(dds,dds.size()),test.cap);
   const Bytes expected(dds.begin()+effective.offset,dds.end());
   Require((Integer(Child(textureType,texture,"m_StreamingMipmaps"))!=0)==test.expectedStream&&
     Integer(Child(textureType,texture,"m_StreamingMipmapsPriority"))==3&&
     Integer(Child(textureType,texture,"m_CompleteImageSize"))==expected.size()&&
     Integer(Child(textureType,texture,"m_Width"))==effective.width&&
     Integer(Child(textureType,texture,"m_Height"))==effective.height&&
     Integer(Child(textureType,texture,"m_MipCount"))==effective.mips&&
     Integer(Child(textureType,stream,"offset"))==0,"Texture streaming metadata differs");
   if(test.expectedExternal){
    const auto& pixels=bundle.members.at(1);
    Require(inlinePixels.empty()&&pixels.name==member.name+".resS"&&
      Text(path.data(),path.size())=="archive:/"+member.name+"/"+pixels.name&&
      Integer(Child(textureType,stream,"size"))==expected.size()&&pixels.bytes==expected,
      "Texture stream does not address the selected DDS pixels");
   }else Require(inlinePixels==expected&&path.empty()&&!Integer(Child(textureType,stream,"size")),
     "fallback Texture does not preserve the inline DDS layout");
  }
 }
 std::cout<<"PASS DDS storage and mip residency, mip cap, generation remap and inline layout\n";
}
void TextureMipCapVariants(){
 namespace Demand=EiemDemandAuthorResources;
 namespace Dds=EiemDdsTexture;
 namespace Random=EiemNativeRandomAccess;
 Setup setup;
 auto donor=EndfieldInput::Encode(EiemAuthorMeshBundle::EnvelopeHeader(),
   {{setup.fixture.cab,4,setup.pristine},{setup.fixture.cab+".resS",0,Bytes(4,0xCD)}});
 Random::ReadRange read=[&](size_t at,unsigned char* out,size_t size){memcpy(out,donor.data()+at,size);};
 Random::Reader reader(donor.size(),read);
 const auto& member=reader.directory.members.at(0);
 const auto layout=reader.Layout(member);
 const auto root=std::filesystem::current_path()/"bin"/"resource-pack"/
   ("dds-variants-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
 Require(std::filesystem::create_directory(root),"could not create DDS fixture directory");
 struct Cleanup {
  std::filesystem::path root;
  ~Cleanup(){std::error_code ignored;std::filesystem::remove_all(root,ignored);}
 } cleanup{root};
 const auto formerSnapshotDirectory=Random::snapshotDirectory;
 struct RestoreSnapshotDirectory {
  std::filesystem::path path;
  ~RestoreSnapshotDirectory(){Random::snapshotDirectory=std::move(path);}
 } restore{formerSnapshotDirectory};
 Random::snapshotDirectory=root/"snapshots";

 constexpr unsigned originalSize=8192, cappedSize=4096, mips=14, format=25;
 const auto originalBytes=Dds::MipBytes(originalSize,originalSize,mips,format);
 const auto cappedBytes=Dds::MipBytes(cappedSize,cappedSize,mips-1,format);
 std::set<std::string> nativeCabs;
 size_t fullTotal=0,cappedTotal=0,singleMipTotal=0;
 for(unsigned variant=0;variant<3;++variant){
  Demand::D::TextureAsset declaration;
  declaration.id="TextureColor"+std::to_string(variant);
  declaration.ddsFile=declaration.id+".dds";
  const auto path=root/declaration.ddsFile;
  const auto header=Dds::Header(originalSize,originalSize,mips,format,false);
  const unsigned char firstRetained=static_cast<unsigned char>(0x40+variant);
  const unsigned char lastRetained=static_cast<unsigned char>(0x60+variant);
  {
   std::ofstream file(path,std::ios::binary|std::ios::trunc);
   file.write(reinterpret_cast<const char*>(header.data()),header.size());
   file.put(char(0x12));
   file.seekp(header.size()+originalBytes-cappedBytes);
   file.put(char(firstRetained));
   file.seekp(header.size()+originalBytes-1);
   file.put(char(lastRetained));
   file.close();
   Require(bool(file),"could not write large DDS fixture");
  }
  for(unsigned limit:{0u,cappedSize}){
   const auto author=Demand::OpenTexture(root,declaration,{},limit);
   const auto native=EiemDemandTextureBuild::Build(*author,reader,0,layout,400,read);
   Require(nativeCabs.insert(native->cab).second,"texture variant or mip limit reused an incompatible CAB");
   Random::Reader emitted(native->input->Size(),[&](size_t at,unsigned char* out,size_t size){
    Require(native->input->ReadAt(at,out,size)==size,"native DDS fixture read truncated");
   });
   const auto& textureMember=emitted.directory.members.at(0);
   const auto schema=emitted.Layout(textureMember);
   const auto fields=emitted.Fields(textureMember,schema,native->id,
     {"m_Width","m_Height","m_MipCount","m_TextureFormat","m_CompleteImageSize"});
   const size_t expectedBytes=limit?cappedBytes:originalBytes;
   const unsigned size=limit?cappedSize:originalSize;
   const auto image=emitted.Ranges(textureMember,schema,native->id).at("image data");
   const auto& pixels=emitted.directory.members.at(1);
   Require(Integer(fields.at("m_Width"))==size&&Integer(fields.at("m_Height"))==size&&
     Integer(fields.at("m_MipCount"))==(limit?mips-1:mips)&&Integer(fields.at("m_TextureFormat"))==format&&
     Integer(fields.at("m_CompleteImageSize"))==expectedBytes&&
     Le(emitted.ReadAt(image.offset,4,4),0,4)==0&&pixels.size==expectedBytes,
     "native Texture2D DDS extent differs from selected mip chain");
   Require(emitted.ReadAt(pixels.offset,1,1).front()==(limit?firstRetained:0x12)&&
     emitted.ReadAt(pixels.offset+expectedBytes-1,1,1).front()==lastRetained,
     "native Texture2D points to the wrong DDS mip bytes");
   Require(author->dds->Size()==(limit?cappedBytes:header.size()+originalBytes)&&
     author->dds->SnapshotBytes()==0,
     "DDS direct lease extent differs or unexpectedly created a disk snapshot");
   (limit?cappedTotal:fullTotal)+=expectedBytes;
  }
  Require(std::filesystem::file_size(path)==header.size()+originalBytes,"DDS limit changed the fixture file");
  const auto singleMipHeader=Dds::Header(originalSize,originalSize,1,format,false);
  const auto singleMipBytes=Dds::MipBytes(originalSize,originalSize,1,format);
  {
   std::fstream file(path,std::ios::binary|std::ios::in|std::ios::out);
   file.write(reinterpret_cast<const char*>(singleMipHeader.data()),singleMipHeader.size());
   file.close();
   Require(bool(file),"could not write the single-mip DDS header");
  }
  std::filesystem::resize_file(path,singleMipHeader.size()+singleMipBytes);
  const auto single=Demand::OpenTexture(root,declaration,{},cappedSize);
  const auto native=EiemDemandTextureBuild::Build(*single,reader,0,layout,400,read);
  Require(single->replacement.width==originalSize&&single->replacement.mips==1&&
    single->replacement.bytes==singleMipBytes&&!native->nativeMipStreaming,
    "legacy single-mip 8K DDS without a logical fallback unexpectedly changed");
  singleMipTotal+=single->replacement.bytes;
  declaration.source={"assets/example/texture.png","SourceTexture"};
  const auto fallback=Demand::OpenTexture(root,declaration,{},cappedSize);
  Require(fallback->GameOwned()&&!fallback->dds&&!fallback->input&&
    fallback->source.path==declaration.source.path&&fallback->source.asset==declaration.source.asset,
    "single-mip 8K DDS with a logical fallback bypassed the configured cap");
  const auto uncapped=Demand::OpenTexture(root,declaration);
  Require(!uncapped->GameOwned()&&uncapped->replacement.width==originalSize,
    "an unset DDS cap should preserve the authored texture");
 }
 std::cout<<"PASS three 8K BC7 variants: nativeTextureBytes="<<fullTotal<<" cappedTextureBytes="<<cappedTotal
   <<" omittedBytes="<<fullTotal-cappedTotal<<" singleMipBytesAfterCap="<<singleMipTotal<<"\n";
}
} // namespace AddressedTest
#ifndef EIEM_ADDRESSED_FIXTURE_ONLY
int main(int argc,char** argv){try{
 if(argc==2&&std::string(argv[1])=="--texture-only"){AddressedTest::TextureDdsResize();return 0;}
 if(argc==2&&std::string(argv[1])=="--texture-streaming"){AddressedTest::TextureStreamingLayout();return 0;}
 if(argc==2&&std::string(argv[1])=="--texture-mip-cap"){AddressedTest::TextureMipCapVariants();return 0;}
 if(argc==2&&std::string(argv[1])=="--split-bounds"){AddressedTest::SplitBoundsReplay();return 0;}
 AddressedTest::MixedReplay();AddressedTest::Fallbacks();AddressedTest::MappedAuthorResources();AddressedTest::DuplicateGeneratedContexts();AddressedTest::SplitBoundsReplay();AddressedTest::TextureDdsResize();AddressedTest::TextureStreamingLayout();AddressedTest::TextureMipCapVariants();return 0;
}catch(const std::exception& e){std::cerr<<"FAIL addressed resources: "<<e.what()<<'\n';return 1;}}
#endif

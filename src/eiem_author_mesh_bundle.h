#pragma once
#include "eiem_texture_input_builder.h"
#include "eiem_renderer_input_builder.h"

// Author-side construction. No consumer Prefabs, game install paths or
// runtime Mesh setters are needed to emit an independently loadable Mesh.
namespace EiemAuthorMeshBundle {
using namespace EiemNativeInput;
struct Asset {
 Bytes bytes;
 std::string member,bundle,path,meshName;
 int64_t meshId=0;
 unsigned vertices=0,indices=0,bones=0,shapes=0;
  EiemMeshBindingMetadata::Mesh binding;
  std::vector<std::string> fields;
};
// A subasset can be owned by an exact Prefab container without having its
// own string directory entry. The preload interval is the ownership proof;
// merely finding a similarly named object elsewhere in the CAB is insufficient.
inline bool TemplateIdentity(const Bytes& bytes,const SerializedLayout& layout,
 const std::string& cab,int64_t id,const Identity& identity,int expectedClass){
 auto object=layout.objects.find(id);if(object==layout.objects.end())return false;
 const auto& type=layout.types.at(object->second.type);if(type.classId!=expectedClass)return false;
 auto value=ObjectFields(bytes,layout,id,{"m_Name"});
 const auto& name=Child(type,value,"m_Name");if(Text(name.raw.data(),name.raw.size())!=identity.asset)return false;
 for(const auto& asset:SerializedAssets(bytes,cab,layout))if(asset.path==identity.path&&asset.cab==cab&&asset.pathId==id&&asset.classId==expectedClass)return true;
 for(auto bundleId:layout.order){const auto& bt=layout.types.at(layout.objects.at(bundleId).type);if(bt.classId!=142)continue;
  auto bundle=ObjectValue(bytes,layout,bundleId);const auto& preloads=ConstArray(bt,Child(bt,bundle,"m_PreloadTable")).children;
  for(const auto& entry:ConstArray(bt,Child(bt,bundle,"m_Container")).children){const auto& key=Child(bt,entry,"first");
   if(Text(key.raw.data(),key.raw.size())!=identity.path)continue;const auto& info=Child(bt,entry,"second");
   auto start=Integer(Child(bt,info,"preloadIndex")),count=Integer(Child(bt,info,"preloadSize"));
   Require(start<=preloads.size()&&count<=preloads.size()-start,"author template container preload range differs");
   for(size_t i=size_t(start);i<size_t(start+count);++i)if(PointerIdentity(bt,preloads[i],layout,cab)==NativeReference{cab,id})return true;
  }
 }return false;
}
inline void LocalReferencesOnly(const Type& type,const Value& value){
 if(type.nodes.at(value.node).type.rfind("PPtr<",0)==0){Require(Integer(Child(type,value,"m_FileID"))==0,"isolated author asset retains external reference");return;}
 for(const auto& child:value.children)LocalReferencesOnly(type,child);
}
inline Bytes StripUnusedExternals(Bytes bytes){
 auto layout=ParseSerialized(bytes);if(layout.externals.empty())return bytes;
 for(auto id:layout.order)LocalReferencesOnly(layout.types.at(layout.objects.at(id).type),ObjectValue(bytes,layout,id));
 Reader reader(bytes,layout.tableEnd,false,48+layout.metadataSize);auto scripts=reader.Count();reader.Skip(MultiplySize(scripts,12));
 auto start=reader.p;auto count=reader.Count();for(size_t i=0;i<count;++i){reader.Z();reader.Skip(20);reader.Z();}
 Bytes result(bytes.begin(),bytes.begin()+start);result.resize(start+4,0);result.insert(result.end(),bytes.begin()+reader.p,bytes.begin()+48+layout.metadataSize);
 auto metadata=result.size()-48;result.resize(AlignSize(result.size(),16));auto data=result.size();
 result.insert(result.end(),bytes.begin()+layout.dataOffset,bytes.end());
 WriteInteger(result,20,metadata,4,true);WriteInteger(result,24,result.size(),8,true);WriteInteger(result,32,data,8,true);
 Require(ParseSerialized(result).externals.empty(),"isolated author asset external cleanup differs");return result;
}
inline Bytes EnvelopeHeader(){
 Bytes b(49);EndfieldInput::Put(b,0,0x4A92F0CD,4);EndfieldInput::Put(b,4,0xD8B1E637,4);
 auto info=EndfieldInput::Encode32(1);auto size=EndfieldInput::Encode64(b.size());
 EndfieldInput::Put(b,8,info.second,2);EndfieldInput::Put(b,14,8,4);
 EndfieldInput::Put(b,18,size.second,4);EndfieldInput::Put(b,22,0xA7F49310,4);
 EndfieldInput::Put(b,26,info.first,2);EndfieldInput::Put(b,32,info.second,2);
 EndfieldInput::Put(b,34,size.first,4);EndfieldInput::Put(b,38,info.first,2);
 EndfieldInput::ReadHeader(b);return b;
}
inline Asset Isolate(const Bytes& source,const std::string& sourceCab,int64_t meshId,
 const std::string& path,const Value& mesh,const std::string& token,int expectedClass=43,const std::string& templatePath={}){
 Require(token.size()==64&&token.find_first_not_of("0123456789abcdefABCDEF")==std::string::npos,
         "author Mesh bundle token must be a content digest");
 auto layout=ParseSerialized(source);auto found=layout.objects.find(meshId);
 Require(found!=layout.objects.end()&&layout.types.at(found->second.type).classId==expectedClass&&(expectedClass==43||expectedClass==28),
         "author asset template identity is not a local Mesh/Texture2D");
 // A Mesh asset has no external runtime objects. Do not turn a template with
 // unresolved references into a supposedly standalone asset.
 LocalReferencesOnly(layout.types.at(found->second.type),mesh);
 int64_t bundleId=0;
 for(const auto& row:layout.objects)if(layout.types.at(row.second.type).classId==142){
  Require(!bundleId,"standalone Mesh requires one AssetBundle directory");bundleId=row.first;
 }
 Require(bundleId&&bundleId!=meshId,"standalone Mesh AssetBundle directory absent");
 const auto& mt=layout.types.at(found->second.type);
 const auto& bt=layout.types.at(layout.objects.at(bundleId).type);
 auto bundle=ObjectValue(source,layout,bundleId);auto key="eff/"+token+".ab";
 SetString(bt,Child(bt,bundle,"m_Name"),key);
 SetString(bt,Child(bt,bundle,"m_AssetBundleName"),key);
 auto& dependencies=ArrayValue(bt,Child(bt,bundle,"m_Dependencies"));
 dependencies.children.clear();dependencies.raw.clear();dependencies.rawOrigins.clear();dependencies.count=0;
 auto& preloads=ArrayValue(bt,Child(bt,bundle,"m_PreloadTable"));
 auto pointer=ArrayElement(bt,preloads);SetReference(bt,pointer,{sourceCab,meshId},layout,sourceCab);
 preloads.children={std::move(pointer)};preloads.raw.clear();preloads.rawOrigins.clear();preloads.count=1;
 auto assetInfo=[&](Value& info){
  SetInteger(bt,Child(bt,info,"preloadIndex"),0);SetInteger(bt,Child(bt,info,"preloadSize"),1);
  SetReference(bt,Child(bt,info,"asset"),{sourceCab,meshId},layout,sourceCab);
 };
 auto sourcePath=templatePath.empty()?path:templatePath;std::set<NativeReference> owners;
 // Keep an owning container's string/hash address, but point it at the
 // isolated Mesh. Validate the original range before replacing preloads.
 auto originalBundle=ObjectValue(source,layout,bundleId);const auto& originalList=ConstArray(bt,Child(bt,originalBundle,"m_PreloadTable")).children;
 for(const auto& entry:ConstArray(bt,Child(bt,originalBundle,"m_Container")).children){const auto& name=Child(bt,entry,"first");if(Text(name.raw.data(),name.raw.size())!=sourcePath)continue;
  const auto& info=Child(bt,entry,"second");auto ref=PointerIdentity(bt,Child(bt,info,"asset"),layout,sourceCab);
  if(ref==NativeReference{sourceCab,meshId})owners.insert(ref);
  auto start=Integer(Child(bt,info,"preloadIndex")),count=Integer(Child(bt,info,"preloadSize"));Require(start<=originalList.size()&&count<=originalList.size()-start,"standalone Mesh preload ownership range differs");
  for(size_t i=size_t(start);i<size_t(start+count);++i)if(PointerIdentity(bt,originalList[i],layout,sourceCab)==NativeReference{sourceCab,meshId})owners.insert(ref);
 }
 bool exactPath=false;
 for(const char* field:{"m_Container","m_HashContainer"}){
  auto& entries=ArrayValue(bt,Child(bt,bundle,field));std::vector<Value> kept;
  for(const auto& entry:entries.children){auto ref=PointerIdentity(bt,Child(bt,Child(bt,entry,"second"),"asset"),layout,sourceCab);
   if(!owners.count(ref))continue;
   if(!strcmp(field,"m_Container")){
    const auto& name=Child(bt,entry,"first");auto label=Text(name.raw.data(),name.raw.size());
    if(label!=sourcePath)continue;exactPath=true;
   }
   auto copy=entry;if(!strcmp(field,"m_Container"))SetString(bt,Child(bt,copy,"first"),path);assetInfo(Child(bt,copy,"second"));kept.push_back(std::move(copy));
  }
  Require(!kept.empty(),"standalone Mesh lacks an exact string/hash asset directory entry");
  entries.children=std::move(kept);entries.raw.clear();entries.rawOrigins.clear();entries.count=entries.children.size();
 }
 Require(exactPath,"standalone Mesh source path absent");
 auto& main=Child(bt,bundle,"m_MainAsset");SetInteger(bt,Child(bt,main,"preloadIndex"),0);
 SetInteger(bt,Child(bt,main,"preloadSize"),0);SetReference(bt,Child(bt,main,"asset"),{sourceCab,0},layout,sourceCab);
 std::set<int64_t> removed;for(const auto& row:layout.objects)if(row.first!=meshId&&row.first!=bundleId)removed.insert(row.first);
 auto native=BuildSerialized(source,layout,{{meshId,EncodeValue(mt,mesh)},{bundleId,EncodeValue(bt,bundle)}},{},removed);
 native=StripUnusedExternals(std::move(native));auto after=ParseSerialized(native);Require(after.objects.size()==2&&after.externals.empty(),"standalone Mesh retains source objects/dependencies");
 Require(EncodeValue(after.types.at(after.objects.at(meshId).type),ObjectValue(native,after,meshId))==EncodeValue(mt,mesh),
         "standalone Mesh changed native metadata/geometry");
 Asset asset;asset.member="CAB-"+token.substr(0,32);asset.bundle=key;asset.path=path;asset.meshId=meshId;
 asset.meshName=Text(Child(mt,mesh,"m_Name").raw.data(),Child(mt,mesh,"m_Name").raw.size());
 auto nativeExpected=native;
 asset.bytes=EndfieldInput::Encode(EnvelopeHeader(),{{asset.member,4,std::move(native)}},true);
 auto roundtrip=EndfieldInput::Decode(asset.bytes);Require(roundtrip.members.size()==1&&roundtrip.members.front().name==asset.member&&
         roundtrip.members.front().bytes==nativeExpected,
         "standalone Mesh archive roundtrip differs");return asset;
}
inline Asset Build(const Package& package,const Identity& target,const std::string& part,
 const Bytes& source,const std::string& sourceCab,int64_t meshId){
 auto rule=package.targetIndex.find(target);Require(rule!=package.targetIndex.end(),"standalone Mesh target absent from Mod");
 const auto& parts=package.rules.at(rule->second).parts;
 Require(std::find(parts.begin(),parts.end(),part)!=parts.end(),"standalone Mesh Part does not belong to target");
 auto layout=ParseSerialized(source);const auto& type=layout.types.at(layout.objects.at(meshId).type);
 auto assets=SerializedAssets(source,sourceCab,layout);
 Require(std::any_of(assets.begin(),assets.end(),[&](const auto& asset){return asset.path==target.path&&asset.asset==target.asset&&asset.pathId==meshId&&asset.cab==sourceCab&&asset.classId==43;}),
         "standalone Mesh source path+asset does not match template");
 const auto& m=package.meshes.at(package.parts.at(part).mesh);const auto& resource=*package.resources.at(m.resource);
 auto mesh=ApplyMesh(type,ObjectValue(source,layout,meshId),resource,m,RuntimePartName(package,part,target),!m.shapes.empty());
 auto label=package.id+"\n"+part+"\n"+target.path+"\n"+target.asset+"\n";
 auto payload=EncodeValue(type,mesh);payload.insert(payload.end(),label.begin(),label.end());auto hash=Sha(payload.data(),payload.size());
 auto asset=Isolate(source,sourceCab,meshId,target.path,mesh,Hex(hash.data(),hash.size()));
  asset.binding=BuildMeshBindingMetadata(type,mesh,resource,m);
  std::set<std::string> fields{"m_Name"};for(const auto& block:resource.blocks)if(!block.first.empty()&&block.first[0]!='@')fields.insert(block.first);
  if(!m.shapes.empty())fields.insert("m_IsReadable");asset.fields.assign(fields.begin(),fields.end());
 asset.vertices=m.vertices;asset.indices=m.indices;asset.bones=unsigned(m.bones.size());asset.shapes=unsigned(m.shapes.size());return asset;
}

inline std::string RuntimePartName(const std::string& owner,const std::string& part,
                                   const Identity& target,bool hasShapes){
 auto label="EFF_STABLE_PART/1\n"+owner+"\n"+part+"\n"+target.path+"\n"+target.asset;
 auto hash=Sha((const unsigned char*)label.data(),label.size());
 auto name=target.asset+"__EFF_SHAPE_"+Hex(hash.data(),hash.size());
 if(!hasShapes){auto at=name.find("__EFF_SHAPE_");Require(at!=std::string::npos,"author Mesh marker prefix absent");name.replace(at,12,"__EFF_PART_");}
 return name;
}

inline Asset Build(const std::string& owner,const std::string& part,const std::string& material,
 const Identity& target,const Bytes& source,const std::string& sourceCab,int64_t meshId,
 const Resource& authored,const Mesh& mesh,const std::string& resourceFile,
 const Bytes& editableSnapshot,const Identity* templateIdentity=nullptr){
 Require(!owner.empty()&&!part.empty()&&(material.empty()||Identifier(material))&&!resourceFile.empty(),
         "typed author Mesh identity is incomplete");
 const auto snapshotVer=editableSnapshot.size()>=12?Le(editableSnapshot.data(),editableSnapshot.size(),8,4):0;
 Require(editableSnapshot.size()>=12&&!memcmp(editableSnapshot.data(),"EFFMESH\0",8)&&
         (snapshotVer==6||(snapshotVer==7&&editableSnapshot.size()>16)),
         "typed author Mesh snapshot signature/version differs");
 Require(authored.kind==1&&!mesh.resource.empty()&&mesh.vertices&&mesh.indices&&mesh.indices%3==0,
         "typed author Mesh geometry input differs");
 auto layout=ParseSerialized(source);auto found=layout.objects.find(meshId);
 Require(found!=layout.objects.end()&&layout.types.at(found->second.type).classId==43,
         "typed author Mesh template object absent");
 const auto& origin=templateIdentity?*templateIdentity:target;
 Require(TemplateIdentity(source,layout,sourceCab,meshId,origin,43),"typed author Mesh template identity differs");
 const auto& type=layout.types.at(found->second.type);
 Require(type.hash==authored.type,"typed author Mesh TypeTree differs from exact template");
 auto sourceValue=ObjectValue(source,layout,meshId);
 auto name=RuntimePartName(owner,part,target,!mesh.shapes.empty());
 auto value=ApplyMesh(type,sourceValue,authored,mesh,name,!mesh.shapes.empty());
 auto payload=EncodeValue(type,value);
 auto label=owner+"\n"+part+"\n"+target.path+"\n"+target.asset+"\n";
 payload.insert(payload.end(),label.begin(),label.end());auto hash=Sha(payload.data(),payload.size());
 auto asset=Isolate(source,sourceCab,meshId,target.path,value,Hex(hash.data(),hash.size()),43,origin.path);
 asset.binding=BuildMeshBindingMetadata(type,value,authored,mesh);
 std::set<std::string> fields{"m_Name"};
 for(const auto& block:authored.blocks)if(!block.first.empty()&&block.first[0]!='@')fields.insert(block.first);
 if(!mesh.shapes.empty())fields.insert("m_IsReadable");
 asset.fields.assign(fields.begin(),fields.end());
 asset.vertices=mesh.vertices;asset.indices=mesh.indices;
 asset.bones=unsigned(mesh.bones.size());asset.shapes=unsigned(mesh.shapes.size());
 asset.member="CAB-"+Hex(hash.data(),16);asset.bundle="eff/"+Hex(hash.data(),32)+".ab";
 asset.path=target.path;asset.meshName=name;asset.meshId=meshId;
 return asset;
}
} // namespace EiemAuthorMeshBundle

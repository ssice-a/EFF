#pragma once
#include "eiem_author_controls_ini.h"
#include "eiem_demand_generation_diff.h"
#include "eiem_runtime_author_directory.h"
#include "eiem_runtime_author_manifest.h"
#include "eiem_dds_texture.h"
#include "eiem_author_material_edits.h"
#include "eiem_author_resource_file.h"
#include "eiem_author_resource_metadata.h"
#include "eiem_native_object_graft.h"
#include "eiem_native_standalone_input.h"
#include "eiem_physics_input_builder.h"
#include "eiem_author_bone_animation.h"
#include "eiem_cloth_layers.h"
#include <unordered_set>
#include <exception>

// Immutable authored inputs. Opening a catalog reads its small declaration;
// native assets are opened on the first actual demand and held by that
// generation's input views. No source game snapshot or consumer list is used.
namespace EiemDemandAuthorResources {
using namespace EiemNativeInput;
namespace D=EiemRuntimeAuthorDirectory;namespace R=EiemNativeRandomAccess;
namespace G=EiemNativeObjectGraft;
namespace P=EiemNativeSerializedSplice;namespace S=EiemNativeSpliceView;namespace V=EiemInputSpanView;
struct Mesh {
  D::MeshAsset declaration;
  G::AuthorObject object;
  std::shared_ptr<const EiemInputSpanView::View> input;
  NativeReference native;
  std::shared_ptr<const Mesh> resourceOwner;
  size_t metadataReadBytes=0;
};
struct MeshSnapshot {
  std::shared_ptr<R::File> file;
  EiemAuthorResourceFile::Layout envelope;
  D::MeshAsset declaration;
  std::array<unsigned char,32> metadataDigest{};
};
struct Texture {
  D::TextureAsset declaration;
  std::shared_ptr<const EiemInputSpanView::View> input;
  EiemDdsTexture::Layout replacement;
  std::string cab,name;
  int64_t id=0;
  size_t metadataReadBytes=0;
  std::filesystem::path ownerRoot;
  Identity source;
  EiemRuntimeAuthorManifest::TextureSettings settings;
  std::shared_ptr<R::File> dds;
  size_t ddsReadOffset=0;
  std::string contentHash;
  bool nativeMipStreaming=false;
  bool borrowedInput=false;
  uint64_t borrowedScopeSerial=0;
  bool GameOwned()const{return declaration.file.empty()&&declaration.ddsFile.empty();}
};
using TextureResolver=std::function<std::shared_ptr<const Texture>(const Texture&)>;
struct Material {
  std::filesystem::path ownerRoot;
  std::string sourcePrefab;
  D::MaterialEntry declaration;
  EiemAuthorMaterialEdits::Author authored;
  std::map<std::string,NativeReference> textures;
  std::map<std::string,std::shared_ptr<const Texture>> textureAssets;
  size_t metadataReadBytes=0;
};
struct Physics {
  EiemPhysicsInput::Document document;
};
inline void RebindPhysics(EiemPhysicsInput::Document& document,const std::set<Identity>& original,
 const EiemRuntimeAuthorManifest::Resource& declaration,const std::vector<EiemMeshTargetDirectory::Target>& targets){
 std::map<Identity,std::set<Identity>> mapping;std::set<Identity> current;
 for(const auto& target:targets)if(std::find(declaration.targetRules.begin(),declaration.targetRules.end(),target.rule)!=declaration.targetRules.end())current.insert(target.source);
 if(!declaration.targetBindings.empty()){
  Require(declaration.targetBindings.size()==original.size(),"Physics source binding coverage differs");
  for(const auto& binding:declaration.targetBindings){Require(original.count(binding.first),"Physics binding source is absent from immutable resource");
   for(const auto& target:targets)if(target.rule==binding.second.first&&target.lod==binding.second.second)mapping[binding.first].insert(target.source);
  }
 }else if(current.size()==original.size()&&std::equal(current.begin(),current.end(),original.begin(),[](const auto& a,const auto& b){return !(a<b)&&!(b<a);})){for(const auto& source:original)mapping[source].insert(source);}
 else if(declaration.targetRules.size()==1){for(const auto& source:original)mapping[source]=current;}
 else throw std::runtime_error("legacy Physics with multiple retargeted rules requires explicit bind.N rule/LOD/source declarations; re-export this Mod");
 for(auto it=document.groups.begin();it!=document.groups.end();){std::set<Identity> rebound;
  for(const auto& source:it->targets){Require(original.count(source),"Physics group target is absent from original metadata");auto found=mapping.find(source);if(found!=mapping.end())rebound.insert(found->second.begin(),found->second.end());}
  it->targets=std::move(rebound);if(it->targets.empty())it=document.groups.erase(it);else ++it;
 }
}
inline std::filesystem::path AssetPath(const std::filesystem::path& root,const std::string& file) {
  D::Relative(file);auto base=std::filesystem::canonical(root),path=std::filesystem::canonical(base/std::filesystem::u8path(file));
  auto relative=path.lexically_relative(base);Require(!relative.empty()&&!relative.is_absolute(),"native author asset outside Mod");
  for(const auto& part:relative)Require(part!="..","native author link escapes Mod");return path;
}
// Fast path when canonicalRoot is already canonicalized: validates D::Relative(file)
// and verifies via Win32 GetFileAttributesW that neither intermediate directories nor
// the leaf are reparse points/symlinks. Any reparse point or missing path falls back
// to full std::filesystem::canonical() AssetPath() so escape checks stay 100% fail-closed.
inline std::filesystem::path AssetPathFast(const std::filesystem::path& canonicalRoot,const std::string& file,
    std::set<std::string>* verifiedDirs=nullptr) {
  D::Relative(file);
  std::filesystem::path rel=std::filesystem::u8path(file);
  std::filesystem::path candidate=canonicalRoot/rel;
  bool safe=true;
  if(auto parent=rel.parent_path();!parent.empty()){
    std::filesystem::path cur=canonicalRoot;
    std::string acc;
    for(const auto& part:parent){
      if(!acc.empty())acc+='/';
      acc+=part.u8string();
      cur/=part;
      if(verifiedDirs&&verifiedDirs->count(acc))continue;
      const DWORD dirAttr=GetFileAttributesW(cur.c_str());
      if(dirAttr==INVALID_FILE_ATTRIBUTES||!(dirAttr&FILE_ATTRIBUTE_DIRECTORY)||(dirAttr&FILE_ATTRIBUTE_REPARSE_POINT)){
        safe=false;break;
      }
      if(verifiedDirs)verifiedDirs->insert(acc);
    }
  }
  if(safe){
    const DWORD attr=GetFileAttributesW(candidate.c_str());
    if(attr!=INVALID_FILE_ATTRIBUTES&&!(attr&FILE_ATTRIBUTE_REPARSE_POINT)){
      return candidate;
    }
  }
  return AssetPath(canonicalRoot,file);
}
inline constexpr size_t AnimationSampleLimit=64*1024*1024;
inline EiemAnimationSamples::Data ReadAnimationSamples(const std::filesystem::path& path,const std::string& stamp={}){
  auto verify=[&](){Require(stamp.empty()||EiemDemandGenerationDiff::FileFingerprint(path)==stamp,
    "Animation samples changed before F10; reload the Mod generation");};
  verify();R::File file(path,0);
  Require(file.Size()<=AnimationSampleLimit,"Animation sample file exceeds 64 MiB");
  // Read directly under ProtectSource() into RAM without writing/deleting a 64 MiB temporary disk snapshot.
  Bytes bytes=file.ReadAllProtected();
  verify();
  return EiemAuthorControlsIni::DecodeSamples(bytes);
}
inline EiemAuthorResourceFile::Layout AuthorLayout(const std::shared_ptr<R::File>& file,unsigned kind) {
  auto read=[file](size_t at,unsigned char* output,size_t size){file->ReadAt(at,output,size);};
  auto layout=EiemAuthorResourceFile::Parse(file->Size(),read);
  Require(layout.kind==kind,"native author resource kind differs");return layout;
}
inline MeshSnapshot ReadMeshMetadata(const std::filesystem::path& root,const D::MeshAsset& declaration,
                                     const std::string& partId) {
  auto file=std::make_shared<R::File>(AssetPath(root,declaration.file),0);
  Bytes metadata;
  auto layout=EiemAuthorResourceFile::Parse(file->Size(),
    [file](size_t at,unsigned char* output,size_t size){file->ReadAt(at,output,size);},&metadata);
  Require(layout.kind==1,"native author Mesh metadata kind differs");
  auto described=EiemAuthorResourceMetadata::DecodeMesh(metadata);
  // The persisted Part is author provenance, not the current INI assembly name.
  (void)partId;
  Require(!described.part.empty()&&described.nativeBytes>0&&described.authorBytes>0&&
    AddSize(described.nativeBytes,described.authorBytes)==layout.payloadBytes,
    "native/editable author Mesh metadata extents differ");
  file->VerifyStable();
  return {std::move(file),layout,std::move(described),Sha(metadata.data(),metadata.size())};
}
inline Bytes AuthorMetadata(const std::shared_ptr<R::File>& file,const EiemAuthorResourceFile::Layout& layout) {
  return EiemAuthorResourceFile::ReadMetadata(layout,[file](size_t at,unsigned char* output,size_t size){file->ReadAt(at,output,size);});
}
inline std::shared_ptr<const EiemInputSpanView::View> OpenEffectInput(
    const std::filesystem::path& root,const EiemEffectNative::Bundle& declaration) {
  auto file=std::make_shared<R::File>(AssetPath(root,declaration.file),0,true);
  auto layout=AuthorLayout(file,5);
  Require(layout.payloadBytes==declaration.Size(),"native effect input extent differs");
  auto metadata=EiemAuthorResourceFile::ReadMetadata(layout,
    [file](size_t at,unsigned char* out,size_t n){file->ReadAt(at,out,n);});
  auto described=EiemAuthorResourceMetadata::DecodeEffect(metadata);
  Require(described.hash==declaration.hash&&described.bytes==declaration.Size(),
    "native effect resource metadata differs from controls declaration");
  Bytes header(48);
  Require(layout.payloadBytes>=header.size(),"native effect input header is truncated");
  file->ReadAt(layout.payloadOffset,header.data(),header.size());
  Require(EiemEffectNative::Archive(header.data(),layout.payloadBytes),"native effect input envelope differs");
  file->VerifyStable();
  return std::make_shared<const EiemInputSpanView::View>(
    std::vector<EiemInputSpanView::Span>{{0,layout.payloadOffset,layout.payloadBytes,{}}},
    std::vector<size_t>{file->Size()},
    [file](size_t,size_t at,unsigned char* out,size_t n){file->ReadAt(at,out,n);});
}
inline std::shared_ptr<const Mesh> OpenMesh(const std::filesystem::path& root,const D::MeshAsset& declaration,
                                            const MeshSnapshot* snapshot=nullptr) {
  auto file=snapshot?snapshot->file:std::make_shared<R::File>(AssetPath(root,declaration.file),0);
  Bytes metadata;
  auto envelope=EiemAuthorResourceFile::Parse(file->Size(),
    [file](size_t at,unsigned char* out,size_t n){file->ReadAt(at,out,n);},&metadata);
  Require(envelope.kind==1,"native author Mesh metadata kind differs");
  Require(!snapshot||snapshot->metadataDigest==Sha(metadata.data(),metadata.size()),
    "control-dependent Mesh changed before F10; reload the Mod generation");
  auto described=snapshot?snapshot->declaration:
      EiemAuthorResourceMetadata::DecodeMesh(metadata);
  Require(!described.part.empty()&&described.nativeBytes>0&&described.authorBytes>0&&
    AddSize(described.nativeBytes,described.authorBytes)==envelope.payloadBytes,
    "native/editable author Mesh payload extents differ");
  // The published Mesh only reads the native Bundle. Keep it snapshot-isolated
  // from in-place Explorer overwrites before F10; the Blender payload stays
  // untouched and is never copied. (Large 4K DDS textures use LeaseDirectRange.)
  auto nativeFile=file->LeaseSnapshot(envelope.payloadOffset,described.nativeBytes);
  described.part=declaration.part;described.file=declaration.file;described.material=declaration.material;
  described.materialSlot=declaration.materialSlot;described.skeleton=declaration.skeleton;
  auto read=[nativeFile](size_t at,unsigned char* out,size_t n){nativeFile->ReadAt(at,out,n);};
  R::Reader reader(described.nativeBytes,read);
  Require(reader.header.bytes==described.nativeBytes&&reader.directory.members.size()==1,"native author Mesh input extent/members differ");
  const auto& member=reader.directory.members[0];auto layout=reader.Layout(member);
  Require((member.flags&4)&&layout.externals.empty()&&layout.objects.size()==2,"native author Mesh is not an isolated local asset");
  auto names=reader.Assets(member,layout);Require(names.size()==1,"native author Mesh directory is ambiguous");const auto& asset=names.front();
  Require(asset.classId==43&&asset.cab==member.name&&asset.path==described.path&&asset.asset==described.marker,
    "native author Mesh declaration/identity differs: "+declaration.file+" expected="+described.path+"#"+described.marker+
    " actual="+asset.path+"#"+asset.asset);
  auto result=std::make_shared<Mesh>();result->declaration=std::move(described);result->object=G::Describe(reader,0,layout,asset.pathId,read);
  result->native={member.name,asset.pathId};
  result->input=std::make_shared<const V::View>(std::vector<V::Span>{{0,0,nativeFile->Size(),{}}},
    std::vector<size_t>{nativeFile->Size()},[read](size_t,size_t at,unsigned char* out,size_t n){read(at,out,n);});
  for(const auto& field:result->declaration.fields)Require(result->object.fields.count(field),"native author Mesh selected field absent: "+field);
  result->metadataReadBytes=reader.stats.encodedBytes;return result;
}
inline std::shared_ptr<const Texture> OpenTexture(const std::filesystem::path& root,
    const D::TextureAsset& declaration,
    const EiemRuntimeAuthorManifest::TextureSettings& settings = {},unsigned maxSize=0,
    void (*log)(const char*,...)=nullptr) {
  auto result=std::make_shared<Texture>();result->declaration=declaration;result->ownerRoot=root;
  result->settings=settings;result->source=declaration.source;
  if(result->GameOwned())return result;

  auto file=std::make_shared<R::File>(AssetPath(root,declaration.ddsFile),0);
  Bytes header(std::min(file->Size(),size_t(148)));file->ReadAt(0,header.data(),header.size());
  const auto original=EiemDdsTexture::Parse(header,file->Size());
  result->metadataReadBytes=header.size();
  if(!EiemDdsTexture::NativeBaseSupported(original.width,original.height,original.format)){
    // A BC mip tail can be smaller than a block, but Endfield may fail to
    // create a Texture2D when such a mip is the base. Reuse its logical source.
    Require(!declaration.source.path.empty(),"narrow BC DDS has no game source to fall back to: "+declaration.ddsFile);
    if(log)log("[MOD-DDS-SOURCE-FALLBACK] root=%s file=%s size=%ux%u format=%u source=%s action=reexport-rgba8",
      root.u8string().c_str(),declaration.ddsFile.c_str(),original.width,original.height,original.format,
      declaration.source.path.c_str());
    result->declaration.file.clear();result->declaration.ddsFile.clear();
    return result;
  }
  const auto ddsLayout=EiemDdsTexture::LimitSize(original,maxSize);
  const bool capped=ddsLayout.offset!=original.offset;
  const bool aboveLimit=maxSize&&std::max(ddsLayout.width,ddsLayout.height)>maxSize;
  if(aboveLimit&&!result->source.path.empty()){
    // A single-mip DDS cannot be downsized without decoding its pixels.
    // Honor the player's cap through the existing game Texture binding.
    if(log)log("[MOD-DDS-SOURCE-FALLBACK] root=%s file=%s size=%ux%u format=%u mips=%u encodedBytes=%zu cap=%u source=%s reason=no-usable-capped-mip action=reexport-with-mips",
      root.u8string().c_str(),declaration.ddsFile.c_str(),original.width,original.height,
      original.format,original.mips,original.bytes,maxSize,result->source.path.c_str());
    result->declaration.file.clear();result->declaration.ddsFile.clear();
    return result;
  }
  if(log&&(capped||aboveLimit||std::max(original.width,original.height)>=8192||
           (ddsLayout.format==4&&ddsLayout.bytes>=8*1024*1024)||
           (ddsLayout.mips==1&&ddsLayout.bytes>=4*1024*1024)))
    log("[MOD-DDS] root=%s file=%s original=%ux%u effective=%ux%u format=%u mips=%u encodedBytes=%zu originalBytes=%zu cap=%u capUnmet=%d vramHint=%s",
      root.u8string().c_str(),declaration.ddsFile.c_str(),original.width,original.height,ddsLayout.width,ddsLayout.height,
      ddsLayout.format,ddsLayout.mips,ddsLayout.bytes,original.bytes,maxSize,int(aboveLimit),
      ddsLayout.format==4?"uncompressed-rgba32-4x-vram":(ddsLayout.mips==1?"single-mip-no-streaming":"ok"));
  const auto ddsReadOffset=capped?0:ddsLayout.offset;
  auto dds=capped?file->LeaseDirectRange(ddsLayout.offset,ddsLayout.bytes):file->LeaseDirectRange(0,file->Size());
  result->replacement=ddsLayout;
  if(declaration.file.empty()){
    result->dds=std::move(dds);result->ddsReadOffset=ddsReadOffset;
    return result;
  }
  auto textureFile=std::make_shared<R::File>(AssetPath(root,declaration.file),0,true);
  auto envelope=AuthorLayout(textureFile,3);
  Require(!envelope.metadataBytes&&envelope.payloadBytes,
    "native author Texture must contain a Texture2D scaffold only");
  const auto payloadOffset=envelope.payloadOffset;
  R::ReadRange read=[textureFile,payloadOffset,payloadBytes=envelope.payloadBytes](size_t at,unsigned char* out,size_t n){
    Require(at<=payloadBytes&&n<=payloadBytes-at,"native author Texture read exceeds its payload");
    textureFile->ReadAt(payloadOffset+at,out,n);
  };
  R::Reader reader(envelope.payloadBytes,read);
  Require(reader.header.bytes==envelope.payloadBytes&&reader.directory.members.size()==1,
    "native author Texture scaffold extent/members differ");
  const auto& member=reader.directory.members.front();auto layout=reader.Layout(member);
  Require((member.flags&4)&&layout.externals.empty()&&layout.objects.size()==2,
    "native author Texture is not an isolated local asset");
  auto names=reader.Assets(member,layout);Require(names.size()==1,"native author Texture directory is ambiguous");
  const auto& asset=names.front();
  Require(asset.classId==28,"native author Texture asset is not Texture2D");

  Require(ddsLayout.bytes<=INT_MAX&&asset.cab==member.name,
    "replacement DDS/Texture2D scaffold identity differs");
  std::set<std::string> mutableFields{"m_Width","m_Height","m_MipCount","m_TextureFormat",
    "m_CompleteImageSize","m_ColorSpace","m_TextureSettings"};
  auto objectRanges=reader.Ranges(member,layout,asset.pathId);std::set<std::string> projected;
  for(const auto& field:mutableFields)if(objectRanges.count(field))projected.insert(field);
  for(const auto* required:{"m_Width","m_Height","m_MipCount","m_TextureFormat",
                            "m_CompleteImageSize","m_ColorSpace","m_TextureSettings"})
    Require(projected.count(required),std::string("native author Texture update field absent: ")+required);
  const auto& image=objectRanges.at("image data");Bytes imageLength(4);
  reader.ReadAt(image.offset,imageLength.data(),imageLength.size());
  Require(Le(imageLength,0,4)==0,"native author Texture scaffold image data is not empty");
  auto fields=reader.Fields(member,layout,asset.pathId,projected);
  result->cab=member.name;result->id=asset.pathId;result->name=asset.asset;
  const auto& textureType=layout.types.at(layout.objects.at(asset.pathId).type);
  SetInteger(textureType,fields.at("m_Width"),ddsLayout.width);
  SetInteger(textureType,fields.at("m_Height"),ddsLayout.height);
  SetInteger(textureType,fields.at("m_MipCount"),ddsLayout.mips);
  SetInteger(textureType,fields.at("m_TextureFormat"),ddsLayout.format);
  SetInteger(textureType,fields.at("m_CompleteImageSize"),ddsLayout.bytes);
  SetInteger(textureType,fields.at("m_ColorSpace"),settings.linear?0:1);
  auto& sampling=fields.at("m_TextureSettings");
  SetInteger(textureType,Child(textureType,sampling,"m_FilterMode"),settings.filter);
  SetInteger(textureType,Child(textureType,sampling,"m_Aniso"),settings.aniso);
  SetFloat(textureType,Child(textureType,sampling,"m_MipBias"),settings.mipBias);
  for(const auto* field:{"m_WrapU","m_WrapV","m_WrapW"})
    SetInteger(textureType,Child(textureType,sampling,field),settings.wrap);

  auto ddsView=std::make_shared<const V::View>(std::vector<V::Span>{{0,ddsReadOffset,ddsLayout.bytes,{}}},
    std::vector<size_t>{dds->Size()},[dds](size_t source,size_t at,unsigned char* out,size_t n){
      Require(!source,"native author Texture DDS source index differs");dds->ReadAt(at,out,n);});
  const auto& object=layout.objects.at(asset.pathId);const auto& type=layout.types.at(object.type);
  auto objectBegin=AddSize(member.offset,object.offset);P::RangePayload payload;size_t output=0;
  for(auto node:type.nodes.at(0).children){const auto& name=type.nodes.at(node).name;const auto& field=objectRanges.at(name);
    if(G::HasAlignment(type,node))Require(((field.offset-objectBegin)&3)==(output&3),"replacement DDS changes a Texture field alignment");
    if(name=="image data"){
      Require(type.nodes.at(node).type=="TypelessData","native author Texture inline data schema differs");
      Bytes sizeBytes;AppendInteger(sizeBytes,ddsLayout.bytes,4);auto sizeLiteral=std::make_shared<const Bytes>(std::move(sizeBytes));
      payload.pieces.push_back({0,sizeLiteral->size(),sizeLiteral,{}});output=AddSize(output,sizeLiteral->size());
      payload.pieces.push_back({0,ddsLayout.bytes,{},ddsView});output=AddSize(output,ddsLayout.bytes);
      if(type.nodes.at(node).align){auto padding=(size_t(0)-output)&3;if(padding){auto pad=std::make_shared<const Bytes>(padding,0);payload.pieces.push_back({0,pad->size(),pad,{}});output=AddSize(output,pad->size());}}
    }else if(auto edit=fields.find(name);edit!=fields.end()){
      Bytes encoded(output&3);WriteValue(type,edit->second,encoded);encoded.erase(encoded.begin(),encoded.begin()+(output&3));
      auto bytes=std::make_shared<const Bytes>(std::move(encoded));payload.pieces.push_back({0,bytes->size(),bytes,{}});output=AddSize(output,bytes->size());
    }else{
      payload.pieces.push_back({field.offset-member.offset,field.size,{},{}});output=AddSize(output,field.size);
    }
  }
  if(type.nodes.at(0).align&&(output&3)){auto pad=std::make_shared<const Bytes>(4-(output&3),0);payload.pieces.push_back({0,pad->size(),pad,{}});output=AddSize(output,pad->size());}
  std::map<int64_t,P::RangePayload> edits;edits.emplace(asset.pathId,std::move(payload));
  auto plan=P::BuildRanges(reader,0,layout,edits);auto prepared=S::BuildRanges(reader,{plan.rewrite});
  result->input=prepared.Bind(read);
  textureFile->VerifyStable();dds->VerifyStable();result->metadataReadBytes+=reader.stats.encodedBytes;return result;
}
inline std::set<NativeReference> MaterialReferences(const Type& type,const Value& value,
    const SerializedLayout& layout,const std::string& cab,size_t depth=0) {
  Require(depth<type.nodes.size(),"native author Material reference schema cycle");std::set<NativeReference> result;
  const auto& node=type.nodes.at(value.node);
  if(node.type.rfind("PPtr<",0)==0){auto file=Integer(Child(type,value,"m_FileID"));auto id=int64_t(Integer(Child(type,value,"m_PathID")));
    Require(file<=layout.externals.size(),"native author Material external reference index differs");
    if(id){NativeReference ref{file?layout.externals[size_t(file)-1]:cab,id};Require(!ref.first.empty(),"native author Material dependency CAB absent");result.insert(std::move(ref));}return result;}
  for(const auto& child:value.children){auto nested=MaterialReferences(type,child,layout,cab,depth+1);result.insert(nested.begin(),nested.end());}return result;
}
inline std::shared_ptr<Material> OpenMaterial(const std::filesystem::path& root,const D::MaterialEntry& declaration,
    bool allowIniTextureRebind=false) {
  auto file=std::make_shared<R::File>(AssetPath(root,declaration.file),0);auto envelope=AuthorLayout(file,2);
  auto metadata=EiemAuthorResourceFile::ReadMetadata(envelope,[file](size_t at,unsigned char* out,size_t n){file->ReadAt(at,out,n);});
  auto described=EiemAuthorResourceMetadata::DecodeMaterial(metadata);
  Require(described.id==declaration.id&&!described.source.asset.empty()&&
    !described.source.path.empty()&&(declaration.source.path.empty()||
    (described.source.path==declaration.source.path&&described.source.asset==declaration.source.asset))&&
    envelope.payloadBytes==described.authorBytes&&
    described.authorBytes<=4*1024*1024,
    "author Material edit metadata differs from mod.ini");
  described.file=declaration.file;described.textures=declaration.textures;
  Bytes bytes(described.authorBytes);file->ReadAt(envelope.payloadOffset,bytes.data(),bytes.size());auto hash=Sha(bytes.data(),bytes.size());
  Require(Hex(hash.data(),hash.size())==described.hash,"author Material edit checksum differs");
  auto result=std::make_shared<Material>();result->ownerRoot=root;result->declaration=std::move(described);
  result->authored=EiemAuthorMaterialEdits::Parse(bytes);
  const auto& source=result->declaration.source;
  LogicalResourcePath(source.path);
  Require(result->authored.source==source.path,"author Material source path differs from resource metadata");
  if(allowIniTextureRebind)Require(result->authored.textures.empty(),
    "INI-owned Material texture bindings are duplicated in the author snapshot");
  else Require(result->authored.textures==declaration.textures,
    "author Material texture bindings differ from mod.ini");
  // The new writer leaves cross-resource bindings in INI so they can be
  // rebound without rewriting this snapshot. Old packages still validate the
  // former duplicated representation above.
  result->authored.textures.clear();
  for(const auto& binding:declaration.textures)result->authored.textures.emplace(binding.first,binding.second);
  file->VerifyStable();result->metadataReadBytes=bytes.size();return result;
}
// A batch belongs to ONE matched carrier. Only the independent file reads and
// CPU decode run on the pool. No catalog lock, Unity API, proxy, target reader
// or publisher is ever accessed by the worker. The requester walks forward,
// the helper walks backward; call_once lets the requester take any unstarted
// item itself, even if the pool is busy.
class Catalog;
class MeshReadBatch {
  struct Item {
    std::filesystem::path root;
    D::MeshAsset declaration;
    std::optional<MeshSnapshot> snapshot;
    std::once_flag once;
    std::shared_ptr<const Mesh> mesh;
    std::exception_ptr failure;
    void Read(){
      std::call_once(once,[this]{
        try{mesh=OpenMesh(root,declaration,snapshot?&*snapshot:nullptr);}
        catch(...){failure=std::current_exception();}
      });
    }
  };
  std::map<const Catalog*,std::map<std::string,Item>> items_;
  std::vector<Item*> order_;
  std::atomic<bool> cancel_{false};
  PTP_WORK work_=nullptr;
  static void CALLBACK Run(PTP_CALLBACK_INSTANCE,void* context,PTP_WORK) noexcept {
    auto& batch=*static_cast<MeshReadBatch*>(context);
    // Leave the first item to the caller. Cancel unstarted reads on error.
    try{
      for(size_t i=batch.order_.size();i>1&&!batch.cancel_.load();--i)
        batch.order_[i-1]->Read();
    }catch(...){/* call_once can still be retried by the requesting thread */}
  }
  friend class Catalog;
  std::shared_ptr<const Mesh> Take(const Catalog* catalog,const std::string& file){
    if(!work_)return {};
    auto list=items_.find(catalog);if(list==items_.end())return {};
    auto it=list->second.find(file);if(it==list->second.end())return {};
    auto& item=it->second;item.Read();
    if(item.failure)std::rethrow_exception(item.failure);
    return item.mesh;
  }
public:
  MeshReadBatch()=default;
  MeshReadBatch(const MeshReadBatch&)=delete;
  MeshReadBatch& operator=(const MeshReadBatch&)=delete;
  bool Full()const{return order_.size()>=32;}
  size_t Size()const{return order_.size();}
  bool Start(){
    if(work_||order_.size()<2)return false;
    work_=CreateThreadpoolWork(&Run,this,nullptr);
    if(!work_)return false; // original synchronous path is still authoritative
    SubmitThreadpoolWork(work_);return true;
  }
  ~MeshReadBatch(){
    if(!work_)return;
    cancel_=true;
    WaitForThreadpoolWorkCallbacks(work_,TRUE);
    CloseThreadpoolWork(work_);
  }
};
class Catalog {
  std::filesystem::path root_;
  EiemRuntimeAuthorManifest::Manifest manifest_;
  unsigned textureMaxSize_;
  void (*textureLog_)(const char*,...);
  D::Directory directory_;
  std::map<std::string,size_t> parts_;
  std::map<std::string,MeshSnapshot> meshSnapshots_;
  std::map<std::string,D::MeshAsset> meshResources_;
  std::map<std::string,std::shared_ptr<const Mesh>> meshInputs_;
  struct ObservedMeshMeta {
    uint32_t vertices = 0;
    uint32_t blendShapes = 0;
  };
  std::map<std::string,ObservedMeshMeta> observedMeshMeta_;
  std::map<std::string,size_t> textureIds_;
  std::map<std::string,size_t> materialIds_;
  std::map<std::string,size_t> skeletonIds_;
  std::map<std::string,std::string> effectPaths_;
  std::map<std::string,std::string> clothLayerPaths_;
  mutable std::mutex mutex_;
  mutable std::map<std::string,std::string> fileStamps_;
  mutable std::set<std::string> verifiedDirs_;
  void CheckAssetFile(const std::string& relative)const{if(relative.empty())return;auto path=AssetPathFast(root_,relative,&verifiedDirs_);
    auto stamp=EiemDemandGenerationDiff::FileFingerprint(path);auto found=fileStamps_.find(relative);
    Require(found==fileStamps_.end()||found->second==stamp,"author resource changed before F10; reload the Mod generation: "+relative);fileStamps_.emplace(relative,std::move(stamp));}
  std::shared_ptr<EiemAnimationSamples::Activity> animationActivity_=std::make_shared<EiemAnimationSamples::Activity>();
  std::map<std::string,std::shared_ptr<EiemAnimationSamples::Source>> animationSamples_;
  std::map<std::string,std::shared_ptr<const Mesh>> meshes_;
  std::map<std::string,std::shared_ptr<const Texture>> textures_;
  std::map<std::string,std::string> textureAliases_;
  std::map<std::string,std::shared_ptr<const Material>> materials_;
  std::map<std::string,std::shared_ptr<const EiemAuthorBoneAnimation::Skeleton>> skeletons_;
  std::map<std::string,std::shared_ptr<const EiemClothLayers::Document>> clothLayers_;
  std::map<std::string,std::shared_ptr<const Physics>> physics_;
  // A consumer may outlive the carrier input. Keep only the metadata of a
  // successfully validated file, never a file/lease, geometry or native view.
  // This cache belongs to the immutable catalog (and hence its generation).
  std::map<std::string,std::shared_ptr<const D::MeshAsset>> stagedMetadata_;
  size_t stagedBytes_=0;
  void RememberMetadata(const D::MeshAsset& d){
    constexpr size_t budget=1024*1024;
    if(stagedMetadata_.size()>=128||stagedMetadata_.count(d.file))return;
    size_t n=sizeof(d)+d.file.size()*2+d.path.size()+d.part.size()+d.material.size()+d.marker.size()+
      d.skeleton.size()+d.hash.size()+d.authorHash.size()+d.binding.hashes.size()*sizeof(uint32_t)+
      d.binding.boneBounds.size()*sizeof(EiemMeshBindingMetadata::Bounds);
    for(auto list:{&d.bones,&d.shapes,&d.fields})for(const auto& value:*list)n+=sizeof(value)+value.size();
    if(n>budget-stagedBytes_)return;
    stagedMetadata_.emplace(d.file,std::make_shared<const D::MeshAsset>(d));stagedBytes_+=n;
  }
  std::shared_ptr<const Mesh> GetMeshResourceLocked(const std::string& id,MeshReadBatch* batch=nullptr){
    auto declared=meshResources_.find(id);Require(declared!=meshResources_.end(),"author Mesh resource is absent: "+id);
    const auto& declaration=declared->second;auto prior=meshInputs_.find(declaration.file);if(prior!=meshInputs_.end())return prior->second;
    auto asset=batch?batch->Take(this,declaration.file):nullptr;
    CheckAssetFile(declaration.file);auto snapshot=meshSnapshots_.find(declaration.file);
    if(!asset)asset=OpenMesh(root_,declaration,snapshot==meshSnapshots_.end()?nullptr:&snapshot->second);
    RememberMetadata(asset->declaration);
    if(asset){
      observedMeshMeta_[declaration.file]={
          uint32_t(asset->declaration.vertices),
          uint32_t(asset->declaration.shapes.size())};
    }
    meshInputs_.emplace(declaration.file,asset);return asset;
  }
public:
  const std::vector<EiemMeshTargetDirectory::Target>& Targets() const{return manifest_.targets;}
  bool HasResource(const std::string& id) const{return manifest_.resources.count(id)!=0;}
  unsigned TextureMaxSize() const{return textureMaxSize_;}
  struct CacheCounts {size_t meshes=0,textures=0,materials=0,physics=0;};
  explicit Catalog(const std::filesystem::path& root,unsigned textureMaxSize=0,void (*textureLog)(const char*,...)=nullptr)
      :root_(std::filesystem::canonical(root)),manifest_(EiemRuntimeAuthorManifest::Read(root_)),
       textureMaxSize_(textureMaxSize),textureLog_(textureLog) {
    directory_.mod=manifest_.id;
    auto& meshResources=meshResources_;std::set<std::string> effectFiles;
    std::map<std::string,EiemAuthorResourceMetadata::Effect> decodedEffects;
    std::set<std::string> declaredShapeAnimations,declaredMaterialAnimations,declaredEffectAttachments;
    for(const auto& row:manifest_.resources){const auto& declaration=row.second;
      if(declaration.kind==1){
        D::MeshAsset mesh;mesh.file=declaration.path;mesh.part=row.first;mesh.skeleton=declaration.skeleton;
        meshResources.emplace(row.first,std::move(mesh));
      }else if(declaration.kind==2){
        D::MaterialEntry material;material.id=row.first;material.file=declaration.path;
        material.source=declaration.source;material.textures=declaration.textureBindings;
        directory_.materials.push_back(std::move(material));
      }else if(declaration.kind==3){
        D::TextureAsset texture;texture.id=row.first;texture.file=declaration.path;texture.ddsFile=declaration.dds;texture.source=declaration.source;
        directory_.textures.push_back(std::move(texture));
      }else if(declaration.type=="skeleton"){
        Require(declaration.kind==8,"format 3 Skeleton kind differs");
        directory_.skeletons.push_back({declaration.skeleton,declaration.path});
      }else if(declaration.type=="controls"){
        Require(declaration.kind==6,"format 3 Controls kind differs");
        if(manifest_.inlineControls)continue;
        auto file=std::make_shared<R::File>(AssetPath(root_,declaration.path),0);auto layout=AuthorLayout(file,6);
        auto metadata=EiemAuthorResourceFile::ReadMetadata(layout,[file](size_t at,unsigned char* out,size_t n){file->ReadAt(at,out,n);});
        directory_.runtime=EiemAuthorResourceMetadata::DecodeControls(metadata);
      }else if(declaration.type=="effect"){
        Require(declaration.kind==5,"format 3 Effect kind differs");
        Require(effectFiles.insert(declaration.path).second,"format 3 Effect file is declared more than once");
        auto file=std::make_shared<R::File>(AssetPath(root_,declaration.path),0);auto layout=AuthorLayout(file,5);
        auto effect=EiemAuthorResourceMetadata::DecodeEffect(AuthorMetadata(file,layout));
        Require(layout.payloadBytes==effect.bytes,"format 3 Effect resource extent differs");
        Require(effectPaths_.emplace(effect.file,declaration.path).second,"format 3 Effect source file is declared more than once");
        decodedEffects.emplace(row.first,std::move(effect));
      }else if(declaration.type=="effect-author"){
        Require(declaration.kind==7,"format 3 Effect author kind differs");
      }else if(declaration.type=="animation-clip"){
        Require(declaration.kind==10,"format 3 native Animation kind differs");
      }else if(declaration.type=="animation-samples"){
        Require(declaration.kind==9,"format 3 Animation sample kind differs");
      }else if(declaration.type=="audio"){
        Require(declaration.kind==11,"format 3 Audio kind differs");
      }else if(declaration.type=="actor-prefab"){
        Require(declaration.kind==12,"format 3 ActorPrefab bundle kind differs");
      }else if(declaration.type=="cloth-layers"){
        Require(declaration.kind==13,"format 3 ClothLayers kind differs");
        Require(clothLayerPaths_.emplace(declaration.skeleton,declaration.path).second,
                "duplicate cloth layers for one skeleton");
      }else if(declaration.type=="shape-animation"){
        Require(declaration.kind==6,"format 3 ShapeAnimation kind differs");
        declaredShapeAnimations.insert(row.first.substr(strlen("ShapeAnimation")));
      }else if(declaration.type=="material-animation"){
        Require(declaration.kind==6,"format 3 MaterialAnimation kind differs");
        declaredMaterialAnimations.insert(row.first.substr(strlen("MaterialAnimation")));
      }else if(declaration.type=="effect-attachment"){
        Require(declaration.kind==6,"format 3 EffectAttachment kind differs");
        declaredEffectAttachments.insert(row.first.substr(strlen("EffectAttachment")));
      }else if(declaration.type=="physics"){
        D::Auxiliary auxiliary;auxiliary.id=row.first;auxiliary.file=declaration.path;auxiliary.kind=5;
        for(const auto& target:manifest_.targets)
          if(std::find(declaration.targetRules.begin(),declaration.targetRules.end(),target.rule)!=declaration.targetRules.end())
            auxiliary.targets.insert(target.source);
        directory_.auxiliary.push_back(std::move(auxiliary));
      }else if(declaration.kind>=4){
        throw std::runtime_error("unsupported format 3 runtime resource type: "+declaration.id);
      }
    }
    if(manifest_.inlineControls){
      directory_.runtime=EiemAuthorControlsIni::Read(manifest_.sections,
        [&](const std::string& id){
          auto declaration=manifest_.resources.find(id);Require(declaration!=manifest_.resources.end()&&declaration->second.type=="animation-samples",
            "INI Animation sample resource is unresolved: "+id);
          return ReadAnimationSamples(AssetPath(root_,declaration->second.path));
        },
        [&](const std::string& id){
          if(auto cached=decodedEffects.find(id);cached!=decodedEffects.end())return cached->second;
          auto declaration=manifest_.resources.find(id);Require(declaration!=manifest_.resources.end()&&declaration->second.type=="effect",
            "INI Effect bundle resource is unresolved: "+id);
          auto file=std::make_shared<R::File>(AssetPath(root_,declaration->second.path),0);auto layout=AuthorLayout(file,5);
          auto effect=EiemAuthorResourceMetadata::DecodeEffect(AuthorMetadata(file,layout));
          Require(layout.payloadBytes==effect.bytes,"native Effect resource extent differs");return effect;
        },
        [&](const std::string& id){
          auto declaration=manifest_.resources.find(id);Require(declaration!=manifest_.resources.end()&&declaration->second.type=="animation-samples","INI Animation sample resource is unresolved: "+id);
          const auto& relative=declaration->second.path;auto prior=animationSamples_.find(relative);if(prior!=animationSamples_.end())return std::shared_ptr<const EiemAnimationSamples::Source>(prior->second);
          auto source=std::make_shared<EiemAnimationSamples::Source>();if(!manifest_.functional)source->activity=animationActivity_;
          D::Relative(relative);
          auto candidate=root_/std::filesystem::u8path(relative);
          const DWORD attr=GetFileAttributesW(candidate.c_str());
          std::string stamp;
          if(attr!=INVALID_FILE_ATTRIBUTES&&!(attr&FILE_ATTRIBUTE_DIRECTORY)){
            auto path=AssetPathFast(root_,relative,&verifiedDirs_);
            R::File file(path,0);
            Require(file.Size()<=AnimationSampleLimit,"Animation sample file exceeds 64 MiB");
            stamp=EiemDemandGenerationDiff::FileFingerprintHandle(file.NativeHandle(),relative);
            Bytes prefix(std::min(file.Size(),EiemAuthorControlsIni::AnimationBindingHeader));
            file.ReadAt(0,prefix.data(),prefix.size());
            if(EiemAuthorControlsIni::HasAnimationBindings(prefix)){
              auto size=EiemAuthorControlsIni::AnimationBindingBytes(prefix);
              Require(size<file.Size()-prefix.size(),"animation binding extent differs");
              prefix.resize(EiemAuthorControlsIni::AnimationBindingHeader+size);
              file.ReadAt(EiemAuthorControlsIni::AnimationBindingHeader,prefix.data()+EiemAuthorControlsIni::AnimationBindingHeader,size);
              source->bindings=EiemAuthorControlsIni::DecodeAnimationBindings(prefix);
            }
            file.VerifyStable();
            Require(EiemDemandGenerationDiff::FileFingerprintHandle(file.NativeHandle(),relative)==stamp,"Animation samples changed during binding inspection");
          }
          fileStamps_.emplace(relative,stamp);
          source->identity=relative+"\n"+stamp;auto root=root_;
          source->read=[root,relative,stamp,bindings=source->bindings](){auto decoded=ReadAnimationSamples(AssetPath(root,relative),stamp);
            Require(decoded.bindings==bindings,"animation binding metadata changed before F10");return decoded;};
          animationSamples_.emplace(relative,source);return std::shared_ptr<const EiemAnimationSamples::Source>(source);
        },
        [&](const std::string& id){
          auto declaration=manifest_.resources.find(id);Require(declaration!=manifest_.resources.end()&&declaration->second.type=="audio","INI Audio resource is unresolved: "+id);
          auto path=AssetPathFast(root_,declaration->second.path,&verifiedDirs_);
          WIN32_FILE_ATTRIBUTE_DATA fad{};
          Require(GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&fad)&&!(fad.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&
            ((uint64_t(fad.nFileSizeHigh)<<32)|fad.nFileSizeLow)<=256ull*1024*1024,"INI Audio file missing or exceeds 256 MiB: "+id);
          auto stamp=EiemDemandGenerationDiff::FileFingerprint(path);
          fileStamps_.try_emplace(declaration->second.path,stamp);
          return std::make_pair(std::move(path),std::move(stamp));
        });
      for(const auto& row:directory_.runtime.animations){const auto& clip=row.second;
        if(!clip.sampleSource)continue; // Native-only Clip has no numeric sample file.
        auto source=std::const_pointer_cast<EiemAnimationSamples::Source>(clip.sampleSource);
        auto descriptor=clip;descriptor.sampleSource.reset();auto controls=directory_.runtime.controls;
        source->validate.push_back([descriptor,controls](const auto& data){ValidateShapeAnimationSamples(descriptor,controls,&data);});
      }
    }
    for(auto& attachment:directory_.runtime.effects){
      auto native=std::make_shared<EiemEffectNative::Manifest>(*attachment.second.native);
      for(auto& bundle:native->bundles){auto moved=effectPaths_.find(bundle.file);if(moved!=effectPaths_.end())bundle.file=moved->second;}
      attachment.second.native=std::move(native);
    }
    std::set<std::string> expectedShapeAnimations,expectedEffectFiles;
    for(const auto& animation:directory_.runtime.animations)
      if(!directory_.runtime.materialAnimations.count(animation.first))expectedShapeAnimations.insert(animation.first);
    if(!manifest_.inlineControls){
      Require(declaredShapeAnimations==expectedShapeAnimations,"format 3 ShapeAnimation declarations differ from Controls resource");
      Require(declaredMaterialAnimations==directory_.runtime.materialAnimations,"format 3 MaterialAnimation declarations differ from Controls resource");
    }
    std::set<std::string> expectedEffectAttachments;
    for(const auto& effect:directory_.runtime.effects){
      expectedEffectAttachments.insert(effect.first);
      for(const auto& input:effect.second.native->bundles)expectedEffectFiles.insert(input.file);
    }
    if(!manifest_.inlineControls)Require(declaredEffectAttachments==expectedEffectAttachments,"format 3 EffectAttachment declarations differ from Controls resource");
    Require(effectFiles==expectedEffectFiles,"format 3 Effect resources differ from Controls resource bundle inputs");
    // Immutable controls need channel descriptors and bone-mounted effects
    // need the ordered owner palette before publication. Request-local native
    // compositions cannot fill these declarations later. Read only metadata
    // for those dependencies; Mesh geometry and native inputs stay lazy.
    std::map<std::string,std::string> controlMeshResources;
    for(const auto& state:directory_.runtime.parts)if(!state.second.shapes.empty()){
      auto part=manifest_.parts.find(state.first);
      Require(part!=manifest_.parts.end(),"shape-controlled Part is absent from the author manifest");
      controlMeshResources.emplace(part->second.mesh,state.first);
    }
    for(const auto& row:directory_.runtime.effects){const auto& effect=row.second;
      if(effect.part.empty())continue;
      auto part=manifest_.parts.find(effect.part);
      Require(part!=manifest_.parts.end(),"effect owner Part is absent from the author manifest");
      if(!effect.bone.empty())controlMeshResources.emplace(part->second.mesh,effect.part);
    }
    for(const auto& row:controlMeshResources){
      auto mesh=meshResources.find(row.first);
      Require(mesh!=meshResources.end(),"control-dependent Mesh resource is absent from the author manifest");
      auto snapshot=ReadMeshMetadata(root_,mesh->second,row.second);
      auto described=snapshot.declaration;
      mesh->second.vertices=described.vertices;
      mesh->second.indices=described.indices;
      mesh->second.bones=std::move(described.bones);
      mesh->second.shapes=std::move(described.shapes);
      observedMeshMeta_[mesh->second.file]={
          uint32_t(mesh->second.vertices),
          uint32_t(mesh->second.shapes.size())};
      Require(meshSnapshots_.emplace(mesh->second.file,std::move(snapshot)).second,
              "control-dependent Mesh resource file is duplicated");
    }
    for(const auto& state:directory_.runtime.parts)if(!state.second.shapes.empty()){
      const auto& part=manifest_.parts.at(state.first);
      const auto& channels=meshResources.at(part.mesh).shapes;
      for(const auto& binding:state.second.shapes)
        Require(std::find(channels.begin(),channels.end(),binding.first)!=channels.end(),
          "shape control channel is absent from its Mesh metadata: "+state.first+"/"+binding.first);
    }
    for(const auto& row:manifest_.parts){if(row.second.mesh.empty())continue;auto mesh=meshResources.find(row.second.mesh);
      Require(mesh!=meshResources.end(),"format 3 Part Mesh metadata is absent");auto part=mesh->second;
      part.part=row.first;part.material=row.second.material;part.materialSlot=row.second.materialSlot;directory_.meshes.push_back(std::move(part));}
    std::map<std::string,D::ReplaceRule> rules;
    for(const auto& target:manifest_.targets){auto& rule=rules[target.rule];rule.id=target.rule;rule.targets.emplace(target.lod,target.source);
      rule.parts=target.partIds;rule.skip=target.skip;}
    for(auto& row:rules)directory_.rules.push_back(std::move(row.second));
    for(size_t i=0;i<directory_.meshes.size();++i)parts_.emplace(directory_.meshes[i].part,i);
    // Preserve separate native Texture2Ds when the game template or sampler
    // differs. INI aliases with identical inputs can share one lazy lease.
    std::map<std::tuple<std::string,Identity,bool,bool,unsigned,unsigned,unsigned,double>,std::string> textureInputs;
    for(size_t i=0;i<directory_.textures.size();++i){
      const auto& entry=directory_.textures[i];
      textureIds_.emplace(entry.id,i);
      if(entry.ddsFile.empty()||!entry.file.empty())continue;
      const auto& sampler=manifest_.resources.at(entry.id).textureSettings;
      auto [canonical,inserted]=textureInputs.try_emplace(
        std::make_tuple(entry.ddsFile,entry.source,sampler.hasLinear,sampler.linear,sampler.filter,
          sampler.wrap,sampler.aniso,sampler.mipBias),entry.id);
      if(!inserted)textureAliases_.emplace(entry.id,canonical->second);
    }
    for(size_t i=0;i<directory_.materials.size();++i)materialIds_.emplace(directory_.materials[i].id,i);
    for(size_t i=0;i<directory_.skeletons.size();++i)skeletonIds_.emplace(directory_.skeletons[i].id,i);
  }
  void ShareAnimationActivity(const Catalog& previous){animationActivity_=previous.animationActivity_;
    if(!manifest_.functional)for(auto& row:animationSamples_)row.second->activity=animationActivity_;}
  void PrepareForReuse(){
    std::lock_guard<std::mutex> lock(mutex_);
    // Evict textures whose resolved View was borrowed from another Mod's shared
    // canonical DDS handle so a later F10 edit of that donor Mod cannot leave a
    // stale cross-Mod View cached in this reused Catalog.
    for(auto it=materials_.begin();it!=materials_.end();){
      bool hasBorrowed=false;
      for(const auto& [slot,tex]:it->second->textureAssets){
        if(tex&&tex->borrowedInput){hasBorrowed=true;break;}
      }
      if(hasBorrowed)it=materials_.erase(it);
      else ++it;
    }
    for(auto it=textures_.begin();it!=textures_.end();){
      if(it->second&&it->second->borrowedInput)it=textures_.erase(it);
      else ++it;
    }
    for(auto& row:animationSamples_){
      if(row.second)row.second->ClearFailure();
    }
  }
  void ReuseAnimationPayloads(const Catalog& previous){
    if(root_!=previous.root_)return;
    for(auto& row:animationSamples_){
      const auto stamp=fileStamps_.find(row.first);
      if(stamp==fileStamps_.end()||stamp->second.empty())continue;
      auto old=previous.animationSamples_.find(row.first);
      if(old!=previous.animationSamples_.end())row.second->ReusePayloadFrom(*old->second);
    }
  }
  std::shared_ptr<EiemAnimationSamples::Owner> AcquireAnimationOwner()const{return std::make_shared<EiemAnimationSamples::Owner>(animationActivity_);}
  size_t OpenAnimationSamples()const{size_t count=0;for(const auto& row:animationSamples_)count+=row.second->Loaded();return count;}
  const D::Directory& Directory()const{return directory_;}
  const auto& Parts()const{return manifest_.parts;}
  std::pair<Identity,std::string> MaterialSource(const std::string& id){
    const auto& resource=manifest_.resources.at(id);
    if(!resource.source.path.empty())return {resource.source,resource.sourcePrefab};
    std::lock_guard<std::mutex> lock(mutex_);
    if(auto found=materials_.find(id);found!=materials_.end())
      return {found->second->declaration.source,resource.sourcePrefab};
    CheckAssetFile(resource.path);
    auto file=std::make_shared<R::File>(AssetPath(root_,resource.path),0);
    auto layout=AuthorLayout(file,2);
    auto metadata=EiemAuthorResourceMetadata::DecodeMaterial(AuthorMetadata(file,layout));
    Require(metadata.id==id&&metadata.authorBytes==layout.payloadBytes,"native Material source metadata differs: "+id);
    file->VerifyStable();
    return {std::move(metadata.source),resource.sourcePrefab};
  }
  const std::filesystem::path& Root()const{return root_;}
  const EiemRuntimeAuthorManifest::Manifest& Manifest()const{return manifest_;}
  const EiemCustomGui::Declaration& CustomGui()const{return manifest_.customGui;}
  bool Functional()const{return manifest_.functional;}
  bool Standalone()const{return manifest_.standalone;}
  std::map<std::string,std::string> FileFingerprints()const {
    std::lock_guard<std::mutex> lock(mutex_);std::map<std::string,std::string> result;
    auto add=[&](const std::string& relative){
      if(relative.empty())return;
      if(auto prior=fileStamps_.find(relative);prior!=fileStamps_.end()&&!prior->second.empty()){
        result.emplace(relative,prior->second);
        return;
      }
      auto path=AssetPathFast(root_,relative,&verifiedDirs_);
      auto stamp=EiemDemandGenerationDiff::FileFingerprint(path);
      const auto prior=fileStamps_.try_emplace(relative,stamp).first;
      Require(prior->second==stamp,"author resource changed during declaration inspection: "+relative);
      result.emplace(relative,std::move(stamp));
    };
    add("mod.ini");
    add(manifest_.customGui.script);
    for(const auto& row:manifest_.resources){
      add(row.second.path);
      add(row.second.dds);
    }
    return result;
  }
  std::set<std::string> ControlOnlyFiles()const{
    std::set<std::string> result;
    if(!manifest_.customGui.script.empty())result.insert(manifest_.customGui.script);
    for(const auto& [id,resource]:manifest_.resources){
      // Runtime-streamed animation/audio/actor-prefab/cloth-layers resources are never baked into game prefabs.
      if((resource.kind==9||resource.kind==10||resource.kind==11||resource.kind==12||resource.kind==13)&&!resource.path.empty())
        result.insert(resource.path);
    }
    return result;
  }
  std::string ResourceDeclarations()const{
    std::string result="EFF_RESOURCE_DECLARATIONS/2\n";
    D::Writer normalized;
    normalized.N(manifest_.parts.size());
    for(const auto& [id,part]:manifest_.parts){
      normalized.S(id);normalized.S(part.mesh);normalized.S(part.material);normalized.N(part.materialSlot);
      normalized.N(part.additive);normalized.S(part.gameSkeleton);normalized.N(unsigned(part.materialScope));
      normalized.N(part.materialBindings.size());
      for(const auto& [mesh,materials]:part.materialBindings){
        normalized.S(mesh.path);normalized.S(mesh.asset);normalized.N(materials.size());
        for(const auto& material:materials){normalized.S(material.path);normalized.S(material.asset);}
      }
      normalized.N(part.sourceShapes.size());
      for(const auto& [channel,variable]:part.sourceShapes){normalized.S(channel);normalized.S(variable);}
      const auto runtimePart=directory_.runtime.parts.find(id);
      if(runtimePart!=directory_.runtime.parts.end()){
        normalized.N(runtimePart->second.shapes.size());
        for(const auto& [channel,variable]:runtimePart->second.shapes){normalized.S(channel);normalized.S(variable);}
      }else normalized.N(0);
    }
    std::map<std::pair<std::string,unsigned>,const EiemMeshTargetDirectory::Target*> targets;
    for(const auto& target:manifest_.targets)targets.emplace(std::make_pair(target.rule,target.lod),&target);
    normalized.N(targets.size());
    for(const auto& [key,target]:targets){
      normalized.S(key.first);normalized.N(key.second);normalized.S(target->source.path);
      normalized.S(target->source.asset);normalized.S(target->bundle);normalized.N(target->skip);
      normalized.Strings(target->partIds);
    }
    size_t bakedResourceCount=0;
    for(const auto& [id,resource]:manifest_.resources)
      if(resource.kind!=9&&resource.kind!=10&&resource.kind!=11&&resource.kind!=12&&resource.kind!=13)++bakedResourceCount;
    normalized.N(bakedResourceCount);
    for(const auto& [id,resource]:manifest_.resources){
      if(resource.kind==9||resource.kind==10||resource.kind==11||resource.kind==12||resource.kind==13)continue;
      normalized.S(id);normalized.N(resource.kind);
      if(resource.kind==3){
        const auto& sampler=resource.textureSettings;
        normalized.N(sampler.hasLinear);normalized.N(sampler.linear);normalized.N(sampler.filter);
        normalized.N(sampler.wrap);normalized.N(sampler.aniso);normalized.D(sampler.mipBias==0?0:sampler.mipBias);
      }
      if(resource.type=="physics"){
        const std::set<std::string> rules(resource.targetRules.begin(),resource.targetRules.end());
        normalized.Strings(std::vector<std::string>(rules.begin(),rules.end()));
        normalized.N(resource.targetBindings.size());
        for(const auto& [source,route]:resource.targetBindings){
          normalized.S(source.path);normalized.S(source.asset);normalized.S(route.first);normalized.N(route.second);
        }
      }
    }
    const auto digest=Sha(normalized.b.data(),normalized.b.size());
    result+=Hex(digest.data(),digest.size())+"\n";
    std::map<std::string,const Section*> sections;
    for(const auto& section:manifest_.sections)sections.emplace(section.id,&section);
    for(const auto& [id,section]:sections){
      if(id=="Constants"||Begins(id,"Hierarchy")||Begins(id,"Parameter")||Begins(id,"Action")||Begins(id,"Event")||EiemControlRenderRules::IsSection(id)||EiemControlRenderRules::IsRuleSection(id)||Begins(id,"Binding")||Begins(id,"UI")||Begins(id,"Control")||Begins(id,"ShapeControl")||Begins(id,"Key")||Begins(id,"Animation")||Begins(id,"Audio")||Begins(id,"MaterialTrack"))continue;
      if(manifest_.parts.count(id)||Begins(id,"SourceSlots")||targets.count({id,0}))continue;
      const auto resource=manifest_.resources.find(id);
      if(resource!=manifest_.resources.end()&&
         (resource->second.kind==9||resource->second.kind==10||resource->second.kind==11||resource->second.kind==12||resource->second.kind==13))continue;
      result+="["+id+"]\n";for(const auto& field:section->values){if(id=="Mod"&&(field.first=="key_switch_enabled"||field.first=="controls"||field.first=="script_version"||field.first=="assembly_version"||field.first=="name"||field.first=="label"||field.first=="author"||field.first=="category"||field.first=="description"||field.first=="version"||EiemCustomGui::Declaration::Field(field.first)))continue;
        if(resource!=manifest_.resources.end()&&resource->second.kind==3&&
            (field.first=="linear"||field.first=="filter"||field.first=="wrap"||field.first=="aniso"||field.first=="mip_bias"))continue;
        // Material templates are owned by their stamped resource file. The
        // optional legacy INI copy is checked when that file is first opened.
        if(resource!=manifest_.resources.end()&&resource->second.kind==2&&
            (field.first=="source.path"||field.first=="source.asset"))continue;
        if(resource!=manifest_.resources.end()&&resource->second.type=="physics"&&
            (field.first=="targets"||Begins(field.first,"bind.")))continue;
        result+=field.first+"="+field.second+"\n";}
    }
    // Source and target changes alter the prefab's serialized bone routes.
    // Axes, conditions and limits can use the control-only refresh path.
    if(auto program=directory_.runtime.program){
      std::set<std::tuple<std::string,std::string,std::string>> routes;
      for(const auto& rule:program->bonePoses)routes.emplace(rule.skeleton,rule.source,rule.target);
      for(const auto& [skeleton,source,target]:routes)
        result+="[BonePoseRoute]\nskeleton="+skeleton+"\nsource="+source+"\ntarget="+target+"\n";
    }
    if(textureMaxSize_&&std::any_of(manifest_.resources.begin(),manifest_.resources.end(),[](const auto& row){return !row.second.dds.empty();}))
      result+="DDS_MAX_SIZE="+std::to_string(textureMaxSize_)+"\n";
    return result;
  }
  void BindEffects(Package& package)const {
    for(auto& row:package.shapeAnimations)for(auto& output:row.second.nativeOutputs){
      auto path=AssetPath(root_,output.file);output.revision=EiemDemandGenerationDiff::FileFingerprint(path);auto stamp=output.revision;
      output.open=[path,stamp](){Require(EiemDemandGenerationDiff::FileFingerprint(path)==stamp,"native Animation file changed; reload Mod first");auto file=std::make_shared<R::File>(path,0);Require(file->Size()>=48&&file->Size()<=64*1024*1024,"native Animation file extent differs");file->Freeze();
        return std::make_shared<const EiemInputSpanView::View>(std::vector<EiemInputSpanView::Span>{{0,0,file->Size(),{}}},std::vector<size_t>{file->Size()},[file](size_t,size_t at,unsigned char* out,size_t n){file->ReadAt(at,out,n);});};
    }
    for(auto& row:package.effects){auto manifest=std::make_shared<EiemEffectNative::Manifest>(*row.second.native);
      manifest->authorRoot=root_.u8string();
      if(!manifest->authorResources.empty()){
        std::set<std::string> resources;
        std::function<void(const std::string&)> visit=[&](const auto& id){if(!resources.insert(id).second)return;
          auto found=manifest_.resources.find(id);Require(found!=manifest_.resources.end(),"effect author Resource is unresolved: "+id);
          if(found->second.kind==2)for(const auto& texture:found->second.textureBindings)visit(texture.second);};
        for(const auto& resource:manifest->authorResources){visit(resource.resource);const auto& declaration=manifest_.resources.at(resource.resource);
          Require((resource.type=="Material"&&declaration.kind==2)||(resource.type=="Mesh"&&declaration.kind==1)||
            ((resource.type=="Texture2D"||resource.type=="Texture")&&declaration.kind==3),"effect author Resource type differs: "+resource.resource);}
        D::Writer identity;identity.S(manifest->key);identity.S(manifest->authorRoot);
        for(const auto& id:resources){const auto& declaration=manifest_.resources.at(id);identity.S(id);identity.N(declaration.kind);
          if(!declaration.dds.empty()&&textureMaxSize_)identity.N(textureMaxSize_);
          if(declaration.kind!=2){identity.S(declaration.source.path);identity.S(declaration.source.asset);}
          for(const auto& path:{declaration.path,declaration.dds}){identity.S(path);if(!path.empty())identity.S(EiemDemandGenerationDiff::FileFingerprint(AssetPath(root_,path)));}
          identity.S(declaration.sourcePrefab);
          identity.N(declaration.textureSettings.hasLinear);identity.N(declaration.textureSettings.linear);identity.N(declaration.textureSettings.filter);
          identity.N(declaration.textureSettings.wrap);identity.N(declaration.textureSettings.aniso);identity.D(declaration.textureSettings.mipBias);
          for(const auto& binding:declaration.textureBindings){identity.S(binding.first);identity.S(binding.second);}}
        auto digest=Sha(identity.b.data(),identity.b.size());manifest->key=Hex(digest.data(),digest.size());
      }
      for(auto& input:manifest->bundles){auto root=root_;auto declaration=input;
        input.open=[root,declaration](){return OpenEffectInput(root,declaration);};
      }row.second.native=std::move(manifest);
    }
  }
  void PlanMeshRead(const std::string& part,MeshReadBatch& batch){
    std::lock_guard<std::mutex> lock(mutex_);
    if(batch.work_||batch.Full()||meshes_.count(part))return;
    const auto& d=meshResources_.at(manifest_.parts.at(part).mesh);
    if(meshInputs_.count(d.file))return;
    auto [it,added]=batch.items_[this].try_emplace(d.file);if(!added)return;
    // Bind to the current generation before dispatch and revalidate before
    // publishing. An overwritten file still requires F10.
    CheckAssetFile(d.file);
    auto& item=it->second;item.root=root_;item.declaration=d;
    auto snapshot=meshSnapshots_.find(d.file);
    if(snapshot!=meshSnapshots_.end())item.snapshot=snapshot->second;
    batch.order_.push_back(&item);
  }
  std::shared_ptr<const D::MeshAsset> StagedMetadata(const std::string& part)const{
    std::lock_guard<std::mutex> lock(mutex_);
    const auto& file=directory_.meshes.at(parts_.at(part)).file;
    auto it=stagedMetadata_.find(file);
    if(it==stagedMetadata_.end())return {};
    if(!meshInputs_.count(file))CheckAssetFile(file);
    return it->second;
  }
  std::shared_ptr<const Mesh> GetMesh(const std::string& part,MeshReadBatch* batch=nullptr) {
    std::lock_guard<std::mutex> lock(mutex_);auto found=meshes_.find(part);if(found!=meshes_.end())return found->second;
    const auto& declaration=directory_.meshes.at(parts_.at(part));
    const auto& id=manifest_.parts.at(part).mesh;auto source=GetMeshResourceLocked(id,batch);
    auto asset=std::make_shared<Mesh>(*source);asset->resourceOwner=source;
    asset->declaration.part=declaration.part;asset->declaration.material=declaration.material;
    asset->declaration.materialSlot=declaration.materialSlot;asset->declaration.skeleton=declaration.skeleton;
    meshes_.emplace(part,asset);return asset;
  }
  std::shared_ptr<const Mesh> GetMeshResource(const std::string& id){std::lock_guard<std::mutex> lock(mutex_);return GetMeshResourceLocked(id);}
  const EiemRuntimeAuthorManifest::Part& PartDeclaration(const std::string& id)const {
    return manifest_.parts.at(id);
  }
  std::vector<std::string> BonePalette(const std::string& part){
    std::lock_guard<std::mutex> lock(mutex_);
    const auto& declaration=directory_.meshes.at(parts_.at(part));
    auto loaded=meshInputs_.find(declaration.file);
    if(loaded!=meshInputs_.end())return loaded->second->declaration.bones;
    auto snapshot=meshSnapshots_.find(declaration.file);
    if(snapshot!=meshSnapshots_.end())return snapshot->second.declaration.bones;
    CheckAssetFile(declaration.file);
    auto meta=ReadMeshMetadata(root_,declaration,part);
    observedMeshMeta_[declaration.file]={
        uint32_t(meta.declaration.vertices),
        uint32_t(meta.declaration.shapes.size())};
    return meta.declaration.bones;
  }
  size_t OpenMeshes(){std::lock_guard<std::mutex> lock(mutex_);return meshes_.size();}
  std::shared_ptr<const EiemAuthorBoneAnimation::Skeleton> GetSkeleton(const std::string& id) {
    std::lock_guard<std::mutex> lock(mutex_);auto found=skeletons_.find(id);if(found!=skeletons_.end())return found->second;
    auto index=skeletonIds_.find(id);Require(index!=skeletonIds_.end(),"author Skeleton declaration is absent: "+id);
    const auto& declaration=directory_.skeletons.at(index->second);CheckAssetFile(declaration.file);
    auto file=std::make_shared<R::File>(AssetPath(root_,declaration.file),0);auto layout=AuthorLayout(file,8);
    auto metadata=EiemAuthorResourceMetadata::DecodeSkeleton(AuthorMetadata(file,layout));
    Require(metadata.id==id&&metadata.file==declaration.file&&metadata.bytes==layout.payloadBytes,
      "author Skeleton metadata differs from mod.ini");
    Bytes payload(metadata.bytes);file->ReadAt(layout.payloadOffset,payload.data(),payload.size());
    auto digest=Sha(payload.data(),payload.size());Require(Hex(digest.data(),digest.size())==metadata.hash,
      "author Skeleton payload checksum differs");
    auto skeleton=EiemAuthorBoneAnimation::DecodeSkeleton(payload.data(),payload.size());
    const auto& spec=manifest_.resources.at("Skeleton"+id);
    skeleton.mountBone=spec.mountBone;
    if(!skeleton.mountBone.empty())
      Require(std::none_of(skeleton.nodes.begin(),skeleton.nodes.end(),[](const auto& n){return n.source&&!n.path.empty();})&&
              std::any_of(skeleton.nodes.begin(),skeleton.nodes.end(),[](const auto& n){return !n.source;}),
              "mount_bone requires an independent authored Skeleton: "+id);
    auto retargets=spec.retargets;
    std::set<std::string> posePaths;
    if(auto program=directory_.runtime.program)for(const auto& rule:program->bonePoses)if(rule.skeleton==id){
      Require(retargets.emplace(rule.target,rule.source).second,
        rule.id+": pose and retarget both write bone: "+rule.target);
      posePaths.insert(rule.target);
    }
    EiemAuthorBoneAnimation::SetRetargets(skeleton,retargets);
    for(const auto& [node,mapping]:skeleton.retargets)
      if(posePaths.count(skeleton.nodes[node].path))skeleton.poseTargets.insert(node);
    for(const auto& animation:directory_.runtime.animations)for(const auto& track:animation.second.boneTracks)
      if(track.skeleton==id){
        Require(track.node==SIZE_MAX||(track.node<skeleton.nodes.size()&&skeleton.nodes[track.node].path==track.path),
          "author Animation Skeleton node identity differs: "+animation.first+"/"+track.path);
        Require(skeleton.paths.count(track.path),
          "author Animation bone path is absent from Skeleton: "+animation.first+"/"+track.path);
        Require(!retargets.count(track.path),"author Animation and pose/retarget both drive bone: "+track.path);
      }
    auto value=std::make_shared<const EiemAuthorBoneAnimation::Skeleton>(std::move(skeleton));
    file->VerifyStable();skeletons_.emplace(id,value);return value;
  }
  size_t OpenSkeletons(){std::lock_guard<std::mutex> lock(mutex_);return skeletons_.size();}
private:
  std::shared_ptr<const Texture> GetTextureLocked(const std::string& id,const TextureResolver& resolve={}) {
    const auto alias=textureAliases_.find(id);
    const auto& canonical=alias==textureAliases_.end()?id:alias->second;
    auto index=textureIds_.find(canonical);Require(index!=textureIds_.end(),"author Texture declaration is absent: "+id);
    const auto& entry=directory_.textures.at(index->second);const auto& key=entry.file.empty()?canonical:entry.file;
    auto found=textures_.find(key);std::shared_ptr<const Texture> asset;
    if(found!=textures_.end())asset=found->second;
    else{
      CheckAssetFile(entry.file);
      CheckAssetFile(entry.ddsFile);
      asset=OpenTexture(root_,entry,manifest_.resources.at(canonical).textureSettings,textureMaxSize_,textureLog_);
    }
    if(!asset->input&&!asset->id&&resolve)asset=resolve(*asset);
    textures_[key]=asset;return asset;
  }
public:
  std::shared_ptr<const Texture> GetTexture(const std::string& id,const TextureResolver& resolve={}) {
    std::lock_guard<std::mutex> lock(mutex_);return GetTextureLocked(id,resolve);
  }
  size_t OpenTextures(){std::lock_guard<std::mutex> lock(mutex_);return textures_.size();}
  // Zero-disk-I/O, non-blocking snapshot of Format 3 Mod loaded textures & meshes
  // for the Performance Attribution Center (uses try_to_lock so Unity main thread never stalls).
  bool CollectTelemetry(uint32_t& declaredTextures, uint32_t& loadedTextures,
                        uint32_t& maxDim, uint32_t& k4, uint32_t& k8,
                        uint32_t& nonStream, uint64_t& loadedVramBytes,
                        uint64_t& uniqueInstalledVramBytes, uint64_t& uniqueActiveVramBytes,
                        uint64_t& meshVerts, uint32_t& blendShapes,
                        uint32_t& uniqueMeshFiles,
                        std::unordered_set<std::string>* seenInstalledTexKeys = nullptr,
                        std::unordered_set<std::string>* seenActiveTexKeys = nullptr) const noexcept {
    declaredTextures = uint32_t(directory_.textures.size());
    loadedTextures = maxDim = k4 = k8 = nonStream = blendShapes = uniqueMeshFiles = 0;
    loadedVramBytes = uniqueInstalledVramBytes = uniqueActiveVramBytes = meshVerts = 0;
    std::unique_lock<std::mutex> lock(mutex_, std::try_to_lock);
    if (!lock.owns_lock()) return false;
    for (const auto& [k, tex] : textures_) {
      (void)k;
      // Skip game-owned placeholders and pre-warmed DDS descriptors whose native input was not built.
      if (!tex || tex->GameOwned() || !tex->input) continue;
      const auto& d = tex->replacement;
      if (d.width == 0 || d.height == 0) continue;
      ++loadedTextures;
      const uint32_t dim = std::max(d.width, d.height);
      if (dim > maxDim) maxDim = dim;
      if (dim >= 8192) ++k8;
      else if (dim >= 4096) ++k4;
      if (!tex->nativeMipStreaming && d.mips <= 1) ++nonStream;
      uint64_t texBytes = 0;
      if (d.bytes > 0) texBytes = uint64_t(d.bytes);
      else if (d.mips > 0) {
        try { texBytes = uint64_t(EiemDdsTexture::MipBytes(d.width, d.height, d.mips, d.format)); }
        catch (...) { texBytes = uint64_t(d.width) * uint64_t(d.height) * 4ULL / 3ULL; }
      }
      loadedVramBytes += texBytes;
      // Cross-Mod GPU VRAM deduplication: prefer CAB+PathID first because Build() hashes
      // sRGB/sampler/streaming/donor into distinct CAB/PathIDs for distinct GPU Texture2D objects;
      // fall back to contentHash or input View pointer only when CAB/PathID is absent.
      std::string dedupKey;
      if (!tex->cab.empty() && tex->id != 0) {
        dedupKey = "c:" + tex->cab + "#" + std::to_string(tex->id);
      } else if (!tex->contentHash.empty()) {
        dedupKey = "h:" + tex->contentHash;
      } else {
        char pbuf[32];
        std::snprintf(pbuf, sizeof(pbuf), "p:%p", static_cast<const void*>(tex->input.get()));
        dedupKey = pbuf;
      }
      if (!seenInstalledTexKeys || seenInstalledTexKeys->insert(dedupKey).second) {
        uniqueInstalledVramBytes += texBytes;
      }
      if (seenActiveTexKeys && seenActiveTexKeys->insert(dedupKey).second) {
        uniqueActiveVramBytes += texBytes;
      }
    }
    std::set<std::string> uniqueDeclaredFiles;
    for (const auto& [rid, m] : meshResources_) {
      (void)rid;
      if (!m.file.empty()) uniqueDeclaredFiles.insert(m.file);
    }
    uniqueMeshFiles = uint32_t(uniqueDeclaredFiles.size());

    std::set<std::string> countedMeshFiles;
    auto addMeshMeta = [&](const std::string& file, uint32_t verts, uint32_t shapes) {
      if (!file.empty() && !countedMeshFiles.insert(file).second) return;
      meshVerts += uint64_t(verts);
      blendShapes += shapes;
    };
    for (const auto& [file, meta] : observedMeshMeta_) addMeshMeta(file, meta.vertices, meta.blendShapes);
    for (const auto& [file, mesh] : meshInputs_) if (mesh) addMeshMeta(mesh->declaration.file, mesh->declaration.vertices, uint32_t(mesh->declaration.shapes.size()));
    for (const auto& [part, mesh] : meshes_) if (mesh) addMeshMeta(mesh->declaration.file, mesh->declaration.vertices, uint32_t(mesh->declaration.shapes.size()));
    for (const auto& [file, snap] : meshSnapshots_) addMeshMeta(snap.declaration.file, snap.declaration.vertices, uint32_t(snap.declaration.shapes.size()));
    for (const auto& m : directory_.meshes) if (m.vertices > 0 || !m.shapes.empty()) addMeshMeta(m.file, m.vertices, uint32_t(m.shapes.size()));
    return true;
  }
  std::shared_ptr<const Material> GetMaterial(const std::string& id,const TextureResolver& resolve={}) {
    std::lock_guard<std::mutex> lock(mutex_);auto found=materials_.find(id);
    if(found!=materials_.end()&&(!resolve||found->second->textures.size()==found->second->textureAssets.size()))return found->second;
    const auto& entry=directory_.materials.at(materialIds_.at(id));CheckAssetFile(entry.file);
    auto asset=OpenMaterial(root_,entry,manifest_.inlineControls);
    asset->sourcePrefab=manifest_.resources.at(id).sourcePrefab;
    for(const auto& binding:asset->declaration.textures){
      auto textureAsset=GetTextureLocked(binding.second,resolve);
      if(textureAsset->input||(textureAsset->GameOwned()&&textureAsset->id))asset->textures.emplace(binding.first,NativeReference{textureAsset->cab,textureAsset->id});
      asset->textureAssets.emplace(binding.first,std::move(textureAsset));}
    materials_[id]=asset;return asset;
  }
  // Best-effort zero-copy DDS descriptor pre-open for parallel cold SHA-256 pre-warming.
  // Caches opened zero-copy Texture handles in textures_ without parsing Material payloads twice.
  void CollectUnresolvedDdsTextures(const std::string& materialId,std::vector<std::shared_ptr<const Texture>>& out) {
    std::lock_guard<std::mutex> lock(mutex_);
    if(auto found=materials_.find(materialId);found!=materials_.end()&&
       found->second->textures.size()==found->second->textureAssets.size())return;
    auto res=manifest_.resources.find(materialId);
    if(res==manifest_.resources.end()||res->second.kind!=2)return;
    for(const auto& binding:res->second.textureBindings){
      try{
        auto tex=GetTextureLocked(binding.second,{});
        if(tex&&tex->dds&&!tex->input)out.push_back(std::move(tex));
      }catch(...){}
    }
  }
  size_t OpenMaterials(){std::lock_guard<std::mutex> lock(mutex_);return materials_.size();}
  bool HasPhysicsResources()const{
    for(const auto& row:manifest_.resources)
      if(row.second.type=="physics"||row.second.type=="actor-prefab")return true;
    return false;
  }
  bool HasClothLayers(const std::string& skeletonId)const{
    if(clothLayerPaths_.empty())return false;
    return clothLayerPaths_.count(skeletonId)!=0||clothLayerPaths_.count("")!=0;
  }
  std::shared_ptr<const EiemClothLayers::Document> GetClothLayers(const std::string& skeletonId){
    std::lock_guard<std::mutex> lock(mutex_);
    auto pit=clothLayerPaths_.find(skeletonId);
    if(pit==clothLayerPaths_.end())pit=clothLayerPaths_.find("");
    if(pit==clothLayerPaths_.end())return nullptr;
    const std::string& key=pit->first;
    if(auto cached=clothLayers_.find(key);cached!=clothLayers_.end()){
      Require(cached->second->skeletonId.empty()||cached->second->skeletonId==skeletonId,
              "cloth layer skeleton mismatch");
      return cached->second;
    }
    CheckAssetFile(pit->second);
    const auto bytes=EiemDirectory::Read(AssetPath(root_,pit->second));
    auto doc=std::make_shared<EiemClothLayers::Document>(EiemClothLayers::Decode(bytes.data(),bytes.size()));
    Require(doc->skeletonId.empty()||doc->skeletonId==skeletonId,"cloth layer skeleton mismatch");
    clothLayers_[key]=doc;
    return doc;
  }
  std::vector<std::shared_ptr<const Physics>> GetPhysics(const std::set<Identity>& targets) {
    std::vector<std::shared_ptr<const Physics>> result;std::lock_guard<std::mutex> lock(mutex_);
    for(const auto& row:manifest_.resources){const auto& declaration=row.second;if(declaration.type!="physics")continue;
      std::set<Identity> declaredTargets;bool relevant=false;
      for(const auto& target:manifest_.targets)if(std::find(declaration.targetRules.begin(),declaration.targetRules.end(),target.rule)!=declaration.targetRules.end()){
        declaredTargets.insert(target.source);relevant|=targets.count(target.source)!=0;}
      if(!relevant)continue;
      CheckAssetFile(declaration.path);
      if(auto cached=physics_.find(row.first);cached!=physics_.end()){
        if(!cached->second->document.groups.empty())result.push_back(cached->second);
        continue;
      }
      auto file=std::make_shared<R::File>(AssetPath(root_,declaration.path),0);auto layout=AuthorLayout(file,4);
      auto metadata=AuthorMetadata(file,layout);auto entry=EiemAuthorResourceMetadata::DecodeAuxiliary(metadata,4);
      D::Relative(entry.file);Require(entry.id==row.first&&!entry.file.empty()&&!entry.targets.empty()&&
        entry.bytes<=16*1024*1024&&entry.authorBytes>0&&AddSize(entry.bytes,entry.authorBytes)==layout.payloadBytes,
        "native/editable Physics resource declaration differs from mod.ini");
      auto found=physics_.find(entry.id);if(found==physics_.end()){
        auto bytes=std::make_shared<Bytes>(entry.bytes);file->ReadAt(layout.payloadOffset,bytes->data(),bytes->size());file->VerifyStable();auto hash=Sha(bytes->data(),bytes->size());Require(Hex(hash.data(),hash.size())==entry.hash,"native Physics content checksum differs");
        // The experimental envelope still describes all original targets,
        // including groups that are skipped by the runtime.
        std::set<Identity> actual;
        auto asset=std::make_shared<Physics>();asset->document=EiemPhysicsInput::DecodePayload(bytes,entry.file,declaration.skeleton,&actual);
        for(const auto& group:asset->document.groups)actual.insert(group.targets.begin(),group.targets.end());
        Require(actual.size()==entry.targets.size()&&std::equal(actual.begin(),actual.end(),entry.targets.begin(),[](const auto& a,const auto& b){return !(a<b)&&!(b<a);}),"native Physics target declaration differs");
        RebindPhysics(asset->document,actual,declaration,manifest_.targets);
        found=physics_.emplace(entry.id,std::move(asset)).first;
      }if(!found->second->document.groups.empty())result.push_back(found->second);
    }return result;
  }
  size_t OpenPhysics(){std::lock_guard<std::mutex> lock(mutex_);return physics_.size();}
  // Catalog is a reuse cache, never the lifetime owner of a retired input.
  // Active readers/views keep their own immutable leases; remove only entries
  // for which the cache is the last owner, including Material -> Texture edges.
  CacheCounts TrimUnusedAssetCaches(){std::lock_guard<std::mutex> lock(mutex_);CacheCounts counts;
    auto trim=[](auto& cache){size_t count=0;for(auto it=cache.begin();it!=cache.end();)if(it->second.use_count()==1){it=cache.erase(it);++count;}else ++it;return count;};
    counts.materials=trim(materials_);counts.meshes=trim(meshes_);trim(meshInputs_);
    for(auto it=meshSnapshots_.begin();it!=meshSnapshots_.end();){
      if(!meshInputs_.count(it->first)&&(!it->second.file||it->second.file.use_count()<=1))it=meshSnapshots_.erase(it);
      else ++it;
    }
    counts.textures=trim(textures_);counts.physics=trim(physics_);trim(skeletons_);return counts;}
  CacheCounts ClearAssetCaches(){std::lock_guard<std::mutex> lock(mutex_);CacheCounts counts{meshes_.size(),textures_.size(),materials_.size(),physics_.size()};
    meshes_.clear();meshInputs_.clear();stagedMetadata_.clear();stagedBytes_=0;textures_.clear();materials_.clear();physics_.clear();return counts;}
};
} // namespace EiemDemandAuthorResources

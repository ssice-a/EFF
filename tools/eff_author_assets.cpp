#include "../src/eiem_author_mesh_bundle.h"
#include "../src/eiem_author_texture_bundle.h"
#include "../src/eiem_file_identity.h"
#include "../src/eiem_author_resource_file.h"
#include "../src/eiem_author_resource_metadata.h"
#include "../src/eiem_native_random_access.h"
#include "../src/eiem_runtime_author_directory.h"
#include "../src/eiem_runtime_author_manifest.h"
#include "../src/eiem_author_controls_ini.h"
#include <chrono>
#ifdef EIEM_ANIMATION_ACL
#include "eff_author_animation_acl.h"
#endif

namespace AuthorAssets {
using namespace EiemNativeInput;
struct Template {std::string kind,cab,hash;int64_t id=0;std::filesystem::path file;};
struct Source {Bytes bytes;SerializedLayout layout;std::string hash;};
using Templates=std::map<Identity,Template>;
struct TypedReader {
 const unsigned char* data=nullptr;size_t size=0,at=0;
 void Need(size_t count){Require(at<=size&&count<=size-at,"typed author input is truncated");}
 uint64_t N(){Need(8);auto value=Le(data,size,at,8);at+=8;return value;}
 int64_t I64(){auto bits=N();int64_t value;memcpy(&value,&bits,sizeof(value));return value;}
 size_t Count(){auto field=at;auto value=N();Require(value<=100000&&value<=(size-at)/8,
  "typed author record count is invalid at byte "+std::to_string(field)+" value="+
  std::to_string(value)+" remaining="+std::to_string(size-at));return size_t(value);}
 size_t Index(){auto value=N();Require(value<=SIZE_MAX,"typed author index exceeds address space");return size_t(value);}
 std::string S(){auto count=N();Require(count<=SIZE_MAX,"typed author string extent overflow");Need(size_t(count));auto value=Text(data+at,size_t(count));at+=size_t(count);return value;}
 Bytes Blob(){auto count=N();Require(count<=SIZE_MAX,"typed author blob extent overflow");Need(size_t(count));Bytes value(data+at,data+at+size_t(count));at+=size_t(count);return value;}
 std::vector<std::string> Strings(){std::vector<std::string> result;auto count=Count();result.reserve(count);for(size_t i=0;i<count;++i)result.push_back(S());return result;}
 double D(){auto bits=N();double value;memcpy(&value,&bits,8);Require(std::isfinite(value),"typed author number is not finite");return value;}
};
struct TemplateRef {Identity identity;Template value;};
struct MeshInput {std::string part,meshId,file,material;Identity target;size_t templateIndex=0;Mesh mesh;Resource fields;Bytes author;};
struct TextureInput {std::string id,file;size_t templateIndex=0;};
inline std::vector<TemplateRef> ReadTemplates(TypedReader& reader){
 std::vector<TemplateRef> result;std::set<Identity> identities;auto count=reader.Count();result.reserve(count);
  for(size_t i=0;i<count;++i){TemplateRef row;row.value.kind=reader.S();row.identity={reader.S(),reader.S()};row.value.cab=reader.S();row.value.id=reader.I64();row.value.file=std::filesystem::u8path(reader.S());row.value.hash=reader.S();
  Require((row.value.kind=="Mesh"||row.value.kind=="Texture2D")&&!row.identity.path.empty()&&!row.identity.asset.empty()&&!row.value.cab.empty()&&row.value.id!=0&&row.value.file.is_absolute()&&DigestText(row.value.hash),"typed author template declaration differs");
  Require(identities.insert(row.identity).second,"typed author template identity duplicated");result.push_back(std::move(row));
 }return result;
}
inline Templates TemplateMap(const std::vector<TemplateRef>& rows){Templates result;for(const auto& row:rows)result.emplace(row.identity,row.value);return result;}
struct Sources {
 const Templates& templates;std::map<std::filesystem::path,Source> files;
 std::pair<const Template&,const Source&> Get(const Identity& identity,const char* kind){
  auto t=templates.find(identity);Require(t!=templates.end()&&t->second.kind==kind,"exact author template absent: "+identity.path+" / "+identity.asset);
  auto found=files.find(t->second.file);if(found==files.end()){
   auto before=FileStamp(t->second.file);Source file;file.bytes=Read(t->second.file);auto hash=Sha(file.bytes.data(),file.bytes.size());file.hash=Hex(hash.data(),hash.size());
   Require(SameStamp(before,FileStamp(t->second.file))&&file.hash==t->second.hash,"author template content changed");file.layout=ParseSerialized(file.bytes);found=files.emplace(t->second.file,std::move(file)).first;
  }Require(found->second.hash==t->second.hash,"shared template digest differs");
  auto classId=!strcmp(kind,"Mesh")?43u:28u;
  Require(EiemAuthorMeshBundle::TemplateIdentity(found->second.bytes,found->second.layout,t->second.cab,t->second.id,identity,classId),"author template asset is not its declared logical identity");
  return {t->second,found->second};
 }
};
inline void AddBlock(Resource& resource,const std::string& name,const Bytes& value){
 Require(!name.empty()&&resource.blocks.find(name)==resource.blocks.end(),"typed Mesh field is duplicated");
 Block block;block.offset=resource.bytes.size();block.size=value.size();resource.bytes.insert(resource.bytes.end(),value.begin(),value.end());resource.blocks.emplace(name,block);
}
inline Bytes EncodeStrings(const std::vector<std::string>& values){
 Require(values.size()<=UINT32_MAX,"typed Mesh binding count overflow");Bytes result(4);EndfieldInput::Put(result,0,values.size(),4);
 for(const auto& value:values){Require(!value.empty()&&value.size()<=UINT16_MAX,"typed Mesh binding string extent invalid");auto at=result.size();result.resize(at+2);EndfieldInput::Put(result,at,value.size(),2);result.insert(result.end(),value.begin(),value.end());}return result;
}
inline void Save(const std::filesystem::path& root,const std::string& relative,const Bytes& bytes){
 EiemRuntimeAuthorDirectory::Relative(relative);auto path=root/std::filesystem::u8path(relative);std::filesystem::create_directories(path.parent_path());
 std::ofstream out(path,std::ios::binary|std::ios::trunc);Require(bool(out),"typed author resource output open failed: "+relative);
 out.write((const char*)bytes.data(),std::streamsize(bytes.size()));Require(bool(out),"typed author resource output write failed: "+relative);
}
inline MeshInput ReadMesh(TypedReader& reader,const std::vector<TemplateRef>& templates){
 MeshInput row;row.part=reader.S();row.meshId=reader.S();row.file=reader.S();row.material=reader.S();row.target={reader.S(),reader.S()};row.templateIndex=reader.Index();
 Require(row.templateIndex<templates.size()&&templates[row.templateIndex].value.kind=="Mesh","typed Mesh template index invalid");
 row.mesh.resource=row.file;auto vertices=reader.N(),indices=reader.N();Require(vertices<=UINT_MAX&&indices<=UINT_MAX,"typed Mesh geometry extent overflow");row.mesh.vertices=unsigned(vertices);row.mesh.indices=unsigned(indices);row.mesh.bones=reader.Strings();row.mesh.shapes=reader.Strings();
 row.fields.kind=1;row.fields.type=std::array<unsigned char,16>{};auto fieldCount=reader.Count();Require(fieldCount>0,"typed Mesh has no native fields");
 for(size_t i=0;i<fieldCount;++i){auto name=reader.S();Require(name.empty()||name.front()!='@',"typed Mesh field collides with metadata");AddBlock(row.fields,name,reader.Blob());}
 Bytes geometry(8);EndfieldInput::Put(geometry,0,row.mesh.vertices,4);EndfieldInput::Put(geometry,4,row.mesh.indices,4);AddBlock(row.fields,"@geometry",geometry);
 AddBlock(row.fields,"@bones",EncodeStrings(row.mesh.bones));AddBlock(row.fields,"@shapes",EncodeStrings(row.mesh.shapes));row.author=reader.Blob();
 row.target.path=EiemDirectory::LogicalResourcePath(std::move(row.target.path));
 Require(Identifier(row.part)&&Begins(row.meshId,"Mesh")&&Identifier(row.meshId)&&
         (row.material.empty()||Identifier(row.material))&&!row.file.empty(),"typed Mesh identity differs");
 return row;
}
inline TextureInput ReadTexture(TypedReader& reader,const std::vector<TemplateRef>& templates){
 TextureInput row;row.id=reader.S();row.file=reader.S();row.templateIndex=reader.Index();
 Require(row.templateIndex<templates.size()&&templates[row.templateIndex].value.kind=="Texture2D",
         "typed Texture template index invalid");
 Require(Identifier(row.id)&&!row.file.empty(),"typed Texture identity/path differs");return row;
}
inline std::string Export(const unsigned char* data,size_t size,const std::filesystem::path& output){
 auto started=std::chrono::steady_clock::now();TypedReader reader{data,size};
 Require(reader.S()=="EFF_AUTHOR_TYPED_INPUT/1","typed author input signature/version differs");auto mod=reader.S();Require(Identifier(mod),"typed author Mod identity invalid");
 auto templates=ReadTemplates(reader);auto templateMap=TemplateMap(templates);Sources sources{templateMap};
 auto meshCount=reader.Count();std::set<std::string> outputFiles;std::vector<MeshInput> expectedMeshes;size_t nativeBytes=0;
 auto target=std::filesystem::weakly_canonical(output);Require(std::filesystem::is_directory(target),"typed author output directory must exist");
 for(size_t i=0;i<meshCount;++i){auto row=ReadMesh(reader,templates);Require(outputFiles.insert(row.file).second,"typed Mesh output path duplicated");const auto& templateIdentity=templates.at(row.templateIndex).identity;auto templateRow=sources.Get(templateIdentity,"Mesh");auto& source=templateRow.second.bytes;auto meshId=templateRow.first.id;
  row.fields.type=templateRow.second.layout.types.at(templateRow.second.layout.objects.at(meshId).type).hash;
  auto asset=EiemAuthorMeshBundle::Build(mod,row.part,row.material,row.target,source,templateRow.first.cab,meshId,row.fields,row.mesh,row.file,row.author,&templateIdentity);
  EiemRuntimeAuthorDirectory::MeshAsset entry;entry.part=row.part;entry.file=row.file;entry.path=row.target.path;entry.marker=asset.meshName;entry.material=row.material;entry.vertices=asset.vertices;entry.indices=asset.indices;entry.bones=row.mesh.bones;entry.shapes=row.mesh.shapes;entry.binding=std::move(asset.binding);entry.fields=std::move(asset.fields);entry.nativeBytes=asset.bytes.size();entry.authorBytes=row.author.size();
  auto nativeHash=Sha(asset.bytes.data(),asset.bytes.size());entry.hash=Hex(nativeHash.data(),nativeHash.size());auto authorHash=Sha(row.author.data(),row.author.size());entry.authorHash=Hex(authorHash.data(),authorHash.size());
  auto metadata=EiemAuthorResourceMetadata::EncodeMesh(entry);Bytes payload=std::move(asset.bytes);payload.insert(payload.end(),row.author.begin(),row.author.end());auto envelope=EiemAuthorResourceFile::Encode(1,metadata,payload);Save(target,row.file,envelope);nativeBytes+=envelope.size();expectedMeshes.push_back(std::move(row));
 }
 auto textureCount=reader.Count();
 std::vector<TextureInput> expectedTextures;
 for(size_t i=0;i<textureCount;++i){auto row=ReadTexture(reader,templates);Require(outputFiles.insert(row.file).second,"typed Texture output path duplicated");EiemRuntimeAuthorDirectory::Relative(row.file);
  const auto& templateRow=templates[row.templateIndex];auto templateSource=sources.Get(templateRow.identity,"Texture2D");
  auto asset=EiemAuthorTextureBundle::BuildScaffold(templateSource.second.bytes,templateRow.value.cab,
      templateRow.value.id,templateRow.identity.path,mod+"/"+row.file);
  EiemNativeRandomAccess::Reader native(asset.bytes.size(),[&asset](size_t at,unsigned char* out,size_t n){Require(at<=asset.bytes.size()&&n<=asset.bytes.size()-at,"typed Texture scaffold read exceeds output");memcpy(out,asset.bytes.data()+at,n);});
  Require(native.header.bytes==asset.bytes.size()&&native.directory.members.size()==1,
      "typed Texture scaffold does not match DLL native input extent/member contract");
  const auto& member=native.directory.members.front();auto layout=native.Layout(member);
  Require((member.flags&4)&&layout.externals.empty()&&layout.objects.size()==2,
      "typed Texture scaffold is not an isolated local asset");
  auto names=native.Assets(member,layout);
  auto expectedPath=templateRow.identity.path;
  std::transform(expectedPath.begin(),expectedPath.end(),expectedPath.begin(),
      [](unsigned char c){return char(std::tolower(c));});
  bool identityMatches=names.size()==1&&names.front().classId==28&&
      names.front().path==expectedPath&&names.front().asset==mod+"/"+row.file&&
      names.front().cab==member.name;
  if(!identityMatches){
    std::ostringstream detail;
    detail<<"typed Texture scaffold generated identity differs from DLL runtime contract"
      <<" expected={path:"<<expectedPath<<", asset:"<<mod<<"/"<<row.file
      <<", cab:"<<member.name<<", class:28} actual_count="<<names.size();
    if(!names.empty())detail<<" actual={path:"<<names.front().path<<", asset:"<<names.front().asset
      <<", cab:"<<names.front().cab<<", class:"<<names.front().classId<<"}";
    Require(false,detail.str());
  }
  auto envelope=EiemAuthorResourceFile::Encode(3,{},asset.bytes);Save(target,row.file,envelope);nativeBytes+=envelope.size();expectedTextures.push_back(std::move(row));
 }
 Require(reader.at==reader.size,"typed author input has trailing bytes");
 auto manifest=EiemRuntimeAuthorManifest::Read(target);Require(manifest.id==mod,"typed author final Format 3 manifest identity differs");
 for(const auto& row:expectedMeshes){auto mesh=manifest.resources.find(row.meshId);Require(mesh!=manifest.resources.end()&&mesh->second.kind==1&&mesh->second.path==row.file,"typed Mesh output differs from mod.ini: "+row.meshId);
  auto part=manifest.parts.find(row.part);Require(part!=manifest.parts.end()&&part->second.mesh==row.meshId&&part->second.material==row.material,"typed Mesh Part binding differs from mod.ini: "+row.part);
  Require(std::any_of(manifest.targets.begin(),manifest.targets.end(),[&](const auto& rule){return rule.source.path==row.target.path&&rule.source.asset==row.target.asset&&std::find(rule.partIds.begin(),rule.partIds.end(),row.part)!=rule.partIds.end();}),"typed Mesh target is not declared in mod.ini: "+row.target.path+" / "+row.target.asset);
 }
 for(const auto& row:expectedTextures){auto texture=manifest.resources.find(row.id);Require(texture!=manifest.resources.end()&&texture->second.kind==3&&texture->second.path==row.file&&!texture->second.dds.empty(),"typed Texture output differs from mod.ini: "+row.id);}
 auto elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();
 std::ostringstream report;report<<"AUTHOR-TYPED-FORMAT3 meshes="<<meshCount<<" textures="<<textureCount<<" nativeBytes="<<nativeBytes<<" templateFiles="<<sources.files.size()<<" milliseconds="<<elapsed;return report.str();
}
struct DeclaredControls {
 EiemVariables values;std::set<std::string> persistent;
 std::shared_ptr<EiemControlProgram::Program> program;
};
inline DeclaredControls CompileControls(const std::vector<EiemDirectory::Section>& sections,bool fullManifest=false){
 using namespace EiemDirectory;namespace P=EiemControlProgram;DeclaredControls result;std::set<std::string> clips,gameClockClips,cameraClips;
 bool hasAudio=false,hasCamera=false;
 std::map<std::string,const Section*> index;
 std::set<std::string> controlledVariables;
 for(const auto& s:sections){
  index.emplace(s.id,&s);
  if(s.id=="Constants")for(const auto& row:s.values){bool saved=Begins(row.first,"persist ");auto name=saved?row.first.substr(8):row.first;
   Require(EiemVariableName(name),"invalid constant");Require(result.values.emplace(name,P::Number(row.second)).second,"duplicate constant");if(saved)result.persistent.insert(name);}
  if(Begins(s.id,"Control")||Begins(s.id,"ShapeControl")){auto var=s.values.find("variable");if(var!=s.values.end())controlledVariables.insert(var->second);}
  if(Begins(s.id,"Animation")){
   const auto clipId=s.id.substr(strlen("Animation"));
   clips.insert(clipId);
   auto clock=s.values.find("clock");
   if(clock!=s.values.end()&&clock->second=="game")gameClockClips.insert(clipId);
   bool clipHasCamera=false;
   for(const auto& row:s.values)if(Begins(row.first,"camera.")){
    Require(row.first=="camera.transform"||row.first=="camera.fov"||row.first=="camera.near"||
            row.first=="camera.space"||row.first=="camera.height_ref"||
            row.first=="camera.height_scale_mode"||row.first=="camera.cuts"||
            row.first=="camera.curve",
            "unknown Animation camera field: "+row.first);
    clipHasCamera=true;
   }
   if(clipHasCamera){
    hasCamera=true;cameraClips.insert(clipId);
    const auto curveIt=s.values.find("camera.curve");
    const bool isCurve=(curveIt!=s.values.end()&&(curveIt->second=="1"||curveIt->second=="true"));
    if(isCurve){
     Require(s.values.count("samples")&&!s.values.count("camera.transform")&&
             !s.values.count("camera.fov")&&!s.values.count("camera.near"),
             "Animation camera.curve=1 uses native VMD curve payload without sampled channels");
    }else{
     Require(s.values.count("samples")&&s.values.count("camera.transform")&&s.values.count("camera.fov"),
             "Animation camera requires samples, camera.transform, and camera.fov");
     (void)Integer(s.values.at("camera.transform"));
     const auto fovCh=Integer(s.values.at("camera.fov"));
     if(s.values.count("camera.near")){
      const auto nearCh=Integer(s.values.at("camera.near"));
      Require(nearCh!=fovCh,"camera.near channel overlaps camera.fov");
     }
    }
    const auto spIt=s.values.find("camera.space");
    const std::string space=spIt==s.values.end()?std::string("stage"):spIt->second;
    Require(space=="stage"||space=="actor"||
            (Begins(space,"ActorSlot")&&space.size()>9&&Identifier(space)),
            "invalid camera.space (expected stage, actor, or ActorSlot*)");
    if(auto hrIt=s.values.find("camera.height_ref");hrIt!=s.values.end()){
     const double hr=Number(hrIt->second);
     Require(hr>0.0&&hr<10.0,"camera.height_ref must be within (0, 10)");
    }
    if(auto hmIt=s.values.find("camera.height_scale_mode");hmIt!=s.values.end()){
     Require(hmIt->second=="uniform"||hmIt->second=="y_only",
             "invalid camera.height_scale_mode (expected uniform or y_only)");
    }
    if(auto cutsIt=s.values.find("camera.cuts");cutsIt!=s.values.end()&&!cutsIt->second.empty()){
     uint32_t prev=0;bool any=false;
     for(const auto& token:Split(cutsIt->second)){
      const auto frame=Integer(token);
      Require(frame<=1000000u,"camera.cuts frame index exceeds range");
      Require(!any||uint32_t(frame)>prev,"camera.cuts must be strictly increasing");
      prev=uint32_t(frame);any=true;
     }
    }
   }
  }
  if(Begins(s.id,"Audio")){
   hasAudio=true;
   Require(s.id.size()>5&&Identifier(s.id),"invalid Audio section id: "+s.id);
   Keys(s,{"resource","duration"},{"label","volume","offset","loop","autoplay","mute_game_bgm","key"});
   Require(Number(s.values.at("duration"))>0.0,"Audio duration must be positive");
   if(auto volIt=s.values.find("volume");volIt!=s.values.end()){
    const double vol=Number(volIt->second);
    Require(vol>=0.0&&vol<=2.0,"Audio volume must be within 0..2");
   }
   if(auto offIt=s.values.find("offset");offIt!=s.values.end()){
    Require(std::abs(Number(offIt->second))<=3600.0,"Audio offset out of range");
   }
   if(auto it=s.values.find("loop");it!=s.values.end())(void)KeySwitchEnabled(it->second);
   if(auto it=s.values.find("autoplay");it!=s.values.end())(void)KeySwitchEnabled(it->second);
   if(auto it=s.values.find("mute_game_bgm");it!=s.values.end())(void)KeySwitchEnabled(it->second);
   if(auto it=s.values.find("key");it!=s.values.end()&&!it->second.empty()){
    EiemKeyChord chord{};
    Require(EiemParseKeyChord(it->second,&chord),"invalid Audio key chord");
   }
   clips.insert(s.id);
  }
 }
 if(fullManifest){
  for(const auto& s:sections)if(Begins(s.id,"Audio")){
   const auto& resId=s.values.at("resource");
   auto resIt=index.find(resId);
   Require(resIt!=index.end()&&resIt->second->values.count("type")&&resIt->second->values.at("type")=="audio",
           "Audio resource is unresolved: "+resId);
  }
 }
 result.program=P::Declare(sections,result.values,result.persistent);P::Compile(*result.program,sections,result.values,clips);
 if(hasAudio)Require(result.program&&result.program->scriptVersion>=3,"Audio requires script_version=3");
 if(hasCamera)Require(result.program&&result.program->scriptVersion>=3,"Camera animation requires script_version=3");
 for(const auto& row:result.program->parameters)if(!row.second.id.empty())controlledVariables.insert(row.first);
 for(const auto& [id,timeline]:result.program->timelines){
  size_t cameraMembers=0;
  for(const auto& member:timeline.clips){
   bool memberHasCamera=false;
   for(const auto& clip:result.program->PlaybackCandidates(member)){
    Require(!gameClockClips.count(clip),"["+id+"] Timeline cannot include clock=game Animation: "+clip);
    if(cameraClips.count(clip))memberHasCamera=true;
   }
   if(memberHasCamera)++cameraMembers;
  }
  Require(cameraMembers<=1,"["+id+"] Timeline can contain at most one camera Animation");
 }
 struct DriverKey {std::string material,property,kind,part;unsigned component=0;};
 std::vector<DriverKey> materialDrivers;
 for(const auto& b:result.program->bindings){
  if(b.sampled){
   Require(controlledVariables.count(b.variable),b.id+": sampled channel requires a control range");
   auto param=result.program->parameters.find(b.variable);
   if(param!=result.program->parameters.end())
    Require(!param->second.computed&&param->second.type==P::Type::Float,b.id+": sampled channel requires a writable float parameter");
  }
  if(Begins(b.target,"material.")){
   const std::string kind=b.target=="material.float"?"FLOAT":b.target=="material.color"?"COLOR":"VECTOR";
   for(const auto& existing:materialDrivers){
    if(existing.material==b.material&&existing.property==b.property&&
       (existing.part.empty()||b.part.empty()||existing.part==b.part))
     Require(existing.kind==kind&&existing.component!=b.component,b.id+": material channel already has a driver or uses a different type");
   }
   materialDrivers.push_back({b.material,b.property,kind,b.part,b.component});
  }
 }
 if(fullManifest){
  // Validate bone-mounted AttachEffect LOD bones consistency without opening payloads.
  for(const auto& s:sections){
   if(!Begins(s.id,"AttachEffect")&&!Begins(s.id,"EffectAttachment"))continue;
   auto bone=s.values.find("bone");
   if(bone==s.values.end()||bone->second.empty())continue;
   std::set<std::string> lodPrefixes;
   for(const auto& row:s.values)if(Begins(row.first,"lod.")){
    auto dot=row.first.find('.',4);
    if(dot!=row.first.npos&&dot>4)lodPrefixes.insert(row.first.substr(0,dot+1));
   }
   for(const auto& prefix:lodPrefixes){
    auto bones=s.values.find(prefix+"bones");
    Require(bones!=s.values.end()&&!bones->second.empty(),s.id+": effect LOD target/source bones differ ("+prefix+"bones missing)");
   }
  }
 }
 return result;
}
}

extern "C" __declspec(dllexport) unsigned __cdecl EFF_AuthorAssetsAbi(){return 3;}
extern "C" __declspec(dllexport) unsigned __cdecl EFF_ControlProgram_ScriptVersion(){return EiemControlProgram::ScriptVersion;}
#ifdef EIEM_ANIMATION_ACL
extern "C" __declspec(dllexport) int __cdecl EFF_AnimationAcl_Convert(
 const unsigned char* input,size_t size,float rate,unsigned char** output,size_t* extent,
 char* error,size_t errorCapacity) {
 try {
  using namespace EiemAnimationAcl;
  Require(input&&size&&size<=2*MaxValues*sizeof(float)+1024*1024&&output&&extent,
          "animation codec input extent differs");
  if(!rate)Require(size<=MaxFile,"ACL animation file exceeds 64 MiB");
  auto data=EiemAuthorControlsIni::DecodeSamples(Bytes(input,input+size));
  auto result=rate?AuthorAnimationAcl::Encode(data,rate):AuthorAnimationAcl::Raw32(data);
  auto owned=std::make_unique<unsigned char[]>(result.size());
  std::memcpy(owned.get(),result.data(),result.size());
  *extent=result.size();
  *output=owned.release();
  return 0;
 } catch(const std::exception& exception) {
  if(error&&errorCapacity) {
   const auto count=std::min(std::strlen(exception.what()),errorCapacity-1);
   std::memcpy(error,exception.what(),count);
   error[count]=0;
  }
  return 1;
 }
}

extern "C" __declspec(dllexport) void __cdecl EFF_AnimationAcl_Free(unsigned char* output) {
 delete[] output;
}
#endif
// The authoring side consumes the exact same control grammar as the runtime.
// This endpoint only parses text and never opens resource payloads.
extern "C" __declspec(dllexport) int __cdecl EFF_ControlProgram_Describe(
 const unsigned char* input,size_t size,char* response,size_t capacity){
 auto copy=[&](const std::string& value,int status){if(!response||!capacity)return 2;auto n=std::min(value.size(),capacity-1);memcpy(response,value.data(),n);response[n]=0;return n==value.size()?status:2;};
 try{using namespace EiemDirectory;Require(input&&size,"control source absent");auto sections=ParseIni(Bytes(input,input+size));auto declarations=AuthorAssets::CompileControls(sections);auto& values=declarations.values;auto& program=declarations.program;
  auto quote=[](const std::string& text){std::string out="\"";const char* hex="0123456789abcdef";for(unsigned char c:text){if(c=='"'||c=='\\'){out+='\\';out+=char(c);}else if(c<32){out+="\\u00";out+=hex[c>>4];out+=hex[c&15];}else out+=char(c);}return out+'"';};
  std::ostringstream out;out.precision(17);out<<"{\"parameters\":[";bool first=true;for(const auto& row:program->parameters){const auto& d=row.second;if(d.id.empty())continue;if(!first)out<<',';first=false;out<<"{\"variable\":"<<quote(row.first)<<",\"label\":"<<quote(d.label)<<",\"default\":"<<d.initial<<",\"min\":"<<d.minimum<<",\"max\":"<<d.maximum<<",\"public\":"<<(d.exposed?"true":"false")<<",\"persist\":"<<(d.persistent?"true":"false")<<",\"computed\":"<<(d.computed?"true":"false")<<'}';}
  out<<"],\"bindings\":[";first=true;for(const auto& b:program->bindings){if(!first)out<<',';first=false;out<<"{\"id\":"<<quote(b.id)<<",\"target\":"<<quote(b.target)<<",\"variable\":"<<quote(b.variable)<<",\"material\":"<<quote(b.material)<<",\"property\":"<<quote(b.property)<<",\"part\":"<<quote(b.part)<<",\"channel\":"<<quote(b.channel)<<",\"value\":"<<quote(b.source);
    if(b.sampled)out<<",\"sampled\":true";
    out<<'}';}
  out<<"],\"face_rules\":[";first=true;for(const auto& r:program->faceRules){if(!first)out<<',';first=false;out<<"{\"id\":"<<quote(r.id)<<",\"kind\":"<<quote(r.kind==EiemControlProgram::FaceRule::Kind::Expression?"expression":"control")<<",\"mode\":"<<quote(r.mode==EiemControlProgram::FaceRule::Mode::Replace?"replace":r.mode==EiemControlProgram::FaceRule::Mode::Additive?"additive":"override")<<",\"global\":"<<(r.global?"true":"false")<<",\"priority\":"<<r.priority;
    if(r.kind==EiemControlProgram::FaceRule::Kind::Expression)out<<",\"expression\":"<<quote(r.expression);
    else out<<",\"control\":"<<quote(r.control);
    out<<",\"characters\":[";bool firstChar=true;for(const auto& ch:r.characters){if(!firstChar)out<<',';firstChar=false;out<<quote(ch);}
    out<<"]}";}
  out<<"],\"rig_profiles\":[";first=true;for(const auto& rp:program->rigProfiles){if(!first)out<<',';first=false;out<<"{\"id\":"<<quote(rp.id)<<",\"name\":"<<quote(rp.name)<<",\"priority\":"<<rp.priority<<",\"when\":"<<quote(rp.whenText)<<'}';}
  out<<"],\"variants\":[";first=true;for(const auto& [vid,v]:program->variants){if(!first)out<<',';first=false;out<<"{\"id\":"<<quote(vid)<<",\"label\":"<<quote(v.label)<<",\"default\":"<<quote(v.defaultClip)<<",\"profiles\":{";bool fp=true;for(const auto& [pk,pv]:v.byProfile){if(!fp)out<<',';fp=false;out<<quote(pk)<<':'<<quote(pv);}out<<"}}";}
  out<<"],\"stages\":[";first=true;for(const auto& [sid,st]:program->stages){if(!first)out<<',';first=false;out<<"{\"id\":"<<quote(sid)<<",\"name\":"<<quote(st.name)<<",\"label\":"<<quote(st.label)<<",\"anchor\":"<<quote(st.anchor)<<",\"slots\":[";bool fs=true;for(const auto& sl:st.slots){if(!fs)out<<',';fs=false;out<<quote(sl);}out<<"]}";}
  out<<"],\"actor_slots\":[";first=true;for(const auto& [slid,sl]:program->actorSlots){if(!first)out<<',';first=false;out<<"{\"id\":"<<quote(slid)<<",\"name\":"<<quote(sl.name)<<",\"label\":"<<quote(sl.label)<<",\"default\":"<<quote(sl.defaultSource)<<"}";}
  out<<"],\"actor_prefabs\":[";first=true;for(const auto& [pid,ap]:program->actorPrefabs){if(!first)out<<',';first=false;out<<"{\"id\":"<<quote(pid)<<",\"name\":"<<quote(ap.name)<<",\"label\":"<<quote(ap.label)<<"}";}
  out<<"],\"stage_rules\":"<<program->stageRules.size()<<",\"contacts\":"<<program->contacts.size()
     <<",\"anchors\":"<<program->anchors.size()<<",\"colliders\":"<<program->colliders.size()
     <<",\"chain_drivers\":"<<program->chainDrivers.size()<<",\"actor_pools\":"<<program->actorPools.size()
     <<",\"timelines\":"<<program->timelines.size()<<",\"renderer_rules\":"<<program->rendererRules.size()
     <<",\"global_cloths\":"<<program->globalCloths.size()<<",\"global_bone_poses\":"<<program->globalBonePoses.size();
  out<<",\"defaults\":{";first=true;for(const auto& row:values){if(!first)out<<',';first=false;out<<quote(row.first)<<':'<<row.second;}out<<"},\"source\":{";first=true;for(const auto& row:program->rawSections){if(!first)out<<',';first=false;out<<quote(row.first)<<':'<<quote(row.second);}out<<"}}";return copy(out.str(),0);
 }catch(const std::exception& e){return copy(std::string("FAIL ")+e.what(),1);}
}
// Manager uses the current runtime's declaration grammar, without compiling
// Prefab consumers or opening/hashing any declared payload. Supplying the INI
// bytes also lets disabled installations be checked without renaming files.
extern "C" __declspec(dllexport) int __cdecl EFF_AuthorAssets_ValidateManifestW(
 const wchar_t* root,const unsigned char* input,size_t size,char* response,size_t capacity){
 auto copy=[&](const std::string& value,int status){if(!response||!capacity)return 2;auto n=std::min(value.size(),capacity-1);if(n)memcpy(response,value.data(),n);response[n]=0;return n==value.size()?status:2;};
 try{using namespace EiemDirectory;Require(root&&input&&size&&size<=16*1024*1024,"manifest validation input is absent or exceeds 16 MiB");
  auto canonicalRoot=std::filesystem::canonical(std::filesystem::path(root));auto sections=ParseIni(Bytes(input,input+size));auto manifest=EiemRuntimeAuthorManifest::Read(canonicalRoot,sections);
  if(manifest.inlineControls){
   auto controls=AuthorAssets::CompileControls(sections,true);
   const bool allowFunctions=controls.program&&controls.program->scriptVersion>=2;
   // Validate Parts' visible= and shape.*/source_shape.* bindings against the compiled defaults.
   for(const auto& section:sections){
    if(!manifest.parts.count(section.id))continue;
    if(const auto visible=section.values.find("visible");visible!=section.values.end()){
     std::string error;
     auto expression=EiemExpressionParser(visible->second,error,&controls.values,allowFunctions).Parse();
     Require(expression&&expression->Validate(controls.values,error),"invalid Part visibility: "+section.id+": "+error);
    }
    for(const auto& [k,val]:section.values){
     if(Begins(k,"shape.")||Begins(k,"source_shape.")){
      Require(EiemVariableName(val)&&controls.values.count(val),
              "invalid or undeclared Part shape variable: "+section.id+"."+k+"="+val);
     }
    }
   }
   // Validate Key*/Control*/ShapeControl*/MaterialTrack*/Animation* core field integrity.
   for(const auto& section:sections){
    if(Begins(section.id,"Control")||Begins(section.id,"ShapeControl")){
     auto varIt=section.values.find("variable"),minIt=section.values.find("min"),maxIt=section.values.find("max");
     Require(varIt!=section.values.end()&&controls.values.count(varIt->second)&&
             minIt!=section.values.end()&&maxIt!=section.values.end()&&
             Number(minIt->second)<Number(maxIt->second),
             "invalid Control/ShapeControl declaration: "+section.id);
    } else if(Begins(section.id,"Key")&&section.values.count("variable")){
     Require(controls.values.count(section.values.at("variable")),"Key variable undeclared: "+section.id);
     if(auto kIt=section.values.find("key");kIt!=section.values.end()&&!kIt->second.empty()){
      EiemKeyChord chord{};Require(EiemParseKeyChord(kIt->second,&chord),"invalid Key chord: "+section.id);
     }
    } else if(Begins(section.id,"MaterialTrack")){
     Require(section.values.count("material")&&section.values.count("property")&&section.values.count("variable")&&
             controls.values.count(section.values.at("variable")),
             "invalid MaterialTrack declaration: "+section.id);
    } else if(Begins(section.id,"Animation")){
     auto durIt=section.values.find("duration"),spdIt=section.values.find("speed"),svIt=section.values.find("speed_variable");
     Require(durIt!=section.values.end()&&Number(durIt->second)>0.0&&
             spdIt!=section.values.end()&&Number(spdIt->second)>0.0&&
             svIt!=section.values.end()&&controls.values.count(svIt->second),
             "invalid Animation timing/speed_variable: "+section.id);
    }
   }
  }
  std::set<std::string> checked;
  auto check=[&](const std::string& relative){if(relative.empty()||!checked.insert(relative).second)return;auto file=canonicalRoot/std::filesystem::u8path(relative);
   std::error_code error;auto resolved=std::filesystem::canonical(file,error);Require(!error,"declared resource is missing or inaccessible: "+relative);
   auto inside=resolved.lexically_relative(canonicalRoot);Require(!inside.empty()&&!inside.is_absolute()&&*inside.begin()!="..","declared resource escapes Mod: "+relative);
   Require(std::filesystem::is_regular_file(resolved),"declared resource is not a regular file: "+relative);};
  for(const auto& row:manifest.resources){check(row.second.path);check(row.second.dds);}
  return copy("FORMAT3-DECLARATIONS-VALID resources="+std::to_string(manifest.resources.size())+" files="+std::to_string(checked.size())+"; payload contents and current game logical matches are validated on demand; no files changed",0);
 }catch(const std::exception& error){return copy(std::string("FAIL ")+error.what(),1);}catch(...){return copy("FAIL unknown manifest validation error",1);}
}
extern "C" __declspec(dllexport) int __cdecl EFF_AuthorAssets_ExportTypedW(
 const unsigned char* input,size_t inputSize,const wchar_t* output,char* response,size_t responseCapacity){
 auto copy=[&](const std::string& value,int status){if(!response||!responseCapacity)return 2;auto count=std::min(value.size(),responseCapacity-1);if(count)memcpy(response,value.data(),count);response[count]=0;return count==value.size()?status:2;};
 try{EiemDirectory::Require(input&&inputSize&&output,"typed author writer received empty input or null output");EiemDirectory::Require(inputSize<=size_t(2)*1024*1024*1024,"typed author input exceeds 2 GiB");
  auto root=std::filesystem::weakly_canonical(std::filesystem::path(output));auto report=AuthorAssets::Export(input,inputSize,root);return copy(report,0);
 }catch(const std::exception& error){return copy(std::string("FAIL ")+error.what(),1);}catch(...){return copy("FAIL unknown typed author writer error",1);}
}

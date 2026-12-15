#pragma once
#include "eiem_author_resource_metadata.h"
#include "eiem_author_transform_hierarchy.h"
#ifdef EIEM_ANIMATION_ACL
#include "eiem_animation_acl.h"
#endif

// INI owns playback and attachment relationships. Animation resources carry
// their skeletal channel bindings alongside the sampled data.
namespace EiemAuthorControlsIni {
using namespace EiemDirectory;
namespace C=EiemAuthorControlMetadata;
namespace D=EiemRuntimeAuthorDirectory;
using Samples=EiemAnimationSamples::Data;
inline constexpr size_t AnimationBindingHeader=12;
inline constexpr size_t AnimationBindingLimit=4*1024*1024;
inline bool HasAnimationBindings(const Bytes& bytes){
  return bytes.size()>=8&&memcmp(bytes.data(),"EFFANM2\0",8)==0;
}
inline size_t AnimationBindingBytes(const Bytes& header){
  Require(header.size()>=AnimationBindingHeader&&HasAnimationBindings(header),"animation binding header truncated");
  auto size=Le(header,8,4);Require(size<=AnimationBindingLimit,"animation binding metadata exceeds limit");return size_t(size);
}
inline std::vector<EiemAnimationSamples::BoneBinding> DecodeAnimationBindings(const Bytes& bytes){
  auto size=AnimationBindingBytes(bytes);Require(size==bytes.size()-AnimationBindingHeader,"animation binding extent differs");
  Bytes metadata(bytes.begin()+AnimationBindingHeader,bytes.end());D::Reader reader{metadata};
  auto count=reader.Count();Require(count<=16384,"animation binding count exceeds limit");
  std::vector<EiemAnimationSamples::BoneBinding> result;std::set<size_t> channels;std::set<std::pair<std::string,std::string>> targets;
  for(size_t i=0;i<count;++i){EiemAnimationSamples::BoneBinding binding;binding.channel=reader.N();binding.node=reader.N();binding.skeleton=reader.S();binding.path=reader.S();
    Require(binding.node<16384&&!binding.skeleton.empty()&&!binding.path.empty()&&channels.insert(binding.channel).second&&targets.emplace(binding.skeleton,binding.path).second,"animation bone binding differs");result.push_back(std::move(binding));}
  Require(reader.p==metadata.size(),"animation binding trailing bytes");return result;
}
inline Samples DecodeSamples(const Bytes& bytes){
  if(HasAnimationBindings(bytes)){
    auto size=AnimationBindingBytes(bytes);Require(size<bytes.size()-AnimationBindingHeader,"animation binding extent differs");
    Bytes header(bytes.begin(),bytes.begin()+AnimationBindingHeader+size);
    auto bindings=DecodeAnimationBindings(header);
    Bytes payload(bytes.begin()+AnimationBindingHeader+size,bytes.end());Require(!HasAnimationBindings(payload),"nested animation binding headers are invalid");auto result=DecodeSamples(payload);
    result.bindings=std::move(bindings);return result;
  }
  D::Reader r{bytes};auto format=r.S();
#ifdef EIEM_ANIMATION_ACL
  if(format==EiemAnimationAcl::Format)return EiemAnimationAcl::Decode(r);
#endif
  if(format=="EFF_CAMERA_VMD_CURVES/1"){
    Samples result;
    EiemCameraAnimation::CurveData curve;
    curve.fps=float(r.D());
    curve.scale=float(r.D());
    curve.startFrame=float(r.D());
    curve.endFrame=float(r.D());
    const auto keyCount=r.N();
    Require(keyCount>=1&&keyCount<=1000000&&keyCount<=(bytes.size()-r.p)/61,"camera curve keyframe extent differs");
    curve.keys.resize(size_t(keyCount));
    auto readF32=[&]()->float{
      Require(bytes.size()-r.p>=4,"camera curve truncated");
      float v=0.f;std::memcpy(&v,bytes.data()+r.p,4);r.p+=4;
      Require(std::isfinite(v),"camera curve nonfinite float");
      return v;
    };
    for(auto& k:curve.keys){
      k.frame=readF32();
      k.target={readF32(),readF32(),readF32()};
      k.rot={readF32(),readF32(),readF32()};
      k.distance=readF32();
      k.fov=readF32();
      Require(bytes.size()-r.p>=25,"camera curve bezier truncated");
      std::memcpy(k.bezier.data(),bytes.data()+r.p,24);
      k.flags=bytes[r.p+24];
      r.p+=25;
    }
    Require(r.p==bytes.size(),"camera curve trailing bytes");
    EiemCameraAnimation::ValidateCurve(curve);
    result.cameraCurve=std::move(curve);
    return result;
  }
  Require(format=="EFF_ANIMATION_SAMPLES/1","animation samples structure differs");Samples result;
  auto scalar=[&](){auto v=r.D();Require(std::abs(v)<=FLT_MAX,"animation sample exceeds float");return float(v);};
  auto n=r.Count();for(size_t i=0;i<n;++i){auto count=r.Count();Require(count>=2&&count<=(bytes.size()-r.p)/8,"animation sample extent differs");
    std::vector<float> values;values.reserve(count);for(size_t j=0;j<count;++j)values.push_back(scalar());result.scalar.push_back(std::move(values));}
  n=r.Count();for(size_t i=0;i<n;++i){auto count=r.Count();Require(count>=2&&count<=(bytes.size()-r.p)/80,"bone sample extent differs");
    std::vector<std::array<float,10>> values(count);for(auto& sample:values)for(auto& value:sample)value=scalar();result.bone.push_back(std::move(values));}
  Require(r.p==bytes.size(),"animation samples trailing bytes");return result;
}
using ReadSamples=std::function<Samples(const std::string&)>;
using DeferSamples=std::function<std::shared_ptr<const EiemAnimationSamples::Source>(const std::string&)>;
using ReadEffect=std::function<EiemAuthorResourceMetadata::Effect(const std::string&)>;
using ResolveAudio=std::function<std::pair<std::filesystem::path,std::string>(const std::string&)>;
inline bool EffectRelationship(const Section& s){return s.values.count("effect")&&(Begins(s.id,"AttachEffect")||Begins(s.id,"ReplaceEffect"));}
inline std::vector<Section> ExpandEffects(const std::vector<Section>& source,const ReadEffect& readEffect){
  std::map<std::string,const Section*> index;for(const auto& s:source)Require(index.emplace(s.id,&s).second,"duplicate INI section");
  std::vector<Section> result;std::set<std::string> names;
  for(const auto& s:source){if(!EffectRelationship(s)){Require(names.insert(s.id).second,"duplicate INI section");result.push_back(s);continue;}
    auto resource=s.values.at("effect");auto found=index.find(resource);Require(found!=index.end()&&found->second->values.count("type")&&found->second->values.at("type")=="effect","effect relationship resource unresolved");
    auto described=readEffect(resource);Require(bool(described.layout),"effect resource native layout absent");const auto& layout=*described.layout;Section expanded;
    bool replace=Begins(s.id,"ReplaceEffect");expanded.id="EffectAttachment"+s.id.substr(strlen(replace?"ReplaceEffect":"AttachEffect"));auto& v=expanded.values;
    for(const auto& row:found->second->values)if(row.first=="bundles"||row.first=="author"||Begins(row.first,"game.")||Begins(row.first,"author."))v.emplace(row);
    if(!v.count("bundles"))v["bundles"]=resource;
    v["prefab"]=layout.prefab;v["root_name"]=layout.rootName;v["root"]=std::to_string(layout.root);v["particles"]=std::to_string(layout.particles);
    for(size_t kind=0;kind<2;++kind){const auto& rows=kind?layout.author:layout.game;auto prefix=kind?"author.":"game.";
      std::set<size_t> declared;for(const auto& field:v)if(Begins(field.first,prefix)){auto at=field.first.find('.',strlen(prefix));Require(at!=field.first.npos,"invalid effect resource binding");declared.insert(Integer(field.first.substr(strlen(prefix),at-strlen(prefix))));}
      Require(declared.size()==rows.size(),"effect binding declarations/layout differ");
      for(size_t i=0;i<rows.size();++i){Require(declared.count(i),"effect binding indices differ");const auto& row=rows[i];if(row.cab.empty())continue;auto p=std::string(prefix)+std::to_string(i)+".";
        v[p+"relocation_cab"]=row.cab;v[p+"relocation_id"]=std::to_string(row.id);
        for(size_t j=0;j<row.patches.size();++j){auto key=p+"patch."+std::to_string(j)+".";v[key+"bundle"]=std::to_string(row.patches[j].bundle);v[key+"offset"]=std::to_string(row.patches[j].offset);v[key+"kind"]=std::to_string(row.patches[j].kind);}}
    }
    Require(!s.values.count("mode")&&!s.values.count("bundles"),"use effect relationship syntax for assembly");
    for(const auto& row:s.values)if(row.first!="effect")v[row.first]=row.second;
    v["mode"]=replace?"replace_game_prefab":"attach_mesh";
    if(replace){Require(v.count("target.path"),"effect replacement logical path absent");v["target.prefab"]=v.at("target.path");v.erase("target.path");}
    Require(names.insert(expanded.id).second,"duplicate effect relationship");result.push_back(std::move(expanded));
  }
  return result;
}
inline C::State Read(const std::vector<Section>& inputSections,const ReadSamples& readSamples,const ReadEffect& readEffect,const DeferSamples& deferSamples={},const ResolveAudio& resolveAudio={}){
  const auto sections=ExpandEffects(inputSections,readEffect);
  C::State state;std::map<std::string,const Section*> index;
  for(const auto& section:sections)Require(index.emplace(section.id,&section).second,"duplicate control section");
  auto optional=[](const Settings& v,const char* key,const std::string& fallback=std::string{}){
    auto found=v.find(key);return found==v.end()?fallback:found->second;};
  auto boolean=[&](const Settings& v,const char* key,bool fallback){return v.count(key)?KeySwitchEnabled(v.at(key)):fallback;};
  auto transform=[&](const Settings& v,auto& node){
    auto vector=[&](const char* name,auto& out){if(!v.count(name))return;auto values=Split(v.at(name));Require(values.size()==out.size(),"author Transform dimensions differ");for(size_t i=0;i<values.size();++i){auto value=Number(values[i]);Require(std::abs(value)<=FLT_MAX,"author Transform overflow");out[i]=float(value);}};
    vector("position",node.position);vector("rotation",node.rotation);vector("scale",node.scale);
  };
  std::map<std::string,std::shared_ptr<const AuthorTransformHierarchy>> hierarchies;
  for(const auto& section:sections)if(Begins(section.id,"Hierarchy")){
    auto graph=std::make_shared<AuthorTransformHierarchy>();graph->id=section.id.substr(9);std::map<size_t,Settings> nodes;
    for(const auto& field:section.values)if(Begins(field.first,"node.")){auto at=field.first.find('.',5);Require(at!=field.first.npos,"invalid author Transform field");nodes[Integer(field.first.substr(5,at-5))].emplace(field.first.substr(at+1),field.second);}
    for(const auto& row:nodes){Require(row.first==graph->nodes.size(),"author Transform indices must be contiguous");AuthorTransformNode node;node.path=row.second.at("path");node.label=optional(row.second,"label",node.path);transform(row.second,node);graph->nodes.push_back(std::move(node));}
    EiemAuthorTransforms::Validate(*graph);auto graphId=graph->id;Require(hierarchies.emplace(std::move(graphId),std::move(graph)).second,"duplicate author Transform hierarchy");
  }
  for(const auto& section:sections){const auto& v=section.values;
    if(section.id=="Mod")state.keySwitchEnabled=boolean(v,"key_switch_enabled",true);
    else if(section.id=="Constants")for(const auto& row:v){bool persist=Begins(row.first,"persist ");auto name=persist?row.first.substr(8):row.first;
      Require(EiemVariableName(name)&&state.defaults.emplace(name,Number(row.second)).second,"invalid/duplicate INI state");if(persist)state.persistent.insert(name);}
  }
  auto program=EiemControlProgram::Declare(sections,state.defaults,state.persistent);
  for(const auto& section:sections){const auto& v=section.values;
    if(Begins(section.id,"Control")||Begins(section.id,"ShapeControl")){Keys(section,{"variable","label","min","max"});
      Require(state.controls.emplace(v.at("variable"),Control{v.at("label"),Number(v.at("min")),Number(v.at("max"))}).second,"duplicate INI control");
    }else if(Begins(section.id,"Key")){Keys(section,{"key","type"});Binding b;b.id=section.id;b.type=v.at("type");
      Require(EiemParseKeyChord(v.at("key"),&b.key),"unknown INI key chord");
      Require(b.type!="hold"||!EiemInputCode::Wheel(b.key.vk),"mouse wheel only supports press or cycle");b.label=optional(v,"label");if(v.count("speed"))b.speed=Number(v.at("speed"));
      size_t assignments=0;for(const auto& row:v)if(Begins(row.first,"$")){++assignments;b.variable=row.first;for(const auto& value:Split(row.second))b.values.push_back(Number(value));}
      Require(assignments==1,"INI key requires one state assignment");
      if(b.type=="cycle"){std::set<double> values(b.values.begin(),b.values.end());Require(values.size()>=2&&values.size()==b.values.size()&&state.defaults.count(b.variable)&&values.count(state.defaults.at(b.variable)),"INI cycle values/default differ");}
      else Require(b.values.size()==1,"INI press/hold requires one target");state.bindings.push_back(std::move(b));
    }else if(Begins(section.id,"Part")){C::PartState part;std::string error;
      part.visible=EiemExpressionParser(optional(v,"visible","1"),error,&state.defaults,program->scriptVersion>=2).Parse();Require(part.visible&&part.visible->Validate(state.defaults,error),"invalid INI visibility: "+section.id+": "+error);
      for(const auto& row:v)if(Begins(row.first,"shape.")){Require(row.first.size()>6,"empty shape binding");part.shapes.emplace(row.first.substr(6),row.second);}state.parts.emplace(section.id,std::move(part));
    }else if(Begins(section.id,"MaterialTrack")){Keys(section,{"variable","material","property","kind","component"});
      Require(state.materialTracks.emplace(v.at("variable"),MaterialTrack{v.at("material"),v.at("property"),v.at("kind"),Integer(v.at("component"))}).second,"duplicate INI material track");
    }
  }
  // Bindings can be copied to any section position; INI order is not a
  // dependency order for channel declarations and animation clips.
  for(const auto& section:sections)if(Begins(section.id,"Animation")){const auto& v=section.values;
      Keys(section,{"duration","speed_variable","speed","loop","autoplay"});
      ShapeAnimation clip;clip.id=section.id.substr(strlen("Animation"));Require(Identifier(clip.id),"invalid INI animation id");
      clip.label=optional(v,"label",clip.id);clip.duration=Number(v.at("duration"));clip.speed=Number(v.at("speed"));clip.speedVariable=v.at("speed_variable");
      clip.loop=boolean(v,"loop",true);clip.autoplay=boolean(v,"autoplay",false);if(v.count("key"))Require(EiemParseKeyChord(v.at("key"),&clip.key),"invalid INI animation key");
      const auto clock=optional(v,"clock","eff");
      Require(clock=="eff"||clock=="game"||clock=="clip","invalid Animation clock (expected eff, game or clip)");
      clip.gameClock=clock=="game";
      clip.clipClock=clock=="clip";
      std::map<size_t,Settings> outputs;
      for(const auto& field:v)if(Begins(field.first,"native.")){auto at=field.first.find('.',7);Require(at!=field.first.npos,"invalid native Animation output field");outputs[Integer(field.first.substr(7,at-7))].emplace(field.first.substr(at+1),field.second);}
      for(const auto& row:outputs){Require(row.first==clip.nativeOutputs.size(),"native Animation output indices must be contiguous");const auto& fields=row.second;auto graph=fields.at("hierarchy"),resource=fields.at("resource");Require(hierarchies.count(graph)&&index.count(resource)&&optional(index.at(resource)->values,"type")=="animation-clip","native Animation hierarchy/resource unresolved");auto path=index.at(resource)->values.at("path");EiemAuthorTransforms::Path(path);auto asset=LogicalResourcePath(fields.at("asset"));clip.nativeOutputs.push_back({graph,path,asset});}
      {std::set<std::string> targets;for(const auto& output:clip.nativeOutputs)Require(targets.insert(output.hierarchy).second,"duplicate native Animation hierarchy output");}
      Require(v.count("samples")||!clip.nativeOutputs.empty(),"Animation has no sample resource or native outputs");
      std::map<size_t,Settings> faces;
      for(const auto& field:v)if(Begins(field.first,"face.")){
        auto at=field.first.find('.',5);Require(at!=std::string::npos,"invalid facial channel binding");
        faces[Integer(field.first.substr(5,at-5))].emplace(field.first.substr(at+1),field.second);
      }
      Require(faces.empty()||v.count("samples"),"facial channels require sampled animation data");
      for(const auto& [channel,fields]:faces){
        Require(fields.size()==2&&fields.count("skeleton")&&fields.count("control")&&
                index.count("Skeleton"+fields.at("skeleton")),"facial channel Skeleton or control absent");
        clip.faceTracks.push_back({fields.at("skeleton"),fields.at("control"),{},channel});
      }
      {
        std::map<size_t,std::string> parentBones;
        for(const auto& field:v)if(Begins(field.first,"parent_bone.")){
          const auto idxStr=field.first.substr(12);
          Require(!idxStr.empty(),"invalid Animation parent_bone key: "+field.first);
          parentBones.emplace(Integer(idxStr),field.second);
        }
        if(!parentBones.empty()){
          Require(program->scriptVersion>=3,"Animation parent_bone schedule requires script_version=3");
          for(const auto& [idx,rawSpec]:parentBones){
            Require(idx==clip.parentBoneSchedule.size(),"Animation parent_bone indices must be contiguous");
            const auto colon=rawSpec.find(':');
            Require(colon!=std::string::npos,"invalid Animation parent_bone value (expected <time>:<bone>): "+rawSpec);
            const double t=Number(rawSpec.substr(0,colon));
            std::string bone=rawSpec.substr(colon+1);
            while(!bone.empty()&&std::isspace(static_cast<unsigned char>(bone.front())))bone.erase(bone.begin());
            while(!bone.empty()&&std::isspace(static_cast<unsigned char>(bone.back())))bone.pop_back();
            Require(std::isfinite(t)&&t>=0.0&&t<=clip.duration+1e-3&&bone.size()<=256,
                    "invalid Animation parent_bone timestamp or bone name: "+rawSpec);
            Require(clip.parentBoneSchedule.empty()||t>clip.parentBoneSchedule.back().time+1e-6,
                    "Animation parent_bone timestamps must be strictly increasing");
            clip.parentBoneSchedule.push_back({t,std::move(bone)});
          }
        }
      }
      bool hasCamera=false;
      for(const auto& row:v)if(Begins(row.first,"camera.")){
        Require(row.first=="camera.transform"||row.first=="camera.fov"||row.first=="camera.near"||
                row.first=="camera.space"||row.first=="camera.height_ref"||
                row.first=="camera.height_scale_mode"||row.first=="camera.cuts"||
                row.first=="camera.curve",
                "unknown Animation camera field: "+row.first);
        hasCamera=true;
      }
      if(hasCamera){
        Require(program->scriptVersion>=3,"Animation camera fields require script_version=3");
        EiemCameraAnimation::Track cam;
        cam.isCurve=boolean(v,"camera.curve",false);
        if(cam.isCurve){
          Require(v.count("samples")&&!v.count("camera.transform")&&!v.count("camera.fov")&&!v.count("camera.near"),
                  "Animation camera.curve=1 uses native VMD curve payload without sampled channels");
        }else{
          Require(v.count("samples")&&v.count("camera.transform")&&v.count("camera.fov"),
                  "Animation camera requires samples, camera.transform, and camera.fov");
          cam.transformChannel=Integer(v.at("camera.transform"));
          cam.fovChannel=Integer(v.at("camera.fov"));
          if(v.count("camera.near"))cam.nearChannel=Integer(v.at("camera.near"));
          Require(!faces.count(cam.fovChannel)&&(!cam.HasNear()||(cam.nearChannel!=cam.fovChannel&&!faces.count(cam.nearChannel))),
                  "camera scalar channel overlaps facial or duplicate camera channel");
        }
        cam.space=optional(v,"camera.space","stage");
        Require(cam.space=="stage"||cam.space=="actor"||
                (Begins(cam.space,"ActorSlot")&&cam.space.size()>9&&Identifier(cam.space)),
                "invalid camera.space (expected stage, actor, or ActorSlot*)");
        if(Begins(cam.space,"ActorSlot")&&!index.count(cam.space))
          program->externalActorSlots.insert(cam.space);
        if(v.count("camera.height_ref")){
          const double ref=Number(v.at("camera.height_ref"));
          Require(ref>0&&ref<10,"camera.height_ref must be positive");
          cam.heightRef=float(ref);
        }
        if(v.count("camera.height_scale_mode")){
          const auto modeStr=v.at("camera.height_scale_mode");
          Require(modeStr=="uniform"||modeStr=="y_only",
                  "invalid camera.height_scale_mode (expected uniform or y_only)");
          cam.heightScaleMode=(modeStr=="y_only")?EiemCameraAnimation::HeightScaleMode::YOnly
                                                 :EiemCameraAnimation::HeightScaleMode::Uniform;
        }
        if(v.count("camera.cuts")&&!v.at("camera.cuts").empty()){
          for(const auto& token:Split(v.at("camera.cuts"))){
            const auto frame=Integer(token);
            Require(frame<=1000000u,"camera.cuts frame index exceeds range");
            Require(cam.cutFrames.empty()||uint32_t(frame)>cam.cutFrames.back(),"camera.cuts must be strictly increasing");
            cam.cutFrames.push_back(uint32_t(frame));
          }
        }
        clip.camera=std::move(cam);
      }
      if(v.count("samples")&&deferSamples){
        clip.sampleSource=deferSamples(v.at("samples"));Require(bool(clip.sampleSource),"animation sample source absent");
        std::map<size_t,std::map<std::string,std::string>> bone,transformTracks;
        for(const auto& binding:clip.sampleSource->bindings){
          Require(index.count("Skeleton"+binding.skeleton),"animation bone Skeleton is unresolved");
          ShapeAnimation::BoneTrack track;track.skeleton=binding.skeleton;track.path=binding.path;track.channel=binding.channel;track.node=binding.node;clip.boneTracks.push_back(std::move(track));
        }
        for(const auto& field:v){
          if(Begins(field.first,"track.")){auto channel=Integer(field.first.substr(6));
            Require(!clip.camera||clip.camera->isCurve||(channel!=clip.camera->fovChannel&&(!clip.camera->HasNear()||channel!=clip.camera->nearChannel)),
                    "animation scalar channel overlaps camera channel");
            Require(clip.scalarChannels.emplace(field.second,channel).second&&clip.tracks.emplace(field.second,std::vector<float>{}).second,"animation scalar binding duplicated");
          }else if(Begins(field.first,"bone.")){auto end=field.first.find('.',5);Require(end!=field.first.npos,"animation Bone binding field differs");
            auto name=field.first.substr(end+1);Require(name=="skeleton"||name=="path","animation Bone binding property differs");
            bone[Integer(field.first.substr(5,end-5))].emplace(name,field.second);
          }else if(Begins(field.first,"transform.")){auto end=field.first.find('.',10);Require(end!=field.first.npos,"animation Transform binding field differs");
            auto name=field.first.substr(end+1);Require(name=="hierarchy"||name=="path","animation Transform binding property differs");
            transformTracks[Integer(field.first.substr(10,end-10))].emplace(name,field.second);
          }
        }
        for(const auto& row:bone){const auto& fields=row.second;Require(fields.count("skeleton")&&fields.count("path")&&index.count("Skeleton"+fields.at("skeleton"))&&!fields.at("path").empty(),"animation bone Skeleton/path is unresolved");
          Require(!clip.camera||row.first!=clip.camera->transformChannel,"animation bone channel overlaps camera.transform");
          Require(std::none_of(clip.boneTracks.begin(),clip.boneTracks.end(),[&](const auto& track){return track.channel==row.first;}),"animation bone binding declared twice");
          ShapeAnimation::BoneTrack track;track.skeleton=fields.at("skeleton");track.path=fields.at("path");track.channel=row.first;clip.boneTracks.push_back(std::move(track));}
        for(const auto& row:transformTracks){const auto& fields=row.second;Require(fields.count("hierarchy")&&fields.count("path")&&hierarchies.count(fields.at("hierarchy")),"animation author Transform hierarchy/path is unresolved");
          Require(!clip.camera||row.first!=clip.camera->transformChannel,"animation Transform channel overlaps camera.transform");
          const auto& graph=*hierarchies.at(fields.at("hierarchy"));Require(std::any_of(graph.nodes.begin(),graph.nodes.end(),[&](const auto& node){return node.path==fields.at("path");}),"animation author Transform path is unresolved");
          clip.transformTracks.push_back({fields.at("hierarchy"),fields.at("path"),{},row.first});}
      }else if(v.count("samples")){
      auto samples=readSamples(v.at("samples"));
      std::map<size_t,EiemAnimationSamples::BoneBinding> resourceBones;
      for(const auto& binding:samples.bindings)Require(resourceBones.emplace(binding.channel,binding).second,"duplicate animation bone binding");
      for(auto& face:clip.faceTracks){Require(face.channel<samples.scalar.size()&&!v.count("track."+std::to_string(face.channel)),"facial sample index differs");face.samples=std::move(samples.scalar[face.channel]);}
      if(clip.camera){
        if(clip.camera->isCurve){
          Require(samples.cameraCurve.has_value(),"camera.curve=1 requires EFF_CAMERA_VMD_CURVES/1 payload");
          clip.camera->curve=std::move(samples.cameraCurve);
        }else{
          Require(clip.camera->transformChannel<samples.bone.size()&&clip.camera->fovChannel<samples.scalar.size(),"camera sample index exceeds payload");
          Require(!clip.camera->HasNear()||clip.camera->nearChannel<samples.scalar.size(),"camera near-clip index exceeds payload");
          clip.camera->transforms=std::move(samples.bone[clip.camera->transformChannel]);
          clip.camera->fovs=std::move(samples.scalar[clip.camera->fovChannel]);
          if(clip.camera->HasNear())clip.camera->nears=std::move(samples.scalar[clip.camera->nearChannel]);
        }
      }
      for(size_t i=0;i<samples.scalar.size();++i){
        if(faces.count(i)||(clip.camera&&!clip.camera->isCurve&&(i==clip.camera->fovChannel||(clip.camera->HasNear()&&i==clip.camera->nearChannel))))continue;
        auto key="track."+std::to_string(i);Require(v.count(key),"animation scalar binding absent: "+key);
        Require(clip.tracks.emplace(v.at(key),std::move(samples.scalar[i])).second,"animation scalar binding duplicated");}
      for(size_t i=0;i<samples.bone.size();++i){
        if(clip.camera&&!clip.camera->isCurve&&i==clip.camera->transformChannel)continue;
        auto prefix="bone."+std::to_string(i)+".";
        auto transformPrefix="transform."+std::to_string(i)+".";
        if(resourceBones.count(i)){
          const auto& binding=resourceBones.at(i);Require(!v.count(prefix+"skeleton")&&!v.count(prefix+"path")&&!v.count(transformPrefix+"hierarchy")&&!v.count(transformPrefix+"path")&&index.count("Skeleton"+binding.skeleton),"animation bone binding differs");
          ShapeAnimation::BoneTrack track;track.skeleton=binding.skeleton;track.path=binding.path;track.channel=i;track.node=binding.node;track.samples=std::move(samples.bone[i]);clip.boneTracks.push_back(std::move(track));
        }else if(v.count(prefix+"skeleton")||v.count(prefix+"path")){
          Require(v.count(prefix+"skeleton")&&v.count(prefix+"path")&&!v.count(transformPrefix+"hierarchy")&&!v.count(transformPrefix+"path")&&
                  index.count("Skeleton"+v.at(prefix+"skeleton"))&&!v.at(prefix+"path").empty(),"animation bone Skeleton/path is unresolved");
          clip.boneTracks.push_back({v.at(prefix+"skeleton"),v.at(prefix+"path"),std::move(samples.bone[i])});
        }else{
          Require(v.count(transformPrefix+"hierarchy")&&v.count(transformPrefix+"path"),"animation transform binding absent");
          auto graph=hierarchies.find(v.at(transformPrefix+"hierarchy"));Require(graph!=hierarchies.end()&&std::any_of(graph->second->nodes.begin(),graph->second->nodes.end(),[&](const auto& node){return node.path==v.at(transformPrefix+"path");}),"animation author Transform hierarchy/path is unresolved");
          clip.transformTracks.push_back({v.at(transformPrefix+"hierarchy"),v.at(transformPrefix+"path"),std::move(samples.bone[i])});
        }}
      for(const auto& binding:resourceBones)Require(binding.first<samples.bone.size(),"animation bone index absent");
      for(const auto& row:v){if(Begins(row.first,"track."))Require(Integer(row.first.substr(6))<samples.scalar.size(),"animation scalar index absent");
        if(Begins(row.first,"bone.")){auto end=row.first.find('.',5);Require(end!=row.first.npos&&Integer(row.first.substr(5,end-5))<samples.bone.size(),"animation bone index absent");}
        if(Begins(row.first,"transform.")){auto end=row.first.find('.',10);Require(end!=row.first.npos&&Integer(row.first.substr(10,end-10))<samples.bone.size(),"animation Transform index absent");}}
      }
      for(const auto& output:clip.nativeOutputs)Require(std::none_of(clip.transformTracks.begin(),clip.transformTracks.end(),[&](const auto& track){return track.hierarchy==output.hierarchy;}),
          "Animation hierarchy cannot mix native Clip and sampled Transform outputs");
      if(clip.DrivesGameRig()){
        Require((!clip.boneTracks.empty()||!clip.faceTracks.empty()||!clip.tracks.empty())&&(!clip.gameClock||(clip.nativeOutputs.empty()&&clip.transformTracks.empty())),
                "game rig Animation requires sampled bone, facial, or shape tracks");
      }
      Require(state.animations.emplace(clip.id,std::move(clip)).second,"duplicate INI animation");
  }
  for(const auto& section:sections)if(Begins(section.id,"Audio")&&!Begins(section.id,"AudioBank")){const auto& v=section.values;
    Require(program->scriptVersion>=3,"Audio requires script_version=3");
    Keys(section,{"resource"},{"duration","label","volume","offset","loop","autoplay","mute_game_bgm","key",
      "channel","play_mode","pitch","pitch_jitter","fade_in","fade_out","cooldown","max_voices",
      "spatial","max_distance","duck_bgm","in_story","in_menu","scope"});
    ShapeAnimation clip;clip.id=section.id;Require(clip.id.size()>5&&Identifier(clip.id),"invalid INI audio id");
    clip.label=optional(v,"label",clip.id);
    ShapeAnimation::AudioTrack audio;
    if(v.count("duration")){
      clip.duration=Number(v.at("duration"));Require(clip.duration>0,"Audio duration must be positive");
      audio.explicitDuration=true;
    }else{
      clip.duration=0.0;
    }
    clip.speed=1.0;
    clip.loop=boolean(v,"loop",false);
    clip.autoplay=boolean(v,"autoplay",false);
    if(v.count("key"))Require(EiemParseKeyChord(v.at("key"),&clip.key),"invalid INI audio key");
    audio.resource=v.at("resource");
    const auto resIt=index.find(audio.resource);
    Require(resIt!=index.end()&&optional(resIt->second->values,"type")=="audio","Audio resource is unresolved: "+audio.resource);
    const double vol=v.count("volume")?Number(v.at("volume")):1.0;
    Require(vol>=0.0&&vol<=2.0,"Audio volume must be within 0..2");
    audio.volume=float(vol);
    audio.offset=v.count("offset")?Number(v.at("offset")):0.0;
    Require(std::abs(audio.offset)<=3600.0,"Audio offset out of range");
    audio.muteGameBgm=boolean(v,"mute_game_bgm",false);
    if(v.count("play_mode")){
      const auto pm=v.at("play_mode");
      if(pm=="sustain")audio.playMode=ShapeAnimation::AudioTrack::PlayMode::Sustain;
      else if(pm=="single")audio.playMode=ShapeAnimation::AudioTrack::PlayMode::Single;
      else if(pm=="oneshot")audio.playMode=ShapeAnimation::AudioTrack::PlayMode::OneShot;
      else Require(false,"Audio play_mode must be sustain, single or oneshot: "+pm);
    }
    if(v.count("channel")){
      audio.channel=v.at("channel");
      Require(audio.channel=="bgm"||audio.channel=="sfx"||audio.channel=="voice"||audio.channel=="timeline",
              "Audio channel must be bgm, sfx, voice or timeline: "+audio.channel);
      audio.explicitChannel=true;
    }else if(audio.playMode==ShapeAnimation::AudioTrack::PlayMode::OneShot){
      audio.channel="sfx";
    }
    if(v.count("pitch")){
      const double pVal=Number(v.at("pitch"));
      Require(pVal>=0.25&&pVal<=4.0,"Audio pitch must be within 0.25..4");
      audio.pitch=float(pVal);
    }
    if(v.count("pitch_jitter")){
      const double pj=Number(v.at("pitch_jitter"));
      Require(pj>=0.0&&pj<=0.5,"Audio pitch_jitter must be within 0..0.5");
      audio.pitchJitter=float(pj);
    }
    if(v.count("fade_in")){
      const double fi=Number(v.at("fade_in"));
      Require(fi>=0.0&&fi<=30.0,"Audio fade_in must be within 0..30");
      audio.fadeIn=float(fi);
    }
    if(v.count("fade_out")){
      const double fo=Number(v.at("fade_out"));
      Require(fo>=0.0&&fo<=30.0,"Audio fade_out must be within 0..30");
      audio.fadeOut=float(fo);
    }
    if(v.count("cooldown")){
      const double cd=Number(v.at("cooldown"));
      Require(cd>=0.0&&cd<=60.0,"Audio cooldown must be within 0..60");
      audio.cooldown=float(cd);
    }
    if(v.count("max_voices")){
      const auto mv=Integer(v.at("max_voices"));
      Require(mv>=1&&mv<=16,"Audio max_voices must be within 1..16");
      audio.maxVoices=uint8_t(mv);
    }
    if(v.count("spatial")){
      audio.spatial=v.at("spatial");
      Require(audio.spatial=="2d"||audio.spatial=="actor"||audio.spatial=="stage"||
              audio.spatial=="effect"||audio.spatial=="world",
              "Audio spatial must be 2d, actor, stage, effect or world: "+audio.spatial);
    }
    if(v.count("max_distance")){
      const double md=Number(v.at("max_distance"));
      Require(md>=2.0&&md<=100.0,"Audio max_distance must be within 2..100");
      audio.maxDistance=float(md);
    }
    if(v.count("duck_bgm")){
      const double db=Number(v.at("duck_bgm"));
      Require(db>=0.0&&db<=1.0,"Audio duck_bgm must be within 0..1");
      audio.duckBgm=float(db);
    }
    if(v.count("in_story")){
      const auto sp=v.at("in_story");
      if(sp=="allow")audio.inStory=ShapeAnimation::AudioTrack::StoryPolicy::Allow;
      else if(sp=="duck")audio.inStory=ShapeAnimation::AudioTrack::StoryPolicy::Duck;
      else if(sp=="pause")audio.inStory=ShapeAnimation::AudioTrack::StoryPolicy::Pause;
      else if(sp=="stop")audio.inStory=ShapeAnimation::AudioTrack::StoryPolicy::Stop;
      else Require(false,"Audio in_story must be allow, duck, pause or stop: "+sp);
    }
    if(v.count("in_menu")){
      const auto mp=v.at("in_menu");
      if(mp=="allow")audio.inMenu=ShapeAnimation::AudioTrack::MenuPolicy::Allow;
      else if(mp=="pause")audio.inMenu=ShapeAnimation::AudioTrack::MenuPolicy::Pause;
      else if(mp=="stop")audio.inMenu=ShapeAnimation::AudioTrack::MenuPolicy::Stop;
      else Require(false,"Audio in_menu must be allow, pause or stop: "+mp);
    }
    if(v.count("scope")){
      const auto sc=v.at("scope");
      Require(sc=="mod"||sc=="global","Audio scope must be mod or global: "+sc);
      if(sc=="global"){
        auto mod=index.find("Mod");
        Require(mod!=index.end()&&optional(mod->second->values,"type")=="logic",
                "global Audio requires a Mod with type=logic");
      }
      audio.global=(sc=="global");
    }
    if(resolveAudio){
      auto resolved=resolveAudio(audio.resource);
      audio.filePath=std::move(resolved.first);
      audio.fingerprint=std::move(resolved.second);
    }
    clip.audio=std::move(audio);
    Require(state.animations.emplace(clip.id,std::move(clip)).second,"duplicate INI audio/animation id: "+section.id);
  }
  for(const auto& section:sections)if(Begins(section.id,"EffectAttachment")){const auto& v=section.values;
    Keys(section,{"mode","variable","target.prefab","prefab","root_name","bundles","root","particles"});
    EffectAttachment effect;effect.id=section.id.substr(strlen("EffectAttachment"));effect.label=optional(v,"label",effect.id);effect.variable=v.at("variable");effect.autoplay=boolean(v,"autoplay",true);
    effect.part=optional(v,"part");effect.bone=optional(v,"bone");effect.targetPrefab=LogicalResourcePath(v.at("target.prefab"));
    if(v.count("hierarchy")){auto found=hierarchies.find(v.at("hierarchy"));Require(found!=hierarchies.end()&&v.count("node"),"effect author Transform hierarchy/node unresolved");effect.hierarchy=found->second;effect.node=v.at("node");Require(std::any_of(effect.hierarchy->nodes.begin(),effect.hierarchy->nodes.end(),[&](const auto& n){return n.path==effect.node;}),"effect author Transform node absent");}
    else Require(!v.count("node"),"effect author Transform node needs a hierarchy");
    effect.rendererPath=optional(v,"renderer");if(v.count("target.path"))effect.targetPath=LogicalResourcePath(v.at("target.path"));effect.targetAsset=optional(v,"target.asset");
    if(v.count("audio.spawn")){
      Require(program->scriptVersion>=3,"Effect audio.spawn requires script_version=3");
      effect.audioSpawn=v.at("audio.spawn");
    }
    if(v.count("audio.loop")){
      Require(program->scriptVersion>=3,"Effect audio.loop requires script_version=3");
      effect.audioLoop=v.at("audio.loop");
    }
    if(v.count("audio.stop")){
      Require(program->scriptVersion>=3,"Effect audio.stop requires script_version=3");
      effect.audioStop=v.at("audio.stop");
    }
    if(v.count("target_bones"))effect.targetBones=Split(v.at("target_bones"));
    std::map<size_t,Settings> lods;for(const auto& field:v)if(Begins(field.first,"lod.")){auto at=field.first.find('.',4);Require(at!=field.first.npos,"invalid effect LOD field");lods[Integer(field.first.substr(4,at-4))].emplace(field.first.substr(at+1),field.second);}
    std::set<std::string> rendererPaths{effect.rendererPath};
    for(const auto& row:lods){Require(row.first==effect.lodTargets.size()+1&&v.at("mode")=="attach_mesh","effect LOD indices/mode differ");const auto& fields=row.second;EffectLodTarget target;target.renderer=fields.at("renderer");target.path=LogicalResourcePath(fields.at("path"));target.asset=fields.at("asset");if(fields.count("bones"))target.bones=Split(fields.at("bones"));Require(!target.renderer.empty()&&target.renderer.front()!='/'&&target.renderer.find('\\')==target.renderer.npos&&target.renderer.find("..") ==target.renderer.npos&&target.renderer.find("//")==target.renderer.npos&&!target.asset.empty()&&rendererPaths.insert(target.renderer).second&&(effect.bone.empty()||!target.bones.empty()),"effect LOD target/source bones differ");effect.lodTargets.push_back(std::move(target));}
    auto coverage=optional(v,"lod_coverage","all");Require((coverage=="all"||coverage=="source")&&(coverage=="all"||effect.lodTargets.empty()),"effect LOD coverage differs");
    Require((v.at("mode")=="replace_game_prefab"&&IsGamePrefabReplacement(effect))||(v.at("mode")=="attach_mesh"&&!IsGamePrefabReplacement(effect)),"INI effect mode/target mismatch");
    Require(!IsGamePrefabReplacement(effect)||!effect.hierarchy,"game Prefab replacement cannot declare an author hierarchy");
    if(!effect.part.empty())Require(state.parts.count(effect.part),"INI effect Part is absent");
    auto vector=[&](const char* name,auto& out){if(!v.count(name))return;auto values=Split(v.at(name));Require(values.size()==out.size(),"INI effect transform dimensions differ");for(size_t i=0;i<values.size();++i){auto value=Number(values[i]);Require(std::abs(value)<=FLT_MAX,"INI effect transform overflow");out[i]=float(value);}};
    vector("position",effect.position);vector("rotation",effect.rotation);vector("scale",effect.scale);
    std::map<size_t,Settings> basis;for(const auto& field:v)if(Begins(field.first,"lod_anchor.")){auto at=field.first.find('.',11);Require(at!=field.first.npos,"invalid effect LOD anchor field");basis[Integer(field.first.substr(11,at-11))].emplace(field.first.substr(at+1),field.second);}
    if(v.count("lod_anchor")||!basis.empty()){
      Require(v.count("lod_anchor")&&effect.bone.empty()&&!basis.empty()&&basis.size()<=64,"effect renderer basis requires a static mount");
      auto anchor=std::make_shared<EffectLodAnchor>();anchor->path=v.at("lod_anchor");if(anchor->path==".")anchor->path.clear();
      if(!anchor->path.empty())EiemAuthorTransforms::Path(anchor->path);
      for(const auto& path:rendererPaths)Require(anchor->path.empty()||path.rfind(anchor->path+"/",0)==0,"effect LOD anchor is outside renderer ancestry");
      for(const auto& row:basis){Require(row.first==anchor->nodes.size(),"effect LOD anchor indices differ");AuthorTransformNode node;
        auto read=[&](const char* name,auto& out){auto items=Split(row.second.at(name));Require(items.size()==out.size(),"effect LOD anchor dimensions differ");for(size_t i=0;i<items.size();++i){auto n=Number(items[i]);Require(std::abs(n)<=FLT_MAX,"effect LOD anchor overflow");out[i]=float(n);}};
        read("position",node.position);read("rotation",node.rotation);read("scale",node.scale);double norm=0;for(auto value:node.rotation)norm+=double(value)*value;Require(std::abs(norm-1)<.001,"effect LOD anchor quaternion differs");for(auto value:node.scale)Require(value!=0,"effect LOD anchor scale differs");anchor->nodes.push_back(node);}
      effect.lodAnchor=std::move(anchor);
    }
    Require(effect.lodTargets.empty()||!effect.bone.empty()||effect.lodAnchor,"static effect LOD targets require a stable anchor");
    auto native=std::make_shared<EiemEffectNative::Manifest>();native->unifiedResources=std::any_of(inputSections.begin(),inputSections.end(),[&](const auto& s){return EffectRelationship(s)&&s.id.substr(strlen(Begins(s.id,"ReplaceEffect")?"ReplaceEffect":"AttachEffect"))==effect.id;});native->prefab=LogicalResourcePath(v.at("prefab"));native->rootName=v.at("root_name");native->root=Integer(v.at("root"));native->particles=Integer(v.at("particles"));
    auto resources=Split(v.at("bundles"));std::map<std::string,size_t> positions;D::Writer identity;
    identity.S(native->prefab);identity.S(native->rootName);identity.N(native->root);identity.N(native->particles);identity.N(resources.size());
    for(size_t i=0;i<resources.size();++i)Require(positions.emplace(resources[i],i).second,"duplicate effect Bundle resource");
    for(const auto& resource:resources){auto declared=index.find(resource);Require(declared!=index.end()&&optional(declared->second->values,"type")=="effect","effect Bundle resource is unresolved");
      auto data=readEffect(resource);EiemEffectNative::Bundle bundle;bundle.file=declared->second->values.at("path");bundle.hash=data.hash;bundle.size=data.bytes;identity.S(bundle.hash);
      auto dependencies=declared->second->values.find("dependencies");if(dependencies!=declared->second->values.end())for(const auto& dep:Split(dependencies->second)){
        Require(positions.count(dep),"effect Bundle dependency is unresolved");bundle.dependencies.push_back(positions.at(dep));}
      identity.N(bundle.dependencies.size());for(auto dependency:bundle.dependencies)identity.N(dependency);
      native->bundles.push_back(std::move(bundle));}
    std::set<size_t> gameIndices;for(const auto& field:v)if(field.first.rfind("game.",0)==0){auto end=field.first.find('.',5);Require(end!=std::string::npos,"invalid game dependency field");gameIndices.insert(Integer(field.first.substr(5,end-5)));}
    Require(gameIndices.size()<=4096,"too many effect game dependencies");
    for(size_t i=0;i<gameIndices.size();++i){Require(gameIndices.count(i),"effect game dependency indices are not contiguous");auto prefix="game."+std::to_string(i)+".";EiemEffectNative::GameResource game;game.path=LogicalResourcePath(v.at(prefix+"path"));game.type=v.at(prefix+"type");auto asset=v.find(prefix+"asset");if(asset!=v.end())game.asset=asset->second;Require(!game.type.empty(),"effect game dependency identity incomplete");
      auto source=v.find(prefix+"source_prefab"),root=v.find(prefix+"source_root");
      Require(root==v.end()||source!=v.end(),"effect game dependency root has no source Prefab");
      if(source!=v.end()){game.sourcePrefab=LogicalResourcePath(source->second);if(root!=v.end())game.sourceRoot=root->second;Require(game.sourcePrefab.size()>7&&game.sourcePrefab.compare(game.sourcePrefab.size()-7,7,".prefab")==0,"effect game dependency source is not a logical Prefab");}
      auto relocation=v.find(prefix+"relocation_cab");if(relocation!=v.end()){
        game.relocationCab=relocation->second;Require(game.relocationCab.size()==36&&game.relocationCab.rfind("CAB-",0)==0&&game.relocationCab.find_first_not_of("0123456789abcdefABCDEF",4)==std::string::npos,"effect relocation CAB differs");
        game.relocationId=Integer(v.at(prefix+"relocation_id"));Require(game.relocationId,"effect relocation PathID absent");
        std::set<size_t> patches;for(const auto& field:v)if(field.first.rfind(prefix+"patch.",0)==0){auto at=prefix.size()+6,end=field.first.find('.',at);Require(end!=std::string::npos,"effect relocation patch field differs");patches.insert(Integer(field.first.substr(at,end-at)));}
        Require(!patches.empty()&&patches.size()<=65536,"effect relocation patch count differs");
        identity.S(game.relocationCab);identity.N(game.relocationId);identity.N(patches.size());
        for(size_t pi=0;pi<patches.size();++pi){Require(patches.count(pi),"effect relocation patches are not contiguous");auto p=prefix+"patch."+std::to_string(pi)+".";EiemEffectNative::GameResource::Patch patch{Integer(v.at(p+"bundle")),Integer(v.at(p+"offset")),Integer(v.at(p+"kind"))};
          Require(patch.bundle<native->bundles.size()&&patch.kind<=1,"effect relocation patch target differs");auto bytes=native->bundles[patch.bundle].Size();auto size=patch.kind?8u:36u;Require(patch.offset<=bytes&&size<=bytes-patch.offset,"effect relocation patch exceeds Bundle");
          identity.N(patch.bundle);identity.N(patch.offset);identity.N(patch.kind);game.patches.push_back(patch);}
      }else Require(!game.asset.empty(),"effect legacy game dependency asset absent");
      identity.S(game.path);identity.S(game.type);identity.S(game.asset);if(!game.sourcePrefab.empty()){identity.S(game.sourcePrefab);identity.S(game.sourceRoot);}native->gameResources.push_back(std::move(game));}
    std::set<size_t> authorIndices;for(const auto& field:v)if(Begins(field.first,"author.")){auto end=field.first.find('.',7);Require(end!=std::string::npos,"invalid author effect binding");authorIndices.insert(Integer(field.first.substr(7,end-7)));}
    Require(authorIndices.size()<=4096,"too many author effect bindings");
    for(size_t i=0;i<authorIndices.size();++i){Require(authorIndices.count(i),"author effect binding indices differ");auto prefix="author."+std::to_string(i)+".";EiemEffectNative::AuthorResource author;
      author.resource=v.at(prefix+"resource");author.type=v.at(prefix+"type");Require(index.count(author.resource),"author effect resource unresolved");
      const auto& declaration=index.at(author.resource)->values;
      Require((author.type=="Material"&&Begins(author.resource,"Material"))||(author.type=="Mesh"&&Begins(author.resource,"Mesh"))||(author.type=="Texture2D"&&Begins(author.resource,"Texture")),"author effect resource type differs");
      author.relocationCab=v.at(prefix+"relocation_cab");author.relocationId=Integer(v.at(prefix+"relocation_id"));
      Require(author.relocationCab.size()==36&&author.relocationCab.rfind("CAB-",0)==0&&author.relocationCab.find_first_not_of("0123456789abcdefABCDEF",4)==std::string::npos&&author.relocationId,"author effect relocation marker differs");
      std::set<size_t> patches;for(const auto& field:v)if(field.first.rfind(prefix+"patch.",0)==0){auto at=prefix.size()+6,end=field.first.find('.',at);Require(end!=field.first.npos,"author effect patch differs");patches.insert(Integer(field.first.substr(at,end-at)));}
      Require(!patches.empty()&&patches.size()<=65536,"author effect relocation sites absent");identity.S(author.resource);identity.S(author.type);identity.S(author.relocationCab);identity.N(author.relocationId);
      for(size_t j=0;j<patches.size();++j){Require(patches.count(j),"author effect patches not contiguous");auto p=prefix+"patch."+std::to_string(j)+".";EiemEffectNative::GameResource::Patch patch{Integer(v.at(p+"bundle")),Integer(v.at(p+"offset")),Integer(v.at(p+"kind"))};
        Require(patch.bundle<native->bundles.size()&&patch.kind<=1,"author effect relocation target differs");auto bytes=native->bundles[patch.bundle].Size(),size=patch.kind?size_t(8):size_t(36);Require(patch.offset<=bytes&&size<=bytes-patch.offset,"author effect patch exceeds Bundle");
        identity.N(patch.bundle);identity.N(patch.offset);identity.N(patch.kind);author.patches.push_back(patch);}
      native->authorResources.push_back(std::move(author));
    }
    auto digest=Sha(identity.b.data(),identity.b.size());native->key=Hex(digest.data(),digest.size());effect.native=std::move(native);
    Require(state.effects.emplace(effect.id,std::move(effect)).second,"duplicate INI effect");
  }
  for(const auto& row:state.materialTracks){auto material=index.find(row.second.material);Require(material!=index.end()&&Begins(material->first,"Material")&&!Begins(material->first,"MaterialTrack"),"INI material track Material is unresolved");}
  for(const auto& row:state.animations)for(const auto& output:row.second.nativeOutputs)Require(std::any_of(state.effects.begin(),state.effects.end(),[&](const auto& e){return e.second.hierarchy&&e.second.hierarchy->id==output.hierarchy;}),"native Animation hierarchy has no owner attachment");
  std::set<std::string> clips;for(const auto& clip:state.animations)clips.insert(clip.first);
  EiemControlProgram::Compile(*program,sections,state.defaults,clips);
  for(const auto& [eid,eff]:state.effects){
    if(!eff.audioSpawn.empty())
      Require((state.animations.count(eff.audioSpawn)&&state.animations.at(eff.audioSpawn).HasAudio())||
              program->audioBanks.count(eff.audioSpawn)!=0,"Effect audio.spawn unresolved: "+eff.audioSpawn);
    if(!eff.audioLoop.empty())
      Require(state.animations.count(eff.audioLoop)&&state.animations.at(eff.audioLoop).HasAudio(),
              "Effect audio.loop requires an Audio section: "+eff.audioLoop);
    if(!eff.audioStop.empty())
      Require((state.animations.count(eff.audioStop)&&state.animations.at(eff.audioStop).HasAudio())||
              program->audioBanks.count(eff.audioStop)!=0,"Effect audio.stop unresolved: "+eff.audioStop);
  }
  std::set<std::string> speeds;
  for(const auto& row:state.animations)speeds.insert(row.second.speedVariable);
  for(const auto& row:program->parameters){const auto& d=row.second;
    if(d.id.empty()||speeds.count(row.first))continue;
    auto old=state.controls.find(row.first);
    if(old==state.controls.end())state.controls.emplace(row.first,Control{d.label,d.minimum,d.maximum});
    else Require(old->second.minimum==d.minimum&&old->second.maximum==d.maximum,d.id+": legacy control range disagrees with parameter");
  }
  for(const auto& row:state.animations){const auto& clip=row.second;
    auto speed=program->parameters.find(clip.speedVariable);
    if(speed!=program->parameters.end())Require(!speed->second.IsReadOnly(),"animation speed parameter cannot be computed or spring-driven");
    for(const auto& track:clip.tracks){auto d=program->parameters.find(track.first);
      if(d!=program->parameters.end())Require(!d->second.IsReadOnly()&&d->second.type==EiemControlProgram::Type::Float,"animation track requires a writable float parameter");}
  }
  for(const auto& binding:program->bindings){
    if(binding.sampled)Require(state.controls.count(binding.variable),binding.id+": sampled channel requires a control range");
    else state.controls.emplace(binding.variable,Control{binding.id,-DBL_MAX,DBL_MAX});
    if(Begins(binding.target,"material.")){
      Require(index.count(binding.material)&&Begins(binding.material,"Material")&&!Begins(binding.material,"MaterialTrack")&&!Begins(binding.material,"MaterialAnimation")&&!binding.property.empty(),binding.id+": material/property absent");
      const std::string kind=binding.target=="material.float"?"FLOAT":binding.target=="material.color"?"COLOR":"VECTOR";
      for(const auto& existing:state.materialTracks){
        const auto& track=existing.second;
        if(track.material==binding.material&&track.property==binding.property&&
           (track.part.empty()||binding.part.empty()||track.part==binding.part))
          Require(track.kind==kind&&track.component!=binding.component,binding.id+": material channel already has a driver or uses a different type");
      }
      const auto driver=binding.sampled?"$binding_"+binding.id:binding.variable;
      Require(!binding.sampled||!state.defaults.count(driver),binding.id+": generated binding variable collision");
      const auto input=binding.sampled?binding.variable:std::string{};
      std::set<std::string> dependencies;
      if(binding.sampled){
        dependencies.insert(binding.variable);
      }else{
        std::vector<std::string> pending;
        auto push=[&](const std::string& name){if(dependencies.insert(name).second)pending.push_back(name);};
        for(const auto& name:binding.value.inputs)push(name);
        if(binding.value.expression)for(const auto& name:EiemControlProgram::Dependencies(binding.value.expression))push(name);
        if(binding.value.block)for(const auto& step:binding.value.block->code)
          for(const auto& name:EiemControlProgram::Dependencies(step.expression))push(name);
        while(!pending.empty()){
          auto current=std::move(pending.back());pending.pop_back();
          auto param=program->parameters.find(current);
          if(param==program->parameters.end()||!param->second.computed)continue;
          const auto& formula=param->second.computed;
          for(const auto& name:formula.inputs)push(name);
          if(formula.expression)for(const auto& name:EiemControlProgram::Dependencies(formula.expression))push(name);
          if(formula.block)for(const auto& step:formula.block->code)
            for(const auto& name:EiemControlProgram::Dependencies(step.expression))push(name);
        }
      }
      Require(state.materialTracks.emplace(driver,MaterialTrack{binding.material,binding.property,kind,binding.component,binding.part,input,std::move(dependencies)}).second,
              binding.id+": material driver already declared: "+driver);
    }else{
      Require(state.parts.count(binding.part),binding.id+": Part absent");auto& part=state.parts.at(binding.part);
      if(binding.target=="part.visible"){
        auto test=binding.value.expression;
        bool usesFunctions=false;
        if(test)test->VisitNodes([&](const EiemExpression& node){
          usesFunctions|=node.op>EiemExpression::Modulo;
        });
        if(!test||usesFunctions){
          test=EiemExpression::Make();
          test->op=EiemExpression::Variable;
          test->variable=binding.variable;
        }
        auto gate=EiemExpression::Make();
        gate->op=EiemExpression::And;gate->left=part.visible;gate->right=std::move(test);part.visible=gate;
      }
      else{Require(!binding.channel.empty()&&!part.shapes.count(binding.channel),binding.id+": duplicate/empty shape channel");part.shapes.emplace(binding.channel,binding.variable);}
    }
  }
  std::set<std::string> shapeChannels,sampledChannels;
  std::set<std::string> materialInputs;
  for(const auto& [driver,track]:state.materialTracks){
    materialInputs.insert(track.Input(driver));
    materialInputs.insert(track.dependencies.begin(),track.dependencies.end());
  }
  for(const auto& [id,part]:state.parts){
    for(const auto& shape:part.shapes)shapeChannels.insert(shape.second);
    for(const auto& field:index.at(id)->values)if(Begins(field.first,"source_shape."))shapeChannels.insert(field.second);
  }
  for(const auto& [id,clip]:state.animations)for(const auto& [variable,samples]:clip.tracks){
    const bool material=materialInputs.count(variable)!=0;
    if(material){state.materialAnimations.insert(id);sampledChannels.insert(variable);}
    if(clip.DrivesGameRig())Require(shapeChannels.count(variable)||(clip.clipClock&&material),
      "game rig Animation scalar must bind to a Part shape or a clip-clock material: "+variable);
  }
  for(const auto& binding:program->bindings)if(binding.sampled)
    Require(sampledChannels.count(binding.variable),binding.id+": no Animation samples "+binding.variable);
  if(!program->rawSections.empty()||!program->externalActorSlots.empty()||!program->externalStages.empty()||
     !program->audioBanks.empty()||!program->audioRules.empty()||!program->partVisibilityEvents.empty())
    state.program=std::move(program);
  C::Validate(state);return state;
}
} // namespace EiemAuthorControlsIni

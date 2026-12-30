#pragma once
#include "eiem_physics_component_identity.h"
#include "eiem_native_preload_closure.h"
#include "eiem_renderer_input_builder.h"
#include "eiem_author_bone_animation.h"
#include <optional>

// Assemble authored bones and cloth as native serialized input. Both the author
// compiler and demand loader use this before the game creates any components.
namespace EiemPhysicsInput {
using namespace EiemNativeInput;
using EiemNativeInput::Vector3;
constexpr const char* structure="EFF_NEW_BONE_CLOTH/path+trs+mesh-consumers+native-templates/le64";
constexpr const char* experimentalStructure="EFF_CLOTH/path+trs+mesh-parts+selection+native-templates/le64";
struct Reader {
 const Bytes& b;size_t p,end;
 explicit Reader(const Bytes& bytes):Reader(bytes,0,bytes.size()){}
 Reader(const Bytes& bytes,size_t begin,size_t limit):b(bytes),p(begin),end(limit){}
 uint64_t N(){Require(p<=end&&end-p>=8,"Physics integer truncated");auto n=Le(b,p,8);p+=8;return n;}
 size_t Count(){auto n=N();Require(n<=(end-p)/8,"Physics count exceeds encoded extent");return size_t(n);}
 bool B(){auto n=N();Require(n<=1,"Physics boolean differs");return n!=0;}
 std::string S(){auto n=N();Require(n<=end-p,"Physics string truncated");auto s=Text(b.data()+p,size_t(n));p+=size_t(n);return s;}
 Bytes Blob(){auto n=N();Require(n<=end-p,"Physics template truncated");Bytes v(b.begin()+p,b.begin()+p+size_t(n));p+=size_t(n);return v;}
 double D(){auto bits=N();double v;memcpy(&v,&bits,8);Require(std::isfinite(v),"Physics nonfinite transform");return v;}
};
struct Node {std::string path,parent;bool source=false,hasParent=false;std::array<double,3> position,scale;std::array<double,4> rotation;};
struct Template {std::string cab;Bytes bytes;SerializedLayout layout;AuthorByteSpans origins;};
struct Collider {std::string id,name,bone,cab;int64_t object=0;Vector3 position;std::array<double,4> rotation;};
struct MeshPoint {Vector3 position;uint8_t role=0;};
struct GroupNode {
 std::string path;
 uint8_t role=0; // 0=FIXED, 1=MOVE, 2=IGNORE
 GroupNode()=default;
 GroupNode(std::string p,uint8_t r=0):path(std::move(p)),role(r){}
 bool Moves()const noexcept{return role==1;}
 bool Ignored()const noexcept{return role==2;}
 bool operator==(const GroupNode& o)const noexcept{return path==o.path&&role==o.role;}
 bool operator!=(const GroupNode& o)const noexcept{return !(*this==o);}
};
struct Group {std::string id,name,cab;int64_t object=0;std::set<Identity> targets;std::vector<GroupNode> nodes;std::vector<std::string> colliders;
 std::map<std::string,std::vector<MeshPoint>> meshParts;
#if defined(EIEM_EXPERIMENTAL_MESH_CLOTH)
 bool MeshCloth()const{return !meshParts.empty();}
#else
 constexpr bool MeshCloth()const noexcept{return false;}
#endif
};
struct Document {std::string id;std::map<std::string,Node> nodes;std::map<std::string,Template> templates;std::map<std::string,Collider> colliders;std::vector<Group> groups;std::string animationSkeleton;};
struct SkeletonUse {
 std::string id,part;
 std::shared_ptr<const EiemAuthorBoneAnimation::Skeleton> skeleton;
 const std::vector<std::string>* palette;
 bool additive=false;
};
using SkeletonUses=std::map<int64_t,std::vector<SkeletonUse>>;
inline Document DecodeDocument(Reader r,const std::shared_ptr<const Bytes>& source,const std::string& resourceName,
    const std::string& animationSkeleton={},std::set<Identity>* skippedTargets=nullptr){
 Document d;
 d.animationSkeleton=animationSkeleton;
 const auto tag=r.S();
 const bool experimental=tag==experimentalStructure;
 Require(tag==structure||experimental,"new Physics input structure differs");d.id=r.S();Require(!d.id.empty(),"Physics identity absent");
 auto n=r.Count();for(size_t i=0;i<n;++i){Node v;v.path=r.S();v.parent=r.S();v.source=r.B();v.hasParent=r.B();for(auto& x:v.position)x=r.D();for(auto& x:v.rotation)x=r.D();for(auto& x:v.scale)x=r.D();Require(d.nodes.emplace(v.path,v).second,"duplicate Physics bone path");}
 for(const auto& node:d.nodes){const auto& v=node.second;Require(!v.hasParent||d.nodes.count(v.parent),"Physics bone parent absent");}
 n=r.Count();for(size_t i=0;i<n;++i){Template v;v.cab=r.S();auto blobOffset=AddSize(r.p,8);v.bytes=r.Blob();v.layout=ParseSerialized(v.bytes);if(!resourceName.empty())v.origins=EiemAuthorBytes::MakeRange(resourceName,source,blobOffset,v.bytes.size());auto cab=v.cab;Require(d.templates.emplace(cab,std::move(v)).second,"duplicate Physics template CAB");}
 n=r.Count();for(size_t i=0;i<n;++i){Collider v;v.id=r.S();v.name=r.S();v.bone=r.S();v.cab=r.S();v.object=int64_t(r.N());for(auto& x:v.position)x=r.D();for(auto& x:v.rotation)x=r.D();Require(d.nodes.count(v.bone)&&d.templates.count(v.cab)&&d.templates.at(v.cab).layout.objects.count(v.object),"Physics collider dependency absent");Require(d.colliders.emplace(v.id,v).second,"duplicate Physics collider");}
 n=r.Count();for(size_t i=0;i<n;++i){Group g;g.id=r.S();g.name=r.S();g.cab=r.S();g.object=int64_t(r.N());auto count=r.Count();for(size_t j=0;j<count;++j){auto path=r.S(),asset=r.S();Require(g.targets.insert({path,asset}).second,"duplicate Physics Mesh target");}
  count=r.Count();std::set<std::string> groupNodePaths;size_t moveNodeCount=0;for(size_t j=0;j<count;++j){auto path=r.S();auto role=r.N();Require(role<=2,"Physics node role differs");Require(d.nodes.count(path),"Physics group bone absent");Require(groupNodePaths.insert(path).second,"duplicate Physics group bone");if(role==1)++moveNodeCount;g.nodes.push_back({path,uint8_t(role)});}
  count=r.Count();for(size_t j=0;j<count;++j){auto id=r.S();Require(d.colliders.count(id),"Physics collider binding absent");g.colliders.push_back(id);}
  if(experimental){
   const auto parts=r.Count();
#if defined(EIEM_EXPERIMENTAL_MESH_CLOTH)
   bool fixed=false,moving=false;
#endif
   for(size_t j=0;j<parts;++j){
    auto part=r.S();const auto vertices=r.Count();
    constexpr size_t vertexBytes=4*sizeof(uint64_t);
    Require(!part.empty()&&vertices&&vertices<=(r.end-r.p)/vertexBytes,"invalid experimental Physics vertex extent");
#if defined(EIEM_EXPERIMENTAL_MESH_CLOTH)
    auto [row,inserted]=g.meshParts.try_emplace(std::move(part));
    Require(inserted,"duplicate MeshCloth Part");
    auto& selection=row->second;selection.reserve(vertices);
    for(size_t i=0;i<vertices;++i){
     const Vector3 position{r.D(),r.D(),r.D()};const auto role=r.N();
     Require(role<=2,"invalid MeshCloth selection role");
     selection.push_back({position,uint8_t(role)});
     fixed|=role==1;moving|=role==2;
    }
#else
    r.p+=vertices*vertexBytes;
#endif
   }
#if defined(EIEM_EXPERIMENTAL_MESH_CLOTH)
   Require(!parts||(g.nodes.empty()&&fixed&&moving),"MeshCloth selection lacks fixed or moving vertices");
#else
   // Existing experiment exports can also contain supported BoneCloth groups.
   if(parts){
    if(skippedTargets)skippedTargets->insert(g.targets.begin(),g.targets.end());
    continue;
   }
#endif
  }
  Require(!g.targets.empty()&&(g.MeshCloth()||(g.nodes.size()>1&&moveNodeCount>0))&&d.templates.count(g.cab)&&d.templates.at(g.cab).layout.objects.count(g.object),"incomplete new Physics group");d.groups.push_back(std::move(g));
 }
 Require(r.p==r.end,"Physics input trailing bytes");
 for(const auto& [path,node]:d.nodes){
  Require(node.source||node.hasParent||!d.animationSkeleton.empty(),"new Physics bone lacks parent");
  Require(d.animationSkeleton.empty()||!node.source||(path.empty()&&!node.hasParent),
          "independent Physics Skeleton references a game bone");
 }
 return d;
}
inline Document DecodePayload(std::shared_ptr<const Bytes> source,const std::string& resourceName={},
    const std::string& animationSkeleton={},std::set<Identity>* skippedTargets=nullptr){
 Require(bool(source),"Physics input payload is absent");
 return DecodeDocument(Reader(*source),source,resourceName,animationSkeleton,skippedTargets);
}
inline Document DecodePayload(const Bytes& bytes,const std::string& resourceName={}){
 return DecodePayload(std::make_shared<const Bytes>(bytes),resourceName);
}
inline Document Decode(const Resource& resource,const std::string& resourceName={}){
 const auto& block=resource.blocks.at("@physics");
 const auto size=ResourceSize(resource);
 Require(block.offset<=size&&block.size<=size-block.offset,"Physics block extent differs");
 const auto end=block.offset+block.size;
 if(resourceName.empty()&&!resource.mappedBytes)return DecodeDocument({resource.bytes,block.offset,end},{},resourceName);
 // Author recipes address the complete resource file, including its header.
 const auto data=ResourceData(resource);
 auto bytes=std::make_shared<const Bytes>(data,data+size);
 return DecodeDocument({*bytes,block.offset,end},bytes,resourceName);
}
inline std::vector<Document> Documents(const Package& package){std::vector<Document> result;for(const auto& row:package.resources)if(row.second->blocks.count("@physics"))result.push_back(Decode(*row.second,row.first));return result;}
inline Value& FieldPath(const Type& t,Value& value,const std::vector<std::string>& path){auto* v=&value;for(const auto& key:path)v=&Child(t,*v,key);return *v;}

class MemberBuilder {
 const Bytes& bytes;std::string cab;const Package& package;const AssetIndex& assets;const std::vector<Document>& documents;
 const std::set<Identity>* relevantTargets;
 const SkeletonUses* skeletonUses=nullptr;
 const std::vector<MeshConsumer>* retargetConsumers=nullptr;
 const std::vector<BuiltMeshPart>* retargetParts=nullptr;
 AuthorBoneSlots authorBoneSlots;
 AuthorRigRoots authorRigRoots;
 std::set<int64_t> nativePaletteBones;
 struct RetargetScope {
  int64_t renderer=0;
  std::set<size_t> visited;
  EiemAuthorBoneAnimation::RetargetRoutes routes;
 };
 std::map<std::pair<int64_t,std::string>,RetargetScope> retargetScopes;
 std::map<std::pair<int64_t,std::string>,int64_t> isolatedSkeletons;
 std::map<std::string,Document> skeletonDocuments;
 const AuthorByteSpans* sourceOrigins=nullptr;
 SerializedLayout layout;std::map<int64_t,Value> values;std::map<int64_t,size_t> typeIds;std::set<int64_t> changed;
 std::map<int64_t,int64_t> owners,transforms,parents;std::map<int64_t,std::string> paths;std::map<int64_t,std::map<std::string,int64_t>> hierarchy;
 std::vector<AddedObject> added;std::vector<Bytes> types,scripts;std::map<std::pair<std::string,size_t>,size_t> imported;
 std::set<int64_t> movingBones;
 struct ClothSelection {
  int64_t component,anchor;
  const Document* document;
  const Group* group;
  std::map<std::string,int64_t> nodes;
 };
 std::vector<ClothSelection> clothSelections;
 std::map<int64_t,std::vector<NativeReference>> preloads;
 NativePreloadExpansion scriptPreloads;
 using Project=std::function<Value(int64_t,const std::set<std::string>&)>;
 Project project;
 std::function<Value(int64_t)> decode;
 std::map<int64_t,Bytes> encodedChanges;
 bool built=false;
 static const Bytes& EmptySource(){static const Bytes value;return value;}
 const Type& Schema(int64_t id)const{return layout.types.at(typeIds.at(id));}
 Value& Tree(int64_t id){auto f=values.find(id);if(f==values.end())f=values.emplace(id,decode?decode(id):ObjectValue(bytes,layout,id,sourceOrigins)).first;return f->second;}
 int64_t Pointer(int64_t id,const char* name){auto ref=NullableReference(Schema(id),Child(Schema(id),Tree(id),name),layout,cab);Require(ref.first==cab,"Physics hierarchy must be local");return ref.second;}
 int64_t Allocate(int64_t anchor,const std::string& identity,const char* kind){auto id=RendererObjectId(cab,package,kind,anchor,identity);Require(id&&!typeIds.count(id),"Physics PathID collision");return id;}
 int64_t Add(int64_t id,size_t type,Value value){Require(typeIds.emplace(id,type).second,"Physics object identity collision");values.emplace(id,std::move(value));added.push_back({id,type,{}});return id;}
 void Reference(int64_t id,const char* field,int64_t target){SetReference(Schema(id),Child(Schema(id),Tree(id),field),{cab,target},layout,cab);}
 void Append(int64_t id,const char* field,int64_t target,const char* inner=nullptr){auto& list=ArrayValue(Schema(id),Child(Schema(id),Tree(id),field));auto value=ArrayElement(Schema(id),list);SetReference(Schema(id),inner?Child(Schema(id),value,inner):value,{cab,target},layout,cab);list.children.push_back(std::move(value));list.count=list.children.size();if(layout.objects.count(id))changed.insert(id);}
 void Hierarchy(){
  for(auto id:layout.order)if(Schema(id).classId==4){auto go=Pointer(id,"m_GameObject");Require(transforms.emplace(go,id).second,"Physics multiple GameObject Transforms");owners[id]=go;parents[id]=Pointer(id,"m_Father");}
  std::set<int64_t> visiting;std::function<int64_t(int64_t)> visit=[&](int64_t id){if(paths.count(id)){auto root=id;while(parents.at(root))root=parents.at(root);return root;}Require(visiting.insert(id).second,"Physics hierarchy cycle");auto parent=parents.at(id);int64_t root=id;
   if(parent){root=visit(parent);const auto& name=Child(Schema(owners.at(id)),Tree(owners.at(id)),"m_Name");auto text=Text(name.raw.data(),name.raw.size());Require(!text.empty()&&text.find('/')==text.npos,"Physics ambiguous bone segment");paths[id]=paths[parent].empty()?text:paths[parent]+"/"+text;}else paths[id]="";
   auto found=hierarchy[root].emplace(paths[id],id);if(!found.second)found.first->second=0;visiting.erase(id);return root;};
  for(const auto& row:parents)visit(row.first);
 }
 int64_t Root(int64_t id)const{while(parents.at(id))id=parents.at(id);return id;}
 std::optional<int64_t> Lookup(int64_t anchor,const std::string& path)const{
  const auto& index=hierarchy.at(Root(anchor));auto full=paths.at(anchor);
  if(!path.empty())full=full.empty()?path:full+"/"+path;
  auto found=index.find(full);if(found==index.end())return std::nullopt;
  return found->second;
 }
 int64_t Resolve(int64_t anchor,const std::string& path)const{return Lookup(anchor,path).value_or(0);}
 using ColliderMounts=std::map<std::string,std::string>;
 static ColliderMounts OptionalColliderMounts(const Document& d){
  ColliderMounts mounts;
  for(const auto& row:d.colliders){
   const auto& node=d.nodes.at(row.second.bone);
   if(node.source&&node.hasParent&&d.nodes.at(node.parent).source)mounts.emplace(node.path,node.parent);
  }
  for(const auto& row:d.nodes)if(row.second.hasParent)mounts.erase(row.second.parent);
  for(const auto& group:d.groups)for(const auto& node:group.nodes)if(!node.Ignored())mounts.erase(node.path);
  return mounts;
 }
 int64_t Anchor(int64_t renderer,const Document& d,const std::set<std::string>& required,const std::string& context,
                const ColliderMounts& mounts={}){
  Require(Schema(renderer).classId==137,"bone cloth cannot bind a static MeshRenderer");auto rootBone=Pointer(renderer,"m_RootBone"),tid=transforms.at(Pointer(renderer,"m_GameObject"));std::set<int64_t> ownerAncestors;
  for(auto id=tid;id;id=parents.at(id))ownerAncestors.insert(id);
  if(required.empty()){
   for(auto id=rootBone;id;id=parents.at(id))if(ownerAncestors.count(id))return id;
   throw std::runtime_error("author Skeleton Renderer root differs");
  }
  std::vector<int64_t> candidates;size_t bestMatches=0,bestFallbacks=SIZE_MAX;std::string firstMissing;
  for(auto id=rootBone;id;id=parents.at(id)){
   if(!ownerAncestors.count(id))continue;
   size_t matches=0,fallbacks=0;std::string missing;
   for(const auto& path:required){
    auto found=Lookup(id,path);
    if(found&&*found){++matches;continue;}
    auto parent=mounts.find(path);
    if(!found&&parent!=mounts.end()&&Resolve(id,parent->second)){++matches;++fallbacks;continue;}
    if(missing.empty())missing=path;
   }
   if(matches>bestMatches||firstMissing.empty()){bestMatches=matches;firstMissing=missing;}
   if(matches!=required.size())continue;
   if(!std::any_of(d.nodes.begin(),d.nodes.end(),[&](const auto& node){
      return node.second.source&&Resolve(id,node.first)==rootBone;
   }))continue;
   if(fallbacks<bestFallbacks){candidates.clear();bestFallbacks=fallbacks;}
   if(fallbacks==bestFallbacks)candidates.push_back(id);
  }
  Require(candidates.size()==1,"no unique local skeleton anchor: CAB="+cab+" "+context+
    " owner="+paths.at(tid)+" rootBone="+(rootBone?paths.at(rootBone):"<none>")+
    " candidates="+std::to_string(candidates.size())+" matched="+std::to_string(bestMatches)+"/"+
    std::to_string(required.size())+" firstMissing="+firstMissing);
  return candidates.front();
 }
 int64_t Anchor(int64_t renderer,const Document& d,const Group& group,const ColliderMounts& mounts){
  std::set<std::string> required;
  auto requirePath=[&](std::string path){for(;;){const auto& node=d.nodes.at(path);if(node.source){required.insert(path);break;}path=node.parent;}};
  for(const auto& node:group.nodes)if(!node.Ignored())requirePath(node.path);for(const auto& id:group.colliders)requirePath(d.colliders.at(id).bone);
  return Anchor(renderer,d,required,"Physics group="+group.name,mounts);
 }
 void Rotation(int64_t transform,const std::array<double,4>& rotation){auto& v=Child(Schema(transform),Tree(transform),"m_LocalRotation");for(size_t i=0;i<4;++i)SetFloat(Schema(transform),Child(Schema(transform),v,std::string(1,"xyzw"[i])),rotation[i]);}
 std::pair<int64_t,int64_t> NewObject(int64_t anchor,int64_t parent,const std::string& identity,const std::string& name,const Vector3& position,const std::array<double,4>& rotation,const Vector3& scale){
  auto transform=Allocate(anchor,identity,"physics-transform"),go=Allocate(anchor,identity,"physics-owner");auto donorGo=owners.at(parent);
  auto g=Tree(donorGo),t=Tree(parent);const auto gt=typeIds.at(donorGo),tt=typeIds.at(parent);
  SetString(layout.types.at(gt),Child(layout.types.at(gt),g,"m_Name"),name);auto& components=ArrayValue(layout.types.at(gt),Child(layout.types.at(gt),g,"m_Component"));components.children.clear();components.count=0;
  auto& children=ArrayValue(layout.types.at(tt),Child(layout.types.at(tt),t,"m_Children"));children.children.clear();children.count=0;
  Add(go,gt,std::move(g));Add(transform,tt,std::move(t));Reference(transform,"m_GameObject",go);Reference(transform,"m_Father",parent);Append(go,"m_Component",transform,"component");Append(parent,"m_Children",transform);
  SetVector(Schema(transform),Child(Schema(transform),Tree(transform),"m_LocalPosition"),position);SetVector(Schema(transform),Child(Schema(transform),Tree(transform),"m_LocalScale"),scale);Rotation(transform,rotation);
  transforms[go]=transform;owners[transform]=go;parents[transform]=parent;paths[transform]=paths.at(parent).empty()?name:paths.at(parent)+"/"+name;auto f=hierarchy[Root(parent)].emplace(paths[transform],transform);Require(f.second,"new Physics bone/object path collides with original");return {go,transform};
 }
 int64_t Bone(int64_t anchor,const Document& d,const std::string& path){const auto& node=d.nodes.at(path);auto existing=Resolve(anchor,path);if(existing){Require(node.source||!layout.objects.count(existing),"new Physics bone already exists in source");if(!node.source){auto p=ReadVector(Schema(existing),Child(Schema(existing),Tree(existing),"m_LocalPosition")),s=ReadVector(Schema(existing),Child(Schema(existing),Tree(existing),"m_LocalScale"));for(size_t i=0;i<3;++i)Require(std::abs(p[i]-node.position[i])<1e-6&&std::abs(s[i]-node.scale[i])<1e-6,"shared new Physics bone TRS differs");Require(parents.at(existing)==Resolve(anchor,node.parent),"shared new Physics bone parent differs");auto& rotation=Child(Schema(existing),Tree(existing),"m_LocalRotation");for(size_t i=0;i<4;++i)Require(std::abs(FloatValue(Schema(existing),Child(Schema(existing),rotation,std::string(1,"xyzw"[i])))-node.rotation[i])<1e-6,"shared new Physics bone rotation differs");}return existing;}Require(!node.source,"source Physics bone absent: "+path);
  auto parent=node.hasParent?Bone(anchor,d,node.parent):anchor;return NewObject(anchor,parent,d.id+":bone:"+path,path.substr(path.find_last_of('/')+1),node.position,node.rotation,node.scale).second;
 }
 int64_t ColliderParent(int64_t anchor,const Document& d,const Collider& collider,
                        const ColliderMounts& mounts,std::map<std::string,int64_t>& created){
  auto mount=mounts.find(collider.bone);
  if(mount==mounts.end()||Lookup(anchor,collider.bone))return Bone(anchor,d,collider.bone);
  auto found=created.find(collider.bone);if(found!=created.end())return found->second;
  // A prefab may omit a native collider's leaf Transform. Preserve its local
  // TRS without exposing the proxy as a source bone or copying its component.
  const auto& node=d.nodes.at(collider.bone);
  auto parent=Bone(anchor,d,mount->second);
  auto identity=d.id+":collider-mount:"+node.path;
  auto name="__EFF_ColliderMount_"+std::to_string(RendererObjectId(cab,package,"physics-transform",anchor,identity));
  auto transform=NewObject(anchor,parent,identity,name,node.position,node.rotation,node.scale).second;
  return created.emplace(node.path,transform).first->second;
 }
 void CollectNativePalettes(){
  if(!retargetConsumers||!retargetParts||!skeletonUses)return;
  bool needed=false;
  for(const auto& row:*skeletonUses)for(const auto& use:row.second)needed|=!use.skeleton->retargets.empty();
  if(!needed)return;
  std::map<NativeReference,size_t> counts;
  for(const auto& part:*retargetParts)if(!part.sourceBoneHashes.empty())
   counts.emplace(CanonicalSerializedAssetReference({part.cab,part.sourceId}),part.sourceBoneHashes.size());
  for(const auto& consumer:*retargetConsumers){
   if(consumer.filter)continue;
   auto count=counts.find(CanonicalSerializedAssetReference(consumer.mesh));
   if(count==counts.end())continue;
   const auto& t=Schema(consumer.renderer);
   const auto& palette=ConstArray(t,Child(t,Tree(consumer.renderer),"m_Bones")).children;
   if(palette.size()!=count->second)continue;
   auto rendererRoot=Pointer(consumer.renderer,"m_RootBone");
   if(!rendererRoot||!parents.count(rendererRoot))continue;
   for(const auto& slot:palette){
    auto bone=NullableReference(t,slot,layout,cab);
    if(bone.first==cab&&parents.count(bone.second)&&Root(bone.second)==Root(rendererRoot))
     nativePaletteBones.insert(bone.second);
   }
  }
 }
 bool SameBindPose(int64_t transform,const EiemAuthorBoneAnimation::Node& node){
  const auto& type=Schema(transform);const auto& value=Tree(transform);
  const auto position=ReadVector(type,Child(type,value,"m_LocalPosition"));
  const auto scale=ReadVector(type,Child(type,value,"m_LocalScale"));
  for(size_t i=0;i<position.size();++i)
   if(std::abs(node.position[i]-position[i])>1e-5||std::abs(node.scale[i]-scale[i])>1e-5)return false;
  const auto& rotation=Child(type,value,"m_LocalRotation");double dot=0;
  for(size_t i=0;i<node.rotation.size();++i)
   dot+=node.rotation[i]*FloatValue(type,Child(type,rotation,std::string(1,"xyzw"[i])));
  return std::abs(std::abs(dot)-1)<1e-5;
 }
 std::optional<EiemAuthorBoneAnimation::LocalBoneRoute> NativeRoute(int64_t owner,int64_t target,
     const EiemAuthorBoneAnimation::Skeleton& skeleton,size_t index,const EiemAuthorBoneAnimation::RotationRetarget& mapping){
  auto ancestor=target;
  for(auto at=index;at!=mapping.ancestor;at=size_t(skeleton.nodes.at(at).parent))ancestor=parents.at(ancestor);
  std::vector<size_t> sourceChain;
  for(auto at=mapping.source;at!=mapping.ancestor;at=size_t(skeleton.nodes.at(at).parent))sourceChain.push_back(at);
  int64_t source=0;
  if(skeleton.poseTargets.count(index)){
   // A dialogue prefab can serialize an initial pose that differs from rest.
   // Its exact path still identifies the source if the native palette uses it.
   if(auto named=Lookup(ancestor,mapping.sourceRelativePath)){
    if(!nativePaletteBones.count(*named))return std::nullopt;
    auto parent=*named;
    for(size_t depth=0;depth<sourceChain.size()&&parent;++depth)parent=parents.at(parent);
    if(parent!=ancestor)return std::nullopt;
    source=*named;
   }
  }
  if(!source){
   // The bind pose can identify the native reference in renamed variants.
   source=ancestor;
   for(auto at=sourceChain.rbegin();at!=sourceChain.rend();++at){
    const auto& type=Schema(source);int64_t found=0;
    for(const auto& child:ConstArray(type,Child(type,Tree(source),"m_Children")).children){
     auto ref=NullableReference(type,child,layout,cab);
     if(ref.first!=cab||!layout.objects.count(ref.second)||!parents.count(ref.second)||parents.at(ref.second)!=source)continue;
     if(at+1==sourceChain.rend()&&!nativePaletteBones.count(ref.second))continue;
     if(!SameBindPose(ref.second,skeleton.nodes.at(*at)))continue;
     if(found)return std::nullopt;
     found=ref.second;
    }
    if(!found)return std::nullopt;
    source=found;
   }
  }
  if(!nativePaletteBones.count(source))return std::nullopt;
  EiemAuthorBoneAnimation::LocalBoneRoute route;
  for(auto at=source;at!=owner;){
   auto parent=parents.at(at);Require(parent,"retarget source outside its local skeleton");
   const auto& type=Schema(parent);const auto& children=ConstArray(type,Child(type,Tree(parent),"m_Children")).children;
   auto child=std::find_if(children.begin(),children.end(),[&](const Value& value){return NullableReference(type,value,layout,cab)==NativeReference{cab,at};});
   Require(child!=children.end()&&child-children.begin()<=INT_MAX,"retarget source child ordinal absent");
   route.push_back(int(child-children.begin()));at=parent;
  }
  std::reverse(route.begin(),route.end());return route;
 }
 void PublishRetargetRoutes(){
  for(const auto& [key,scope]:retargetScopes){
   if(scope.routes.empty())continue;
   const auto& [anchor,id]=key;
   const auto prefix=EiemAuthorBoneAnimation::RetargetRoutePrefix(id);
   auto owner=NewObject(anchor,anchor,"retarget-routes:"+id,
       EiemAuthorBoneAnimation::EncodeRetargetRoutes(prefix,scope.routes),{0,0,0},{0,0,0,1},{1,1,1});
   SetInteger(Schema(owner.first),Child(Schema(owner.first),Tree(owner.first),"m_IsActive"),0);
   auto& dependencies=preloads[scope.renderer];dependencies.emplace_back(cab,owner.first);dependencies.emplace_back(cab,owner.second);
  }
 }
 // Cancel the selected bone's bind transform, keeping authored tracks in
 // their original space. Build the inverse once, under the live game bone.
 int64_t MountIndependentRig(int64_t anchor,const std::string& name,const std::string& path){
  if(path.empty())return NewObject(anchor,anchor,name,name,{0,0,0},{0,0,0,1},{1,1,1}).second;
  const auto bone=Resolve(anchor,path);
  Require(bone&&layout.objects.count(bone),"missing or ambiguous native mount_bone: "+path);
  auto parent=bone;
  for(auto id=bone;id!=anchor;id=parents.at(id)){
   Require(id&&layout.objects.count(id),"mount_bone outside native actor: "+path);
   const auto& type=Schema(id);
   const auto& value=Tree(id);
   const auto p=ReadVector(type,Child(type,value,"m_LocalPosition"));
   const auto s=ReadVector(type,Child(type,value,"m_LocalScale"));
   const auto& rotation=Child(type,value,"m_LocalRotation");
   EiemAuthorBoneAnimation::Rotation q{};
   for(size_t i=0;i<4;++i)q[i]=FloatValue(type,Child(type,rotation,std::string(1,"xyzw"[i])));
   namespace B=EiemAuthorBoneAnimation;
   const auto inv=B::Conjugate(B::Normalize(q));
   const auto offset=B::Multiply(B::Multiply(inv,{-float(p[0]),-float(p[1]),-float(p[2]),0}),B::Conjugate(inv));
   Vector3 invScale{};
   for(size_t i=0;i<3;++i){
    Require(std::isfinite(s[i])&&std::abs(s[i])>1e-8&&std::isfinite(offset[i]),"invalid mount_bone TRS: "+path);
    invScale[i]=1.0/s[i];
   }
   // Inverse order S^-1 R^-1 T^-1. Keep a separate scale node when
   // needed so non-uniform or mirrored scale never becomes a lossy TRS.
   const auto stem=name+"_bind_"+std::to_string(id);
   if(invScale!=Vector3{1,1,1})
    parent=NewObject(anchor,parent,stem+"_scale",stem+"_scale",{0,0,0},{0,0,0,1},invScale).second;
   const auto& label=parents.at(id)==anchor?name:stem;
   parent=NewObject(anchor,parent,label,label,{offset[0],offset[1],offset[2]},
                    {inv[0],inv[1],inv[2],inv[3]},{1,1,1}).second;
  }
  return parent;
 }
 void PopulateSkeleton(int64_t renderer,const SkeletonUse& use){
  const auto& skeleton=*use.skeleton;
  const auto used=EiemAuthorBoneAnimation::AuthorBoneClosure(skeleton,{use.palette->begin(),use.palette->end()});
  if(std::none_of(used.begin(),used.end(),[](bool value){return value;}))return;
  const bool independent=use.additive&&std::none_of(skeleton.nodes.begin(),skeleton.nodes.end(),[](const auto& node){
   return node.source&&!node.path.empty();
  });
  Require(skeleton.mountBone.empty()||independent,"mount_bone requires an independent additive rig: "+use.id);
  auto [entry,inserted]=skeletonDocuments.try_emplace(use.id);
  auto& document=entry->second;
  if(inserted){
   document.id=use.id;
   for(const auto& source:skeleton.nodes){
    Node node;
    node.path=source.path;node.source=source.source;node.hasParent=source.parent>=0;
    if(node.hasParent)node.parent=skeleton.nodes[size_t(source.parent)].path;
    std::copy(source.position.begin(),source.position.end(),node.position.begin());
    std::copy(source.rotation.begin(),source.rotation.end(),node.rotation.begin());
    std::copy(source.scale.begin(),source.scale.end(),node.scale.begin());
    auto path=node.path;
    document.nodes.emplace(std::move(path),std::move(node));
   }
  }
  std::set<std::string> required;
  if(!independent)for(size_t i=0;i<used.size();++i)if(used[i]){
   const auto parent=skeleton.nodes[i].parent;
   if(parent>=0&&skeleton.nodes[size_t(parent)].source)
    required.insert(skeleton.nodes[size_t(parent)].path);
  }
  // Resolve the optional bone relative to this actor's common ancestor.
  // The empty path in an independent rig still denotes the new mount.
  auto anchor=Anchor(renderer,document,required,"Skeleton="+use.id);
  if(independent){
   const auto key=std::make_pair(anchor,use.id);
   auto found=isolatedSkeletons.find(key);
   if(found==isolatedSkeletons.end()){
    const auto name="__EFF_AnimationRig_"+use.id;
    const auto mount=MountIndependentRig(anchor,name,skeleton.mountBone);
    found=isolatedSkeletons.emplace(key,mount).first;
   }
   anchor=found->second;
   authorRigRoots.emplace(std::make_pair(renderer,use.part),anchor);
   auto& dependencies=preloads[renderer];
   for(auto id=anchor;id&&!layout.objects.count(id);id=parents.at(id)){
    dependencies.emplace_back(cab,id);
    dependencies.emplace_back(cab,owners.at(id));
   }
  }
  for(size_t i=0;i<used.size();++i)if(used[i]){
   auto bone=Bone(anchor,document,skeleton.nodes[i].path);
   Require(!skeleton.retargets.count(i)||!movingBones.count(bone),
           "author Physics and pose/retarget both drive bone: "+skeleton.nodes[i].path);
   if(auto mapping=skeleton.retargets.find(i);mapping!=skeleton.retargets.end()){
    auto& scope=retargetScopes[{anchor,use.id}];
    if(!scope.renderer)scope.renderer=renderer;
    if(scope.visited.insert(i).second)
     if(auto route=NativeRoute(anchor,bone,skeleton,i,mapping->second))scope.routes.emplace(i,std::move(*route));
   }
   auto& dependencies=preloads[renderer];dependencies.emplace_back(cab,bone);dependencies.emplace_back(cab,owners.at(bone));
  }
  auto& slots=authorBoneSlots[{renderer,use.part}];
  for(size_t slot=0;slot<use.palette->size();++slot){
   const auto& path=use.palette->at(slot);
   auto node=document.nodes.find(path);
   if(node!=document.nodes.end()&&(!node->second.source||independent))slots.emplace(slot,Resolve(anchor,path));
  }
 }
 size_t Import(const Template& donor,size_t index){auto key=std::make_pair(donor.cab,index);auto prior=imported.find(key);if(prior!=imported.end())return prior->second;
  auto type=donor.layout.types.at(index);auto record=type.nativeRecord;auto script=int16_t(Le(record,5,2));
  if(script>=0){EiemNativeInput::Reader reader(donor.bytes,donor.layout.tableEnd,false,48+donor.layout.metadataSize);auto count=reader.Count();Require(size_t(script)<count,"Physics native script registration absent");reader.Skip(size_t(script)*12);auto file=reader.Get(4);auto id=int64_t(reader.Get(8));Require(file&&file<=donor.layout.externals.size(),"Physics donor script must resolve to a registered external MonoScript");
   Value pointer;auto ptrType=Type{};ptrType.nodes={{"PPtr<Object>","script",false,{1,2}},{"int","m_FileID",false,{}},{"SInt64","m_PathID",false,{}}};pointer=EmptyValue(ptrType,0);SetReference(ptrType,pointer,{donor.layout.externals.at(size_t(file)-1),id},layout,cab);
   auto mapped=AddSize(layout.scriptCount,scripts.size());Require(mapped<=INT16_MAX,"Physics script index cannot fit native field");scripts.push_back(EncodeValue(ptrType,pointer));WriteInteger(record,5,mapped,2);
  }
  auto mapped=layout.types.size();imported.emplace(key,mapped);layout.types.push_back(type);types.push_back({});
  for(size_t p=type.dependencyOffset;p<record.size();p+=4){auto dep=Le(record,p,4);Require(dep<donor.layout.types.size(),"Physics TypeTree dependency absent");auto next=Import(donor,size_t(dep));WriteInteger(record,p,next,4);}
  types.at(mapped-(layout.types.size()-types.size()))=record;layout.types.at(mapped).nativeRecord=record;return mapped;
 }
 void RemapScript(const Template& donor,const Type& type,Value& value){auto ref=NullableReference(type,Child(type,value,"m_Script"),donor.layout,donor.cab);Require(ref.second&&ref.first!=donor.cab,"Physics native script source unresolved");SetReference(type,Child(type,value,"m_Script"),ref,layout,cab);}
 int64_t Component(int64_t anchor,const std::string& identity,int64_t go,const Template& donor,int64_t donorId){auto object=donor.layout.objects.at(donorId);auto tree=ObjectValue(donor.bytes,donor.layout,donorId,&donor.origins);const auto& originalType=donor.layout.types.at(object.type);RemapScript(donor,originalType,tree);auto type=Import(donor,object.type);auto id=Allocate(anchor,identity,"physics-component");Add(id,type,std::move(tree));Reference(id,"m_GameObject",go);Append(go,"m_Component",id,"component");return id;}
 Vector3 TransformPoint(int64_t id,Vector3 point,int64_t stop){for(auto current=id;current&&current!=stop;current=parents.at(current)){const auto& t=Schema(current);auto& tree=Tree(current);auto s=ReadVector(t,Child(t,tree,"m_LocalScale"));for(size_t i=0;i<3;++i)point[i]*=s[i];auto& q=Child(t,tree,"m_LocalRotation");double x=FloatValue(t,Child(t,q,"x")),y=FloatValue(t,Child(t,q,"y")),z=FloatValue(t,Child(t,q,"z")),w=FloatValue(t,Child(t,q,"w"));auto tx=2*(y*point[2]-z*point[1]),ty=2*(z*point[0]-x*point[2]),tz=2*(x*point[1]-y*point[0]);Vector3 next{point[0]+w*tx+y*tz-z*ty,point[1]+w*ty+z*tx-x*tz,point[2]+w*tz+x*ty-y*tx};auto p=ReadVector(t,Child(t,tree,"m_LocalPosition"));for(size_t i=0;i<3;++i)point[i]=next[i]+p[i];}return point;}
 bool SetNativeBoneExclusions(const ClothSelection& selection, const Type& type, Value& component){
  std::set<int64_t> activeGroupBones;
  size_t activeNodeCount=0;
  for(const auto& node:selection.group->nodes){
   if(node.Ignored())continue;
   ++activeNodeCount;
   auto found=selection.nodes.find(node.path);
   if(found==selection.nodes.end()||!found->second)return false;
   activeGroupBones.insert(found->second);
  }
  if(activeGroupBones.empty()||activeGroupBones.size()!=activeNodeCount)return false;
  std::set<int64_t> excluded;
  for(const auto& node:selection.group->nodes){
   if(node.Ignored())continue;
   const auto bone=selection.nodes.at(node.path);
   if(node.Moves()!=(activeGroupBones.count(parents.at(bone))!=0))return false;
   const auto& boneType=Schema(bone);
   for(const auto& child:ConstArray(boneType,Child(boneType,Tree(bone),"m_Children")).children){
    const auto ref=NullableReference(boneType,child,layout,cab);
    if(ref.first!=cab||!parents.count(ref.second))return false;
    if(!activeGroupBones.count(ref.second))excluded.insert(ref.second);
   }
  }
  if(excluded.empty())return true;
  // A native exclusion prunes the whole subtree. A separately authored root
  // inside an excluded branch may require the explicit selection instead.
  for(const auto& node:selection.group->nodes){
   if(node.Ignored()||node.Moves())continue;
   for(auto ancestor=parents.at(selection.nodes.at(node.path));ancestor;ancestor=parents.at(ancestor))
    if(excluded.count(ancestor))return false;
  }
  auto& data=Child(type,component,"serializeData");
  auto ignoreField=std::find_if(data.children.begin(),data.children.end(),[&](const Value& field){
   return type.nodes.at(field.node).name=="ignoreFromRootBones";
  });
  if(ignoreField==data.children.end())return false;
  auto& ignored=ArrayValue(type,*ignoreField);
  if(!ignored.children.empty())return false;
  for(auto bone:excluded){
   auto pointer=ArrayElement(type,ignored);
   SetReference(type,pointer,{cab,bone},layout,cab);
   ignored.children.push_back(std::move(pointer));
  }
  ignored.count=ignored.children.size();
  return true;
 }
 void PopulateClothSelections(){
  for(const auto& selection:clothSelections){
   const auto& t=Schema(selection.component);
   auto& component=Tree(selection.component);
   auto& value=FieldPath(t,component,{"serializeData2","selectionData"});
   // Native BoneCloth builds an empty selection from the initialized bones
   // and marks rootBones fixed by Transform identity. Serialized bind-pose
   // positions can miss those same bones once the model is already posed.
   if(SetNativeBoneExclusions(selection,t,component)){
    value=EmptyValue(t,value.node);
    continue;
   }
   std::set<std::string> ignoredPaths;
   std::set<int64_t> fallbackIgnoredBones;
   for(const auto& node:selection.group->nodes)if(node.Ignored()){
    ignoredPaths.insert(node.path);
    auto found=selection.nodes.find(node.path);
    if(found!=selection.nodes.end()&&found->second)fallbackIgnoredBones.insert(found->second);
   }
   if(!fallbackIgnoredBones.empty()){
    // Do not ignore an ancestor of an active FIXED root in the same group.
    for(const auto& node:selection.group->nodes){
     if(node.Ignored()||node.Moves())continue;
     auto found=selection.nodes.find(node.path);
     if(found==selection.nodes.end()||!found->second)continue;
     for(auto anc=parents.at(found->second);anc;anc=parents.at(anc))fallbackIgnoredBones.erase(anc);
    }
    auto& data=Child(t,component,"serializeData");
    auto ignoreField=std::find_if(data.children.begin(),data.children.end(),[&](const Value& field){
     return t.nodes.at(field.node).name=="ignoreFromRootBones";
    });
    if(ignoreField!=data.children.end()&&!fallbackIgnoredBones.empty()){
     auto& ignored=ArrayValue(t,*ignoreField);
     std::set<int64_t> alreadyIgnored;
     for(const auto& existing:ignored.children){
      const auto ref=NullableReference(t,existing,layout,cab);
      if(ref.first==cab&&ref.second)alreadyIgnored.insert(ref.second);
     }
     for(auto bone:fallbackIgnoredBones){
      if(!alreadyIgnored.insert(bone).second)continue;
      auto pointer=ArrayElement(t,ignored);
      SetReference(t,pointer,{cab,bone},layout,cab);
      ignored.children.push_back(std::move(pointer));
     }
     ignored.count=ignored.children.size();
    }
   }
   auto& positions=ArrayValue(t,Child(t,value,"positions"));
   auto& attributes=ArrayValue(t,Child(t,value,"attributes"));
   double maxDistance=0;
   for(const auto& node:selection.group->nodes){
    auto found=selection.nodes.find(node.path);
    if(found==selection.nodes.end()||!found->second){
     if(node.Ignored())continue;
     Require(false,"Physics selection bone missing: "+node.path);
    }
    auto point=ArrayElement(t,positions);
    auto position=TransformPoint(found->second,{0,0,0},selection.anchor);
    SetVector(t,point,position);
    positions.children.push_back(std::move(point));
    auto attribute=ArrayElement(t,attributes);
    SetInteger(t,Child(t,attribute,"Value"),node.Ignored()?0:(node.Moves()?2:1));
    attributes.children.push_back(std::move(attribute));
    if(node.Ignored())continue;
    const auto& parentPath=selection.document->nodes.at(node.path).parent;
    if(ignoredPaths.count(parentPath))continue;
    const auto parent=selection.nodes.find(parentPath);
    if(parent==selection.nodes.end())continue;
    const auto other=TransformPoint(parent->second,{0,0,0},selection.anchor);
    double distance=0;
    for(size_t i=0;i<3;++i)distance+=(position[i]-other[i])*(position[i]-other[i]);
    maxDistance=std::max(maxDistance,std::sqrt(distance));
   }
   positions.count=positions.children.size();
   attributes.count=attributes.children.size();
   SetFloat(t,Child(t,value,"maxConnectionDistance"),maxDistance);
   SetInteger(t,Child(t,value,"userEdit"),1);
  }
 }
 void PopulateMeshSelection(int64_t component,int64_t anchor,const Group& group,
     const std::vector<const RendererPartWrite*>& parts){
  const auto& t=Schema(component);auto& tree=Tree(component);
  auto& renderers=ArrayValue(t,FieldPath(t,tree,{"serializeData","sourceRenderers"}));
  auto& selection=FieldPath(t,tree,{"serializeData2","selectionData"});
  auto& positions=ArrayValue(t,Child(t,selection,"positions"));
  auto& attributes=ArrayValue(t,Child(t,selection,"attributes"));
  for(const auto* part:parts){
   auto renderer=ArrayElement(t,renderers);
   SetReference(t,renderer,{cab,part->renderer},layout,cab);
   renderers.children.push_back(std::move(renderer));
   // Native MeshCloth appends the Renderer Transform to the bone palette.
   // Let Unity prepare the expanded palette in its default skinning space.
   const auto& rendererType=Schema(part->renderer);
   auto& skinningRoot=Child(rendererType,Tree(part->renderer),"m_SkinningRoot");
   if(NullableReference(rendererType,skinningRoot,layout,cab).second){
    SetReference(rendererType,skinningRoot,{cab,0},layout,cab);
    changed.insert(part->renderer);
   }
   for(const auto& vertex:group.meshParts.at(part->part)){
    // Keep every exported vertex in sourceRenderers order, including UV seam
    // duplicates and ignored vertices. Runtime passes these roles to the native
    // indexed selection builder after it imports and skins each source Mesh.
    auto point=ArrayElement(t,positions);
    SetVector(t,point,TransformPoint(part->transform,vertex.position,anchor));
    positions.children.push_back(std::move(point));
    auto attribute=ArrayElement(t,attributes);
    SetInteger(t,Child(t,attribute,"Value"),vertex.role);
    attributes.children.push_back(std::move(attribute));
   }
  }
  renderers.count=renderers.children.size();
  positions.count=positions.children.size();attributes.count=attributes.children.size();
  SetInteger(t,Child(t,selection,"userEdit"),1);
 }
 void PopulateMeshCloths(const std::vector<RendererPartWrite>& parts){
  std::map<int64_t,std::map<Vector3,std::pair<uint8_t,const Group*>>> claims;
  for(const auto& d:documents){
   const auto mounts=OptionalColliderMounts(d);
   for(const auto& group:d.groups){
    if(!group.MeshCloth())continue;
    std::map<int64_t,std::vector<const RendererPartWrite*>> sources;
    for(const auto& part:parts){
     if(!group.meshParts.count(part.part)||Schema(part.renderer).classId!=137)continue;
     const auto& mesh=package.meshes.at(package.parts.at(part.part).mesh);
     // Old experiment packages used a static vertex stream. Only arm a
     // Mesh whose author explicitly packaged the verified dynamic layout.
     if(std::find(mesh.shapes.begin(),mesh.shapes.end(),EiemPhysicsComponentIdentity::DynamicMeshChannel)==mesh.shapes.end())continue;
     const auto& rule=package.rules.at(part.rule);
     if(std::none_of(rule.targets.begin(),rule.targets.end(),[&](const auto& target){
      return group.targets.count(target.second)!=0;
     }))continue;
     sources[part.sourceRenderer].push_back(&part);
    }
    for(const auto& [source,selected]:sources){
     bool fixed=false,moving=false;
     for(const auto* part:selected)for(const auto& point:group.meshParts.at(part->part)){
      fixed|=point.role==1;moving|=point.role==2;
     }
     if(!fixed||!moving)continue;
     for(const auto* part:selected){
      auto& rendererClaims=claims[part->renderer];
      for(const auto& point:group.meshParts.at(part->part)){
       if(!point.role)continue;
       // Use Renderer-local positions so the check also covers different
       // resources that resolve to this Renderer, regardless of their anchor.
       auto [previous,inserted]=rendererClaims.try_emplace(point.position,point.role,&group);
       const auto& [role,owner]=previous->second;
       if(!inserted&&owner!=&group)
        Require(role==1&&point.role==1,"conflicting MeshCloth groups on Renderer: "+owner->name+" / "+group.name);
      }
     }
     auto anchor=Anchor(source,d,group,mounts);
     auto identity=d.id+":mesh-group:"+group.id+":"+std::to_string(source);
     Populate(anchor,source,d,{&group},mounts,&selected,identity);
    }
   }
  }
 }
 void Populate(int64_t anchor,int64_t preloadRenderer,const Document& d,const std::vector<const Group*>& groups,const ColliderMounts& mounts,
               const std::vector<const RendererPartWrite*>* meshParts=nullptr,const std::string& meshIdentity={}){
  const auto addedStart=added.size();std::map<std::string,int64_t> colliders,createdMounts;std::vector<NativeReference> refs;
  for(const auto* group:groups)for(const auto& id:group->colliders)if(!colliders.count(id)){const auto& c=d.colliders.at(id);auto parent=ColliderParent(anchor,d,c,mounts,createdMounts);auto key=meshParts?meshIdentity+":collider:"+id:d.id+":collider:"+id;
   auto owner=NewObject(anchor,parent,key,EiemPhysicsComponentIdentity::Name(package.id,meshParts?key:id),c.position,c.rotation,{1,1,1});
   auto component=Component(anchor,key,owner.first,d.templates.at(c.cab),c.object);colliders[id]=component;refs.emplace_back(cab,owner.first);refs.emplace_back(cab,owner.second);refs.emplace_back(cab,component);
  }
  for(const auto* group:groups){std::map<std::string,int64_t> nodes;for(const auto& node:group->nodes){if(node.Ignored()){const auto& meta=d.nodes.at(node.path);if(meta.source){if(auto existing=Resolve(anchor,node.path))nodes[node.path]=existing;}else{std::string cur=meta.path;bool ancestorOk=true;while(true){const auto& curMeta=d.nodes.at(cur);if(curMeta.source){ancestorOk=Resolve(anchor,cur)!=0;break;}if(!curMeta.hasParent)break;cur=curMeta.parent;}if(ancestorOk)nodes[node.path]=Bone(anchor,d,node.path);}continue;}auto bone=Bone(anchor,d,node.path);if(node.Moves())Require(movingBones.insert(bone).second,"two authored Physics groups drive the same bone: "+node.path);nodes[node.path]=bone;}
   auto key=meshParts?meshIdentity:d.id+":group:"+group->id;
   auto name=meshParts?EiemPhysicsComponentIdentity::MeshClothName(package.id,d.id+":"+std::to_string(preloadRenderer),group->id):
       EiemPhysicsComponentIdentity::Name(package.id,group->id);
   auto owner=NewObject(anchor,anchor,key,name,{0,0,0},{0,0,0,1},{1,1,1});auto component=Component(anchor,key,owner.first,d.templates.at(group->cab),group->object);const auto& t=Schema(component);auto& v=Tree(component);
   auto& roots=ArrayValue(t,FieldPath(t,v,{"serializeData","rootBones"}));std::set<std::string> activePaths;for(const auto& node:group->nodes)if(!node.Ignored())activePaths.insert(node.path);
   for(const auto& node:group->nodes)if(!node.Ignored()&&!activePaths.count(d.nodes.at(node.path).parent)){auto p=ArrayElement(t,roots);SetReference(t,p,{cab,nodes.at(node.path)},layout,cab);roots.children.push_back(std::move(p));}roots.count=roots.children.size();Require(meshParts||roots.count,"Physics chain has no root");
   auto& list=ArrayValue(t,FieldPath(t,v,{"serializeData","colliderCollisionConstraint","colliderList"}));for(const auto& id:group->colliders){auto p=ArrayElement(t,list);SetReference(t,p,{cab,colliders.at(id)},layout,cab);list.children.push_back(std::move(p));}list.count=list.children.size();
   if(meshParts)PopulateMeshSelection(component,anchor,*group,*meshParts);
   else clothSelections.push_back({component,anchor,&d,group,std::move(nodes)});
   refs.emplace_back(cab,owner.first);refs.emplace_back(cab,owner.second);refs.emplace_back(cab,component);
  }
  // Type registration alone does not load a MonoScript. A UI prefab can
  // be instantiated before the donor's postmodel has ever been loaded.
  for(size_t i=addedStart;i<added.size();++i){
   const auto id=added[i].id;
   refs.emplace_back(cab,id);
   const auto& type=Schema(id);
   if(type.classId!=114)continue;
   const auto script=NullableReference(type,Child(type,Tree(id),"m_Script"),layout,cab);
   Require(script.second&&script.first!=cab,"Physics component script unresolved after import");
   scriptPreloads[{cab,preloadRenderer}].push_back(script);
  }
  std::sort(refs.begin(),refs.end());refs.erase(std::unique(refs.begin(),refs.end()),refs.end());
  preloads[preloadRenderer].insert(preloads[preloadRenderer].end(),refs.begin(),refs.end());
 }
 void Preloads(){for(auto id:layout.order)if(Schema(id).classId==142){const auto& t=Schema(id);auto& bundle=Tree(id);
   // Insert scripts in each covering asset range first. The local objects
   // below stay after the renderer, using the already adjusted intervals.
   if(!scriptPreloads.empty()){
    std::set<NativeReference> anchors;
    ExpandNativePreloads(t,bundle,layout,cab,scriptPreloads,anchors,NativePreloadPlacement::BeforeAnchor);
    Require(anchors.size()==scriptPreloads.size(),"Physics script preload Renderer missing");
   }
   auto& list=ArrayValue(t,Child(t,bundle,"m_PreloadTable"));std::vector<Value> next;std::vector<size_t> offsets{0};std::set<int64_t> covered;
   for(const auto& item:list.children){next.push_back(item);auto ref=NullableReference(t,item,layout,cab);auto f=ref.first==cab?preloads.find(ref.second):preloads.end();if(f!=preloads.end()){covered.insert(ref.second);for(const auto& extra:f->second){auto p=ArrayElement(t,list);SetReference(t,p,extra,layout,cab);next.push_back(std::move(p));}}offsets.push_back(next.size());}
   Require(covered.size()==preloads.size(),"Physics target Renderer missing from preload closure");auto update=[&](Value& info){auto& start=Child(t,info,"preloadIndex");auto& count=Child(t,info,"preloadSize");auto a=Integer(start),b=Integer(count);Require(a<offsets.size()&&b<offsets.size()-a,"Physics preload interval differs");SetInteger(t,start,offsets[size_t(a)]);SetInteger(t,count,offsets[size_t(a+b)]-offsets[size_t(a)]);};
   for(const char* field:{"m_Container","m_HashContainer"})for(auto& row:ArrayValue(t,Child(t,bundle,field)).children)update(Child(t,row,"second"));update(Child(t,bundle,"m_MainAsset"));list.children=std::move(next);list.count=list.children.size();changed.insert(id);
  }}
 Bytes Finish(const AuthorByteSpans* inputOrigins,AuthorByteSpans* outputOrigins){
  for(auto& row:preloads){auto& dependencies=row.second;std::sort(dependencies.begin(),dependencies.end());dependencies.erase(std::unique(dependencies.begin(),dependencies.end()),dependencies.end());}
  Preloads();std::map<int64_t,AuthorByteSpans> objectOrigins;for(auto id:changed)encodedChanges[id]=EncodeValue(Schema(id),Tree(id),outputOrigins?&objectOrigins[id]:nullptr);for(auto& object:added)object.bytes=EncodeValue(Schema(object.id),Tree(object.id),outputOrigins?&objectOrigins[object.id]:nullptr);if(project)return {};return BuildSerialized(bytes,layout,encodedChanges,added,{},types,scripts,inputOrigins,&objectOrigins,outputOrigins);
 }
 public:
 MemberBuilder(const Bytes& b,const std::string& c,const Package& p,const AssetIndex& a,const std::vector<Document>& d,const std::set<Identity>* selectedTargets=nullptr):bytes(b),cab(c),package(p),assets(a),documents(d),relevantTargets(selectedTargets),layout(ParseSerialized(b)){for(const auto& o:layout.objects)typeIds[o.first]=o.second.type;}
 MemberBuilder(SerializedLayout metadata,const std::string& c,const Package& p,const AssetIndex& a,const std::vector<Document>& d,Project fields,std::function<Value(int64_t)> object,const std::set<Identity>* selectedTargets=nullptr):bytes(EmptySource()),cab(c),package(p),assets(a),documents(d),relevantTargets(selectedTargets),layout(std::move(metadata)),project(std::move(fields)),decode(std::move(object)){Require(project&&decode,"projected Physics source absent");for(const auto& o:layout.objects)typeIds[o.first]=o.second.type;}
 void SetSkeletonUses(const SkeletonUses& uses){skeletonUses=&uses;}
 void SetRetargetPalettes(const std::vector<MeshConsumer>& consumers,const std::vector<BuiltMeshPart>& parts){
  retargetConsumers=&consumers;retargetParts=&parts;
 }
 Bytes Build(const AuthorByteSpans* inputOrigins=nullptr,AuthorByteSpans* outputOrigins=nullptr,
     const std::vector<MeshConsumer>* matchedConsumers=nullptr,
     const std::vector<RendererPartWrite>* meshRenderers=nullptr){Require(!built,"Physics member builder reused");built=true;Require(!project||(!inputOrigins&&!outputOrigins),"projected Physics cannot use full input provenance");sourceOrigins=inputOrigins;
  if(meshRenderers){
   Hierarchy();PopulateMeshCloths(*meshRenderers);
   if(added.empty()){if(outputOrigins)*outputOrigins=inputOrigins?*inputOrigins:AuthorByteSpans{};return bytes;}
   return Finish(inputOrigins,outputOrigins);
  }
  std::set<NativeReference> refs;std::map<NativeReference,Identity> targets;for(const auto& d:documents)for(const auto& g:d.groups)if(!g.MeshCloth())for(const auto& target:g.targets){if(relevantTargets&&!relevantTargets->count(target))continue;Require(package.targetIndex.count(target)&&assets.count(target),"Physics Mesh is not a current INI replacement target");const auto& asset=assets.at(target);auto reference=CanonicalSerializedAssetReference({asset.cab,asset.pathId});targets[reference]=target;refs.insert(reference);}
  std::vector<MeshConsumer> consumers;
  if(matchedConsumers){
   for(const auto& consumer:*matchedConsumers)
    if(refs.count(CanonicalSerializedAssetReference(consumer.mesh)))consumers.push_back(consumer);
  }else consumers=ProjectedMeshConsumers(layout,cab,refs,[&](int64_t id,const std::set<std::string>& fields){return project?project(id,fields):ObjectFields(bytes,layout,id,fields);},SerializedAssetCabKey);
  if(consumers.empty()&&(!skeletonUses||skeletonUses->empty())){if(outputOrigins)*outputOrigins=inputOrigins?*inputOrigins:AuthorByteSpans{};return bytes;}Hierarchy();CollectNativePalettes();
  for(const auto& d:documents){if(!d.animationSkeleton.empty())continue;std::map<int64_t,std::pair<int64_t,std::vector<const Group*>>> scopes;
   auto mounts=OptionalColliderMounts(d);
   for(const auto& consumer:consumers)for(const auto& g:d.groups)if(!g.MeshCloth()&&g.targets.count(targets.at(CanonicalSerializedAssetReference(consumer.mesh)))){auto anchor=Anchor(consumer.renderer,d,g,mounts);auto& scope=scopes[anchor];if(!scope.first)scope.first=consumer.renderer;if(std::find(scope.second.begin(),scope.second.end(),&g)==scope.second.end())scope.second.push_back(&g);}
   for(const auto& scope:scopes)Populate(scope.first,scope.second.first,d,scope.second.second,mounts);
  }
  if(skeletonUses)for(const auto& row:*skeletonUses)for(const auto& use:row.second)PopulateSkeleton(row.first,use);
  for(const auto& d:documents){
   if(d.animationSkeleton.empty()||std::all_of(d.groups.begin(),d.groups.end(),[](const auto& group){return group.MeshCloth();}))continue;
   Require(skeletonUses,"animation Physics requires the assembled Skeleton");
   std::map<int64_t,std::pair<int64_t,std::vector<const Group*>>> scopes;
   for(const auto& consumer:consumers){
    auto uses=skeletonUses->find(consumer.renderer);
    if(uses==skeletonUses->end())continue;
    const auto& target=targets.at(CanonicalSerializedAssetReference(consumer.mesh));
    for(const auto& use:uses->second){
     if(use.id!=d.animationSkeleton||!use.additive)continue;
     const auto root=authorRigRoots.find({consumer.renderer,use.part});
     Require(root!=authorRigRoots.end(),"animation Physics must target an independent Skeleton");
     auto& [renderer,groups]=scopes[root->second];
     if(!renderer)renderer=consumer.renderer;
     for(const auto& group:d.groups)
      if(!group.MeshCloth()&&group.targets.count(target)&&std::find(groups.begin(),groups.end(),&group)==groups.end())groups.push_back(&group);
    }
   }
   for(const auto& [anchor,scope]:scopes)if(!scope.second.empty())Populate(anchor,scope.first,d,scope.second,{});
  }
  PublishRetargetRoutes();
  PopulateClothSelections();
  return Finish(inputOrigins,outputOrigins);
 }
 const SerializedLayout& OutputLayout()const{Require(built,"Physics metadata requested before Build");return layout;}
 AuthorBoneSlots TakeAuthorBoneSlots(){Require(built,"author Bone slots requested before Build");return std::move(authorBoneSlots);}
 AuthorRigRoots TakeAuthorRigRoots(){Require(built,"author rig roots requested before Build");return std::move(authorRigRoots);}
 const std::vector<Bytes>& AddedTypes()const{return types;}
 const std::vector<Bytes>& AddedScripts()const{return scripts;}
 std::map<int64_t,Bytes> TakeChanges(){Require(built,"Physics changes requested before Build");return std::move(encodedChanges);}
 std::vector<AddedObject> TakeAdded(){Require(built,"Physics additions requested before Build");return std::move(added);}
};
inline bool Build(EndfieldInput::Bundle& bundle,const Package& package,const AssetIndex& assets,const std::vector<Document>* prepared=nullptr,const std::set<Identity>* relevantTargets=nullptr){auto local=prepared?std::vector<Document>{}:Documents(package);const auto& documents=prepared?*prepared:local;if(documents.empty())return false;bool changed=false;for(auto& member:bundle.members)if(SerializedHeader(member.bytes)){auto built=MemberBuilder(member.bytes,member.name,package,assets,documents,relevantTargets).Build(&member.origins,&member.origins);if(built!=member.bytes){member.bytes=std::move(built);changed=true;}}return changed;}
inline Bytes Build(const Bytes& input,const Package& package,const AssetIndex& assets,const std::vector<Document>* prepared=nullptr,const std::set<Identity>* relevantTargets=nullptr){auto local=prepared?std::vector<Document>{}:Documents(package);const auto& documents=prepared?*prepared:local;if(documents.empty())return input;auto bundle=EndfieldInput::Decode(input);return Build(bundle,package,assets,&documents,relevantTargets)?EndfieldInput::Encode(input,bundle.members):input;}
} // namespace EiemPhysicsInput

#include "../../src/eiem_resource_entry.cpp"
#include "../../src/legacy/eiem_vfs_catalog.h"
#include <iostream>
using namespace Entry;
namespace Test {
void *propertyArrayClass=(void*)0xAB00,*propertyElementClass=(void*)0xAB01;
std::set<void*> propertyArrays;
std::vector<int32_t> propertyIds{314};std::map<int32_t,void*> propertyTextures;int propertyElementWidth=4;
bool shaderSupported=true;int shaderPasses=2;std::string shaderLabel="Fixture/Character";
void *source=(void*)0x1000,*candidate=(void*)0x1001,*oldRoot=(void*)0x1002,*newRoot=(void*)0x1003,*restoredRoot=(void*)0x1004;
void *lazyCandidate=(void*)0x1008,*lazyRoot=(void*)0x1009;
void *model=(void*)0x1010,*entity=(void*)0x1011,*instance=(void*)0x1012,*manager=(void*)0x1013,*effect=(void*)0x1014;
void *world=(void*)0x1110,*performManager=(void*)0x1111;
bool performActive=false,performPropAlive=false,stalePerformProp=false,unrelatedPerformActive=false;
unsigned performStops=0;
bool characterAnimation=false,performIdleHeld=true,performDashHeld=true;
unsigned performIdlePreloads=0,performDashPreloads=0;
void* characterAnimationClass=(void*)0x2110;
void *helper=(void*)0x1015,*mainPart=(void*)0x1016;
void *auxiliaryRenderer=(void*)0x101d,*auxiliaryHelper=(void*)0x101e;
void *modelClass=(void*)0x2011,*delegateClass=(void*)0x2012,*loadCallback=(void*)0x2013;
void* gameObjectClass=(void*)0x2014;void* resourceSource=(void*)0x1000;std::string resourceLabel="assets/model.prefab";
uint64_t pathHashValue=0,fixtureProxyHash=0;void* proxyCloneResult=nullptr;
void *assetProxyObject=(void*)0x2015,*assetProxyClass=(void*)0x2016;bool instanceHandle=false;
bool directPartFixture=false,partUsesPool=true,partHandleLive=true,rawProxyUnloaded=false,rawUnloadDelayed=false;
int rawProxyRefs=1;unsigned rawReloads=0;
void *weaponPart=(void*)0x2080,*weaponConfig=(void*)0x2081,*weaponPartClass=(void*)0x2082;
void *oldWeaponRoot=(void*)0x2083,*newWeaponRoot=(void*)0x2084,*weaponTransform=(void*)0x2085,*weaponRoot=nullptr;
bool parentWeaponFixture=false;std::map<void*,uint64_t> fixturePathHashes;
void *uiWeaponType=(void*)0x2090,*uiWeaponOwner=(void*)0x2091,*uiWeaponBundle=(void*)0x2092,*uiWeaponList=(void*)0x2093;
bool uiWeaponHeld=false;
void *unrelatedRenderer=(void*)0x1100,*unrelatedHelper=(void*)0x1101,*unrelatedEntity=(void*)0x1102,*unrelatedModel=(void*)0x1103,*unrelatedRoot=(void*)0x1104;
void *unrelatedPart=(void*)0x1105,*unrelatedConfig=(void*)0x1106;
std::vector<void*> sceneRenderers;
std::map<void*,std::vector<void*>> controlRenderers;
void *animation=(void*)0x1017,*animationData=(void*)0x1018,*animator=(void*)0x1019,*weapons=(void*)0x101a,*audio=(void*)0x101b,*audioClass=(void*)0x2010;
void* animationRoot=(void*)0x1002;unsigned animationRebinds=0,weaponUnloads=0,weaponReloads=0,weaponRemounts=0,audioInvalidations=0;
bool animationInvalidUntilRebind=false;
void* weaponMountRoot=(void*)0x1002;void* weaponRequestMountRoot=nullptr;
std::vector<int> consumerCalls;
std::map<void*,std::vector<uint64_t>> dependencyLists;
std::map<uint64_t,std::vector<uint64_t>> nativeDependencyLists;
std::map<std::string,uint64_t> dependencyNames;uint64_t dependencyHash=0;bool dependencyHashDiffers=false;void* dependencyManifest=(void*)0x7000;
Bytes dependencyMapped;unsigned dependencyManifestReads=0,dependencyNameChecks=0;
unsigned missingManifestPaths=0,missingManifestSubassets=0;
uint64_t materialVfsBundle=0,materialVfsAsset=0;
uint64_t materialVfsOnlyPath=0;
std::map<uint64_t,std::pair<uint64_t,uint64_t>> materialVfsRoutes;
void BuildDependencyManifest(){
 namespace D=StartupDependencies;
 const size_t data=16+dependencyNames.size()*D::api.bundleSize;dependencyMapped.assign(data,0);size_t i=0;
 for(const auto& row:dependencyNames){size_t record=16+i++*D::api.bundleSize;int32_t offset=int32_t(dependencyMapped.size()-data),length=int32_t(row.first.size()*sizeof(wchar_t));
  memcpy(dependencyMapped.data()+record+D::api.bundleNameOffset,&offset,sizeof(offset));memcpy(dependencyMapped.data()+record+D::api.bundleKeyOffset,&row.second,sizeof(row.second));
  auto start=dependencyMapped.size();dependencyMapped.resize(start+sizeof(length)+length);memcpy(dependencyMapped.data()+start,&length,sizeof(length));for(size_t c=0;c<row.first.size();++c){wchar_t value=wchar_t(row.first[c]);memcpy(dependencyMapped.data()+start+sizeof(length)+c*sizeof(value),&value,sizeof(value));}
 }
}
int nativeFactory=1;bool ignoreCandidate=false;
void* cloneOperation=(void*)0x2F00;unsigned cloneResultReads=0;
bool recordPartFinished=false,completePartLoading=true,internalMainModelLoad=false;
bool typedAudioOnly=false;
bool displayOverride=false;unsigned overrideReleases=0;
void* callbackTarget=(void*)0x1010;
void *oldTexture=(void*)0x4103,*newTexture=(void*)0x4104,*textureValue=(void*)0x4103;bool identitySameMesh=false;
void *factoryParent=(void*)0x4100,*factoryPosition=(void*)0x4101,*factoryRotation=(void*)0x4102;
void *oldRenderer=(void*)0x1020,*newRenderer=(void*)0x1021,*oldMesh=(void*)0x1022,*newMesh=(void*)0x1023;
bool staticRenderers=false;void *skinClass=(void*)0x2020,*staticClass=(void*)0x2021,*filterObject=(void*)0x2022;
unsigned staticSkinCalls=0;unsigned char staticEnabled=1;
void *uiLoader=(void*)0x2050,*uiDictionary=(void*)0x2051,*uiClosure=(void*)0x2052,*uiCallback=(void*)0x2053,*uiProxy=(void*)0x2054;
void *uiObjectClass=(void*)0x2057,*uiBooleanClass=(void*)0x2058,*uiFactory=(void*)0x2059,*uiPage=(void*)0x205a;
void* uiLuaManager=(void*)0x205b;
void *uiLuaKey=(void*)0x205c,*uiEncryptedCode=(void*)0x205d;void* uiPlainCode=nullptr;bool uiEncryptedOnly=false,uiEncodingMismatch=false;unsigned uiEncryptions=0;
void* uiLuaException=(void*)0x205e;bool uiLuaRaises=false;
void* uiRequestCallback=nullptr;unsigned uiPageBinds=0,uiPageReleases=0,nullDelegateTargetCalls=0;bool uiPageAvailable=true,uiPageReject=false;
std::set<void*> uiOwned;void* uiRoot=nullptr;unsigned uiCallbacks=0,uiUnloads=0;bool uiInline=false;
void* uiCompletionDelegate=(void*)0x2055;void* uiProxyRoot=nullptr;void* uiResultRoot=nullptr;bool creatingUI=false,uiLateInstantiate=false;void* uiUntrackedClass=(void*)0x2056;bool uiNativeReady=false,uiDelayed=false,uiCancelled=false;unsigned uiCancelledCompletions=0;
void *material=(void*)0x1030,*shader=(void*)0x1031,*bone=(void*)0x1032,*pathValue=(void*)0x1033,*leaseHandle=(void*)0x1034;
void *createRequest=(void*)0x1040,*bundle=(void*)0x1041,*assetRequest=(void*)0x1042;
void *handleClass=(void*)0x2000,*pathClass=(void*)0x2001,*instanceClass=(void*)0x2002,*configClass=(void*)0x2003,*configBox=(void*)0x2004;
void *prefabTransform=(void*)0x3000,*skeletonRoot=(void*)0x3010,*bip=(void*)0x3020,*renderTransform=(void*)0x3030;
void *left=(void*)0x3040,*right=(void*)0x3050,*leftBone=(void*)0x3060,*rightBone=(void*)0x3070,*foreignRoot=(void*)0x3080;
std::map<void*,void*> transformParents;
std::map<void*,bool> scheduleDone;
std::map<void*,void*> scheduleBundles;
unsigned opened=0,leaseRequests=0,sceneQueries=0;
unsigned aliveCalls=0;
unsigned profiledInvokes=0,profiledFields=0,profiledBoxes=0;
unsigned textureEnumerations=0,texturePropertyReads=0,identityRendererCopies=1;
void* byteClass=(void*)0xAA10;unsigned memoryCalls=0,fileFallbackCalls=0;
std::set<void*> unloadedStreamBundles;
std::vector<void*>* identityUnloaded=nullptr;
unsigned prefabProxyUnloadCalls=0;bool prefabProxyUnloadAllowed=true;
std::set<void*> waitingPrefabProxies;
std::set<void*> unloadedPrefabProxies;
std::map<void*,std::vector<unsigned char>> prefabProxyUnloadPlan;
std::map<void*,size_t> prefabProxyUnloadIndex;
std::function<void(void*)> nativeAliveCallback;
std::map<uint32_t,void*> handles;uint32_t sequence=0;
unsigned cloneCalls=0,removeCalls=0,discardCalls=0,loadCalls=0,followCalls=0,disposeCalls=0,unloadCalls=0;
std::map<void*,std::pair<const unsigned char*,int64_t>> nativeStreams;
bool managersStatic=true;
bool hasInstance=true;unsigned instanceCalls=0;
unsigned char yes=1,no=0,done=0;int two=2,zero=0,badVertex=7,id=0;
RuntimeCharacterSurface::PerDraw weatherData{};
bool rejectVertex=false,sourceAlive=true,throwDispose=false,hasHelper=true,hasEntity=true,hasModel=true,hasPart=true,released=false,helperMatches=true,rendererInside=true;
std::string modelPath="assets/model.prefab";void* currentRoot=oldRoot;
std::vector<std::unique_ptr<Bytes>> storage;
void* StringValue(const std::string& value){
 auto b=std::make_unique<Bytes>(20+value.size()*2);int count=int(value.size());memcpy(b->data()+16,&count,4);
 for(size_t i=0;i<value.size();++i){uint16_t c=uint8_t(value[i]);memcpy(b->data()+20+i*2,&c,2);}auto p=b->data();storage.push_back(std::move(b));return p;
}
void* Array(void* value){auto b=std::make_unique<Bytes>(40);uint64_t count=1;memcpy(b->data()+24,&count,8);memcpy(b->data()+32,&value,8);auto p=b->data();storage.push_back(std::move(b));return p;}
void* Array(const std::vector<void*>& values){auto b=std::make_unique<Bytes>(32+values.size()*8);uint64_t count=values.size();memcpy(b->data()+24,&count,8);if(count)memcpy(b->data()+32,values.data(),count*8);auto p=b->data();storage.push_back(std::move(b));return p;}
void* PropertyIds(){auto b=std::make_unique<Bytes>(32+propertyIds.size()*4);uint64_t count=propertyIds.size();memcpy(b->data()+24,&count,8);if(count)memcpy(b->data()+32,propertyIds.data(),count*4);auto p=b->data();propertyArrays.insert(p);storage.push_back(std::move(b));return p;}
uint32_t Root(void* p,bool){handles[++sequence]=p;return sequence;}
void* Target(uint32_t h){return handles.at(h);}
void Free(uint32_t h){Require(handles.erase(h)==1,"fixture handle double free");}
void* GetClass(void* p){if(p==weaponPart)return weaponPartClass;if(p==weaponConfig)return configClass;if(p==oldWeaponRoot||p==newWeaponRoot)return gameObjectClass;if(fixturePathHashes.count(p))return pathClass;if(p==animation&&characterAnimation)return characterAnimationClass;if(p==&yes||p==&no)return uiBooleanClass;if(p==uiProxy)return uiUntrackedClass;if(p==oldRenderer||p==newRenderer||p==unrelatedRenderer||p==auxiliaryRenderer)return staticRenderers?staticClass:skinClass;return propertyArrays.count(p)?propertyArrayClass:p==assetProxyObject?assetProxyClass:(p==source||p==candidate||p==lazyCandidate||p==unrelatedRoot||p==oldRoot||p==newRoot||p==restoredRoot||p==lazyRoot)?gameObjectClass:p==audio?audioClass:(p==model||p==unrelatedModel)?modelClass:p==loadCallback?delegateClass:p==leaseHandle?handleClass:p==pathValue?pathClass:(p==configBox||p==unrelatedConfig)?configClass:instanceClass;}
void* Fields(void*,void** it){auto n=uintptr_t(*it);if(n==22)return nullptr;*it=(void*)(n+1);return (void*)(n+1);}
const char* FieldName(void* f){const char* names[]={"","modelManager","effectManager","m_entity","m_mainPart","m_cfg","usePersistentPool","modelPath","m_model","m_loadFinishCb","hash","m_untrackedHandle","m_instance2AssetHandle","<>4__this","parent","callback","requestId","m_disposed","items","size","usePool","m_assetHandle","m_modelComponent"};return names[uintptr_t(f)];}
const char* TypeName(void* t){const char* names[]={"","Beyond.Gameplay.View.ModelManager","Beyond.Gameplay.EffectManager","Beyond.Gameplay.Core.Entity","Beyond.Gameplay.View.ComplexModelViewPart","Beyond.Gameplay.View.BaseModelViewPartData","System.Boolean","System.String","UnityEngine.GameObject","System.Action<System.Boolean,Beyond.Gameplay.View.BaseModelViewPart>","System.UInt64","Beyond.Resource.FAssetProxyUntrackedHandle","Dictionary","Beyond.UI.UIModelLoader","UnityEngine.Transform","System.Action<UnityEngine.GameObject>","System.Int32","System.Boolean","Array","System.Int32","System.Boolean","Beyond.Resource.FAssetProxyHandle","Beyond.Gameplay.View.IModelComponent"};return names[uintptr_t(t)];}
int FieldFlags(void* f){return (f==(void*)1||f==(void*)2)&&managersStatic?0x16:0x6;}
void FieldValue(void* self,void* f,void* out){++profiledFields;Require(!(FieldFlags(f)&0x10)&&self,"instance getter used for a static field");
 if(f==(void*)22){Require(self==weaponPart,"weapon model ownership read from another part");*(void**)out=parentWeaponFixture?model:nullptr;return;}
 if(f==(void*)188){Require(self==uiWeaponOwner,"UI weapon list read from another owner");*(void**)out=uiWeaponHeld?uiWeaponList:nullptr;return;}
 if(f==(void*)189){Require(self==uiWeaponBundle,"UI weapon path read from another bundle");*(void**)out=StringValue(modelPath);return;}
 if(f==(void*)20){*(unsigned char*)out=self==weaponConfig?false:partUsesPool;return;}
 if(f==(void*)21){memset(out,0,64);return;}
 if(f==(void*)160){Require(self==instance,"world field read on another receiver");*(void**)out=world;return;}
 if(f==(void*)161){Require(self==world,"perform manager field read on another world");*(void**)out=performManager;return;}
 if(f==(void*)150){*(void**)out=dependencyManifest;return;}
 if(f==(void*)151){*(void**)out=dependencyMapped.empty()?nullptr:dependencyMapped.data();return;}
 if(f==(void*)152){*(int64_t*)out=int64_t(dependencyMapped.size());return;}
 if(f==(void*)153){*(void**)out=dependencyMapped.data()+16+dependencyNames.size()*StartupDependencies::api.bundleSize;return;}
 if(f==(void*)154){++dependencyManifestReads;memset(out,0,StartupDependencies::api.arraySize);int32_t count=int32_t(dependencyNames.size());auto head=dependencyMapped.data()+16;memcpy((char*)out+StartupDependencies::api.arrayCount,&count,sizeof(count));memcpy((char*)out+StartupDependencies::api.arrayHead,&head,sizeof(head));return;}
 if(f==(void*)18){std::vector<void*> values;for(auto value:dependencyLists.at(self))values.push_back((void*)value);auto array=Array(values);propertyArrays.insert(array);*(void**)out=array;return;}
 if(f==(void*)19){*(int*)out=int(dependencyLists.at(self).size());return;}
 if(f==(void*)12){*(void**)out=uiDictionary;return;}if(f==(void*)13){*(void**)out=uiLoader;return;}if(f==(void*)14){*(void**)out=factoryParent;return;}if(f==(void*)15){*(void**)out=uiRequestCallback;return;}if(f==(void*)16){*(int*)out=7;return;}if(f==(void*)17){*(bool*)out=false;return;}
 if(f==(void*)11){memset(out,0,64);return;}if(f==(void*)10){*(uint64_t*)out=fixturePathHashes.count(self)?fixturePathHashes.at(self):pathHashValue;return;}if(f==(void*)5){memset(out,0,64);memcpy(out,&self,8);return;}if(f==(void*)6){*(unsigned char*)out=0;return;}
 if(f==(void*)8&&self==weaponPart){*(void**)out=weaponRoot;return;}
 if(f==(void*)7&&self==weaponConfig){*(void**)out=StringValue("assets/weapon.prefab");return;}
 auto v=f==(void*)1?manager:f==(void*)2?effect:f==(void*)3?(self==unrelatedHelper?unrelatedEntity:hasEntity?entity:nullptr):f==(void*)4?(self==unrelatedModel?unrelatedPart:hasPart?mainPart:nullptr):f==(void*)7?StringValue(self==unrelatedConfig?"assets/unmodified-character.prefab":modelPath):self==unrelatedPart?unrelatedRoot:currentRoot;memcpy(out,&v,8);}
void StaticFieldValue(void* f,void* out){Require((FieldFlags(f)&0x10)&&(f==(void*)1||f==(void*)2),"static getter used for an instance field");auto v=f==(void*)1?manager:effect;memcpy(out,&v,8);}
void* NativeClone(void* p){++cloneCalls;return p==lazyCandidate?lazyRoot:p==candidate&&!ignoreCandidate?(creatingUI&&uiResultRoot?uiResultRoot:newRoot):restoredRoot;}
void* NativePosition(void* p,void* position,void* rotation){Require(position==factoryPosition&&rotation==factoryRotation,"Instantiate position/rotation changed");return NativeClone(p);}
void* NativeParentPosition(void* p,void* parent,void* position,void* rotation){Require(parent==factoryParent,"Instantiate parent changed");return NativePosition(p,position,rotation);}
void* NativeParent(void* p,void* parent,bool world){Require(parent==factoryParent&&world,"Instantiate parent/world-space flag changed");return NativeClone(p);}
void* NativeAsync(void* p,int count,void* parent,void* position,void* rotation){Require(count==1,"Instantiate async count changed");return NativeParentPosition(p,parent,position,rotation);}
void* NativeCreate(void* p){
 using namespace FullResourceReload;
 switch(nativeFactory){
 case 0:return Clone(p);case 1:return Instantiate(p,factoryPosition,factoryRotation);
 case 2:return InstantiateParent(p,factoryParent,factoryPosition,factoryRotation);
 case 3:return InstantiateImmediate(p,factoryParent,true);case 4:return InstantiateAsync(p,1,factoryParent,factoryPosition,factoryRotation);
 default:return CloneParent(p,factoryParent,true);
 }
}
void* Mesh(void* renderer){return renderer==newRenderer||identitySameMesh?newMesh:oldMesh;}
void* Invoke(void* method,void* self,void** args,void** exception){
 ++profiledInvokes;
 *exception=nullptr;auto m=uintptr_t(method);
 if(m==181){++missingManifestPaths;return &no;} // dependency-only Mesh has no standalone asset entry.
 if(m==3918){++missingManifestSubassets;return &no;}
 if(m==183){Require(self==dependencyManifest&&args&&args[1],"material lookup fixture ABI differs");auto route=materialVfsRoutes.find(*(uint64_t*)args[0]);
  if(route!=materialVfsRoutes.end()){memcpy(args[1],&route->second.first,8);memcpy((char*)args[1]+8,&route->second.second,8);return &yes;}
  if(materialVfsOnlyPath&&*(uint64_t*)args[0]!=materialVfsOnlyPath)return &no;
  memcpy(args[1],&materialVfsBundle,8);memcpy((char*)args[1]+8,&materialVfsAsset,8);return &yes;}
 if(m==182){Require(self==cloneOperation,"clone result getter received a GameObject instead of its operation");++cloneResultReads;return Array(restoredRoot);}
 if(m==140){dependencyLists[self].clear();return nullptr;}
 if(m==141){dependencyLists.at(self).push_back(*(uint64_t*)args[0]);return nullptr;}
 if(m==142){dependencyHash=dependencyNames.at(String(args[0]));if(dependencyHashDiffers)dependencyHash^=0x7000000000000000ULL;return &dependencyHash;}
 if(m==143){++dependencyNameChecks;for(const auto& row:dependencyNames)if(row.second==*(uint64_t*)args[0])return StringValue(row.first);return nullptr;}
 if(m==144)return dependencyManifest;
 if(m==0xA101){Require(!self&&String(args[0])=="_DisableRainEffectOnMaterial","wrong weather compatibility property");return &two;}
 if(m==0xA102){Require(self==material&&*(int*)args[0]==two,"weather checked an unrelated material property");return &yes;}
 if(m==1)return &yes;
 if(m==2){++aliveCalls;auto p=args[0];if(nativeAliveCallback){auto callback=std::move(nativeAliveCallback);callback(p);}return !p||(p==source&&!sourceAlive)||unloadedStreamBundles.count(p)?&no:&yes;}
 if(m==3){id=int(uintptr_t(self));return &id;}
 if(m==4)return StringValue(self==shader?shaderLabel:self==material?"body":self==skeletonRoot?"Root":self==bip?"Bip001":self==left?"Left":self==right?"Right":(self==bone||self==leftBone||self==rightBone)?"Bone":"marker");
 if(m==5){auto found=controlRenderers.find(self);if(found!=controlRenderers.end())return Array(found->second);auto renderer=self==unrelatedRoot?unrelatedRenderer:self==newRoot||self==uiResultRoot||self==candidate||self==lazyCandidate?newRenderer:oldRenderer;return Array(std::vector<void*>(identityRendererCopies,renderer));}
 if(m==187){Require(self==uiWeaponList,"UI weapon count queried another list");static int count=1;return &count;}
 if(m==188){Require(self==uiWeaponList&&*(int*)args[0]==0,"UI weapon list index ABI differs");return uiWeaponBundle;}
 if(m==6)return self==newMesh&&rejectVertex?&badVertex:&two;
 if(m==7)return &zero;
 if(m==8){Require(!staticRenderers,"static Renderer called get_bones");++staticSkinCalls;return Array(bone);}
 if(m==9)return Array(staticRenderers?std::vector<void*>{}:std::vector<void*>{nullptr});
 if(m==10){Require(!staticRenderers,"static Renderer called get_rootBone");++staticSkinCalls;return bone;}
 if(m==107){Require(args&&args[0]==(void*)109,"static MeshFilter query used wrong type");return filterObject;}
 if(m==108){Require(self==filterObject,"static getter used Renderer instead of MeshFilter");return newMesh;}
 if(m==110)return &staticEnabled;
 if(m==111){Require(self==uiDictionary,"UI ownership query used another loader dictionary");return uiOwned.count(args[0])?&yes:&no;}
 if(m==112)return uiProxyRoot;
 if(m==113){Require(self==uiCallback&&args&&uiOwned.count(args[0]),"UI completion bypassed game loader ownership");++uiCallbacks;if(uiCallbacks==1)uiRoot=args[0];return nullptr;}
 if(m==114)return FullResourceReload::UILoad(self,args[0],args[1],nullptr);
 if(m==115){FullResourceReload::UIUnload(self,args[0],nullptr);return nullptr;}
 if(m==116){if(!uiDelayed)FullResourceReload::UIComplete(uiClosure,uiProxy,nullptr);return nullptr;}
 if(m==117){static int request;request=FullResourceReload::UIAsync(self,args[0],args[1],args[2],nullptr);return &request;}
 if(m==119){Require(self==uiLuaManager,"DoString was invoked without the game's LuaManager instance");return uiEncryptedOnly&&args[0]!=uiEncryptedCode?nullptr:Array(uiFactory);}
 if(m==122){Require(!self,"LuaManager getter was invoked as an instance method");return uiLuaManager;}
 if(m==123){Require(!self,"Lua cipher getter must be static");return uiLuaKey;}
 if(m==124){Require(!self&&args[1]==uiLuaKey,"UI adapter encoding did not use the live game's cipher key");uiPlainCode=args[0];++uiEncryptions;return uiEncryptedCode;}
 if(m==125){Require(!self&&args[0]==uiEncryptedCode,"UI adapter round trip used different encoded content");return uiEncodingMismatch?StringValue("different script"):uiPlainCode;}
 if(m==126){Require(!self,"UI code equality must be static");return args[0]==args[1]?&yes:&no;}
 if(m==127){Require(self==uiLuaException,"UI exception formatting used a different exception");return StringValue("HyperLua undeclared panel member: go");}
 if(m==120){if(uiLuaRaises){*exception=uiLuaException;return nullptr;}auto values=FullResourceReload::ReferenceArray(args[0]);if(self==uiFactory){Require(values.size()==2&&values[0]==uiLoader&&values[1]==uiRoot,"UI page lookup used another owner");return Array(uiPageAvailable?uiPage:nullptr);}
  Require(self==uiPage&&(values.size()==1||(values.size()==2&&!values[0]&&Entry::String(values[1])=="release")),"UI page used a different binding");if(values.size()==2)++uiPageReleases;if(!values[0])return Array(&yes);
  Require(uiOwned.count(values[0]),"page binding bypassed native loader completion");if(uiPageReject)return Array(&no);++uiPageBinds;uiRoot=values[0];return Array(&yes);}
 if(m==121){auto index=*(int*)args[1];memcpy((unsigned char*)self+32+index*8,&args[0],8);return nullptr;}
 if(m==118)return &no; // UI page activation can occur after native completion.
 if(m==11)return Array(material);
 if(m==12)return shader;
 if(m==130)return shaderSupported?&yes:&no;
 if(m==131)return &shaderPasses;
 if(m==20){++instanceCalls;return hasInstance?instance:nullptr;}
 if(m==21)return self==unrelatedModel?unrelatedRoot:currentRoot;
 if(m==22){++removeCalls;if(performActive&&performPropAlive){performPropAlive=false;stalePerformProp=true;}currentRoot=nullptr;
  if(parentWeaponFixture&&self==model)FullResourceReload::liveParts.erase(mainPart);
  if(directPartFixture&&partHandleLive){partHandleLive=false;--rawProxyRefs;if(!rawProxyRefs&&!rawUnloadDelayed)rawProxyUnloaded=true;}return nullptr;}
 if(m==155){Require(self==performManager&&args&&args[0]==entity&&!args[1],"perform exit used another entity or squad-switch reason");Require(!performActive||(currentRoot&&animationRoot==currentRoot),"perform exit ran after retiring its model/Animator");++performStops;consumerCalls.push_back(155);performActive=performPropAlive=stalePerformProp=false;return nullptr;}
 if(m==97){++overrideReleases;++removeCalls;currentRoot=nullptr;return nullptr;}
 if(m==23){Require(!currentRoot,"pool discarded before old owner released");if(FullResourceReload::api.discardHasUnloadImmediately)Require(args[1]&&*(unsigned char*)args[1]==0,"pool discard forced asset unload or omitted updated Boolean argument");++discardCalls;return nullptr;}
 if(m==24){Require(discardCalls>=removeCalls,"model loaded before path-scoped pool discard");++loadCalls;
  if(internalMainModelLoad)FullResourceReload::MainModelInternal(model,true,loadCallback,(void*)0xDC02);
  else if(recordPartFinished)FullResourceReload::PartLoading(mainPart,configBox,loadCallback,nullptr);else currentRoot=NativeCreate(source);return nullptr;}
 if(m==25){++followCalls;return nullptr;}
 if(m==26)return released?&yes:&no;
 if(m==30){++disposeCalls;if(throwDispose)throw std::runtime_error("fixture Dispose threw after side effect");return nullptr;}
 if(m==31){Require(self,"polled a null native request");auto it=scheduleDone.find(self);return it==scheduleDone.end()?&done:it->second?&yes:&no;}
 if(m==32){auto it=scheduleBundles.find(self);return it==scheduleBundles.end()?bundle:it->second;}
 if(m==33){Require(args&&*(unsigned char*)args[0]==0,"unloaded candidate objects still in use");++unloadCalls;return nullptr;}
 if(m==40){if(self==unrelatedRenderer)return foreignRoot;Require(self==oldRenderer||self==newRenderer||self==animator,"Component getter invoked on a GameObject");return renderTransform;}
 if(m==41){if(self==oldWeaponRoot||self==newWeaponRoot)return weaponTransform;Require(uiOwned.count(self)||self==uiProxyRoot||self==currentRoot||self==oldRoot||self==newRoot||self==restoredRoot||self==candidate||self==lazyCandidate||self==unrelatedRoot,"GameObject getter invoked on a Component");return prefabTransform;}
 if(m==42)return transformParents.at(self);
 if(m==50){auto request=(void*)(uintptr_t(0x8000)+ ++opened);scheduleDone[request]=false;scheduleBundles[request]=(void*)(uintptr_t(0x9000)+opened);return request;}
 if(m==87){Require(!self&&args&&args[0]&&*(uint32_t*)args[1]==0&&*(uint32_t*)args[2]==0,"archive stream Bundle load argument ABI differs");auto view=NativeBundle::StreamView(args[0]);auto native=nativeStreams.find(args[0]);if(view){unsigned char bytes[4]{};Require(view->Length()==4&&view->Read(bytes,4)==4&&memcmp(bytes,"\1\2\3\4",4)==0,"registered native view payload differs");}else if(native!=nativeStreams.end()){Require(native->second.second==4&&memcmp(native->second.first,"\1\2\3\4",4)==0,"native archive stream byte lifetime differs");}else{auto array=*(void**)args[0];size_t length=0;Require(Entry::ArrayLength(array,&length)&&length==4&&memcmp((char*)array+32,"\1\2\3\4",4)==0,"archive stream Bundle payload differs");}++memoryCalls;return Invoke((void*)50,nullptr,nullptr,exception);}
 // Match the actual IL2CPP invoker: Byte* uses args[0] itself, whereas
 // Int64 dereferences args[1]. Double-indirection hid a real startup failure.
 if(m==170){Require(self&&args&&*(int64_t*)args[1]==4,"native archive constructor length ABI differs");nativeStreams[self]={(const unsigned char*)args[0],*(int64_t*)args[1]};return nullptr;}
 if(m==88){Require(self&&args[0]&&!*(bool*)args[1],"read-only MemoryStream constructor ABI differs");*(void**)self=args[0];return nullptr;}
 if(m==51){++leaseRequests;return leaseHandle;}
 if(m==52){pathHashValue=std::hash<std::string>{}(FullResourceReload::NormalizeAssetPath(String(args[0])));
  if(parentWeaponFixture){auto bytes=std::make_unique<Bytes>(64);auto p=bytes->data();storage.push_back(std::move(bytes));fixturePathHashes[p]=pathHashValue;return p;}return pathValue;}
 if(m==53)return self==auxiliaryRenderer?auxiliaryHelper:self==unrelatedRenderer?unrelatedHelper:hasHelper?helper:nullptr;
 if(m==54)return self==unrelatedEntity?unrelatedModel:hasModel?model:nullptr;
 if(m==55)return StringValue(self==unrelatedModel?"assets/unmodified-character.prefab":modelPath);
 if(m==56)return helperMatches?helper:nullptr;
 if(m==57)return self!=foreignRoot&&rendererInside?&yes:&no;
 if(m==58)return assetRequest;
 if(m==59)return candidate;
 if(m==60)return FullResourceReload::ResourceGet(self,nullptr);
 if(m==89)return StringValue(resourceLabel);
 if(m==90){Require(String(args[0])=="assets/other.prefab","later character selected the first character's prefab label");return lazyCandidate;}
 if(m==92)return assetProxyObject;
 if(m==93)return &fixtureProxyHash;
 if(m==94)return resourceSource;
 if(m==95)return (directPartFixture||parentWeaponFixture)&&!partHandleLive?nullptr:creatingUI||instanceHandle?instance:assetProxyObject;
 if(m==184)throw std::runtime_error("raw asset unload interface was invoked without resolving its implementation");
 if(m==186){Require(self==assetProxyObject,"raw cache polled another proxy");return rawProxyUnloaded?&yes:&no;}
 if(m==185){Require(self==assetProxyObject,"raw cache read another refcount");return &rawProxyRefs;}
 if(m==99)return StringValue(modelPath);
 if(m==61)return &no;
 if(m==62){Require(discardCalls>=removeCalls,"display loaded before old root pool discard");++loadCalls;
  Require(!parentWeaponFixture||self!=weaponPart,"F10 resurrected a weapon part retired by its parent");
  if(directPartFixture){Require(rawProxyUnloaded,"direct load reused the old cached Prefab");++rawReloads;partHandleLive=true;currentRoot=newRoot;}
  else currentRoot=NativeCreate(source);FullResourceReload::PartFinished(mainPart,nullptr);return &yes;}
 if(m==63){Require(args&&args[0]==configBox,"display SetupData did not use preserved value config");FullResourceReload::PartConfigured(self,args[0],nullptr);return nullptr;}
 if(m==64)return self==unrelatedEntity?nullptr:animation;
 if(m==65)return animationData;
 if(m==66)return animator;
 if(m==67)return animationInvalidUntilRebind&&!animationRebinds?&no:animationRoot==currentRoot?&yes:&no;
 if(m==68){Require(self==animation&&args&&args[0]==animationData&&*(unsigned char*)args[1]==1,"native animation rebind did not preserve data/resume option");consumerCalls.push_back(68);++animationRebinds;animationRoot=currentRoot;
  if(characterAnimation)performIdleHeld=performDashHeld=false;return &yes;}
 if(m==156||m==157){Require(characterAnimation&&self==animation&&animationRoot==currentRoot&&currentRoot,"performance preload preceded animation setup or used another owner");consumerCalls.push_back(int(m));
  if(m==156){performIdleHeld=true;++performIdlePreloads;}else{performDashHeld=true;++performDashPreloads;}return nullptr;}
 if(m==69)return self==unrelatedEntity?nullptr:weapons;
 if(m==70){Require(self==weapons&&args&&*(unsigned char*)args[0]==1,"weapon unload arguments differ");consumerCalls.push_back(70);++weaponUnloads;
  if(parentWeaponFixture){weaponRoot=nullptr;partHandleLive=false;--rawProxyRefs;rawProxyUnloaded=!rawProxyRefs&&!rawUnloadDelayed;FullResourceReload::liveParts.erase(weaponPart);}return nullptr;}
 if(m==71){Require(animationRoot==currentRoot&&self==weapons&&*(unsigned char*)args[0]==1,"weapons reloaded before animation rebound");consumerCalls.push_back(71);weaponRequestMountRoot=weaponMountRoot;++weaponReloads;
  if(parentWeaponFixture){Require(rawProxyUnloaded,"parent rebuilt its weapon before the direct Prefab cache retired");weaponRoot=newWeaponRoot;++rawReloads;}return nullptr;}
 if(m==72){consumerCalls.push_back(72);weaponMountRoot=currentRoot;++weaponRemounts;return nullptr;}
 if(m==73)return self==unrelatedEntity?nullptr:typedAudioOnly?instance:audio;
 if(m==96){Require(args&&args[1]&&args[2]&&!*(unsigned char*)args[2],"typed game component query out/warning ABI differs");*(void**)args[1]=self==unrelatedEntity?nullptr:audio;return self==unrelatedEntity?&no:&yes;}
 if(m==74){consumerCalls.push_back(74);++audioInvalidations;return nullptr;}
 if(m==75)return textureValue;
 if(m==76||m==77){
  std::vector<void*> children;for(const auto& row:transformParents)if(row.second==self)children.push_back(row.first);
  if(m==77)return children.at(size_t(*(int*)args[0]));
  static int childCount=0;childCount=int(children.size());return &childCount;
 }
 if(m==78)return self; // Local transform/GameObject identity in this fixture.
 if(m==79){if(args[0]==uiWeaponType)return Array(uiWeaponHeld?std::vector<void*>{uiWeaponOwner}:std::vector<void*>{});Require(self==renderTransform,"direct Renderer lookup used the wrong hierarchy address");return Array(newRenderer);}
 if(m==80){++sceneQueries;return Array(sceneRenderers);}
 if(m==82){++textureEnumerations;return PropertyIds();}
 if(m==83){++texturePropertyReads;Require(self==material&&args&&args[0],"public Texture ID getter arguments absent");auto property=*(int32_t*)args[0];Require(std::find(propertyIds.begin(),propertyIds.end(),property)!=propertyIds.end(),"public Texture ID getter received wrong ABI value");auto found=propertyTextures.find(property);return found==propertyTextures.end()?textureValue:found->second;}
 if(m==84){if(!self){++nullDelegateTargetCalls;throw std::runtime_error("Delegate.get_Target invoked with a null receiver");}return self==uiCompletionDelegate?uiClosure:callbackTarget;}
 if(m==85)return self==model||self==animation?entity:unrelatedEntity;
 if(m==98){Require(!self&&args&&args[0],"prefab proxy cache invalidation used the wrong ABI");++prefabProxyUnloadCalls;
  auto proxy=args[0];auto plan=prefabProxyUnloadPlan.find(proxy);if(plan==prefabProxyUnloadPlan.end())return prefabProxyUnloadAllowed?&yes:&no;
  auto& index=prefabProxyUnloadIndex[proxy];return index<plan->second.size()&&plan->second[index++]?&yes:&no;}
 if(m==190){Require(self,"prefab unload state queried without a proxy");return unloadedPrefabProxies.count(self)?&yes:&no;}
 if(m==191)return self==instance?oldRoot:restoredRoot;
 if(m==192)return waitingPrefabProxies.count(self)?&yes:&no;
 if(m==86){Require(self&&args&&args[0]==(void*)81&&*(unsigned char*)args[1]==1,"controls queried scene objects instead of inactive model children");
  auto found=controlRenderers.find(self);return found==controlRenderers.end()?Array(self==newRoot||self==uiResultRoot?newRenderer:oldRenderer):Array(found->second);}
 throw std::runtime_error("unexpected fixture managed call: "+std::to_string(m));
}
void Setup(){
 il2cpp_gchandle_new=Root;il2cpp_gchandle_get_target=Target;il2cpp_gchandle_free=Free;il2cpp_object_get_class=GetClass;
 RuntimeShapes::Ref::weakHandle=Root;
 il2cpp_object_get_virtual_method=[](void* self,void* method)->void*{if(self==assetProxyObject&&method==(void*)184)return (void*)186;return displayOverride?(void*)97:method;};
 il2cpp_class_get_name=[](void* klass){return klass==weaponPartClass?"WeaponModelViewPart":klass==characterAnimationClass?"CharacterAnimationComponent":klass==uiBooleanClass?"Boolean":klass==skinClass?"SkinnedMeshRenderer":klass==staticClass?"MeshRenderer":klass==assetProxyClass?"AssetProxy":klass==gameObjectClass?"GameObject":klass==audioClass?"CharacterAudioComponent":klass==modelClass?"BaseModelComponent":klass==delegateClass?"Delegate":"fixture";};
 il2cpp_class_get_namespace=[](void* klass){return klass==skinClass||klass==staticClass||klass==gameObjectClass?"UnityEngine":klass==assetProxyClass?"":klass==modelClass||klass==characterAnimationClass||klass==weaponPartClass?"Beyond.Gameplay.View":klass==delegateClass||klass==uiBooleanClass?"System":"Beyond.Gameplay.Core";};
 il2cpp_object_unbox=[](void* p){return p;};il2cpp_class_get_fields=Fields;il2cpp_class_get_parent=[](void*)->void*{return nullptr;};
 il2cpp_field_get_name=FieldName;il2cpp_field_get_flags=FieldFlags;il2cpp_field_static_get_value=StaticFieldValue;il2cpp_field_get_type=[](void* p){return p;};
 il2cpp_field_get_offset=[](void* field)->size_t{return field==(void*)10?2*sizeof(void*):0;};
 il2cpp_type_get_name=TypeName;il2cpp_free=[](void*){};il2cpp_field_get_value=FieldValue;il2cpp_runtime_invoke=Invoke;
 il2cpp_class_from_type=[](void*)->void*{return configClass;};il2cpp_class_value_size=[](void* klass,uint32_t* alignment)->int32_t{*alignment=8;return klass==propertyElementClass?propertyElementWidth:64;};il2cpp_value_box=[](void* klass,void* data)->void*{++profiledBoxes;return klass==uiUntrackedClass?uiProxy:klass==handleClass?leaseHandle:*(void**)data==weaponPart?weaponConfig:*(void**)data==unrelatedPart?unrelatedConfig:configBox;};
 il2cpp_class_get_element_class=[](void* klass)->void*{return klass==propertyArrayClass?propertyElementClass:nullptr;};
 il2cpp_string_new=[](const char* value)->void*{return StringValue(value);};
 il2cpp_array_new=[](void* klass,size_t size)->void*{Require(klass==byteClass||klass==uiObjectClass,"managed array element type differs");auto b=std::make_unique<Bytes>(32+size*(klass==uiObjectClass?8:1));uint64_t count=size;memcpy(b->data()+24,&count,8);auto p=b->data();storage.push_back(std::move(b));return p;};
 RuntimeShapes::api.main=(void*)1;RuntimeShapes::api.alive=(void*)2;RuntimeShapes::api.name=(void*)4;
 RuntimeShapes::api.vertexCount=(void*)6;RuntimeShapes::api.shapeCount=(void*)7;RuntimeShapes::api.bones=(void*)8;
 RuntimeShapes::api.bindPoses=(void*)9;RuntimeShapes::api.rootBone=(void*)10;RuntimeShapes::originalMeshGetter=Mesh;
 RuntimeShapes::api.transform=(void*)40;
 RuntimeShapes::api.modelRenderers=(void*)86;RuntimeShapes::api.rendererType=(void*)81;
 auto& a=FullResourceReload::api;a.instanceId=(void*)3;a.components=(void*)5;a.materials=(void*)11;a.shader=(void*)12;
 a.texture=(void*)75;a.textureIds=(void*)82;a.textureById=(void*)83;
 a.instance=(void*)20;a.getModel=(void*)21;a.remove=(void*)22;a.discard=(void*)23;a.discardHasUnloadImmediately=true;a.loadModel=(void*)24;a.follow=(void*)25;a.released=(void*)26;
 a.animationCom=(void*)64;a.animationData=(void*)65;a.animationAnimator=(void*)66;a.animationValid=(void*)67;a.animationChange=(void*)68;
 a.animationIdlePreload=(void*)156;a.animationDashPreload=(void*)157;
 a.weaponCom=(void*)69;a.weaponUnload=(void*)70;a.weaponReload=(void*)71;a.weaponMounts=(void*)72;a.componentLookup=(void*)96;a.audioInvalidate=(void*)74;
 a.modelManager=FullResourceReload::BindObjectField(instanceClass,"modelManager","Beyond.Gameplay.View.ModelManager");
 a.effectManager=FullResourceReload::BindObjectField(instanceClass,"effectManager","Beyond.Gameplay.EffectManager");
 a.world={(void*)160,false};a.performManager={(void*)161,false};a.performExit=(void*)155;
 a.pathClass=pathClass;a.handleClass=handleClass;a.dispose=(void*)30;a.done=(void*)31;
 a.goTransform=(void*)41;a.parent=(void*)42;
 a.childCount=(void*)76;a.getChild=(void*)77;a.componentGo=(void*)78;a.directComponents=(void*)79;
 a.load=(void*)51;a.toPath=(void*)52;a.modelCom=(void*)54;a.getPath=(void*)55;a.isChild=(void*)57;
 a.delegateTarget=(void*)84;a.modelEntity=(void*)85;
 a.handlePath=(void*)89;a.assetSync=(void*)90;FullResourceReload::originalResourceGet=[](void*,void*){return resourceSource;};
 a.pathHashField=(void*)10;a.proxyAsset=(void*)92;a.proxyHash=(void*)93;a.proxyGet=(void*)94;a.proxyPath=(void*)99;
 a.proxyTryUnloadImmediately=(void*)98;
 a.proxyUnloaded=(void*)190;
 a.proxyGameObject=(void*)191;a.proxyWaitingUnload=(void*)192;
 a.rawAssetUnloaded=(void*)184;a.rawAssetRefCount=(void*)185;
 a.handleUntrackedField=(void*)11;a.handleUntrackedClass=configClass;a.untrackedAssetGet=(void*)95;
 FullResourceReload::originalProxyPreload=[](void*,bool asynchronous,void*){proxyCloneResult=asynchronous?FullResourceReload::InstantiateAsync(resourceSource,1,factoryParent,factoryPosition,factoryRotation):FullResourceReload::Clone(resourceSource);};
 a.get=(void*)60;a.error=(void*)61;a.partRelease=(void*)22;a.partLoad=(void*)62;a.partSetup=(void*)63;NativeBundle::api.assetLoad=(void*)58;NativeBundle::api.result=(void*)59;
 NativeBundle::api.done=(void*)31;NativeBundle::api.bundle=(void*)32;NativeBundle::api.unload=(void*)33;
 FullResourceReload::originalClone=NativeClone;
 FullResourceReload::originalPartFinished=[](void*,void*){};
 FullResourceReload::originalBasePartFinished=[](void*,void*){};
 FullResourceReload::originalPartReleased=[](void*,void*){currentRoot=nullptr;};
 FullResourceReload::originalComplexPartReleased=[](void* self,void* info){FullResourceReload::PartReleased(self,info);};
 FullResourceReload::originalPartLoading=[](void*,void*,void*,void*){if(completePartLoading){currentRoot=NativeCreate(source);FullResourceReload::PartFinished(mainPart,nullptr);}};
 FullResourceReload::originalPartConfigured=[](void*,void*,void*){};
 FullResourceReload::originalPartAdded=[](void*,void*,void*){};
 a.uiLoad=(void*)114;a.uiUnload=(void*)115;a.uiDictionaryContains=(void*)111;a.uiCallbackInvoke=(void*)113;a.uiUntrackedGet=(void*)112;a.uiAsyncLoad=(void*)117;a.handleUntrackedClass=uiUntrackedClass;
 a.uiActiveHierarchy=(void*)118;a.uiLuaInstance=(void*)122;a.uiLuaDo=(void*)119;a.uiLuaCall=(void*)120;a.uiArraySet=(void*)121;a.uiObjectClass=uiObjectClass;
 a.uiLuaKey=(void*)123;a.uiLuaEncode=(void*)124;a.uiLuaDecode=(void*)125;a.uiLuaCodeEquals=(void*)126;
 a.uiLuaExceptionMessage=(void*)127;
 FullResourceReload::uiWeaponDependenciesApi.componentType=RuntimeShapes::Ref::Make(uiWeaponType,false);
 FullResourceReload::uiWeaponDependenciesApi.collections.clear();
 FullResourceReload::uiLifecycleReady=true;
 FullResourceReload::originalUILoad=[](void*,void*,void*,void*)->void*{
  auto root=FullResourceReload::rebuilding?NativeCreate(source):uiRoot;uiOwned.insert(root);uiRoot=root;
  uiNativeReady=false;
  if(RuntimeShapes::enabled)RuntimeShapes::RegisterRenderer(root==newRoot?newRenderer:oldRenderer,root==newRoot?newMesh:oldMesh,false);return root;
 };
 FullResourceReload::originalUIComplete=[](void*,void*,void*){
  if(uiCancelled){++uiCancelledCompletions;return;}
  uiNativeReady=true;
  uiOwned.insert(uiProxyRoot);if(RuntimeShapes::enabled)RuntimeShapes::RegisterRenderer(uiProxyRoot==newRoot||uiProxyRoot==uiResultRoot?newRenderer:oldRenderer,uiProxyRoot==newRoot||uiProxyRoot==uiResultRoot?newMesh:oldMesh,false);
  if(uiRequestCallback){void* args[]={uiProxyRoot};void* error=nullptr;Invoke((void*)113,uiRequestCallback,args,&error);}
 };
 FullResourceReload::originalUIHandleCallback=[](void*,void*,void*){};
 FullResourceReload::originalUIAsync=[](void*,void*,void*,void* callback,void*)->int{
  uiRequestCallback=callback;creatingUI=true;uiProxyRoot=FullResourceReload::rebuilding?(uiLateInstantiate?nullptr:NativeCreate(source)):uiRoot;creatingUI=false;uiCancelled=false;
  creatingUI=true;FullResourceReload::UIHandleCallback(leaseHandle,uiCompletionDelegate,nullptr);creatingUI=false;
  if(uiInline||(FullResourceReload::rebuilding&&!uiDelayed))FullResourceReload::UIComplete(uiClosure,uiProxy,nullptr);return 7;
 };
 FullResourceReload::originalUIUnload=[](void*,void* root,void*){Require(uiOwned.erase(root)==1,"UI loader released an instance twice");++uiUnloads;
  if(uiWeaponHeld){uiWeaponHeld=false;--rawProxyRefs;if(!rawProxyRefs&&!rawUnloadDelayed)rawProxyUnloaded=true;}};
 FullResourceReload::originalUICancel=[](void*,int,void*){uiCancelled=true;};
 FullResourceReload::originalUIDispose=[](void*,void*){uiOwned.clear();uiCancelled=true;};
 FullResourceReload::originalCloneParent=NativeParent;FullResourceReload::originalInstantiate=NativePosition;FullResourceReload::originalInstantiateParent=NativeParentPosition;
 FullResourceReload::originalInstantiateImmediate=NativeParent;FullResourceReload::originalInstantiateAsync=NativeAsync;
}
std::shared_ptr<FullResourceReload::Prepared> Prepare(){
 auto prepared=std::make_shared<FullResourceReload::Prepared>();prepared->base=2;
 prepared->controls.graph=std::make_shared<const std::vector<Package>>();prepared->config=EiemEntrySettings::Prepare(EiemGlobalConfig{});
 auto plan=std::make_shared<EiemResourceReloadPlan::Plan>();plan->parts.emplace("marker",EiemResourceReloadPlan::Part{"part","marker","material",2,{"Root/Bip001/Bone"},{}});
 plan->materials.emplace("material",EiemResourceReloadPlan::Material{"body",{}});plan->roots.push_back({"assets/model.prefab",0,{{"marker",1}}});
 using namespace EiemRenderAssemblyDescription;
 EiemRenderAssemblyDescription::Source descriptor;descriptor.cab="CAB-fixture";descriptor.id=1;descriptor.renderer={Segment("marker",0),0};
 EiemRenderAssemblyDescription::Target target;target.renderer=descriptor.renderer;target.marker="marker";
 target.bones={Segment("Root",0)+Segment("Bip001",0)+Segment("Bone",0)};target.root=target.bones.front();target.hasRoot=true;
 descriptor.targets.push_back(target);plan->roots.front().assembly.sources.push_back(descriptor);
 prepared->plan=plan;return prepared;
}
FullResourceReload::Attempt MakeAttempt(){
 FullResourceReload::Attempt a;a.prepared=Prepare();a.selectedRoots.insert(0);
 FullResourceReload::Lease lease;lease.source=RuntimeShapes::Ref::Make(source,false);a.leases.push_back(lease);
 FullResourceReload::Asset asset;asset.prefab=RuntimeShapes::Ref::Make(candidate,false);a.assets.push_back(asset);
 FullResourceReload::Owner owner;owner.entity=RuntimeShapes::Ref::Make(entity,false);owner.component=RuntimeShapes::Ref::Make(model,false);owner.root=RuntimeShapes::Ref::Make(oldRoot,false);
 owner.pathHash=RuntimeShapes::Ref::Make(pathValue,false);owner.path="assets/model.prefab";owner.oldRootId=int(uintptr_t(oldRoot));owner.originalMeshes=FullResourceReload::MeshProfile(oldRoot);a.owners.push_back(owner);return a;
}
void Reset(){
 unloadedPrefabProxies.clear();
 waitingPrefabProxies.clear();fixtureProxyHash=0;
 uiWeaponHeld=false;FullResourceReload::uiWeaponDependenciesApi.collections.clear();
 directPartFixture=false;partUsesPool=true;partHandleLive=true;rawProxyUnloaded=rawUnloadDelayed=false;rawProxyRefs=1;rawReloads=0;
 parentWeaponFixture=false;weaponRoot=oldWeaponRoot;fixturePathHashes.clear();
 FullResourceReload::controlledPrefabSources.clear();FullResourceReload::pendingControlledClones.clear();
 FullResourceReload::controlledPrefabPaths.clear();FullResourceReload::pendingControlledClonePaths.clear();FullResourceReload::liveControlledClones.clear();
 FullResourceReload::liveMaterialClones.clear();FullResourceReload::pendingMaterialClones.clear();
 FullResourceReload::rawPrefabsByPath.clear();
 nullDelegateTargetCalls=0;
 performActive=performPropAlive=stalePerformProp=unrelatedPerformActive=false;performStops=0;
 characterAnimation=false;performIdleHeld=performDashHeld=true;performIdlePreloads=performDashPreloads=0;
 unloadedStreamBundles.clear();prefabProxyUnloadCalls=0;prefabProxyUnloadAllowed=true;prefabProxyUnloadPlan.clear();prefabProxyUnloadIndex.clear();
 propertyArrays.clear();propertyIds={314};propertyTextures.clear();propertyElementWidth=4;
 std::atomic_store(&FullResourceReload::routes,std::shared_ptr<const FullResourceReload::Routes>(std::make_shared<FullResourceReload::Routes>()));
 currentRoot=oldRoot;removeCalls=discardCalls=loadCalls=cloneCalls=followCalls=disposeCalls=unloadCalls=0;rejectVertex=false;sourceAlive=true;throwDispose=false;done=0;generation=2;
 animationRoot=oldRoot;animationRebinds=weaponUnloads=weaponReloads=weaponRemounts=audioInvalidations=0;animationInvalidUntilRebind=false;ignoreCandidate=false;recordPartFinished=false;completePartLoading=true;internalMainModelLoad=false;callbackTarget=model;
 weaponMountRoot=oldRoot;weaponRequestMountRoot=nullptr;consumerCalls.clear();
 identitySameMesh=false;textureValue=oldTexture;
 scheduleDone.clear();scheduleBundles.clear();opened=leaseRequests=sceneQueries=0;
 hasHelper=hasEntity=hasModel=hasPart=helperMatches=rendererInside=true;released=false;modelPath="assets/model.prefab";
 RuntimeShapes::bound.clear();RuntimeShapes::retiredNativeIntents.clear();RuntimeShapes::boundCount=0;
  FullResourceReload::sourceLeases.clear();FullResourceReload::liveParts.clear();FullResourceReload::prefabProxiesByPath.clear();FullResourceReload::prefabProxySourcesByPath.clear();
 FullResourceReload::uiPageFactory={};uiPageAvailable=true;uiPageReject=false;uiPageBinds=uiPageReleases=0;uiRequestCallback=nullptr;FullResourceReload::liveUIModels.clear();FullResourceReload::pendingUIModels.clear();FullResourceReload::uiReloadRequests.clear();FullResourceReload::uiProxyRequests.clear();uiOwned.clear();uiRoot=uiProxyRoot=oldRoot;uiResultRoot=nullptr;creatingUI=uiLateInstantiate=false;uiCallbacks=uiUnloads=uiCancelledCompletions=0;uiInline=false;uiNativeReady=false;uiDelayed=uiCancelled=false;
 std::atomic_store(&FullResourceReload::activeNative,std::shared_ptr<FullResourceReload::Attempt>{});FullResourceReload::retained.clear();
  FullResourceReload::observedPrefabs.clear();FullResourceReload::ownerRevision=0;resourceSource=source;resourceLabel="assets/model.prefab";
 instanceHandle=false;
 sceneRenderers.clear();controlRenderers.clear();
 RuntimeControls::specs.clear();RuntimeControls::Spec spec;spec.marker="marker";RuntimeControls::specs.emplace("marker",spec);
 transformParents={{prefabTransform,nullptr},{skeletonRoot,prefabTransform},{bip,skeletonRoot},{renderTransform,prefabTransform},{bone,bip},{left,bip},{right,bip},{leftBone,left},{rightBone,right},{foreignRoot,nullptr}};
}
void StagePrefabLifetimeRegression(){
 namespace S=RuntimeStage;
 namespace N=NativeBundle;
 Reset();
 const auto root=std::filesystem::current_path()/"bin"/("stage-prefab-smoke-"+std::to_string(GetCurrentProcessId()));
 std::filesystem::create_directories(root/"assets");
 const auto path=root/"assets"/"stage.ab";
 struct Cleanup {
   std::filesystem::path path,root;HANDLE event;
   decltype(N::api) api;
   decltype(il2cpp_object_new) objectNew;
   decltype(N::originalUnloadAsync) unload;
   bool views;
   RuntimeShapes::Ref prefabType;
   ~Cleanup(){
     S::slots.clear();S::authorBundles.clear();S::authorInputQueue.clear();
     CloseHandle(queueEvent);queueEvent=event;N::api=api;il2cpp_object_new=objectNew;
     N::originalUnloadAsync=unload;N::viewCallbacksReady=views;
     FullResourceReload::prefabType=std::move(prefabType);
     std::filesystem::remove(path);std::filesystem::remove(root/"assets");
     std::filesystem::remove(root/"mod.ini");std::filesystem::remove(root);
   }
 } cleanup{path,root,queueEvent,N::api,il2cpp_object_new,N::originalUnloadAsync,
           N::viewCallbacksReady,FullResourceReload::prefabType};
 queueEvent=CreateEventW(nullptr,FALSE,FALSE,nullptr);
 const std::string ini=
   "[Mod]\nformat=3\nid=StagePrefabTest\ntype=logic\ncontrols=ini\nscript_version=3\n"
   "[ResourceStage]\ntype=actor-prefab\npath=assets/stage.ab\n"
   "[ActorPrefabCast]\nbundle=ResourceStage\nasset=Cast\n";
 EiemResourceReloadPlan::Save(path,Bytes(64,0x55));
 EiemResourceReloadPlan::Save(root/"mod.ini",Bytes(ini.begin(),ini.end()));
 auto catalog=std::make_shared<EiemDemandAuthorResources::Catalog>(root);
 auto author=std::make_shared<DemandLoadingProbe::N::Author>(catalog);
 DemandLoadingProbe::InstalledGeneration next;
 next.serial=8;next.authors.emplace(author->package.id,author);
 next.snapshot[author->package.id].files=catalog->FileFingerprints();
 const auto& def=author->package.program->actorPrefabs.at("ActorPrefabCast");
 const auto source=S::ResolveAuthorPrefabSource(next,author->package.id,def);
 auto first=S::RequestAuthorBundle(source),second=S::RequestAuthorBundle(source);
 Require(first==second&&!first->input->ready&&opened==0,"slot requests opened or duplicated the Bundle on the frame thread");
 S::ProcessAuthorBundleInput();
 Require(first->input->ready&&first->input->view&&opened==0,"worker did not publish immutable input independently of Unity");
 N::api.streamClass=(void*)0xB500;N::api.streamCtor=(void*)88;N::api.streamAsync=(void*)50;N::api.byteClass=byteClass;
 N::viewCallbacksReady=true;
 il2cpp_object_new=[](void*)->void*{auto bytes=std::make_unique<Bytes>(8);auto ptr=bytes->data();storage.push_back(std::move(bytes));return ptr;};
 FullResourceReload::prefabType=RuntimeShapes::Ref::Make(gameObjectClass,false);
 N::originalUnloadAsync=[](void*,bool destroy)->void*{Require(destroy,"cancelled Stage Bundle did not release objects");++unloadCalls;return createRequest;};
 first->assets.try_emplace("Cast");
 const auto key=std::make_pair(author->package.id,std::string("ActorSlotOne"));
 auto& slot=S::slots[key];
 slot.authorSpawn=std::make_unique<S::SpawnedAuthorPrefab>();
 slot.authorSpawn->prefabId=def.id;slot.authorSpawn->source=source;slot.authorSpawn->generation=7;
 slot.authorSpawn->load=first;
 auto& gameKeep=S::slots[{"Game","Kept"}];gameKeep.gameSpawn=std::make_unique<S::SpawnedGamePrefab>();
 gameKeep.gameSpawn->logicalPath="assets/unrelated.prefab";
 auto& gameDrop=S::slots[{"Game","Changed"}];gameDrop.gameSpawn=std::make_unique<S::SpawnedGamePrefab>();
 gameDrop.gameSpawn->logicalPath="assets/changed.prefab";
 S::ReleaseSpawnedForReload(next,[](const auto& spawn){return spawn.logicalPath=="assets/changed.prefab";});
 Require(slot.authorSpawn&&slot.authorSpawn->generation==8&&gameKeep.gameSpawn&&!gameDrop.gameSpawn,
         "selective F10 dropped a retained Stage slot or kept an affected one");
 auto advance=[](){++RuntimeShapes::lastFrame;S::AdvanceAuthorBundles();};
 advance();
 const auto request=first->request.Get();
 Require(opened==1&&request,"shared worker inputs did not produce one asynchronous Bundle request");
 first.reset();
 advance();
 Require(second->request.Get()==request&&!unloadCalls,"one cancelled user interrupted a shared request");
 scheduleDone[request]=true;
 advance();
 Require(second->assets.at("Cast").request.Get()==assetRequest&&!unloadCalls,"Bundle completion did not start async asset load");
 next.serial=9;next.snapshot.at(author->package.id).files.at("assets/stage.ab")="different";
 S::ReleaseSpawnedForReload(next,[](const auto&){return false;});
 Require(!slot.authorSpawn&&gameKeep.gameSpawn,"changed authored Bundle did not retire its slot");
 second.reset();
 advance();
 Require(!unloadCalls&&S::authorBundles.size()==1,"retirement unloaded a Bundle with a pending asset request");
 scheduleDone[assetRequest]=true;
 advance();
 Require(unloadCalls==1&&S::authorBundles.size()==1,"completed cancelled Bundle was not unloaded asynchronously");
 scheduleDone[createRequest]=true;
 advance();N::CollectMemory();
 Require(S::authorBundles.empty()&&N::memoryBundles.empty(),"finished Stage unload retained native backing");
}

void PendingFacePresetRegression(){
 Reset();
 using Mode=EiemControlProgram::FaceRule::Mode;
 GameFaceAnimation::NativeFacePresets presets;
 auto& request=presets.requests["happy"];
 request.lease.handle=RuntimeShapes::Ref::Make(leaseHandle,false);
 for(int frame=1;frame<=3;++frame){
   GameFaceAnimation::FaceLayerState state;
   presets.Evaluate("happy",.5f,frame,state,Mode::Override);
   Require(state.pendingPreset&&!state.HasWork(),"unfinished preset was indistinguishable from a missing rule");
 }
 request.ready=true;
 request.data.staticControls.emplace_back("smile",.8f);
 GameFaceAnimation::FaceLayerState state;
 presets.Evaluate("happy",.5f,4,state,Mode::Override);
 Require(!state.pendingPreset&&state.HasWork()&&state.entries.front().weight==.4f,
         "completed asynchronous face preset did not supply its result");
}

void StageCachedOwnershipRegression(){
 namespace S=RuntimeStage;
 using RuntimeShapes::Ref;
 Reset();
 auto weak=Ref::Make(animation,true);
 S::liveOwnedAnimators.insert_or_assign(animation,weak);
 Require(S::HasLiveAnimators()&&S::OwnsLiveAnimator(animation),"Stage did not register the live Animator");
 handles.at(*weak.handle)=nullptr;
 Require(!S::OwnsLiveAnimator(animation)&&S::liveOwnedAnimators.empty(),"expired Animator still blocked native playback");

 const auto components=FullResourceReload::api.components;
 auto skinType=RuntimeGameBones::api.skinType;
 const auto getter=RuntimeShapes::originalEnabledGetter;
 FullResourceReload::api.components=(void*)86;
 RuntimeGameBones::api.skinType=Ref::Make((void*)81,false);
 RuntimeShapes::originalEnabledGetter=[](void* r){return r==newRenderer;};
 S::CachedSceneActor actor;
 actor.root=Ref::Make(oldRoot,true);
 controlRenderers[oldRoot]={oldRenderer};
 Require(!S::IsActorVisible(actor),"disabled skin made the actor visible");
 controlRenderers[oldRoot].push_back(newRenderer);
 ++FullResourceReload::ownerRevision;
 Require(S::IsActorVisible(actor)&&actor.skins.size()==2,"part swap did not discover a new renderer beside the old disabled one");
 FullResourceReload::api.components=components;
 RuntimeGameBones::api.skinType=std::move(skinType);
 RuntimeShapes::originalEnabledGetter=getter;
 Reset();
}

void FaceNegativeCacheInvalidationRegression(){
 using namespace RuntimeGameBones;
 Reset();
 const auto ready=GameFaceAnimation::api.ready;
 const auto avatar=GameFaceAnimation::api.avatar;
 const auto complete=GameFaceAnimation::directFaceApi.complete;
 const bool story=RuntimeControls::storyOwnsAnimation,contract=RuntimeControls::storyAnimationContract;
 const auto control=RuntimeControls::revision,faceRev=RuntimeControls::faceRuleRevision;
 GameFaceAnimation::api.ready=nullptr;
 GameFaceAnimation::api.avatar=(void*)22;
 GameFaceAnimation::directFaceApi.complete=(void*)1;
 RuntimeControls::storyAnimationContract=true;
 RuntimeControls::storyOwnsAnimation=true;
 auto& cached=negCoreFaceCache[weaponPart];
 cached={Ref::Make(weaponPart,true),{},FullResourceReload::ownerRevision,
         FullResourceReload::materialCloneRevision,faceRev,control,true,true};
 const auto baseline=aliveCalls;
 ApplyCoreFaceOverride(weaponPart,nullptr,0);
 Require(aliveCalls==baseline,"valid negative cache did not skip face work");
 RuntimeControls::storyOwnsAnimation=false;
 ApplyCoreFaceOverride(weaponPart,nullptr,1);
 Require(aliveCalls>baseline,"leaving story did not invalidate the face miss");
 cached.protectsNative=false;
 const auto afterStory=aliveCalls;
 RuntimeControls::revision^=1;
 RuntimeControls::faceRuleRevision^=1;
 ApplyCoreFaceOverride(weaponPart,nullptr,2);
 Require(aliveCalls>afterStory,"XOR-colliding revisions hid a face cache invalidation");
 negCoreFaceCache.erase(weaponPart);
 RuntimeControls::revision=control;RuntimeControls::faceRuleRevision=faceRev;
 RuntimeControls::storyOwnsAnimation=story;RuntimeControls::storyAnimationContract=contract;
 GameFaceAnimation::directFaceApi.complete=complete;
 GameFaceAnimation::api.avatar=avatar;GameFaceAnimation::api.ready=ready;
}

void PrefabProxyInvalidationRegression(){
 using namespace FullResourceReload;Reset();constexpr uint64_t hash=0x91A02B3C4D5E6F70ULL;
 RememberPrefabProxy(hash,instance);
 Require(InvalidatePrefabProxyCache(hash,modelPath)==1&&prefabProxyUnloadCalls==1&&!prefabProxiesByPath.count(hash),
   "F10 did not unload and retire the exact cached prefab proxy");
 RememberPrefabProxy(hash,instance);prefabProxyUnloadAllowed=false;bool refused=false;
 try{InvalidatePrefabProxyCache(hash,modelPath);}catch(const std::exception&){refused=true;}
 Require(refused&&prefabProxyUnloadCalls==2&&prefabProxiesByPath.count(hash),
   "F10 accepted an old prefab cache after the game refused its unload");Reset();
}
void PrefabProxyPartialInvalidationRegression(){
 using namespace FullResourceReload;Reset();constexpr uint64_t hash=0x91A02B3C4D5E6F71ULL;
 prefabProxyUnloadPlan[instance]={1};prefabProxyUnloadPlan[candidate]={0,1};
 RememberPrefabProxy(hash,instance);RememberPrefabProxy(hash,candidate);
 bool retained=false;try{InvalidatePrefabProxyCache(hash,modelPath);}catch(const PrefabProxyRetainedError&){retained=true;}
 auto found=prefabProxiesByPath.find(hash);
 Require(retained&&prefabProxyUnloadCalls==2&&found!=prefabProxiesByPath.end()&&found->second.size()==1&&
         found->second.front().Get()==candidate,
   "partially unloaded proxies were not retired individually");
 Require(InvalidatePrefabProxyCache(hash,modelPath)==1&&prefabProxyUnloadCalls==3&&!prefabProxiesByPath.count(hash),
   "retry called an already-unloaded proxy again or failed to release the remaining proxy");Reset();
}
void PrefabProxyAlreadyUnloadedRegression(){
 using namespace FullResourceReload;Reset();constexpr uint64_t hash=0x91A02B3C4D5E6F72ULL;
 // Clear has already removed this proxy from the native unload queue, but
 // the managed object can survive until a later GC. TryUnload returns false.
 prefabProxyUnloadAllowed=false;unloadedPrefabProxies.insert(instance);
 RememberPrefabProxy(hash,instance,source);RememberPrefabProxy(hash,candidate);
 bool retained=false;try{InvalidatePrefabProxyCache(hash,modelPath);}catch(const PrefabProxyRetainedError&){retained=true;}
 auto found=prefabProxiesByPath.find(hash);
 Require(retained&&prefabProxyUnloadCalls==1&&found!=prefabProxiesByPath.end()&&
         found->second.size()==1&&found->second.front().Get()==candidate,
   "historical unloaded proxy blocked F10 or a still-retained live proxy bypassed the cache barrier");
 unloadedPrefabProxies.insert(candidate);
 InvalidatePrefabProxyCache(hash,modelPath);
 Require(prefabProxyUnloadCalls==1&&!prefabProxiesByPath.count(hash)&&!prefabProxySourcesByPath.count(hash),
   "already-unloaded native proxies were retried forever instead of retiring their observations");
 unloadedPrefabProxies.clear();
 RememberPrefabProxy(hash,instance,source);fixtureProxyHash=hash+1;
 Require(!HasUnownedPrefabProxy(hash,{})&&InvalidatePrefabProxyCache(hash,modelPath)==0&&
         prefabProxyUnloadCalls==1&&!prefabProxiesByPath.count(hash),
   "proxy recycled for a different path blocked F10 or was unloaded through its old path");
 Reset();
}
void PrefabProxyRetainedWaitRegression(){
 using namespace DemandGenerationReload;Reset();reloads.clear();pendingUIRequests.clear();DemandGenerationReload::active=false;
 directPartFixture=true;partUsesPool=false;
 FullResourceReload::LivePart live;live.part=Ref::Make(mainPart,true);live.root=Ref::Make(oldRoot,true);live.path=modelPath;
 auto owner=MakePartOwner(mainPart,live);auto& batch=AddPath(modelPath,OwnerPathHash(owner));batch.owners.push_back({std::move(owner),OwnerPhase::Queued});
 FullResourceReload::RememberPrefabProxy(batch.hash,instance);prefabProxyUnloadAllowed=false;
 bool retained=false;try{ReleasePath(batch);}catch(const FullResourceReload::PrefabProxyRetainedError&){retained=true;}
 const auto calls=prefabProxyUnloadCalls;ReleasePath(batch);
 Require(retained&&calls==1&&prefabProxyUnloadCalls==calls&&batch.prefabBlockedSince&&batch.prefabRetryAt,
   "retained prefab cache was retried on every Frame instead of being throttled");
 batch.prefabBlockedSince=GetTickCount64()-kPrefabProxyWaitTimeoutMs-1;batch.prefabRetryAt=GetTickCount64()+kPrefabProxyRetryIntervalMs;
 DemandGenerationReload::active=true;cursor=0;Frame();
 Require(batch.failed&&!DemandGenerationReload::active&&batch.owners.front().phase==OwnerPhase::Released,
   "retained prefab proxy blocked F10 for the old 30-second timeout");
 Require(batch.prefabRetryDeferred&&batch.prefabRetryAt&&batch.prefabDeferredRetries==1,
   "retained prefab path was not scheduled for an automatic retry");
 const auto deferredRetryAt=GetTickCount64()+30000;
 batch.prefabRetryAt=deferredRetryAt;
 Frame();
 Require(batch.failed&&batch.prefabRetryAt==deferredRetryAt&&prefabProxyUnloadCalls==calls,
   "a still-held prefab was forcibly invalidated during a deferred readiness check");
 prefabProxyUnloadAllowed=true;
 waitingPrefabProxies.insert(instance);
 Sleep(501);
 Frame();
 Require(!batch.failed&&batch.cacheInvalidated&&DemandGenerationReload::active&&batch.prefabDeferredRetries==0,
   "a released prefab proxy waited for the full retry backoff instead of resuming against the committed generation");
 reloads.clear();Reset();DemandGenerationReload::active=false;
}
void PrefabProxyRetainedWorldOwnerRegression(){
 using namespace DemandGenerationReload;Reset();reloads.clear();pendingUIRequests.clear();
 auto owner=MakeAttempt().owners.front();FullResourceReload::CaptureConsumers(owner);
 auto& batch=AddPath(modelPath,0x91A02B3C4D5E6F73ULL);
 batch.owners.push_back({std::move(owner),OwnerPhase::Queued});
 FullResourceReload::RememberPrefabProxy(batch.hash,instance);
 FullResourceReload::RememberPrefabProxy(batch.hash,candidate);
 prefabProxyUnloadPlan[instance]={1};prefabProxyUnloadPlan[candidate]={0};

 RuntimeShapes::Bound retained;
 retained.renderer=Ref::Make(oldRenderer,true);
 retained.mesh=Ref::Make(oldMesh,false);
 retained.marker="removed-part";
 retained.modelReady=true;
 retained.tracksNativeEnabled=true;
 retained.authorVisible=false;
 RuntimeShapes::bound.emplace(oldRenderer,std::move(retained));

 Package survivor;survivor.id="unaffected-character";survivor.defaults["$speed"]=1;survivor.defaults["$shape"]=0;
 EiemDirectory::ShapeAnimation clip;clip.id="loop";clip.duration=1;clip.autoplay=true;clip.speedVariable="$speed";
 const EiemAuthorBoneAnimation::TransformSample rest{0,0,0,0,0,0,1,1,1,1}, raised{0,2,0,0,0,0,1,1,1,1};
 clip.boneTracks.push_back({"Rig","Tip",{rest,raised}});
 survivor.shapeAnimations.emplace(clip.id,clip);
 auto controls=RuntimeControls::Prepare(std::make_shared<const std::vector<Package>>(std::vector<Package>{survivor}),EiemGlobalConfig{});
 RuntimeControls::Spec newLayout;newLayout.marker="changed-part";newLayout.package=survivor.id;
 newLayout.channels={"NewChannel"};newLayout.controls.emplace("NewChannel","$shape");
 controls.specs.emplace(newLayout.marker,newLayout);
 RuntimeShapes::Bound previousLayout;
 previousLayout.renderer=Ref::Make(unrelatedRenderer,true);previousLayout.mesh=Ref::Make(oldMesh,false);
 previousLayout.marker=newLayout.marker;previousLayout.modelReady=true;previousLayout.indices.emplace("OldChannel",0);
 RuntimeShapes::bound.emplace(unrelatedRenderer,std::move(previousLayout));
 RuntimeControls::Swap(controls);
 auto& liveBone=RuntimeBones::bones[leftBone];
 liveBone.transform=Ref::Make(leftBone,true);liveBone.package=survivor.id;
 liveBone.target={"Rig","Tip"};liveBone.rest=rest;liveBone.consumers=1;
 RuntimeBones::renderers.emplace(unrelatedRenderer,std::vector<void*>{leftBone});
 auto oldMethods=RuntimeBones::methods;
 auto oldInvoke=il2cpp_runtime_invoke;
 auto oldSetter=RuntimeShapes::originalEnabledSetter;
 const bool shapesEnabled=RuntimeShapes::enabled;
 struct RestoreAnimation {
  RuntimeControls::State& controls;
  RuntimeBones::Methods methods;
  decltype(il2cpp_runtime_invoke) invoke;
  RuntimeShapes::EnabledSetterFn setter;
  bool enabled;
  ~RestoreAnimation(){
   RuntimeBones::Forget(unrelatedRenderer);RuntimeControls::Swap(controls);
   RuntimeBones::methods=methods;il2cpp_runtime_invoke=invoke;
   RuntimeShapes::originalEnabledSetter=setter;RuntimeShapes::enabled=enabled;
   reloads.clear();Reset();DemandGenerationReload::active=false;
  }
 } restore{controls,oldMethods,oldInvoke,oldSetter,shapesEnabled};
 static float survivorHeight;survivorHeight=0;
 RuntimeBones::methods.position=(void*)193;RuntimeBones::methods.rotation=(void*)194;RuntimeBones::methods.scale=(void*)195;
 il2cpp_runtime_invoke=[](void* method,void* self,void** args,void** exception)->void*{
  auto id=uintptr_t(method);
  if(id<193||id>195)return Invoke(method,self,args,exception);
  Require(self==leftBone,"animation updated the wrong model instance");
  if(id==193)survivorHeight=static_cast<float*>(args[0])[1];
  *exception=nullptr;return nullptr;
 };
 RuntimeShapes::enabled=true;
 RuntimeShapes::originalEnabledSetter=[](void* renderer,bool value){
  Require(renderer==oldRenderer&&!value,"retained Renderer lost its last author visibility");
 };

 DemandGenerationReload::active=true;cursor=0;Frame();
 Require(currentRoot==oldRoot&&!removeCalls&&!weaponUnloads&&!loadCalls&&
         batch.owners.front().phase==OwnerPhase::Queued,
   "F10 removed the live world model before a foreign prefab holder released");
 RuntimeShapes::SetEnabled(oldRenderer,true);
 RuntimeShapes::SetEnabled(oldRenderer,false);
 RuntimeAnimations::Frame(.5,int((uintptr_t(oldRenderer)>>4)%64),false);
 Require(RuntimeShapes::bound.count(oldRenderer)&&!RuntimeShapes::bound.at(oldRenderer).nativeEnabled,
   "retained Renderer lost its native visibility intent");
 Require(survivorHeight==1.f,"retained Renderer stopped another character's bone animation");
 batch.prefabBlockedSince=GetTickCount64()-kPrefabProxyWaitTimeoutMs-1;
 Frame();
 Require(!DemandGenerationReload::active&&batch.prefabRetryDeferred&&currentRoot==oldRoot,
   "deferred foreign prefab holder left the game without its existing model");
 unloadedPrefabProxies.insert(candidate);
 batch.prefabRetryAt=GetTickCount64()-1;Frame();
 Require(batch.cacheInvalidated&&removeCalls==1&&loadCalls==1&&
         (batch.owners.front().phase==OwnerPhase::WaitingModel||batch.owners.front().phase==OwnerPhase::Done),
   "world refresh did not resume once the foreign prefab holder released");
 Require(!RuntimeShapes::bound.count(oldRenderer)&&RuntimeShapes::retiredNativeIntents.count(oldRenderer)&&
         !RuntimeShapes::retiredNativeIntents.at(oldRenderer).nativeEnabled,
   "old Renderer binding and native intent did not follow owner retirement");
}
void RawAssetApiBindingRegression(){
 // IL2CPP abstract interface slots have metadata but no native entry point.
 // Exercise the startup binder, not just the already-populated runtime Api.
 Reset();
 struct MethodRow {MInfo info{};void* owner;const char* name;const char* result;uint32_t flags;unsigned parameters=0;};
 static MethodRow rows[]={{{},(void*)0x9010,"get_isUnloaded","System.Boolean",0xdc6},
   {{},(void*)0x9011,"RefCount","System.Int32",0xc6},
   {{},(void*)0x9012,"get_isUnloaded","System.Boolean",0x886},
   {{},(void*)0x9013,"get_isUnloaded","System.Boolean",0x9e6},
   {{},nullptr,"get_isUnloaded","System.Boolean",0xdc6}};
 rows[0].info.mp=nullptr;rows[1].info.mp=rows[2].info.mp=rows[3].info.mp=(void*)1;
 auto oldApi=FullResourceReload::api;
 auto previous=std::make_tuple(il2cpp_class_get_methods,il2cpp_method_get_name,il2cpp_method_get_param_count,
   il2cpp_method_get_flags,il2cpp_method_get_return_type,il2cpp_type_get_name,il2cpp_class_get_type,
   il2cpp_object_get_virtual_method,il2cpp_runtime_invoke);
 auto restore=[&]{std::tie(il2cpp_class_get_methods,il2cpp_method_get_name,il2cpp_method_get_param_count,
   il2cpp_method_get_flags,il2cpp_method_get_return_type,il2cpp_type_get_name,il2cpp_class_get_type,
   il2cpp_object_get_virtual_method,il2cpp_runtime_invoke)=previous;FullResourceReload::api=oldApi;};
 il2cpp_class_get_methods=[](void* klass,void** it)->void*{
   for(auto i=uintptr_t(*it);i<std::size(rows);++i){*it=(void*)(i+1);if(rows[i].owner==klass)return &rows[i];}return nullptr;};
 il2cpp_method_get_name=[](void* method)->const char*{return static_cast<MethodRow*>(method)->name;};
 il2cpp_method_get_param_count=[](void* method)->uint32_t{return static_cast<MethodRow*>(method)->parameters;};
 il2cpp_method_get_flags=[](void* method,uint32_t*)->uint32_t{return static_cast<MethodRow*>(method)->flags;};
 il2cpp_method_get_return_type=[](void* method)->void*{return const_cast<char*>(static_cast<MethodRow*>(method)->result);};
 il2cpp_type_get_name=[](void* type)->const char*{return static_cast<const char*>(type);};
 il2cpp_class_get_type=[](void*)->void*{return const_cast<char*>("Beyond.Resource.IAssetProxy");};
 il2cpp_object_get_virtual_method=[](void* self,void* method)->void*{
   Require(self==assetProxyObject,"startup-bound lifecycle dispatch used the wrong proxy");
   if(method==&rows[0])return &rows[3];if(method==&rows[1])return method;
   throw std::runtime_error("startup-bound lifecycle dispatched the wrong contract");};
 il2cpp_runtime_invoke=[](void* method,void* self,void** args,void** exception)->void*{
   if(method==&rows[0]||method==&rows[2])throw std::runtime_error("raw asset invoked the abstract slot or nonvirtual base getter");
   if(method==&rows[3]){Require(self==assetProxyObject,"startup-bound getter used the wrong proxy");return rawProxyUnloaded?&yes:&no;}
   if(method==&rows[1])return &rawProxyRefs;
   return Invoke(method,self,args,exception);};
 try{
   Require(!Exact(rows[0].owner,"get_isUnloaded",{},"System.Boolean",false),
     "fixture did not reproduce the addressless abstract interface rejected by Exact");
   FullResourceReload::BindRawAssetApi(rows[0].owner,rows[1].owner);
   Require(FullResourceReload::api.rawAssetUnloaded==&rows[0]&&FullResourceReload::api.rawAssetRefCount==&rows[1]&&
           !Address(FullResourceReload::api.rawAssetUnloaded),
     "startup did not retain the abstract interface contract for later virtual dispatch");
   auto rejects=[&](void* contract,const char* reason){
     bool rejected=false;try{FullResourceReload::BindRawAssetApi(contract,rows[1].owner);}catch(const std::exception&){rejected=true;}
     Require(rejected,reason);
   };
   rejects(rows[2].owner,"startup accepted the nonvirtual Loadable getter as an interface contract");
   rows[0].flags|=0x10;rejects(rows[0].owner,"startup accepted a static interface getter");rows[0].flags&=~0x10;
   rows[0].parameters=1;rejects(rows[0].owner,"startup accepted a getter with arguments");rows[0].parameters=0;
   rows[0].result="System.Int32";rejects(rows[0].owner,"startup accepted the wrong interface return type");rows[0].result="System.Boolean";
   rows[4].owner=rows[0].owner;rejects(rows[0].owner,"startup accepted an ambiguous interface slot");rows[4].owner=nullptr;
   rows[1].info.mp=nullptr;rejects(rows[0].owner,"startup weakened concrete method address validation");rows[1].info.mp=(void*)1;
   rejects(nullptr,"startup accepted an absent interface class");
   // The actual cache gate must dispatch the interface bound above, rather than
   // relying only on the hand-populated API used by the other reload fixtures.
   DemandGenerationReload::PathReload batch;batch.path=modelPath;batch.hash=0x9014;
   batch.poolDiscarded=batch.prefabInvalidated=batch.rawCaptured=true;
   batch.rawAssets.push_back(RuntimeShapes::Ref::Make(assetProxyObject,false));
   bool waiting=false;try{DemandGenerationReload::ReleasePath(batch);}catch(const std::exception& error){
     waiting=std::string(error.what()).find("game raw prefab cache has not unloaded")!=std::string::npos;
   }
   Require(waiting&&!batch.cacheInvalidated,"startup-bound API skipped the native asset unload guard");
   rawProxyUnloaded=true;DemandGenerationReload::ReleasePath(batch);
   Require(batch.cacheInvalidated,"startup-bound API did not observe the concrete proxy's unloaded state");
 }catch(...){restore();throw;}
 restore();Reset();
}
void VersionedGenerationRouteRegression(){
 using namespace EiemDemandGenerationRoutes;
 constexpr uint64_t sourceBundle=0xA804871EAFDCB109ULL,oldAlias=0x101,newAlias=0x202;
 GenerationNamespace oldGeneration(31),newGeneration(32);
 oldGeneration.BindRoot(sourceBundle,oldAlias);newGeneration.BindRoot(sourceBundle,newAlias);
 uint64_t selected=0,oldSource=0;
 Require(oldGeneration.Alias(sourceBundle,selected)&&selected==oldAlias&&
         newGeneration.Alias(sourceBundle,selected)&&selected==newAlias&&oldAlias!=newAlias&&
         oldGeneration.Source(oldAlias,oldSource)&&oldSource==sourceBundle,
         "a source Bundle did not resolve to coexisting generation-specific proxy identities");
 Require(oldGeneration.RootName(sourceBundle)!=newGeneration.RootName(sourceBundle)&&
         oldGeneration.ResourceName("cab-texture")!=newGeneration.ResourceName("cab-texture"),
         "root and resource Bundle names did not include their immutable generation scope");
 Require(oldGeneration.RootName(sourceBundle)=="eff/31/root/a804871eafdcb109.ab"&&
         NameEquals(oldGeneration.RootName(sourceBundle),"EFF/31/ROOT/A804871EAFDCB109.AB")&&
         NameEquals("eff/31/root/d44bbe0ec853337d.ab","eff/31/root/D44BBE0EC853337D.ab")&&
         !NameEquals(oldGeneration.RootName(sourceBundle),"eff/32/root/a804871eafdcb109.ab"),
         "a case-normalized game VFS request did not resolve the canonical generation root name");
 struct Path {bool cacheInvalidated=false;};Path path{true};int oldBundleReferences=7;bool requested=false;
 Require(StartAfterCacheInvalidation(path,[&](Path&){requested=true;})&&requested&&oldBundleReferences==7,
         "the new generation did not route its request while the old Bundle remained referenced");
 std::set<uint64_t> roots{0x303};
 std::set<std::pair<std::string,std::string>> removedTargets{{"assets/removed.prefab","MeshRemoved"}};
  IncludeTargetRoots(roots,removedTargets,[sourceBundle](const std::string& assetPath,const std::string& asset){
   return assetPath=="assets/removed.prefab"&&asset=="MeshRemoved"?sourceBundle:uint64_t(0);
 });
 Require(roots.count(sourceBundle)&&roots.count(0x303),
         "a deleted target's old source Bundle was omitted from the generation that restores baseline bytes");
}
void RetainedPrefabCacheGenerationRegression(){
 namespace D=DemandLoadingProbe;
 struct NativeCache {
   std::map<uint64_t,void*> cached;
   size_t next=0;
   std::array<uint64_t,4> proxyPaths{};
 };
 NativeCache game;
 auto originalKey=D::originalPrefabKey;
 auto originalLookup=D::originalPrefabLookup;
 auto originalFree=D::originalPrefabFree;
 auto originalInstanceKey=D::originalPrefabInstanceKey;
 auto restore=[&](){
   D::originalPrefabKey=originalKey;
   D::originalPrefabLookup=originalLookup;
   D::originalPrefabFree=originalFree;
   D::originalPrefabInstanceKey=originalInstanceKey;
   for(auto& proxy:game.proxyPaths)D::SetPrefabProxyKey(&proxy,{});
 };
 try{
   D::originalPrefabKey=[](uint64_t path,void*,void*){return path+11;};
   D::originalPrefabInstanceKey=[](void* proxy,void*){return *static_cast<uint64_t*>(proxy)+11;};
   D::originalPrefabLookup=[](void* self,void* pack,void* type,void** out,void*){
     auto& cache=*static_cast<NativeCache*>(self);
     auto path=*static_cast<uint64_t*>(pack);
     auto& proxy=cache.cached[D::PrefabCacheKey(path,type,nullptr)];
     if(!proxy){
       auto& identity=cache.proxyPaths.at(cache.next++);
       identity=path;
       proxy=&identity;
     }
     *out=proxy;
   };
   D::originalPrefabFree=[](void* self,void* proxy,void*){
     auto& cache=*static_cast<NativeCache*>(self);
     auto path=*static_cast<uint64_t*>(proxy);
     cache.cached.erase(D::PrefabCacheKey(path,nullptr,nullptr));
   };
   uint64_t path=101;
   const auto get=[&](uint64_t isolated){
     void* proxy=nullptr;
     D::GetPrefabCacheProxy(&game,&path,nullptr,&proxy,nullptr,{path+11,isolated,path});
     Require(*static_cast<uint64_t*>(proxy)==path,"cache isolation rewrote the true Prefab path");
     return proxy;
   };
   auto retained=get(0);
   auto bodyOnly=get(201);
   Require(bodyOnly!=retained&&get(201)==bodyOnly&&get(0)==retained,
     "the original preload masked F10 or duplicate requests created multiple proxies");
   auto restored=get(202);
   Require(restored!=bodyOnly&&restored!=retained,
     "successive F10s reused the previous Prefab");
   game.cached.erase(D::PrefabCacheInstanceKey(bodyOnly,nullptr)); // native FreeByKey
   D::FreePrefabCacheProxy(&game,bodyOnly,nullptr); // native pool return
   Require(game.cached.size()==2&&get(202)==restored&&get(0)==retained,
     "releasing an old generation evicted the original preload or the current generation");
   D::FreePrefabCacheProxy(&game,retained,nullptr);
   Require(game.cached.size()==1&&get(202)==restored,
     "releasing the original preload evicted the current generation");
   D::FreePrefabCacheProxy(&game,restored,nullptr);
   Require(game.cached.empty()&&!D::KeyForPrefabProxy(restored).isolated,
     "returning the current proxy to the native pool left a stale key");
 }catch(...){restore();throw;}
 restore();
}
void VersionedRootNativeDependenciesRegression(){
 namespace D=DemandLoadingProbe;namespace G=EiemDemandSharedGraph;
 auto manifest=std::make_shared<D::Manifest>();manifest->serial=7001;
 auto shared=std::make_shared<D::SharedScope>(manifest);
 auto bytes=std::make_shared<const Bytes>(Bytes{0x45,0x46,0x46});
 auto view=std::make_shared<const EiemInputSpanView::View>(
   std::vector<EiemInputSpanView::Span>{{EiemInputSpanView::literalSource,0,bytes->size(),bytes}},
   std::vector<size_t>{},EiemInputSpanView::ReadRange{});
 G::Input prefab;prefab.key=0x7002;prefab.categorySource=0x7003;prefab.name="eff/7001/root.ab";
 prefab.cab="CAB-prefab";prefab.view=view;prefab.versionedRoot=true;
 shared->graph.Commit({prefab},{},{{prefab.key,{0x7004,0x7005}},{0x7004,{}},{0x7005,{}}});
 auto added=D::SharedAdded(shared,nullptr,prefab.key,{},false,nullptr);
 Require(std::find(added.begin(),added.end(),0x7004)!=added.end()&&
         std::find(added.begin(),added.end(),0x7005)!=added.end(),
   "generation Prefab proxy lost its inherited native dependency list");
}
void SyntheticInputDirectOwnershipRegression(){
 namespace D=DemandLoadingProbe;namespace G=EiemDemandSharedGraph;namespace N=StartupDependencies;
 using namespace Test;
 auto oldApi=N::api;auto oldNew=il2cpp_object_new;auto oldDirect=N::originalDirect;
 auto oldWidth=propertyElementWidth;auto oldChecks=dependencyNameChecks;
 auto restore=[&]{N::api=oldApi;il2cpp_object_new=oldNew;N::originalDirect=oldDirect;
   propertyElementWidth=oldWidth;dependencyNameChecks=oldChecks;dependencyLists.clear();};
 try{
  N::api={};N::api.listCtor=(void*)140;N::api.listClass=(void*)700;
  N::api.listItems=(void*)18;N::api.listSize=(void*)19;propertyElementWidth=8;dependencyNameChecks=0;
  il2cpp_object_new=[](void*)->void*{auto bytes=std::make_unique<Bytes>(8);auto p=bytes->data();
    storage.push_back(std::move(bytes));dependencyLists[p]={};return p;};
  N::originalDirect=[](void*,uint64_t key,void* list,void*)->bool{
    Require(key==0x7100,"direct dependencies queried with a synthetic resource key");
    ++dependencyNameChecks;dependencyLists[list]={0x7101,0x7102};return true;};
  auto manifest=std::make_shared<D::Manifest>();manifest->serial=7100;
  auto shared=std::make_shared<D::SharedScope>(manifest);
  auto bytes=std::make_shared<const Bytes>(Bytes{1});
  auto view=std::make_shared<const EiemInputSpanView::View>(
    std::vector<EiemInputSpanView::Span>{{EiemInputSpanView::literalSource,0,1,bytes}},
    std::vector<size_t>{},EiemInputSpanView::ReadRange{});
  G::Input texture;texture.key=0x7200;texture.categorySource=0x7100;
  texture.name="eff/7100/texture.ab";texture.cab="CAB-texture";texture.view=view;
  G::Input material=texture;material.key=0x7201;material.name="eff/7100/material.ab";
  material.cab="CAB-material";material.dependencies={texture.key};
  G::Input prefab=texture;prefab.key=0x7202;prefab.name="eff/7100/root.ab";
  prefab.cab="CAB-prefab";prefab.versionedRoot=true;prefab.dependencies={material.key};
  auto dependency=prefab;dependency.key=0x7301;dependency.categorySource=0x7101;
  dependency.name="eff/7100/dependency.ab";dependency.cab="CAB-dependency";dependency.dependencies.clear();
  shared->graph.Commit({texture,material,prefab,dependency},{},{});
  shared->bundleNamespace.BindRoot(0x7101,0x7301);
  shared->bundleNamespace.BindRoot(0x7102,0x7302); // Retired input retains its generation identity.
  Require(D::SharedAdded(shared,nullptr,texture.key,{},true,nullptr).empty()&&dependencyNameChecks==0,
    "author Texture inherited the consuming Prefab's native dependencies");
  Require(D::SharedAdded(shared,nullptr,material.key,{},true,nullptr)==std::vector<uint64_t>{texture.key}&&dependencyNameChecks==0,
    "author Material lost its explicit ownership or inherited unrelated Prefab dependencies");
  auto root=D::SharedAdded(shared,nullptr,prefab.key,{},true,nullptr);
  Require(root==std::vector<uint64_t>({0x7301,0x7102,material.key})&&dependencyNameChecks==1,
    "versioned Prefab did not preserve and remap its own direct native dependencies");
 }catch(...){restore();throw;}restore();
}
void SyntheticDependenciesOutsideTreeRegression(){
 namespace D=DemandLoadingProbe;namespace G=EiemDemandSharedGraph;namespace N=StartupDependencies;using namespace Test;
 auto oldApi=N::api;auto oldWidth=propertyElementWidth;
 auto oldEnabled=D::sharedInputsEnabled.exchange(true);auto oldDepth=D::sharedRequestDepth;
 auto state=std::make_shared<D::Manifest>();state->serial=7900;state->object=RuntimeShapes::Ref::Make(dependencyManifest,false);
 auto shared=std::make_shared<D::SharedScope>(state);
 auto bytes=std::make_shared<const Bytes>(Bytes{1});
 auto view=std::make_shared<const EiemInputSpanView::View>(
   std::vector<EiemInputSpanView::Span>{{EiemInputSpanView::literalSource,0,1,bytes}},
   std::vector<size_t>{},EiemInputSpanView::ReadRange{});
 G::Input texture;texture.key=0x7901;texture.categorySource=0x7900;texture.name="eff/7900/texture.ab";texture.cab="CAB-query-texture";texture.view=view;
 G::Input material=texture;material.key=0x7902;material.name="eff/7900/material.ab";material.cab="CAB-query-material";material.dependencies={texture.key};
 G::Input prefab=texture;prefab.key=0x7903;prefab.name="eff/7900/root.ab";prefab.cab="CAB-query-root";prefab.versionedRoot=true;prefab.dependencies={material.key};
 shared->graph.Commit({texture,material,prefab},{},{});
 D::manifests.emplace(dependencyManifest,state);D::sharedScopes.emplace(state->serial,shared);
 void* list=(void*)0x7910;dependencyLists[list]={};
 auto restore=[&]{D::sharedScopes.erase(state->serial);D::manifests.erase(dependencyManifest);
   N::api=oldApi;propertyElementWidth=oldWidth;D::sharedInputsEnabled=oldEnabled;D::sharedRequestDepth=oldDepth;dependencyLists.erase(list);};
 try{
  N::api={};N::api.listItems=(void*)18;N::api.listSize=(void*)19;N::api.listAdd=(void*)141;
  propertyElementWidth=8;D::sharedRequestDepth=0;
  auto submits=D::sharedLoadSubmits.load(),misses=D::sharedNativeCacheMisses.load();bool result=false;
  Require(D::SharedDependencies(dependencyManifest,prefab.key,list,false,result)&&result&&
      dependencyLists.at(list)==std::vector<uint64_t>({material.key,texture.key}),
    "out-of-tree game readiness poll treated a matched generation Prefab as having no dependencies");
  Require(D::sharedLoadSubmits==submits&&D::sharedNativeCacheMisses==misses&&shared->preparedGroups.empty(),
    "readiness dependency query prepared or loaded resources outside an actual game request");
  dependencyLists[list].clear();result=false;
  Require(!D::SharedDependencies(dependencyManifest,0x7999,list,false,result)&&!result&&dependencyLists.at(list).empty(),
    "out-of-tree native query was augmented without a matched synthetic input");
  D::sharedInputsEnabled=false;
  Require(!D::SharedDependencies(dependencyManifest,prefab.key,list,false,result),
    "disabled shared replacement still answered synthetic dependency queries");
 }catch(...){restore();throw;}restore();
}
void SyntheticProxySyncLifecycleRegression(){
 namespace D=DemandLoadingProbe;namespace G=EiemDemandSharedGraph;using namespace Test;
 struct Fixture {uint64_t hash=0x7801;int status=0,operation=0;bool done=false;void* bundle=nullptr;void* request=nullptr;
   void* nativeResult=(void*)0x7830;unsigned submits=0,finishes=0,files=0,pendingFinishes=0;} ;
 static Fixture fixture;fixture={};
 auto previous=std::make_tuple(D::sharedApi,StartupDependencies::api,NativeBundle::api,
   D::originalSharedProxyLoadSync,D::originalSharedProxyLoadImmediate,D::originalSharedProxyLoadAsync,
   il2cpp_field_get_value,il2cpp_field_set_value_object,il2cpp_runtime_invoke,il2cpp_object_new,NativeBundle::viewCallbacksReady);
 auto oldEnabled=D::sharedInputsEnabled.exchange(true);
 auto state=std::make_shared<D::Manifest>();state->serial=7800;state->object=RuntimeShapes::Ref::Make(dependencyManifest,false);
 auto shared=std::make_shared<D::SharedScope>(state);
 auto bytes=std::make_shared<const Bytes>(Bytes{1,2,3,4});
 auto view=std::make_shared<const EiemInputSpanView::View>(
   std::vector<EiemInputSpanView::Span>{{EiemInputSpanView::literalSource,0,bytes->size(),bytes}},
   std::vector<size_t>{},EiemInputSpanView::ReadRange{});
 G::Input input;input.key=fixture.hash;input.categorySource=0x7802;
 input.name="eff/7800/root.ab";input.cab="CAB-sync-fixture";input.view=view;input.versionedRoot=true;
 shared->graph.Commit({input},{},{});
 D::manifests.emplace(dependencyManifest,state);D::sharedScopes.emplace(state->serial,shared);
 auto restore=[&]{D::sharedScopes.erase(state->serial);D::manifests.erase(dependencyManifest);
   NativeBundle::memoryRequests.erase(createRequest);
   NativeBundle::memoryWork=!NativeBundle::memoryRequests.empty()||!NativeBundle::memoryUnloads.empty();
   NativeBundle::memoryBundles.erase((void*)0x7830);D::sharedInputsEnabled=oldEnabled;
   std::tie(D::sharedApi,StartupDependencies::api,NativeBundle::api,
     D::originalSharedProxyLoadSync,D::originalSharedProxyLoadImmediate,D::originalSharedProxyLoadAsync,
     il2cpp_field_get_value,il2cpp_field_set_value_object,il2cpp_runtime_invoke,il2cpp_object_new,NativeBundle::viewCallbacksReady)=previous;};
 try{
  auto& a=D::sharedApi;a.proxyHashField=(void*)0x7810;a.proxyAssetBundleField=(void*)0x7811;
  a.proxyLoadRequestField=(void*)0x7812;a.proxyLoadingOperationField=(void*)0x7813;a.proxyLoadingGroupField=(void*)0x7814;
  a.proxyIsLoading=(void*)0x7821;a.proxyIsSuccessToLoad=(void*)0x7822;
  a.proxyIsFailedToLoad=(void*)0x7823;a.proxyHasErrorOrUnloaded=(void*)0x7824;
  a.proxyBundleFlag=(void*)0x7825;a.proxyFinishWithBundle=(void*)0x7820;
  StartupDependencies::api.proxyManagerField=(void*)0x7815;StartupDependencies::api.managerManifest=(void*)144;
  NativeBundle::api.byteClass=byteClass;NativeBundle::api.streamClass=(void*)0xBA11;
  NativeBundle::api.streamCtor=(void*)88;NativeBundle::viewCallbacksReady=true;
  NativeBundle::api.streamIcall=[](void* stream,uint32_t crc,uint32_t buffer)->void*{
    Require(D::activeSharedLoadRoute&&D::activeSharedLoadRoute->input.key==fixture.hash,
      "synchronous native submit lost its matched generation route");
    auto cursor=NativeBundle::StreamView(stream);unsigned char data[4]{};
    Require(!crc&&!buffer&&cursor&&cursor->Read(data,4)==4&&!memcmp(data,"\1\2\3\4",4),
      "synchronous native submit did not read the matched lazy view");
    ++fixture.submits;return fixture.nativeResult;};
  il2cpp_object_new=[](void*)->void*{auto b=std::make_unique<Bytes>(8);auto p=b->data();storage.push_back(std::move(b));return p;};
  il2cpp_field_get_value=[](void* self,void* field,void* out){
    switch(uintptr_t(field)){
    case 0x7810:*(uint64_t*)out=fixture.hash;return;case 0x7811:*(void**)out=fixture.bundle;return;
    case 0x7812:*(void**)out=fixture.request;return;case 0x7813:*(int*)out=fixture.operation;return;case 0x7814:*(int*)out=0;return;
    case 0x7815:*(void**)out=manager;return;default:FieldValue(self,field,out);}
  };
  il2cpp_field_set_value_object=[](void* target,void* field,void* value){
    Require(target==assetProxyObject&&uintptr_t(field)==0x7812,"unexpected game proxy field write");fixture.request=value;
  };
  il2cpp_runtime_invoke=[](void* method,void* self,void** args,void** exception)->void*{
    *exception=nullptr;switch(uintptr_t(method)){
    case 0x7820:Require(args,"native completion lost Bundle argument slot");++fixture.finishes;
      fixture.bundle=args[0];fixture.status=args[0]?2:3;fixture.request=nullptr;return nullptr;
    case 0x7821:return fixture.status==1?&yes:&no;case 0x7822:return fixture.status==2?&yes:&no;
    case 0x7823:return fixture.status==3?&yes:&no;case 0x7824:return fixture.status==3||fixture.status==4?&yes:&no;
    case 0x7825:return &zero;case 0x7826:return fixture.done?&yes:&no;
    case 0x7827:Require(fixture.done&&self==createRequest,"read of unfinished Bundle request");return fixture.nativeResult;
    default:return Invoke(method,self,args,exception);}
  };
  D::originalSharedProxyLoadImmediate=[](void*,void*){
    if(fixture.request){++fixture.pendingFinishes;fixture.request=nullptr;fixture.bundle=fixture.nativeResult;fixture.status=2;return;}
    ++fixture.files;fixture.status=3;};
  D::originalSharedProxyLoadSync=[](void* proxy,void* info)->uint8_t{
    Require(info==(void*)0x7840,"LoadSync lost its native MethodInfo argument");
    if(fixture.status!=2&&fixture.status!=3&&fixture.status!=4)D::SharedProxyLoadImmediate(proxy,info);
    return fixture.status==2;};
  Require(D::SharedProxyLoadSync(assetProxyObject,(void*)0x7840)&&fixture.submits==1&&
      fixture.finishes==1&&!fixture.files&&fixture.bundle==fixture.nativeResult,
    "matched synchronous Prefab tried to read the nonexistent synthetic file instead of completing its native view");
  Require(D::SharedProxyLoadSync(assetProxyObject,(void*)0x7840)&&fixture.submits==1&&fixture.finishes==1,
    "already-loaded synthetic proxy resubmitted its native Bundle");
  NativeBundle::memoryBundles.erase(fixture.nativeResult);fixture.status=0;fixture.bundle=nullptr;
  D::SharedProxyLoadImmediate(assetProxyObject,(void*)0x7840);
  Require(fixture.status==2&&fixture.submits==2&&fixture.finishes==2&&!fixture.files,
    "direct fast-sync _LoadImmediate bypassed the native view completion");
  NativeBundle::memoryBundles.erase(fixture.nativeResult);fixture.status=1;fixture.bundle=nullptr;fixture.request=createRequest;
  Require(D::SharedProxyLoadSync(assetProxyObject,(void*)0x7840)&&fixture.pendingFinishes==1&&fixture.submits==2,
    "sync promotion duplicated an existing asynchronous request instead of letting the game finish it");
  fixture.status=3;fixture.bundle=nullptr;
  Require(!D::SharedProxyLoadSync(assetProxyObject,(void*)0x7840)&&fixture.submits==2,
    "terminal failed proxy was retried outside the game's lifecycle");
  fixture.status=4;Require(!D::SharedProxyLoadSync(assetProxyObject,(void*)0x7840)&&fixture.submits==2,
    "unloaded proxy was resurrected by a synthetic sync request");
  fixture.status=0;fixture.nativeResult=nullptr;
  Require(!D::SharedProxyLoadSync(assetProxyObject,(void*)0x7840)&&fixture.status==3&&
      fixture.submits==3&&fixture.finishes==3&&!fixture.files,
    "native view failure was concealed or fell back to an obsolete physical resource");
  fixture.status=0;D::originalSharedProxyLoadAsync=[](void*,void*)->uint8_t{fixture.status=1;return 0;};
  NativeBundle::api.streamAsyncIcall=NativeBundle::api.streamIcall;
  Require(!D::SharedProxyLoadAsync(assetProxyObject,(void*)0x7840)&&fixture.status==3&&
      fixture.submits==4&&fixture.finishes==4&&!fixture.request&&!D::sharedPendingLoads,
    "failed async submission left the game proxy loading forever without a request");
  fixture.hash=0x7809;fixture.status=0;
  Require(!D::SharedProxyLoadSync(assetProxyObject,(void*)0x7840)&&fixture.files==1&&fixture.submits==4,
    "unmatched native proxy was intercepted or prepared author resources");
  fixture.hash=input.key;
  NativeBundle::api.done=(void*)0x7826;NativeBundle::api.bundle=(void*)0x7827;
  NativeBundle::api.streamAsyncIcall=[](void*,uint32_t,uint32_t)->void*{++fixture.submits;return createRequest;};
  auto queue=[&]{fixture.status=0;fixture.request=nullptr;fixture.bundle=nullptr;fixture.done=false;
    Require(D::SharedProxyLoadAsync(assetProxyObject,(void*)0x7840)&&fixture.request==createRequest,
      "async fallback did not bind the native request");};
  fixture.nativeResult=(void*)0x7830;
  fixture.operation=71;queue();fixture.done=true;NativeBundle::CollectMemory();
  Require(fixture.status==1&&fixture.finishes==4&&fixture.request==createRequest,
    "async fallback took completion from an active game operation");
  fixture.operation=0;NativeBundle::CollectMemory();
  Require(fixture.status==2&&fixture.finishes==5&&!fixture.request,
    "completed request was forgotten before the game dropped its operation");
  NativeBundle::memoryBundles.erase(fixture.nativeResult);
  fixture.operation=72;queue();NativeBundle::CollectMemory();
  Require(fixture.status==1&&fixture.finishes==5,"async fallback finished an incomplete request");
  fixture.operation=0;fixture.done=true;NativeBundle::CollectMemory();
  Require(fixture.status==1&&fixture.finishes==5,"collector ran game completion inside the Bundle getter path");
  NativeBundle::CollectMemory();
  Require(fixture.status==2&&fixture.finishes==6&&fixture.bundle==fixture.nativeResult&&!fixture.request,
    "completed async fallback without a game operation left the proxy loading");
  NativeBundle::CollectMemory();Require(fixture.finishes==6,"game proxy completed twice");
  NativeBundle::memoryBundles.erase(fixture.nativeResult);
  queue();fixture.request=(void*)0x7831;fixture.done=true;NativeBundle::CollectMemory();
  NativeBundle::CollectMemory();
  Require(fixture.status==1&&fixture.finishes==6&&fixture.request==(void*)0x7831&&
      !NativeBundle::memoryRequests.count(createRequest),
    "obsolete completion was applied to a different request");
  NativeBundle::memoryBundles.erase(fixture.nativeResult);
  shared->vfsRoutes.emplace(0x7850,input.key);
  D::originalSharedProxyLoadAsync=[](void*,void*)->uint8_t{
    Require(D::SharedVfsLoad(0x7850,0,true,fixture.request)&&fixture.request==createRequest,
      "game VFS load did not return the matched EFF request");
    fixture.status=1;return 1;
  };
  for(bool cancelled:{true,false}){
    fixture.operation=73;queue();fixture.done=true;NativeBundle::CollectMemory();
    Require(fixture.status==1&&fixture.finishes==6,"EFF completed a VFS request with an active game operation");
    fixture.operation=0;
    if(cancelled)fixture.status=4;
    NativeBundle::CollectMemory();
    Require(cancelled?(fixture.status==4&&fixture.finishes==6):
      (fixture.status==2&&fixture.finishes==7&&fixture.bundle==fixture.nativeResult),
      "VFS completion did not honor proxy ownership and cancellation");
    NativeBundle::memoryBundles.erase(fixture.nativeResult);
  }
  fixture.operation=0;queue();fixture.done=true;
  CompleteRuleInput(createRequest,fixture.nativeResult);
  Require(fixture.finishes==7&&fixture.status==1,
    "reading the request result reentered the game's native completion");
  fixture.bundle=fixture.nativeResult;
  NativeBundle::CollectMemory();
  Require(fixture.finishes==7&&!NativeBundle::memoryRequests.count(createRequest),
    "handoff replaced a Bundle the game had already published");
  NativeBundle::memoryBundles.erase(fixture.nativeResult);

  queue();CompleteRuleInput(createRequest,nullptr);
  NativeBundle::CollectMemory();
  Require(fixture.finishes==7&&fixture.status==1,
    "reading a null Bundle finished a request that was still pending");
  fixture.done=true;fixture.nativeResult=nullptr;
  NativeBundle::CollectMemory();
  NativeBundle::CollectMemory();
  Require(fixture.finishes==8&&fixture.status==3&&!fixture.request,
    "completed request with no Bundle missed the native failure path");

  fixture.nativeResult=(void*)0x7830;
  fixture.operation=74;queue();fixture.done=true;CompleteRuleInput(createRequest,fixture.nativeResult);
  NativeBundle::memoryRequests.at(createRequest).handoffDeadline=0;
  NativeBundle::CollectMemory();
  Require(fixture.finishes==8&&!NativeBundle::memoryRequests.count(createRequest),
    "expired handoff retained a completed request owned by the native operation");
  NativeBundle::memoryBundles.erase(fixture.nativeResult);
 }catch(...){restore();throw;}restore();
}
void PrefabProxyLookupGenerationRegression(){
 namespace D=DemandLoadingProbe;using namespace Test;
 constexpr uint64_t sourceBundle=0xA804871EAFDCB109ULL,alias=0x7002,unrelated=0x7003;
 auto oldApi=StartupDependencies::api;auto oldNew=il2cpp_object_new;
 auto oldAll=StartupDependencies::originalAll;auto oldDepth=D::sharedRequestDepth;
 auto oldGeneration=std::atomic_load(&D::installedGeneration);
 auto oldLookup=D::originalSharedProxyLookup;
 auto oldEnabled=D::sharedInputsEnabled.exchange(true);
 auto state=std::make_shared<D::Manifest>();state->serial=7004;
 state->object=RuntimeShapes::Ref::Make(dependencyManifest,false);
 auto shared=std::make_shared<D::SharedScope>(state);
 auto bytes=std::make_shared<const Bytes>(Bytes{1});
 auto view=std::make_shared<const EiemInputSpanView::View>(
   std::vector<EiemInputSpanView::Span>{{EiemInputSpanView::literalSource,0,1,bytes}},
   std::vector<size_t>{},EiemInputSpanView::ReadRange{});
 EiemDemandSharedGraph::Input texture;texture.key=0x7005;texture.categorySource=sourceBundle;
 texture.name="eff/7004/texture.ab";texture.cab="CAB-already-published";texture.view=view;
 auto root=texture;root.key=alias;root.name="eff/7004/root.ab";root.cab="CAB-published-root";
 root.versionedRoot=true;root.dependencies={texture.key};
 shared->graph.Commit({texture,root},{},{});
 shared->bundleNamespace.BindRoot(sourceBundle,alias);
 D::manifests.emplace(dependencyManifest,state);D::sharedScopes.emplace(state->serial,shared);
 auto cleanup=[&]{D::sharedScopes.erase(state->serial);D::sharedScopes.erase(7006);D::manifests.erase(dependencyManifest);
   D::sharedInputsEnabled=oldEnabled;D::originalSharedProxyLookup=oldLookup;
   StartupDependencies::api=oldApi;il2cpp_object_new=oldNew;StartupDependencies::originalAll=oldAll;
   D::sharedRequestDepth=oldDepth;std::atomic_store(&D::installedGeneration,oldGeneration);dependencyLists.clear();};
 try{
  StartupDependencies::api.managerManifest=(void*)144;
  D::originalSharedProxyLookup=[](void*,uint64_t key,bool,void*)->void*{
    fixtureProxyHash=key;return key==0x7002?newRoot:oldRoot;};
  auto loads=D::sharedLoadSubmits.load();fixtureProxyHash=0;
  Require(D::SharedGetOrCreate(manager,sourceBundle,false,nullptr)==newRoot&&fixtureProxyHash==alias,
    "matched F10 Prefab reused the old cached BundleProxy instead of its generation alias");
  Require(D::SharedGetOrCreate(manager,unrelated,false,nullptr)==oldRoot&&fixtureProxyHash==unrelated&&
          D::sharedLoadSubmits==loads&&shared->graph.Size()==2,
    "unrelated Bundle lookup prepared or replaced native input");
  // A published alias is reusable. A failed preparation for an unrelated
  // request must still reach the original game lookup.
  std::shared_ptr<const D::InstalledGeneration> generation=std::make_shared<D::InstalledGeneration>();
  std::atomic_store(&D::installedGeneration,generation);state->catalog=generation;
  state->bundles.insert(sourceBundle);state->bundles.insert(unrelated);
  StartupDependencies::api={};StartupDependencies::api.managerManifest=(void*)144;
  StartupDependencies::api.listCtor=(void*)140;StartupDependencies::api.listClass=(void*)700;
  il2cpp_object_new=[](void*)->void*{auto bytes=std::make_unique<Bytes>(8);auto p=bytes->data();storage.push_back(std::move(bytes));dependencyLists[p]={};return p;};
  static unsigned preparations=0,lookups=0;preparations=lookups=0;
  StartupDependencies::originalAll=[](void*,uint64_t,void*,void*)->bool{++preparations;throw std::runtime_error("native inspection read budget exhausted");};
  D::originalSharedProxyLookup=[](void* self,uint64_t key,bool cancel,void* info)->void*{
    Require(self==manager&&cancel&&info==(void*)0x7900,"failed preparation changed native proxy arguments");
    ++lookups;fixtureProxyHash=key;return key==0x7002?newRoot:oldRoot;
  };
  D::sharedRequestDepth=1;
  Require(D::SharedGetOrCreate(manager,sourceBundle,true,(void*)0x7900)==newRoot&&fixtureProxyHash==alias&&!preparations&&lookups==1,
    "prepared Prefab reopened native inputs or discarded its published generation alias");
  Require(D::SharedGetOrCreate(manager,unrelated,true,(void*)0x7900)==oldRoot&&fixtureProxyHash==unrelated&&preparations==1&&lookups==2,
    "failed preparation replaced native proxy lookup with a null result");
  state->bundles.clear();state->unresolved={0};
  Require(D::SharedGetOrCreate(manager,unrelated,true,(void*)0x7900)==oldRoot&&preparations==2&&lookups==3,
    "unresolved retarget without a matching Bundle hint never reached request-local discovery");
  D::sharedRequestDepth=0;
  Require(D::SharedGetOrCreate(manager,unrelated,true,(void*)0x7900)==oldRoot&&preparations==2&&lookups==4,
    "unresolved targets opened payloads outside a real load-tree request");
  D::sharedRequestDepth=1;
  shared->targetDiscoveryMisses.emplace(unrelated,std::set<D::NativeReference>{});
  const auto cachedLists=dependencyLists.size();
  const auto clock=NativeBundle::Clock();
  for(unsigned i=0;i<1000;++i)
    Require(D::SharedGetOrCreate(manager,unrelated,true,(void*)0x7900)==oldRoot&&fixtureProxyHash==unrelated,
      "a cached discovery miss changed the original game lookup");
  Require(preparations==2&&lookups==1004&&dependencyLists.size()==cachedLists,
    "cached discovery misses still allocate lists or inspect native dependencies");
  std::cout<<"PASS cached discovery misses keep 1000 native lookups without scratch-list allocation ms="
           <<NativeBundle::Ms(clock)<<'\n';
  shared->targetDiscoveryMisses.erase(unrelated);
  Require(shared->graph.Size()==2&&shared->preparedGroups.empty()&&D::sharedLoadSubmits==loads,
    "failed preparation submitted assets or published a partial dependency group");
  // Real crash-session sequence: unresolved native targets remain while the
  // game's tree recursively asks for already-published synthetic dependencies.
  // Those keys do not exist in the native manifest and must never rediscover
  // the original VFS input through its query-only alias.
  D::sharedRequestDepth=1;auto lists=dependencyLists.size();
  for(auto key:{texture.key,alias}){
    D::SharedGetOrCreate(manager,key,true,(void*)0x7900);
    Require(fixtureProxyHash==key&&preparations==2&&dependencyLists.size()==lists,
      "published synthetic proxy re-entered native manifest discovery for unresolved targets");
    Require(!D::PrepareDependencyGroup(state,key,nullptr)&&preparations==2,
      "published synthetic dependency was prepared as a native source group");
  }
  auto next=std::make_shared<D::Manifest>();next->serial=7006;next->object=state->object;
  next->catalog=generation;next->unresolved={0};
  D::manifests[dependencyManifest]=next;
  D::sharedScopes.emplace(next->serial,std::make_shared<D::SharedScope>(next));
  for(auto key:{texture.key,alias}){
    D::SharedGetOrCreate(manager,key,true,(void*)0x7900);
    Require(fixtureProxyHash==key&&preparations==2&&dependencyLists.size()==lists,
      "in-flight old-generation synthetic proxy entered current native discovery after F10");
    Require(!D::PrepareDependencyGroup(next,key,nullptr)&&preparations==2,
      "old-generation synthetic dependency was prepared as a current native source group");
  }
  std::cout<<"PASS preparation failure preserves the game proxy lookup exactly once and retains committed generation aliases\n";
 }catch(...){cleanup();throw;}
 cleanup();
}
void PreparedRootViewCacheRegression(){
 namespace S=EiemInputSpanView;using namespace EiemDemandSharedGraph;
 auto bytes=std::make_shared<const Bytes>(Bytes{0x45,0x46,0x46});
 auto view=std::make_shared<const S::View>(
   std::vector<S::Span>{{S::literalSource,0,bytes->size(),bytes}},
   std::vector<size_t>{},S::ReadRange{});
 constexpr uint64_t token=0x139,source=0x56226220F15AB1E1ULL;
 PreparedRootViews firstGroup,secondGroup;
 Require(ReusePreparedRootView(firstGroup,token,true,false,view),
   "initial shared dependency group did not publish its root view");
 Require(ReusePreparedRootView(secondGroup,token,true,false,
       RequirePreparedRootView(firstGroup,token))&&
       RequirePreparedRootView(secondGroup,token)==view,
   "a cross-group prepared-input cache hit was not attached to the next group");
 Input root;root.key=0x290;root.categorySource=source;root.name="eff/19/root.ab";
 root.cab="source";root.view=RequirePreparedRootView(secondGroup,token);root.versionedRoot=true;
 Graph graph;graph.Commit({root},{},{});Input published;
 Require(graph.Find(root.key,published)&&published.view==view,
   "versioned root did not retain the cached native input view");
 bool missingRejected=false;try{RequirePreparedRootView({},token);}
   catch(const std::exception&){missingRejected=true;}
 Require(missingRejected,"missing per-group root view was allowed to trigger an original-input fallback");
 Input invalid=root;invalid.key++;invalid.name="eff/19/missing-root.ab";invalid.view.reset();
 bool emptyRejected=false;try{Graph strict;strict.Commit({invalid},{},{});}
   catch(const std::exception&){emptyRejected=true;}
 Require(emptyRejected,"shared graph accepted a versioned root without a streamable input view");
}
void FailedTargetInspectionRegression(){
 namespace D=DemandLoadingProbe;namespace R=EiemNativeRandomAccess;
 auto manifest=std::make_shared<D::Manifest>();manifest->serial=771;
 D::SharedScope shared(manifest);size_t attempts=0,reads=0;
 auto inspect=[&]{++attempts;R::Limits limits;limits.readBytes=0;
  R::Reader reader(1024,[&](size_t,unsigned char*,size_t){++reads;},limits);
 };
 // Model two different caller groups reaching the same input each frame.
 for(size_t i=0;i<100;++i){D::InspectTargetInput(shared,42,inspect);D::InspectTargetInput(shared,42,inspect);}
 Require(attempts==1&&reads==0,"exhausted target input retried for every character/UI caller");
 Require(!shared.targetDiscoveryChecked.count(42)&&!shared.targetDiscoveryMisses.count(42),"failed inspection was mislabeled as a complete negative lookup");
 D::SharedScope next(manifest);D::InspectTargetInput(next,42,inspect);
 Require(attempts==2,"a new manifest scope did not retry the failed input");
 size_t transient=0;
 D::InspectTargetInput(shared,84,[&]{++transient;throw std::runtime_error("dependency not ready");});
 D::InspectTargetInput(shared,84,[&]{++transient;});
 Require(transient==2&&shared.targetDiscoveryChecked.count(84),"transient dependency failure was permanently cached");
 for(const char* reason:{"native inspection read budget exhausted","native inspection metadata budget exhausted","native inspection block budget exhausted","native inspection field budget exhausted"}){
  auto failure=std::make_exception_ptr(R::InspectionBudgetExceeded{reason});
  Require(D::RememberPreparationFailure(shared,123,failure)&&shared.preparationFailures.count(123),"deterministic full preparation failure was not retained");
 }
 Require(!D::RememberPreparationFailure(shared,124,std::make_exception_ptr(std::runtime_error("dependency not ready")))&&!shared.preparationFailures.count(124),"transient full preparation failure became permanent");
 Require(D::RememberPreparationFailure(shared,125,std::make_exception_ptr(EiemNativeViewWriter::UnsupportedStorageFlags(0x86)))&&
   !D::InspectTargetInput(shared,125,[&]{++attempts;})&&attempts==2,
   "a known incompatible native block table was inspected again in the same manifest");
 Require(next.preparationFailures.empty(),"new manifest retained old preparation failure");
 {
  auto cached=std::make_shared<D::SharedScope>(manifest);cached->preparationFailures=shared.preparationFailures;
  D::sharedScopes.emplace(manifest->serial,cached);auto enabled=D::sharedInputsEnabled.exchange(true);
  try{
   for(size_t caller=0;caller<100;++caller)Require(!D::PrepareDependencyGroup(manifest,123,nullptr),"failed preparation did not preserve original input");
   D::DependencyGroup group;group.shared=cached;bool typed=false;
   try{group.Open(123);}catch(const R::InspectionBudgetExceeded&){typed=true;}
   Require(typed&&!group.headerReads,"cached deterministic dependency touched native/VFS APIs again");
  }catch(...){D::sharedInputsEnabled=enabled;D::sharedScopes.erase(manifest->serial);throw;}
  D::sharedInputsEnabled=enabled;D::sharedScopes.erase(manifest->serial);
 }

 {
  auto owner=std::make_shared<D::SharedScope>(manifest);
  D::DependencyGroup group;group.manifest=manifest;group.shared=owner;group.root=1;group.keys={7,2,4,1};
  group.native={{1,{7,2}},{2,{3}},{3,{1}},{4,{}}};
  owner->cabKeys={{"CAB-two",2},{"CAB-three",3},{"CAB-root",1}};
  owner->meshSourceLinks={{1,{"CAB-two"}},{2,{"CAB-three"}},{3,{"CAB-root"}},{4,{}}};
  std::vector<uint64_t> visited;
  auto visit=[&](uint64_t key){visited.push_back(key);return true;};
  Require(group.WalkMeshSources(group.MeshDiscoverySeeds(std::set<uint64_t>{}),visit)&&visited==std::vector<uint64_t>{1,2,3}&&group.headerReads==0,
    "structural source walk lost transitive/cyclic references, visited unrelated native dependency or reopened cached source");
  // A missing inspection result is retryable; links already read from another
  // owner remain available but do not falsely certify a complete negative.
  visited.clear();Require(!group.WalkMeshSources({1},[&](uint64_t key){visit(key);return key!=2;}),"partial source walk certified a complete negative");
  owner->meshSourceLinks.erase(2);visited.clear();
  Require(!group.WalkMeshSources({1},visit)&&visited==std::vector<uint64_t>{1,2},"missing intrinsic links became a permanent negative");
  owner->meshSourceLinks[2]={"CAB-three"};visited.clear();
  Require(group.WalkMeshSources({1},visit)&&visited==std::vector<uint64_t>{1,2,3},"transient source walk did not recover");
  visited.clear();Require(group.WalkMeshSources(group.MeshDiscoverySeeds(std::set<uint64_t>{4}),visit)&&visited==std::vector<uint64_t>{1,4,2,3},
    "known target seeding expanded unrelated native inputs");
 }
 std::cout<<"PASS target inspection budget failure shared across root callers; no false miss; structural/cyclic links, no unrelated metadata reads, new generation and transient retries preserved\n";
}
void CrossGroupRootDeclarationRegression(){
 namespace D=DemandLoadingProbe;namespace G=EiemDemandSharedGraph;
 auto state=std::make_shared<D::Manifest>();state->serial=0xEE184;
 auto shared=std::make_shared<D::SharedScope>(state);
 auto bytes=std::make_shared<const Bytes>(Bytes{0x45,0x46,0x46});
 auto view=std::make_shared<const EiemInputSpanView::View>(
   std::vector<EiemInputSpanView::Span>{{EiemInputSpanView::literalSource,0,bytes->size(),bytes}},
   std::vector<size_t>{},EiemInputSpanView::ReadRange{});
 constexpr uint64_t source=0x37B2125211C40BF3ULL,token=0xEE185,material=0xEE186;
 D::Q::Record record{token,state->serial,source,"main/ad35cf11f841152042ff8c13.ab",D::Q::Candidate::Yes};
 D::DependencyGroup first;first.manifest=state;first.shared=shared;first.root=source;
 first.prepared[token]=view;first.edges[source]={material};
 auto root=first.VersionedRoot(source,record);
 constexpr uint64_t carrierSource=0xEE188,carrierAlias=0xEE187;
 shared->graph.Commit({root},{},{{root.key,{carrierSource}},{source,{carrierSource}}});
 // A later scene reuses a prepared source input. PrepareMaterials is not called
 // again, so its per-group edge map is empty although the view still uses it.
 D::DependencyGroup later;later.manifest=state;later.shared=shared;later.root=0xF6A5CBA336A6B5ADULL;
 auto carrier=root;carrier.key=carrierAlias;carrier.categorySource=carrierSource;
 carrier.name="eff/reuse/carrier.ab";carrier.cab="CAB-reused-carrier";carrier.dependencies.clear();
 shared->graph.Commit({carrier},{{root.key,{carrierAlias}}},{{carrierAlias,{}}});
 shared->bundleNamespace.BindRoot(carrierSource,carrierAlias);
 Require(later.Native(source)==std::vector<uint64_t>{carrierSource},
   "publishing a carrier alias changed the cached native source closure");
 G::ReusePreparedRootView(later.prepared,token,true,false,view);
 auto cached=later.VersionedRoot(source,record);
 shared->graph.Commit({cached},{},{{cached.key,later.Native(source)}});
 Require(cached.view==root.view&&cached.dependencies==root.dependencies&&
   shared->graph.Edges(root.key)==std::vector<uint64_t>({material,carrierAlias})&&shared->graph.Size()==2,
   "cross-scene cached root lost its immutable authored dependency declaration");
 auto wrong=cached;wrong.dependencies.clear();bool rejected=false;
 try{shared->graph.Commit({wrong},{},{});}catch(const std::exception&){rejected=true;}
 Require(rejected,"cross-group reuse weakened shared input collision checks");
  D::DependencyGroup changed;changed.manifest=state;changed.shared=shared;
  changed.prepared[token]=view;changed.edges[source]={material+1};rejected=false;
  try{changed.VersionedRoot(source,record);}catch(const std::exception&){rejected=true;}
  Require(rejected,"cached native root silently reused a different authored dependency declaration");
  changed.edges.clear();changed.prepared[token]=std::make_shared<const EiemInputSpanView::View>(
    std::vector<EiemInputSpanView::Span>{{EiemInputSpanView::literalSource,0,bytes->size(),bytes}},
    std::vector<size_t>{},EiemInputSpanView::ReadRange{});rejected=false;
  try{changed.VersionedRoot(source,record);}catch(const std::exception&){rejected=true;}
  Require(rejected,"cached native root silently accepted a different prepared view");
 std::cout<<"PASS later scene reuses the complete prepared source declaration without loading resources\n";
}
void LazyAnimationOwnerLifetimeRegression(){
 namespace D=DemandLoadingProbe;
 auto folder=std::filesystem::temp_directory_path()/("eff-lazy-animation-owners-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
 auto root=folder/"plugin/mods/owners";
 std::filesystem::create_directories(root);
 struct Cleanup{std::filesystem::path folder,game;std::shared_ptr<const D::InstalledGeneration> installed;
   ~Cleanup(){gameDirectory=game;std::atomic_store(&D::installedGeneration,installed);std::error_code ignored;std::filesystem::remove_all(folder,ignored);}
 } cleanup{folder,gameDirectory,D::CurrentInstalledGeneration()};
 gameDirectory=folder;std::atomic_store(&D::installedGeneration,std::shared_ptr<const D::InstalledGeneration>{});
 const std::string ini="[Mod]\nformat=3\nid=LazyOwners\ncontrols=ini\n[Constants]\npersist $speed=1\n$x=0\n[ControlX]\nvariable=$x\nlabel=X\nmin=0\nmax=1\n[ResourceSamples]\ntype=animation-samples\npath=motion.effanim\n[AnimationLoop]\nsamples=ResourceSamples\nduration=1\nspeed_variable=$speed\nspeed=1\nloop=1\nautoplay=1\ntrack.0=$x\n";
 auto saveIni=[&](const std::string& value){std::ofstream out(root/"mod.ini");out<<value;Require(bool(out),"write animation reload fixture INI");};
 saveIni(ini);
 auto sampleBytes=[](double end){EiemRuntimeAuthorDirectory::Writer bytes;bytes.S("EFF_ANIMATION_SAMPLES/1");bytes.N(1);bytes.N(2);bytes.D(0);bytes.D(end);bytes.N(0);return bytes.b;};
 auto saveSamples=[&](const Bytes& samples){std::ofstream out(root/"motion.effanim",std::ios::binary);out.write(reinterpret_cast<const char*>(samples.data()),samples.size());Require(bool(out),"write animation reload fixture samples");};
 saveSamples(sampleBytes(1));
 auto generation=D::BuildInstalledGeneration();Require(generation->authors.size()==1,"animation reload fixture Mod not installed");
 std::atomic_store(&D::installedGeneration,generation);
 auto author=generation->authors.begin()->second;auto catalog=author->catalog;
 auto state=std::make_shared<D::Manifest>();state->serial=0xEA110;state->catalog=generation;auto shared=std::make_shared<D::SharedScope>(state);
 EiemShapeAnimation::Player player;player.Prepare(author->package);Require(catalog->OpenAnimationSamples()==0,"unhit autoplay read animation samples");
 for(uint64_t key:{1,2}){shared->preparedGroups[key]=key;auto& usage=shared->rootUsage[key];usage.mods.insert(author->package.id);usage.animationOwners.emplace(author->package.id,catalog->AcquireAnimationOwner());}
 player.Advance(author->package,author->package.defaults,.25);Require(catalog->OpenAnimationSamples()==1,"matched owners did not activate samples");
 D::RetireSharedLocked(shared,1);player.Advance(author->package,author->package.defaults,.25);
 Require(catalog->OpenAnimationSamples()==1&&std::abs(player.output.at("$x")-.5)<1e-6,"one owner retirement invalidated another owner's samples");
 const auto& oldClip=author->package.shapeAnimations.at("Loop");const auto* loaded=player.Samples(oldClip);
 auto checkReload=[&](const std::shared_ptr<const D::InstalledGeneration>& next){
   const auto& package=next->authors.at(author->package.id)->package;const auto& clip=package.shapeAnimations.at("Loop");
   Require(clip.sampleSource!=oldClip.sampleSource&&clip.SamplesActive(),"reload did not isolate validation or retain existing owner activity");
   EiemShapeAnimation::Player reloaded;reloaded.Prepare(package);reloaded.RetainCompatible(package,author->package,player);
   Require(std::abs(reloaded.output.at("$x")-.5)<1e-6&&reloaded.Samples(clip)==loaded,"reload lost playback position or decoded another copy of unchanged samples");
 };
 auto unchanged=D::BuildInstalledGeneration();Require(!unchanged->delta.changed,"no-op animation F10 changed resources");checkReload(unchanged);
 auto renamed=ini;renamed.replace(renamed.find("label=X"),7,"label=Renamed");saveIni(renamed);
 auto refreshed=D::BuildInstalledGeneration();Require(refreshed->delta.controlOnlyPackages.count(author->package.id),"label edit was not a control-only reload");checkReload(refreshed);
 auto invalid=ini;invalid.replace(invalid.find("max=1"),5,"max=0.25");saveIni(invalid);
 auto rejected=D::BuildInstalledGeneration();bool rejectedBinding=false;
 const auto& invalidPackage=rejected->authors.at(author->package.id)->package;
 Require(invalidPackage.loadError.empty()&&invalidPackage.controls.at("$x").maximum==.25,"invalid-samples test did not publish the new INI range");
 try{invalidPackage.shapeAnimations.at("Loop").sampleSource->Open();}catch(const std::exception& e){rejectedBinding=std::string(e.what())=="animation weight exceeds shape range";}
 Require(rejectedBinding&&player.Samples(oldClip)==loaded,"invalid INI binding bypassed revalidation or poisoned old playback");
 saveIni(ini);saveSamples(sampleBytes(.5));
 auto changed=D::BuildInstalledGeneration();auto changedData=changed->authors.at(author->package.id)->package.shapeAnimations.at("Loop").sampleSource->Open();
 Require(changedData.get()!=loaded&&changedData->scalar.at(0).back()==.5f,"edited samples reused old decoded bytes");
 D::RetireSharedLocked(shared,2);player.Advance(author->package,author->package.defaults,.1);
 const auto& newCatalog=refreshed->authors.at(author->package.id)->catalog;
 Require(catalog->OpenAnimationSamples()==0&&player.output.empty()&&!newCatalog->Directory().runtime.animations.at("Loop").SamplesActive()&&newCatalog->OpenAnimationSamples()==0,
   "final owner retirement retained sampled payload/output");
 std::cout<<"PASS lazy animation owners: no-op and INI-only F10 reuse, changed samples, binding revalidation and final retirement\n";
}
void PreparedGenerationRootLifetimeRegression(){
 namespace D=DemandLoadingProbe;namespace G=EiemDemandSharedGraph;
 auto state=std::make_shared<D::Manifest>();state->serial=0xEF301;
 auto shared=std::make_shared<D::SharedScope>(state);
 auto bytes=std::make_shared<const Bytes>(Bytes{1});
 auto view=std::make_shared<const EiemInputSpanView::View>(std::vector<EiemInputSpanView::Span>{{EiemInputSpanView::literalSource,0,1,bytes}},std::vector<size_t>{},EiemInputSpanView::ReadRange{});
 auto input=[&](uint64_t key,std::vector<uint64_t> deps){G::Input value;value.key=key;value.categorySource=10;
  value.name="eff/root-lifetime-"+std::to_string(key);value.cab="CAB-root-lifetime-"+std::to_string(key);value.view=view;value.dependencies=std::move(deps);return value;};
 auto root=input(100,{30});root.versionedRoot=true;
 shared->graph.Commit({root,input(20,{}),input(30,{40}),input(40,{})},{{10,{30}}},{});
 shared->bundleNamespace.BindRoot(10,100);
 shared->preparedGroups[10]=10;shared->preparedGroups[20]=20;
 shared->rootUsage[10].materials.insert("weapon");
 shared->materialVariants.emplace("weapon",EiemNativeStandaloneInput::Input{});
 // The game can reuse an already-loaded proxy without another load callback.
 // Retiring an unrelated resource must preserve the prepared Prefab's alias,
 // not just its native key and authored Material/Texture dependencies.
 D::RetireSharedLocked(shared,20);
 G::Input retained;
 Require(shared->preparedGroups.count(10)&&shared->graph.Find(100,retained)&&
         retained.view==view&&shared->graph.Size()==3,
  "unrelated proxy retirement discarded a still-prepared generation Prefab, leaving its cached alias unreadable");
 D::RetireSharedLocked(shared,100);
 Require(shared->preparedGroups.empty()&&!shared->graph.Size()&&shared->rootUsage.empty()&&shared->materialVariants.empty(),
  "final generation Prefab retirement retained its native root, input views or Material cache");
 std::cout<<"PASS prepared generation Prefab survives unrelated retirement and releases all inputs with its final owner\n";
}
void EffectSharedResourceLifetimeRegression(){
 namespace D=DemandLoadingProbe;namespace G=EiemDemandSharedGraph;
 auto state=std::make_shared<D::Manifest>();state->serial=0xEF300;
 auto shared=std::make_shared<D::SharedScope>(state);
 auto bytes=std::make_shared<const Bytes>(Bytes{1});
 auto view=std::make_shared<const EiemInputSpanView::View>(std::vector<EiemInputSpanView::Span>{{EiemInputSpanView::literalSource,0,1,bytes}},std::vector<size_t>{},EiemInputSpanView::ReadRange{});
 auto input=[&](uint64_t key,std::vector<uint64_t> deps){G::Input value;value.key=key;value.categorySource=10;
  value.name="eff/effect-resource-"+std::to_string(key);value.cab="CAB-effect-resource-"+std::to_string(key);value.view=view;value.dependencies=std::move(deps);return value;};
 shared->graph.Commit({input(10,{30}),input(20,{30}),input(30,{40}),input(40,{})},{},{});
 shared->preparedGroups[10]=10;shared->activeAuthorProxies.insert(20);shared->effectRoots[20]=2;
 shared->rootUsage[10].materials.insert("shared");shared->rootUsage[20].materials.insert("shared");shared->materialVariants.emplace("shared",EiemNativeStandaloneInput::Input{});
 D::RetireSharedLocked(shared,10);
 Require(shared->graph.Size()==3&&shared->materialVariants.size()==1,"retiring a model discarded the effect's shared Material/Texture");
 D::EffectResourceLease first;first.shared=shared;first.roots={20};first.Release();first.Release();
 Require(shared->effectRoots.at(20)==1&&shared->graph.Size()==3&&shared->materialVariants.size()==1,"one effect owner release invalidated another owner or released twice");
 D::EffectResourceLease last;last.shared=shared;last.roots={20};last.Release();
 Require(shared->effectRoots.empty()&&shared->activeAuthorProxies.count(20)&&shared->graph.Size()==3&&shared->materialVariants.size()==1,
  "effect release unloaded a Bundle still owned by the game's active proxy");
 D::RetireSharedLocked(shared,20);
 Require(!shared->graph.Size()&&shared->rootUsage.empty()&&shared->materialVariants.empty(),"game proxy retirement retained author Resource inputs or caches");
 std::cout<<"PASS effect/shared model resources: two effect owners, model retirement, game proxy release and final graph/cache reclamation\n";
}
void CachedResourceLogicalUsageRegression(){
 namespace D=DemandLoadingProbe;namespace A=EiemDemandAuthorResources;
 auto state=std::make_shared<D::Manifest>();state->serial=0xEF310;
 D::DependencyGroup group;group.manifest=state;group.shared=std::make_shared<D::SharedScope>(state);
 EiemNativeInput::Identity materialIdentity{"assets/current/shared.mat","Shared"},textureIdentity{"assets/current/star.png","Star"};
 group.native[10]={};
 group.shared->preparationFailures.emplace(10,std::make_exception_ptr(std::runtime_error("cached Material reopened a verified source Bundle")));
 group.shared->logicalDependencies.emplace(materialIdentity,D::LogicalDependencyBinding{{"CAB-material-source",1},10,21});
 group.shared->logicalDependencies.emplace(textureIdentity,D::LogicalDependencyBinding{{"CAB-texture-source",7},10,28});
 auto texture=std::make_shared<A::Texture>();texture->source=textureIdentity;texture->cab="CAB-texture-source";texture->id=7;
 A::Material material;material.declaration.source=materialIdentity;material.declaration.hash="cached";
 material.textures.emplace("_MainTex",std::make_pair(texture->cab,texture->id));material.textureAssets.emplace("_MainTex",texture);
 const auto cacheKey=material.ownerRoot.u8string()+"\n"+materialIdentity.path+"\n"+materialIdentity.asset+
  "\nCAB-material-source/1\ncached\n_MainTex=CAB-texture-source/7";
 auto bytes=std::make_shared<const Bytes>(Bytes{1});
 auto view=std::make_shared<const EiemInputSpanView::View>(std::vector<EiemInputSpanView::Span>{{EiemInputSpanView::literalSource,0,1,bytes}},std::vector<size_t>{},EiemInputSpanView::ReadRange{});
 EiemNativeStandaloneInput::Input input;input.cab="CAB-private-material";input.view=view;
 input.dependencies.emplace("CAB-game-shader",3);group.shared->materialVariants.emplace(cacheKey,input);
 group.root=100;group.consumer=100;group.shared->cabKeys.emplace("CAB-game-shader",40);
 auto published=group.Input(input.cab,view);published.sourceView=view;published.dependencies={40};
 group.shared->graph.Commit({published},{},{{40,{}}});
 auto result=group.MaterialInput(material);
 Require(result.cab==input.cab&&group.usedMaterials.count(cacheKey)&&group.usedLogicalDependencies.size()==2&&
  group.usedLogicalDependencies.count(materialIdentity)&&group.usedLogicalDependencies.count(textureIdentity),
  "cached Material omitted its game Texture source from the new consumer's logical lifetime");
 D::M::Shared materials;materials.inputs.emplace(input.cab,result);group.AddResourceInputs(materials);
 Require(group.inputs.size()==1&&group.inputs.front().dependencies==std::vector<uint64_t>{40}&&
  group.edges.at(group.consumer)==std::vector<uint64_t>{published.key}&&group.sources.empty(),
  "cached Material did not attach its complete published dependencies to the new PFB without source reads");
 auto invalid=std::make_shared<A::Texture>(*texture);invalid->id=8;
 material.textureAssets.at("_MainTex")=invalid;
 bool rejected=false;
 try{group.MaterialInput(material);}catch(const std::runtime_error& error){
  if(std::string_view(error.what())!="cached game Texture identity differs from the current manifest")throw;
  rejected=true;
 }
 Require(rejected,"cached Texture from another native manifest was silently reused");
 std::cout<<"PASS cached Material/Texture reuse retains current logical source usage without reading author payloads\n";
}
void RealEffectSharedInputRegression(const std::filesystem::path& root){
 namespace D=DemandLoadingProbe;namespace G=EiemDemandSharedGraph;namespace I=D::EiemNativeGenerationIdentity;
 namespace A=EiemDemandAuthorResources;namespace R=EiemNativeRandomAccess;
 auto catalog=std::make_shared<A::Catalog>(root);Package package;EiemAuthorControlMetadata::Apply(catalog->Directory().runtime,package);catalog->BindEffects(package);
 Require(!package.effects.empty(),"shared effect fixture has no relationship");const auto& effect=*package.effects.begin()->second.native;
 auto meshBinding=std::find_if(effect.authorResources.begin(),effect.authorResources.end(),[](const auto& row){return row.type=="Mesh";});
 Require(meshBinding!=effect.authorResources.end(),"shared effect fixture has no Mesh Resource");auto mesh=catalog->GetMeshResource(meshBinding->resource);
 auto state=std::make_shared<D::Manifest>();state->serial=0xEF320;auto shared=std::make_shared<D::SharedScope>(state);
 std::vector<I::View> sources;for(const auto& source:effect.bundles)sources.push_back(source.open());
 auto raw=R::Reader(sources.front()->Size(),[view=sources.front()](size_t at,unsigned char* out,size_t n){view->ReadAt(at,out,n);});
 const auto sourceCab=raw.directory.members.front().name;
 auto commit=[&](uint64_t privateScope,const std::string& label){
  D::DependencyGroup group;group.manifest=state;group.shared=shared;group.root=10;
  group.keys={group.root};group.directNative.emplace(group.root,std::vector<uint64_t>{});
  for(const auto& row:I::Collect(privateScope,sources))group.privateMembers.emplace(row.first,I::Scoped(shared->serial,row.second));
  auto meshInput=group.Input(mesh->native.first,mesh->input);group.inputs.push_back(meshInput);
  auto bound=EiemEffectRelocation::Bind(sources.front(),0,effect.gameResources,[](const auto&)->EiemEffectRelocation::Reference{return {"CAB-11111111111111111111111111111111",11};},
   effect.authorResources,[&](const auto& resource)->EiemEffectRelocation::Reference{return resource.type=="Mesh"?mesh->native:EiemEffectRelocation::Reference{privateScope==1?"CAB-22222222222222222222222222222222":"CAB-33333333333333333333333333333333",22};});
  auto input=group.Input("effect/"+label,bound);input.cab=sourceCab;input.dependencies={meshInput.key};group.inputs.push_back(input);
  D::CommitDependencyInputs(group);return input.key;
 };
 auto first=commit(1,"first"),second=commit(2,"second");
 G::Input left,right;Require(shared->graph.Find(first,left)&&shared->graph.Find(second,right)&&shared->graph.Size()==3,
  "two effect variants duplicated or discarded their shared Mesh input");
 Require(left.NativeMetadataKey()==10&&right.NativeMetadataKey()==10,
  "effect variants did not receive a verified native metadata leaf");
 auto inspect=[](const I::View& view){R::Reader reader(view->Size(),[view](size_t at,unsigned char* out,size_t n){view->ReadAt(at,out,n);});
  auto member=reader.directory.members.front();auto layout=reader.Layout(member);return std::make_pair(member.name,layout.externals);};
 auto firstIdentity=inspect(left.view),secondIdentity=inspect(right.view);
 Require(firstIdentity.first!=secondIdentity.first&&firstIdentity.first!=sourceCab&&secondIdentity.first!=sourceCab,
  "two resource bindings reused one private native effect CAB");
 Require(left.dependencies==right.dependencies&&!shared->generationNames.count(sourceCab),
  "private effect CAB contaminated common resource identity or consumer dependency sharing");
 shared->effectRoots[first]=1;shared->effectRoots[second]=1;shared->effectRoots.erase(first);D::RetireSharedLocked(shared,first,false);
 Require(shared->graph.Size()==2,"retiring one effect discarded the shared Mesh or retained its private input");
 shared->effectRoots.erase(second);D::RetireSharedLocked(shared,second,false);
 Require(!shared->graph.Size()&&shared->vfsRoutes.empty(),"final effect retirement retained shared input or VFS routes");
 std::cout<<"PASS real effect shared input assembly: two independent native CABs, one Mesh, immutable source, staged VFS routes and final retirement\n";
}
void SyntheticUnloadDependencyRegression(){
 namespace D=DemandLoadingProbe;namespace G=EiemDemandSharedGraph;namespace S=StartupDependencies;using namespace Test;
 auto oldShared=D::sharedApi;auto oldStartup=S::api;auto oldDirect=S::originalDirect;
 auto oldOriginal=D::originalSharedUnloadDependencies;auto oldInvoke=il2cpp_runtime_invoke;
 auto oldRetain=D::originalRetainBundleRef;auto oldRetirePending=D::sharedRetirementsPending.load();
  auto oldLookup=D::originalSharedProxyLookup;
 auto oldField=il2cpp_field_get_value;auto oldNew=il2cpp_object_new;auto oldClass=il2cpp_object_get_class;auto oldWidth=propertyElementWidth;
 std::map<void*,S::PoolBinding> oldPools;{std::lock_guard<std::mutex> lock(S::poolMutex);oldPools=S::manifestPools;}
 auto oldEnabled=D::sharedInputsEnabled.exchange(true);
 struct Fixture{bool unloaded=false;unsigned originals=0,manifestMisses=0,poolAllocs=0,poolDisposes=0;std::vector<std::pair<void*,void*>> releases;std::map<void*,unsigned> refs;};
 static Fixture fixture;fixture={};
 static constexpr uint64_t rootKey=0x9BD666C7727C32B7ULL,source=0x89A4103CC3AC1450ULL,material=0xEE191,native=0xEE192,nativeSource=0xEE194,texture=0xEE196,otherRoot=0xEE197;
 static constexpr uint64_t nextRoot=0xEE198,nextNative=0xEE199;
 auto state=std::make_shared<D::Manifest>();state->serial=0xEE190;state->object=RuntimeShapes::Ref::Make(dependencyManifest,false);
 auto shared=std::make_shared<D::SharedScope>(state);
 auto bytes=std::make_shared<const Bytes>(Bytes{1});
 auto view=std::make_shared<const EiemInputSpanView::View>(std::vector<EiemInputSpanView::Span>{{EiemInputSpanView::literalSource,0,1,bytes}},std::vector<size_t>{},EiemInputSpanView::ReadRange{});
 G::Input root;root.key=rootKey;root.categorySource=source;root.name="eff/unload/root.ab";root.cab="CAB-unload";root.view=view;root.versionedRoot=true;root.dependencies={material};
 auto second=root;second.key=otherRoot;second.categorySource=source+1;second.name="eff/unload/second.ab";
 auto materialInput=root;materialInput.key=material;materialInput.name="eff/unload/material.ab";materialInput.cab="CAB-unload-material";materialInput.versionedRoot=false;materialInput.dependencies={texture};
 shared->graph.Commit({root,second,materialInput},{},
   {{rootKey,{nativeSource}},{otherRoot,{nativeSource}},{nativeSource,{}},{texture,{}}});
 shared->bundleNamespace.BindRoot(source,rootKey);shared->bundleNamespace.BindRoot(source+1,otherRoot);
 auto record=D::registry.Observe(state->serial,source,"main/unload.ab",D::Q::Candidate::Yes);
 auto prepared=std::make_shared<D::PreparedInput>();prepared->view=view;prepared->ready=true;
 D::preparedInputs.emplace(record.token,prepared);shared->preparedGroups[source]=record.token;
 D::manifests.emplace(dependencyManifest,state);D::sharedScopes.emplace(state->serial,shared);
 auto cleanup=[&]{D::manifests.erase(dependencyManifest);D::sharedScopes.erase(state->serial);D::sharedScopes.erase(state->serial+1);D::sharedApi=oldShared;S::api=oldStartup;S::originalDirect=oldDirect;
   D::originalSharedUnloadDependencies=oldOriginal;il2cpp_runtime_invoke=oldInvoke;il2cpp_field_get_value=oldField;il2cpp_object_new=oldNew;il2cpp_object_get_class=oldClass;propertyElementWidth=oldWidth;D::sharedInputsEnabled=oldEnabled;
   D::originalRetainBundleRef=oldRetain;D::originalSharedProxyLookup=oldLookup;D::sharedRetirementsPending=oldRetirePending;
   D::registry.RetireScope(state->serial);D::preparedInputs.erase(record.token);
   {std::lock_guard<std::mutex> lock(S::poolMutex);S::manifestPools=oldPools;}dependencyLists.clear();};
 try{
  D::sharedApi.proxyHashField=(void*)0x7910;D::sharedApi.managerTryGetBundleProxy=(void*)0x7912;D::sharedApi.proxyReleaseBundleRef=(void*)0x7913;
  S::api.managerManifest=(void*)144;S::api.proxyIsUnloaded=(void*)0x7911;S::api.listClass=(void*)700;S::api.listCtor=(void*)140;S::api.listItems=(void*)18;S::api.listSize=(void*)19;S::api.listAdd=(void*)141;propertyElementWidth=8;
  S::api.poolAllocate=(void*)0x7914;S::api.listDispose=(void*)0x7915;
  {std::lock_guard<std::mutex> lock(S::poolMutex);S::manifestPools.insert_or_assign(dependencyManifest,S::PoolBinding{RuntimeShapes::Ref::Make(dependencyManifest,true),RuntimeShapes::Ref::Make((void*)0x7916,false)});}
  il2cpp_object_get_class=[](void* object)->void*{return dependencyLists.count(object)?(void*)700:GetClass(object);};
  il2cpp_object_new=[](void*)->void*{auto b=std::make_unique<Bytes>(8);auto p=b->data();storage.push_back(std::move(b));dependencyLists[p]={};return p;};
  S::originalDirect=[](void*,uint64_t key,void* list,void*)->bool{Require(key==source,"synthetic unload queried the native manifest with an alias");dependencyLists[list]={nativeSource};return true;};
  D::originalSharedUnloadDependencies=[](void*,void* proxy,void*){++fixture.originals;if(proxy==(void*)0x7920)++fixture.manifestMisses;};
  D::originalRetainBundleRef=[](void* child,void*,void*){++fixture.refs[child];};
  D::originalSharedProxyLookup=[](void*,uint64_t key,bool,void*)->void*{return (void*)uintptr_t(key);};
  il2cpp_field_get_value=[](void* self,void* field,void* out){if(field==(void*)0x7910){*(uint64_t*)out=self==(void*)0x7920?rootKey:self==(void*)0x7922?material:self==(void*)0x7923?otherRoot:uintptr_t(self);return;}FieldValue(self,field,out);};
  il2cpp_runtime_invoke=[](void* method,void* self,void** args,void** exception)->void*{
   if(method==(void*)0x7911)return &fixture.unloaded;
   if(method==(void*)0x7912){auto key=*(uint64_t*)args[0];Require(key==material||key==native||key==texture,"unload resolved a dependency outside its exact direct list");return (void*)uintptr_t(key);}
   if(method==(void*)0x7913){Require(fixture.refs.at(self)>0,"shared dependency was released more times than retained");--fixture.refs.at(self);fixture.releases.emplace_back(self,args[0]);return nullptr;}
   if(method==(void*)0x7914){++fixture.poolAllocs;return il2cpp_object_new(S::api.listClass);}
   if(method==(void*)0x7915){++fixture.poolDisposes;return nullptr;}
   return Invoke(method,self,args,exception);
  };
  auto loads=memoryCalls,leases=leaseRequests,scans=sceneQueries;
  auto retain=[](const std::shared_ptr<D::SharedScope>& owner,void* parent,uint64_t key,std::initializer_list<void*> children){
    D::SharedDependencyRetainScope scope(parent,owner,key);
    for(auto child:children)D::SharedRetainBundleRef(child,parent,nullptr);
    scope.Publish();
  };
  auto query=[&](uint64_t key,bool direct){
    auto list=il2cpp_object_new(S::api.listClass);bool result=false;
    Require(D::SharedDependencies(dependencyManifest,key,list,direct,result)&&result,
      "game could not query the bound native dependencies");
    return dependencyLists.at(list);
  };
  D::MarkSharedProxyActive(shared,rootKey);D::MarkSharedProxyActive(shared,otherRoot);D::MarkSharedProxyActive(shared,material);
  retain(shared,(void*)0x7922,material,{(void*)texture});
  retain(shared,(void*)0x7920,rootKey,{(void*)nativeSource,(void*)material});
  // A previously unmodified dependency gains a generation alias while the
  // first model still owns the native proxy.
  auto isolated=root;isolated.key=native;isolated.categorySource=nativeSource;
  isolated.name="eff/unload/isolated.ab";isolated.cab="CAB-unload-isolated";isolated.dependencies.clear();
  shared->graph.Commit({isolated},{},{{native,{}}});
  shared->bundleNamespace.BindRoot(nativeSource,native);
  D::MarkSharedProxyActive(shared,native);
  retain(shared,(void*)0x7923,otherRoot,{(void*)native,(void*)material});
  Require(query(rootKey,false)==std::vector<uint64_t>({nativeSource,material,texture})&&
    query(otherRoot,false)==std::vector<uint64_t>({native,material,texture})&&
    query(rootKey,true)==std::vector<uint64_t>({nativeSource,material}),
    "later alias publication changed an existing dependency or left the new request waiting for the original key");
  {
    D::SharedDependencyRetainScope reselect((void*)0x7920,shared,rootKey);
    Require(D::SharedGetOrCreate(manager,nativeSource,false,nullptr)==(void*)nativeSource,
      "repeated lookup transferred an outstanding original dependency to a newly published alias");
  }
  auto newer=std::make_shared<D::Manifest>();newer->serial=state->serial+1;newer->object=state->object;
  auto next=std::make_shared<D::SharedScope>(newer);
  auto nextPrefab=second;nextPrefab.key=nextRoot;nextPrefab.dependencies.clear();
  auto nextCarrier=isolated;nextCarrier.key=nextNative;
  next->graph.Commit({nextPrefab,nextCarrier},{},{{nextRoot,{nativeSource}},{nextNative,{}}});
  next->bundleNamespace.BindRoot(second.categorySource,nextRoot);next->bundleNamespace.BindRoot(nativeSource,nextNative);
  D::sharedScopes.emplace(newer->serial,next);D::manifests.at(dependencyManifest)=newer;
  retain(next,(void*)nextRoot,nextRoot,{(void*)nextNative});
  Require(query(otherRoot,false)==std::vector<uint64_t>({native,material,texture})&&
    query(nextRoot,false)==std::vector<uint64_t>{nextNative},
    "F10 mixed dependency readiness between retained and current PFB generations");
  {
    D::SharedDependencyRetainScope reselect((void*)0x7923,shared,otherRoot);
    Require(D::SharedGetOrCreate(manager,nativeSource,false,nullptr)==(void*)native,
      "old F10 proxy reselected the current generation's dependency");
  }
  D::manifests.at(dependencyManifest)=state;
  fixture.unloaded=true;D::SharedUnloadDependencies(manager,(void*)0x7920,nullptr);
  Require(!fixture.manifestMisses&&fixture.releases==std::vector<std::pair<void*,void*>>{{(void*)nativeSource,(void*)0x7920},{(void*)material,(void*)0x7920}},
   "synthetic PFB unloaded a current alias instead of releasing the native dependency it had retained");
  Require(shared->pendingRetires.count(rootKey),"game notified dependency unload without ClearAll and left a prepared root resident");
  D::SharedUnloadDependencies(manager,(void*)0x7920,nullptr);
  Require(fixture.releases.size()==2,"duplicate unload released the same dependencies again");
  Require(D::PrepareDependencyGroup(state,source,nullptr)&&shared->pendingRetires.count(rootKey)&&
    D::preparedInputs.count(record.token),"preparation retired the Prefab it had just returned for an immediate reselect");
  D::MarkSharedProxyActive(shared,rootKey);D::PumpSharedRetirements();
  Require(shared->graph.Size()==4&&D::preparedInputs.count(record.token),"new load lost its input to the preceding proxy unload");
  fixture.unloaded=false;D::SharedUnloadDependencies(manager,(void*)0x7920,nullptr);
  Require(fixture.releases.size()==2&&!fixture.originals,"synthetic dependency release did not preserve the game's unloaded-status guard");
  Require(fixture.refs.at((void*)native)==1&&fixture.refs.at((void*)material)==1&&fixture.refs.at((void*)texture)==1,
   "unloading one consumer released another consumer or flattened the Material's texture ownership");
  fixture.unloaded=true;D::SharedUnloadDependencies(manager,(void*)0x7920,nullptr);
  D::PumpSharedRetirements();
  uint64_t alias=0;G::Input kept;
  Require(!shared->graph.Find(rootKey,kept)&&shared->graph.Find(material,kept)&&!D::preparedInputs.count(record.token)&&
    !D::registry.Get(record.token).token&&!D::PublishedRootAlias(*shared,source,alias),
    "recycle without ClearAll retained the retired Prefab, or evicted the other model's Material");
  D::manifests.at(dependencyManifest)=newer;
  fixture.unloaded=true;D::SharedUnloadDependencies(manager,(void*)0x7923,nullptr);
  Require(fixture.refs.at((void*)native)==0&&fixture.refs.at((void*)material)==0&&fixture.refs.at((void*)texture)==1,
   "old-generation shared dependency refs were not released by their last consumer");
  Require(fixture.refs.at((void*)nextNative)==1&&
    query(nextRoot,false)==std::vector<uint64_t>{nextNative}&&!D::SharedDependencyRetainScope::Read(shared,otherRoot),
    "old-generation retirement removed active F10 dependencies or kept its own bindings");
  D::SharedUnloadDependencies(manager,(void*)0x7922,nullptr);
  Require(fixture.refs.at((void*)texture)==0&&fixture.releases.back()==std::make_pair((void*)texture,(void*)0x7922)&&!fixture.poolAllocs&&!fixture.poolDisposes,
   "synthetic Material unload lost its direct texture release or re-queried the native manifest");
  D::SharedUnloadDependencies(manager,(void*)0x7921,nullptr);D::SharedUnloadDependencies(manager,nullptr,nullptr);
  Require(fixture.originals==2&&!fixture.manifestMisses,"native/null unload did not preserve the original manager call");
  Require(memoryCalls==loads&&leaseRequests==leases&&sceneQueries==scans,"unload dependency release loaded resources or scanned the scene");
 }catch(...){cleanup();throw;}cleanup();
 std::cout<<"PASS synthetic unload releases the original native/authored refs, guards reuse and retires without ClearAll\n";
}
void SharedMetadataAliasRouteRegression(){
 namespace D=DemandLoadingProbe;namespace G=EiemDemandSharedGraph;namespace S=StartupDependencies;using namespace Test;
 Require(D::IsBundleKeyFieldType("System.Int64")&&D::IsBundleKeyFieldType("System.UInt64")&&
   !D::IsBundleKeyFieldType("System.Int32"),
   "operation Bundle key ABI did not accept both signed and unsigned 64-bit fields");
 auto oldShared=D::sharedApi;auto oldStartup=S::api;auto oldTree=D::originalTree;auto oldTreeSync=D::originalTreeSync;
 auto oldLookup=D::originalSharedProxyLookup;auto oldDirect=S::originalDirect;auto oldAll=S::originalAll;auto oldRetain=D::originalRetainBundleRef;
 auto oldUnload=D::originalSharedUnloadDependencies;auto oldReady=D::originalSharedDependencyReady;
 auto oldOperation=D::originalSharedOperationUpdate;auto oldPriority=D::originalSharedPriorityAssetBundle;
 const auto oldOperationCalls=D::sharedOperationUpdateCalls.load();const auto oldPriorityObservations=D::sharedPriorityObservations.load();
 auto oldInvoke=il2cpp_runtime_invoke;auto oldField=il2cpp_field_get_value;auto oldSet=il2cpp_field_set_value;
 auto oldNew=il2cpp_object_new;auto oldWidth=propertyElementWidth;
 auto oldEnabled=D::sharedInputsEnabled.exchange(true);auto oldManifests=D::manifests;auto oldScopes=D::sharedScopes;
 const auto oldRaw=D::sharedTreeRawArmed.exchange(false);const auto oldMatches=D::sharedLoadTreeMatches.load();
 struct Fixture {
  std::map<void*,uint64_t> proxyKeys;
  std::map<void*,uint64_t> expectedAliases;
  std::map<uint64_t,void*> proxiesByQueuedKey;
  std::set<uint64_t> nativeManifestKeys;
  void* manifest=dependencyManifest;
  void* nativeProxy=nullptr;
  uint64_t nativeBundleKey=0;
  std::vector<uint64_t> priorityKeys;
  std::vector<void*> scheduled;
  std::vector<std::pair<void*,void*>> retained;
  std::vector<uint64_t> unloaded,readyKeys;
  std::map<void*,unsigned> dependencyRefs;
  std::set<void*> queued;
  unsigned treeCalls=0,treeSyncCalls=0,operationCalls=0,priorityCalls=0,nativeUnloads=0;
  bool unloadedStatus=false;
 };
 static Fixture fixture;fixture={};
 static void* const hashField=(void*)0x7A10;
 static void* const managerField=(void*)0x7A11;
 static void* const managerManifest=(void*)0x7A12;
 static void* const operationField=(void*)0x7A13;
 static void* const terminalStatus=(void*)0x7A14;
 static void* const unloadedStatus=(void*)0x7A17;
 static void* const lookup=(void*)0x7A18;
 static void* const release=(void*)0x7A19;
 static void* const retain=(void*)0x7A15;
 static void* const scratchList=(void*)0x7A16;
 static constexpr uint64_t aliasA=0xA101FEE012345678,aliasB=0xA102;
 static constexpr uint64_t sourceA=0xB201,sourceB=0xB202;
 static constexpr uint64_t nativeParentKey=0xC304,nativeGrandparentKey=0xC305,lateKey=0xA105;
 static void* const nativeParent=(void*)0x7A25;
 static void* const nativeGrandparent=(void*)0x7A29;
 const std::vector<std::pair<void*,std::pair<uint64_t,uint64_t>>> routes{
  {(void*)0x7A20,{aliasA,sourceA}},{(void*)0x7A21,{aliasB,sourceB}}};
 auto state=std::make_shared<D::Manifest>();state->serial=0x7A30;state->object=RuntimeShapes::Ref::Make(fixture.manifest,false);
 auto shared=std::make_shared<D::SharedScope>(state);
 auto byteOwner=std::make_shared<const Bytes>(Bytes{0x2A});
 auto view=std::make_shared<const EiemInputSpanView::View>(
  std::vector<EiemInputSpanView::Span>{{EiemInputSpanView::literalSource,0,1,byteOwner}},
  std::vector<size_t>{},EiemInputSpanView::ReadRange{});
 std::vector<G::Input> inputs;
 for(const auto& route:routes){const auto alias=route.second.first,source=route.second.second;
  fixture.proxyKeys.emplace(route.first,alias);fixture.expectedAliases.emplace(route.first,alias);
  fixture.proxiesByQueuedKey.emplace(alias,route.first);
  fixture.nativeManifestKeys.insert(source);
  shared->bundleNamespace.BindRoot(source,alias);
  G::Input input;input.key=alias;input.categorySource=source;input.name="eff/route/"+std::to_string(alias)+".ab";
  input.cab="CAB-route-"+std::to_string(alias);input.view=view;input.versionedRoot=true;inputs.push_back(std::move(input));}
 shared->graph.Commit(inputs,{},{});D::manifests[fixture.manifest]=state;D::sharedScopes[state->serial]=shared;
 fixture.nativeProxy=(void*)0x7A22;fixture.nativeBundleKey=0xC303;
 fixture.proxyKeys.emplace(fixture.nativeProxy,fixture.nativeBundleKey);
 fixture.proxiesByQueuedKey.emplace(fixture.nativeBundleKey,fixture.nativeProxy);
 D::sharedApi.proxyHashField=(void*)hashField;S::api.proxyManagerField=(void*)managerField;S::api.managerManifest=(void*)managerManifest;
 il2cpp_field_get_value=[](void* self,void* field,void* out){
  if(field==hashField){*(uint64_t*)out=fixture.proxyKeys.at(self);return;}
  if(field==managerField){*(void**)out=manager;return;}
  if(field==operationField){*(int32_t*)out=fixture.queued.count(self)?1:0;return;}
  FieldValue(self,field,out);
 };
 il2cpp_field_set_value=[](void* self,void* field,void* value){
  Require(field==hashField,"metadata route wrote a non-key proxy field");fixture.proxyKeys.at(self)=*(uint64_t*)value;
 };
 il2cpp_runtime_invoke=[](void* method,void* self,void** args,void** exception)->void*{
  if(method==managerManifest){*exception=nullptr;return fixture.manifest;}
  if(method==terminalStatus){*exception=nullptr;return &no;}
  if(method==unloadedStatus){*exception=nullptr;return fixture.unloadedStatus?&yes:&no;}
  if(method==lookup){*exception=nullptr;auto found=fixture.proxiesByQueuedKey.find(*(uint64_t*)args[0]);
   return found==fixture.proxiesByQueuedKey.end()?nullptr:found->second;}
  if(method==release){*exception=nullptr;Require(args[0]==nativeParent&&fixture.dependencyRefs.at(self)>0,"unexpected native dependency release");
   --fixture.dependencyRefs.at(self);fixture.unloaded.push_back(fixture.proxyKeys.at(self));return nullptr;}
  if(method==retain){*exception=nullptr;D::SharedRetainBundleRef(self,args[0],nullptr);return nullptr;}
  return Invoke(method,self,args,exception);
 };
 D::originalRetainBundleRef=+[](void* child,void* parent,void*){fixture.retained.emplace_back(child,parent);++fixture.dependencyRefs[child];};
 D::originalTree=+[](void*,void*,void* proxy,int32_t,int32_t,bool,int32_t,void*){
  const auto nativeKey=fixture.proxyKeys.at(proxy);
  Require(fixture.nativeManifestKeys.count(nativeKey),"native Bundle metadata lookup received an EFF generation alias");
  G::Input input;
  Require(D::SharedInput(fixture.manifest,nativeKey,input)&&input.key==fixture.expectedAliases.at(proxy),
    "scoped native Bundle key did not resolve to its EFF generation input");
  uint64_t logicalKey=0;std::shared_ptr<D::SharedScope> owner;void* resolvedManifest=nullptr;
  Require(D::SharedProxyInput(proxy,logicalKey,input,&owner,&resolvedManifest)&&logicalKey==input.key&&
    owner&&resolvedManifest==fixture.manifest,"proxy callbacks lost the EFF alias while native metadata was scoped");
  ++fixture.treeCalls;
 };
 D::originalTreeSync=+[](void*,void*,void* proxy,int32_t,void*){
  const auto nativeKey=fixture.proxyKeys.at(proxy);
  Require(fixture.nativeManifestKeys.count(nativeKey),"sync native Bundle metadata lookup received an EFF generation alias");
  G::Input input;
  Require(D::SharedInput(fixture.manifest,nativeKey,input)&&input.key==fixture.expectedAliases.at(proxy),
    "sync native Bundle key did not resolve to its EFF generation input");
  uint64_t logicalKey=0;std::shared_ptr<D::SharedScope> owner;void* resolvedManifest=nullptr;
  Require(D::SharedProxyInput(proxy,logicalKey,input,&owner,&resolvedManifest)&&logicalKey==input.key&&
    owner&&resolvedManifest==fixture.manifest,"sync proxy callbacks lost the EFF alias while native metadata was scoped");
  ++fixture.treeSyncCalls;
 };
 D::originalSharedOperationUpdate=+[](void*,void* operation,void*){
  uint64_t queuedKey=0;void* proxy=nullptr;
  memcpy(&queuedKey,static_cast<const uint8_t*>(operation)+16,sizeof(queuedKey));
  memcpy(&proxy,static_cast<const uint8_t*>(operation)+32,sizeof(proxy));
  auto selected=fixture.proxiesByQueuedKey.find(queuedKey);
  Require(selected!=fixture.proxiesByQueuedKey.end()&&selected->second==proxy,
    "operation scheduler could not resolve its queued BundleProxy identity");
  const auto alias=fixture.expectedAliases.find(proxy);
  if(alias==fixture.expectedAliases.end()){
    Require(proxy==fixture.nativeProxy&&queuedKey==fixture.nativeBundleKey,
      "unmatched native operation identity was changed");
    Require(!D::activeSharedLoadRoute,"an unmatched operation acquired an EFF request owner");
  }else{
    Require(queuedKey==alias->second&&fixture.proxyKeys.at(proxy)==queuedKey,
      "scheduler operation key did not match its generation-scoped BundleProxy key");
    Require(D::activeSharedLoadRoute&&D::activeSharedLoadRoute->proxy==proxy&&
      D::activeSharedLoadRoute->input.key==queuedKey,"inlined async operation lost its matched proxy owner");
    G::Input input;
    Require(D::SharedInput(fixture.manifest,queuedKey,input)&&input.key==alias->second,
      "scheduler-selected generation alias did not resolve to its EFF input");
    uint64_t logicalKey=0;std::shared_ptr<D::SharedScope> owner;void* resolvedManifest=nullptr;
    Require(D::SharedProxyInput(proxy,logicalKey,input,&owner,&resolvedManifest)&&logicalKey==input.key&&
      owner&&resolvedManifest==fixture.manifest,"queued operation callbacks lost the EFF alias");
    ++fixture.operationCalls;
  }
  static_cast<uint8_t*>(operation)[8]=0x5A;
 };
 D::originalSharedPriorityAssetBundle=+[](void*,void*,int64_t bundleHashName,void*){
  fixture.priorityKeys.push_back(uint64_t(bundleHashName));++fixture.priorityCalls;
 };
 D::sharedApi.operationBundleHashNameOffset=16;D::sharedApi.operationBundleProxyOffset=32;
 D::sharedOperationUpdateCalls=1000; // Keep this routing fixture focused on key identity, not proxy-state accessors.
 Bytes operation(72);
 auto cleanup=[&]{D::sharedApi=oldShared;D::originalSharedOperationUpdate=oldOperation;D::originalSharedPriorityAssetBundle=oldPriority;
  D::originalSharedProxyLookup=oldLookup;S::originalDirect=oldDirect;S::originalAll=oldAll;D::originalRetainBundleRef=oldRetain;
  D::originalSharedUnloadDependencies=oldUnload;D::originalSharedDependencyReady=oldReady;
  D::ForgetNativeDependencySelection(nativeParent);
  D::ForgetNativeDependencySelection(nativeGrandparent);
  D::sharedOperationUpdateCalls=oldOperationCalls;D::sharedPriorityObservations=oldPriorityObservations;
  S::api=oldStartup;D::originalTree=oldTree;D::originalTreeSync=oldTreeSync;
  il2cpp_runtime_invoke=oldInvoke;il2cpp_field_get_value=oldField;il2cpp_field_set_value=oldSet;
  il2cpp_object_new=oldNew;propertyElementWidth=oldWidth;dependencyLists.erase(scratchList);
  D::sharedInputsEnabled=oldEnabled;D::manifests=oldManifests;D::sharedScopes=oldScopes;
  D::sharedTreeRawArmed=oldRaw;D::sharedLoadTreeMatches=oldMatches;};
 try{
  for(const auto& route:routes){auto proxy=route.first;const auto alias=route.second.first,source=route.second.second;
   D::Tree(manager,nullptr,proxy,0,0,true,0,nullptr);
   Require(fixture.treeCalls&&fixture.proxyKeys.at(proxy)==alias,"native metadata key was not restored to the proxy generation alias");
   G::Input outside;Require(!D::SharedInput(fixture.manifest,source,outside),"native-source alias mapping escaped the load-tree call scope");
   D::TreeSync(manager,nullptr,proxy,0,nullptr);
   Require(fixture.treeSyncCalls&&fixture.proxyKeys.at(proxy)==alias,"sync native metadata key was not restored to the proxy generation alias");
   Require(!D::SharedInput(fixture.manifest,source,outside),"sync native-source alias mapping escaped the load-tree call scope");
   uint64_t sourceKey=route.second.second;memcpy(operation.data()+16,&sourceKey,sizeof(sourceKey));
   memcpy(operation.data()+32,&proxy,sizeof(proxy));operation[8]=0;
   D::SharedOperationUpdate(manager,operation.data(),nullptr);
   uint64_t restored=0;memcpy(&restored,operation.data()+16,sizeof(restored));
   Require(fixture.operationCalls&&restored==sourceKey&&fixture.proxyKeys.at(proxy)==alias,
     "operation source key or proxy alias was not restored after scheduler lookup");
   Require(operation[8]==0x5A,"scheduler operation status changes were lost while restoring the routed key");
   Require(!D::SharedInput(fixture.manifest,source,outside),"queued native-source alias mapping escaped the operation update scope");
   D::SharedForcePriorityAssetBundle(manager,(void*)0x7A40,int64_t(source),nullptr);
   Require(fixture.priorityCalls&&fixture.priorityKeys.back()==alias,
     "priority scheduler received a source BundleHashName instead of its generation alias");
  }
 uint64_t native=fixture.nativeBundleKey;void* nativeProxy=fixture.nativeProxy;
 memcpy(operation.data()+16,&native,sizeof(native));memcpy(operation.data()+32,&nativeProxy,sizeof(nativeProxy));operation[8]=0;
 D::SharedOperationUpdate(manager,operation.data(),nullptr);
 uint64_t restoredNative=0;memcpy(&restoredNative,operation.data()+16,sizeof(restoredNative));
 Require(restoredNative==native&&operation[8]==0x5A,
   "unmatched native operation key or scheduler status was changed");
 D::SharedForcePriorityAssetBundle(manager,(void*)0x7A40,int64_t(native),nullptr);
 Require(fixture.priorityCalls==routes.size()+1&&fixture.priorityKeys.back()==native,
   "unmatched native priority request did not preserve its BundleHashName");
  Require(fixture.treeCalls==routes.size()&&fixture.treeSyncCalls==routes.size()&&fixture.operationCalls==routes.size(),
    "not every current-manifest Bundle route reached sync, async and queued scheduler lookup");
  // The current async game path reads its native manifest directly. Capture
  // submissions at that boundary instead of simulating a dependency query.
  auto root=routes.front().first;
  auto material=(void*)0x7A23,texture=(void*)0x7A24;
  static constexpr uint64_t materialKey=0xA103,textureKey=0xA104;
  fixture.proxyKeys.emplace(material,materialKey);fixture.proxyKeys.emplace(texture,textureKey);
  fixture.proxiesByQueuedKey.emplace(materialKey,material);fixture.proxiesByQueuedKey.emplace(textureKey,texture);
  auto materialInput=inputs.front();materialInput.key=materialKey;materialInput.name="eff/route/material.ab";
  materialInput.cab="CAB-route-material";materialInput.versionedRoot=false;materialInput.dependencies={textureKey};
  materialInput.metadataLeaf=native;
  auto textureInput=materialInput;textureInput.key=textureKey;textureInput.name="eff/route/texture.ab";
  textureInput.cab="CAB-route-texture";textureInput.dependencies.clear();
  fixture.proxyKeys.emplace(nativeParent,nativeParentKey);fixture.proxiesByQueuedKey.emplace(nativeParentKey,nativeParent);
  fixture.proxyKeys.emplace(nativeGrandparent,nativeGrandparentKey);
  shared->graph.Commit({materialInput,textureInput},{{aliasA,{materialKey}}},
    {{aliasA,{nativeParentKey,sourceB}},{nativeParentKey,{sourceB}},{aliasB,{}}});
  D::sharedApi.proxyLoadingOperationField=operationField;D::sharedApi.proxyRetainBundleRef=retain;
  D::sharedApi.proxyIsSuccessToLoad=D::sharedApi.proxyIsLoading=D::sharedApi.proxyIsFailedToLoad=terminalStatus;
  S::api.poolAllocate=nullptr;S::api.listCtor=(void*)140;S::api.listClass=(void*)700;
  S::api.listItems=(void*)18;S::api.listSize=(void*)19;propertyElementWidth=8;
  S::api.listAdd=(void*)141;S::api.proxyIsUnloaded=unloadedStatus;
  D::sharedApi.managerTryGetBundleProxy=lookup;D::sharedApi.proxyReleaseBundleRef=release;
  il2cpp_object_new=[](void*){return scratchList;};
  S::originalDirect=[](void*,uint64_t key,void* list,void*){
    Require(key==sourceA||key==nativeParentKey||key==nativeGrandparentKey,"native dependencies were queried for a synthetic Material or Texture");
    dependencyLists[list]={key==nativeParentKey?sourceB:nativeParentKey};return true;};
  S::originalAll=[](void*,uint64_t key,void* list,void*){
    Require(key==nativeParentKey||key==nativeGrandparentKey,"native closure queried an unexpected bundle");
    dependencyLists[list]=key==nativeParentKey?std::vector<uint64_t>{sourceB}:std::vector<uint64_t>{nativeParentKey,sourceB};return true;
  };
  D::originalSharedProxyLookup=+[](void*,uint64_t key,bool,void*){return fixture.proxiesByQueuedKey.at(key);};
  D::originalTree=+[](void* self,void* pack,void* proxy,int32_t group,int32_t depth,bool asynchronous,int32_t priority,void*){
    Require(pack==(void*)0x7A50&&group==8&&asynchronous&&priority==9,"authored dependency left the game's async group");
    const auto nativeKey=fixture.proxyKeys.at(proxy);
    if(depth==0)Require(nativeKey==sourceA,"game PFB lost its native metadata entry");
    if(proxy==(void*)0x7A23||proxy==(void*)0x7A24){
      Require(nativeKey==fixture.nativeBundleKey,"standalone Bundle entered the native dependency table under its synthetic key");
      uint64_t logicalKey=0;G::Input input;
      Require(D::SharedProxyInput(proxy,logicalKey,input)&&logicalKey==(depth==1?materialKey:textureKey),
        "standalone Material or Texture lost its synthetic input during native metadata lookup");
      Require(!D::SharedTreeInput(manager,fixture.nativeProxy,logicalKey,input),
        "reentrant tree lookup mistook the original game leaf for a synthetic proxy");
    }
    // A native intermediary is not an EFF input but can retain an alias
    // prepared by another group while the matched root is being submitted.
    if(!fixture.queued.count(proxy)&&(depth==0||proxy==nativeParent)){
      auto key=depth==0?nativeParentKey:sourceB;
      auto child=D::SharedGetOrCreate(self,key,false,nullptr);
      D::Tree(self,pack,child,group,depth+1,asynchronous,priority,nullptr);
      D::SharedRetainBundleRef(child,proxy,nullptr);
    }
    fixture.scheduled.push_back(proxy);fixture.queued.insert(proxy);
  };
  D::Tree(manager,(void*)0x7A50,root,8,0,true,9,nullptr);
  auto aliasedChild=routes.back().first;
  Require(fixture.scheduled==std::vector<void*>({texture,material,aliasedChild,nativeParent,root})&&
    fixture.retained==std::vector<std::pair<void*,void*>>({{texture,material},{material,root},{aliasedChild,nativeParent},{nativeParent,root}}),
    "matched PFB did not queue and retain its authored Material and Texture ahead of the root operation");
  auto dependencyBinding=D::SharedDependencyRetainScope::Read(shared,aliasA);
  Require(dependencyBinding&&dependencyBinding->direct==std::vector<uint64_t>({materialKey,nativeParentKey})&&
    dependencyBinding->all==std::vector<uint64_t>({nativeParentKey,aliasB,materialKey,textureKey}),
    "native tree did not publish the retained transitive alias and authored keys");
  {
    const std::shared_ptr<D::SharedScope> noOwner;
    D::SharedDependencyRetainScope scope(nativeGrandparent,noOwner,nativeGrandparentKey,fixture.manifest);
    D::SharedRetainBundleRef(nativeParent,nativeGrandparent,nullptr);
    scope.Publish();
  }
  auto nativeReuse=D::NativeDependencySelection(nativeGrandparent,nativeGrandparentKey);
  Require(nativeReuse&&nativeReuse->direct==std::vector<uint64_t>{nativeParentKey}&&
    nativeReuse->all==std::vector<uint64_t>({nativeParentKey,aliasB}),
    "top-level native request forgot a reused intermediary's retained alias");
  // Exercise the game's readiness and unload entry points for the native
  // parent, plus a new F10 root that reuses it without traversing its children.
  static constexpr uint64_t nextRootKey=0xA106,nextChildKey=0xA107;
  static void* const nextRoot=(void*)0x7A26;
  auto nextState=std::make_shared<D::Manifest>();nextState->serial=state->serial+1;nextState->object=state->object;
  auto next=std::make_shared<D::SharedScope>(nextState);
  auto nextRootInput=inputs.front();nextRootInput.key=nextRootKey;nextRootInput.name="eff/route/next-root.ab";
  auto nextChildInput=inputs.back();nextChildInput.key=nextChildKey;nextChildInput.name="eff/route/next-child.ab";
  next->graph.Commit({nextRootInput,nextChildInput},{},{{nextRootKey,{nativeParentKey,sourceB}},{nextChildKey,{}}});
  next->bundleNamespace.BindRoot(sourceB,nextChildKey);
  D::sharedScopes.emplace(nextState->serial,next);D::manifests[fixture.manifest]=nextState;
  {
    D::SharedDependencyRetainScope scope(nextRoot,next,nextRootKey);
    D::SharedRetainBundleRef(nativeParent,nextRoot,nullptr);
    scope.Publish();
  }
  auto reused=D::SharedDependencyRetainScope::Read(next,nextRootKey);
  Require(reused&&reused->all==std::vector<uint64_t>({nativeParentKey,aliasB}),
    "new F10 root checked the current alias instead of the reused native intermediary's retained alias");
  D::ForgetNativeDependencySelection(nextRoot);
  {
    std::lock_guard<std::mutex> lock(next->lifetimeMutex);
    next->dependencySelections.erase(nextRootKey);
  }
  auto currentCarrier=(void*)0x7A27;fixture.proxyKeys.emplace(currentCarrier,nextChildKey);
  {
    D::SharedDependencyRetainScope scope(nextRoot,next,nextRootKey);
    D::SharedRetainBundleRef(currentCarrier,nextRoot,nullptr);
    D::SharedRetainBundleRef(nativeParent,nextRoot,nullptr);
    scope.Publish();
  }
  auto current=D::SharedDependencyRetainScope::Read(next,nextRootKey);
  Require(current&&current->direct==std::vector<uint64_t>({nextChildKey,nativeParentKey})&&
    current->all==std::vector<uint64_t>({nativeParentKey,nextChildKey,aliasB}),
    "explicit current Mesh carrier lost its direct retain when a native intermediary reused the old one");
  D::originalSharedDependencyReady=+[](void* proxy,void*)->bool{
    dependencyLists[scratchList].clear();bool result=false;
    Require(D::SharedDependencies(fixture.manifest,fixture.proxyKeys.at(proxy),scratchList,false,result)&&result,
      "native readiness did not receive the bound dependency closure");
    fixture.readyKeys=dependencyLists.at(scratchList);return true;
  };
  Require(D::SharedDependenciesReady(nativeParent,nullptr)&&fixture.readyKeys==std::vector<uint64_t>{aliasB},
    "native intermediary readiness queried a different proxy from the native retain");
  auto originalCarrier=(void*)0x7A28;fixture.proxyKeys.emplace(originalCarrier,sourceB);
  fixture.proxiesByQueuedKey.emplace(sourceB,originalCarrier);fixture.dependencyRefs[originalCarrier]=2;
  D::originalSharedUnloadDependencies=+[](void*,void* proxy,void*){
    ++fixture.nativeUnloads;
    if(proxy==nativeParent&&fixture.unloadedStatus){
      // This is the game's inlined manifest lookup. It does not use a query hook.
      auto original=fixture.proxiesByQueuedKey.at(sourceB);
      --fixture.dependencyRefs.at(original);fixture.unloaded.push_back(sourceB);
    }
  };
  D::SharedUnloadDependencies(manager,nativeParent,nullptr);
  Require(fixture.unloaded.empty()&&fixture.dependencyRefs.at(aliasedChild)==1,
    "an intermediary released a dependency before the game marked the proxy unloaded");
  fixture.unloadedStatus=true;
  D::SharedUnloadDependencies(manager,nativeParent,nullptr);
  D::SharedUnloadDependencies(manager,nativeParent,nullptr);
  Require(fixture.unloaded==std::vector<uint64_t>{aliasB}&&fixture.dependencyRefs.at(aliasedChild)==0&&
    fixture.dependencyRefs.at(originalCarrier)==2&&fixture.dependencyRefs.at(currentCarrier)==1&&!fixture.nativeUnloads,
    "native unload failed to release only the retained F10 alias exactly once");
  D::SharedUnloadDependencies(manager,originalCarrier,nullptr);
  Require(fixture.nativeUnloads==1,"an unrelated original proxy bypassed the native unload path");
  D::manifests[fixture.manifest]=state;
  auto lateInput=textureInput;lateInput.key=lateKey;lateInput.name="eff/route/late.ab";lateInput.cab="CAB-route-late";
  shared->graph.Commit({lateInput},{{aliasA,{lateKey}}},{});
  const auto scheduledBefore=fixture.scheduled.size(),retainedBefore=fixture.retained.size();
  D::Tree(manager,(void*)0x7A50,root,8,0,true,9,nullptr);
  Require(fixture.scheduled.size()==scheduledBefore+1&&fixture.retained.size()==retainedBefore&&
    D::SharedDependencyRetainScope::Read(shared,aliasA)==dependencyBinding,
    "already queued PFB changed its dependency binding or duplicated its retains after publication");
  for(auto [proxy,alias]:{std::make_pair(material,materialKey),std::make_pair(texture,textureKey)}){
    fixture.expectedAliases.emplace(proxy,alias);
    memcpy(operation.data()+16,&native,sizeof(native));memcpy(operation.data()+32,&proxy,sizeof(proxy));
    D::SharedOperationUpdate(manager,operation.data(),nullptr);
    uint64_t restored=0;memcpy(&restored,operation.data()+16,sizeof(restored));
    Require(restored==native&&fixture.proxyKeys.at(proxy)==alias,
      "standalone Bundle metadata leaf escaped into the live proxy identity");
  }
  Require(fixture.operationCalls==routes.size()+2,"standalone Bundles sharing a leaf collided in the operation scheduler");
 }catch(...){cleanup();throw;}cleanup();
 std::cout<<"PASS native tree routes and priority keys; matched PFB queues and retains authored Material/Texture before its async operation\n";
}
void OwnerlessCachedPrefabGenerationRegression(){
 using namespace DemandGenerationReload;Reset();reloads.clear();pendingUIRequests.clear();DemandGenerationReload::active=false;
 currentRoot=nullptr;RuntimeControls::specs.at("marker").package="changed";
  FullResourceReload::Path(modelPath);const auto hash=pathHashValue;
  FullResourceReload::RememberPrefabProxy(hash,instance,source);
 DemandLoadingProbe::InstalledGeneration next;next.delta.changed=true;next.delta.packages.insert("changed");next.delta.modifiedPackages.insert("changed");
 AddAffectedOwners(next);
  Require(reloads.size()==1&&reloads.front().owners.empty()&&reloads.front().hash==hash,
   "changed cached prefab was dropped because no active Owner was captured");
 ReleasePath(reloads.front());
 Start(reloads.front());
 Require(reloads.front().cacheInvalidated&&prefabProxyUnloadCalls==1&&discardCalls==1&&
         !FullResourceReload::prefabProxiesByPath.count(hash),
   "ownerless F10 did not retire the cached prefab and model pool before the next load");
 reloads.clear();DemandGenerationReload::active=false;Reset();
}
void VanillaGenerationSelectionRegression(){
 using namespace DemandGenerationReload;namespace D=DemandLoadingProbe;Reset();reloads.clear();
 auto oldApi=D::api;auto invoke=il2cpp_runtime_invoke;auto oldDependencies=StartupDependencies::api;auto oldNew=il2cpp_object_new;
 auto oldAll=StartupDependencies::originalAll;auto oldWidth=propertyElementWidth;propertyElementWidth=8;
 StartupDependencies::api.listCtor=(void*)140;StartupDependencies::api.listClass=(void*)700;
 StartupDependencies::api.listAdd=(void*)141;StartupDependencies::api.listItems=(void*)18;StartupDependencies::api.listSize=(void*)19;
 StartupDependencies::api.poolAllocate=nullptr;
 StartupDependencies::originalAll=[](void*,uint64_t key,void* list,void*)->bool{dependencyLists[list]=nativeDependencyLists[key];return true;};
 il2cpp_object_new=[](void*)->void*{auto bytes=std::make_unique<Bytes>(8);auto p=bytes->data();storage.push_back(std::move(bytes));dependencyLists[p]={};return p;};
 auto state=std::make_shared<D::Manifest>();state->object=Ref::Make(dependencyManifest,false);
 D::manifests.emplace(dependencyManifest,state);
 D::api.lookup=(void*)184;D::api.subLookup=(void*)185;D::api.packSize=16;D::api.bundleOffset=0;
 il2cpp_runtime_invoke=[](void* method,void* self,void** args,void** exception)->void*{
   if(method==(void*)184||method==(void*)185){uint64_t key=0;
     if(method==(void*)184){const auto hash=*(uint64_t*)args[0];
       if(hash==std::hash<std::string>{}("assets/model.prefab"))key=0x6001;
       if(hash==std::hash<std::string>{}("assets/unmodified-character.prefab"))key=0x6002;
     }else if(String(args[0])=="assets/weapon.fbx")key=0x6003;
     if(key)memcpy(args[1],&key,8);return key?&yes:&no;
   }return Invoke(method,self,args,exception);
 };
 auto cleanup=[&]{D::api=oldApi;il2cpp_runtime_invoke=invoke;D::manifests.erase(dependencyManifest);
   StartupDependencies::api=oldDependencies;StartupDependencies::originalAll=oldAll;il2cpp_object_new=oldNew;propertyElementWidth=oldWidth;
   nativeDependencyLists.clear();reloads.clear();Reset();};
 try{
   RuntimeControls::specs.clear();nativeDependencyLists[0x6001]={0x6003};nativeDependencyLists[0x6002]={0x6004};
   D::InstalledGeneration next;next.delta.changed=true;next.delta.packages.insert("added");
   next.delta.addedPackages.insert("added");next.delta.targets.insert({"assets/weapon.fbx","marker"});
   EiemMeshTargetDirectory::Target target;target.mod="added";target.source={"assets/weapon.fbx","marker"};next.targets.push_back(target);
   FullResourceReload::LivePart live;live.part=Ref::Make(mainPart,true);live.root=Ref::Make(oldRoot,true);live.path=modelPath;live.model=Ref::Make(model,true);
   FullResourceReload::liveParts.emplace(mainPart,live);
   auto other=live;other.part=Ref::Make(unrelatedPart,true);other.root=Ref::Make(unrelatedRoot,true);other.path="assets/unmodified-character.prefab";other.model=Ref::Make(unrelatedModel,true);
   FullResourceReload::liveParts.emplace(unrelatedPart,other);
   FullResourceReload::UIAsync(uiLoader,StringValue(modelPath),factoryParent,uiCallback,nullptr);
   FullResourceReload::UIComplete(uiClosure,uiProxy,nullptr);
   const auto loads=memoryCalls,scans=sceneQueries;AddAffectedOwners(next);
   Require(reloads.size()==1&&reloads.front().owners.size()==2&&reloads.front().owners.front().owner.component.Get()==model&&
       reloads.front().owners.back().owner.uiModel,
     "0-to-1 missed the vanilla owner or selected an unrelated same-name Mesh outside its logical dependencies");
   reloads.clear();next.targets.clear();next.delta.addedPackages.clear();next.delta.removedPackages.insert("added");AddAffectedOwners(next);
   Require(reloads.size()==1,"removed target identity did not select a vanilla owner for the next add/remove cycle");
   reloads.clear();next.delta.targets.clear();next.delta.controlOnlyPackages.insert("added");next.targets.push_back(target);AddAffectedOwners(next);
   Require(reloads.empty(),"control-only edit rebuilt a vanilla owner");
   FullResourceReload::liveParts.clear();FullResourceReload::liveUIModels.clear();FullResourceReload::rawPrefabsByPath.clear();FullResourceReload::observedPrefabs.clear();
   next.delta.controlOnlyPackages.clear();FullResourceReload::Path(modelPath);const auto cachedHash=pathHashValue;
   FullResourceReload::RememberPrefabProxy(cachedHash,instance,source);AddAffectedOwners(next);
   Require(reloads.size()==1&&reloads.front().owners.empty()&&reloads.front().hash==cachedHash,
     "vanilla cached Prefab without an active owner was missed when only its native path hash was recorded");
   Require(memoryCalls==loads&&sceneQueries==scans,"owner selection loaded payloads or scanned the scene");
 }catch(...){cleanup();throw;}cleanup();
 std::cout<<"PASS issue6 vanilla world/UI owners, same-name logical isolation, removal, controls-only and ownerless cached Prefab; no payload loads or scene scan\n";
}
void NativeSourceHandoffRegression(){
 namespace D=DemandLoadingProbe;namespace S=StartupDependencies;using RuntimeShapes::Ref;Reset();
 auto oldS=S::api;auto oldD=D::sharedApi;auto oldInvoke=il2cpp_runtime_invoke;auto oldField=il2cpp_field_get_value;auto oldSet=il2cpp_field_set_value;auto oldNew=il2cpp_object_new;
 auto oldReverse=D::originalSharedReverse;auto oldWidth=propertyElementWidth;propertyElementWidth=8;
 auto oldLookup=D::api;auto oldAll=S::originalAll;auto oldEnabled=D::sharedInputsEnabled.load();
 auto oldGeneration=std::atomic_load(&D::installedGeneration);auto oldManifests=D::manifests;
 auto oldSnapshots=S::snapshots;auto oldKeys=S::snapshotKeys;S::snapshots.clear();S::snapshotKeys.clear();
 struct Proxy {int refs=0;bool loading=false,unloading=false,locked=false,unloaded=false;unsigned char destroy=1;unsigned calls=0;};
 static std::map<void*,Proxy> proxies;proxies={{(void*)0x7B10,{}},{(void*)0x7B11,{}}};
 S::api={};S::api.proxyAssetBundle=(void*)0x7B00;S::api.proxyGetRefCount=(void*)0x7B01;S::api.proxyIsLoading=(void*)0x7B02;S::api.proxyIsUnloading=(void*)0x7B03;
 S::api.proxyIsUnloaded=(void*)0x7B04;S::api.proxyIsUnloadLocked=(void*)0x7B05;S::api.proxyUnloadSync=(void*)0x7B06;S::api.proxyUnloadAllLoadedObjects=(void*)0x7B07;
 S::api.proxyManagerField=(void*)0x7B08;S::api.managerManifest=(void*)144;S::api.listCtor=(void*)140;S::api.listClass=(void*)700;S::api.listItems=(void*)18;S::api.listSize=(void*)19;
 D::sharedApi.managerTryGetBundleProxy=(void*)0x7B09;
 S::snapshots.emplace((void*)0x7B10,S::Snapshot{Ref::Make((void*)0x7B10,true),Ref::Make(dependencyManifest,true),0x7B20,{}});
 S::snapshots.emplace((void*)0x7B11,S::Snapshot{Ref::Make((void*)0x7B11,true),Ref::Make(dependencyManifest,true),0x7B21,{}});
 il2cpp_object_new=[](void*)->void*{auto bytes=std::make_unique<Bytes>(8);auto p=bytes->data();storage.push_back(std::move(bytes));dependencyLists[p]={};return p;};
 D::originalSharedReverse=[](void*,uint64_t key,void* list,void*)->bool{dependencyLists[list]=key==0x7B20?std::vector<uint64_t>{0x7B21}:std::vector<uint64_t>{};return true;};
 il2cpp_field_get_value=[](void* self,void* field,void* out){if(field==(void*)0x7B07){*(unsigned char*)out=proxies.at(self).destroy;return;}if(field==(void*)0x7B08){*(void**)out=manager;return;}FieldValue(self,field,out);};
 il2cpp_field_set_value=[](void* self,void* field,void* value){Require(field==(void*)0x7B07,"handoff wrote an unrelated private field");proxies.at(self).destroy=*(unsigned char*)value;};
 il2cpp_runtime_invoke=[](void* method,void* self,void** args,void** exception)->void*{
   if(method==(void*)0x7B09)return *(uint64_t*)args[0]==0x7B20?(void*)0x7B10:*(uint64_t*)args[0]==0x7B21?(void*)0x7B11:nullptr;
   if(method==(void*)0x7B0A){const uint64_t key=0x7B20;memcpy(args[1],&key,8);return &yes;}
   auto m=uintptr_t(method);if(m>=0x7B00&&m<=0x7B06){auto& p=proxies.at(self);
     if(m==0x7B00)return p.unloaded?nullptr:self; if(m==0x7B01)return &p.refs;
     if(m==0x7B02)return p.loading?&yes:&no;if(m==0x7B03)return p.unloading?&yes:&no;if(m==0x7B04)return p.unloaded?&yes:&no;if(m==0x7B05)return p.locked?&yes:&no;
     Require(!p.refs&&!p.loading&&!p.unloading&&!p.locked&&!p.destroy,"handoff forced an unsafe/destroying native proxy unload");
     ++p.calls;p.unloaded=true;if(self==(void*)0x7B11&&proxies.at((void*)0x7B10).refs>0)--proxies.at((void*)0x7B10).refs;return nullptr;
   }return Invoke(method,self,args,exception);};
 auto cleanup=[&]{S::api=oldS;D::sharedApi=oldD;il2cpp_runtime_invoke=oldInvoke;il2cpp_field_get_value=oldField;il2cpp_field_set_value=oldSet;il2cpp_object_new=oldNew;D::originalSharedReverse=oldReverse;propertyElementWidth=oldWidth;S::snapshots=oldSnapshots;S::snapshotKeys=oldKeys;
   D::api=oldLookup;S::originalAll=oldAll;D::sharedInputsEnabled=oldEnabled;D::manifests=oldManifests;std::atomic_store(&D::installedGeneration,oldGeneration);Reset();};
 try{
   EiemDemandSharedGraph::Input input;input.key=0x7B30;input.categorySource=0x7B20;input.cab="CAB-handoff";input.name="eff/next/root.ab";input.versionedRoot=true;
   Require(D::RetirePreviousSharedInput(input)>=1&&proxies.at((void*)0x7B10).unloaded&&proxies.at((void*)0x7B10).destroy==1,
     "synthetic first load did not retire the idle original game BundleProxy and restore its unload policy");
   proxies.at((void*)0x7B10)={};proxies.at((void*)0x7B10).refs=1;proxies.at((void*)0x7B11)={};
   D::RetirePreviousSharedInput(input);
   Require(proxies.at((void*)0x7B10).unloaded&&proxies.at((void*)0x7B11).unloaded,"idle reverse dependency was not released before the source Bundle");
   for(unsigned guard=0;guard<4;++guard){proxies.at((void*)0x7B10)={};proxies.at((void*)0x7B11).unloaded=true;auto& p=proxies.at((void*)0x7B10);
     if(guard==0)p.refs=2;if(guard==1)p.loading=true;if(guard==2)p.unloading=true;if(guard==3)p.locked=true;
     bool retained=false;try{D::RetirePreviousSharedInput(input);}catch(const std::exception&){retained=true;}
     Require(retained&&!p.calls&&!p.unloaded&&p.destroy==1,"active, loading, unloading or locked source was unloaded or accepted for same-CAB submission");
   }
   auto catalog=std::make_shared<D::InstalledGeneration>();auto state=std::make_shared<D::Manifest>();
   state->serial=0x7B40;state->catalog=catalog;state->object=Ref::Make(dependencyManifest,false);state->bundles.insert(0x7B20);
   std::atomic_store(&D::installedGeneration,std::shared_ptr<const D::InstalledGeneration>(catalog));D::manifests[dependencyManifest]=state;
   D::api.lookup=(void*)0x7B0A;D::api.packSize=16;D::api.bundleOffset=0;D::sharedInputsEnabled=true;
   S::originalAll=[](void*,uint64_t,void* list,void*)->bool{dependencyLists[list]={};return true;};
   auto& p=proxies.at((void*)0x7B10);p={};p.refs=2;
   auto shared=std::make_shared<D::SharedScope>(state);shared->vfsRoutes[0x7B50]=input.key;
   auto bytes=std::make_shared<const Bytes>(Bytes{1});input.view=std::make_shared<const EiemInputSpanView::View>(
     std::vector<EiemInputSpanView::Span>{{EiemInputSpanView::literalSource,0,1,bytes}},std::vector<size_t>{},EiemInputSpanView::ReadRange{});
   {D::SharedLoadRouteScope route(dependencyManifest,shared,input);void* result=(void*)1;
     Require(D::SharedVfsLoad(0x7B50,0,false,result)&&!result&&!p.calls,
       "a matched VFS retirement failure silently fell back to original input bytes");}
   DemandGenerationReload::PathReload batch;batch.path=modelPath;batch.hash=1;
   batch.poolDiscarded=batch.prefabInvalidated=batch.rawCaptured=true;
   input.generationIsolated=true;
   Require(D::RetirePreviousSharedInput(input)==0&&!p.calls&&p.refs==2&&!p.unloaded,
     "isolated generation unloaded or waited for a legitimate native world/UI holder");
   bool waiting=false;try{DemandGenerationReload::ReleasePath(batch);}catch(const S::BundleRetainedError&){waiting=true;}
   Require(!waiting&&batch.cacheInvalidated&&!p.calls&&p.refs==2&&!p.unloaded,
     "F10 left released characters blank while waiting for unrelated native Bundle leases");
 }catch(...){cleanup();throw;}cleanup();
 std::cout<<"PASS isolated F10 proceeds with pinned native world/UI Bundle leases; legacy unsafe unload guards remain closed\n";
}
void DirectPrefabGenerationRegression(){
 using namespace DemandGenerationReload;Reset();reloads.clear();pendingUIRequests.clear();
 directPartFixture=true;partUsesPool=false;
 FullResourceReload::LivePart live;live.part=Ref::Make(mainPart,true);live.root=Ref::Make(oldRoot,true);live.path=modelPath;
 auto owner=MakePartOwner(mainPart,live);
 auto& batch=AddPath(modelPath,OwnerPathHash(owner));batch.owners.push_back({std::move(owner),OwnerPhase::Queued});
 ReleasePath(batch);Start(batch);
 Require(batch.cacheInvalidated&&batch.owners.front().phase==OwnerPhase::Done&&rawReloads==1&&
         currentRoot==newRoot&&!prefabProxyUnloadCalls,
   "a direct Prefab owner without PrefabInstantiateProxy did not refresh through the game lifecycle");
 reloads.clear();Reset();
}
void SharedWorldUIWeaponGenerationRegression(){
 using namespace DemandGenerationReload;Reset();reloads.clear();pendingUIRequests.clear();
 directPartFixture=true;parentWeaponFixture=true;partUsesPool=false;rawProxyRefs=2;uiWeaponHeld=true;uiRoot=unrelatedRoot;
 FullResourceReload::uiWeaponDependenciesApi.collections={{(void*)188,(void*)187,(void*)188,(void*)189,(void*)21,false}};
 auto dependencies=FullResourceReload::UIWeaponDependencies(uiRoot);
 Require(dependencies.size()==1&&dependencies.front().path==modelPath&&dependencies.front().rawAsset.Get()==assetProxyObject,
   "native UI weapon bundle handle/path capture failed");
 FullResourceReload::LivePart world;world.part=Ref::Make(mainPart,true);world.root=Ref::Make(oldRoot,true);world.path=modelPath;
 FullResourceReload::liveParts[mainPart]=world;
 FullResourceReload::LiveUIModel page;page.loader=Ref::Make(uiLoader,true);page.root=Ref::Make(uiRoot,true);page.path="assets/ui-character.prefab";
 FullResourceReload::liveUIModels[uiRoot]=page;uiOwned.insert(uiRoot);
 // The UI weapon handle exists before its mesh is attached to the hierarchy.
 controlRenderers[uiRoot]={};RuntimeControls::specs.at("marker").package="changed";
 DemandLoadingProbe::InstalledGeneration next;next.delta.changed=true;next.delta.packages.insert("changed");
 AddAffectedOwners(next);
 Require(reloads.size()==2,"F10 omitted a hidden UI page holding the world's modified weapon Prefab");
 auto worldBatch=std::find_if(reloads.begin(),reloads.end(),[](const auto& row){return row.path==modelPath;});
 auto uiBatch=std::find_if(reloads.begin(),reloads.end(),[](const auto& row){return row.path=="assets/ui-character.prefab";});
 Require(worldBatch!=reloads.end()&&uiBatch!=reloads.end(),"shared weapon paths were not retained separately");
 bool retained=false;try{ReleasePath(*worldBatch);}catch(const std::exception&){retained=true;}
 Require(retained&&rawProxyRefs==1&&!loadCalls,"world owner bypassed the UI weapon handle");
 FullResourceReload::RememberPrefabProxy(uiBatch->hash,instance);
 ReleasePath(*uiBatch);Start(*uiBatch);
 Require(rawProxyRefs==0&&rawProxyUnloaded&&!uiBatch->owners.front().owner.uiRequest,
   "UI page reloaded before the shared weapon path finished its cache handoff");
 ReleasePath(*worldBatch);Start(*worldBatch);Start(*uiBatch);
 Require(worldBatch->cacheInvalidated&&rawReloads==1&&currentRoot==newRoot&&uiBatch->owners.front().owner.uiRequest,
   "F10 still requires character switching after both world/UI weapon holders released");
 reloads.clear();Reset();
 std::cout<<"PASS shared world/UI raw weapon: hidden native dependency, both owners released, cache handoff before either reload\n";
}
void DirectPrefabLeaseAndRetryRegression(){
 using namespace DemandGenerationReload;
 for(bool externalLease:{false,true}){
  Reset();reloads.clear();pendingUIRequests.clear();directPartFixture=true;partUsesPool=false;
  rawUnloadDelayed=true;rawProxyRefs=externalLease?2:1;
  FullResourceReload::LivePart live;live.part=Ref::Make(mainPart,true);live.root=Ref::Make(oldRoot,true);live.path=modelPath;
  auto owner=MakePartOwner(mainPart,live);auto& batch=AddPath(modelPath,OwnerPathHash(owner));
  batch.owners.push_back({std::move(owner),OwnerPhase::Queued});
  bool retained=false;try{ReleasePath(batch);}catch(const std::exception& error){
   retained=std::string(error.what()).find("game raw prefab cache has not unloaded")!=std::string::npos;
  }
  Start(batch);
  Require(retained&&!batch.cacheInvalidated&&!loadCalls&&rawProxyRefs==(externalLease?1:0),
    "direct F10 bypassed a shared handle or the game's deferred asset unload");
  // Run the real timeout/settlement path, then rescan identical declarations.
  batch.started=GetTickCount64()-30001;DemandGenerationReload::active=true;Frame();
  Require(batch.failed&&!DemandGenerationReload::active&&batch.owners.front().phase==OwnerPhase::Released,
    "cache timeout lost the released owner needed for the next F10");
  DemandLoadingProbe::InstalledGeneration unchanged;
  AddAffectedOwners(unchanged);
  Require(reloads.size()==1&&!reloads.front().failed&&reloads.front().owners.front().phase==OwnerPhase::Released,
    "unchanged F10 forgot the owner after a published generation's cache failure");
  rawProxyRefs=0;rawProxyUnloaded=true;ReleasePath(reloads.front());Start(reloads.front());
  Require(rawReloads==1&&reloads.front().owners.front().phase==OwnerPhase::Done&&removeCalls==1,
    "retry did not resume after native unload or released the same owner twice");
 }
 reloads.clear();Reset();
}
void PooledPrefabEvidenceRegression(){
 using namespace DemandGenerationReload;Reset();reloads.clear();
 auto owner=MakeAttempt().owners.front();
 auto& batch=AddPath(modelPath,OwnerPathHash(owner));batch.owners.push_back({std::move(owner),OwnerPhase::Queued});
 bool rejected=false;try{ReleasePath(batch);}catch(const std::exception& error){
  rejected=std::string(error.what()).find("affected prefab proxy was not observed")!=std::string::npos;
 }
 Start(batch);Require(rejected&&!batch.cacheInvalidated&&!loadCalls,"pooled F10 silently accepted missing cache provenance");
 reloads.clear();Reset();
}
void DirectPrefabNewHolderRetryRegression(){
 using namespace DemandGenerationReload;Reset();reloads.clear();pendingUIRequests.clear();
 directPartFixture=true;partUsesPool=false;rawUnloadDelayed=true;
 FullResourceReload::LivePart live;live.part=Ref::Make(mainPart,true);live.root=Ref::Make(oldRoot,true);live.path=modelPath;
 auto owner=MakePartOwner(mainPart,live);auto& batch=AddPath(modelPath,OwnerPathHash(owner));
 batch.owners.push_back({std::move(owner),OwnerPhase::Queued});
 try{ReleasePath(batch);}catch(const std::exception&){}
 batch.started=GetTickCount64()-30001;DemandGenerationReload::active=true;Frame();
 Require(batch.failed,"new-holder retry fixture did not first fail at the real cache gate");
 // The game created a different part while the failed transaction was idle.
 // The old part still has no root; only actual live-owner capture can find it.
 partHandleLive=true;rawProxyRefs=1;
 FullResourceReload::LivePart newHolder;newHolder.part=Ref::Make(weaponPart,true);newHolder.root=Ref::Make(oldWeaponRoot,true);
 newHolder.path=modelPath;FullResourceReload::liveParts[weaponPart]=newHolder;
 DemandLoadingProbe::InstalledGeneration unchanged;AddAffectedOwners(unchanged);
 Require(reloads.size()==1&&reloads.front().owners.size()==2&&std::any_of(
   reloads.front().owners.begin(),reloads.front().owners.end(),[](const auto& item){
     return item.owner.component.Get()==weaponPart&&item.phase==OwnerPhase::Queued;
   }),"unchanged retry ignored a new live holder of the previously failed logical path");
 reloads.clear();Reset();
}
void ParentWeaponGenerationRegression(bool weaponOnly=false,bool parentRecorded=true){
 using namespace DemandGenerationReload;Reset();reloads.clear();pendingUIRequests.clear();
 parentWeaponFixture=true;rawUnloadDelayed=true;
 RuntimeControls::specs.at("marker").package="changed";
 FullResourceReload::LivePart parent;parent.part=Ref::Make(mainPart,true);parent.model=Ref::Make(model,true);
 parent.root=Ref::Make(oldRoot,true);parent.path=modelPath;if(parentRecorded)FullResourceReload::liveParts[mainPart]=parent;
 FullResourceReload::LivePart child;child.part=Ref::Make(weaponPart,true);child.root=Ref::Make(oldWeaponRoot,true);
 child.path="assets/weapon.prefab";FullResourceReload::liveParts[weaponPart]=child;
 if(weaponOnly){
  // Only the weapon changed. It can be detached from the skeleton during a
  // basic attack, so hierarchy membership cannot establish its game owner.
  controlRenderers[oldRoot]={};controlRenderers[unrelatedRoot]={};
  transformParents[weaponTransform]=nullptr;
  FullResourceReload::LivePart other;other.part=Ref::Make(unrelatedPart,true);other.model=Ref::Make(unrelatedModel,true);
  other.root=Ref::Make(unrelatedRoot,true);other.path="assets/unmodified-character.prefab";
  FullResourceReload::liveParts[unrelatedPart]=other;
 }else transformParents[weaponTransform]=prefabTransform;
 DemandLoadingProbe::InstalledGeneration next;next.delta.changed=true;next.delta.packages.insert("changed");
 AddAffectedOwners(next);
 Require(reloads.size()==2,"parent and direct weapon were not captured as distinct logical paths");
 auto parentIt=std::find_if(reloads.begin(),reloads.end(),[](const auto& row){return row.path==modelPath;});
 auto childIt=std::find_if(reloads.begin(),reloads.end(),[](const auto& row){return row.path=="assets/weapon.prefab";});
 Require(childIt->owners.front().rebuildParent.Get()==model,"child weapon was not assigned to the parent game lifecycle");
 FullResourceReload::RememberPrefabProxy(parentIt->hash,instance);
 // Exercise the harder order: child is visited before its parent releases it.
 ReleasePath(*childIt);Require(childIt->owners.front().phase==OwnerPhase::Queued,"live child ended prematurely");
 ReleasePath(*parentIt);
 bool retained=false;try{ReleasePath(*childIt);}catch(const std::exception&){retained=true;}
 Start(*parentIt);
 Require(retained&&!loadCalls&&childIt->owners.front().phase==OwnerPhase::Ended&&!FullResourceReload::liveParts.count(weaponPart),
   "parent loaded before its retired weapon's raw cache became fresh");
 childIt->started=GetTickCount64()-30001;DemandGenerationReload::active=true;cursor=size_t(parentIt-reloads.begin());
 Frame();Frame();
 Require(!DemandGenerationReload::active&&parentIt->failed&&parentIt->owners.front().phase==OwnerPhase::Released,
   "failed child cache lost its already-released parent instead of deferring it for retry");
 DemandLoadingProbe::InstalledGeneration unchanged;AddAffectedOwners(unchanged);
 parentIt=std::find_if(reloads.begin(),reloads.end(),[](const auto& row){return row.path==modelPath;});
 childIt=std::find_if(reloads.begin(),reloads.end(),[](const auto& row){return row.path=="assets/weapon.prefab";});
 Require(parentIt!=reloads.end()&&childIt!=reloads.end()&&!parentIt->failed&&!childIt->failed,
   "unchanged F10 did not retain both the parent and its retired weapon");
 rawProxyUnloaded=true;ReleasePath(*childIt);ReleasePath(*parentIt);Start(*childIt);Start(*parentIt);PollOwner(parentIt->owners.front());
 Require(parentIt->owners.front().phase==OwnerPhase::Done&&childIt->owners.front().phase==OwnerPhase::Ended&&
         weaponUnloads==1&&weaponReloads==1&&rawReloads==1&&weaponRoot==newWeaponRoot&&loadCalls==1,
   "parent/child F10 duplicated the retired weapon or failed to recreate it through ReloadWeapon");
 reloads.clear();Reset();
}
void DemandGenerationModIsolationRegression(){
 using namespace DemandGenerationReload;
 auto source=std::make_shared<DemandLoadingProbe::InstalledGeneration>();
 auto packages=std::make_shared<std::vector<Package>>();Package good,bad;good.id="good";bad.id="bad";packages->push_back(good);packages->push_back(bad);source->packages=packages;
 auto standalone=std::make_shared<std::vector<Package>>(*packages);source->standalone=standalone;
 source->snapshot["good"].root="mods/good";source->snapshot["bad"].root="mods/bad";
 EiemMeshTargetDirectory::Target goodTarget,badTarget;goodTarget.mod="good";badTarget.mod="bad";source->targets={goodTarget,badTarget};
 auto filtered=ExcludeMods(source,{"bad"});
 Require(filtered->packages->size()==1&&filtered->packages->front().id=="good"&&
         filtered->standalone->size()==1&&filtered->standalone->front().id=="good"&&
         filtered->snapshot.size()==1&&filtered->snapshot.count("good")&&filtered->targets.size()==1&&filtered->targets.front().mod=="good",
         "one invalid Mod was not isolated from the installed generation");
}
void ControlProgramGenerationRegression(){
 namespace D=DemandLoadingProbe;
 auto savedGame=gameDirectory;auto savedGeneration=D::CurrentInstalledGeneration();
 auto folder=std::filesystem::absolute("bin")/("control-generation-fixture-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
 Require(std::filesystem::create_directory(folder),"control generation fixture exists");
 struct Restore{std::filesystem::path game,folder;std::shared_ptr<const D::InstalledGeneration> generation;~Restore(){gameDirectory=game;std::atomic_store(&D::installedGeneration,generation);std::error_code error;std::filesystem::remove_all(folder,error);}} restore{savedGame,folder,savedGeneration};
 gameDirectory=folder;auto root=folder/"plugin/mods/outer/controls";std::filesystem::create_directories(root);
 auto write=[&](const std::string& source){std::ofstream stream(root/"mod.ini",std::ios::binary|std::ios::trunc);stream<<source;Require(bool(stream),"control fixture write");};
 const std::string source="[Mod]\nformat=3\nid=ControlFixture\ncontrols=ini\n[ParameterMode]\nvariable=$mode\ntype=bool\ndefault=true\npublic=true\n[ActionToggle]\npublic=true\ncode=\n    $mode = !$mode\n[EventToggle]\nkey=F7\naction=ActionToggle\n";
 write(source);std::atomic_store(&D::installedGeneration,std::shared_ptr<const D::InstalledGeneration>{});
 auto first=D::BuildInstalledGeneration();Require(first->authors.size()==1&&first->packages->size()==1&&first->packages->front().program,"installed catalog lost INI program");const auto instance=first->packages->front().id;
 D::PublishInstalledGeneration(first);write(source+"[UIMode]\ntype=checkbox\nvariable=$mode\n");
 auto ui=D::BuildInstalledGeneration();Require(ui->delta.controlOnlyPackages.count(instance)&&ui->packages->front().program->ui.count("UIMode"),"UI-only catalog edit rebuilds resources or lost UI");
 D::PublishInstalledGeneration(ui);
 auto withGui=source;
 withGui.insert(withGui.find("[ParameterMode]"),"gui_script=ui/panel.lua\ngui_key=F8\ngui_enabled=0\n");
 write(withGui);
 auto disabledGui=D::BuildInstalledGeneration();
 Require(disabledGui->packages->front().customGui.script.empty()&&
         disabledGui->packages->front().program->actions.count("ActionToggle")&&
         disabledGui->delta.controlOnlyPackages.count(instance)&&disabledGui->delta.targets.empty(),
         "default Lua retirement removed native controls or retained scripted UI");
 auto gui=D::BuildInstalledGeneration({},0,{},true);const auto& declared=gui->packages->front().customGui;
 Require(gui->delta.controlOnlyPackages.count(instance)&&gui->delta.targets.empty()&&
         declared.error.empty()&&declared.script=="ui/panel.lua"&&declared.key.vk==VK_F8&&!declared.enabled,
         "author GUI declaration changed native targets or was lost during installed catalog load");
 D::PublishInstalledGeneration(ui);write(source+"[RuleBad]\non=parameter.changed($missing)\ndo=call ActionToggle\n");
 auto invalid=D::BuildInstalledGeneration();Require(invalid->authors.size()==1&&invalid->packages->front().loadError.find("[RuleBad] line ")!=std::string::npos&&invalid->packages->front().program->ui.count("UIMode")&&invalid->delta.removedPackages.empty()&&invalid->delta.controlOnlyPackages.count(instance)&&D::InstalledGenerationFilesUnchanged(*invalid),"invalid Rule edit deleted Mod, lost previous program/diagnostic, or violated precommit file guard");
 D::PublishInstalledGeneration(invalid);write(source);
 auto repaired=D::BuildInstalledGeneration();Require(repaired->packages->front().loadError.empty()&&repaired->packages->front().program->ui.empty(),"repaired INI retained old program/error");
 D::PublishInstalledGeneration(repaired);std::filesystem::remove(root/"mod.ini");auto removed=D::BuildInstalledGeneration();Require(removed->delta.removedPackages.count(instance)&&removed->packages->empty(),"actual Mod removal retained invalid-edit fallback");
 std::cout<<"PASS installed INI controls: nested discovery, shared parser, UI-only delta, invalid edit retains last-good program, repaired edit and actual removal\n";
}
void IniRenderGenerationRegression(){
 namespace D=DemandLoadingProbe;
 const auto fixture=std::filesystem::absolute("bin")/("eff-ini-render-"+std::to_string(GetCurrentProcessId()));
 Require(std::filesystem::create_directory(fixture),"INI render fixture exists");
 struct Restore {
  std::filesystem::path game,fixture;
  std::shared_ptr<const D::InstalledGeneration> generation;
  ~Restore(){gameDirectory=game;std::atomic_store(&D::installedGeneration,generation);
   std::error_code error;std::filesystem::remove_all(fixture,error);}
 } restore{gameDirectory,fixture,D::CurrentInstalledGeneration()};
 gameDirectory=fixture;
 const auto dissolveRoot=fixture/"plugin/mods/EFF-Functions/Outfit-Dissolve";
 const auto weatherRoot=fixture/"plugin/mods/EFF-Functions/Character-Weather";
 std::filesystem::create_directories(dissolveRoot);
 std::filesystem::create_directories(weatherRoot);
 const auto bytes=EiemDirectory::Read("examples/EFF-Functions/Outfit-Dissolve/mod.ini");
 const auto weatherBytes=EiemDirectory::Read("examples/EFF-Functions/Character-Weather/mod.ini");
 const std::string source(bytes.begin(),bytes.end());
 const auto write=[&](const std::string& text) {
   std::ofstream out(dissolveRoot/"mod.ini",std::ios::binary|std::ios::trunc);
   out<<text;
   Require(bool(out),"write INI render fixture");
 };
 write(source);
 {
   std::ofstream out(weatherRoot/"mod.ini",std::ios::binary|std::ios::trunc);
   out.write(reinterpret_cast<const char*>(weatherBytes.data()),std::streamsize(weatherBytes.size()));
   Require(bool(out),"write weather INI fixture");
 }
 std::atomic_store(&D::installedGeneration,std::shared_ptr<const D::InstalledGeneration>{});
 auto added=D::BuildInstalledGeneration();
 Require(added->packages->empty()&&added->standalone->size()==2&&added->targets.empty(),"functional Mods entered model replacement graph");
 const auto dissolveIt=std::find_if(added->standalone->begin(),added->standalone->end(),[](const auto& p){return DeclaredId(p)=="EFF_Outfit_Dissolve";});
 const auto weatherIt=std::find_if(added->standalone->begin(),added->standalone->end(),[](const auto& p){return DeclaredId(p)=="EFF_Character_Weather";});
 Require(dissolveIt!=added->standalone->end()&&weatherIt!=added->standalone->end(),"modular EFF-Functions packs missing");
 const auto& owner=*dissolveIt;
 const auto instance=owner.id;
 Require(DeclaredId(owner)=="EFF_Outfit_Dissolve"&&owner.functional&&owner.program&&
         owner.program->dissolves.size()==1&&weatherIt->program&&weatherIt->program->surfaces.size()==2&&
         weatherIt->program->ui.count("UIWeatherOverride")&&added->delta.addedPackages.count(instance)&&
         added->snapshot.at(instance).files.size()==1,"native functional Mod lost rules, UI or INI-only identity");
 auto controls=RuntimeControls::PrepareInstalled(added->packages,added->standalone,EiemGlobalConfig{});
 Require(controls.renderRules.dissolves.size()==1&&controls.renderRules.dissolves.front().rule->profiles.size()==4&&
         controls.renderRules.dissolves.front().rule->sources==EiemControlRenderRules::SourceBit(EiemControlRenderRules::EventSource::Keyboard)&&
         controls.renderRules.surfaces.size()==2&&
         controls.customGuiEnabled.empty(),"native render rules were not prepared before publication");
 D::PublishInstalledGeneration(added);
 auto changed=source;changed.replace(changed.find("seconds=0.78"),12,"seconds=0.90");
 write(changed);
 Require(!D::InstalledGenerationFilesUnchanged(*added),"edited rules passed the old F10 snapshot guard");
 auto edited=D::BuildInstalledGeneration();
 const auto editedDissolveIt=std::find_if(edited->standalone->begin(),edited->standalone->end(),[&](const auto& p){return p.id==instance;});
 Require(edited->delta.controlOnlyPackages.count(instance)&&edited->delta.targets.empty()&&
         editedDissolveIt!=edited->standalone->end()&&
         editedDissolveIt->program->dissolves.front().profiles.front()->seconds==.90f,
         "dissolve edit was ignored or requested a model rebuild");
 D::PublishInstalledGeneration(edited);
 write(changed+"\n[LuaScriptOld]\npath=old.lua\n");
 auto invalid=D::BuildInstalledGeneration({},0,{},true);
 const auto invalidDissolveIt=std::find_if(invalid->standalone->begin(),invalid->standalone->end(),[&](const auto& p){return p.id==instance;});
 Require(invalid->standalone->size()==2&&invalidDissolveIt!=invalid->standalone->end()&&
         invalidDissolveIt->loadError.find("replaced by INI")!=std::string::npos&&
         invalidDissolveIt->program==editedDissolveIt->program,
         "retired Lua logic was accepted or a rejected edit lost the previous INI rules");
 D::PublishInstalledGeneration(invalid);
 std::filesystem::remove(dissolveRoot/"mod.ini");
 auto removed=D::BuildInstalledGeneration();
 Require(removed->delta.removedPackages.count(instance)&&removed->standalone->size()==1,"removed functional Mod remained installed");
 std::cout<<"PASS native functional Mod discovery, control-only F10, legacy logic rejection and removal\n";
}
void CharacterAppearanceRegression(){
 namespace D=DemandLoadingProbe;namespace G=DemandGenerationReload;namespace C=EiemCharacterMods;
 const Identity sweetpie{"assets/beyond/arts/entity/actor/girl/sweetpie/models/body.asset","Body"};
 const Identity sleeve{sweetpie.path,"Sleeve"};
 const Identity pelica{"assets/beyond/arts/entity/actor/girl/pelica/models/body.asset","Body"};
 const auto folder=std::filesystem::temp_directory_path()/("eff-character-mods-"+std::to_string(GetCurrentProcessId()));
 Require(std::filesystem::create_directory(folder),"character Mod fixture already exists");
 struct Cleanup {
  std::filesystem::path folder;
  ~Cleanup(){std::error_code error;std::filesystem::remove_all(folder,error);}
 } cleanup{folder};
 const auto make=[&](const std::string& id,const Identity& target,bool additive,bool skip=false){
  const auto root=folder/id;std::filesystem::create_directory(root);
  std::ofstream(root/"mod.ini")<<"[Mod]\nformat=3\nid="<<id<<"\ncontrols=ini\n";
  auto author=std::make_shared<D::N::Author>(std::make_shared<EiemDemandAuthorResources::Catalog>(root));
  auto& package=author->package;
  Rule rule;rule.skip=skip;rule.targets.emplace(0,target);
  if(!skip){
   rule.parts={"PartBody"};package.parts["PartBody"].mesh="MeshBody";package.parts["PartBody"].additive=additive;
   package.meshes["MeshBody"].resource="meshes/body.effres";
   package.resources.emplace("meshes/body.effres",std::make_shared<const Resource>());
  }
  package.rules.emplace("ReplaceBody",std::move(rule));package.targetIndex.emplace(target,"ReplaceBody");
  return author;
 };
 auto a=make("A",sweetpie,false),b=make("B",sweetpie,false),animation=make("Motion",sweetpie,true);
 auto hide=make("Hide",sleeve,false,true),other=make("Other",pelica,false);
 a->package.rules.emplace("ReplaceSleeve",hide->package.rules.at("ReplaceBody"));
 a->package.targetIndex.emplace(sleeve,"ReplaceSleeve");
 auto packages=std::make_shared<std::vector<Package>>();
 D::InstalledGeneration installed;installed.serial=1;installed.packages=packages;
 installed.standalone=std::make_shared<const std::vector<Package>>();
 for(const auto& author:{a,b,animation,other}){
  const auto& p=author->package;packages->push_back(p);installed.authors.emplace(p.id,author);
  for(const auto& [target,rule]:p.targetIndex){
   EiemMeshTargetDirectory::Target entry;entry.mod=p.id;entry.source=target;entry.rule=rule;
   entry.skip=p.rules.at(rule).skip;entry.bundle=p.id+".ab";installed.declaredTargets.push_back(entry);
  }
 }
 D::ApplyAppearance(installed);
 auto groups=C::Build(*packages);
 Require(groups.size()==2&&groups.at("sweetpie").members.size()==3&&groups.at("pelica").members.size()==1&&
   !C::Available(groups,*packages,"sweetpie","Motion")&&C::Available(groups,*packages,"sweetpie","A")&&
   C::Character("assets/beyond/dynamicassets/gameplay/actors/postmodels/npc/chr_0040_sweetpie_postmodel.prefab")=="sweetpie"&&
   C::Character("assets/prefabs/uimodels/chr_0040_sweetpie_uimodel.prefab")=="sweetpie"&&
   C::Character("assets/effects/chr_0040_sweetpie_spark.prefab").empty(),"incorrect Mesh/PFB character grouping");
 auto chosen=installed;chosen.appearanceChoices={{"sweetpie","A"}};D::ApplyAppearance(chosen);
 D::RefreshGenerationDelta(chosen,&installed);
 Require(chosen.delta.targets==decltype(chosen.delta.targets){{sweetpie.path,sweetpie.asset}}&&
   chosen.targets.size()==4,"changing Sweetpie affected unrelated targets or kept B");
 auto original=chosen;original.appearanceChoices["sweetpie"].clear();D::ApplyAppearance(original);
 D::RefreshGenerationDelta(original,&chosen);
 Require(original.targets.size()==2&&original.restorationTargets.count(sleeve)&&
   original.delta.targets.count({sweetpie.path,sweetpie.asset})&&original.delta.targets.count({sleeve.path,sleeve.asset})&&
   !original.delta.targets.count({pelica.path,pelica.asset}),"original appearance lost additive Parts or skip restoration");
 auto compose=[&](const C::Choices& choices){
  return EiemComposedPackage::Compose(*packages,true,false,choices);
 };
 const auto picked=compose(chosen.appearance),pristine=compose(original.appearance);
 const auto& pickedParts=picked.rules.at(picked.targetIndex.at(sweetpie)).parts;
 const auto& originalParts=pristine.rules.at(pristine.targetIndex.at(sweetpie)).parts;
 Require(pickedParts.size()==2&&picked.partOwners.at(pickedParts[0]).first=="A"&&
   picked.partOwners.at(pickedParts[1]).first=="Motion"&&picked.rules.at(picked.targetIndex.at(sleeve)).skip&&
   originalParts.size()==1&&pristine.parts.at(originalParts.front()).additive&&
   !pristine.targetIndex.count(sleeve)&&pristine.targetIndex.count(pelica),
   "PFB composition did not isolate a base appearance from independent animation");
 auto attachment=animation->package;
 attachment.rules.at("ReplaceBody").targets={{0,sleeve}};
 attachment.targetIndex={{sleeve,"ReplaceBody"}};
 const auto skipped=EiemComposedPackage::Compose({a->package,attachment},true,false,chosen.appearance);
 const auto& skippedRule=skipped.rules.at(skipped.targetIndex.at(sleeve));
 Require(skippedRule.skip&&skippedRule.parts.size()==1&&skipped.parts.at(skippedRule.parts.front()).additive,
   "hiding the native Renderer discarded the independent animation attachment");
 const auto preferences=folder/"eff_appearance.ini";
 EiemEntryPreferences::WriteText(preferences,C::ChoiceText(chosen.appearanceChoices));
 auto reread=installed;reread.appearanceChoices=C::ReadChoices(preferences);D::ApplyAppearance(reread);
 D::RefreshGenerationDelta(reread,&chosen);
 Require(!reread.delta.changed&&reread.appearance==chosen.appearance,"F10/restart changed a saved choice");
 D::RefreshGenerationDelta(reread,&original);
 Require(reread.delta.targets.count({sleeve.path,sleeve.asset})&&reread.restorationTargets.empty(),
   "returning from original did not restore the selected appearance rules");
 auto excluded=G::ExcludeMods(std::make_shared<const D::InstalledGeneration>(chosen),{"A"});
 Require(excluded->appearance.empty()&&excluded->appearanceChoices==chosen.appearanceChoices&&
   excluded->targets.size()==3&&excluded->authors.count("B"),"unavailable appearance did not fall back to automatic");
 // Verify 6-category taxonomy, weapon grouping isolation from Character(), and Chinese/English name mapping.
 Require(C::Weapon("assets/beyond/arts/entity/wpn/sword/wpn_sword_0022/models/s_wpn_sword_0022_01.fbx")=="wpn_sword_0022"&&
   C::Weapon("assets/beyond/dynamicassets/gameplay/prefabs/weapons/wpn_claym_0008_ink_refined.prefab")=="wpn_claym_0008_ink"&&
   C::Character("assets/beyond/arts/entity/wpn/sword/wpn_sword_0022/models/s_wpn_sword_0022_01.fbx").empty()&&
   C::CategoryOf("wpn_sword_0022")==C::Category::Weapons&&C::CategoryOf("laevat")==C::Category::Characters&&
   C::CategoryOf(C::Effects)==C::Category::Effects&&C::CategoryOf(C::UiMods)==C::Category::Other,
   "weapon/category classification mismatch");
 std::map<std::string,std::string> liveNames{{"wpn_sword_0022",u8"宏愿"},{"chr_0099_future",u8"新干员"}};
 Require(C::TargetDisplayLabel("laevat",false,&liveNames)==std::string(u8"莱万汀 (laevat)")&&
   C::TargetDisplayLabel("laevat",true,&liveNames)=="Laevatain (laevat)"&&
   C::TargetDisplayLabel("endminf",false,&liveNames)==std::string(u8"管理员（女） (endminf)")&&
   C::TargetDisplayLabel("wpn_sword_0022",false,&liveNames)==std::string(u8"单手剑 · 宏愿 (wpn_sword_0022)")&&
   C::TargetDisplayLabel("chr_0099_future",false,&liveNames)==std::string(u8"新干员 (chr_0099_future)"),
   "operator/weapon display name mapping mismatch");
 {
   Package wpnMod,wpnVfx;
   wpnMod.id="WpnSkin";wpnVfx.id="WpnVfx";
   const Identity wpnId{"assets/beyond/arts/entity/wpn/sword/wpn_sword_0022/models/s_wpn_sword_0022_01.fbx","Blade"};
   wpnMod.parts["PartBlade"].mesh="MeshBlade";wpnMod.rules["ReplaceBlade"].parts={"PartBlade"};
   wpnMod.targetIndex.emplace(wpnId,"ReplaceBlade");
   wpnVfx.effects["Fx1"].targetPrefab="assets/beyond/dynamicassets/gameplay/prefabs/weapons/wpn_sword_0022_refined.prefab";
   wpnVfx.effects["Fx1"].variable="$fx_1";
   const auto catGroups=C::Build({wpnMod,wpnVfx});
   Require(catGroups.count("wpn_sword_0022")&&catGroups.at("wpn_sword_0022").members.size()==2&&
     catGroups.count(C::Effects)&&catGroups.at(C::Effects).members.size()==1&&
     C::IsStandaloneEffect(wpnVfx)&&!C::IsStandaloneEffect(wpnMod)&&
     C::DefaultGroup(catGroups)=="wpn_sword_0022",
     "weapon + VFX multi-facet grouping mismatch");
 }
 std::cout<<"PASS character groups, appearance delta, native composition, additive animation, original restoration and preference reload\n";
}
void InstalledCharacterAppearanceRegression(const std::filesystem::path& folder){
 namespace D=DemandLoadingProbe;namespace C=EiemCharacterMods;
 gameDirectory=folder;
 auto installed=D::BuildInstalledGeneration();
 const auto groups=C::Build(*installed->packages);
 const auto& sweetpie=groups.at("sweetpie");
 const auto find=[&](const std::wstring& name)->const C::Member&{
  auto member=std::find_if(sweetpie.members.begin(),sweetpie.members.end(),[&](const auto& item){
   return installed->packages->at(item.package).root.filename()==name;
  });
  Require(member!=sweetpie.members.end(),"installed Sweetpie package missing from group");
  return *member;
 };
 const auto& outfit=find(L"kay Graffiti Girl");const auto& animation=find(L"Just-Tonight-Current");
 Require(outfit.appearance&&!animation.appearance&&animation.additive,"installed appearance/animation role differs");
 auto selected=*installed;selected.appearanceChoices["sweetpie"]=installed->packages->at(outfit.package).id;
 D::ApplyAppearance(selected);D::RefreshGenerationDelta(selected,installed.get());
 const auto& animations=installed->packages->at(animation.package);
 Require(!animations.shapeAnimations.empty()&&std::any_of(selected.targets.begin(),selected.targets.end(),[&](const auto& target){
  return target.mod==animations.id;
 }),"selecting the installed appearance dropped the independent animation package");
 for(const auto& [id,author]:selected.authors)
  Require(!author->catalog->OpenMeshes()&&!author->catalog->OpenTextures()&&!author->catalog->OpenPhysics(),
   "preparing an appearance opened author payloads");
 std::cout<<"PASS installed Sweetpie appearance and independent animation share one role and prepare without opening Mesh, Texture or Physics payloads\n";
}
void StandaloneControlPublicationRegression(){
 using namespace Entry;
 auto empty=std::make_shared<const std::vector<Package>>();
 Package model;model.id="ModelControls";model.root="model";model.defaults["$model"]=1;
 Package effect;effect.id="EffectControls";effect.root="effect";effect.defaults["$on"]=1;effect.persistent.insert("$on");
 ShapeAnimation clip;clip.id="Orbit";clip.duration=2;clip.autoplay=true;clip.nativeOutputs.push_back({"Orbit","spin.ab","spin.anim","v1"});effect.shapeAnimations.emplace(clip.id,clip);
 auto models=std::make_shared<const std::vector<Package>>(std::vector<Package>{model});
 auto installed=std::make_shared<DemandLoadingProbe::InstalledGeneration>();installed->packages=models;installed->standalone=std::make_shared<const std::vector<Package>>(std::vector<Package>{effect});
 auto previous=DemandLoadingProbe::CurrentInstalledGeneration();DemandLoadingProbe::PublishInstalledGeneration(installed);
 RuntimeControls::LoadControls(models);
 Require(RuntimeControls::variables.count(effect.id)&&RuntimeControls::animations.at(effect.id).clips.count(clip.id)&&RuntimeControls::panel.Read()->graph->size()==2,"production startup omitted standalone controls/players/panel");
 RuntimeControls::variables.at(effect.id).at("$on")=0;
 auto candidate=std::make_shared<DemandGenerationReload::Prepared>();candidate->generation=installed;candidate->config=settings.Get();
 DemandGenerationReload::Commit(candidate);
 Require(RuntimeControls::controlGraph->size()==2&&RuntimeControls::variables.at(effect.id).at("$on")==0&&std::atomic_load(&published)==models&&RuntimeAttachments::standalone==installed->standalone,"production F10 lost standalone state or published effects as model packages");
 auto unchanged=std::make_shared<DemandLoadingProbe::InstalledGeneration>(*installed);unchanged->serial=installed->serial+1;
 candidate->generation=unchanged;DemandGenerationReload::Commit(candidate);
 Require(DemandLoadingProbe::CurrentInstalledGeneration()==installed&&DemandGenerationReload::committedGeneration==installed->serial,
   "unchanged F10 replaced the installed native resource generation");
 Require(RuntimeControls::variables.at(effect.id).at("$on")==0,"unchanged F10 lost the live control value");
 auto removed=std::make_shared<DemandLoadingProbe::InstalledGeneration>(*installed);removed->standalone=empty;removed->delta.changed=true;candidate->generation=removed;DemandGenerationReload::Commit(candidate);
 Require(DemandLoadingProbe::CurrentInstalledGeneration()==removed,"changed F10 did not publish its resource generation");
 Require(RuntimeControls::controlGraph->size()==1&&!RuntimeControls::animations.count(effect.id),"F10 retained removed standalone controls");
 auto duplicate=std::make_shared<std::vector<Package>>(std::vector<Package>{model});bool rejected=false;try{RuntimeControls::PrepareInstalled(models,duplicate,settings.Get());}catch(const std::exception&){rejected=true;}Require(rejected,"duplicate installed controls accepted");
 DemandLoadingProbe::PublishInstalledGeneration(previous);RuntimeControls::controlGraph.reset();RuntimeControls::variables.clear();RuntimeControls::animations.clear();RuntimeAttachments::standalone=empty;
 std::cout<<"PASS startup/F10 standalone controls: complete graph, player, panel, retained variable, removal, model projection and duplicate rejection\n";
}
void IdlePoolRegression(){
 using namespace FullResourceReload;Reset();auto a=MakeAttempt();a.owners.clear();currentRoot=nullptr;
 Rebuild(a);Require(a.phase==Phase::Passed&&discardCalls==1&&!removeCalls&&!loadCalls,"F10 did not discard a matched prefab's idle pool without a live owner");
 Require(Clone(source)==newRoot,"a character first loaded after F10 did not receive the committed prefab");Reset();
}
void CachedPrefabGenerationRegression(){
 using namespace FullResourceReload;Reset();
 auto first=MakeAttempt();first.owners.clear();currentRoot=nullptr;Rebuild(first);
 // The game may obtain another AssetProxy for the same exact path and cache
 // either that source or the candidate returned by a prior resource get.
 RouteObserved(first,0,unrelatedRoot);
 Require(Routed(unrelatedRoot)==candidate,"initial same-path alias was not routed");
 auto next=MakeAttempt();next.prepared->base=generation.load();next.owners.clear();
 next.assets.front().prefab=Ref::Make(lazyCandidate,false);Rebuild(next);
 Require(Routed(unrelatedRoot)==lazyCandidate,"next F10 left a previously observed source alias on the old prefab");
 Require(Routed(candidate)==lazyCandidate,"next F10 left a cached prior-generation prefab on old resources");
 Require(Routed(lazyCandidate)==lazyCandidate,"current-generation prefab must preserve its identity");
 Require(CandidateForObserved(next,0,lazyCandidate)==lazyCandidate,"a cached current-generation handle was treated as a source alias error");
 auto stable=std::atomic_load(&routes);auto handleCount=handles.size();
 for(unsigned repeat=0;repeat<100;++repeat)RouteObserved(next,0,source);
 Require(std::atomic_load(&routes)==stable&&handles.size()==handleCount,"repeated prefab reads copied the route table or allocated new GC handles");
 auto selection=MakeAttempt();selection.selectedRoots.clear();selection.selectionRevision=~ownerRevision;
 Require(liveParts.empty()&&liveUIModels.empty()&&observedPrefabs.empty(),"cached-only regression unexpectedly has visible owners");
 Require(SelectObservedRoots(selection)&&selection.selectedRoots.count(0),"a cached-only prefab was omitted from the next generation's native preparation");
 auto committed=std::atomic_load(&routes);auto third=MakeAttempt();third.prepared->base=generation.load();
 currentRoot=oldRoot;rejectVertex=true;bool rejected=false;try{Rebuild(third);}catch(const std::exception&){rejected=true;}
 Require(rejected&&std::atomic_load(&routes)==committed&&Routed(unrelatedRoot)==lazyCandidate&&Routed(candidate)==lazyCandidate,
         "failed F10 did not restore all cached prefab aliases to the previous generation");
 Reset();
}
void RootPathRegression(){
 using namespace FullResourceReload;auto prepared=Prepare();
 Require(FindRoot(*prepared->plan,"Assets/Beyond/DynamicAssets/Gameplay/Actors/PostModels/Characters/chr_0032_lizhiyan_postmodel.prefab")==nullptr,
         "unrelated root unexpectedly matched");
 prepared->plan=std::make_shared<EiemResourceReloadPlan::Plan>(*prepared->plan);
 auto mutablePlan=std::const_pointer_cast<EiemResourceReloadPlan::Plan>(prepared->plan);
 mutablePlan->roots.front().path="assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/chr_0032_lizhiyan_postmodel.prefab";
 Require(FindRoot(*mutablePlan,"Assets/Beyond/DynamicAssets/Gameplay/Actors/PostModels/Characters/chr_0032_lizhiyan_postmodel.prefab"),
         "Unity display-case asset path did not match the offline root");
 Require(SameAssetPath("ASSETS\\BEYOND\\actor.prefab","assets/beyond/actor.prefab"),
         "slash and case normalization differs");
}
void ManagerContractRegression(){
 using namespace FullResourceReload;
 for(bool isStatic:{true,false}){
  managersStatic=isStatic;Setup();Reset();
  Require(api.modelManager.isStatic==isStatic&&api.effectManager.isStatic==isStatic,"manager access mode did not follow metadata");
  instanceCalls=0;hasInstance=!isStatic;
  Require(ModelManager()==manager&&ReadManager(api.effectManager)==effect,"manager field getter returned wrong object");
  Require(instanceCalls==(isStatic?0u:2u),"manager getter used GameInstance for static storage or skipped its instance owner");
  hasInstance=true;
  auto a=MakeAttempt();Rebuild(a);
  Require(a.phase==Phase::Passed&&currentRoot==newRoot&&followCalls==1,"manager contract failed during game-owned rebuild");
  bool refused=false;try{BindObjectField(instanceClass,"modelManager","Beyond.Gameplay.EffectManager");}catch(const std::exception&){refused=true;}
  Require(refused,"manager type validation was bypassed when choosing getter");
 }
 managersStatic=true;Setup();Reset();
}
void NativeLifecycleRegression(){
 using namespace FullResourceReload;
 Reset();animationInvalidUntilRebind=true;
 {auto a=MakeAttempt();CaptureConsumers(a.owners.front());Rebuild(a);
  Require(a.phase==Phase::Passed&&currentRoot==newRoot&&animationRebinds==1&&animationRoot==newRoot,
    "transiently invalid Animator blocked F10 instead of validating after native rebind");}
 Reset();
 for(int entry=0;entry<6;++entry){
  Reset();nativeFactory=entry;auto a=MakeAttempt();CaptureConsumers(a.owners.front());Rebuild(a);
  Require(a.phase==Phase::Passed&&currentRoot==newRoot&&animationRoot==newRoot,"native factory/animation lifecycle did not migrate owner");
  Require(animationRebinds==1&&weaponUnloads==1&&weaponReloads==1&&weaponRemounts==1&&audioInvalidations==1,"native consumer lifecycle missing or repeated");
 }
 Reset();nativeFactory=1;
 // Reproduce the old release/load-only sequence: a new root exists, but the
 // animation component still targets the previous skeleton (T pose).
 {auto a=MakeAttempt();auto& owner=a.owners.front();CaptureConsumers(owner);RemoveOwner(owner);DiscardPool(manager,owner.pathHash);LoadOwner(owner);
  bool refused=false;try{VerifyAnimation(owner,currentRoot);}catch(const std::exception&){refused=true;}
  Require(refused&&animationRoot==oldRoot&&currentRoot!=oldRoot,"fixture did not reproduce stale animation after primitive model reload");
  ReloadConsumers(owner,currentRoot);VerifyAnimation(owner,currentRoot);
 }
 Reset();
 // A wrong factory can return old assets with exactly the same names, sizes
 // and vertex counts. Identity validation must reject, then restore animation.
 {auto a=MakeAttempt();CaptureConsumers(a.owners.front());ignoreCandidate=true;bool refused=false;try{Rebuild(a);}catch(const std::exception&){refused=true;}
  Require(refused&&currentRoot==restoredRoot&&animationRoot==restoredRoot&&animationRebinds==1,"old-asset rejection did not restore animation during rollback");
  Require(generation==2&&std::atomic_load(&routes)->empty(),"old-asset rejection published candidate state");
 }
 Reset();
}
void PerformLifecycleRegression(){
 using namespace FullResourceReload;Reset();
 // The native standby system owns a temporary object parented to the current
 // model. Destroying that model cannot clear the game's separate handle cache.
 {auto a=MakeAttempt();auto& owner=a.owners.front();CaptureConsumers(owner);performActive=performPropAlive=true;
  RemoveOwner(owner);Require(stalePerformProp&&!performPropAlive,"fixture did not reproduce a dangling standby prop after model removal");}
 Reset();performActive=performPropAlive=unrelatedPerformActive=true;
 {auto a=MakeAttempt();CaptureConsumers(a.owners.front());Rebuild(a);
  Require(a.phase==Phase::Passed&&performStops==1&&!performActive&&!stalePerformProp,"reload retired a model without ending its game-owned standby performance");
  Require(unrelatedPerformActive,"reload stopped another character's performance");
  Require(!consumerCalls.empty()&&consumerCalls.front()==155,"perform cleanup followed weapon/model/animation retirement");
  // The next idle performance starts with new objects on the new model.
  performActive=performPropAlive=true;Require(currentRoot==newRoot&&!stalePerformProp,"next standby performance reused the retired prop");}
 Reset();{auto a=MakeAttempt();auto& owner=a.owners.front();owner.viewPart=true;CaptureConsumers(owner);ReleaseConsumers(owner);Require(!performStops,"display-only part stopped a world performance");}
 Reset();
}
void PerformPreloadRegression(){
 using namespace FullResourceReload;Reset();characterAnimation=true;
 // Native CharacterAnimationComponent.ReleaseInternal clears born/custom
 // perform preloads even for ChangeAnimationConfig(..., resume=true).
 // A temporary object inherited by the next perform can remain visible after
 // its outgoing loader exits; without the born preload, the queued Bundle
 // unload destroys its Controller/Mesh later. Reproduce that delayed boundary.
 auto delayedRelease=[&]{performPropAlive=performIdleHeld&&performDashHeld;};
 {auto a=MakeAttempt();CaptureConsumers(a.owners.front());Rebuild(a);performPropAlive=true;delayedRelease();
  Require(a.phase==Phase::Passed&&performPropAlive,"animation rebind left native performance preloads cleared before delayed Bundle unload");
  Require(performIdlePreloads==1&&performDashPreloads==1,"reload omitted or repeated configured performance preloads");
  Require(consumerCalls==std::vector<int>{155,70,68,156,157,74,72,71},"performance preload did not follow new animation setup before async consumers");
  Require(!leaseRequests,"performance restore issued a plugin ResourceManager source request");}
 Reset();characterAnimation=true;
 {auto a=MakeAttempt();CaptureConsumers(a.owners.front());ignoreCandidate=true;bool rejected=false;try{Rebuild(a);}catch(const std::exception&){rejected=true;}
  delayedRelease();Require(rejected&&currentRoot==restoredRoot&&performPropAlive&&performIdlePreloads==1&&performDashPreloads==1,"rollback restored the old model but left its native performance resources unheld");}
 Reset();characterAnimation=true;
 {auto a=MakeAttempt();auto& owner=a.owners.front();owner.viewPart=true;CaptureConsumers(owner);ReloadConsumers(owner,currentRoot);
  Require(!performIdlePreloads&&!performDashPreloads&&!animationRebinds,"display-only owner preloaded world performances");}
 Reset();{auto a=MakeAttempt();CaptureConsumers(a.owners.front());Rebuild(a);Require(!performIdlePreloads&&!performDashPreloads,"non-character animation called CharacterAnimationComponent preload functions");}
 Reset();
}
void ProductionCaptureCompletionRegression(){
#if !defined(EIEM_DIAGNOSTICS)
 static unsigned originals=0,callbacks=0;static bool nativeResult=false;
 auto previous=std::make_tuple(CaptureObservation::originalFinished,CaptureObservation::afterFinished,il2cpp_runtime_invoke);
 auto restore=[&]{std::tie(CaptureObservation::originalFinished,CaptureObservation::afterFinished,il2cpp_runtime_invoke)=previous;};
 try{
  CaptureObservation::originalFinished=[](void* self,void* info){Require(self==oldRenderer&&info==model,"capture completion changed native arguments");++originals;return nativeResult;};
  CaptureObservation::afterFinished=[](void* self,bool result){Require(self==oldRenderer&&result==nativeResult,"capture bridge lost completion state");++callbacks;};
  il2cpp_runtime_invoke=[](void*,void*,void**,void**)->void*{throw std::runtime_error("production capture performed diagnostic material/mesh readback");};
  originals=callbacks=0;nativeResult=false;Require(!CaptureObservation::Finished(oldRenderer,model),"capture completion changed false result");
  nativeResult=true;Require(CaptureObservation::Finished(oldRenderer,model),"capture completion changed true result");
  Require(originals==2&&callbacks==2,"capture completion did not forward original and functional callback exactly once");restore();
 }catch(...){restore();throw;}
#endif
}
#if defined(EIEM_DIAGNOSTICS)
void AnimationAttachmentProbeRegression(){
 using namespace FullResourceReload;Reset();
 static bool failRead=false;static unsigned parentReads=0;
 static decltype(il2cpp_field_get_value) fallbackFields=nullptr;
 auto previous=std::make_tuple(animationLinkProbe,il2cpp_runtime_invoke,il2cpp_field_get_value);fallbackFields=il2cpp_field_get_value;
 auto restore=[&]{animationLinkProbe=std::get<0>(previous);il2cpp_runtime_invoke=std::get<1>(previous);il2cpp_field_get_value=std::get<2>(previous);Reset();};
 animationLinkProbe.monoField=(void*)250;animationLinkProbe.objectField=(void*)251;animationLinkProbe.ownerField=(void*)252;animationLinkProbe.animationField=(void*)253;
 animationLinkProbe.parentMethod=(void*)254;animationLinkProbe.objectType=Ref::Make((void*)0x6000,false);animationLinkProbe.ready=true;
 il2cpp_field_get_value=[](void* self,void* field,void* out){
  if(field==(void*)250){if(failRead)throw std::runtime_error("fixture animation link read failure");*(void**)out=animationRoot==oldRoot?(void*)0x6010:(void*)0x6011;return;}
  if(field==(void*)251){*(void**)out=self==(void*)0x6010?(void*)0x6020:nullptr;return;}
  if(field==(void*)252){Require(self==(void*)0x6020,"probe read entity on the wrong owner");*(void**)out=entity;return;}
  if(field==(void*)253){*(void**)out=animation;return;}
  fallbackFields(self,field,out);
 };
 il2cpp_runtime_invoke=[](void* method,void* self,void** args,void** exception)->void*{
  if(method==(void*)254){*exception=nullptr;Require((self==(void*)0x6010||self==(void*)0x6011)&&args&&args[0]==(void*)0x6000,"probe parent query ABI changed");++parentReads;return (void*)0x6020;}
  return Invoke(method,self,args,exception);
 };
 try{
  failRead=false;parentReads=0;
  auto before=ReadAnimationLinks(animation);Require(before.entity.Get()==entity&&before.parentEntity.Get()==entity&&before.animation.Get()==animation,"probe missed the initial animation owner");
  auto a=MakeAttempt();CaptureConsumers(a.owners.front());Rebuild(a);
  auto after=ReadAnimationLinks(animation);Require(!after.object.Get()&&!after.entity.Get()&&after.parentEntity.Get()==entity&&after.animation.Get()==animation,"probe concealed a missing cached owner after model replacement");
  Require(a.phase==Phase::Passed&&parentReads>=4&&animationRebinds==1,"read-only link probe altered native reload or skipped its boundaries");
  Reset();parentReads=0;failRead=true;
  {auto a=MakeAttempt();CaptureConsumers(a.owners.front());Rebuild(a);Require(a.phase==Phase::Passed&&animationRebinds==1&&parentReads==0,"diagnostic read failure interrupted the resource transaction");}
  failRead=false;restore();
 }catch(...){failRead=false;restore();throw;}
}
void UnmodifiedSkinProbeRegression(){
 using namespace FullResourceReload;Reset();
 static Matrix4x4 matrix{},inverse{};static SkinState::Bounds bounds{};
 static bool badLinks=false,failMatrix=false;
 auto previous=std::make_tuple(RuntimeShapes::api,api,skinStateProbe,il2cpp_runtime_invoke);
 auto restore=[&]{RuntimeShapes::api=std::get<0>(previous);api=std::get<1>(previous);skinStateProbe=std::get<2>(previous);il2cpp_runtime_invoke=std::get<3>(previous);Reset();};
 for(int i=0;i<16;++i)matrix.m[i]=inverse.m[i]=(i%5==0?1.f:0.f);matrix.m[12]=2.f;matrix.m[13]=3.f;matrix.m[14]=4.f;
 RuntimeShapes::api.getEnabled=(void*)260;skinStateProbe.active=(void*)261;skinStateProbe.forceOff=(void*)262;skinStateProbe.bounds=(void*)263;
 RuntimeShapes::api.bones=(void*)264;RuntimeShapes::api.rootBone=(void*)265;RuntimeShapes::api.skinningRoot=(void*)265;
 RuntimeShapes::api.localToWorld=(void*)266;RuntimeShapes::api.worldToLocal=(void*)267;api.isChild=(void*)268;skinStateProbe.ready=true;
 il2cpp_runtime_invoke=[](void* method,void* self,void** args,void** exception)->void*{
  *exception=nullptr;auto m=uintptr_t(method);
  if(m==260||m==261)return &yes;if(m==262)return &no;if(m==263)return &bounds;
  if(m==264){auto array=Array(badLinks?std::vector<void*>{bone,nullptr,leftBone}:std::vector<void*>{bone});propertyArrays.insert(array);return array;}
  if(m==265)return bone;if(m==266){if(failMatrix)throw std::runtime_error("fixture skin matrix read failure");return &matrix;}if(m==267)return &inverse;
  if(m==268){Require(args&&args[0]==prefabTransform,"skin probe queried outside the exact model root");return self==leftBone?&no:&yes;}
  return Invoke(method,self,args,exception);
 };
 try{
  badLinks=failMatrix=false;auto initial=ReadSkinState(oldRenderer,prefabTransform);
  Require(initial.slots==1&&!initial.missing&&!initial.outside&&initial.rootInside==1&&initial.skinInside==1&&initial.enabled&&initial.active&&!initial.forceOff,"skin probe failed the valid native palette");
  Require(initial.detail.find("2,3,4")!=std::string::npos,"skin probe lost root-relative bone position");
  badLinks=true;auto stale=ReadSkinState(oldRenderer,prefabTransform);
  Require(stale.slots==3&&stale.missing==1&&stale.outside==1,"skin probe concealed a missing or foreign bone in an untouched Mesh");
  failMatrix=true;TraceSkinStates(oldRoot,"assets/model.prefab",{RuntimeShapes::Ref::Make(oldRenderer,true)},"fixture",0);
  // Diagnostic faults remain isolated from the resource transaction.
  failMatrix=false;
  restore();
 }catch(...){restore();throw;}
}
void PerformanceProbeRegression(){
 using namespace FullResourceReload;Reset();
 struct Row {MInfo info{};void* owner;const char* name;const char* result;};
 static Row rows[]={{{},(void*)0xDD10,"get_Values","Fixture.Values"},{{},(void*)0xDD11,"get_Count","System.Int32"},
  {{},(void*)0xDD11,"GetEnumerator","Fixture.Enumerator"},{{},(void*)0xDD12,"MoveNext","System.Boolean"},
  {{},(void*)0xDD12,"get_Current","Fixture.Prop"},{{},(void*)0xDD12,"Dispose","System.Void"}};
 for(auto& row:rows)row.info.mp=(void*)1;
 static int cursor=0,count=2;static unsigned disposals=0;static bool throwNext=false;
 static Bytes requestBytes(24);static void* array=nullptr;
 auto previous=std::make_tuple(performProbe,il2cpp_class_get_methods,il2cpp_method_get_name,il2cpp_method_get_param_count,il2cpp_method_get_flags,
  il2cpp_method_get_return_type,il2cpp_type_get_name,il2cpp_class_get_type,il2cpp_type_get_type,il2cpp_object_get_class,
  il2cpp_class_get_name,il2cpp_class_get_namespace,il2cpp_class_get_parent,il2cpp_object_unbox,il2cpp_runtime_invoke,il2cpp_field_get_value,il2cpp_value_box);
 auto restore=[&]{std::tie(performProbe,il2cpp_class_get_methods,il2cpp_method_get_name,il2cpp_method_get_param_count,il2cpp_method_get_flags,
  il2cpp_method_get_return_type,il2cpp_type_get_name,il2cpp_class_get_type,il2cpp_type_get_type,il2cpp_object_get_class,
  il2cpp_class_get_name,il2cpp_class_get_namespace,il2cpp_class_get_parent,il2cpp_object_unbox,il2cpp_runtime_invoke,il2cpp_field_get_value,il2cpp_value_box)=previous;Reset();};
 il2cpp_class_get_methods=[](void* klass,void** it)->void*{for(auto i=uintptr_t(*it);i<std::size(rows);++i){*it=(void*)(i+1);if(rows[i].owner==klass)return &rows[i];}return nullptr;};
 il2cpp_method_get_name=[](void* method){return static_cast<Row*>(method)->name;};il2cpp_method_get_param_count=[](void*)->uint32_t{return 0;};
 il2cpp_method_get_flags=[](void*,uint32_t*)->uint32_t{return 0x86;};il2cpp_method_get_return_type=[](void* method)->void*{return const_cast<char*>(static_cast<Row*>(method)->result);};
 il2cpp_type_get_name=[](void* type)->const char*{return static_cast<const char*>(type);};il2cpp_class_get_type=[](void* klass){return klass;};
 il2cpp_type_get_type=[](void* type)->int{return type==(void*)0xDD13?0x1d:0x12;};
 il2cpp_object_get_class=[](void* object)->void*{return object==array?(void*)0xDD13:object==(void*)0xDD20?(void*)0xDD10:object==(void*)0xDD21?(void*)0xDD11:object==(void*)0xDD22?(void*)0xDD12:object==animation?(void*)0xDD14:(void*)0xDD15;};
 il2cpp_class_get_parent=[](void* klass)->void*{return klass==(void*)0xDD12?(void*)0xDD16:nullptr;};
 il2cpp_class_get_name=[](void* klass){return klass==(void*)0xDD16?"ValueType":klass==(void*)0xDD14?"CharacterAnimationComponent":"CharPerformHandleBase";};
 il2cpp_class_get_namespace=[](void* klass){return klass==(void*)0xDD16?"System":klass==(void*)0xDD14?"Beyond.Gameplay.View":"Beyond.Gameplay.Core.CharInteractPerform";};
 il2cpp_object_unbox=[](void* object)->void*{return object==(void*)0xDD22?(void*)0xDD23:object;};
 il2cpp_runtime_invoke=[](void* method,void* self,void** args,void** exception)->void*{
  *exception=nullptr;if(method==(void*)0xDD30)return self==(void*)0xDD40?entity:unrelatedEntity;
  if(method==&rows[0]){Require(self==(void*)0xDD20,"probe used a different dictionary");return (void*)0xDD21;}
  if(method==&rows[1])return &count;if(method==&rows[2]){cursor=0;return (void*)0xDD22;}
  Require(self==(void*)0xDD23,"probe did not unbox its value-type enumerator");
  if(method==&rows[3]){if(throwNext)throw std::runtime_error("fixture enum failure");return ++cursor<=2?&yes:&no;}
  if(method==&rows[4])return cursor==1?(void*)0xDD40:(void*)0xDD41;
  if(method==&rows[5]){++disposals;return nullptr;}throw std::runtime_error("unexpected performance probe method");
 };
 il2cpp_field_get_value=[](void* self,void* field,void* out){
  if(field==(void*)0xDD50){Require(self==animation,"request read from another animation component");memcpy(out,requestBytes.data(),requestBytes.size());}
  else if(field==(void*)0xDD51){Require(self==requestBytes.data(),"handle read without boxing the actual request extent");memcpy(out,requestBytes.data(),sizeof(void*));}
  else if(field==(void*)0xDD52){*(void**)out=(void*)0xDD41;}else if(field==(void*)0xDD53){memcpy(out,requestBytes.data()+16,4);}else throw std::runtime_error("unexpected probe field");
 };
 il2cpp_value_box=[](void* klass,void* bytes)->void*{Require(klass==(void*)0xDD17&&!memcmp(bytes,requestBytes.data(),requestBytes.size()),"request boxing changed the value bytes");return requestBytes.data();};
 try{
  array=Array(std::vector<void*>{(void*)0xDD40,(void*)0xDD41});auto refs=ProbeReferences(array);Require(refs.size()==2,"probe lost reference-array elements");
  count=2;disposals=0;throwNext=false;refs=ProbeReferences((void*)0xDD20);Require(refs.size()==2&&refs[1].Get()==(void*)0xDD41&&disposals==1,"probe failed actual dictionary-value enumeration");
  count=1;bool rejected=false;try{ProbeReferences((void*)0xDD20);}catch(const std::exception&){rejected=true;}Require(rejected&&disposals==2,"probe trusted enumeration beyond its real collection count");
  count=2;throwNext=true;rejected=false;try{ProbeReferences((void*)0xDD20);}catch(const std::exception&){rejected=true;}Require(rejected&&disposals==3,"diagnostic enumeration failure leaked its enumerator");throwNext=false;
  performProbe.requestField=(void*)0xDD50;performProbe.handleField=(void*)0xDD51;performProbe.requestClass=(void*)0xDD17;performProbe.requestSize=int(requestBytes.size());
  performProbe.mainHandleField=(void*)0xDD52;performProbe.handleEntity=(void*)0xDD30;performProbe.requestSourceField=(void*)0xDD53;void* handle=(void*)0xDD40;memcpy(requestBytes.data(),&handle,sizeof(handle));uint32_t sourceKind=2;memcpy(requestBytes.data()+16,&sourceKind,sizeof(sourceKind));
  auto request=ProbeCurrentRequest(animation);Require(request.handle.Get()==handle&&request.source==sourceKind,"probe lost current performance source or handle");
  Owner owner;owner.animation=Ref::Make(animation,false);owner.entity=Ref::Make(entity,false);owner.performManager=Ref::Make(performManager,false);
  auto selected=ProbePerformHandles(owner);Require(selected.size()==1&&selected.front().Get()==handle,"probe included another entity's main performance");
  performProbe.ready=true;performProbe.watches[model].started=GetTickCount64()-180001;TracePerformanceFrame();Require(performProbe.watches.empty(),"completed performance observation retained references");
  restore();
 }catch(...){restore();throw;}
}
void PerformanceReleaseProbeRegression(){
 using namespace FullResourceReload;Reset();static unsigned calls=0;static void* target=nullptr;static bool destroy=false;
 auto previous=std::make_tuple(performProbe,originalProbeUnload,originalProbeUnloadAsync,originalProbeUnloadAsset,originalProbeUnloadAssetAsync,probePendingReleases,il2cpp_runtime_invoke);
 auto restore=[&]{std::tie(performProbe,originalProbeUnload,originalProbeUnloadAsync,originalProbeUnloadAsset,originalProbeUnloadAssetAsync,probePendingReleases,il2cpp_runtime_invoke)=previous;Reset();};
 originalProbeUnload=[](void* self,bool all){++calls;target=self;destroy=all;};
 originalProbeUnloadAsync=[](void* self,bool all)->void*{++calls;target=self;destroy=all;return assetRequest;};
 originalProbeUnloadAsset=[](void* self,void* asset){++calls;target=self;Require(asset==oldMesh,"release probe changed asset argument");};
 originalProbeUnloadAssetAsync=[](void* self,void* asset)->void*{++calls;target=self;Require(asset==oldMesh,"release probe changed async asset argument");return assetRequest;};
 try{
  performProbe.ready=true;auto& watch=performProbe.watches[model];ProbeRememberResource(watch,oldMesh,"Attachment/Fixture");
  ProbeRememberResource(watch,oldMesh,"Attachment/Fixture");Require(watch.resources.size()==1,"probe duplicated the same attachment resource");
  {ProbeResourceRelease observation("fixture",bundle,true);Require(observation.before.size()==1&&observation.before[0].id==int(uintptr_t(oldMesh)),"probe failed to select a live native attachment resource");}
  {ProbeResourceRelease observation("fixture",bundle,false,newMesh);Require(observation.before.empty(),"exact asset release probe selected an unrelated resource");}
  calls=0;ProbeUnload(bundle,false);Require(calls==1&&target==bundle&&!destroy,"probe changed Unload(false) or called it twice");
  probePendingReleases.clear();auto result=ProbeUnloadAsync(bundle,true);Require(calls==2&&result==assetRequest&&destroy,"probe changed asynchronous unload arguments/result");
  ProbeUnloadAsset(bundle,oldMesh);Require(calls==3&&target==bundle,"probe changed asset unload receiver/call count");
  result=ProbeUnloadAssetAsync(bundle,oldMesh);Require(calls==4&&result==assetRequest&&probePendingReleases.size()==2,"probe lost actual asynchronous resource requests");
  done=0;TracePerformanceReleases();Require(probePendingReleases.size()==2&&calls==4,"completion observation dropped pending requests or initiated another unload");
  done=1;TracePerformanceReleases();Require(probePendingReleases.empty()&&calls==4,"completion observation initiated another unload or retained completed requests");
  il2cpp_runtime_invoke=[](void*,void*,void**,void**)->void*{throw std::runtime_error("fixture diagnostic read failure");};
  ProbeUnload(bundle,true);Require(calls==5&&destroy,"diagnostic read failure prevented native unload");
  ProbeUnloadAsset(bundle,oldMesh);Require(calls==6,"diagnostic read failure prevented native asset release");
  restore();
 }catch(...){restore();throw;}
}
#endif
void TextureIdentityRegression(){
 using namespace FullResourceReload;Reset();auto p=Prepare();auto plan=std::make_shared<EiemResourceReloadPlan::Plan>(*p->plan);
 plan->materials.at("material").slots.push_back({"_BaseMap",true,true,{"body",1024,1024,11}});
 plan->materials.at("material").slots.push_back({"_Unused",false,false,{}});
 identitySameMesh=true;textureValue=newTexture;auto expected=PrefabAssetIdentity(candidate,*plan);
 textureValue=oldTexture;auto stale=PrefabAssetIdentity(newRoot,*plan);
 Require(stale.at("renderer/0").first==expected.at("renderer/0").first&&stale!=expected,"same Mesh/name/texture dimensions concealed old Texture object");
 textureValue=newTexture;Require(PrefabAssetIdentity(newRoot,*plan)==expected,"candidate texture identity did not match live root");
 plan->composed=true;plan->parts.clear();plan->materials.clear();expected=PrefabAssetIdentity(candidate,*plan);
 textureValue=oldTexture;stale=PrefabAssetIdentity(newRoot,*plan);
 Require(stale.at("renderer/0").first==expected.at("renderer/0").first&&stale!=expected,"pristine restoration accepted old Texture on the candidate Mesh");
 // Preserve signed/zero IDs, null properties and full coverage of unmodified
 // materials even when no authored parts remain in the candidate.
 propertyIds={-7,0,314};propertyTextures={{-7,newTexture},{0,nullptr},{314,oldTexture}};
 expected=PrefabAssetIdentity(candidate,*plan);const auto& slots=expected.at("renderer/0").second;
 Require(slots.at("material/0/textureId/-7")==int(uintptr_t(newTexture))&&slots.at("material/0/textureId/0")==0&&slots.at("material/0/textureId/314")==int(uintptr_t(oldTexture)),"public Texture IDs lost signed/null/full property coverage");
 propertyTextures[314]=newTexture;Require(PrefabAssetIdentity(newRoot,*plan)!=expected,"unchanged-Mesh restoration missed a non-first Texture change");
 propertyIds.clear();Require(PrefabAssetIdentity(candidate,*plan).at("renderer/0").second.size()==1,"zero Texture properties dropped Shader identity");
 propertyIds={314,314};bool rejected=false;try{PrefabAssetIdentity(candidate,*plan);}catch(const std::exception&){rejected=true;}Require(rejected,"duplicate public Texture ID accepted");
 propertyIds={314};propertyElementWidth=8;rejected=false;try{PrefabAssetIdentity(candidate,*plan);}catch(const std::exception&){rejected=true;}Require(rejected,"wrong public property array element layout accepted");Reset();
}
void SharedMaterialIdentityRegression(){
 using namespace FullResourceReload;Reset();auto plan=Prepare()->plan;auto plain=*plan;plain.parts.clear();plain.materials.clear();
 struct Cleanup{~Cleanup(){identityRendererCopies=1;Reset();}}cleanup;
 identityRendererCopies=32;textureEnumerations=texturePropertyReads=0;propertyIds={314,0,-7};
 auto actual=PrefabAssetIdentity(candidate,plain);Require(actual.size()==32&&textureEnumerations==1&&texturePropertyReads==3,"shared Material identity repeated public Texture calls for every Renderer");
 auto expected=actual.begin()->second;for(const auto& row:actual)Require(row.second==expected,"shared Material memo lost a Renderer slot identity");
}
void MaterialBindingRegression(){
 // The game's stripped metadata retains the IDs array and GetTexture(int),
 // plus GetTexturePropertyNames(List<string>); the no-argument names overload
 // is absent. Exercise the same exact binding function used during Install.
 struct MethodRow {MInfo info{};const char* name;const char* result;const char* parameter;};
 static MethodRow rows[]={{ {},"GetTexturePropertyNameIDs","System.Int32[]",nullptr},
  {{},"GetTexture","UnityEngine.Texture","System.String"},
  {{},"GetTexture","UnityEngine.Texture","System.Int32"},
  {{},"GetTexturePropertyNames","System.Void","System.Collections.Generic.List<System.String>"}};
 for(auto& row:rows)row.info.mp=(void*)1;
 auto previous=std::make_tuple(il2cpp_class_get_methods,il2cpp_method_get_name,il2cpp_method_get_param_count,
  il2cpp_method_get_flags,il2cpp_method_get_return_type,il2cpp_method_get_param,il2cpp_type_get_name,il2cpp_class_get_type);
 auto restore=[&]{std::tie(il2cpp_class_get_methods,il2cpp_method_get_name,il2cpp_method_get_param_count,
  il2cpp_method_get_flags,il2cpp_method_get_return_type,il2cpp_method_get_param,il2cpp_type_get_name,il2cpp_class_get_type)=previous;};
 il2cpp_class_get_methods=[](void*,void** it)->void*{auto index=uintptr_t(*it);if(index==4)return nullptr;*it=(void*)(index+1);return &rows[index];};
 il2cpp_method_get_name=[](void* method)->const char*{return static_cast<MethodRow*>(method)->name;};
 il2cpp_method_get_param_count=[](void* method)->uint32_t{return static_cast<MethodRow*>(method)->parameter?1:0;};
 il2cpp_method_get_flags=[](void*,uint32_t*)->uint32_t{return 0x86;};
 il2cpp_method_get_return_type=[](void* method)->void*{return const_cast<char*>(static_cast<MethodRow*>(method)->result);};
 il2cpp_method_get_param=[](void* method,uint32_t)->void*{return const_cast<char*>(static_cast<MethodRow*>(method)->parameter);};
 il2cpp_type_get_name=[](void* type)->const char*{return static_cast<const char*>(type);};
 il2cpp_class_get_type=[](void*)->void*{return const_cast<char*>("UnityEngine.Material");};
 try{FullResourceReload::BindMaterialTextureProperties((void*)1);Require(FullResourceReload::api.textureIds==&rows[0]&&FullResourceReload::api.textureById==&rows[2],"Material exact binding chose a different parameter layout");}catch(...){restore();throw;}
 restore();Setup();
}
void UIEncryptedLoadRegression(){
 using namespace FullResourceReload;Reset();uiEncryptedOnly=true;uiEncryptions=0;uiPlainCode=nullptr;
 // The actual game LuaDLL loadbuffer decrypts every long script. A plaintext
 // DoString produces a decryption error and a null result before any mutation.
 auto code=Ref::Make(il2cpp_string_new(UIPageFactorySource),false);void* args[]={code.Get()};
 Require(!Call(api.uiLuaDo,uiLuaManager,args),"fixture did not reproduce plaintext decryption failure");
 try{
  auto page=CaptureUIPage(uiLoader,oldRoot);Require(page.Get()==uiPage&&uiEncryptions==1,"UI page factory was not encoded through the game's cipher");
  Require(CaptureUIPage(uiLoader,oldRoot).Get()==uiPage&&uiEncryptions==1,"cached page factory was needlessly reencoded");
  uiPageFactory={};uiEncodingMismatch=true;bool refused=false;try{CaptureUIPage(uiLoader,oldRoot);}catch(const std::exception&){refused=true;}
  Require(refused&&!uiPageFactory.Get()&&uiRoot==oldRoot&&uiPageBinds==0,"mismatched encoded adapter was executed or changed the page");
 }catch(...){uiEncryptedOnly=uiEncodingMismatch=false;Reset();throw;}
 uiEncryptedOnly=uiEncodingMismatch=false;Reset();
}
void UIPageApiBindingRegression(){
 // Real LuaManager metadata exposes static get_instance, but DoString is an
 // instance method (0x1e6). A direct fixture API handle missed this contract.
 void *managerClass=(void*)0x2060,*functionClass=(void*)0x2061,*arrayClass=(void*)0x2062,*cipherClass=(void*)0x2063,*cryptoClass=(void*)0x2064,*stringClass=(void*)0x2065,*exceptionClass=(void*)0x2066;
 struct MethodRow {MInfo info{};void* owner;const char* name;const char* result;std::vector<const char*> parameters;uint32_t flags;};
 static MethodRow rows[]={{{},managerClass,"get_instance","Beyond.Lua.LuaManager",{},0x896},
  {{},managerClass,"DoString","System.Object[]",{"System.String"},0x1e6},
  {{},functionClass,"Call","System.Object[]",{"System.Object[]"},0x86},
  {{},arrayClass,"SetValue","System.Void",{"System.Object","System.Int32"},0x86},
  {{},cipherClass,"GetKey","System.String",{},0x91},
  {{},cryptoClass,"EncryptToBase64String","System.String",{"System.String","System.String"},0x96},
  {{},cipherClass,"DecryptLuaString","System.String",{"System.String"},0x96},
  {{},stringClass,"Equals","System.Boolean",{"System.String","System.String"},0x96},
  {{},exceptionClass,"get_Message","System.String",{},0x1c6}};
 for(auto& row:rows)row.info.mp=(void*)1;
 auto previous=std::make_tuple(il2cpp_class_get_methods,il2cpp_method_get_name,il2cpp_method_get_param_count,
  il2cpp_method_get_flags,il2cpp_method_get_return_type,il2cpp_method_get_param,il2cpp_type_get_name,il2cpp_class_get_type);
 auto restore=[&]{std::tie(il2cpp_class_get_methods,il2cpp_method_get_name,il2cpp_method_get_param_count,
  il2cpp_method_get_flags,il2cpp_method_get_return_type,il2cpp_method_get_param,il2cpp_type_get_name,il2cpp_class_get_type)=previous;};
 il2cpp_class_get_methods=[](void* klass,void** it)->void*{for(auto index=uintptr_t(*it);index<std::size(rows);++index){*it=(void*)(index+1);if(rows[index].owner==klass)return &rows[index];}return nullptr;};
 il2cpp_method_get_name=[](void* method)->const char*{return static_cast<MethodRow*>(method)->name;};
 il2cpp_method_get_param_count=[](void* method)->uint32_t{return uint32_t(static_cast<MethodRow*>(method)->parameters.size());};
 il2cpp_method_get_flags=[](void* method,uint32_t*)->uint32_t{return static_cast<MethodRow*>(method)->flags;};
 il2cpp_method_get_return_type=[](void* method)->void*{return const_cast<char*>(static_cast<MethodRow*>(method)->result);};
 il2cpp_method_get_param=[](void* method,uint32_t index)->void*{return const_cast<char*>(static_cast<MethodRow*>(method)->parameters.at(index));};
 il2cpp_type_get_name=[](void* type)->const char*{return static_cast<const char*>(type);};
 il2cpp_class_get_type=[](void*)->void*{return const_cast<char*>("Beyond.Lua.LuaManager");};
 try{
  Require(!Exact(managerClass,"DoString",{"System.String"},"System.Object[]",true),"fixture accepted an invented static DoString");
  FullResourceReload::BindUIPageApi(managerClass,functionClass,arrayClass,uiObjectClass,exceptionClass);
  Require(FullResourceReload::api.uiLuaInstance==&rows[0]&&FullResourceReload::api.uiLuaDo==&rows[1]&&FullResourceReload::api.uiLuaCall==&rows[2]&&FullResourceReload::api.uiArraySet==&rows[3]&&FullResourceReload::api.uiLuaExceptionMessage==&rows[8],"UI page binding did not use the actual manager instance and signatures");
  FullResourceReload::BindUIPageCodec(cipherClass,cryptoClass,stringClass);
  Require(FullResourceReload::api.uiLuaKey==&rows[4]&&FullResourceReload::api.uiLuaEncode==&rows[5]&&FullResourceReload::api.uiLuaDecode==&rows[6]&&FullResourceReload::api.uiLuaCodeEquals==&rows[7],"UI encoding bound a different live-game codec layout");
 }catch(...){restore();throw;}
 restore();Setup();
}
void UILuaExceptionRegression(){
 using namespace FullResourceReload;Reset();uiLuaRaises=true;bool refused=false;
 try{CaptureUIPage(uiLoader,oldRoot);}catch(const std::exception& e){refused=true;Require(std::string(e.what()).find("HyperLua undeclared panel member: go")!=std::string::npos,"UI Lua exception lost the game's actual error message");}
 uiLuaRaises=false;Require(refused&&uiRoot==oldRoot&&!uiPageBinds&&!uiUnloads,"UI Lua error changed the displayed character");Reset();
}
void EnumRegression(){
 struct Case{const char* type;int width;uint64_t bits;};
 static Case current;
 for(const auto& item:std::vector<Case>{{"System.Byte",1,0x80},{"System.SByte",1,0xFE},{"System.UInt16",2,0xBEEF},{"System.Int16",2,0xFFEF},{"System.Int32",4,0xFFFFFFFF},{"System.UInt32",4,0xF0000001},{"System.Int64",8,0xF123456789ABCDEF},{"System.UInt64",8,0xFEDCBA9876543210}}){
  current=item;
  il2cpp_class_value_size=[](void*,uint32_t* alignment)->int32_t{*alignment=unsigned(current.width);return current.width;};
  il2cpp_class_get_fields=[](void*,void** iterator)->void*{auto i=uintptr_t(*iterator);if(i==2)return nullptr;*iterator=(void*)(i+1);return (void*)(i+1);};
  il2cpp_class_get_type=[](void*)->void*{return (void*)2;};
  il2cpp_field_get_type=[](void* field)->void*{return field;};
  il2cpp_field_get_name=[](void* field){return field==(void*)1?"value__":"Main";};
  il2cpp_field_get_flags=[](void* field){return field==(void*)1?0:0x50;};
  il2cpp_type_get_name=[](void* type){return type==(void*)1?current.type:"Beyond.Resource.RootCategory";};
  il2cpp_field_static_get_value=[](void*,void* destination){memcpy(destination,&current.bits,current.width);};
  auto value=FullResourceReload::Enum((void*)0x3000,"Main");uint64_t bits=0;memcpy(&bits,&value,current.width);
  Require(bits==current.bits&&value.width==size_t(current.width),"enum argument literal bytes truncated or sign extended");
  Require(value.Data()==&value.bits,"enum managed argument points to descriptor instead of underlying value");
 }
 auto rejects=[&](const char* literal){bool refused=false;try{FullResourceReload::Enum((void*)0x3000,literal);}catch(const std::exception&){refused=true;}Require(refused,"malformed enum accepted");};
 current={"System.Byte",4,0};rejects("Main");
 current={"System.Single",4,0};rejects("Main");
 current={"System.UInt32",4,0};rejects("MissingLiteral");
 Setup();
}
void BonePathRegression(){
 EiemResourceReloadPlan::Part part{"bone-test","marker","material",2,{"Root/Bip001","Root/Bip001/Left/Bone","Root/Bip001/Right/Bone"},{}};
 std::vector<void*> ordered={bip,leftBone,rightBone};
 FullResourceReload::BoneHierarchy hierarchy(newRoot);hierarchy.Verify(newRenderer,ordered,bip,part);
 auto refused=[&](const std::vector<void*>& palette,void* root){bool rejected=false;try{FullResourceReload::BoneHierarchy test(newRoot);test.Verify(newRenderer,palette,root,part);}catch(const std::exception&){rejected=true;}Require(rejected,"invalid full bone path/pointer mapping accepted");};
 refused({bip,rightBone,leftBone},bip); // Same leaf names, wrong per-Mesh slot order.
 refused({bip,leftBone,leftBone},bip); // Duplicate native pointer.
 hierarchy.Verify(newRenderer,ordered,bone,part); // Unity allows an unweighted root outside the palette.
 refused(ordered,foreignRoot); // The root must still belong to this exact prefab.
 transformParents[right]=foreignRoot;refused(ordered,bip); // Foreign instance/hierarchy.
 transformParents[right]=leftBone;transformParents[left]=right;refused(ordered,bip); // Cycle.
 Reset();
}
void BindWorld(){
 RuntimeShapes::Bound binding;binding.renderer=RuntimeShapes::Ref::Make(oldRenderer,true);binding.mesh=RuntimeShapes::Ref::Make(oldMesh,true);binding.marker="marker";
 binding.modelReady=true;
 RuntimeShapes::bound[oldRenderer]=std::move(binding);RuntimeShapes::boundCount=1;
}
void RecordPart(bool world=true){
 auto previous=completePartLoading;completePartLoading=false;callbackTarget=world?model:instance;
 FullResourceReload::PartLoading(mainPart,configBox,loadCallback,nullptr);FullResourceReload::PartFinished(mainPart,nullptr);
 completePartLoading=previous;
}
void OwnershipRejectionDetailsRegression(){
 using namespace FullResourceReload;Reset();BindWorld();RecordPart(false);rendererInside=false;
 auto a=MakeAttempt();a.owners.clear();std::string reason;
 try{DiscoverOwners(a);}catch(const std::exception& e){reason=e.what();}
 Require(reason.find("live Renderer has no recorded game model-part lifecycle")!=std::string::npos&&
         reason.find("rendererId=")!=std::string::npos&&reason.find("marker=marker")!=std::string::npos&&
         reason.find("modelReady=1")!=std::string::npos&&reason.find("ancestor=")!=std::string::npos&&
         reason.find("ownershipDescriptionUnavailable=")==std::string::npos,
         "unowned Renderer rejection omitted instance, part or hierarchy identity: "+reason);
 Require(!removeCalls&&!loadCalls&&!sceneQueries&&generation==2&&currentRoot==oldRoot,
         "ownership diagnostics mutated the live model or scanned scene Renderers");
 Reset();
}
void ProvisionalRendererOwnershipRegression(){
 using namespace FullResourceReload;Reset();
 RuntimeShapes::enabled=true;RuntimeShapes::packageGeneration=RuntimeShapes::checkedGeneration=generation.load();
 RuntimeShapes::specs.at("marker").vertices=2;
 struct Cleanup {~Cleanup(){RuntimeShapes::enabled=false;Reset();}}cleanup;
 BindWorld();RecordPart();
 // Material-controller initialization also sees preloaded proxy/pool roots.
 // It registers a provisional binding; only a model completion activates it.
 RuntimeShapes::RegisterRenderer(unrelatedRenderer,oldMesh,false);
 Require(RuntimeShapes::bound.count(unrelatedRenderer)&&!RuntimeShapes::bound.at(unrelatedRenderer).modelReady,
         "material preload did not produce a provisional Renderer binding");
 auto a=MakeAttempt();a.owners.clear();DiscoverOwners(a);
 Require(a.owners.size()==1&&!removeCalls&&!sceneQueries,
         "provisional proxy binding blocked the actual model owner or became an owner");
 // A completed instance outside every captured lifecycle still must reject.
 RuntimeShapes::RegisterRenderer(unrelatedRenderer,oldMesh,true);
 auto completed=MakeAttempt();completed.owners.clear();std::string reason;
 try{DiscoverOwners(completed);}catch(const std::exception& e){reason=e.what();}
 Require(reason.find("live Renderer has no recorded game model-part lifecycle")!=std::string::npos&&
         reason.find("modelReady=1")!=std::string::npos&&!removeCalls&&generation==2,
         "completed unowned Renderer was silently excluded from F10 coverage");
 // Recreate the real preloaded state and commit the captured world normally.
 RuntimeShapes::bound.erase(unrelatedRenderer);RuntimeShapes::RegisterRenderer(unrelatedRenderer,oldMesh,false);
 a.prepared->controls.specs=RuntimeShapes::specs;recordPartFinished=true;Rebuild(a);
 Require(a.phase==Phase::Passed&&generation==3&&animationRoot==currentRoot&&
         !RuntimeShapes::bound.count(unrelatedRenderer)&&RuntimeShapes::bound.count(newRenderer)&&!sceneQueries,
         "F10 retained preloaded proxy bindings or skipped the model/animation rebuild");
 Reset();
}
void SequentialWorldRegression(){
 using namespace FullResourceReload;Reset();characterAnimation=true;BindWorld();RecordPart();recordPartFinished=true;sceneRenderers={oldRenderer};
 auto originalNewRoot=newRoot;
 struct Cleanup {void* root;~Cleanup(){newRoot=root;Reset();}}cleanup{originalNewRoot};
 for(unsigned repeat=0;repeat<8;++repeat){
  performActive=performPropAlive=true;unrelatedPerformActive=true;
  auto a=MakeAttempt();a.owners.clear();a.prepared->base=generation.load();DiscoverOwners(a);Require(!sceneQueries,"world reload queried scene Renderers");
  Require(a.owners.size()==1,"consecutive F10 lost the live model part");
  if(repeat)newRoot=(void*)(uintptr_t(0x1005)+repeat);
  Rebuild(a);
  Require(a.phase==Phase::Passed&&generation==3+repeat,"consecutive F10 did not commit");
  Require(performStops==repeat+1&&!performActive&&!stalePerformProp&&unrelatedPerformActive,"consecutive F10 retained a retired standby prop or stopped another entity");
  Require(performIdleHeld&&performDashHeld&&performIdlePreloads==repeat+1&&performDashPreloads==repeat+1,"consecutive F10 left native performance preloads cleared or accumulated duplicate preload calls");
  Require(animationRoot==currentRoot&&animationRebinds==repeat+1,
          "consecutive F10 committed a world model as a display part and left animation bound to the old root (T pose)");
  Require(!a.owners.front().viewPart&&followCalls==repeat+1&&weaponReloads==repeat+1&&weaponRemounts==repeat+1&&weaponRequestMountRoot==currentRoot,
          "consecutive F10 lost the world's native consumer lifecycle");
  // The game replaces its helper, whose entity link is absent after the
  // primitive reload. Keep the new root/part/animation exactly as committed.
  hasEntity=false;sceneRenderers={newRenderer};
 }
}
void PartOwnerRegression(){
 using namespace FullResourceReload;Reset();completePartLoading=false;hasEntity=false;
 PartLoading(mainPart,configBox,loadCallback,nullptr);
 {auto a=MakeAttempt();a.owners.clear();bool refused=false;try{DiscoverOwners(a);}catch(const std::exception&){refused=true;}
  Require(refused&&!removeCalls&&liveParts.count(mainPart),"F10 accepted a matching in-flight model that could finish from the old prefab after commit");}
 modelPath="assets/unmodified-character.prefab";
 {auto a=MakeAttempt();a.owners.clear();DiscoverOwners(a);Require(a.owners.empty()&&liveParts.count(mainPart),"unrelated asynchronous loading blocked the candidate or lost its owner");}
 modelPath="assets/model.prefab";
 // Completion occurs after the game has cleared the callback, so querying
 // its Target here would not be a reliable source of ownership.
 callbackTarget=nullptr;PartFinished(mainPart,nullptr);
 {auto a=MakeAttempt();a.owners.clear();DiscoverOwners(a);Require(a.owners.size()==1&&!a.owners.front().viewPart&&a.owners.front().animation.Get()==animation,"completed world part did not retain its load callback owner");}
 auto ownerHandle=*liveParts.at(mainPart).model.handle;handles[ownerHandle]=nullptr;
 {auto a=MakeAttempt();a.owners.clear();bool refused=false;try{DiscoverOwners(a);}catch(const std::exception&){refused=true;}
  Require(refused&&!removeCalls,"retired world owner was reclassified as a display part");}
 handles[ownerHandle]=model;hasPart=false;
 {auto a=MakeAttempt();a.owners.clear();bool refused=false;try{DiscoverOwners(a);}catch(const std::exception&){refused=true;}
  Require(refused&&!removeCalls,"recorded callback bypassed current main-part ownership validation");}
 Reset();hasEntity=false;callbackTarget=instance;PartLoading(mainPart,configBox,loadCallback,nullptr);
 {auto a=MakeAttempt();a.owners.clear();DiscoverOwners(a);Require(a.owners.size()==1&&a.owners.front().viewPart&&!a.owners.front().animation.Get(),"ordinary display callback was treated as a world model");}
 Reset();PartConfigured(mainPart,configBox,nullptr);PartFinished(mainPart,nullptr);
 {auto a=MakeAttempt();a.owners.clear();DiscoverOwners(a);Require(a.owners.size()==1&&a.owners.front().viewPart&&!a.owners.front().animation.Get(),"direct SetupData display lifecycle was not recorded");}
 Reset();
}
void SynchronousOwnerRegression(){
 using namespace FullResourceReload;Reset();hasEntity=false;
 auto originalNewRoot=newRoot;
 struct Cleanup {void* root;~Cleanup(){newRoot=root;Reset();}}cleanup{originalNewRoot};
 // Real BaseModelComponent.InitSelf/CreateMainPart -> AddPart -> SetupData,
 // followed by SyncInit -> StartSyncLoad. This path has no LoadModel delegate.
 PartAdded(model,mainPart,nullptr);PartConfigured(mainPart,configBox,nullptr);PartFinished(mainPart,nullptr);
 auto a=MakeAttempt();a.owners.clear();DiscoverOwners(a);
 Require(a.owners.size()==1&&!a.owners.front().viewPart&&a.owners.front().animation.Get()==animation,
         "synchronous world creation was classified as display and skipped animation rebind (T pose)");
 recordPartFinished=true;Rebuild(a);
 Require(a.phase==Phase::Passed&&animationRebinds==1&&animationRoot==currentRoot,
         "F10 left the synchronous world's animator/blackboard on the retired model");
 // A later configuration of the same attached main part must preserve its
 // authoritative ownership, but a directly configured display remains display.
 PartConfigured(mainPart,configBox,nullptr);PartFinished(mainPart,nullptr);
 a=MakeAttempt();a.prepared->base=generation.load();a.owners.clear();DiscoverOwners(a);newRoot=(void*)0x1005;Rebuild(a);
 Require(a.phase==Phase::Passed&&animationRebinds==2&&animationRoot==currentRoot,
         "second F10 lost synchronous main-part ownership");Reset();
}
void LoadReleaseOwnershipRegression(){
 using namespace FullResourceReload;
 auto saved=originalPartLoading;auto initialNewRoot=newRoot;
 struct Cleanup {PartLoadingFn saved;void* root;~Cleanup(){originalPartLoading=saved;newRoot=root;Reset();}}cleanup{saved,initialNewRoot};
 // The real LoadModel calls virtual ReleaseModel before assigning the new
 // config/callback and entering _DoLoad. SetupData alone does not release.
 for(bool world:{false,true})for(bool synchronous:{false,true}){
  newRoot=initialNewRoot;Reset();callbackTarget=world?model:instance;
  originalPartLoading=[ ](void* self,void*,void*,void*){
   PartReleased(self,nullptr);
   if(completePartLoading){currentRoot=NativeCreate(source);PartFinished(self,nullptr);}
  };
  completePartLoading=synchronous;PartLoading(mainPart,configBox,loadCallback,nullptr);
  if(!synchronous){
   Require(liveParts.count(mainPart)&&liveParts.at(mainPart).ownerRecorded&&!liveParts.at(mainPart).root.handle,
           "LoadModel's cleanup erased its pending ownership record");
   auto pending=MakeAttempt();pending.owners.clear();bool refused=false;try{DiscoverOwners(pending);}catch(const std::exception&){refused=true;}
   Require(refused&&!removeCalls,"F10 accepted a still-loading replacement after ReleaseModel");
   callbackTarget=nullptr;currentRoot=NativeCreate(source);PartFinished(mainPart,nullptr);
  }
  animationRoot=currentRoot;
  auto a=MakeAttempt();a.owners.clear();DiscoverOwners(a);
  Require(a.owners.size()==1&&a.owners.front().viewPart!=world,
          "LoadModel -> ReleaseModel -> completion lost world/display ownership");
  Require(!world||a.owners.front().animation.Get()==animation,"world replacement skipped animation capture");
  callbackTarget=world?model:instance;completePartLoading=true;recordPartFinished=true;
  Rebuild(a);
  Require(a.phase==Phase::Passed&&generation==3&&(!world||animationRebinds==1&&animationRoot==currentRoot),
          "first F10 after LoadModel cleanup failed or left the world animation on its previous root");
  newRoot=(void*)0x1005;a=MakeAttempt();a.prepared->base=generation.load();a.owners.clear();DiscoverOwners(a);Rebuild(a);
  Require(a.phase==Phase::Passed&&generation==4&&(!world||animationRebinds==2&&animationRoot==currentRoot),
          "second F10 after LoadModel cleanup lost ownership/animation");
  PartReleased(mainPart,nullptr);
  Require(!liveParts.count(mainPart),"standalone ReleaseModel retained an inactive ownership record");
 }
}
void InternalMainModelOwnershipRegression(){
 using namespace FullResourceReload;
 auto saved=originalMainModelInternal;auto initialNewRoot=newRoot;
 struct Cleanup {MainModelInternalFn saved;void* root;~Cleanup(){originalMainModelInternal=saved;newRoot=root;Reset();}}cleanup{saved,initialNewRoot};
 // The current game inlines release/config/load inside this component method.
 // It can also create the main part after entry. Neither path enters LoadModel.
 originalMainModelInternal=[](void* self,bool synchronous,void* callback,void* info){
  Require(self==model&&synchronous==completePartLoading&&callback==loadCallback&&info==(void*)0xDC02,
          "internal model load receiver, callback or MethodInfo differs");
  if(!hasPart){hasPart=true;PartAdded(self,mainPart,nullptr);}
  PartReleased(mainPart,nullptr);
  if(completePartLoading){currentRoot=NativeCreate(source);PartFinished(mainPart,nullptr);}
 };
 for(bool existing:{false,true})for(bool synchronous:{false,true}){
  newRoot=initialNewRoot;Reset();hasPart=existing;
  // The internal callback is an ordinary Action, not a part-owner delegate.
  callbackTarget=unrelatedModel;completePartLoading=synchronous;
  MainModelInternal(model,synchronous,loadCallback,(void*)0xDC02);
  Require(liveParts.count(mainPart)&&liveParts.at(mainPart).ownerRecorded&&liveParts.at(mainPart).model.Get()==model,
          "inline main-model release erased or misassigned its new/existing part ownership");
  if(!synchronous){
   auto pending=MakeAttempt();pending.owners.clear();bool refused=false;try{DiscoverOwners(pending);}catch(const std::exception&){refused=true;}
   Require(refused&&!removeCalls,"F10 accepted an unfinished internal main-model load");
   currentRoot=NativeCreate(source);PartFinished(mainPart,nullptr);
  }
  animationRoot=currentRoot;
  auto a=MakeAttempt();a.owners.clear();DiscoverOwners(a);
  Require(a.owners.size()==1&&!a.owners.front().viewPart&&a.owners.front().animation.Get()==animation,
          "internal main-model completion became a display owner");
  internalMainModelLoad=true;completePartLoading=true;
  for(unsigned repeat=0;repeat<3;++repeat){
   if(repeat)newRoot=(void*)(uintptr_t(initialNewRoot)+0x20+repeat);
   a=MakeAttempt();a.prepared->base=generation.load();a.owners.clear();DiscoverOwners(a);Rebuild(a);
   Require(a.phase==Phase::Passed&&generation==3+repeat&&liveParts.count(mainPart)&&
           liveParts.at(mainPart).ownerRecorded&&liveParts.at(mainPart).model.Get()==model&&
           liveParts.at(mainPart).root.Get()==currentRoot&&animationRebinds==repeat+1&&animationRoot==currentRoot,
           "consecutive F10 internal rebuild lost owner registration or animation");
  }
  PartReleased(mainPart,nullptr);
  Require(!liveParts.count(mainPart),"standalone release retained internal load ownership");
 }
 Reset();static unsigned calls=0;calls=0;
 originalMainModelInternal=[](void*,bool,void*,void*){++calls;throw std::runtime_error("fixture original internal load failed");};
 bool threw=false;try{MainModelInternal(model,true,loadCallback,(void*)0xDC02);}catch(const std::exception& e){threw=std::string(e.what())=="fixture original internal load failed";}
 Require(threw&&calls==1,"internal lifecycle observer retried or swallowed an original game error");
 Require(!MainModelLoadScope::current&&!PartLoadScope::current,"failed internal load retained a thread-local ownership scope");
}
void BoneVerificationCostRegression(){
 using namespace FullResourceReload;Reset();auto p=Prepare();BoneHierarchy hierarchy(oldRoot);
 hierarchy.Verify(oldRenderer,{bone},bone,p->plan->parts.at("marker"));
 auto baseline=aliveCalls;auto clock=NativeBundle::Clock();
 for(unsigned i=0;i<256;++i)hierarchy.Verify(oldRenderer,{bone},bone,p->plan->parts.at("marker"));
 auto calls=aliveCalls-baseline;
 std::cout<<"Bone hierarchy repeated verification: aliveCalls="<<calls<<" ms="<<NativeBundle::Ms(clock)<<'\n';
 Require(calls==0,"unchanged prefab bones repeatedly invoke native liveness checks per Renderer/slot/ancestor");Reset();
}
void AuxiliaryHelperRegression(){
 using namespace FullResourceReload;
 for(bool vanilla:{false,true}){
  Reset();BindWorld();sceneRenderers={auxiliaryRenderer,oldRenderer};
  RecordPart();if(vanilla)RuntimeShapes::bound.clear();
  auto a=MakeAttempt();a.owners.clear();DiscoverOwners(a);
  Require(!sceneQueries,"model ownership discovery still scans scene Renderers");
  Require(a.owners.size()==1&&!a.owners.front().viewPart&&a.owners.front().component.Get()==model,
          "same-entity auxiliary helper prevented exact main-model ownership discovery");
  Rebuild(a);Require(a.phase==Phase::Passed&&animationRoot==currentRoot&&animationRebinds==1,
          "same-entity auxiliary helper prevented F10 animated commit");
 }
 Reset();BindWorld();sceneRenderers={auxiliaryRenderer};PartFinished(mainPart,nullptr);
 {auto a=MakeAttempt();a.owners.clear();bool refused=false;try{DiscoverOwners(a);}catch(const std::exception&){refused=true;}
  Require(refused&&!removeCalls&&!sceneQueries,"completion without a load owner was silently treated as a display model");}
 Reset();
}
void OtherCharacterOwnerRegression(){
 // This case records two vanilla owners before either has authored controls.
 // Do not inherit RuntimeShapes enablement from an earlier frame scenario.
 const auto controlsEnabled=RuntimeShapes::enabled.load();RuntimeShapes::enabled=false;
 struct RestoreControls {bool value;~RestoreControls(){RuntimeShapes::enabled=value;}} restore{controlsEnabled};
 using namespace FullResourceReload;Reset();RecordPart();completePartLoading=false;callbackTarget=unrelatedModel;
 PartLoading(unrelatedPart,unrelatedConfig,loadCallback,nullptr);PartFinished(unrelatedPart,nullptr);
 auto capture=[&](const std::vector<std::string>& paths){
  auto a=MakeAttempt();a.owners.clear();auto plan=std::make_shared<Plan>(*a.prepared->plan);plan->roots.clear();
  for(const auto& path:paths)plan->roots.push_back({path,0,{{"marker",1}}});a.prepared->plan=plan;
  DiscoverOwners(a);Require(!sceneQueries,"adding another character Mod triggered Renderer discovery");
  std::set<void*> owners;for(const auto& owner:a.owners){Require(!owner.viewPart,"other character world was classified as display");owners.insert(owner.component.Get());}
  return owners;
 };
 Require(capture({"assets/model.prefab"})==std::set<void*>{model},"unmodified character was captured outside candidate roots");
 // Both characters were recorded before the second character had any Mod.
 // Adding/removing authors changes the candidate roots, not the registry.
 Require(capture({"assets/model.prefab","assets/unmodified-character.prefab"})==std::set<void*>{model,unrelatedModel},"new other-character Mod lost its already loaded vanilla owner");
 Require(capture({"assets/unmodified-character.prefab"})==std::set<void*>{unrelatedModel},"only-other-character candidate incorrectly depended on the initial Mod");
 Require(capture({}).empty(),"unmatched character root was captured");
 Reset();
}
void ModelControlRegistrationRegression(){
 using namespace FullResourceReload;Reset();
 RuntimeShapes::enabled=true;RuntimeShapes::packageGeneration=RuntimeShapes::checkedGeneration=generation.load();
 RuntimeControls::Spec spec;spec.marker="marker";spec.vertices=2;RuntimeControls::specs[spec.marker]=spec;
 struct Cleanup {~Cleanup(){RuntimeShapes::enabled=false;Reset();}}cleanup;
 PartConfigured(mainPart,configBox,nullptr);PartFinished(mainPart,nullptr);
 Require(RuntimeShapes::bound.count(oldRenderer)&&!sceneQueries,"model completion did not register controls without scene discovery");
 auto a=MakeAttempt();a.prepared->controls.specs.emplace(spec.marker,spec);recordPartFinished=true;
 Rebuild(a);
 Require(a.phase==Phase::Passed&&RuntimeShapes::bound.size()==1&&RuntimeShapes::bound.count(newRenderer)&&!sceneQueries,
         "F10 discarded new model controls until periodic scene discovery");
 RuntimeShapes::bound.clear();controlRenderers[newRoot]={};RuntimeShapes::RegisterModel(newRoot);
 Require(RuntimeShapes::bound.empty(),"empty model registered a Renderer from another instance");
 controlRenderers[newRoot]={newRenderer,auxiliaryRenderer,unrelatedRenderer};RuntimeShapes::RegisterModel(newRoot);
 Require(RuntimeShapes::bound.size()==3&&!sceneQueries,"new model children were limited to the old Renderer count");
 Reset();RuntimeControls::specs[spec.marker]=spec;RuntimeShapes::packageGeneration=RuntimeShapes::checkedGeneration=generation.load();
 RecordPart();a=MakeAttempt();a.prepared->controls.specs.emplace(spec.marker,spec);recordPartFinished=true;rejectVertex=true;
 bool refused=false;try{Rebuild(a);}catch(const std::exception&){refused=true;}
 Require(refused&&generation==2&&currentRoot==restoredRoot&&RuntimeShapes::bound.count(oldRenderer)&&!RuntimeShapes::registrationPaused,
         "failed F10 did not restore the old model control registration");
}
void StoryCloneControlRegression(bool staticMesh=false,bool sharedInput=false,bool getterFirst=true,bool renewToken=false){
 using namespace FullResourceReload;namespace D=DemandLoadingProbe;Reset();
 auto oldVariables=RuntimeShapes::variables;auto oldSetter=RuntimeShapes::originalEnabledSetter;auto oldEnabled=D::enabled.load();auto oldProofs=D::nativeProofs.load();
 auto oldBundles=D::bundles;auto oldApi=api;auto oldAsync=originalInstantiateAsync;
 auto nativeApi=NativeBundle::api;auto allocate=il2cpp_object_new;auto callbacksReady=NativeBundle::viewCallbacksReady;
 struct Cleanup{decltype(oldVariables) variables;decltype(oldSetter) setter;bool enabled;decltype(oldProofs) proofs;decltype(oldBundles) bundles;decltype(oldApi) fullApi;decltype(oldAsync) async;
  NativeBundle::Api nativeApi;decltype(allocate) allocateFunction;bool callbacksReady;
  ~Cleanup(){RuntimeShapes::enabled=false;RuntimeShapes::variables=std::move(variables);RuntimeShapes::originalEnabledSetter=setter;D::enabled=enabled;D::nativeProofs=proofs;D::bundles=std::move(bundles);api=fullApi;originalInstantiateAsync=async;staticRenderers=false;
   NativeBundle::memoryRequests.erase(createRequest);NativeBundle::memoryBundles.erase(bundle);D::requests.erase(createRequest);D::requests.erase(assetRequest);D::registry.RetireScope(0xFFE1);
   NativeBundle::api=nativeApi;il2cpp_object_new=allocateFunction;NativeBundle::viewCallbacksReady=callbacksReady;Reset();}
 }cleanup{oldVariables,oldSetter,oldEnabled,oldProofs,oldBundles,oldApi,oldAsync,nativeApi,allocate,callbacksReady};
 RuntimeShapes::enabled=true;D::enabled=true;D::nativeProofs=128;
 RuntimeShapes::packageGeneration=RuntimeShapes::checkedGeneration=generation.load();RuntimeShapes::api.getEnabled=(void*)110;staticEnabled=1;
 staticRenderers=staticMesh;RuntimeShapes::api.getComponent=(void*)107;RuntimeShapes::api.filterMesh=(void*)108;RuntimeShapes::api.filterType=(void*)109;
 auto& spec=RuntimeControls::specs.at("marker");spec.package="story-test";spec.part="sleeve";spec.vertices=2;
 spec.visible=EiemExpression::Make();spec.visible->op=EiemExpression::Variable;spec.visible->variable="shown";
 RuntimeShapes::variables[spec.package]["shown"]=0;
 RuntimeShapes::originalEnabledSetter=[](void* renderer,bool value){Require(renderer==newRenderer,"source Prefab or unrelated Renderer visibility was changed");staticEnabled=value;};
 controlRenderers[source]={oldRenderer};controlRenderers[restoredRoot]={newRenderer};
 auto record=D::registry.ObserveCandidate(0xFFE1,0xFFE2,"main/story.ab",D::Q::Candidate::Yes);
 if(sharedInput){
  auto manifest=std::make_shared<D::Manifest>();manifest->serial=record.scope;
  D::DependencyGroup group;group.manifest=manifest;group.shared=std::make_shared<D::SharedScope>(manifest);group.keys={record.bundle};
  auto bytes=std::make_shared<const Bytes>(Bytes{1,2,3,4});
  group.prepared.emplace(record.token,std::make_shared<const EiemInputSpanView::View>(
    std::vector<EiemInputSpanView::Span>{{EiemInputSpanView::literalSource,0,bytes->size(),bytes}},
    std::vector<size_t>{},EiemInputSpanView::ReadRange{}));
  auto input=group.VersionedRoot(record.bundle,record);
  if(renewToken){
   D::registry.Retire(record.scope,record.bundle);
   auto renewed=D::registry.ObserveCandidate(record.scope,record.bundle,record.name,record.candidate);
   Require(renewed.token&&renewed.token!=record.token,"story fixture did not renew its source identity");
  }
  NativeBundle::api.byteClass=byteClass;NativeBundle::api.streamClass=(void*)0xBA11;
  NativeBundle::api.streamCtor=(void*)88;NativeBundle::viewCallbacksReady=true;
  NativeBundle::api.streamIcall=[](void*,uint32_t,uint32_t){return bundle;};
  NativeBundle::api.streamAsyncIcall=[](void*,uint32_t,uint32_t){return createRequest;};
  il2cpp_object_new=[](void*)->void*{auto object=std::make_unique<Bytes>(8);auto p=object->data();storage.push_back(std::move(object));return p;};
  // Exercise a synchronous Bundle/Prefab and the asynchronous getter path.
  auto result=D::SubmitSharedInput(input,0,staticMesh,"story-test");
  Require(result==(staticMesh?createRequest:bundle),"story fixture did not load its versioned root Bundle");
  if(staticMesh){
   if(getterFirst)D::Completed(createRequest,bundle);
   else NativeBundle::CompleteMemory(createRequest,bundle);
   D::AssetSubmitted(bundle,assetRequest,true);D::AssetCompleted(assetRequest,source);
   if(getterFirst)NativeBundle::CompleteMemory(createRequest,bundle);
  }else D::AssetSubmitted(bundle,source,false);
 }else{
  D::bundles[bundle]={RuntimeShapes::Ref::Make(bundle,true),record.token};D::AssetSubmitted(bundle,source,false);
 }
 Require(RuntimeShapes::bound.empty()&&staticEnabled,"observing a Prefab filtered its shared template before instantiation");
 auto result=Clone(source);
 Require(result==restoredRoot&&RuntimeShapes::bound.count(newRenderer)&&RuntimeShapes::bound.at(newRenderer).modelReady&&!staticEnabled,
  sharedInput?"Timeline clone from a versioned Bundle displayed all parts instead of inheriting the current Mod switch":
    "Timeline clone without world/UI model callbacks did not inherit the current Mod switch");
 RuntimeShapes::variables[spec.package]["shown"]=1;RuntimeControls::Changed(spec.package);
 RuntimeShapes::ApplyVisibility(newRenderer,RuntimeShapes::bound.at(newRenderer),spec);
 Require(staticEnabled,"registered story clone did not follow the shared Mod state");
 RuntimeShapes::SetEnabled(newRenderer,false);RuntimeShapes::ApplyVisibility(newRenderer,RuntimeShapes::bound.at(newRenderer),spec);
 Require(!staticEnabled,"story author state overrode native Timeline visibility");
 RuntimeShapes::bound.clear();staticEnabled=1;RuntimeShapes::variables[spec.package]["shown"]=0;cloneResultReads=0;
 api.cloneDone=(void*)31;api.cloneResults=(void*)182;scheduleDone[cloneOperation]=false;
 originalInstantiateAsync=[](void* input,int count,void* parent,void* position,void* rotation)->void*{
  Require(input==source&&count==1&&parent==factoryParent&&position==factoryPosition&&rotation==factoryRotation,"async story clone changed native arguments");return cloneOperation;};
 auto operation=InstantiateAsync(source,1,factoryParent,factoryPosition,factoryRotation);
 Require(operation==cloneOperation&&RuntimeShapes::bound.empty(),"native async operation was treated as an instantiated GameObject");
 PollControlledClones();Require(!cloneResultReads&&RuntimeShapes::bound.empty(),"async clone results read before native completion");
 scheduleDone[cloneOperation]=true;RuntimeShapes::registrationPaused=true;PollControlledClones();RuntimeShapes::registrationPaused=false;
 Require(!cloneResultReads&&!pendingControlledClones.empty(),"paused registration consumed a pending clone completion");
 PollControlledClones();Require(cloneResultReads==1&&RuntimeShapes::bound.count(newRenderer)&&!staticEnabled&&pendingControlledClones.empty(),"completed async story instance did not inherit the shared Mod state");
 PollControlledClones();Require(cloneResultReads==1,"async clone completion registered twice");
 RuntimeShapes::bound.clear();Clone(material);Require(RuntimeShapes::bound.empty()&&!sceneQueries,"unrelated clone registered a model or scanned the scene");
 std::cout<<"PASS "<<(staticMesh?"static weapon":"skinned story")<<" sync/async clone controls without world/UI callbacks, shared Mod state, native hide, no scene scan\n";
}
void GlobalMaterialCloneRegression(){
 using namespace FullResourceReload;
 Reset();
 RuntimeShapes::enabled=true;
 RuntimeControls::renderRules.surfaces.push_back({});
 const std::string character="assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/chr_0040_sweetpie_postmodel.prefab";
 const std::string scenery="assets/beyond/dynamicassets/gameplay/prefabs/scene/fixture.prefab";
 const auto resourceRevision=ownerRevision;
 const auto cloneRevision=materialCloneRevision;
 modelPath=character;
 fixtureProxyHash=0x4A11;
 Require(!RuntimeControls::characterSurface,
         "character fixture started with an active surface override");
 ProxyPreload(instance,false,nullptr);
 Require(proxyCloneResult==restoredRoot&&liveMaterialClones.at(restoredRoot).path==character&&
         liveControlledClones.empty()&&RuntimeShapes::bound.empty()&&materialCloneRevision==cloneRevision+1,
         "original character instantiated before the weather switch was not tracked separately");
 namespace Surface=RuntimeCharacterSurface;
 const Surface::PerDraw native{0x312a0084,0,0,0};weatherData=native;
 Surface::wetShift=16;Surface::snowShift=24;
 Surface::propertyToId=(void*)0xA101;Surface::materialHasProperty=(void*)0xA102;
 Surface::read=[](void* renderer,int,Surface::PerDraw* value){Require(renderer==oldRenderer,"unrelated weather Renderer read");*value=weatherData;};
 Surface::originalWrite=[](void* renderer,int,const Surface::PerDraw* value){Require(renderer==oldRenderer,"unrelated weather Renderer write");weatherData=*value;};
 const bool wasActive=active.exchange(true);
 RuntimeControls::characterSurface=RuntimeControls::EnvironmentBits({1.f,.5f});
 Surface::Frame();
 Require(weatherData[0]==0x80ff0084,"global rain and snow did not affect the live original character");
 ForgetControlledClone(restoredRoot);
 Surface::Frame();
 Require(weatherData==native&&Surface::outputs.empty(),"retired vanilla model retained an overridden weather block");
 RuntimeControls::characterSurface=0;Surface::Frame();active=wasActive;
 Surface::read=nullptr;Surface::originalWrite=nullptr;Surface::weatherProperty.reset();
 Require(liveMaterialClones.empty()&&materialCloneRevision==cloneRevision+2,
         "native owner release did not remove the original material target");
 modelPath=scenery;
 fixtureProxyHash=0x4A12;
 ProxyPreload(instance,false,nullptr);
 Require(liveMaterialClones.empty(),"unselected scene prefab was tracked");
 // Verify async character clone tracking (also active when only globalBonePoses is present).
 RuntimeControls::renderRules.surfaces.clear();
 RuntimeControls::globalBonePoses.push_back({nullptr,nullptr});
 modelPath=character;
 fixtureProxyHash=0x4A13;
 api.cloneDone=(void*)31;api.cloneResults=(void*)182;scheduleDone[cloneOperation]=false;
 originalInstantiateAsync=[](void*,int,void*,void*,void*)->void*{return cloneOperation;};
 cloneResultReads=0;
 ProxyPreload(instance,true,nullptr);
 PollControlledClones();
 Require(proxyCloneResult==cloneOperation&&pendingMaterialClones.count(cloneOperation)&&
         !cloneResultReads&&liveMaterialClones.empty(),"pending character instance was treated as a live target");
 scheduleDone[cloneOperation]=true;
 PollControlledClones();
 Require(cloneResultReads==1&&pendingMaterialClones.empty()&&liveMaterialClones.at(restoredRoot).path==character&&
         liveControlledClones.empty()&&RuntimeShapes::bound.empty()&&ownerRevision==resourceRevision&&
         !leaseRequests&&!sceneQueries,"global character clone target bypassed native ownership or touched the resource selection");
 RuntimeControls::globalBonePoses.clear();
 RuntimeShapes::enabled=false;
 Reset();
 std::cout<<"PASS global material ownership: original characters before enable, async completion and native release\n";
}
void UIControlCompletionRegression(){
 Reset();RuntimeShapes::enabled=true;
 RuntimeShapes::packageGeneration=RuntimeShapes::checkedGeneration=generation.load();
 auto variables=RuntimeShapes::variables;auto setter=RuntimeShapes::originalEnabledSetter;
 struct Cleanup {decltype(variables) values;decltype(setter) original;
  ~Cleanup(){RuntimeShapes::enabled=false;RuntimeShapes::variables=std::move(values);RuntimeShapes::originalEnabledSetter=original;Reset();}
 } cleanup{variables,setter};
 RuntimeShapes::api.getEnabled=(void*)110;staticEnabled=1;
 RuntimeShapes::originalEnabledSetter=[](void*,bool value){staticEnabled=value;};
 auto& spec=RuntimeControls::specs.at("marker");spec.package="UI-test";spec.part="sleeve";spec.vertices=2;
 spec.visible=EiemExpression::Make();spec.visible->op=EiemExpression::Variable;spec.visible->variable="shown";
 RuntimeShapes::variables[spec.package]["shown"]=0;
 // Initialization leaves enabled state unfiltered; the UI loader's completion
 // activates it without BaseModelViewPart or any scene Renderer query.
 RuntimeShapes::RegisterRenderer(oldRenderer,oldMesh,false);
 Require(staticEnabled&&!RuntimeShapes::bound.at(oldRenderer).modelReady,"UI initialization filtered native enabled state too early");
 auto root=FullResourceReload::UILoad(uiLoader,StringValue(modelPath),factoryParent,nullptr);
 Require(root==oldRoot,"UI sync loader changed the native return value");
 RuntimeShapes::ApplyVisibility(oldRenderer,RuntimeShapes::bound.at(oldRenderer),spec);
 Require(!staticEnabled,"completed UI model keeps every Mesh enabled and ignores author visibility");
 RuntimeShapes::variables[spec.package]["shown"]=1;
 RuntimeShapes::ApplyVisibility(oldRenderer,RuntimeShapes::bound.at(oldRenderer),spec);
 Require(staticEnabled,"UI key state did not restore the visible Mesh");
 if(!FullResourceReload::api.uiLuaInstance){
  bool refused=false;try{FullResourceReload::CaptureUIPage(uiLoader,oldRoot);}catch(const std::exception&){refused=true;}
  Require(refused&&FullResourceReload::liveUIModels.count(oldRoot)&&RuntimeShapes::bound.at(oldRenderer).modelReady&&staticEnabled,"missing page transfer API disabled UI key controls or allowed an unsafe F10");
 }
 RuntimeShapes::SetEnabled(oldRenderer,false);
 RuntimeShapes::variables[spec.package]["shown"]=0;RuntimeShapes::ApplyVisibility(oldRenderer,RuntimeShapes::bound.at(oldRenderer),spec);
 RuntimeShapes::variables[spec.package]["shown"]=1;RuntimeShapes::ApplyVisibility(oldRenderer,RuntimeShapes::bound.at(oldRenderer),spec);
 Require(!staticEnabled,"UI author visibility enabled a game-disabled Renderer");
 // Bone ownership belongs to the Renderer even when a UI loader releases
 // its root without going through a world model callback.
 auto& bone=RuntimeBones::bones[leftBone];
 bone.transform=RuntimeShapes::Ref::Make(leftBone,true);bone.consumers=1;
 RuntimeBones::renderers.emplace(oldRenderer,std::vector<void*>{leftBone});
 FullResourceReload::UIUnload(uiLoader,oldRoot,nullptr);
 Require(RuntimeShapes::bound.empty()&&FullResourceReload::liveUIModels.empty(),"UI unload retained instance control bindings");
 Require(!RuntimeBones::renderers.count(oldRenderer)&&!RuntimeBones::bones.count(leftBone),
   "UI unload retained a bone binding after the Renderer left its owner");
 for(bool inlineCompletion:{false,true}){
  staticEnabled=1;uiRoot=oldRoot;uiInline=inlineCompletion;RuntimeShapes::variables[spec.package]["shown"]=0;
  FullResourceReload::UIAsync(uiLoader,StringValue(modelPath),factoryParent,uiCallback,nullptr);
  if(!inlineCompletion){Require(FullResourceReload::pendingUIModels.size()==1,"asynchronous UI request was not tracked");FullResourceReload::UIComplete(uiClosure,uiProxy,nullptr);}
  Require(!staticEnabled&&RuntimeShapes::bound.at(oldRenderer).modelReady&&FullResourceReload::pendingUIModels.empty(),"UI async completion did not activate author visibility or retire its pending request");
  Require(FullResourceReload::liveUIModels.at(oldRoot).callback.Get()==uiCallback,"UI completion lost the game's panel callback");
  FullResourceReload::UIUnload(uiLoader,oldRoot,nullptr);
 }
 uiInline=false;FullResourceReload::UIAsync(uiLoader,StringValue(modelPath),factoryParent,uiCallback,nullptr);
 FullResourceReload::UICancel(uiLoader,7,nullptr);Require(FullResourceReload::pendingUIModels.empty(),"cancelled UI request blocks F10");
 Require(!sceneQueries,"UI completion searched the scene for Renderers");
}
void UIControlWithoutPageApiRegression(){
 auto previous=FullResourceReload::api.uiLuaInstance;FullResourceReload::api.uiLuaInstance=nullptr;
 try{UIControlCompletionRegression();}catch(...){FullResourceReload::api.uiLuaInstance=previous;throw;}
 FullResourceReload::api.uiLuaInstance=previous;
}
void UIDelayedCompletionRegression(){
 using namespace FullResourceReload;
 for(int outcome:{0,1,2,3}){
  Reset();UIAsync(uiLoader,StringValue(modelPath),factoryParent,uiCallback,nullptr);UIComplete(uiClosure,uiProxy,nullptr);
  currentRoot=nullptr;auto a=MakeAttempt();a.owners.clear();DiscoverOwners(a);uiDelayed=true;
  Rebuild(a);
  Require(a.phase==Phase::UIWait&&generation==2&&uiRoot==oldRoot&&uiOwned.count(oldRoot)&&uiCallbacks==1&&!uiUnloads,
   "delayed UI completion removed the displayed model or rejected before the game could finish next frame");
  auto previous=std::atomic_load(&routes);Rebuild(a);
  Require(a.phase==Phase::UIWait&&uiRoot==oldRoot&&!removeCalls&&!loadCalls&&previous->empty(),"waiting UI job exposed routes, blocked the frame, or released old models");
  if(outcome==2){UICancel(uiLoader,7,nullptr);bool refused=false;try{Rebuild(a);}catch(const std::exception&){refused=true;}
   Require(refused&&generation==2&&uiRoot==oldRoot&&uiOwned.count(oldRoot)&&uiCallbacks==1,"cancelled request removed the displayed UI");
   UIComplete(uiClosure,uiProxy,nullptr);Require(uiCallbacks==1&&uiCancelledCompletions==1&&uiReloadRequests.empty(),"cancelled late completion reached the page or leaked request state");continue;
  }
  if(outcome==3){UIDispose(uiLoader,nullptr);bool refused=false;try{Rebuild(a);}catch(const std::exception&){refused=true;}
   Require(refused&&generation==2&&uiCallbacks==1&&!uiReloadRequests.empty(),"disposed UI page was revived by a pending F10");
   UIComplete(uiClosure,uiProxy,nullptr);Require(uiCallbacks==1&&uiReloadRequests.empty(),"disposed UI completion revived the page or retained its request");continue;
  }
  UIComplete(uiClosure,uiProxy,nullptr);
  Require(uiRoot==oldRoot&&uiCallbacks==1&&uiOwned.count(oldRoot),"native completion updated the page before candidate validation");
  rejectVertex=outcome==1;bool refused=false;try{Rebuild(a);}catch(const std::exception&){refused=true;}
  Require(refused==(outcome==1),"UI candidate validation outcome differs");
  if(outcome==1)Require(generation==2&&uiRoot==oldRoot&&uiOwned.count(oldRoot)&&uiCallbacks==1&&!uiUnloads&&uiCancelledCompletions==1,"invalid asynchronous UI candidate blanked the original display");
  else Require(a.phase==Phase::Passed&&generation==3&&uiRoot==newRoot&&uiCallbacks==1&&uiPageBinds==1&&uiUnloads==1&&uiOwned.count(newRoot)&&!uiOwned.count(oldRoot)&&uiReloadRequests.empty(),"completed UI F10 did not transfer page ownership exactly once");
 }
 Reset();
}
void UILateProxyRoutingRegression(){
 using namespace FullResourceReload;
 Reset();UIAsync(uiLoader,StringValue(modelPath),factoryParent,uiCallback,nullptr);UIComplete(uiClosure,uiProxy,nullptr);
 currentRoot=nullptr;auto a=MakeAttempt();a.owners.clear();DiscoverOwners(a);uiDelayed=uiLateInstantiate=true;
 Rebuild(a);Require(a.phase==Phase::UIWait&&std::atomic_load(&routes)->empty()&&uiRoot==oldRoot,"UI submission changed public routes or display before instantiation");
 auto path=Path(modelPath);il2cpp_field_get_value(path.Get(),api.pathHashField,&fixtureProxyHash);
 // The actual game can start instantiation on the later proxy update, after
 // LoadModelAsync returned and the submission's temporary route was restored.
 creatingUI=true;ProxyPreload(instance,true,nullptr);creatingUI=false;uiProxyRoot=proxyCloneResult;
 ProxyPreload(effect,true,nullptr);
 Require(proxyCloneResult==restoredRoot&&Clone(source)==restoredRoot&&!proxyUIOverride.Get(),"UI request routing escaped into another proxy or the public clone route");
 UIComplete(uiClosure,uiProxy,nullptr);bool refused=false;try{Rebuild(a);}catch(const std::exception&){refused=true;}
 Require(!refused&&a.phase==Phase::Passed&&uiRoot==newRoot&&generation==3,
  "later UI proxy instantiation used old resources after the submission route ended");
 Reset();
}
void UIWaitCachedAliasRegression(){
 using namespace FullResourceReload;
 for(bool cancel:{false,true}){
  Reset();auto previous=MakeAttempt();previous.assets.front().prefab=Ref::Make(lazyCandidate,false);RouteObserved(previous,0,source);
  UIAsync(uiLoader,StringValue(modelPath),factoryParent,uiCallback,nullptr);UIComplete(uiClosure,uiProxy,nullptr);
  currentRoot=nullptr;auto next=MakeAttempt();next.owners.clear();DiscoverOwners(next);uiDelayed=true;Rebuild(next);
  Require(next.phase==Phase::UIWait,"UI alias regression did not reach asynchronous staging");
  RouteObserved(previous,0,unrelatedRoot);
  if(cancel){
   AbortUIStaging(next);
   Require(Routed(unrelatedRoot)==lazyCandidate,"cancelling staged UI discarded a source alias observed during the wait");
   UIComplete(uiClosure,uiProxy,nullptr);
  }else{
   UIComplete(uiClosure,uiProxy,nullptr);Rebuild(next);
   Require(next.phase==Phase::Passed&&Routed(unrelatedRoot)==candidate,"UI commit lost a source alias observed during asynchronous staging");
  }
 }
 Reset();
}
void UIWaitNewCachedRootRegression(){
 using namespace FullResourceReload;Reset();
 UIAsync(uiLoader,StringValue(modelPath),factoryParent,uiCallback,nullptr);UIComplete(uiClosure,uiProxy,nullptr);
 currentRoot=nullptr;auto next=MakeAttempt();auto plan=std::make_shared<Plan>(*next.prepared->plan);
 plan->roots.push_back(plan->roots.front());plan->roots.back().path="assets/other.prefab";next.prepared->plan=plan;
 next.assets.resize(2);next.leases.resize(2);next.owners.clear();DiscoverOwners(next);uiDelayed=true;Rebuild(next);
 auto previous=MakeAttempt();auto oldPlan=std::make_shared<Plan>(*previous.prepared->plan);oldPlan->roots.front().path="assets/other.prefab";previous.prepared->plan=oldPlan;
 previous.assets.front().prefab=Ref::Make(lazyCandidate,false);RouteObserved(previous,0,unrelatedRoot);
 auto oldRoutes=std::atomic_load(&routes);UIComplete(uiClosure,uiProxy,nullptr);bool refused=false;
 try{Rebuild(next);}catch(const std::exception&){AbortUIStaging(next);refused=true;}
 Require(refused&&generation==2&&uiRoot==oldRoot&&std::atomic_load(&routes)==oldRoutes&&Routed(unrelatedRoot)==lazyCandidate,
         "UI wait published an unprepared late cached root or lost the previous generation's route");
 Reset();
}
void UIDelayedFrameRegression(){
 using namespace FullResourceReload;
 struct Cleanup {~Cleanup(){attempt.reset();pending.reset();std::atomic_store(&requested,std::shared_ptr<const Ticket>{});std::atomic_store(&latest,std::shared_ptr<const EiemOfflinePackage::Pointer>{});std::atomic_store(&failedKey,std::shared_ptr<const std::string>{});enabled=false;RuntimeShapes::enabled=false;Reset();}}cleanup;
 for(bool superseded:{false,true}){
  Reset();enabled=true;RuntimeShapes::enabled=true;pending.reset();RuntimeShapes::packageGeneration=RuntimeShapes::checkedGeneration=generation.load();
  RuntimeShapes::api.getEnabled=(void*)110;RuntimeControls::specs.at("marker").vertices=2;
  uiRoot=uiProxyRoot=(void*)0x1006;uiResultRoot=(void*)0x1007;auto oldUI=uiRoot;
  UIAsync(uiLoader,StringValue(modelPath),factoryParent,uiCallback,nullptr);UIComplete(uiClosure,uiProxy,nullptr);
  attempt=std::make_shared<Attempt>(MakeAttempt());auto& a=*attempt;a.prepared->controls.specs=RuntimeControls::specs;
  // World and UI roots are independent consumers of the same prefab.
  CaptureConsumers(a.owners.front());a.owners.clear();
  // Record the normal world lifecycle before discovering both instances.
  recordPartFinished=true;RecordPart();
  DiscoverOwners(a);Require(a.owners.size()==2,"mixed UI/world fixture did not capture both native owners");
  a.prepared->pointer={std::string(64,'A'),std::string(64,'B')};a.phase=Phase::Rebuild;
  std::atomic_store(&latest,std::make_shared<const EiemOfflinePackage::Pointer>(a.prepared->pointer));
  std::atomic_store(&requested,std::shared_ptr<const Ticket>{});uiDelayed=true;
  Frame();Require(a.phase==Phase::UIWait&&currentRoot==oldRoot&&animationRoot==oldRoot&&uiRoot==oldUI&&uiCallbacks==1&&!removeCalls,"mixed F10 released world/UI owners before native UI completion");
  Require(!uiRequestCallback&&!nullDelegateTargetCalls,"mixed F10 inspected a null page callback through Delegate.get_Target");
  // Unrelated models appearing during the wait must not block this Mod.
  liveParts[unrelatedPart]={};liveParts[unrelatedPart].part=RuntimeShapes::Ref::Make(unrelatedPart,true);liveParts[unrelatedPart].root=RuntimeShapes::Ref::Make(unrelatedRoot,true);liveParts[unrelatedPart].path="assets/unmodified-character.prefab";++ownerRevision;
  Frame();Require(a.phase==Phase::UIWait&&currentRoot==oldRoot&&uiCallbacks==1,"UI wait blocked the frame or unrelated lifecycle changed the transaction");
  if(superseded){auto ticket=std::make_shared<Ticket>();ticket->pointer=a.prepared->pointer;ticket->clock=1;std::atomic_store(&requested,std::shared_ptr<const Ticket>(ticket));
   Frame();Require(a.phase==Phase::Reject&&currentRoot==oldRoot&&uiRoot==oldUI&&!removeCalls&&uiCallbacks==1,"superseded pending UI request mutated an old owner");
   Frame();Require(a.phase==Phase::Reject,"native candidate retired while cancelled UI instantiation was still running");
   UIComplete(uiClosure,uiProxy,nullptr);Frame();Require(a.phase==Phase::Drained&&uiCallbacks==1&&uiReloadRequests.empty(),"cancelled UI job did not drain through its native completion");
  }else{UIComplete(uiClosure,uiProxy,nullptr);Frame();
   Require(a.phase==Phase::Passed&&generation==3&&currentRoot==newRoot&&animationRoot==currentRoot&&uiRoot==uiResultRoot&&uiCallbacks==1&&uiPageBinds==1&&uiUnloads==1&&animationRebinds==1,
    "mixed async UI/world Frame did not preserve animation and complete the native page callback: "+a.error);
  }
  attempt.reset();std::atomic_store(&requested,std::shared_ptr<const Ticket>{});
 }
}
void DemandWorldReloadTurnRegression(){
 using namespace DemandGenerationReload;
 Reset();reloads.clear();pendingUIRequests.clear();cursor=0;staggerVisibilityRelease=false;
 auto& unrelated=AddPath("assets/unrelated.prefab",0xDA10);unrelated.cacheInvalidated=true;
 FullResourceReload::LivePart live;live.part=Ref::Make(mainPart,true);live.model=Ref::Make(model,false);
 live.root=Ref::Make(oldRoot,true);live.path=modelPath;
 auto owner=MakePartOwner(mainPart,live);
 auto& world=AddPath(modelPath,OwnerPathHash(owner));world.prefabInvalidated=true;
 world.owners.push_back({std::move(owner),OwnerPhase::Queued});
 DemandGenerationReload::active=true;Frame();
 Require(currentRoot==oldRoot&&animationRoot==oldRoot&&!removeCalls,
   "F10 retired the world Animator in a frame reserved for another Prefab path");
 Frame();
 Require(removeCalls==1&&loadCalls==1&&animationRebinds==1&&currentRoot&&currentRoot!=oldRoot&&animationRoot==currentRoot,
   "F10 yielded between retiring an independent world model and rebinding its Animator");
 Frame();Require(!DemandGenerationReload::active,"world reload did not settle after the handoff");
 reloads.clear();Reset();
}
void DemandUIPageReleaseRegression(){
 using namespace DemandGenerationReload;Reset();
 FullResourceReload::UILoad(uiLoader,StringValue(modelPath),factoryParent,nullptr);
 auto owner=MakeUIOwner(oldRoot,FullResourceReload::liveUIModels.at(oldRoot));
 PathReload batch;batch.path=modelPath;batch.hash=1;batch.rawCaptured=batch.poolDiscarded=batch.cacheInvalidated=true;
 batch.owners.push_back({std::move(owner),OwnerPhase::Queued});
 ReleasePath(batch);
 Require(uiPageReleases==1&&uiUnloads==1&&batch.owners.front().phase==OwnerPhase::Released&&!uiOwned.count(oldRoot),"demand F10 unloaded the UI model without staging its page state");
 Reset();
 std::cout<<"PASS demand F10 stages UI page state before unloading the old native model\n";
}
void DemandUIOwnerRetirementRegression(){
 using namespace DemandGenerationReload;
 Reset();reloads.clear();pendingUIRequests.clear();
 FullResourceReload::UILoad(uiLoader,StringValue(modelPath),factoryParent,nullptr);
 auto owner=MakeUIOwner(oldRoot,FullResourceReload::liveUIModels.at(oldRoot));
 auto& batch=AddPath(modelPath,OwnerPathHash(owner));
 batch.rawCaptured=batch.poolDiscarded=batch.cacheInvalidated=true;
 batch.owners.push_back({std::move(owner),OwnerPhase::Queued});
 // Unity can keep the wrapper alive after the loader has given up ownership.
 FullResourceReload::UIUnload(uiLoader,oldRoot,nullptr);
 ReleasePath(batch);
 Require(batch.owners.front().phase==OwnerPhase::Ended&&!uiPageReleases,
   "F10 scheduled a replacement for a UI model the game had already released");
 DemandGenerationReload::active=true;Frame();
 Require(!DemandGenerationReload::active&&!batch.owners.front().owner.component.Get()&&
   !batch.owners.front().owner.uiPage.Get()&&!batch.owners.front().owner.root.Get(),
   "settled F10 kept the old UI root, loader or page closure alive");
 reloads.clear();Reset();
 std::cout<<"PASS F10 respects UI release and drops finished owner references\n";
}
void DemandUIPendingRequestRegression(){
 using namespace DemandGenerationReload;
 namespace U=FullResourceReload;
 namespace D=DemandLoadingProbe;
 Reset();reloads.clear();pendingUIRequests.clear();
 const auto installed=D::CurrentInstalledGeneration();
 auto next=std::make_shared<D::InstalledGeneration>();
 next->delta.changed=true;next->delta.packages.insert("changed");
 std::atomic_store(&D::installedGeneration,std::shared_ptr<const D::InstalledGeneration>(next));
 RuntimeControls::specs.at("marker").package="changed";
 U::UILoad(uiLoader,StringValue(modelPath),factoryParent,nullptr);
 const U::UIRequestKey key{uiLoader,7};
 const auto now=GetTickCount64();
 pendingUIRequests.emplace(key,PendingUIModel{modelPath,now});
 U::pendingUIModels.emplace(key,modelPath);
 PollUIPaths();
 Require(pendingUIRequests.size()==1&&reloads.empty(),"F10 consumed a pending request using another UI instance at the same path");
 U::liveUIModels.at(oldRoot).request=7;
 U::pendingUIModels.erase(key);
 PollUIPaths();
 Require(pendingUIRequests.empty()&&reloads.size()==1&&reloads.front().owners.size()==1,
   "F10 did not pick up the UI instance from the exact completed request");
 pendingUIRequests.emplace(key,PendingUIModel{modelPath,now-kUIRequestWaitMs});
 U::pendingUIModels.emplace(key,modelPath);
 PollUIPaths();
 Require(pendingUIRequests.empty()&&U::pendingUIModels.count(key),"an unfinished game request blocked queued F10 or was cancelled by it");
 U::pendingUIModels.clear();
 auto demand=U::LoadUIModel(uiLoader,modelPath,factoryParent,nullptr,{});
 Require(!demand->instantiateProxy.Get()&&U::uiProxyRequests.empty(),"demand F10 tried to route through a staged prefab override");
 U::CancelUIModel(demand);
 Require(demand->cancelled&&U::uiReloadRequests.empty()&&U::pendingUIModels.empty(),"cancelled demand request retained a loader while waiting for a late completion");
 U::UIComplete(uiClosure,uiProxy,nullptr);
 Require(uiCancelledCompletions==1&&!uiCallbacks,"late demand completion did not use native cancellation");
 auto inFlight=U::LoadUIModel(uiLoader,modelPath,factoryParent,nullptr,{});
 auto& failedPath=reloads.front();
 failedPath.failed=true;
 auto& waiting=failedPath.owners.front();
 waiting.owner.uiRequest=inFlight;waiting.phase=OwnerPhase::WaitingUI;
 U::UICancel(uiLoader,inFlight->id,nullptr);
 DemandGenerationReload::active=true;cursor=0;
 Frame();
 Require(DemandGenerationReload::active&&waiting.phase==OwnerPhase::Ended&&U::uiReloadRequests.empty(),
   "failed prefab path abandoned the outstanding UI request instead of cancelling it");
 Frame();
 Require(!DemandGenerationReload::active&&!waiting.owner.component.Get(),"failed path retained a terminal UI owner");
 U::UIComplete(uiClosure,uiProxy,nullptr);
 Require(uiCancelledCompletions==2&&!uiCallbacks,"late completion after path failure escaped native cancellation");
 std::atomic_store(&D::installedGeneration,installed);reloads.clear();Reset();
 std::cout<<"PASS F10 observes individual pending UI request IDs, bounds the wait and releases a cancelled demand request\n";
}
void UIModelReloadRegression(){
 using namespace FullResourceReload;
 // The real PhaseBase callback resumes coroutine.waitAsyncRequest once.
 // Native acceptance/active hierarchy alone does not update the page item.
 Reset();UIAsync(uiLoader,StringValue(modelPath),factoryParent,uiCallback,nullptr);UIComplete(uiClosure,uiProxy,nullptr);
 uiOwned.insert(newRoot);{void* args[]={newRoot};Call(api.uiCallbackInvoke,uiCallback,args);}
 UIUnload(uiLoader,oldRoot,nullptr);
 Require(uiCallbacks==2&&uiRoot==oldRoot&&!uiOwned.count(uiRoot)&&uiOwned.count(newRoot),"one-shot continuation did not reproduce native COMMIT with a blank page");
 // Sync-load/replay skips native async parent/component initialization even
 // when the panel delegate itself runs. Lock down that failed game sequence.
 Reset();UILoad(uiLoader,StringValue(modelPath),factoryParent,nullptr);
 {void* args[]={oldRoot};Call(api.uiCallbackInvoke,uiCallback,args);}
 Require(uiCallbacks==1&&!uiNativeReady,"sync-load replay did not reproduce skipped native UI initialization");
 for(bool reject:{false,true}){
  Reset();RuntimeShapes::enabled=true;RuntimeShapes::packageGeneration=RuntimeShapes::checkedGeneration=generation.load();
  struct Cleanup {~Cleanup(){RuntimeShapes::enabled=false;Reset();}} cleanup;
  RuntimeShapes::api.getEnabled=(void*)110;
  RuntimeControls::specs.at("marker").vertices=2;
  UIAsync(uiLoader,StringValue(modelPath),factoryParent,uiCallback,nullptr);UIComplete(uiClosure,uiProxy,nullptr);
  currentRoot=nullptr;auto a=MakeAttempt();a.prepared->controls.specs=RuntimeControls::specs;a.owners.clear();DiscoverOwners(a);
  Require(a.owners.size()==1&&a.owners[0].uiModel&&!sceneQueries,"UI loader instance has no captured game lifecycle owner");
  rejectVertex=reject;bool refused=false;try{Rebuild(a);}catch(const std::exception&){refused=true;}
  Require(refused==reject,"UI transaction failure/result differs");
  if(reject){Require(generation==2&&uiRoot==oldRoot&&uiCallbacks==1&&uiUnloads==0&&uiOwned.count(oldRoot)&&uiCancelledCompletions==1&&RuntimeShapes::bound.count(oldRenderer),"failed UI candidate changed the displayed model or replayed its page callback");}
  else{
   Require(a.phase==Phase::Passed&&generation==3&&uiRoot==newRoot&&uiCallbacks==1&&uiPageBinds==1&&uiUnloads==1&&uiNativeReady&&RuntimeShapes::bound.count(newRenderer),"UI F10 skipped native async completion or did not update the panel's instance reference");
   newRoot=(void*)0x1005;a=MakeAttempt();a.prepared->controls.specs=RuntimeControls::specs;a.prepared->base=generation.load();a.owners.clear();DiscoverOwners(a);Rebuild(a);
   Require(a.phase==Phase::Passed&&generation==4&&uiRoot==newRoot&&uiCallbacks==1&&uiPageBinds==2&&uiUnloads==2&&!sceneQueries,"consecutive UI F10 lost its original panel callback");
  }
  UIDispose(uiLoader,nullptr);Require(liveUIModels.empty()&&RuntimeShapes::bound.empty(),"disposed UI loader retained callbacks or control bindings");
  newRoot=(void*)0x1003;
 }
 Reset();UIAsync(uiLoader,StringValue(modelPath),factoryParent,uiCallback,nullptr);auto a=MakeAttempt();a.owners.clear();bool refused=false;
 try{DiscoverOwners(a);}catch(const std::exception&){refused=true;}Require(refused,"F10 committed over an affected unfinished UI creation");
 UICancel(uiLoader,7,nullptr);a.owners.clear();DiscoverOwners(a);Require(a.owners.empty(),"cancelled UI creation remained a live reload owner");Reset();
 UILoad(uiLoader,StringValue(modelPath),factoryParent,nullptr);uiPageAvailable=false;a=MakeAttempt();a.owners.clear();refused=false;
 try{DiscoverOwners(a);}catch(const std::exception&){refused=true;}
 Require(refused&&uiOwned.count(oldRoot)&&generation==2,"UI model without a page binding was silently replaced behind its caller");Reset();
 UIAsync(uiLoader,StringValue(modelPath),factoryParent,uiCallback,nullptr);UIComplete(uiClosure,uiProxy,nullptr);
 currentRoot=nullptr;a=MakeAttempt();a.owners.clear();DiscoverOwners(a);uiPageReject=true;refused=false;
 try{Rebuild(a);}catch(const std::exception&){refused=true;}
 Require(refused&&uiOwned.count(oldRoot)&&!uiOwned.count(newRoot)&&uiRoot==oldRoot&&uiCallbacks==1&&generation==2,"loader acceptance was committed despite a page refusing the new instance");Reset();
}
void PartCallbackBindingRegression(){
 struct MethodRow {MInfo info{};const char* name;const char* parameters[2];};
 static MethodRow rows[]={{ {},"Invoke",{"System.Boolean","Beyond.Gameplay.View.BaseModelViewPart"}},
  {{},"LoadModel",{"Beyond.Gameplay.View.BaseModelViewPartData","System.Action<System.Boolean,Beyond.Gameplay.View.BaseModelViewPart>"}},
  {{},"_LoadMainModelInternal",{"System.Boolean","System.Action"}}};
 for(auto& row:rows)row.info.mp=(void*)1;
 auto previous=std::make_tuple(il2cpp_class_get_methods,il2cpp_method_get_name,il2cpp_method_get_param_count,
  il2cpp_method_get_flags,il2cpp_method_get_return_type,il2cpp_method_get_param,il2cpp_type_get_name,il2cpp_class_get_type,il2cpp_class_from_type);
 auto restore=[&]{std::tie(il2cpp_class_get_methods,il2cpp_method_get_name,il2cpp_method_get_param_count,
  il2cpp_method_get_flags,il2cpp_method_get_return_type,il2cpp_method_get_param,il2cpp_type_get_name,il2cpp_class_get_type,il2cpp_class_from_type)=previous;};
 il2cpp_class_get_methods=[](void* klass,void** it)->void*{if(*it)return nullptr;*it=(void*)1;return &rows[klass==delegateClass?0:klass==modelClass?2:1];};
 il2cpp_method_get_name=[](void* method)->const char*{return static_cast<MethodRow*>(method)->name;};
 il2cpp_method_get_param_count=[](void*)->uint32_t{return 2;};
 il2cpp_method_get_flags=[](void*,uint32_t*)->uint32_t{return 0x86;};
 il2cpp_method_get_return_type=[](void*)->void*{return const_cast<char*>("System.Void");};
 il2cpp_method_get_param=[](void* method,uint32_t index)->void*{return const_cast<char*>(static_cast<MethodRow*>(method)->parameters[index]);};
 il2cpp_type_get_name=[](void* type)->const char*{return type==(void*)9?rows[1].parameters[1]:static_cast<const char*>(type);};
 il2cpp_class_get_type=[](void*)->void*{return const_cast<char*>("fixture");};
 il2cpp_class_from_type=[](void* type)->void*{return type==(void*)9?delegateClass:configClass;};
 try{
  auto callback=FullResourceReload::PartCallbackType(instanceClass);
  Require(Exact(instanceClass,"LoadModel",{"Beyond.Gameplay.View.BaseModelViewPartData",callback.c_str()},"System.Void",false)==&rows[1],"model LoadModel binding did not use the actual callback type");
  Require(Exact(modelClass,"_LoadMainModelInternal",{"System.Boolean","System.Action"},"System.Void",false)==&rows[2]&&
          !Exact(modelClass,"_LoadMainModelInternal",{"System.Boolean",callback.c_str()},"System.Void",false),
          "internal model binding confused System.Action with the part-owner delegate");
  rows[0].parameters[1]="UnityEngine.Object";bool refused=false;
  try{FullResourceReload::PartCallbackType(instanceClass);}catch(const std::exception&){refused=true;}
  Require(refused,"model callback with a different argument structure was accepted");
 }catch(...){rows[0].parameters[1]="Beyond.Gameplay.View.BaseModelViewPart";restore();throw;}
 rows[0].parameters[1]="Beyond.Gameplay.View.BaseModelViewPart";restore();Setup();Reset();
}
void ChangedMeshGateRegression(){
 using namespace FullResourceReload;Reset();
 auto prepared=Prepare();auto plan=std::make_shared<EiemResourceReloadPlan::Plan>(*prepared->plan);
 auto part=plan->parts.at("marker");plan->parts.clear();part.marker="new-mesh-marker";plan->parts.emplace(part.marker,part);
 plan->roots.front().markers={{part.marker,1}};prepared->plan=plan;
 enabled=true;RuntimeShapes::enabled=true;BindWorld();
 RecordPart();
 prepared->pointer={std::string(64,'A'),std::string(64,'B')};pending=prepared;
 auto ticket=std::make_shared<Ticket>();ticket->pointer=prepared->pointer;ticket->clock=NativeBundle::Clock();ticket->config=prepared->config;ticket->controls=prepared->controls;
 std::atomic_store(&requested,std::shared_ptr<const Ticket>(ticket));std::atomic_store(&latest,std::make_shared<const EiemOfflinePackage::Pointer>(prepared->pointer));
 Frame();Require(leaseRequests==1&&attempt&&attempt->phase==Phase::Leases,"F10 changed Mesh did not directly request native resources");
 attempt.reset();pending.reset();std::atomic_store(&requested,std::shared_ptr<const Ticket>{});enabled=false;Reset();
}
void PrewarmScheduleRegression(){
 using namespace FullResourceReload;
 auto path=std::filesystem::temp_directory_path()/("eff-prewarm-smoke-"+std::to_string(GetCurrentProcessId()));EiemResourceReloadPlan::Save(path,{1,2,3,4});
 {
  auto hold=std::make_shared<NativeBundle::FileHold>(path);auto prepared=Prepare();auto plan=std::make_shared<EiemResourceReloadPlan::Plan>(*prepared->plan);plan->inputs.clear();plan->closure.clear();
  for(size_t i=0;i<5;++i){EiemResourceReloadPlan::Input input;input.file="input-"+std::to_string(i)+".vfs";input.path=path;plan->inputs.push_back(input);plan->closure.push_back(i);prepared->files.emplace(i,hold);}plan->inputDependencies.resize(plan->inputs.size());plan->inputDependencies[0]={1,2,3,4};prepared->plan=plan;
  NativeBundle::api.load=(void*)50;Attempt idle;idle.prepared=prepared;idle.phase=Phase::Bundles;
  Step(idle);Require(opened==0&&idle.bundles.empty(),"unobserved roots opened the complete native Bundle closure");
  Attempt a;a.prepared=prepared;a.phase=Phase::Bundles;a.selectedRoots.insert(0);
  Step(a);Require(opened==4&&a.phase==Phase::Bundles&&!removeCalls&&!cloneCalls,"prewarm must open a bounded batch without exposing a model");
  scheduleDone[(void*)0x8002]=true;Step(a);Require(opened==5&&a.bundles.at(1).done&&!a.bundles.at(0).done,"out-of-order completion stalled on the first Bundle");
  for(auto& request:scheduleDone)request.second=true;Step(a);Require(a.phase==Phase::Assets&&a.bundles.size()==5,"registered native closure did not advance as a batch");
 }
 std::filesystem::remove(path);Reset();
 // A ready graph is inert until F10 targets that exact publication.
  auto a=MakeAttempt();a.phase=Phase::Ready;Step(a);Require(a.phase==Phase::Ready&&!removeCalls&&!loadCalls&&!cloneCalls,"prewarm mutated the current owner before F10");
}
void SelectedBundleClosureRegression(){
 using namespace FullResourceReload;Reset();
 auto path=std::filesystem::temp_directory_path()/("eff-root-closure-"+std::to_string(GetCurrentProcessId()));EiemResourceReloadPlan::Save(path,{1,2,3,4});
 struct Cleanup{std::filesystem::path path;~Cleanup(){std::filesystem::remove(path);Reset();}}cleanup{path};
 auto hold=std::make_shared<NativeBundle::FileHold>(path);auto prepared=Prepare();auto plan=std::make_shared<EiemResourceReloadPlan::Plan>(*prepared->plan);plan->inputs.resize(6);plan->closure={0,1,2,3,4};
 plan->inputDependencies={{2,5},{4},{3},{0},{},{}};plan->roots.push_back(plan->roots.front());plan->roots.back().path="assets/later.prefab";plan->roots.back().input=1;
 for(size_t i=0;i<plan->inputs.size();++i){plan->inputs[i].file="input-"+std::to_string(i)+".vfs";plan->inputs[i].path=path;prepared->files.emplace(i,hold);}prepared->plan=plan;
 Attempt a;a.prepared=prepared;a.phase=Phase::Bundles;a.selectedRoots.insert(0);NativeBundle::api.load=(void*)50;
 Step(a);Require(opened==3&&a.bundles.count(0)&&a.bundles.count(2)&&a.bundles.count(3)&&!a.bundles.count(1)&&!a.bundles.count(4)&&!a.bundles.count(5),"native reload opened unrelated roots or duplicated a shared original dependency");
 for(auto& request:scheduleDone)request.second=true;Step(a);Require(a.phase==Phase::Assets,"selected dependency closure did not become ready");
 a.selectedRoots.insert(1);a.phase=Phase::Bundles;Step(a);Require(opened==5&&a.bundles.count(1)&&a.bundles.count(4),"later loaded root did not extend the native closure or reopened existing inputs");
 for(auto& request:scheduleDone)request.second=true;Step(a);Require(a.phase==Phase::Assets,"extended dependency closure stalled");
 auto missingGraph=std::make_shared<EiemResourceReloadPlan::Plan>(*plan);missingGraph->inputDependencies.clear();
 auto invalidPrepared=std::make_shared<Prepared>(*prepared);invalidPrepared->plan=missingGraph;
 Attempt invalid;invalid.prepared=invalidPrepared;invalid.phase=Phase::Bundles;invalid.selectedRoots.insert(0);
 auto beforeIncompleteGraph=opened;bool rejected=false;try{Step(invalid);}catch(const std::exception&){rejected=true;}
 Require(rejected&&opened==beforeIncompleteGraph,"missing dependency graph loaded the full Mod closure instead of rejecting before native Bundle opens");
}
void RepeatedBundleReloadRegression(){
 using namespace FullResourceReload;Reset();
 auto path=std::filesystem::temp_directory_path()/("eff-bundle-reuse-"+std::to_string(GetCurrentProcessId()));EiemResourceReloadPlan::Save(path,{1,2,3,4});
 {
  auto hold=std::make_shared<NativeBundle::FileHold>(path);NativeBundle::api.load=(void*)50;
  auto ready=[&](bool view){auto p=Prepare();auto plan=std::make_shared<Plan>(*p->plan);plan->inputs.resize(1);plan->inputs[0].file="same-source.vfs";plan->inputs[0].path=path;plan->inputs[0].hash=std::string(64,'A');plan->closure={0};plan->inputDependencies={{}};if(view)plan->viewIdentities[0]=std::string(64,'V');p->plan=plan;p->files[0]=hold;return p;};
  for(bool view:{false,true}){
   Attempt old;old.prepared=ready(view);old.phase=Phase::Passed;auto& original=old.bundles[0];original.object=Ref::Make(bundle,false);CheckBundle(old,0,original);
   Attempt next;next.prepared=ready(view);next.phase=Phase::Bundles;next.selectedRoots.insert(0);
   auto opens=opened;Step(next);
   Require(opened==opens&&next.bundles.at(0).done&&next.bundles.at(0).object.Get()==bundle,"consecutive F10 reopened an identical live Bundle instead of reusing it");
   auto lazyUnloads=unloadCalls;Attempt lazy;lazy.prepared=ready(view);EnsureObservedBundles(lazy,0);
   Require(opened==opens&&lazy.bundles.at(0).done&&lazy.bundles.at(0).object.Get()==bundle,"lazy observed-root load reopened a shared native Bundle");
   lazy.phase=Phase::Reject;Drain(lazy);Require(unloadCalls==lazyUnloads,"lazy candidate retirement unloaded another generation's container");
   auto unloads=unloadCalls;RetireGeneration(old);Require(unloadCalls==unloads&&RuntimeShapes::Alive(next.bundles.at(0).object.Get()),"old generation retired a Bundle still borrowed by the new generation");
   Attempt retry;retry.prepared=ready(view);retry.phase=Phase::Bundles;retry.selectedRoots.insert(0);Step(retry);Require(opened==opens&&retry.bundles.at(0).done,"rejected-generation retry reopened a shared Bundle");
   retry.phase=Phase::Reject;Drain(retry);Require(unloadCalls==unloads,"rejected candidate unloaded the committed shared Bundle");
   Attempt changed;changed.prepared=ready(view);auto updated=std::make_shared<Plan>(*changed.prepared->plan);if(view)updated->viewIdentities[0]=std::string(64,'W');else updated->inputs[0].hash=std::string(64,'B');changed.prepared->plan=updated;changed.phase=Phase::Bundles;changed.selectedRoots.insert(0);
   Step(changed);Require(opened==opens+1&&changed.bundles.at(0).request.Get()&&!changed.bundles.at(0).done,"changed Bundle content incorrectly reused the previous native object");
   RetireGeneration(next);Require(unloadCalls==unloads+1,"last shared Bundle owner did not retire its container exactly once");
   RetireGeneration(next);Require(unloadCalls==unloads+1,"shared Bundle retirement repeated Unload");
  }
 }
 std::filesystem::remove(path);Reset();
 std::cout<<"PASS consecutive F10/lazy Bundle reuse by exact byte/view identity, changed-content reload, failed retry isolation and last-owner Unload(false)\n";
}
void CommittedRetryRegression(){
 using namespace FullResourceReload;Reset();enabled=true;RuntimeShapes::enabled=true;RecordPart();recordPartFinished=true;
 auto priorNewRoot=newRoot;
 struct Cleanup{void* root;~Cleanup(){newRoot=root;attempt.reset();pending.reset();std::atomic_store(&requested,std::shared_ptr<const Ticket>{});std::atomic_store(&latest,std::shared_ptr<const EiemOfflinePackage::Pointer>{});std::atomic_store(&failedKey,std::shared_ptr<const std::string>{});enabled=false;Reset();}}cleanup{priorNewRoot};
 attempt=std::make_shared<Attempt>(MakeAttempt());attempt->prepared->pointer={std::string(64,'A'),std::string(64,'B')};
 CaptureConsumers(attempt->owners.front());Rebuild(*attempt);auto committed=attempt;auto route=std::atomic_load(&routes);auto firstGeneration=generation.load();
 std::atomic_store(&latest,std::make_shared<const EiemOfflinePackage::Pointer>(attempt->prepared->pointer));
 auto request=[&]{auto ticket=std::make_shared<Ticket>();ticket->pointer=attempt->prepared->pointer;ticket->clock=NativeBundle::Clock();ticket->controls=attempt->prepared->controls;ticket->config=attempt->prepared->config;std::atomic_store(&requested,std::shared_ptr<const Ticket>(ticket));};
 // A UI transition can fail the owner preflight. The candidate is already
 // committed and owns the published routes: never drain or re-open its CABs.
 liveParts.clear();RuntimeShapes::bound[newRenderer].renderer=Ref::Make(newRenderer,true);request();Frame();
 Require(attempt==committed&&attempt->phase==Phase::Passed&&std::atomic_load(&activeNative)==committed&&std::atomic_load(&routes)==route&&generation==firstGeneration&&!std::atomic_load(&failedKey),
         "a rejected second F10 invalidated/drained the committed candidate, forcing duplicate Bundle loads");
 Frame();Require(!unloadCalls&&!opened,"rejected committed candidate retired its live Bundle containers");
 RecordPart();newRoot=(void*)0x1005;request();for(unsigned i=0;i<8&&generation==firstGeneration;++i)Frame();
 Require(generation==firstGeneration&&attempt==committed&&attempt->phase==Phase::Passed&&!opened&&animationRoot==currentRoot,
         "unchanged F10 rebuilt owners instead of refreshing controls on the committed graph: "+attempt->error+" generation="+std::to_string(generation.load()));
}
void ReleasedPoolRegression(){
 using namespace FullResourceReload;Reset();RecordPart();BindWorld();
 auto snapshots=RuntimeShapes::groups.size();PartReleased(mainPart,nullptr);
 Require(!liveParts.count(mainPart)&&!RuntimeShapes::bound.count(oldRenderer)&&RuntimeShapes::Alive(oldRenderer)&&RuntimeShapes::groups.size()==snapshots,
         "game release returned a live Renderer to its pool but left it in active owner/control checks");
 auto a=MakeAttempt();a.owners.clear();DiscoverOwners(a);
 Require(a.owners.empty(),"released pooled model still counted as a live owner");
 currentRoot=oldRoot;PartConfigured(mainPart,configBox,nullptr);BasePartFinished(mainPart,nullptr);a.owners.clear();DiscoverOwners(a);
 Require(a.owners.size()==1&&a.owners.front().viewPart,"base display completion did not record the game's reused view part");Reset();
}
void ComplexReleasedPoolRegression(){
 using namespace FullResourceReload;Reset();RecordPart();BindWorld();
 auto snapshots=RuntimeShapes::groups.size();ComplexPartReleased(mainPart,nullptr);
 Require(!liveParts.count(mainPart)&&!RuntimeShapes::bound.count(oldRenderer)&&RuntimeShapes::Alive(oldRenderer)&&RuntimeShapes::groups.size()==snapshots,
         "ComplexModelViewPart virtual release left its pooled Renderer registered");
 auto a=MakeAttempt();a.owners.clear();DiscoverOwners(a);
 Require(a.owners.empty(),"ComplexModelViewPart pooled model still counted as a live owner");Reset();
}
void NestedComplexReleaseRegression(){
 using namespace FullResourceReload;Reset();RecordPart();BindWorld();static unsigned baseCalls=0;baseCalls=0;
 auto saved=originalPartReleased;auto savedComplex=originalComplexPartReleased;
 originalPartReleased=[](void*,void*){++baseCalls;currentRoot=nullptr;};
 originalComplexPartReleased=[](void* self,void* info){PartReleased(self,info);};
 ComplexPartReleased(mainPart,nullptr);
 Require(baseCalls==1&&!liveParts.count(mainPart)&&!RuntimeShapes::bound.count(oldRenderer)&&RuntimeShapes::Alive(oldRenderer),
         "nested virtual/base release did not retire exactly one pooled owner");
 originalPartReleased=saved;originalComplexPartReleased=savedComplex;Reset();
}
void DisplayOverrideRegression(){
 using namespace FullResourceReload;Reset();auto a=MakeAttempt();auto& owner=a.owners.front();owner.viewPart=true;
 displayOverride=true;overrideReleases=0;RemoveOwner(owner);displayOverride=false;
 Require(overrideReleases==1,"display release invoked a fixed ComplexModelViewPart body instead of the actual game's virtual override");Reset();
}
void UnrelatedPrefabAllocationRegression(){
 using namespace FullResourceReload;Reset();auto oldRules=std::atomic_load(&Entry::resourceRules);auto wasEnabled=enabled.load();
 struct Cleanup {std::shared_ptr<EiemPrefabRules::Context> rules;bool previous;~Cleanup(){enabled=previous;std::atomic_store(&Entry::resourceRules,rules);Reset();}}cleanup{oldRules,wasEnabled};
 enabled=true;resourceSource=source;resourceLabel="assets/vanilla-unrelated.prefab";
 std::atomic_store(&Entry::resourceRules,std::make_shared<EiemPrefabRules::Context>(Prepare()->plan,Package{},[](size_t,bool){return Bytes{};}));
 profiledBoxes=profiledFields=0;
 Require(ResourceGet(leaseHandle,nullptr)==source,"unrelated native GameObject changed its resource identity");
 Require(!profiledBoxes&&!profiledFields,"unrelated native prefab allocated a boxed handle/read private fields before target matching");
}
void NativeByteStreamRegression(){
 using namespace FullResourceReload;Reset();auto saved=NativeBundle::api;auto allocate=il2cpp_object_new;
 auto unloadAsync=NativeBundle::originalUnloadAsync;
 struct Cleanup {NativeBundle::Api api;decltype(il2cpp_object_new) allocate;NativeBundle::UnloadAsyncFn unloadAsync;~Cleanup(){NativeBundle::memoryRequests.clear();NativeBundle::memoryBundles.clear();NativeBundle::memoryUnloads.clear();nativeStreams.clear();NativeBundle::api=api;NativeBundle::originalUnloadAsync=unloadAsync;il2cpp_object_new=allocate;Reset();}}cleanup{saved,allocate,unloadAsync};
 NativeBundle::api.nativeStreamClass=(void*)0xAB01;NativeBundle::api.nativeStreamCtor=(void*)170;
 NativeBundle::api.streamAsync=(void*)87;NativeBundle::api.streamAsyncIcall=nullptr;
 il2cpp_object_new=[](void* klass)->void*{Require(klass==NativeBundle::api.nativeStreamClass,"native archive stream class differs");auto bytes=std::make_unique<Bytes>(8);auto result=bytes->data();storage.push_back(std::move(bytes));return result;};
 auto bytes=std::make_shared<const Bytes>(Bytes{1,2,3,4});std::weak_ptr<const Bytes> weak=bytes;
 auto request=NativeBundle::LoadBytes(bytes,0,true);bytes.reset();Require(!weak.expired()&&NativeBundle::memoryRequests.at(request).bytes==weak.lock(),"async native input lost immutable byte ownership");
 auto object=(void*)0xAB02;NativeBundle::CompleteMemory(request,object);
 Require(NativeBundle::memoryRequests.empty()&&!weak.expired()&&NativeBundle::memoryBundles.at(object).bytes==weak.lock(),"native completion released lazy archive read backing");
 NativeBundle::ReleasedMemory(object,NativeBundle::MemoryIdentity(object));Require(weak.expired()&&!NativeBundle::memoryBundles.count(object),"retired native stream retained backing bytes");
 bytes=std::make_shared<const Bytes>(Bytes{1,2,3,4});weak=bytes;request=NativeBundle::LoadBytes(bytes,0,true);bytes.reset();NativeBundle::CompleteMemory(request,nullptr);
 Require(weak.expired()&&NativeBundle::memoryRequests.empty(),"failed native Bundle retained worker bytes");
 bytes=std::make_shared<const Bytes>(Bytes{1,2,3,4});weak=bytes;
 NativeBundle::api.streamAsyncIcall=[](void*,uint32_t,uint32_t)->void*{return nullptr;};
 Require(!NativeBundle::LoadBytes(bytes,0,true),"null native request accepted");bytes.reset();Require(weak.expired(),"null request retained byte backing");

 // Effect archives are slices into an immutable Resource, not standalone byte
 // vectors. The async request and loaded Bundle must keep that Resource alive.
 NativeBundle::api.streamAsyncIcall=nullptr;
 auto resource=std::make_shared<EiemDirectory::Resource>();resource->bytes={9,1,2,3,4,9};
 std::weak_ptr<const EiemDirectory::Resource> resourceWeak=resource;
 EiemEffectNative::Bundle archive;archive.backing=resource;archive.data=resource->bytes.data()+1;archive.size=4;
 auto owner=archive.Owner();auto effectRequest=NativeBundle::LoadBytes(archive.Data(),archive.Size(),owner,0,true);
 archive.backing.reset();owner.reset();resource.reset();
 Require(effectRequest&&NativeBundle::memoryRequests.count(effectRequest),"async effect archive request was not retained");
 Require(!resourceWeak.expired(),"async effect archive request released its shared Resource backing");
 auto retainedResource=resourceWeak.lock();
 Require(NativeBundle::memoryRequests.at(effectRequest).owner.get()==retainedResource.get(),"async effect archive request retained the wrong Resource owner");
 retainedResource.reset();
 auto effectBundle=(void*)0xAB20;NativeBundle::CompleteMemory(effectRequest,effectBundle);
 Require(NativeBundle::memoryRequests.empty()&&!resourceWeak.expired(),"loaded effect Bundle released its shared Resource backing");
 retainedResource=resourceWeak.lock();
 Require(NativeBundle::memoryBundles.at(effectBundle).owner.get()==retainedResource.get(),"loaded effect Bundle retained the wrong Resource owner");
 retainedResource.reset();
 auto unloadRequest=(void*)0xAB21;
 NativeBundle::originalUnloadAsync=[](void* value,bool destroy)->void*{Require(value==(void*)0xAB20&&!destroy,"effect Bundle unload arguments changed");return (void*)0xAB21;};
 scheduleDone[unloadRequest]=false;NativeBundle::UnloadAsync(effectBundle,false);
 NativeBundle::CollectMemory();Require(!resourceWeak.expired()&&NativeBundle::memoryBundles.count(effectBundle),
         "in-flight effect Bundle unload released its shared Resource backing");
 scheduleDone[unloadRequest]=true;NativeBundle::CollectMemory();
 Require(resourceWeak.expired()&&!NativeBundle::memoryBundles.count(effectBundle)&&!NativeBundle::memoryUnloads.count(unloadRequest),
         "completed effect Bundle unload retained its shared Resource backing");
}
void NativeBundleIdentityReloadRegression(){
 using namespace FullResourceReload;Reset();
 auto savedUnload=NativeBundle::originalUnload;
 std::map<void*,NativeBundle::MemoryBundle> savedBundles;savedBundles.swap(NativeBundle::memoryBundles);
 std::map<void*,NativeBundle::MemoryRequest> savedRequests;savedRequests.swap(NativeBundle::memoryRequests);
 struct Cleanup {NativeBundle::UnloadFn unload;std::map<void*,NativeBundle::MemoryBundle> bundles;std::map<void*,NativeBundle::MemoryRequest> requests;
  ~Cleanup(){identityUnloaded=nullptr;NativeBundle::originalUnload=unload;NativeBundle::memoryBundles.clear();NativeBundle::memoryBundles.swap(bundles);
   NativeBundle::memoryRequests.clear();NativeBundle::memoryRequests.swap(requests);}}
  cleanup{savedUnload,std::move(savedBundles),std::move(savedRequests)};
 std::vector<void*> unloaded;
 identityUnloaded=&unloaded;
 NativeBundle::originalUnload=[](void* bundle,bool destroy){Require(!destroy,"identity reload destroyed loaded Unity objects");identityUnloaded->push_back(bundle);};
 auto first=(void*)0xAB30,second=(void*)0xAB31,unrelated=(void*)0xAB32;
 auto bodyRequest=(void*)0xAB33,secondBodyRequest=(void*)0xAB34,clothRequest=(void*)0xAB35;
  NativeBundle::RetainMemory(bodyRequest,{}, {}, {}, {},"CAB-body");
 NativeBundle::CompleteMemory(bodyRequest,first);
 NativeBundle::RetainMemory(secondBodyRequest,{}, {}, {}, {},"CAB-body");
 NativeBundle::CompleteMemory(secondBodyRequest,second);
 NativeBundle::RetainMemory(clothRequest,{}, {}, {}, {},"CAB-cloth");
 NativeBundle::CompleteMemory(clothRequest,unrelated);
  EiemDemandSharedGraph::Input oldGeneration,newGeneration;
  oldGeneration.name="eff/2/cab-body.ab";oldGeneration.cab="CAB-body";
  newGeneration.name="eff/3/cab-body.ab";newGeneration.cab="CAB-body";
  Require(oldGeneration.name!=newGeneration.name&&
          DemandLoadingProbe::RetirePreviousSharedInput(newGeneration)==2&&unloaded.size()==2&&
         !NativeBundle::memoryBundles.count(first)&&!NativeBundle::memoryBundles.count(second)&&
         NativeBundle::memoryBundles.count(unrelated),
          "generation-specific routes did not retire only the prior containers for their stable source CAB");
  // Removal returns through the ordinary native VFS route, not an EFF path.
  auto enabled=DemandLoadingProbe::sharedInputsEnabled.exchange(true);
  oldGeneration.versionedRoot=true;DemandLoadingProbe::RememberNativeCabAliases(oldGeneration);
  NativeBundle::RetainMemory(bodyRequest,{}, {}, {}, {},"CAB-body");NativeBundle::CompleteMemory(bodyRequest,first);
  void* result=(void*)1;
  Require(!DemandLoadingProbe::SharedVfsLoad(DemandLoadingProbe::SharedVfsHash("CAB-body"),0,false,result)&&!result&&
          !NativeBundle::memoryBundles.count(first)&&NativeBundle::memoryBundles.count(unrelated),
    "1-to-0 native VFS return retained the old synthetic CAB or retired an unrelated Bundle");
  NativeBundle::RetainMemory(bodyRequest,{}, {}, {}, {},"CAB-body");
  Require(DemandLoadingProbe::SharedVfsLoad(DemandLoadingProbe::SharedVfsHash("CAB-body"),0,false,result)&&!result&&
          NativeBundle::memoryRequests.count(bodyRequest),
    "native VFS return fell through while the same CAB was still loading");
  NativeBundle::memoryRequests.erase(bodyRequest);
  NativeBundle::RetainMemory(secondBodyRequest,{}, {}, {}, {},"CAB-body");NativeBundle::CompleteMemory(secondBodyRequest,second);
  Require(DemandLoadingProbe::RetirePreviousSharedInput(newGeneration)==1&&!NativeBundle::memoryBundles.count(second),
    "1-to-0-to-1 did not retire the preceding generation container");
  DemandLoadingProbe::sharedInputsEnabled=enabled;
}
void StreamLifetimeReentryRegression(){
 Reset();auto object=(void*)0xB020;NativeBundle::memoryBundles.emplace(object,NativeBundle::MemoryBundle{RuntimeShapes::Ref::Make(object,false),RuntimeShapes::Ref::Make(source,false)});
 auto original=NativeBundle::memoryBundles.at(object).bundle.handle;std::shared_ptr<uint32_t> replacement;
 NativeBundle::originalUnload=[](void* value,bool destroy){Require(value==(void*)0xB020&&!destroy,"stream release changed native receiver/flag");
  NativeBundle::CollectMemory();NativeBundle::memoryBundles.at(value).bundle=RuntimeShapes::Ref::Make(value,false);
 };
 NativeBundle::Unload(object,false);replacement=NativeBundle::memoryBundles.at(object).bundle.handle;
 NativeBundle::CollectMemory();
 Require(NativeBundle::memoryBundles.count(object)&&NativeBundle::memoryBundles.at(object).bundle.handle==replacement&&original!=replacement,
         "reentrant completion retired a newer stream record at the same native pointer");
 NativeBundle::ReleasedMemory(object,replacement);Require(NativeBundle::memoryBundles.empty(),"release event did not retire its current stream");Reset();
}
void IdleStreamLifetimeRegression(){
 Reset();auto object=(void*)0xB030;
 NativeBundle::memoryBundles.emplace(object,NativeBundle::MemoryBundle{RuntimeShapes::Ref::Make(object,false),RuntimeShapes::Ref::Make(source,false)});
 auto before=aliveCalls;
 for(unsigned i=0;i<1000;++i)NativeBundle::CollectMemory();
 Require(aliveCalls==before,"idle frames repeatedly inspect completed native Bundles");
 NativeBundle::originalUnloadAsync=[](void* value,bool destroy)->void*{Require(value==(void*)0xB030&&destroy,"async release changed native receiver/flag");return createRequest;};
 scheduleDone[createRequest]=false;auto request=NativeBundle::UnloadAsync(object,true);
 Require(request==createRequest&&NativeBundle::memoryBundles.count(object),"async unload prematurely retired backing bytes");
 NativeBundle::CollectMemory();Require(NativeBundle::memoryBundles.count(object),"unfinished async unload retired its stream");
 scheduleDone[createRequest]=true;NativeBundle::CollectMemory();
 Require(NativeBundle::memoryBundles.empty()&&NativeBundle::memoryUnloads.empty()&&!NativeBundle::memoryWork,"completed async unload did not retire backing work");
 auto calls=profiledInvokes;for(unsigned i=0;i<1000;++i)NativeBundle::CollectMemory();Require(profiledInvokes==calls,"idle stream collector invokes managed APIs");
 Reset();
}
void NativeStreamViewRegression(){
 Reset();using namespace EiemInputSpanView;using namespace FullResourceReload;auto stream=(void*)0xB040;
 auto byteClassBefore=NativeBundle::api.byteClass;NativeBundle::api.byteClass=byteClass;
 auto bytes=std::make_shared<const Bytes>(Bytes{1,2,3,4,5});auto view=std::make_shared<const View>(std::vector<Span>{{literalSource,0,5,bytes}},std::vector<size_t>{},ReadRange{});
 auto cursor=std::make_shared<Cursor>(view);std::weak_ptr<Cursor> weak=cursor;
 NativeBundle::viewStreams.clear();NativeBundle::viewStreams.emplace(stream,cursor);NativeBundle::viewStreamsPresent=true;
 auto old=std::make_tuple(NativeBundle::originalStreamRead,NativeBundle::originalStreamSeek,NativeBundle::originalStreamLength);
 NativeBundle::originalStreamRead=[](void*,int32_t offset,int32_t count,void* value,void* result,void* info){Require(value==(void*)0xB041&&offset==0&&count==1&&info==(void*)0xB042,"unregistered stream Read arguments changed");*(int32_t*)result=17;};
 NativeBundle::originalStreamSeek=[](int64_t offset,uint32_t origin,void* value,void* result,void* info){Require(value==(void*)0xB041&&offset==-3&&origin==2&&info==(void*)0xB042,"unregistered stream Seek arguments changed");*(int64_t*)result=19;};
 NativeBundle::originalStreamLength=[](void* value,void* result,void* info){Require(value==(void*)0xB041&&info==(void*)0xB042,"unregistered stream Length arguments changed");*(int64_t*)result=23;};
 auto array=NativeBundle::Array(Bytes(9,0xAA));int32_t count=0;int64_t value=0;
 NativeBundle::StreamLength(stream,&value,nullptr);Require(value==5,"registered native view length differs");
 NativeBundle::StreamRead(array.Get(),2,3,stream,&count,nullptr);Require(count==3&&std::memcmp((char*)array.Get()+34,"\1\2\3",3)==0&&*((unsigned char*)array.Get()+33)==0xAA&&*((unsigned char*)array.Get()+37)==0xAA,"native view Read wrote beyond its array slice");
 NativeBundle::StreamSeek(-2,2,stream,&value,nullptr);Require(value==3,"native view end-relative seek differs");
 NativeBundle::StreamRead(array.Get(),1,5,stream,&count,nullptr);Require(count==2&&std::memcmp((char*)array.Get()+33,"\4\5",2)==0,"native view EOF read differs");
 NativeBundle::StreamSeek(0,0,stream,&value,nullptr);NativeBundle::StreamRead(array.Get(),8,2,stream,&count,nullptr);Require(count==0&&cursor->Seek(0,1)==0,"invalid native view read advanced its position");
 NativeBundle::StreamRead(array.Get(),0,1,(void*)0xB041,&count,(void*)0xB042);Require(count==17,"unregistered native stream bypassed its original reader");
 NativeBundle::StreamSeek(-3,2,(void*)0xB041,&value,(void*)0xB042);Require(value==19,"unregistered native stream bypassed its original seek");
 NativeBundle::StreamLength((void*)0xB041,&value,(void*)0xB042);Require(value==23,"unregistered native stream bypassed its original length");
 NativeBundle::RetainMemory(createRequest,RuntimeShapes::Ref::Make(stream,false),{},cursor);cursor.reset();NativeBundle::CompleteMemory(createRequest,bundle);Require(!weak.expired()&&NativeBundle::StreamView(stream),"native completion retired a lazy view cursor");
 NativeBundle::ReleasedMemory(bundle,NativeBundle::MemoryIdentity(bundle));Require(weak.expired()&&!NativeBundle::StreamView(stream)&&!NativeBundle::viewStreamsPresent,"native unload retained a retired view cursor");
 NativeBundle::api.byteClass=byteClassBefore;NativeBundle::viewStreams.clear();NativeBundle::viewStreamsPresent=false;
 std::tie(NativeBundle::originalStreamRead,NativeBundle::originalStreamSeek,NativeBundle::originalStreamLength)=old;array={};Reset();
}
void LatestPublicationRegression(){
 using namespace FullResourceReload;
 enabled=true;RuntimeShapes::enabled=true;pending.reset();
 auto prepared=Prepare();prepared->pointer={std::string(64,'A'),std::string(64,'B')};
 attempt=std::make_unique<Attempt>();attempt->prepared=prepared;attempt->phase=Phase::Ready;
 auto ticket=std::make_shared<Ticket>();ticket->pointer=prepared->pointer;ticket->clock=NativeBundle::Clock();ticket->controls=prepared->controls;ticket->config=prepared->config;
 std::atomic_store(&requested,std::shared_ptr<const Ticket>(ticket));
 std::atomic_store(&latest,std::make_shared<const EiemOfflinePackage::Pointer>(EiemOfflinePackage::Pointer{std::string(64,'C'),std::string(64,'D')}));
 Frame();Require(attempt->phase==Phase::Ready&&!removeCalls&&!loadCalls,"F10 committed an older ready candidate after newer publication");
 ticket->pointer={};std::atomic_store(&requested,std::shared_ptr<const Ticket>(ticket));Frame();Require(attempt->phase==Phase::Ready&&!removeCalls,"waiting offline build exposed the previous candidate");
 // A publication or newer F10 arriving between owner discovery and rebuild
 // must also prevent an old candidate from touching the live model.
 for(auto phase:{Phase::Owners,Phase::Rebuild,Phase::UIWait}){attempt->phase=phase;bool refused=false;try{Step(*attempt);}catch(const std::exception&){refused=true;}
  Require(refused&&!removeCalls&&!loadCalls,"superseded candidate mutated the owner after ticket consumption");}
 std::atomic_store(&latest,std::make_shared<const EiemOfflinePackage::Pointer>(prepared->pointer));
 attempt->requestClock=1;ticket->clock=2;attempt->phase=Phase::Rebuild;bool refused=false;try{Step(*attempt);}catch(const std::exception&){refused=true;}
 Require(refused&&!removeCalls,"older F10 mutated an owner after a newer waiting request");
 attempt.reset();std::atomic_store(&requested,std::shared_ptr<const Ticket>{});std::atomic_store(&latest,std::shared_ptr<const EiemOfflinePackage::Pointer>{});enabled=false;
}
void StartupNoWorldRegression(){
 using namespace FullResourceReload;
 struct Cleanup {~Cleanup(){attempt.reset();pending.reset();std::atomic_store(&requested,std::shared_ptr<const Ticket>{});std::atomic_store(&latest,std::shared_ptr<const EiemOfflinePackage::Pointer>{});enabled=false;Reset();}}cleanup;
 Reset();enabled=true;RuntimeShapes::enabled=true;auto prepared=Prepare();
 prepared->pointer={std::string(64,'A'),std::string(64,'B')};pending=prepared;
 std::atomic_store(&requested,std::shared_ptr<const Ticket>{});std::atomic_store(&latest,std::make_shared<const EiemOfflinePackage::Pointer>(prepared->pointer));
 for(unsigned i=0;i<128;++i)Frame();
 Require(attempt&&attempt->phase==Phase::AwaitRequest&&!leaseRequests&&!opened&&!removeCalls,"startup without F10 submitted extra resource requests");
 auto ticket=std::make_shared<Ticket>();ticket->pointer=prepared->pointer;ticket->clock=NativeBundle::Clock();ticket->config=prepared->config;ticket->controls=prepared->controls;
 std::atomic_store(&requested,std::shared_ptr<const Ticket>(ticket));
 Frame();Require(!leaseRequests&&!removeCalls&&attempt->selectedRoots.empty(),"F10 proactively loaded an unvisited original prefab");
}
void BackgroundReadyRegression(){
 using namespace FullResourceReload;
 struct Cleanup {~Cleanup(){attempt.reset();pending.reset();std::atomic_store(&requested,std::shared_ptr<const Ticket>{});std::atomic_store(&latest,std::shared_ptr<const EiemOfflinePackage::Pointer>{});enabled=false;Reset();}}cleanup;
 Reset();enabled=true;RuntimeShapes::enabled=true;RecordPart();done=1;
 auto file=std::filesystem::temp_directory_path()/("eff-background-"+std::to_string(GetCurrentProcessId()));EiemResourceReloadPlan::Save(file,{1,2,3,4});
 struct FileCleanup {std::filesystem::path file;~FileCleanup(){FullResourceReload::attempt.reset();FullResourceReload::pending.reset();std::atomic_store(&FullResourceReload::activeNative,std::shared_ptr<Attempt>{});std::filesystem::remove(file);}}files{file};
 auto previousApi=NativeBundle::api;auto previousNew=il2cpp_object_new;
 struct ApiCleanup{NativeBundle::Api api;decltype(il2cpp_object_new) allocate;~ApiCleanup(){NativeBundle::api=api;il2cpp_object_new=allocate;}}apiCleanup{previousApi,previousNew};
 auto prepared=Prepare();auto plan=std::make_shared<EiemResourceReloadPlan::Plan>(*prepared->plan);
 plan->inputs.push_back({"input.vfs",{},"bundle",file,{}});plan->inputs.push_back({"later.vfs",{},"later-bundle",file,{}});plan->closure={0,1};plan->inputDependencies={{},{}};plan->roots.push_back(plan->roots.front());plan->roots.back().path="assets/other.prefab";plan->roots.back().input=1;
 prepared->plan=plan;prepared->files.emplace(0,std::make_shared<NativeBundle::FileHold>(file));prepared->files.emplace(1,prepared->files.at(0));NativeBundle::api.load=(void*)50;
 NativeBundle::api.byteClass=byteClass;NativeBundle::api.streamClass=(void*)0xBA11;NativeBundle::api.streamCtor=(void*)88;NativeBundle::api.nativeStreamCtor=nullptr;
 NativeBundle::api.streamIcall=[](void*,uint32_t,uint32_t)->void*{return (void*)(uintptr_t(0x9000)+ ++opened);};
 il2cpp_object_new=[](void* klass)->void*{Require(klass==(void*)0xBA11,"late-root stream class differs");auto b=std::make_unique<Bytes>(8);auto p=b->data();storage.push_back(std::move(b));return p;};
 prepared->pointer={std::string(64,'A'),std::string(64,'B')};pending=prepared;
 std::atomic_store(&requested,std::shared_ptr<const Ticket>{});std::atomic_store(&latest,std::make_shared<const EiemOfflinePackage::Pointer>(prepared->pointer));
 for(unsigned frame=0;frame<256;++frame){for(auto& r:scheduleDone)r.second=true;Frame();}
 Require(attempt&&attempt->phase==Phase::Ready&&opened==1&&!attempt->bundles.count(1),
         "candidate stayed idle until F10, putting all native loads on the refresh path");
 Require(!removeCalls&&!loadCalls&&generation==2&&std::atomic_load(&routes)->empty(),
         "background preparation exposed resources or rebuilt a live model before F10");
 Require(leaseRequests==1&&attempt->selectedRoots.size()==1&&!attempt->assets.at(1).prefab.Get(),"preparation loaded every offline root instead of only the game's loaded prefab");
 auto loaded=opened,leased=leaseRequests;auto ticket=std::make_shared<Ticket>();ticket->pointer=prepared->pointer;
 ticket->clock=NativeBundle::Clock();ticket->config=prepared->config;ticket->controls=prepared->controls;
 std::atomic_store(&requested,std::shared_ptr<const Ticket>(ticket));
 for(unsigned frame=0;frame<8&&attempt->phase!=Phase::Passed;++frame)Frame();
 Require(attempt->phase==Phase::Passed&&opened==loaded&&leaseRequests==leased&&animationRebinds==1,
         "F10 repeated resource requests instead of committing the prepared native graph: "+attempt->error);
 resourceLabel="assets/other.prefab";resourceSource=unrelatedRoot;fixtureProxyHash=std::hash<std::string>{}(resourceLabel);
 ProxyPreload(instance,false,nullptr);
 Require(opened==loaded+1&&attempt->bundles.at(1).done,"later character did not open only its missing native Bundle");
 Require(proxyCloneResult==lazyRoot&&attempt->assets.at(1).prefab.Get()==lazyCandidate&&leaseRequests==leased+1&&!proxyContext,
         "game's inlined AssetProxy prefab creation bypassed the offline candidate for a later character");
 Require(ResourceGet(leaseHandle,nullptr)==lazyCandidate&&leaseRequests==leased+1,"ordinary resource handle did not reuse the prepared later-character route");
 instanceHandle=true;Require(ResourceGet(leaseHandle,nullptr)==unrelatedRoot,"an instantiated GameObject handle was replaced with a prefab asset");instanceHandle=false;
 proxyCloneResult=nullptr;ProxyPreload(instance,true,nullptr);Require(proxyCloneResult==lazyRoot&&!proxyContext,"async prefab creation lost the committed candidate or leaked caller context");
 Require(Clone(unrelatedRoot)==lazyRoot,"later source prefab did not register its exact clone route");
}
void OfflineRejectionRegression(){
 using namespace FullResourceReload;Reset();auto previousGame=gameDirectory;auto previousSet=preparedCompiledSet;auto previousDisk=diskPrepared;bool previousActive=active;
 auto folder=std::filesystem::absolute("bin")/("compiled-reject-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));Require(std::filesystem::create_directory(folder),"compiled reject fixture exists");
 struct Cleanup{std::filesystem::path game,folder;std::shared_ptr<const EiemCompiledModSet::Set> set;std::shared_ptr<Prepared> disk;bool wasActive;~Cleanup(){attempt.reset();pending.reset();preparedCompiledSet=set;diskPrepared=disk;gameDirectory=game;active=wasActive;enabled=false;std::atomic_store(&requested,std::shared_ptr<const Ticket>{});std::atomic_store(&latest,std::shared_ptr<const EiemOfflinePackage::Pointer>{});std::filesystem::remove_all(folder);Reset();}}cleanup{previousGame,folder,previousSet,previousDisk,previousActive};
 gameDirectory=folder;active=true;enabled=true;preparedCompiledSet.reset();diskPrepared.reset();auto mod=folder/"plugin/mods/New";std::filesystem::create_directories(mod);EiemResourceReloadPlan::Save(mod/"mod.ini",{'b','a','d'});
 auto prepared=Test::Prepare();prepared->pointer={std::string(64,'A'),std::string(64,'B')};attempt=std::make_unique<Attempt>();attempt->prepared=prepared;attempt->phase=Phase::Ready;
 for(bool trigger:{false,true}){auto ticket=std::make_shared<Ticket>();ticket->pointer=prepared->pointer;std::atomic_store(&requested,std::shared_ptr<const Ticket>(ticket));std::atomic_store(&latest,std::make_shared<const EiemOfflinePackage::Pointer>(prepared->pointer));
  PollOffline(trigger);Require(!std::atomic_load(&requested)&&!std::atomic_load(&latest),"uncompiled Mod retained a commit ticket");Frame();Require(attempt->phase==Phase::Ready&&!removeCalls&&!loadCalls,"failed compiled graph committed old candidate");}
}
void CompiledSnapshotRegression(){
 using namespace FullResourceReload;Reset();auto previousGame=gameDirectory;auto previousDisk=diskPrepared;auto previousSet=preparedCompiledSet;auto previousPointer=lastPrepared;bool previousActive=active;
 auto folder=std::filesystem::absolute("bin")/("compiled-snapshot-fixture-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));Require(std::filesystem::create_directory(folder),"snapshot fixture already exists");
 struct Cleanup {std::filesystem::path game,folder;std::shared_ptr<Prepared> disk;std::shared_ptr<const EiemCompiledModSet::Set> set;EiemOfflinePackage::Pointer pointer;bool activeBefore;~Cleanup(){attempt.reset();pending.reset();diskPrepared=disk;preparedCompiledSet=set;lastPrepared=pointer;gameDirectory=game;active=activeBefore;enabled=false;std::atomic_store(&requested,std::shared_ptr<const Ticket>{});std::atomic_store(&latest,std::shared_ptr<const EiemOfflinePackage::Pointer>{});std::filesystem::remove_all(folder);Reset();}}cleanup{previousGame,folder,previousDisk,previousSet,previousPointer,previousActive};
 gameDirectory=folder;active=true;enabled=true;std::filesystem::create_directories(folder/"plugin/mods");auto file=folder/"snapshot";EiemResourceReloadPlan::Save(file,{1,2,3});
 auto ready=std::make_shared<EiemCompiledModSet::Set>();ready->pointer={std::string(64,'A'),std::string(64,'B')};ready->manifest.plan.key=ready->pointer.key;ready->files.emplace(file,FileStamp(file));preparedCompiledSet=ready;
 auto before=std::make_shared<Prepared>();before->pointer=preparedCompiledSet->pointer;before->plan=std::make_shared<const Plan>(preparedCompiledSet->manifest.plan);before->graph=std::make_shared<const std::vector<Package>>();before->authorFiles.emplace(file,InputFileStamp{});before->rules=EiemCompiledModSet::Context(preparedCompiledSet);diskPrepared=before;lastPrepared=before->pointer;
 attempt=std::make_unique<Attempt>();attempt->prepared=before;attempt->phase=Phase::Ready;
 PollCompiled(true);Require(diskPrepared!=before&&AuthorFilesUnchanged(*diskPrepared)&&std::atomic_load(&requested),"same-content re-export retained stale author stamps and rejected F10");
 // Native candidate identity is unchanged. Refresh its verified author
 // snapshot without losing the ready model or repeating native loads.
 std::atomic_store(&requested,std::shared_ptr<const Ticket>{});Frame();Require(attempt->phase==Phase::Ready&&AuthorFilesUnchanged(*attempt->prepared)&&!pending&&!opened&&!leaseRequests&&!removeCalls&&!loadCalls,"same-key pending candidate discarded the new snapshot or repeated native work");
 EiemResourceReloadPlan::Save(file,{1,2,3,4});Require(!AuthorFilesUnchanged(*attempt->prepared),"actual post-preflight file edits bypassed the snapshot guard");
}
void RetirementRegression(){
 using namespace FullResourceReload;Reset();
 Attempt a;a.prepared=Prepare();a.exposed=true;
 Bundle b;b.done=true;b.owned=true;b.object=RuntimeShapes::Ref::Make(bundle,false);a.bundles.emplace(0,b);
 Lease l;l.done=true;l.shared=true;l.handle=RuntimeShapes::Ref::Make(leaseHandle,false);a.leases.push_back(l);
 RetireGeneration(a);Require(unloadCalls==1&&!disposeCalls&&a.bundles.empty()&&!a.prepared,"superseded generation retained containers or destroyed shared leases");
 RetireGeneration(a);Require(unloadCalls==1,"generation retirement repeated Unload");
 Reset();
}

}
namespace Test {
void FullFrameRegression(bool display,bool vanilla=false,bool pristine=false,bool generic=false){
 using namespace FullResourceReload;Reset();enabled=true;RuntimeShapes::enabled=true;BindWorld();done=1;
 auto file=std::filesystem::temp_directory_path()/("eff-frame-"+std::to_string(GetCurrentProcessId()));EiemResourceReloadPlan::Save(file,{1,2,3,4});
 auto previousGame=gameDirectory,fixtureGame=file.parent_path()/(file.filename().u8string()+"-game");
 struct RestoreGame{std::filesystem::path previous,folder,parent;bool used;~RestoreGame(){gameDirectory=previous;if(used&&folder.parent_path()==parent)std::filesystem::remove_all(folder);}}restoreGame{previousGame,fixtureGame,file.parent_path(),generic};
 if(generic){Require(std::filesystem::create_directory(fixtureGame),"generic game fixture exists");auto root=fixtureGame/"plugin/mods/Generic";std::filesystem::create_directories(root);std::ofstream ini(root/"mod.ini",std::ios::binary);ini<<"[Mod]\nformat=2\nid=Generic\n[Constants]\n";Require(bool(ini),"generic Mod INI fixture could not be written");ini.close();gameDirectory=fixtureGame;}
 {
  auto prepared=Prepare();auto plan=std::make_shared<EiemResourceReloadPlan::Plan>(*prepared->plan);
  if(pristine){plan->composed=true;plan->parts.clear();plan->materials.clear();plan->roots.front().markers.clear();
   plan->roots.front().assembly.sources.front().targets.front().marker.clear();
  }
  if(generic){plan->composed=true;plan->parts.clear();plan->materials.clear();plan->roots.front().markers.clear();plan->roots.front().assembly={};
   Package package;package.id="Generic";package.root=std::filesystem::canonical(fixtureGame/"plugin/mods/Generic");auto resource=std::make_shared<EiemDirectory::Resource>();resource->kind=37;package.resources.emplace("resources/component.bin",resource);
   prepared->controls.graph=std::make_shared<const std::vector<Package>>(std::vector<Package>{package});prepared->graph=prepared->controls.graph;
  }
  plan->inputs.push_back({"input-001.vfs",{},"bundle",file,{}});plan->closure={0};plan->inputDependencies={{}};prepared->plan=plan;
  prepared->files.emplace(0,std::make_shared<NativeBundle::FileHold>(file));prepared->pointer={std::string(64,'A'),std::string(64,'B')};pending=prepared;
  std::atomic_store(&latest,std::make_shared<const EiemOfflinePackage::Pointer>(prepared->pointer));NativeBundle::api.load=(void*)50;
  for(unsigned repeat=0;repeat<8;++repeat){
   // Exercise the real discovery -> rebuild call chain with Unity's spelling,
   // rather than only testing the path comparison helper in isolation.
   const char* paths[]={"assets/model.prefab","Assets/Model.prefab","ASSETS\\MODEL.prefab"};
   modelPath=paths[repeat%3];
   if(!repeat){generation=2;currentRoot=oldRoot;animationRoot=oldRoot;RuntimeControls::Spec spec;spec.marker="marker";RuntimeControls::specs.emplace("marker",spec);BindWorld();}
   sceneRenderers={oldRenderer,unrelatedRenderer};
   if(vanilla||generic){RuntimeShapes::bound.clear();RuntimeControls::specs.clear();}
   RecordPart(!display);
   auto fresh=Prepare();auto ticket=std::make_shared<Ticket>();ticket->pointer=prepared->pointer;ticket->clock=NativeBundle::Clock();ticket->config=fresh->config;ticket->controls=fresh->controls;
   if(generic)ticket->controls=RuntimeControls::Prepare(prepared->graph,EiemGlobalConfig{});
   std::atomic_store(&requested,std::shared_ptr<const Ticket>(ticket));
   if(repeat)Frame();
   for(unsigned frame=0;frame<100&&generation==2;++frame){for(auto& request:scheduleDone)request.second=true;Frame();}
   Require(attempt&&attempt->phase==Phase::Passed&&generation==3&&currentRoot==newRoot,"F10 Frame did not complete native load -> prefab verify -> discover -> game-owned rebuild -> commit: display="+std::to_string(display)+" repeat="+std::to_string(repeat)+" phase="+std::to_string(attempt?int(attempt->phase):-1)+" reason="+(attempt?attempt->error:"no attempt"));
   Require(leaseRequests==1&&opened==1&&removeCalls==1&&discardCalls==1&&loadCalls==1&&!std::atomic_load(&requested),"unchanged Frame restarted native load or model lifecycle");
   Require(followCalls==(display?0u:1u),"display/world follow lifecycle differs");
   Require(animationRebinds==(display?0u:1u)&&(!display?animationRoot==newRoot:true),"full Frame reported success without animation rebind");
  }
  attempt.reset();pending.reset();sourceLeases.clear();liveParts.clear();std::atomic_store(&requested,std::shared_ptr<const Ticket>{});enabled=false;Reset();
 }
 std::filesystem::remove(file);
}
void StartupAlreadyPublishedRegression(){
 using namespace FullResourceReload;Reset();
 auto previousRules=std::atomic_load(&Entry::resourceRules);auto previousEnabled=enabled.load();
 struct Cleanup{std::shared_ptr<EiemPrefabRules::Context> rules;bool wasEnabled;~Cleanup(){
  attempt.reset();pending.reset();std::atomic_store(&requested,std::shared_ptr<const Ticket>{});
  std::atomic_store(&Entry::resourceRules,std::move(rules));enabled=wasEnabled;Reset();
 }}cleanup{previousRules,previousEnabled};
 enabled=true;BindWorld();RecordPart();
 auto prepared=Prepare();auto plan=std::make_shared<EiemResourceReloadPlan::Plan>(*prepared->plan);
 plan->key=std::string(64,'C');prepared->plan=plan;prepared->pointer={plan->key,std::string(64,'D')};
 std::atomic_store(&Entry::resourceRules,std::make_shared<EiemPrefabRules::Context>(plan,Package{},[](size_t,bool){throw std::runtime_error("startup snapshot replayed published input");return Bytes{};}));
 std::atomic_store(&latest,std::make_shared<const EiemOfflinePackage::Pointer>(prepared->pointer));pending=prepared;
 Frame();
 Require(attempt&&attempt->phase==Phase::Passed&&!opened&&!leaseRequests&&!loadCalls&&!removeCalls,
         "startup snapshot prewarmed a duplicate set of already published resources");
 for(unsigned repeat=0;repeat<3;++repeat){
  auto ticket=std::make_shared<Ticket>();ticket->pointer=prepared->pointer;ticket->clock=NativeBundle::Clock();ticket->config=prepared->config;ticket->controls=prepared->controls;
  std::atomic_store(&requested,std::shared_ptr<const Ticket>(ticket));Frame();
  Require(!std::atomic_load(&requested)&&generation==2&&currentRoot==oldRoot&&animationRoot==oldRoot&&
          !opened&&!leaseRequests&&!loadCalls&&!removeCalls&&!std::atomic_load(&activeNative),
          "first or repeated unchanged F10 recreated startup resources/models");
 }
 prepared->authorFiles.emplace(std::filesystem::temp_directory_path()/"eff-nonexistent-startup-author",InputFileStamp{});
 auto ticket=std::make_shared<Ticket>();ticket->pointer=prepared->pointer;ticket->config=prepared->config;
 std::atomic_store(&requested,std::shared_ptr<const Ticket>(ticket));Frame();
 Require(!std::atomic_load(&requested)&&generation==2&&!opened&&!removeCalls,
         "unchanged startup F10 bypassed its author-file preflight");
 auto changed=Prepare();auto changedPlan=std::make_shared<EiemResourceReloadPlan::Plan>(*changed->plan);
 changedPlan->key=std::string(64,'E');changed->plan=changedPlan;changed->pointer={changedPlan->key,std::string(64,'F')};
 std::atomic_store(&latest,std::make_shared<const EiemOfflinePackage::Pointer>(changed->pointer));pending=changed;done=0;Frame();
 Require(attempt&&attempt->phase==Phase::Leases&&leaseRequests==1&&generation==2,
         "a new resource identity was mistaken for the published startup set");
}
void MembershipPreflightRegression(){
 using namespace FullResourceReload;Reset();
 auto folder=std::filesystem::temp_directory_path()/("eff-membership-"+std::to_string(GetCurrentProcessId()));
 auto previousGame=gameDirectory;gameDirectory=folder;auto mods=folder/"plugin/mods";std::filesystem::create_directories(mods);
 struct Cleanup {std::filesystem::path folder,game;~Cleanup(){gameDirectory=game;std::filesystem::remove_all(folder);}}cleanup{folder,previousGame};
 auto a=MakeAttempt();a.prepared->graph=std::make_shared<const std::vector<Package>>();
 Require(AuthorFilesUnchanged(*a.prepared),"empty installed Mod set failed metadata preflight");
 std::filesystem::create_directory(mods/"NewCharacter");EiemResourceReloadPlan::Save(mods/"NewCharacter/mod.ini",{'x'});
 auto original=std::atomic_load(&published);auto selection=RuntimeControls::selectedCharacter;auto revision=RuntimeControls::revision;
 bool refused=false;try{Rebuild(a);}catch(const std::exception&){refused=true;}
 Require(refused&&!removeCalls&&!loadCalls&&generation==2&&std::atomic_load(&published)==original&&RuntimeControls::selectedCharacter==selection&&RuntimeControls::revision==revision,"membership changed after preflight published stale graph or controls");
 Reset();
}
void PristineIdentityRegression(){
 using namespace FullResourceReload;Reset();auto a=MakeAttempt();auto plan=std::make_shared<Plan>(*a.prepared->plan);
 plan->composed=true;plan->parts.clear();plan->materials.clear();plan->roots.front().markers.clear();
 plan->roots.front().assembly.sources.front().targets.front().marker.clear();
 a.prepared->plan=plan;ignoreCandidate=true;bool refused=false;try{Rebuild(a);}catch(const std::exception&){refused=true;}
 Require(refused&&generation==2&&currentRoot==restoredRoot&&MeshProfile(currentRoot)==a.owners.front().originalMeshes,"last Mod deletion accepted the old native Mesh despite candidate route");Reset();
}
void ModSetCommitRegression(){
 using namespace FullResourceReload;
 auto mod=[](const std::string& id){Package p;p.id=id;p.root=std::filesystem::path("fixture")/id;p.targetIndex[{"assets/entity/actor/girl/fixture"+std::string(id=="A"? "a":"b")+"/body.asset","body"}]="body";p.defaults={{"$switch",0}};p.persistent={"$switch"};p.bindings.push_back({"style","$switch","cycle",{VK_NUMPAD1,0},{0,1},1});return p;};
 auto graph=[](std::vector<Package> p){return std::make_shared<const std::vector<Package>>(std::move(p));};
 auto empty=graph({});auto initial=RuntimeControls::Prepare(empty,EiemGlobalConfig{});RuntimeControls::Swap(initial);std::atomic_store(&published,empty);
 for(const auto& packages:std::vector<std::vector<Package>>{{mod("A")},{mod("A"),mod("B")},{mod("A")},{},{mod("B")}}){
  Reset();auto next=graph(packages);auto a=MakeAttempt();a.prepared->controls=RuntimeControls::Prepare(next,EiemGlobalConfig{});
  if(packages.empty()){auto plan=std::make_shared<Plan>(*a.prepared->plan);plan->composed=true;plan->parts.clear();plan->materials.clear();plan->roots.front().markers.clear();
   plan->roots.front().assembly.sources.front().targets.front().marker.clear();
   a.prepared->plan=plan;
  }
  auto before=std::atomic_load(&published);auto selection=RuntimeControls::selectedCharacter;auto panel=RuntimeControls::panel.Read();auto revision=RuntimeControls::revision;
  auto failed=MakeAttempt();failed.prepared->controls=RuntimeControls::Prepare(next,EiemGlobalConfig{});rejectVertex=true;bool refused=false;try{Rebuild(failed);}catch(const std::exception&){refused=true;}
  Require(refused&&std::atomic_load(&published)==before&&RuntimeControls::selectedCharacter==selection&&RuntimeControls::panel.Read()==panel&&RuntimeControls::revision==revision,"failed Mod membership transaction published controls or selection");
  rejectVertex=false;currentRoot=oldRoot;removeCalls=discardCalls=loadCalls=0;
  Rebuild(a);Require(a.phase==Phase::Passed&&std::atomic_load(&published)==next&&RuntimeControls::controlGraph==next&&RuntimeControls::panel.Read()->graph==next,"Mod membership native commit did not atomically publish graph/UI");
  Require(RuntimeControls::selectedCharacter==(packages.empty()?"":packages.front().id=="A"?"fixturea":"fixtureb"),"Mod membership native commit default/fallback selection differs");
  if(packages.size()==2){RuntimeControls::selectedCharacter="fixtureb";RuntimeControls::PublishPanel();}
 }
 RuntimeControls::controlGraph.reset();RuntimeControls::keys.clear();RuntimeControls::variables.clear();RuntimeControls::selectedCharacter.clear();RuntimeControls::panel.Publish({});Reset();
}
}
void AssemblyAddressRegression(){
 using namespace Test;using namespace FullResourceReload;
 Reset();auto prepared=Test::Prepare();auto expected=prepared->plan->roots.front();
 VerifyAssemblyPrefab(candidate,expected);
 auto reject=[&](auto edit){auto broken=expected;edit(broken);bool failed=false;try{VerifyAssemblyPrefab(candidate,broken);}catch(const std::exception&){failed=true;}Require(failed,"invalid serialized Renderer address map accepted");};
 reject([](auto& root){root.assembly.sources.front().targets.front().renderer.component=1;});
 reject([](auto& root){root.assembly.sources.front().targets.front().marker="foreign";});
 reject([](auto& root){root.assembly.sources.front().targets.front().bones.front()=EiemRenderAssemblyDescription::Segment("marker",0);});
 reject([](auto& root){root.assembly.sources.front().targets.front().root=EiemRenderAssemblyDescription::Segment("marker",0);});
 Reset();
}
void SerializedBoneAddressRegression(){
 using namespace Test;using namespace FullResourceReload;
 Reset();auto prepared=Test::Prepare();auto plan=*prepared->plan;
 // A story/low-LOD prefab can bind the same Mesh bone hash to a native
 // Transform whose path differs from the author skeleton. The offline
 // descriptor records that actual binding, including its exact slot order.
 plan.parts.at("marker").bones[0]="Root/Bip001/AuthorBone";
 VerifyPrefab(candidate,plan,plan.roots.front());
 auto reject=[&](auto broken){bool failed=false;try{VerifyPrefab(candidate,broken,broken.roots.front());}catch(const std::exception&){failed=true;}Require(failed,"incorrect native bone address or legacy author path accepted");};
 auto wrong=plan;wrong.roots.front().assembly.sources.front().targets.front().bones.front()=EiemRenderAssemblyDescription::Segment("Root",0)+EiemRenderAssemblyDescription::Segment("Bip001",0)+EiemRenderAssemblyDescription::Segment("Left",0)+EiemRenderAssemblyDescription::Segment("Bone",0);reject(wrong);
 auto legacy=plan;legacy.roots.front().assembly.sources.clear();reject(legacy);
 legacy.parts.at("marker").bones[0]="Root/Bip001/Bone";VerifyPrefab(candidate,legacy,legacy.roots.front());Reset();
}
void MaterialShaderRegression(){
 using namespace Test;using namespace FullResourceReload;
 Reset();api.shaderSupported=(void*)130;api.materialPassCount=(void*)131;auto prepared=Test::Prepare();
 VerifyPrefab(candidate,*prepared->plan,prepared->plan->roots.front());
 auto reject=[&]{bool failed=false;try{VerifyPrefab(candidate,*prepared->plan,prepared->plan->roots.front());}catch(const std::exception&){failed=true;}Require(failed,"live Shader object incorrectly accepted unsupported/error/zero-pass material");};
 shaderSupported=false;reject();shaderSupported=true;shaderPasses=0;reject();shaderPasses=2;shaderLabel="Hidden/InternalErrorShader";reject();shaderLabel="Fixture/Character";
 api.shaderSupported=api.materialPassCount=nullptr;Reset();
}
void WeaponMountBeforeReloadRegression(){
 using namespace Test;using namespace FullResourceReload;
 Reset();auto attempt=MakeAttempt();CaptureConsumers(attempt.owners.front());Rebuild(attempt);
 Require(attempt.phase==Phase::Passed&&weaponRequestMountRoot==currentRoot,"weapon async reload captured retired model mounts before UpdateAllWeaponMountPoint");
 Require(consumerCalls==std::vector<int>{155,70,68,74,72,71},"native perform/model/audio/mount/weapon lifecycle order differs from game");
 Reset();auto rollback=MakeAttempt();CaptureConsumers(rollback.owners.front());ignoreCandidate=true;bool refused=false;try{Rebuild(rollback);}catch(const std::exception&){refused=true;}
 Require(refused&&currentRoot==restoredRoot&&weaponRequestMountRoot==restoredRoot,"weapon reload on rollback captured retired model mounts");
 Require(consumerCalls==std::vector<int>{155,70,155,70,68,74,72,71},"rollback perform/audio/mount/weapon lifecycle order differs from game");Reset();
}
void StartupDependencyRegression(){
 using namespace EiemBundleDependencies;
 EiemBundleDependencies::Keys current{{1,{3}},{2,{4}},{3,{5}},{5,{3}}};std::map<uint64_t,std::vector<uint64_t>> vanilla{{3,{6}},{4,{7}},{6,{}}};
 auto edges=[&](uint64_t key){auto found=current.find(key);return found==current.end()?std::vector<uint64_t>{}:found->second;};
 unsigned queries=0;auto native=[&](uint64_t key){++queries;return vanilla[key];};
 auto direct=Added(1,{2},true,edges,native);Require(direct==std::vector<uint64_t>{3}&&queries==0,"direct dependencies opened resources or flattened native dependencies");
 auto all=Added(1,{2},false,edges,native);Require(all==std::vector<uint64_t>({3,6,4,7,5}),"startup full dependencies omitted foreign material/native transitive dependencies");
 Require(Added(1,{2,3,6,4,7,5},false,edges,native).empty(),"startup dependencies duplicated existing game entries");
 auto old=current;current={{1,{9}}};Require(Added(1,{},true,edges,native)==std::vector<uint64_t>{9},"new Mod set did not use new dependency edges");
 auto retained=[&](uint64_t key){auto found=old.find(key);return found==old.end()?std::vector<uint64_t>{}:found->second;};
 Require(Added(1,{},true,retained,native)==std::vector<uint64_t>{3},"loaded original bundle lost its dependency snapshot after F10");
 current.clear();Require(Added(1,{2},false,edges,native).empty(),"empty Mod set retained new dependency rules");
}
bool NativeDependencyQuery(void*,uint64_t key,void* list,void*){
 auto& output=Test::dependencyLists.at(list);auto found=Test::nativeDependencyLists.find(key);if(found==Test::nativeDependencyLists.end())return false;output.insert(output.end(),found->second.begin(),found->second.end());return true;
}
void StartupDependencyListBindingRegression(){
 using namespace Test;namespace D=StartupDependencies;
 struct MethodRow {MInfo info{};const char* name;const char* result;const char* parameter;void* klass=(void*)700;const char* second=nullptr;};
 static MethodRow rows[]={{{},".ctor","System.Void",nullptr},{{},".ctor","System.Void","System.Int32"},
  {{},"Add","System.Void","System.UInt64"},{{},"System.Collections.IList.Add","System.Int32","System.Object"},
  {{},".ctor","System.Void","Test.ObjectPool<Test.PooledList<System.UInt64>>",(void*)701,"System.Int32"},
  {{},"Allocate","Test.PooledList<System.UInt64>",nullptr,(void*)702},{{},"Dispose","System.Void",nullptr,(void*)701}};
 static unsigned allocated=0,disposed=0;allocated=disposed=0;static int pool;
 Reset();propertyElementWidth=8;auto oldApi=D::api;std::map<void*,D::PoolBinding> oldPools;
 {std::lock_guard<std::mutex> lock(D::poolMutex);oldPools=D::manifestPools;D::manifestPools.clear();}
 auto previous=std::make_tuple(il2cpp_class_get_methods,il2cpp_method_get_name,il2cpp_method_get_param_count,
  il2cpp_method_get_flags,il2cpp_method_get_return_type,il2cpp_method_get_param,il2cpp_type_get_name,
  il2cpp_object_new,il2cpp_value_box,il2cpp_runtime_invoke,il2cpp_class_get_parent,il2cpp_field_get_value,il2cpp_object_get_class);
 auto restore=[&]{std::tie(il2cpp_class_get_methods,il2cpp_method_get_name,il2cpp_method_get_param_count,
  il2cpp_method_get_flags,il2cpp_method_get_return_type,il2cpp_method_get_param,il2cpp_type_get_name,
  il2cpp_object_new,il2cpp_value_box,il2cpp_runtime_invoke,il2cpp_class_get_parent,il2cpp_field_get_value,il2cpp_object_get_class)=previous;D::api=oldApi;
  {std::lock_guard<std::mutex> lock(D::poolMutex);D::manifestPools=oldPools;}dependencyLists.clear();Reset();};
 il2cpp_class_get_methods=[](void* klass,void** it)->void*{auto index=uintptr_t(*it);while(index<std::size(rows)&&rows[index].klass!=klass)++index;if(index==std::size(rows))return nullptr;*it=(void*)(index+1);return &rows[index];};
 il2cpp_class_get_parent=[](void* klass)->void*{return klass==(void*)701?(void*)700:nullptr;};
 il2cpp_method_get_name=[](void* method)->const char*{return static_cast<MethodRow*>(method)->name;};
 il2cpp_method_get_param_count=[](void* method)->uint32_t{auto row=static_cast<MethodRow*>(method);return row->second?2:row->parameter?1:0;};
 il2cpp_method_get_flags=[](void*,uint32_t*)->uint32_t{return 0x86;};
 il2cpp_method_get_return_type=[](void* method)->void*{return const_cast<char*>(static_cast<MethodRow*>(method)->result);};
 il2cpp_method_get_param=[](void* method,uint32_t index)->void*{auto row=static_cast<MethodRow*>(method);return const_cast<char*>(index?row->second:row->parameter);};
 il2cpp_type_get_name=[](void* type)->const char*{return static_cast<const char*>(type);};
 il2cpp_object_new=[](void*)->void*{auto bytes=std::make_unique<Bytes>(8);auto value=bytes->data();storage.push_back(std::move(bytes));dependencyLists[value]={};return value;};
 il2cpp_field_get_value=[](void* self,void* field,void* out){if(field==(void*)20){Require(dependencyLists.count(self)!=0,"pool field read from another object");void* p=&pool;memcpy(out,&p,8);}else FieldValue(self,field,out);};
 il2cpp_object_get_class=[](void* object)->void*{return object==&pool?(void*)702:dependencyLists.count(object)?StartupDependencies::api.listClass:GetClass(object);};
 il2cpp_value_box=[](void* klass,void* data)->void*{Require(klass==propertyElementClass,"IList bridge boxed a different scalar type");auto bytes=std::make_unique<Bytes>(8);memcpy(bytes->data(),data,8);auto value=bytes->data();storage.push_back(std::move(bytes));return value;};
 il2cpp_runtime_invoke=[](void* method,void* self,void** args,void** exception)->void*{
  *exception=nullptr;auto index=static_cast<MethodRow*>(method)-rows;Require(index>=0&&index<7&&index!=4,"list binder invoked another API or constructed a pooled list directly");
  if(index==5){Require(self==&pool&&!args,"pool allocation call shape differs");++allocated;return il2cpp_object_new((void*)701);}
  if(index==6){Require(!args&&dependencyLists.erase(self)==1,"scratch list was recycled twice");++disposed;return nullptr;}
  if(index<2){Require(index?args&&*(int*)args[0]==0:!args,"list constructor used a different argument shape");dependencyLists[self].clear();}
  else dependencyLists.at(self).push_back(*(uint64_t*)args[0]);return nullptr;
 };
 D::api={};D::api.listClass=(void*)700;D::api.scalarClass=propertyElementClass;D::api.listItems=(void*)18;D::api.listSize=(void*)19;
 try{
  for(bool stripped:{false,true}){
   for(auto& row:rows)row.info.mp=(void*)1;
   if(stripped){rows[0].info.mp=rows[2].info.mp=nullptr;
    Require(!Exact(D::api.listClass,".ctor",{},"System.Void",false)&&!Exact(D::api.listClass,"Add",{"System.UInt64"},"System.Void",false),"fixture did not expose the old startup binding rejection");}
   D::BindListMethods(D::api.listClass,"System.UInt64");D::VerifyListApi();
   Require(D::api.capacityCtor==stripped&&D::api.boxedAdd==stripped,"list binding did not select the available compiled interface");
  }
  rows[2].info.mp=nullptr;rows[3].parameter="System.Int32";bool rejected=false;
  try{D::BindListMethods(D::api.listClass,"System.UInt64");}catch(const std::exception&){rejected=true;}
  Require(rejected,"dependency list accepted an incompatible append argument");rows[3].parameter="System.Object";
  // The real game supplies a PooledList with a two-argument constructor.
  // List methods live on its parent, and the native pool owns scratch lists.
  D::api.listClass=(void*)701;D::api.poolField=(void*)20;D::api.poolClass=(void*)702;
  D::api.poolAllocate=Exact(D::api.poolClass,"Allocate",{},"Test.PooledList<System.UInt64>",false);
  D::api.listDispose=D::Inherited(D::api.listClass,"Dispose",{},"System.Void");
  Require(!Exact(D::api.listClass,".ctor",{},"System.Void",false)&&!Exact(D::api.listClass,".ctor",{"System.Int32"},"System.Void",false),"pooled fixture has a plain List constructor");
  auto prototype=il2cpp_object_new(D::api.listClass);dependencyLists[prototype]={91};
  for(bool boxed:{false,true}){rows[2].info.mp=boxed?nullptr:(void*)1;
   D::BindListMethods(D::api.listClass,"System.UInt64");D::VerifyListApi(prototype);
   Require(D::api.boxedAdd==boxed&&!D::api.listCtor,"pooled list did not use inherited append and pool allocation");
  }
  static int manifest;D::RememberListPool(&manifest,prototype);
  {auto scratch=D::NewListForManifest(&manifest);Require(D::ReadList(scratch.Get()).empty(),"manifest-owned pool scratch list was not initialized empty");}
  Require(allocated==3&&disposed==3&&dependencyLists.at(prototype)==std::vector<uint64_t>{91},"pooled dependency scratch lifecycle changed the game's input list");
  bool badAppend=false;
  try{auto scratch=D::NewList(prototype);throw std::runtime_error("injected query failure");}catch(const std::exception&){badAppend=true;}
  Require(badAppend&&allocated==4&&disposed==4,"scratch list was not recycled after query failure");
 }catch(...){rows[3].parameter="System.Object";restore();throw;}
 restore();
}
void EmbeddedMaterialVfsRegression(const char* game,const char* logicalBundle,const char* path,const char* asset,const char* mod,const char* dependencies,const char* sourcePrefab=nullptr){
 using namespace Test;namespace D=DemandLoadingProbe;namespace R=EiemNativeRandomAccess;
 auto previous=D::api;struct Restore{decltype(previous) api;~Restore(){D::api=api;}}restore{previous};
 auto previousSnapshotDirectory=R::snapshotDirectory;
 R::snapshotDirectory=std::filesystem::current_path()/L"bin/diagnostics/material-vfs-snapshots";
 struct RestoreSnapshotDirectory{std::filesystem::path path;~RestoreSnapshotDirectory(){EiemNativeRandomAccess::snapshotDirectory=std::move(path);}}
   restoreSnapshotDirectory{std::move(previousSnapshotDirectory)};
 auto previousRoutes=materialVfsRoutes;
 struct RestoreMaterialRoutes{std::map<uint64_t,std::pair<uint64_t,uint64_t>> routes;~RestoreMaterialRoutes(){materialVfsRoutes=std::move(routes);}}
   restoreMaterialRoutes{std::move(previousRoutes)};
 materialVfsRoutes.clear();materialVfsOnlyPath=0;
 materialVfsBundle=0x4B86D68ADEB4C039ULL;materialVfsAsset=0;
 auto state=std::make_shared<D::Manifest>();state->serial=0xEE183;state->object=RuntimeShapes::Ref::Make(dependencyManifest,false);
 D::DependencyGroup group;group.manifest=state;group.shared=std::make_shared<D::SharedScope>(state);group.root=materialVfsBundle;group.consumer=materialVfsBundle;
 std::set<std::string> names{logicalBundle};std::ifstream closure(std::filesystem::u8path(dependencies));Require(bool(closure),"material fixture native dependency list absent");
 for(std::string line;std::getline(closure,line);){if(!line.empty()&&line.back()=='\r')line.pop_back();if(!line.empty())names.insert(line);}
 auto entries=EiemVfsCatalog::ReadEffectiveVfs(std::filesystem::u8path(game),names);
 for(const auto& entry:entries){Require(!entry.second.encrypted,"material fixture requires native unencrypted VFS input");
  auto input=std::make_shared<D::GroupSource>();input->key=entry.first==logicalBundle?materialVfsBundle:0xEE0000ULL+group.sources.size();input->name=entry.first;
  input->physical=entry.second.physical.u8string();input->offset=entry.second.offset;input->length=entry.second.size;
  input->file=std::make_shared<R::File>(entry.second.physical,entry.second.offset);auto file=input->file;
  R::Limits limits;limits.cacheBytes=1024*1024;limits.readBytes=32*1024*1024;
  input->reader=std::make_unique<R::Reader>(size_t(entry.second.size),[file](size_t at,unsigned char* out,size_t n){file->ReadAt(at,out,n);},limits);
  group.sources[input->key]=input;group.native[input->key]={};group.keys.push_back(input->key);
  for(size_t i=0;i<input->reader->directory.members.size();++i)if(input->reader->directory.members[i].flags&4){
   group.cabs.emplace(input->reader->directory.members[i].name,std::make_pair(input,i));
   auto layout=input->reader->Layout(input->reader->directory.members[i]);
   for(const auto& asset:input->reader->Assets(input->reader->directory.members[i],layout)){
    FullResourceReload::Path(asset.path);
    materialVfsRoutes[Test::pathHashValue]={input->key,uint64_t(asset.pathId)};
   }
  }
 }
 auto source=group.sources.at(materialVfsBundle);
 for(size_t i=0;i<source->reader->directory.members.size();++i){const auto& member=source->reader->directory.members[i];if(!(member.flags&4))continue;
  group.cabs.emplace(member.name,std::make_pair(source,i));auto layout=source->reader->Layout(member);
  auto indexed=source->reader->Assets(member,layout);auto hashes=source->reader->HashAssets(member,layout);
  for(const auto& row:indexed)if(row.path==path)for(const auto& hash:hashes)if(hash.second.pathId==row.pathId)materialVfsAsset=hash.first;
  size_t direct=0,embedded=0;for(const auto& row:indexed)direct+=row.path==path&&row.asset==asset&&row.classId==21;
  for(auto id:layout.order)if(layout.types.at(layout.objects.at(id).type).classId==21){auto name=source->reader->Fields(member,layout,id,{"m_Name"}).at("m_Name");if(Text(name.raw.data(),name.raw.size())==asset)++embedded;}
  std::cout<<"MATERIAL-VFS source="<<logicalBundle<<" containerAssets="<<indexed.size()<<" directMatches="<<direct<<" namedMaterialObjects="<<embedded<<std::endl;
 }
 D::api.packSize=16;D::api.bundleOffset=0;D::api.assetOffset=8;D::api.lookup=(void*)183;
 if(sourcePrefab){FullResourceReload::Path(sourcePrefab);materialVfsOnlyPath=Test::pathHashValue;D::api.subLookup=(void*)181;}
 EiemRuntimeAuthorDirectory::NativeDependency declaration;declaration.logical={path,asset};declaration.classId=21;
 auto resolved=group.ResolveLogicalDependency(declaration,sourcePrefab?sourcePrefab:"");
 Require(resolved.bundle&&resolved.classId==21&&resolved.reference.second,"embedded material did not retain exact source identity");
 auto catalog=std::make_shared<EiemDemandAuthorResources::Catalog>(std::filesystem::u8path(mod));
 if(sourcePrefab){
  group.shared->logicalDependencies.clear();
  for(const auto& row:catalog->Directory().materials)if(row.source.path==declaration.logical.path&&row.source.asset==declaration.logical.asset){
   auto material=catalog->GetMaterial(row.id);auto input=group.MaterialInput(*material);
   Require(input.view&&input.view->Size(),"container-only game Material produced no native input");
   Require(!Test::memoryCalls&&!leaseRequests&&!sceneQueries,"container-only Material instantiated or loaded a donor Prefab");
   std::cout<<"PASS container-only effect Material uses exact logical source Prefab without loading it, bytes="<<input.view->Size()<<std::endl;return;
  }
  throw std::runtime_error("container-only Material fixture absent");
 }
 auto author=std::make_shared<D::N::Author>(catalog);
 std::set<std::string> selectedMaterials;
 for(const auto& row:author->package.materials)
  if(row.second.source.path==declaration.logical.path&&row.second.source.asset==declaration.logical.asset)
   selectedMaterials.insert(row.first);
 Require(!selectedMaterials.empty(),"fixture did not exercise the installed Mod's source Material");
 std::vector<D::M::Use> uses;
 for(const auto& row:author->package.parts)
  if(selectedMaterials.count(row.second.material))uses.push_back({{1,row.first},row.second.material});
 Require(!uses.empty(),"fixture source Material has no matched Renderer uses");
 auto materials=group.PrepareMaterials(*author,uses);
 Require(materials.variants==materials.inputs.size()&&materials.references.size()==uses.size()&&
     !materials.inputs.empty()&&materials.inputs.size()<=selectedMaterials.size()&&
     !materials.textures.inputs.empty()&&materials.textures.inputs.size()>=2,
   "embedded Material inputs are incomplete: variants="+std::to_string(materials.variants)+
     " inputViews="+std::to_string(materials.inputs.size())+" materialUses="+std::to_string(uses.size())+
     " selectedMaterials="+std::to_string(selectedMaterials.size())+" textureInputs="+
     std::to_string(materials.textures.inputs.size()));
  std::set<std::string> expectedMaterialInputs,actualMaterialInputs;
  for(const auto& row:materials.inputs)expectedMaterialInputs.insert(row.first);
  for(const auto& row:materials.textures.inputs)expectedMaterialInputs.insert(row.first);
  for(const auto& input:group.inputs)actualMaterialInputs.insert(input.cab);
  Require(actualMaterialInputs==expectedMaterialInputs,
    "matched-PFB preparation did not publish exactly its selected Material/Texture inputs");
  auto rootDependencies=group.edges.find(group.consumer);
  Require(rootDependencies!=group.edges.end(),"matched PFB has no shared Material dependency edges");
  for(const auto& row:materials.inputs){auto input=std::find_if(group.inputs.begin(),group.inputs.end(),
      [&](const auto& candidate){return candidate.cab==row.first;});
    Require(input!=group.inputs.end()&&std::find(rootDependencies->second.begin(),rootDependencies->second.end(),input->key)!=rootDependencies->second.end(),
      "matched PFB is not connected to one of its selected shared Material inputs");}
 for(const auto& id:selectedMaterials){
  auto material=catalog->GetMaterial(id,[&](const auto& texture){return group.TextureInput(texture);});
  auto input=group.MaterialInput(*material);
  Require(input.view&&input.asset.second&&input.asset.first==input.cab,
    "real Material variant input is incomplete");
  for(const auto& texture:material->textureAssets){
   const auto& authored=*texture.second;
   if(!authored.input)continue;
   Require(authored.id&&input.dependencies.count({authored.cab,authored.id}),
     "real Material variant omits its selected author Texture dependency");
   auto imported=materials.textures.inputs.find(authored.cab);
   Require(imported!=materials.textures.inputs.end()&&imported->second==texture.second,
     "real Material author Texture is absent from the shared input set");
   R::Reader textureBundle(authored.input->Size(),[view=authored.input](size_t at,unsigned char* out,size_t n){
    Require(view->ReadAt(at,out,n)==n,"real author Texture view truncated");});
   const auto& textureMember=textureBundle.directory.members.at(0);auto textureLayout=textureBundle.Layout(textureMember);
   auto native=textureLayout.objects.find(authored.id);
   Require(native!=textureLayout.objects.end()&&textureLayout.types.at(native->second.type).classId==28,
     "real author Texture input does not contain its selected Texture2D");
  }
 }
  std::cout<<"PASS real SI author Material/Texture sources enter only the matched-PFB shared dependency group\n";
 for(const auto& input:group.sources)input.second->file->VerifyStable();
 for(unsigned wrong=0;wrong<3;++wrong){group.shared->logicalDependencies.clear();auto invalid=declaration;
  if(wrong==0)invalid.logical.path="assets/unrelated.prefab";if(wrong==1)invalid.logical.asset+="_unrelated";if(wrong==2)invalid.classId=28;
  bool rejected=false;try{group.ResolveLogicalDependency(invalid);}catch(const std::exception&){rejected=true;}
  Require(rejected,"embedded Material resolver accepted an unrelated path, name or class");
 }
 Require(!Test::memoryCalls&&!leaseRequests&&!sceneQueries,"embedded material resolution loaded native resources or scanned the scene");
 std::cout<<"PASS exact SI Material VFS resolution and native variant preparation cab="<<resolved.reference.first<<" pathId="<<resolved.reference.second
  <<" readBytes="<<source->reader->stats.encodedBytes<<" inflatedBytes="<<source->reader->stats.inflatedBytes<<" cachePeak="<<source->reader->stats.cachePeak<<std::endl;
}
void DependencyOnlyMeshRouteRegression(){
 using namespace Test;namespace D=DemandLoadingProbe;namespace S=StartupDependencies;
 Reset();const auto loaded=Test::memoryCalls;auto oldApi=D::api;auto oldS=S::api;auto oldCatalog=std::atomic_load(&D::installedGeneration);
 auto oldManifests=D::manifests;auto oldScopes=D::scopes;
 struct Restore{decltype(oldApi) a;decltype(oldS) s;decltype(oldCatalog) catalog;decltype(oldManifests) manifests;decltype(oldScopes) scopes;
  ~Restore(){D::api=a;S::api=s;std::atomic_store(&D::installedGeneration,catalog);D::manifests=std::move(manifests);D::scopes=std::move(scopes);Reset();}
 } restore{oldApi,oldS,oldCatalog,oldManifests,oldScopes};
 D::api.packSize=16;D::api.bundleOffset=0;D::api.assetOffset=8;D::api.lookup=(void*)181;D::api.subLookup=(void*)3918;
 S::api.bundleName=(void*)143;S::api.manifestData=(void*)150;S::api.mappedBase=(void*)151;S::api.mappedLength=(void*)152;S::api.mappedData=(void*)153;S::api.bundles=(void*)154;
 S::api.arraySize=24;S::api.arrayCount=4;S::api.arrayHead=16;S::api.bundleSize=64;S::api.bundleNameOffset=20;S::api.bundleKeyOffset=40;
 constexpr uint64_t key=0xF0FFD8EC6AA24E24ULL;dependencyNames={{"main/weapon.ab",key}};BuildDependencyManifest();
 auto catalog=std::make_shared<D::InstalledGeneration>();catalog->serial=0xFE01;
 EiemMeshTargetDirectory::Target target;target.mod="sw";target.source={"assets/weapon.fbx","Sword"};catalog->targets.push_back(target);
 auto second=target;second.source.asset="SwordVfx";catalog->targets.push_back(second);
 missingManifestPaths=missingManifestSubassets=0;
 std::atomic_store(&D::installedGeneration,std::shared_ptr<const D::InstalledGeneration>(catalog));
 auto missing=D::Current(dependencyManifest);Require(missing->bindings.empty(),"fixture unexpectedly has a standalone weapon asset entry");
 Require(missing->unresolved.size()==2&&missing->HasUnresolvedTargets(),
  "unrouted targets without a Bundle hint did not enter request-local discovery");
 Require(missingManifestPaths==1&&missingManifestSubassets==2,
  "different Mesh targets repeated their shared container fallback or skipped the exact name lookup");
 auto routed=std::make_shared<D::InstalledGeneration>(*catalog);routed->serial++;routed->targets.pop_back();routed->targets[0].bundle="main/weapon.ab";
 std::atomic_store(&D::installedGeneration,std::shared_ptr<const D::InstalledGeneration>(routed));
 auto resolved=D::Current(dependencyManifest);
 Require(resolved->bindings.size()==1&&resolved->bindings[0].bundle==key&&resolved->bindings[0].asset==0&&resolved->bundles.count(key)&&
  resolved->unresolved.empty()&&!resolved->HasUnresolvedTargets(),
  "dependency-only Mesh was dropped, left unresolved despite valid Bundle hint, or missed deferred payload identity");
 resolved->PromoteUnresolvedTarget(0);
 Require(resolved->HasUnresolvedTargets()&&resolved->SnapshotUnresolvedTargets()==std::vector<size_t>{0},
  "stale Bundle hint promotion did not activate dynamic unresolved discovery");
 auto singleAssetGen=std::make_shared<D::InstalledGeneration>();singleAssetGen->serial=routed->serial+1;
 EiemMeshTargetDirectory::Target singleAssetTarget;singleAssetTarget.mod="chr";
 singleAssetTarget.source={"assets/beyond/arts/entity/actor/girl/endminf/models/s_actor_endminf_body_01_lod0.asset","S_actor_endminf_body_01_lod0"};
 singleAssetGen->targets.push_back(singleAssetTarget);
 D::api.lookup=(void*)183;D::api.subLookup=(void*)3918;materialVfsBundle=0x2222976;materialVfsAsset=77;
 missingManifestPaths=missingManifestSubassets=0;
 std::atomic_store(&D::installedGeneration,std::shared_ptr<const D::InstalledGeneration>(singleAssetGen));
 auto singleResolved=D::Current(dependencyManifest);
 Require(singleResolved->bindings.size()==1&&singleResolved->bindings[0].bundle==materialVfsBundle&&
  singleResolved->unresolved.empty()&&!singleResolved->HasUnresolvedTargets()&&missingManifestSubassets==0,
  "single-asset .asset queried subasset lookup or stayed unresolved after path resolution");
 D::api.lookup=(void*)181;D::api.subLookup=(void*)183;materialVfsBundle=0x1111976;materialVfsAsset=42;
 auto changed=std::make_shared<D::InstalledGeneration>(*routed);changed->serial=singleAssetGen->serial+1;
 const auto manifestReads=dependencyManifestReads;
 std::atomic_store(&D::installedGeneration,std::shared_ptr<const D::InstalledGeneration>(changed));auto logical=D::Current(dependencyManifest);
 Require(logical->bindings.size()==1&&logical->bindings[0].bundle==materialVfsBundle&&logical->bindings[0].asset==42&&
  dependencyManifestReads==manifestReads&&logical->meshRoutes==resolved->meshRoutes,
  "same native manifest rescanned the Bundle table or cached an unresolved logical target");
 auto removed=std::make_shared<D::InstalledGeneration>();removed->serial=changed->serial+1;removed->deltaBundles.insert("main/weapon.ab");
 removed->delta.targets.insert({target.source.path,target.source.asset});removed->deltaRoutes[target.source].insert("main/weapon.ab");
 std::atomic_store(&D::installedGeneration,std::shared_ptr<const D::InstalledGeneration>(removed));auto restored=D::Current(dependencyManifest);
 Require(restored->bindings.empty()&&restored->bundles.count(key)&&restored->bundles.count(materialVfsBundle),"F10 removed-target routing did not preserve both legacy hint and current logical roots");
 Require(dependencyManifestReads==manifestReads,"F10 rescanned unchanged native Bundle hints");
 dependencyNames.emplace("main/new-game-input.ab",0xF0FFD8EC6AA24E25ULL);
 BuildDependencyManifest();materialVfsBundle=0x1111977;
 auto updated=std::make_shared<D::InstalledGeneration>(*changed);updated->serial=removed->serial+1;
 std::atomic_store(&D::installedGeneration,std::shared_ptr<const D::InstalledGeneration>(updated));auto newManifest=D::Current(dependencyManifest);
 Require(newManifest->meshRoutes!=logical->meshRoutes&&dependencyManifestReads==manifestReads+1&&
    newManifest->bindings.size()==1&&newManifest->bindings[0].bundle==materialVfsBundle,
  "new mapped game manifest reused the previous logical route or Bundle hints");
 Require(Test::memoryCalls==loaded&&!leaseRequests&&!sceneQueries,"resolving weapon routes loaded native resources or scanned the scene");
}
void StartupDependencyHookRegression(bool profile=false){
 using namespace Test;namespace D=StartupDependencies;
 Reset();propertyElementWidth=8;auto oldApi=D::api;auto oldNew=il2cpp_object_new;auto oldRules=std::atomic_load(&Entry::resourceRules);
 D::api.bundleName=(void*)143;D::api.managerManifest=(void*)144;D::api.listCtor=(void*)140;D::api.listAdd=(void*)141;D::api.listClass=(void*)700;D::api.listItems=(void*)18;D::api.listSize=(void*)19;
 D::api.manifestData=(void*)150;D::api.mappedBase=(void*)151;D::api.mappedLength=(void*)152;D::api.mappedData=(void*)153;D::api.bundles=(void*)154;
 // Different field offsets/stride from the inspected game, to enforce
 // metadata-based traversal rather than baking that build's binary layout.
 D::api.arraySize=24;D::api.arrayCount=4;D::api.arrayHead=16;D::api.bundleSize=64;D::api.bundleNameOffset=20;D::api.bundleKeyOffset=40;
 D::originalAll=D::originalDirect=NativeDependencyQuery;D::originalInit=[](void*,uint64_t,void*,void*){};D::originalClear=[](void*,void*){};D::enabled=true;
 dependencyNames={{"source",1},{"old",2},{"foreign",3},{"texture",4},{"later",9}};nativeDependencyLists={{1,{2}},{3,{4}}};dependencyLists.clear();
 BuildDependencyManifest();dependencyManifestReads=dependencyNameChecks=0;
 il2cpp_object_new=[](void*)->void*{auto value=std::make_unique<Bytes>(8);auto p=value->data();storage.push_back(std::move(value));dependencyLists[p]={};return p;};
 auto makeRules=[](uint64_t next){auto value=std::make_shared<EiemPrefabRules::Context>(Prepare()->plan,EiemNativeInput::Package{},[](size_t,bool){return Bytes{};});auto graph=std::make_shared<EiemBundleDependencies::Names>();(*graph)["source"].insert(next==3?"foreign":"later");value->addedDependencies=graph;return value;};
 std::atomic_store(&Entry::resourceRules,makeRules(3));void* list=il2cpp_object_new(D::api.listClass);void* proxy=(void*)0x7001;
 D::Init(proxy,1,manager,nullptr);
 // A game asset request must see the foreign material and its native texture
 // before it starts LoadAsset, without an extra ResourceManager request.
 auto loads=Test::memoryCalls,leases=leaseRequests;Require(D::All(dependencyManifest,1,list,nullptr),"startup full query lost native success");
 Require(dependencyLists.at(list)==std::vector<uint64_t>({2,3,4}),"game first-load dependency query omitted foreign material before asset creation");
 // The shipped manifest stores a VFS Bundle key, which differs from the
 // callable ManifestDataBinary.HashCodeEx4AutoLower result (PID 24076).
 D::indexes.clear();dependencyHashDiffers=true;dependencyLists[list].clear();
 D::All(dependencyManifest,1,list,nullptr);
 Require(dependencyLists.at(list)==std::vector<uint64_t>({2,3,4}),"stored manifest key was replaced by a different string hash; cold-start borrowed material missing");
 dependencyHashDiffers=false;
 dependencyLists[list].clear();D::Direct(dependencyManifest,1,list,nullptr);Require(dependencyLists.at(list)==std::vector<uint64_t>({2,3}),"native direct dependency ownership was flattened");
 std::atomic_store(&Entry::resourceRules,makeRules(9));dependencyLists[list].clear();D::Direct(dependencyManifest,1,list,nullptr);
 Require(dependencyLists.at(list)==std::vector<uint64_t>({2,3}),"F10 changed dependency release rules for an already loaded game Bundle");
 D::Clear(proxy,nullptr);D::Init(proxy,1,manager,nullptr);dependencyLists[list].clear();D::Direct(dependencyManifest,1,list,nullptr);
 Require(dependencyLists.at(list)==std::vector<uint64_t>({2,9}),"recycled game Bundle did not acquire current Mod dependencies");
 Require(Test::memoryCalls==loads&&leaseRequests==leases,"dependency query actively loaded resources or recursed into ResourceManager");
 auto rules=makeRules(3);auto graph=std::make_shared<EiemBundleDependencies::Names>();(*graph)["source"].insert("missing");rules->addedDependencies=graph;D::Clear(proxy,nullptr);std::atomic_store(&Entry::resourceRules,rules);
 auto reads=dependencyManifestReads,checks=dependencyNameChecks;
 for(int i=0;i<1000;++i){dependencyLists[list].clear();Require(D::All(dependencyManifest,1,list,nullptr),"failed manifest mapping suppressed native result");Require(dependencyLists.at(list)==std::vector<uint64_t>{2},"failed manifest mapping partially appended foreign keys");}
 Require(dependencyManifestReads==reads+1&&dependencyNameChecks==checks,"failed manifest mapping was rebuilt on every queue poll");
 dependencyNames["missing"]=0xFE369E5452DF7026ULL;BuildDependencyManifest();dependencyLists[list].clear();D::Direct(dependencyManifest,1,list,nullptr);
 Require(dependencyLists.at(list)==std::vector<uint64_t>({2,0xFE369E5452DF7026ULL}),"changed manifest did not retry a cached gap / truncated stored high-bit key");
 auto parsed=dependencyManifestReads;for(int i=0;i<1000;++i)Require(D::GetIndex(dependencyManifest,graph)!=nullptr,"ready manifest cache lost index");Require(dependencyManifestReads==parsed,"ready index rescanned manifest per query");
 // A vanilla root may have a native dependency that receives a Mod's new
 // edges. A fast no-op query must still inspect that indirect coverage.
 nativeDependencyLists[501]={1};dependencyLists[list].clear();D::All(dependencyManifest,501,list,nullptr);
 Require(dependencyLists.at(list)==std::vector<uint64_t>({1,0xFE369E5452DF7026ULL}),"vanilla root lost a modified native dependency's new edges");
 if(profile){
  for(unsigned size:{0u,64u,512u}){
   auto& original=nativeDependencyLists[502];original.clear();for(unsigned i=0;i<size;++i)original.push_back(10000+i);
   profiledInvokes=profiledFields=0;auto clock=NativeBundle::Clock();
   for(unsigned repeat=0;repeat<1000;++repeat){dependencyLists[list].clear();D::All(dependencyManifest,502,list,nullptr);Require(dependencyLists.at(list)==original,"unrelated native query changed its dependency list");}
   std::cout<<"LOAD-MISS-PROFILE stage=dependency-all calls=1000 originalDependencies="<<size<<" ms="<<NativeBundle::Ms(clock)<<" invokes="<<profiledInvokes<<" fields="<<profiledFields<<'\n';
  }
 }
 D::Clear(proxy,nullptr);D::snapshots.clear();D::snapshotKeys.clear();D::indexes.clear();D::enabled=false;D::api=oldApi;il2cpp_object_new=oldNew;std::atomic_store(&Entry::resourceRules,oldRules);dependencyLists.clear();Reset();
}
void ProfileLoadMisses(){
 using namespace Test;
 FullResourceReload::enabled=true;resourceSource=source;resourceLabel="assets/vanilla-unrelated.prefab";
 profiledInvokes=profiledFields=profiledBoxes=0;auto clock=NativeBundle::Clock();
 for(unsigned repeat=0;repeat<10000;++repeat)Require(FullResourceReload::ResourceGet(leaseHandle,nullptr)==source,"vanilla prefab did not pass through");
 std::cout<<"LOAD-MISS-PROFILE stage=prefab calls=10000 ms="<<NativeBundle::Ms(clock)<<" invokes="<<profiledInvokes<<" fields="<<profiledFields<<" boxes="<<profiledBoxes<<'\n';
 for(unsigned count:{0u,64u,256u}){
  for(unsigned i=0;i<count;++i){auto object=(void*)(uintptr_t(0xA000)+i);NativeBundle::memoryBundles.emplace(object,NativeBundle::MemoryBundle{RuntimeShapes::Ref::Make(object,false),RuntimeShapes::Ref::Make(source,false)});}
  clock=NativeBundle::Clock();for(unsigned repeat=0;repeat<10000;++repeat)NativeBundle::CollectMemory();
  std::cout<<"LOAD-MISS-PROFILE stage=stream-lifetime calls=10000 liveBundles="<<count<<" ms="<<NativeBundle::Ms(clock)<<'\n';NativeBundle::memoryBundles.clear();
 }
 FullResourceReload::enabled=false;Reset();StartupDependencyHookRegression(true);
}
void ReloadDispatchRegression(){
 using namespace Entry;
 auto folder=std::filesystem::temp_directory_path()/("eff-reload-dispatch-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
 auto oldGame=gameDirectory;auto oldGeneration=generation.load();auto oldPublished=std::atomic_load(&published);
 auto oldInstalled=std::atomic_load(&DemandLoadingProbe::installedGeneration);
 auto oldInstalledSerial=DemandLoadingProbe::installedGenerationSerial;auto oldSettings=settings.Get();
 auto oldDemandEnabled=DemandLoadingProbe::enabled.load();
 auto oldConfigured=FullResourceReload::configured.load(),oldEnabled=FullResourceReload::enabled.load();
 auto oldLatest=std::atomic_load(&FullResourceReload::latest);auto oldRequested=std::atomic_load(&FullResourceReload::requested);
 auto oldCandidate=DemandGenerationReload::pending;
 struct Restore {
  std::filesystem::path folder,game;unsigned generation;std::shared_ptr<const std::vector<Package>> published;
  std::shared_ptr<const DemandLoadingProbe::InstalledGeneration> installed;uint64_t installedSerial;
  EiemGlobalConfig settings;bool configured,enabled,demandEnabled;std::shared_ptr<const FullResourceReload::Ticket> requested;
  std::shared_ptr<const EiemOfflinePackage::Pointer> latest;std::shared_ptr<DemandGenerationReload::Prepared> candidate;
  ~Restore(){
   gameDirectory=game;generation=::Entry::generation.load();::Entry::generation=this->generation;
   std::atomic_store(&::Entry::published,published);std::atomic_store(&DemandLoadingProbe::installedGeneration,installed);
   DemandLoadingProbe::installedGenerationSerial=installedSerial;
   DemandLoadingProbe::enabled=demandEnabled;
   ::Entry::settings.Publish(settings);FullResourceReload::configured=configured;FullResourceReload::enabled=enabled;
   std::atomic_store(&FullResourceReload::latest,std::move(latest));std::atomic_store(&FullResourceReload::requested,std::move(requested));
   DemandGenerationReload::pending=std::move(candidate);
   reload=false;std::filesystem::remove_all(folder);
  }
 } restore{folder,oldGame,oldGeneration,oldPublished,oldInstalled,oldInstalledSerial,oldSettings,oldConfigured,oldEnabled,oldDemandEnabled,oldRequested,oldLatest,oldCandidate};
 std::filesystem::create_directories(folder/"plugin"/"mods");gameDirectory=folder;
 FullResourceReload::configured=true;FullResourceReload::enabled=true;DemandLoadingProbe::enabled=true;
 reload=false;
 const auto beforeGraph=std::atomic_load(&published);const auto beforeCatalog=std::atomic_load(&DemandLoadingProbe::installedGeneration);const auto beforeGeneration=generation.load();
 reload=true;ProcessReloadRequests();
 Require(!reload.load()&&generation.load()==beforeGeneration&&std::atomic_load(&published)==beforeGraph&&
         std::atomic_load(&DemandLoadingProbe::installedGeneration)==beforeCatalog&&
         DemandGenerationReload::pending&&DemandGenerationReload::pending->generation,
         "F10 did not prepare a Format 3 candidate before the Unity-frame commit");
}
void ToggleModsRegression(){
 namespace D=DemandLoadingProbe;namespace G=DemandGenerationReload;
 const auto savedGame=gameDirectory;
 const auto folder=std::filesystem::temp_directory_path()/("eff-toggle-mods-"+std::to_string(GetCurrentProcessId()));
 struct Cleanup {std::filesystem::path folder,game;~Cleanup(){gameDirectory=game;std::filesystem::remove_all(folder);}} cleanup{folder,savedGame};
 const auto root=folder/"plugin/mods/ToggleFixture";
 std::filesystem::create_directories(root);
 gameDirectory=folder;
 const auto write=[&](int value){
  std::ofstream ini(root/"mod.ini",std::ios::binary|std::ios::trunc);
  ini<<"[Mod]\nformat=3\nid=ToggleFixture\ncontrols=ini\n[Constants]\n$variant="<<value<<"\n";
  Require(bool(ini),"toggle fixture write failed");
 };
 write(1);
 const auto apply=[&](){
  auto next=std::exchange(G::pending,{});
  Require(bool(next),"toggle did not prepare a generation");
  G::Commit(std::move(next));
 };
 LoadInitialPackages();
 RuntimeControls::LoadControls(std::atomic_load(&published));
 const auto id=RuntimeControls::controlGraph->front().id;
 RuntimeControls::variables.at(id).at("$variant")=7;
 FullResourceReload::enabled=true;D::enabled=true;
 ++toggleModsRequests;ProcessReloadRequests();
 Require(G::pending&&G::pending->modsHidden&&!G::modsHidden,"F11 published outside the Unity frame");
 apply();
 Require(G::modsHidden&&RuntimeControls::panel.modsHidden&&D::CurrentInstalledGeneration()->authors.empty()&&
   RuntimeControls::controlGraph->empty()&&G::hiddenControls.at(id).values.at("$variant")==7,
   "F11 did not suspend the installed graph and retain the live controls");
 write(2);
 reload=true;ProcessReloadRequests();apply();
 Require(G::modsHidden&&D::CurrentInstalledGeneration()->authors.empty(),"F10 re-enabled Mods during F11 suspension");
 ++toggleModsRequests;ProcessReloadRequests();apply();
 Require(!G::modsHidden&&!RuntimeControls::panel.modsHidden&&G::hiddenControls.empty()&&
   D::CurrentInstalledGeneration()->authors.count(id)&&RuntimeControls::variables.at(id).at("$variant")==7&&
   RuntimeControls::controlGraph->front().defaults.at("$variant")==2,
   "F11 did not restore enabled Mods with current declarations and saved control values");
 ++toggleModsRequests;ProcessReloadRequests();
 ++toggleModsRequests;ProcessReloadRequests();
 Require(!G::pending&&!G::modsHidden&&RuntimeControls::variables.at(id).at("$variant")==7,
   "rapid F11 presses lost their parity or changed the visible graph");
 const auto releaseCachedPaths=[&](bool visibilityToggle){
  Test::Reset();
  Test::currentRoot=nullptr;
  G::reloads.clear();G::pendingUIRequests.clear();G::cursor=0;
  G::active=true;G::staggerVisibilityRelease=visibilityToggle;
  auto& blocked=G::AddPath("assets/still-retained.prefab",0x501);
  blocked.prefabRetryAt=GetTickCount64()+60000;
  G::AddPath("assets/first-idle.prefab",0x502);
  G::AddPath("assets/second-idle.prefab",0x503);
  G::Frame();
  Require(Test::discardCalls==(visibilityToggle?1u:2u)&&
    !G::reloads[0].cacheInvalidated&&G::reloads[1].cacheInvalidated&&
    G::reloads[2].cacheInvalidated!=visibilityToggle,
    "F11 batched independent native releases or F10 changed its existing release behavior");
  G::Frame();
  Require(Test::discardCalls==2&&G::reloads[2].cacheInvalidated,
    "a backed-off Prefab prevented the next F11 release from progressing");
  G::reloads.clear();G::active=false;G::staggerVisibilityRelease=false;
 };
 releaseCachedPaths(false);
 releaseCachedPaths(true);
 std::cout<<"PASS F11 suspension publishes an empty graph, F10 stays suspended, restore uses current INI and retains controls, queued presses keep parity\n";
 std::cout<<"PASS F11 releases independent native paths on separate frames and skips a retained path's retry delay\n";
}
#include "retarget_generation_checks.h"
void PrimaryRendererPartRegression() {
 using namespace Test;
 const auto invoke=il2cpp_runtime_invoke;
 const auto getter=RuntimeShapes::api.rendererGameObject;
 auto meshNames=RuntimeControls::primaryMeshNames;
 auto specs=RuntimeControls::specs;
 RuntimeShapes::api.rendererGameObject=(void*)0x928F;
 RuntimeControls::primaryMeshNames={"Body"};
 RuntimeControls::Spec part{"npc-mod","BodyPart","Body__EFF_PART_"+std::string(64,'A')};
 const auto shapeMarker="Body__EFF_SHAPE_"+std::string(64,'A');
 std::string meshName="Body",ownerMarker,anchorMarker=part.marker;
 part.vertices=2;
 part.target={"assets/actor/body.mesh","Body"};
 RuntimeControls::specs={{part.marker,part}};
 auto parents=transformParents;
 transformParents={{right,prefabTransform}};
 static std::string *mockMeshName,*mockOwnerMarker,*mockAnchorMarker;
 mockMeshName=&meshName;mockOwnerMarker=&ownerMarker;mockAnchorMarker=&anchorMarker;
 il2cpp_runtime_invoke=[](void* method,void* self,void** args,void** error)->void* {
  if(method==(void*)0x928F)return self==oldRenderer?oldRoot:nullptr;
  if(method==(void*)4&&self==oldMesh)return StringValue(*mockMeshName);
  if(method==(void*)4&&self==oldRoot&&!mockOwnerMarker->empty())return StringValue(RendererPartTag("Body",*mockOwnerMarker));
  if(method==(void*)4&&self==right)return StringValue(RendererPartTag("",*mockAnchorMarker));
  return Invoke(method,self,args,error);
 };
 auto found=RuntimeShapes::Match(oldRenderer,oldMesh);
 Require(found&&found->package==part.package&&found->part==part.part,
         "NPC native-named Mesh lost the exact Renderer binding");
 anchorMarker=shapeMarker;
 Require(RuntimeShapes::Match(oldRenderer,oldMesh)==found,
         "native-named Mesh lost its Renderer anchor when deferred metadata added a channel");
 anchorMarker=part.marker;
 meshName=shapeMarker;
 Require(RuntimeShapes::Match(oldRenderer,oldMesh)==found,
         "deferred Mesh with a channel did not match its metadata-only Catalog Part");
 ownerMarker=shapeMarker;
 meshName="Body (Clone)";
 Require(RuntimeShapes::Match(oldRenderer,oldMesh)==found,
         "deferred appended Renderer lost its Catalog marker after Mesh cloning");
 ownerMarker.back()='B';
 Require(!RuntimeShapes::Match(oldRenderer,oldMesh),"an unrelated Part digest matched the cloned Mesh");
 ownerMarker.clear();
 meshName="Body";
 auto& declared=RuntimeControls::specs.at(part.marker);
 declared.vertices=3;
 Require(!RuntimeShapes::Match(oldRenderer,oldMesh),"known Mesh size mismatch accepted the primary Part anchor");
 declared.vertices=0; // Visibility-only Catalog metadata is left lazy.
 declared.visible=EiemExpression::Make();
 declared.visible->op=EiemExpression::Variable;
 declared.visible->variable="shown";
 const auto getEnabled=RuntimeShapes::api.getEnabled;
 const auto setEnabled=RuntimeShapes::originalEnabledSetter;
 const auto enabled=staticEnabled;
 RuntimeShapes::api.getEnabled=(void*)110;
 RuntimeShapes::originalEnabledSetter=[](void*,bool value){staticEnabled=value;};
 staticEnabled=1;
 RuntimeControls::variables[part.package]["shown"]=0;
 RuntimeShapes::RegisterRenderer(oldRenderer,oldMesh);
 Require(RuntimeShapes::bound.count(oldRenderer)&&!staticEnabled,
         "native-named primary Part with lazy Mesh metadata ignored its visibility control");
 RuntimeControls::variables[part.package]["shown"]=1;
 RuntimeShapes::ApplyVisibility(oldRenderer,RuntimeShapes::bound.at(oldRenderer),declared);
 Require(staticEnabled,"native-named primary Part did not become visible again");
 RuntimeShapes::RetireRenderer(oldRenderer);
 RuntimeShapes::retiredNativeIntents.erase(oldRenderer);
 RuntimeControls::variables.erase(part.package);
 RuntimeShapes::api.getEnabled=getEnabled;
 RuntimeShapes::originalEnabledSetter=setEnabled;
 staticEnabled=enabled;
 Require(!RuntimeShapes::Match(unrelatedRenderer,oldMesh),"name alone matched a different Renderer");
 transformParents.clear();
 Require(!RuntimeShapes::Match(oldRenderer,oldMesh),"name matched a Renderer without assembly provenance");
 transformParents=std::move(parents);
 RuntimeControls::primaryMeshNames=std::move(meshNames);
 RuntimeControls::specs=std::move(specs);
 RuntimeShapes::api.rendererGameObject=getter;
 il2cpp_runtime_invoke=invoke;
 std::cout<<"PASS native-named NPC Mesh binds controls only through the matched Renderer\n";
}
void GameRigDisplayPaletteRegression() {
 namespace Display=RuntimeGameBones::DisplayPose;
 static struct Fixture {
  void *actual=nullptr,*oldPalette=nullptr,*gameReplacement=nullptr;
  void *rootBone=nullptr,*skinningRoot=nullptr;
  int culling=2,destroyed=0;
  unsigned char dynamicBounds=0;
  float weight=20;
  float displayedX=0;
  float displayedUnkeyedX=7;
 } fixture;
 fixture={};
 auto previousApi=Display::api;
 auto previousGet=Display::originalGet;
 auto previousSet=Display::originalSet;
 auto previousRoots=Display::rootApis;
 auto previousGetWeight=Display::originalGetWeight;
 auto previousSetWeight=Display::originalSetWeight;
 auto previousInvoke=il2cpp_runtime_invoke;
 auto previousThread=RuntimeShapes::visibilityThread.exchange(GetCurrentThreadId());
 auto previousDestroy=RuntimeAuthorTransforms::api.destroy;
 auto previousMethods=RuntimeBones::methods;
 auto previousGameApi=RuntimeGameBones::api;
 Display::api.cloneArray=(void*)0x9290;
 Display::api.culling=(void*)0x9291;
 Display::api.setCulling=(void*)0x9292;
 RuntimeAuthorTransforms::api.destroy=(void*)0x9295;
 RuntimeBones::methods.position=(void*)0x9296;
 RuntimeBones::methods.rotation=(void*)0x9297;
 RuntimeBones::methods.scale=(void*)0x9297;
 RuntimeGameBones::api.position=(void*)0x9299;
 RuntimeGameBones::api.rotation=(void*)0x929a;
 RuntimeGameBones::api.scale=(void*)0x929b;
 il2cpp_runtime_invoke=[](void* method,void* self,void** args,void** error)->void* {
  static float position[]={9,0,0},rotation[]={0,0,0,1},scale[]={1,1,1};
  switch(uintptr_t(method)){
   case 0x9290:return Test::Array(FullResourceReload::ReferenceArray(self));
   case 0x9291:return &fixture.culling;
   case 0x9292:fixture.culling=*static_cast<int*>(args[0]);return nullptr;
   case 0x9295:++fixture.destroyed;return nullptr;
   case 0x9296:
    if(self==(void*)0x9298){
     fixture.displayedUnkeyedX=*static_cast<float*>(args[0]);return nullptr;
    }
    Require(self==Test::rightBone,"display pose wrote the native actor bone");
    fixture.displayedX=*static_cast<float*>(args[0]);return nullptr;
   case 0x9297:return nullptr;
   case 0x9299:return position;
   case 0x929a:return rotation;
   case 0x929b:return scale;
   default:return Test::Invoke(method,self,args,error);
  }
 };
 Display::originalGet=[](void*){return fixture.actual;};
 Display::originalSet=[](void*,void* value){fixture.actual=value;};
 Display::rootApis[Display::RootBone]={[](void*){return fixture.rootBone;},[](void*,void* value){fixture.rootBone=value;}};
 Display::rootApis[Display::SkinningRoot]={[](void*){return fixture.skinningRoot;},[](void*,void* value){fixture.skinningRoot=value;}};
 Display::originalGetWeight=[](void*,int){return fixture.weight;};
 Display::originalSetWeight=[](void*,int,float value){fixture.weight=value;};
 const auto renderer=Test::oldRenderer;
 fixture.oldPalette=Test::Array(Test::leftBone);
 fixture.actual=fixture.oldPalette;
 auto visualPalette=Test::Array(Test::rightBone);
 fixture.gameReplacement=Test::Array(Test::bip);
 {
  RuntimeGameBones::Rig rig;
  rig.display=std::make_unique<Display::Binding>();
  auto& binding=*rig.display;
  using RuntimeShapes::Ref;
  rig.animator=Ref::Make(Test::animator,true);
  binding.animator=Ref::Make(Test::animator,true);
  binding.root=Ref::Make(Test::newRoot,false);
  binding.palettes.emplace(renderer,Display::Palette{Ref::Make(renderer,true),Ref::Make(fixture.oldPalette,false),
                           Ref::Make(visualPalette,false),Ref::Make(RuntimeShapes::SourceMesh(renderer),true)});
  auto& roots=binding.palettes.at(renderer).roots;
  fixture.rootBone=fixture.skinningRoot=Test::leftBone;
  for(auto& root:roots)root={Ref::Make(Test::leftBone,true),Ref::Make(Test::rightBone,false)};
  binding.Publish();
  Require(binding.Current()&&fixture.actual==visualPalette&&fixture.culling==0,
          "display palette did not reach the existing Renderer");
  Require(!fixture.dynamicBounds,"display palette enabled offscreen skinning on an existing Renderer");
  Require(fixture.rootBone==Test::rightBone&&fixture.skinningRoot==Test::rightBone&&
          Display::GetNativeRoot<Display::RootBone>(renderer)==Test::leftBone&&
          Display::GetNativeRoot<Display::SkinningRoot>(renderer)==Test::leftBone,
          "display palette and skinning roots did not switch together while preserving native reads");
  Display::SetNativeRoot<Display::SkinningRoot>(renderer,Test::leftBone);
  Require(fixture.skinningRoot==Test::rightBone&&binding.Current(),"native root round trip changed the displayed pose");
  const EiemAuthorBoneAnimation::TransformSample pose{2,0,0,0,0,0,1,1,1,1};
  RuntimeGameBones::Bone bone{Ref::Make(Test::leftBone,true),true};
  bone.bindPose=pose;
  rig.plan.emplace_back(nullptr,&bone);
  rig.nativePose=true;
  rig.faceSkeletons["Native"]=1;
  rig.displayKeyed.insert(Test::leftBone);
  binding.nodes.emplace(Test::leftBone,Display::Node{Ref::Make(Test::leftBone,true),Ref::Make(Test::rightBone,false)});
  binding.nodes.emplace(Test::bip,Display::Node{Ref::Make(Test::bip,true),Ref::Make((void*)0x9298,false)});
  ShapeAnimation clip;
  clip.faceTracks.resize(1);
  clip.clipClock=true;
  RuntimeGameBones::ApplyDisplay(rig,clip,nullptr,{},0,{});
  Require(fixture.displayedX==2&&fixture.actual==visualPalette,
          "an NPC without a ready face component could not play its body pose");
  Require(fixture.displayedUnkeyedX==7,"native graph pose leaked into an unkeyed Mod display bone");
  clip.clipClock=false;
  RuntimeGameBones::ApplyDisplay(rig,clip,nullptr,{},0,{});
  Require(fixture.displayedUnkeyedX==9,"game-clock animation lost its native pose input");
  const auto gameRead=Display::GetNativeBones(renderer);
  Require(gameRead!=fixture.oldPalette&&FullResourceReload::ReferenceArray(gameRead).front()==Test::leftBone,
          "game received the display bones or could mutate the saved native palette");
  Display::SetNativeBones(renderer,gameRead);
  Require(binding.Current()&&fixture.actual==visualPalette,
          "writing the unchanged native palette replaced the playing NPC's display palette");
  binding.SetShape(renderer,0,75);
  Display::SetNativeWeight(renderer,0,42);
  Require(fixture.weight==75&&Display::GetNativeWeight(renderer,0)==42,
          "display morph overwrote native morph intent");
  Display::SetNativeBones(renderer,fixture.gameReplacement);
  Display::SetNativeRoot<Display::SkinningRoot>(renderer,Test::bip);
  Require(!binding.Current(),"display binding did not observe a game palette change");
 }
 Require(fixture.actual==fixture.gameReplacement&&fixture.weight==42&&fixture.culling==2&&
         fixture.rootBone==Test::leftBone&&fixture.skinningRoot==Test::bip&&
         !fixture.dynamicBounds&&fixture.destroyed==1&&Display::installed.empty(),
         "display retirement lost current game inputs or retained its objects");
 Display::api=previousApi;
 Display::originalGet=previousGet;
 Display::originalSet=previousSet;
 Display::rootApis=previousRoots;
 Display::originalGetWeight=previousGetWeight;
 Display::originalSetWeight=previousSetWeight;
 RuntimeShapes::visibilityThread=previousThread;
 RuntimeAuthorTransforms::api.destroy=previousDestroy;
 RuntimeBones::methods=previousMethods;
 RuntimeGameBones::api=previousGameApi;
 il2cpp_runtime_invoke=previousInvoke;
 std::cout<<"PASS display palette and morph ownership preserve native reads, live writes and retirement\n";
}

void GameRigSkinBoundsRegression() {
 using namespace RuntimeGameBones;
 static auto unrelatedSkin=reinterpret_cast<void*>(0x9200);
 static auto solver=reinterpret_cast<void*>(0x9217);
 static auto companionBone=reinterpret_cast<void*>(0x9219);
 struct Fixture {
  std::map<void*,unsigned char> dynamic;
  std::vector<void*> skins;
  std::array<float,3> position{};
  std::array<float,3> companionPosition{};
  std::array<float,4> rotation{0,0,0,1};
  std::array<float,3> scale{1,1,1};
  int frame=0,collections=0,writes=0,ikCalls=0,clothCalls=0;
  bool dialogSetup=false;
  float sourceShape=10,authorShape=0;
  std::array<float,3> physicsLocal{};
  std::array<float,4> physicsRotation{0,0,0,1},displayedPhysicsRotation{0,0,0,1};
  float simulate=.25f,blend=.5f,clothInput=0,displayedPhysics=0,previousSolve=4.f;
  float previewSpeed=1.25f;
  int clothCompletes=0;
  int magicaCompletes=0;
  bool animatorBuffer=false,fallbackCloth=false,failProjectionWrite=false,writeFirst=false;
  bool globalSegment=false;
  bool failPose=false;
  unsigned char animatorEnabled=1,keepAnimatorState=0,otherAnimatorEnabled=1,solverActive=0;
 };
 static Fixture fixture;
 fixture={};
 fixture.dynamic={{Test::oldRenderer,0},{Test::newRenderer,0},
                  {Test::auxiliaryRenderer,1},{Test::unrelatedRenderer,0},{unrelatedSkin,0}};
 fixture.skins={Test::oldRenderer,Test::auxiliaryRenderer,Test::unrelatedRenderer,unrelatedSkin};
 const auto previousApi=api;
 const auto previousInvoke=il2cpp_runtime_invoke;
 const auto previousMethods=RuntimeBones::methods;
 const auto previousFrame=RuntimeShapes::api.frame;
 api.animatorType=Ref::Make((void*)0x9201,false);
 api.skinType=Ref::Make((void*)0x9202,false);
 api.updateWhenOffscreen=(void*)0x9203;api.setUpdateWhenOffscreen=(void*)0x9204;
 api.parentComponent=(void*)0x9205;api.componentTransform=(void*)0x9206;
 api.position=(void*)0x9207;api.rotation=(void*)0x9208;api.scale=(void*)0x9209;
 api.animatorEnabled=(void*)0x9212;api.setAnimatorEnabled=(void*)0x9213;
 api.keepAnimatorState=(void*)0x9214;api.setKeepAnimatorState=(void*)0x9215;
 api.active=(void*)0x9216;
 RuntimeBones::methods={FullResourceReload::api.parent,(void*)0x920A,(void*)0x920B,(void*)0x920C};
 RuntimeShapes::api.frame=(void*)0x920D;
 const auto previousRoot=RuntimeShapes::api.rootBone;
 const auto previousBones=RuntimeShapes::api.bones;
 const auto previousComponents=FullResourceReload::api.components;
 RuntimeShapes::api.rootBone=(void*)0x920E;
 RuntimeShapes::api.bones=(void*)0x920F;
 FullResourceReload::api.components=(void*)0x9210;
 il2cpp_runtime_invoke=[](void* method,void* self,void** args,void** error)->void* {
  switch(uintptr_t(method)) {
   case 0x9203:return &fixture.dynamic.at(self);
   case 0x9204:++fixture.writes;fixture.dynamic.at(self)=*static_cast<unsigned char*>(args[0]);return nullptr;
   case 0x9205:return self==Test::foreignRoot?Test::foreignRoot:Test::animator;
   case 0x9206:return Test::prefabTransform;
   case 0x9207:
    if(std::exchange(fixture.failPose,false))throw std::runtime_error("fixture pose read failure");
    if(self==Test::leftBone)return fixture.physicsLocal.data();
    return (self==companionBone?fixture.companionPosition:fixture.position).data();
   case 0x9208:return (self==Test::leftBone?fixture.physicsRotation:fixture.rotation).data();
   case 0x9209:return fixture.scale.data();
   case 0x920A:
    if(self==Test::rightBone)fixture.displayedPhysics=*static_cast<float*>(args[0]);
    else std::copy_n(static_cast<float*>(args[0]),3,(self==Test::leftBone?fixture.physicsLocal:
         self==companionBone?fixture.companionPosition:fixture.position).begin());
    return nullptr;
   case 0x920B:
    if(std::exchange(fixture.failProjectionWrite,false))throw std::runtime_error("fixture partial pose write failure");
    std::copy_n(static_cast<float*>(args[0]),4,(self==Test::leftBone?fixture.physicsRotation:
        self==Test::rightBone?fixture.displayedPhysicsRotation:fixture.rotation).begin());return nullptr;
   case 0x920C:std::copy_n(static_cast<float*>(args[0]),3,fixture.scale.begin());return nullptr;
   case 0x920D:return &fixture.frame;
   case 0x920E:return self==Test::unrelatedRenderer?Test::foreignRoot:Test::skeletonRoot;
   case 0x920F:return Test::Array(self==unrelatedSkin?Test::rightBone:Test::leftBone);
   case 0x9210:
    Require(self==Test::oldRoot&&args[0]==(void*)0x9202&&*static_cast<unsigned char*>(args[1]),
            "dynamic skin discovery escaped the matched Animator or excluded inactive LODs");
    ++fixture.collections;
    return Test::Array(fixture.skins);
   case 0x9212:return self==Test::animator?&fixture.animatorEnabled:&fixture.otherAnimatorEnabled;
   case 0x9213:
    Require(self==Test::animator,"animation toggled an unrelated Animator");
    fixture.animatorEnabled=*static_cast<unsigned char*>(args[0]);return nullptr;
   case 0x9214:return &fixture.keepAnimatorState;
   case 0x9215:fixture.keepAnimatorState=*static_cast<unsigned char*>(args[0]);return nullptr;
   case 0x9216:return &fixture.solverActive;
   case 0x9218:return nullptr;
   case 0x921A:return *static_cast<int*>(args[0])==0?&fixture.sourceShape:&fixture.authorShape;
   case 0x921B:(*static_cast<int*>(args[0])==0?fixture.sourceShape:fixture.authorShape)=*static_cast<float*>(args[1]);return nullptr;
   case 0x9221:return self;
   case 0x9222:return &fixture.animatorEnabled;
   case 0x9223:return nullptr;
   case 0x922A:
    Require(self==(void*)0x9228,"Magica compute getter lost its manager instance");
    return (void*)0x9229;
   case 0x922B:
    Require(self==(void*)0x9229,"Magica job completion lost its compute instance");
    ++fixture.magicaCompletes;
    return nullptr;
   case 0x9226:return &fixture.previewSpeed;
   case 0x9227:fixture.previewSpeed=*static_cast<float*>(args[0]);return nullptr;
   default:return Test::Invoke(method,self,args,error);
  }
 };
 Package package;package.id="AnimationMod";package.defaults["$speed"]=1;
 const BoneTarget key{"Native","Root/Bip001/Left"};
 const BoneTarget companionKey{"Companion","Root/Hip"};
 const TransformSample pose{1,0,0,0,0,0,1,1,1,1};
 ShapeAnimation clip;clip.id="Clip";clip.duration=4;clip.speedVariable="$speed";clip.clipClock=true;
 clip.boneTracks.push_back({key.first,key.second,{pose,pose}});
 const TransformSample companionEnd{4,0,0,0,0,0,1,1,1,1};
 clip.boneTracks.push_back({companionKey.first,companionKey.second,{pose,companionEnd}});
 for(const auto* variable:{"$source_shape","$author_shape"}){
  package.defaults[variable]=0;
  clip.tracks[variable]={0,1};
 }
 package.shapeAnimations[clip.id]=clip;
 auto synchronized=clip;
 synchronized.id="Synchronized";synchronized.clipClock=false;synchronized.gameClock=true;
 package.shapeAnimations[synchronized.id]=synchronized;
 auto unmatched=clip;
 unmatched.id="Unmatched";unmatched.boneTracks.front().path="Missing";
 package.shapeAnimations[unmatched.id]=unmatched;
 ShapeAnimation independent;
 independent.id="Independent";independent.duration=4;independent.speedVariable="$independent_speed";
 independent.tracks["$independent_track"]={0,1};
 independent.boneTracks.push_back({companionKey.first,"Root/Guide",{pose,companionEnd}});
 package.defaults["$independent_speed"]=1;
 package.defaults["$independent_track"]=0;
 package.shapeAnimations[independent.id]=independent;
 auto graph=std::make_shared<const std::vector<Package>>(std::vector<Package>{package});
 auto controls=RuntimeControls::Prepare(graph,EiemGlobalConfig{});
 RuntimeControls::Swap(controls);
 auto& player=RuntimeControls::animations.at(package.id);
 auto& group=rigs[Test::animator];
 group.animator=Ref::Make(Test::animator,true);
 auto& rig=group.packages[package.id];
 rig.animator=group.animator;rig.owner=Ref::Make(Test::oldRoot,true);rig.package=package.id;
 rig.bones.emplace(key,Bone{Ref::Make(Test::left,true),true,1});
 auto& skin=RuntimeShapes::bound[Test::oldRenderer];
 skin.renderer=Ref::Make(Test::oldRenderer,true);skin.mesh=Ref::Make(Test::oldMesh,false);
 skin.marker="OtherModPart";skin.modelReady=true;
 player.Play(clip);
 group.solvers.emplace(solver,Ref::Make(solver,true));
 solverOwners.emplace(solver,Test::animator);
 const auto previousIk=originalIk;
 const auto previousShapeEnabled=RuntimeShapes::enabled.exchange(true);
 const auto previousVisibilityThread=RuntimeShapes::visibilityThread.exchange(GetCurrentThreadId());
 originalIk=[](void* instance,void*) {
  ++fixture.ikCalls;
  if(instance==solver)fixture.position[0]=2;
 };
 SolveIk(solver,nullptr);
 DispatchAnimation(group,Stage::Tail);
 Require(fixture.ikCalls==0&&fixture.position[0]==1,
         "native IK changed the authored pose during independent playback");
 SolveIk(reinterpret_cast<void*>(0x9220),nullptr);
 Require(fixture.ikCalls==1,"unbound solver did not run its native IK");
 fixture.position[0]=0;
 ++fixture.frame;
 DispatchAnimation(group,Stage::Tail);
 Require(!fixture.animatorEnabled&&fixture.keepAnimatorState&&fixture.otherAnimatorEnabled,
         "independent clip did not suspend just the matched Animator and preserve its state");
 Require(fixture.position[0]==1&&fixture.dynamic.at(Test::oldRenderer)==1,
         "a skin from a separate Mod did not update bounds when its bone ancestor was animated");
 Require(fixture.dynamic.at(Test::unrelatedRenderer)==0&&fixture.dynamic.at(unrelatedSkin)==0&&fixture.writes==1,
         "animation changed an unrelated skin or wrote a game-owned flag");
 player.Pause(clip);
 ++fixture.frame;
 SolveIk(solver,nullptr);
 Require(fixture.ikCalls==1&&fixture.position[0]==1,"paused authored pose was changed by native IK");
 Require(!fixture.animatorEnabled&&fixture.dynamic.at(Test::oldRenderer)==1&&fixture.collections==1&&fixture.writes==1,
         "paused pose lost dynamic bounds or repeated skin discovery");
 RuntimeShapes::RegisterRenderer(Test::newRenderer,Test::newMesh,true);
 Require(fixture.dynamic.at(Test::newRenderer)==1,"a skin completed during playback missed dynamic bounds");
 RuntimeShapes::RetireRenderer(Test::oldRenderer);
 fixture.skins.front()=Test::newRenderer;
 Require(fixture.dynamic.at(Test::oldRenderer)==0&&fixture.dynamic.at(Test::newRenderer)==1,
         "retiring a skin did not release just that skin's bounds");
 auto reload=RuntimeControls::Prepare(graph,EiemGlobalConfig{});
 RuntimeControls::MergeLive(reload);
 RuntimeControls::Swap(reload);
 ++fixture.frame;
 DispatchAnimation(group,Stage::Tail);
 Require(!fixture.animatorEnabled&&RuntimeControls::animations.at(package.id).clips.at(clip.id).paused&&fixture.dynamic.at(Test::newRenderer)==1&&
         fixture.dynamic.at(Test::oldRenderer)==0,
         "control-only F10 did not rebuild bounds for the retained paused pose");
 RuntimeStory::installed=true;
 const auto previousInstance=std::exchange(FullResourceReload::api.instance,(void*)0x9218);
 const auto previousGetWeight=std::exchange(RuntimeShapes::api.getWeight,(void*)0x921A);
 const auto previousSetWeight=std::exchange(RuntimeShapes::api.setWeight,(void*)0x921B);
 rig.bones.emplace(companionKey,Bone{Ref::Make(companionBone,true),false,1});
 auto& storyShapes=rig.shapes[Test::newRenderer];
 storyShapes.renderer=Ref::Make(Test::newRenderer,true);
 storyShapes.mesh=Ref::Make(Test::newMesh,false);
 BindShapeChannels(storyShapes,{{"Game",0}},{{"Game","$source_shape"}},{"$source_shape"},true);
 BindShapeChannels(storyShapes,{{"Author",1}},{{"Author","$author_shape"}},{"$author_shape"});
 shapeOwners[Test::newRenderer].insert(&rig);
 rig.planDirty=true;
 Require(RuntimeControls::SeekAnimation(graph->front(),clip,1),"pre-story pose seek failed");
 ++fixture.frame;
 DispatchAnimation(group,Stage::Tail);
 RuntimeStory::originalMainPrepare=[](void*,void*,void*){
  RuntimeStory::Refresh();
  Require(RuntimeControls::storyOwnsAnimation&&fixture.animatorEnabled&&!fixture.keepAnimatorState&&
          fixture.position[0]==0&&fixture.dynamic.at(Test::newRenderer)==0&&
          fixture.companionPosition[0]==1.75f&&fixture.sourceShape==10&&fixture.authorShape==25,
          "native story setup observed the paused Mod pose, Animator or bounds");
  SolveIk(solver,nullptr);
  Require(fixture.position[0]==2,"native solver was skipped inside story setup");
  fixture.position[0]=0;
 };
 RuntimeStory::MainPrepare(nullptr,nullptr,nullptr);
 auto& storyPlayer=RuntimeControls::animations.at(package.id);
 Require(storyPlayer.clips.at(clip.id).playing&&storyPlayer.clips.at(clip.id).paused&&
         storyPlayer.clips.at(clip.id).time==1,
         "story reset the running animation group or its paused playhead");
 std::set<std::string> changed;
 fixture.position[0]=2;
 fixture.sourceShape=80;
 Require(RuntimeControls::SeekAnimation(graph->front(),clip,2),"story rejected animation scrubbing");
 ++fixture.frame;
 DispatchAnimation(group,Stage::Tail);
 Require(fixture.animatorEnabled&&fixture.position[0]==2&&fixture.sourceShape==80&&
         fixture.companionPosition[0]==2.5f&&fixture.authorShape==50&&fixture.dynamic.at(Test::newRenderer)==0,
         "story seek did not isolate the authored bone and shape from native output");
 storyPlayer.Play(independent);
 Require(RuntimeControls::SwitchAnimationGroup(graph->front(),clip,changed),"story rejected animation group selection");
 Require(storyPlayer.clips.at(independent.id).playing,"starting a game rig clip stopped an independent animation");
 storyPlayer.Stop(independent);
 RuntimeControls::AdvanceAnimations(3);
 ++fixture.frame;
 const auto previousCloth=originalCloth;
 originalCloth=[](void*,void*){
  Require(fixture.animatorEnabled&&fixture.position[0]==2&&fixture.companionPosition[0]==3.25f,
          "the cloth solver observed a stale author pose or an overwritten native pose");
  ++fixture.clothCalls;
 };
 UpdateCloth(nullptr,nullptr);
 originalCloth=previousCloth;
 DispatchAnimation(group,Stage::Tail);
 Require(storyPlayer.clips.at(clip.id).time==3&&fixture.animatorEnabled&&fixture.position[0]==2&&
         fixture.sourceShape==80&&fixture.companionPosition[0]==3.25f&&fixture.authorShape==75&&fixture.clothCalls==1,
         "story playback did not advance author tracks independently of the native actor");
 auto& pending=DemandGenerationReload::pending;
 const auto queued=std::make_shared<DemandGenerationReload::Prepared>();
 const auto previousPending=std::exchange(pending,queued);
 const bool reloadActive=std::exchange(DemandGenerationReload::active,false);
 DemandGenerationReload::Frame();
 Require(pending==queued,"story consumed a queued resource reload");
 std::vector<DemandGenerationReload::PathReload> previousPaths;
 previousPaths.swap(DemandGenerationReload::reloads);
 auto& dormant=DemandGenerationReload::reloads.emplace_back();
 dormant.path="queued unrelated prefab";
 const auto previousCursor=std::exchange(DemandGenerationReload::cursor,0);
 DemandGenerationReload::active=true;
 DemandGenerationReload::Frame();
 Require(!dormant.rawCaptured&&dormant.lastError.empty()&&DemandGenerationReload::active,
         "story began a new Prefab reload turn in an already published transaction");
 previousPaths.swap(DemandGenerationReload::reloads);
 DemandGenerationReload::cursor=previousCursor;
 pending=previousPending;
 DemandGenerationReload::active=reloadActive;
 RuntimeStory::Refresh();
 Require(!RuntimeControls::storyOwnsAnimation&&storyPlayer.clips.at(clip.id).time==3,
         "story cleanup reset the author's playhead");
 ++fixture.frame;
 DispatchAnimation(group,Stage::Tail);
 Require(!fixture.animatorEnabled&&fixture.position[0]==1&&fixture.sourceShape==75,
         "native animation output did not return after story cleanup");
 RuntimeStory::originalDialogSetup=[](void*,unsigned char synchronous,void*){
  Require(synchronous&&RuntimeControls::storyOwnsAnimation&&fixture.animatorEnabled&&fixture.position[0]==2&&fixture.sourceShape==80,
          "native dialog setup ran before Mod pose handoff");
  fixture.dialogSetup=true;
 };
 RuntimeStory::DialogSetup(nullptr,1,nullptr);
 Require(fixture.dialogSetup&&storyPlayer.clips.at(clip.id).time==3,
         "native dialog interrupted the author's playhead");
 RuntimeStory::Refresh();
 ++fixture.frame;
 DispatchAnimation(group,Stage::Tail);
 RuntimeStory::originalMainStart=[](void*,void* handle,unsigned char force,void*){
  Require(handle==Test::oldRoot&&force&&RuntimeControls::storyOwnsAnimation&&fixture.animatorEnabled&&
          fixture.position[0]==2&&fixture.companionPosition[0]==3.25f,
          "the deferred cutscene callback used the Mod pose or lost its original arguments");
 };
 RuntimeStory::MainStart(nullptr,Test::oldRoot,1,nullptr);
 RuntimeStory::Refresh();
 RuntimeStory::installed=false;
 FullResourceReload::api.instance=previousInstance;
 fixture.solverActive=1;
 storyPlayer.Play(unmatched);
 Require(RuntimeControls::SeekAnimation(graph->front(),unmatched,2),"author-only pose seek failed");
 ++fixture.frame;
 const auto ikCalls=fixture.ikCalls;
 SolveIk(solver,nullptr);
 Require(fixture.ikCalls==ikCalls+1&&fixture.companionPosition[0]==3.25f,
         "native IK dispatched or changed the author-only animation");
 originalCloth=[](void*,void*){
  Require(fixture.animatorEnabled&&fixture.position[0]==2&&fixture.companionPosition[0]==2.5f,
          "an active native solver prevented author-only pose input to cloth");
  fixture.companionPosition[0]=2.75f;
  ++fixture.clothCalls;
 };
 UpdateCloth(nullptr,nullptr);
 originalCloth=previousCloth;
 DispatchAnimation(group,Stage::Tail);
 Require(fixture.clothCalls==2&&fixture.companionPosition[0]==2.75f,
         "the animation tail discarded the cloth solver's output");
 fixture.solverActive=0;
 // Exercise display playback before the render tail can write the display rig.
 // The native read job must see the author's pose without disabling the Animator.
 const auto previousDisplayMode=std::exchange(useDisplayPlayback,true);
 const auto previousDisplayEnabled=std::exchange(DisplayPose::enabled,true);
 namespace Cloth=GameAnimationCloth;
 const auto previousProjection=std::exchange(Cloth::projectionReady,true);
 const auto previousClothApi=Cloth::api;
 Cloth::api.process=(void*)0x9221;Cloth::api.running=(void*)0x9222;
 Cloth::api.apply=(void*)0x9223;Cloth::api.simulate=(void*)0x9224;Cloth::api.blend=(void*)0x9225;
 const auto previousField=il2cpp_field_get_value;
 const auto previousSetField=il2cpp_field_set_value;
 const auto previousStaticField=il2cpp_field_static_get_value;
 il2cpp_field_get_value=[](void* self,void* field,void* out){
  if(field==(void*)0x9224||field==(void*)0x9225){
   *static_cast<float*>(out)=field==(void*)0x9224?fixture.simulate:fixture.blend;
  }else Test::FieldValue(self,field,out);
 };
 il2cpp_field_set_value=[](void*,void* field,void* value){
  (field==(void*)0x9224?fixture.simulate:fixture.blend)=*static_cast<float*>(value);
 };
 il2cpp_field_static_get_value=[](void*,void* out){*static_cast<unsigned char*>(out)=fixture.animatorBuffer;};
 const auto previousRead=Cloth::originalRead;
 const auto previousBufferedWrite=Cloth::originalWriteBuffered;
 const auto previousReadSchedule=Cloth::originalScheduleRead;
 const auto previousWriteSchedule=Cloth::originalScheduleWrite;
 const auto previousComplete=Cloth::complete;
 Cloth::originalRead=[](void*,Cloth::JobHandle input,void*){
  Cloth::JobHandle result{};
  Cloth::ScheduleRead(&input,(void*)0x9230,8,&result);
  return result;
 };
 Cloth::originalScheduleRead=[](void*,void*,int,Cloth::JobHandle* result){*result={1,0};};
 Cloth::originalScheduleWrite=[](void*,void* array,Cloth::JobHandle* result){
  *result={array==(void*)0x9230?2ull:3ull,0};
 };
 Cloth::originalWriteBuffered=[](void*,Cloth::JobHandle input,void*){
  Cloth::JobHandle result{};
  Cloth::ScheduleWrite(&input,(void*)0x9230,&result);
  return result;
 };
 Cloth::complete=[](Cloth::JobHandle* handle){
  ++fixture.clothCompletes;
  if(handle->group==1)fixture.clothInput=fixture.position[0];
  if(handle->group==2){
   fixture.physicsLocal[0]=fixture.previousSolve-fixture.position[0];
   if(fixture.globalSegment){fixture.physicsLocal={0,.008f,0};fixture.physicsRotation={.7071068f,0,0,.7071068f};}
  }
 };
 rig.clothBound=true;
 auto& chain=rig.cloth.emplace_back();
 chain.component=Ref::Make(Test::oldRoot,true);
 chain.roots.push_back(Ref::Make(Test::left,true));
 storyPlayer.Play(clip);
 ++fixture.frame;
 originalCloth=[](void*,void*){
  Require(fixture.animatorEnabled&&fixture.position[0]==2,"cloth entry observed a modified story pose");
  fixture.failProjectionWrite=fixture.fallbackCloth;
  if(fixture.writeFirst){
   auto write=Cloth::WriteBufferedTransform(nullptr,{},nullptr);
   Cloth::Complete(write);
  }
  auto read=Cloth::ReadTransform(nullptr,{4,0},nullptr);
  Cloth::Complete(read);
  Require(fixture.position[0]==2,"cloth read leaked the displayed pose back to the game");
  Cloth::JobHandle dependency{},write{};
  Cloth::ScheduleWrite(&dependency,(void*)0x9231,&write);
  Require(write.group==3,"unrelated Transform job was completed by the display animation");
  if(!fixture.writeFirst){
   fixture.previousSolve=fixture.clothInput+3.f;
   Cloth::ScheduleWrite(&dependency,(void*)0x9230,&write);
   Cloth::Complete(write);
  }
  Require(fixture.position[0]==2,"cloth write leaked the displayed pose back to the game");
  if(fixture.writeFirst)fixture.previousSolve=fixture.clothInput+3.f;
 };
 UpdateCloth(nullptr,nullptr);
 Require(fixture.clothInput==1&&fixture.physicsLocal[0]==3&&fixture.clothCompletes==3,
         "native cloth read or synchronous write used the game's pose instead of the displayed animation");
 Require(fixture.simulate==.25f&&fixture.blend==.5f,"after cloth, gameplay weights did not restore");
 fixture.writeFirst=true;
 fixture.previousSolve=6;
 ++fixture.frame;
 rig.display=std::make_unique<DisplayPose::Binding>();
 rig.display->nodes.emplace(Test::leftBone,DisplayPose::Node{Ref::Make(Test::leftBone,true),Ref::Make(Test::rightBone,false)});
 rig.displayClothBones[Test::leftBone].push_back(0);
 rig.lastDisplayFrame=fixture.frame;
 UpdateCloth(nullptr,nullptr);
 Require(fixture.clothInput==1&&fixture.physicsLocal[0]==3&&fixture.displayedPhysics==5,
         "unkeyed native cloth output did not reach the display bone without leaking into the game pose");
 auto& segment=RuntimeGlobalCloth::bindings[Test::leftBone];
 segment.target.bone=Ref::Make(Test::leftBone,true);
 segment.target.animator=group.animator;
 segment.target.preview=true;
 segment.component=chain.component;
 segment.ready=true;
 segment.blend=.5f;
 chain.authored=true;
 fixture.globalSegment=true;
 fixture.physicsLocal={.008f,0,0};
 fixture.physicsRotation={.5f,0,0,.8660254f};
 ++fixture.frame;
 rig.lastDisplayFrame=fixture.frame;
 UpdateCloth(nullptr,nullptr);
 Require(RuntimeBones::SameRotation(fixture.displayedPhysicsRotation,{.3535534f,.3535534f,.6123724f,.6123724f})&&
         fixture.physicsLocal==std::array<float,3>{.008f,0,0}&&
         RuntimeBones::SameRotation(fixture.physicsRotation,{.5f,0,0,.8660254f}),
         "projected global cloth replaced the animation twist or leaked display output into the game's skeleton");
 RuntimeGlobalCloth::bindings.erase(Test::leftBone);
 fixture.globalSegment=false;
 chain.authored=false;
 {
  const auto previousMagica=std::move(Cloth::magicaApi);
  const auto previousMagicaReady=std::exchange(Cloth::magicaProjectionReady,true);
  Cloth::magicaApi.teamActive=Cloth::api.running;
  Cloth::magicaApi.apply=Cloth::api.apply;
  Cloth::magicaApi.compute=(void*)0x922A;
  Cloth::magicaApi.complete=(void*)0x922B;
  Cloth::magicaApi.simulate=Cloth::api.simulate;
  Cloth::magicaApi.blend=Cloth::api.blend;
  const bool previousEligible=std::exchange(chain.eligible,true);
  chain.backend=Cloth::Backend::Magica;
  chain.moving.push_back(Ref::Make(Test::leftBone,true));
  Cloth::originalMagicaRead=[](void*,void*){
   Cloth::JobHandle dependency{},result{};
   Cloth::ScheduleRead(&dependency,(void*)0x9230,8,&result);
   Require(!result.group,"Magica job kept a dependency on a transient pose");
  };
  Cloth::originalMagicaWrite=[](void*,int buffer,void*){
   Require(buffer==1,"Magica write lost the native buffer index");
   Cloth::JobHandle dependency{},result{};
   Cloth::ScheduleWrite(&dependency,(void*)0x9230,&result);
   Require(!result.group,"Magica write was not collected");
  };
  originalMagicaCloth=[](void*,void*){
   Require(!Cloth::projection&&fixture.simulate==1.f&&fixture.blend==1.f,
           "Magica did not open an independent native weight scope");
   Cloth::ReadMagicaTransform(nullptr,nullptr);
   fixture.previousSolve=fixture.clothInput+3.f;
   Cloth::WriteMagicaTransform(nullptr,1,nullptr);
  };
  fixture.physicsLocal={.5f,0,0};
  ++fixture.frame;
  rig.lastDisplayFrame=fixture.frame;
  UpdateMagicaCloth((void*)0x9228,nullptr);
  Require(fixture.clothInput==1&&fixture.displayedPhysics==3&&fixture.physicsLocal[0]==.5f&&
          fixture.animatorEnabled&&fixture.position[0]==2&&fixture.simulate==.25f&&fixture.blend==.5f&&
          fixture.magicaCompletes==2,
          "Magica playback did not publish its solved pose or altered the native actor");
  originalMagicaCloth=nullptr;
  Cloth::originalMagicaRead=nullptr;
  Cloth::originalMagicaWrite=nullptr;
  Cloth::magicaProjectionReady=previousMagicaReady;
  Cloth::magicaApi=previousMagica;
  chain.eligible=previousEligible;
  chain.backend=Cloth::Backend::Beyond;
  chain.moving.clear();
 }
 {
  namespace Effects=RuntimeGameBones::PreviewAnimationEffects;
  namespace Idle=RuntimeGameBones::NativeSpecialIdle;
  static int played=0;
  static int eventPlayed=0;
  static int idlePlayed=0;
  played=0;
  eventPlayed=0;
  idlePlayed=0;
  const auto previousEffect=Effects::originalEnter;
  const auto previousEvent=Effects::originalEvent;
  const auto previousIdle=Idle::originalPlay;
  const auto previousGetSpeed=std::exchange(Effects::getSpeed,(void*)0x9226);
  const auto previousSetSpeed=std::exchange(Effects::setSpeed,(void*)0x9227);
  const auto previousAnimationAnimator=FullResourceReload::api.animationAnimator;
  FullResourceReload::api.animationAnimator=api.parentComponent;
  Idle::originalPlay=[](void*,void* id,void* info){
   Require(id==(void*)0x9236&&info==(void*)0x9237,"native special idle lost its arguments");
   ++idlePlayed;
  };
  const auto idle=[](void* component){Idle::Start(component,(void*)0x9236,(void*)0x9237);};
  Effects::originalEnter=[](void* self,void*,void* state,int layer,void* info){
   Require(self==(void*)0x9232&&state==(void*)0x9233&&layer==2&&info==(void*)0x9234,
           "native effect callback lost its arguments");
   ++played;
  };
  const auto enter=[](void* animator){Effects::Enter((void*)0x9232,animator,(void*)0x9233,2,(void*)0x9234);};
  Effects::originalEvent=[](void* self,void* event,void*,void* object,void* info){
   Require(self==(void*)0x9232&&event==(void*)0x9233&&object==(void*)0x9235&&info==(void*)0x9234,
           "native effect event lost its arguments");
   ++eventPlayed;
  };
  const auto event=[](void* animator){Effects::Event((void*)0x9232,(void*)0x9233,animator,(void*)0x9235,(void*)0x9234);};
  const bool previousStory=std::exchange(RuntimeControls::storyOwnsAnimation,false);
  const bool previousContract=std::exchange(RuntimeControls::storyAnimationContract,true);
  FullResourceReload::liveUIModels[Test::oldRoot].root=rig.owner;
  enter(Test::animator);
  event(Test::animator);
  idle(Test::animator);
  Require(played==0&&eventPlayed==0&&idlePlayed==0,"native effect or idle started over a displayed Mod action");
  rig.previewDecoAnimators.emplace(Test::rightBone,Ref::Make(Test::rightBone,true));
  Effects::decoOwners.emplace(Test::rightBone,&rig);
  enter(Test::rightBone);
  event(Test::rightBone);
  Require(played==0&&eventPlayed==0,"a native decoration Animator played an effect over the Mod action");
  Effects::ForgetDeco(rig);
  enter(Test::foreignRoot);
  event(Test::foreignRoot);
  idle(Test::foreignRoot);
  rig.previewEffectsSuppressed=true;
  Effects::PauseAnimator(rig,Test::animator);
  Require(fixture.previewSpeed==0&&fixture.animatorEnabled,"preview source did not pause cleanly");
  RuntimeStory::Enter();
  Require(!rig.previewEffectsSuppressed&&fixture.previewSpeed==1.25f&&rig.display&&
          storyPlayer.clips.at(clip.id).playing,"story entered with a paused preview or stopped the author's action");
  enter(Test::animator);
  event(Test::animator);
  idle(Test::animator);
  RuntimeControls::storyOwnsAnimation=false;
  storyPlayer.Stop(clip);
  enter(Test::animator);
  event(Test::animator);
  idle(Test::animator);
  storyPlayer.Play(clip);
  FullResourceReload::liveUIModels.erase(Test::oldRoot);
  enter(Test::animator);
  event(Test::animator);
  idle(Test::animator);
  Require(played==4&&eventPlayed==4,"preview effect filtering affected another Animator, story, stop, or the world");
  Require(idlePlayed==3,"native special idle filtering affected another Animator, story, or stop");
  ++RuntimeControls::revision;
  idle(Test::animator);
  --RuntimeControls::revision;
  Require(idlePlayed==4,"native special idle filtering survived a retired control generation");
  Idle::originalPlay=previousIdle;
  FullResourceReload::api.animationAnimator=previousAnimationAnimator;
  Effects::originalEnter=previousEffect;
  Effects::originalEvent=previousEvent;
  Effects::getSpeed=previousGetSpeed;
  Effects::setSpeed=previousSetSpeed;
  RuntimeControls::storyOwnsAnimation=previousStory;
  RuntimeControls::storyAnimationContract=previousContract;
 }
 fixture.animatorBuffer=true;
 ++fixture.frame;
 UpdateCloth(nullptr,nullptr);
 Require(fixture.clothInput==2,"unsupported animator-buffer mode still borrowed the author pose");
 fixture.animatorBuffer=false;
 fixture.fallbackCloth=true;
 ++fixture.frame;
 UpdateCloth(nullptr,nullptr);
 Require(fixture.clothInput==2&&fixture.position[0]==2&&fixture.simulate==.25f&&fixture.blend==.5f,
         "a failed projection did not fall back to original reads and writes");
 fixture.fallbackCloth=false;
 storyPlayer.Stop(clip);
 ++fixture.frame;
 UpdateCloth(nullptr,nullptr);
 Require(fixture.clothInput==2&&fixture.position[0]==2,"stopping playback left the cloth projection active");
 originalCloth=previousCloth;
 Cloth::originalRead=previousRead;
 Cloth::originalWriteBuffered=previousBufferedWrite;
 Cloth::originalScheduleRead=previousReadSchedule;
 Cloth::originalScheduleWrite=previousWriteSchedule;
 Cloth::complete=previousComplete;
 Cloth::api=previousClothApi;
 Cloth::projectionReady=previousProjection;
 il2cpp_field_get_value=previousField;
 il2cpp_field_set_value=previousSetField;
 il2cpp_field_static_get_value=previousStaticField;
 rig.cloth.clear();
 DisplayPose::enabled=previousDisplayEnabled;
 useDisplayPlayback=previousDisplayMode;
 fixture.position[0]=0;
 RestoreBone(rig.bones.at(companionKey));
 rig.bones.erase(companionKey);
 RestoreShapes(storyShapes);
 rig.shapes.clear();
 shapeOwners.erase(Test::newRenderer);
 RuntimeShapes::api.getWeight=previousGetWeight;
 RuntimeShapes::api.setWeight=previousSetWeight;
 fixture.ikCalls=1;
 RuntimeControls::animations.at(package.id).Play(clip);
 ++fixture.frame;
 DispatchAnimation(group,Stage::Tail);
 RuntimeControls::animations.at(package.id).Stop(clip);
 ++fixture.frame;
 DispatchAnimation(group,Stage::Tail);
 Require(fixture.animatorEnabled&&!fixture.keepAnimatorState&&
         fixture.position[0]==0&&fixture.dynamic.at(Test::oldRenderer)==0&&fixture.dynamic.at(Test::newRenderer)==0&&
         fixture.dynamic.at(Test::auxiliaryRenderer)==1&&skinPlans==0&&skinOwners.empty(),
         "stop did not restore pose and bounds while preserving the game's original flag");
 SolveIk(solver,nullptr);
 Require(fixture.ikCalls==2,"native IK did not resume after stopping playback");
 fixture.position[0]=0;
 RuntimeControls::animations.at(package.id).Play(clip);
 ++fixture.frame;
 DispatchAnimation(group,Stage::Tail);
 Require(fixture.dynamic.at(Test::newRenderer)==1,"restart did not reacquire animated skin bounds");
 ++fixture.frame;
 fixture.failPose=true;
 DispatchAnimation(group,Stage::Tail);
 Require(rig.failed&&fixture.animatorEnabled&&!fixture.keepAnimatorState&&
         fixture.position[0]==0&&fixture.dynamic.at(Test::newRenderer)==0&&skinPlans==0&&skinOwners.empty(),
         "failed pose left dynamic skin bounds active");
 SolveIk(solver,nullptr);
 Require(fixture.ikCalls==3,"native IK did not resume after a pose failure");
 fixture.position[0]=0;
 RuntimeControls::animations.at(package.id).Stop(clip);
 DispatchAnimation(group,Stage::Tail);
 RuntimeControls::animations.at(package.id).Play(clip);
 ++fixture.frame;
 DispatchAnimation(group,Stage::Tail);
 Require(fixture.dynamic.at(Test::newRenderer)==1,"replaying after a failure did not restore bounds tracking");
 RuntimeControls::animations.at(package.id).Play(synchronized);
 ++fixture.frame;
 DispatchAnimation(group,Stage::Tail);
 Require(fixture.animatorEnabled&&!fixture.keepAnimatorState,"game-clock clip did not release the Animator");
 RuntimeControls::animations.at(package.id).Pause(synchronized);
 rig.phase=Phase{0,0,0};
 SolveIk(solver,nullptr);
 Require(fixture.ikCalls==3&&fixture.position[0]==1,"game-clock authored pose was changed by native IK");
 RuntimeControls::animations.at(package.id).Play(unmatched);
 ++fixture.frame;
 SolveIk(solver,nullptr);
 Require(fixture.ikCalls==4,"native IK did not run for an unmatched animation");
 fixture.position[0]=0;
 fixture.animatorEnabled=0;fixture.keepAnimatorState=1;
 RuntimeControls::animations.at(package.id).Play(clip);
 ++fixture.frame;
 DispatchAnimation(group,Stage::Tail);
 RuntimeControls::animations.at(package.id).Stop(clip);
 DispatchAnimation(group,Stage::Tail);
 Require(!fixture.animatorEnabled&&fixture.keepAnimatorState,"stopping a clip changed game-owned Animator flags");
 fixture.animatorEnabled=1;
 RuntimeControls::animations.at(package.id).Play(clip);
 ++fixture.frame;
 DispatchAnimation(group,Stage::Tail);
 auto animationPart=reinterpret_cast<void*>(0x9211);
 renderers.emplace(animationPart,Renderer{Test::animator,&rig,{key},{},{}});
 Forget(animationPart);
 Require(fixture.animatorEnabled&&fixture.keepAnimatorState&&
         fixture.dynamic.at(Test::newRenderer)==0&&skinPlans==0&&skinOwners.empty()&&rigs.empty(),
         "retiring the last animation binding left the other Mod's skin flag active");
 originalIk=previousIk;
 using PoseRule=EiemControlProgram::BonePoseRule;
 RuntimeBones::methods.getPosition=api.position;
 RuntimeBones::methods.getScale=api.scale;
 const auto priorPoseFrame=RuntimeBones::lastPoseFrame;
 const auto hidden=RuntimeControls::panel.modsHidden.load();
 RuntimeControls::panel.modsHidden=false;
 const std::string poseSource=R"ini([Mod]
controls=ini
script_version=2
[SkeletonFixture]
type=skeleton
[BoneSource]
skeleton=SkeletonFixture
path=Root/Source
[BoneTarget]
skeleton=SkeletonFixture
path=Root/Guide
[RulePose]
source=BoneSource
target=BoneTarget
limits.position=-1,1
limits.scale=0.5,2
do=
    target.position_offset.x = source.position.x
    target.scale_multiplier.z = source.scale.y
)ini";
 const auto sections=ParseIni(Bytes(poseSource.begin(),poseSource.end()));
 EiemVariables defaults;
 std::set<std::string> saved;
 auto program=EiemControlProgram::Declare(sections,defaults,saved);
 EiemControlProgram::Compile(*program,sections,defaults,{});
 RuntimeBones::Bone guide;
 guide.transform=Ref::Make(companionBone,false);
 guide.rest={0,0,0,0,0,0,1,1,1,1};
 guide.live.emplace();
 guide.live->source=Ref::Make(Test::leftBone,false);
 guide.live->sample=std::make_shared<RuntimeBones::PoseSample>();
 guide.live->pose=program->bonePoses.front();
 guide.live->inputs.resize(guide.live->pose->InputCount());
 RuntimeBones::poseBones.emplace(companionBone,&guide);
 fixture.physicsLocal={3,0,0};
 fixture.companionPosition={};
 fixture.scale={1,1.25f,1};
 originalCloth=[](void*,void*){
  Require(fixture.companionPosition[0]==1&&fixture.scale[2]==1.25f,
          "cloth did not see the limited auxiliary Transform");
 };
 ++fixture.frame;
 UpdateCloth(nullptr,nullptr);
 originalCloth=previousCloth;
 fixture.physicsLocal[0]=-2;
 RuntimeBones::ApplyBonePoses(fixture.frame);
 Require(fixture.companionPosition[0]==1,"a second callback evaluated the rule in the same frame");
 RuntimeControls::panel.modsHidden=true;
 RuntimeBones::ApplyBonePoses(++fixture.frame);
 Require(fixture.companionPosition[0]==0&&fixture.scale[2]==1&&!guide.live->poseApplied,
         "disabling Mods did not restore the auxiliary Transform");
 RuntimeControls::panel.modsHidden=hidden;
 RuntimeBones::poseBones.erase(companionBone);
 RuntimeBones::lastPoseFrame=priorPoseFrame;
 RuntimeShapes::enabled=previousShapeEnabled;
 RuntimeShapes::visibilityThread=previousVisibilityThread;
 solverOwners.erase(solver);
 RuntimeControls::Swap(controls);
 il2cpp_runtime_invoke=previousInvoke;
 RuntimeBones::methods=previousMethods;
 RuntimeShapes::api.frame=previousFrame;
 RuntimeShapes::api.rootBone=previousRoot;
 RuntimeShapes::api.bones=previousBones;
 FullResourceReload::api.components=previousComponents;
 api=previousApi;
 std::cout<<"PASS Animator suspension, IK suppression and skin bounds across Mods, pause, clip changes, retirement, F10, story handoff, stop and failed pose\n";
 std::cout<<"PASS display cloth samples the animation and delivers synchronous and cross-frame output with scoped native pose restoration\n";
}
void GameRigAnimationRegression(){
 Require(RuntimeGameBones::PreviewFace::CharacterName(
     "Assets/Beyond/DynamicAssets/Gameplay/Prefabs/UIModels/chr_0040_sweetpie_uimodel.prefab")=="sweetpie"&&
     RuntimeGameBones::PreviewFace::CharacterName(
     "assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/chr_0040_sweetpie_postmodel.prefab").empty(),
     "preview facial Avatar lookup did not use a known UI model path");
 using namespace RuntimeGameBones;
 PrimaryRendererPartRegression();GameRigDisplayPaletteRegression();
 GameRigSkinBoundsRegression();
 {
  const auto previousGetter=RuntimeShapes::api.getEnabled;
  const auto previousSetter=RuntimeShapes::originalEnabledSetter;
  RuntimeShapes::api.getEnabled=(void*)110;
  RuntimeShapes::originalEnabledSetter=[](void*,bool value){Test::staticEnabled=value;};
  RuntimeShapes::enabled=true;
  Test::staticEnabled=1;
  auto& spec=RuntimeShapes::specs.at("marker");
  spec.additive=true;spec.gameSkeleton="Native";
  auto renderer=Test::oldRenderer;
  auto mesh=Test::oldMesh;
  RuntimeShapes::RegisterRenderer(renderer,mesh,false);
  auto& bound=RuntimeShapes::bound.at(renderer);
  Require(!Test::staticEnabled&&bound.nativeEnabled&&!bound.modelReady,
          "companion displayed its rest pose during model initialization");
  RuntimeShapes::SetEnabled(renderer,false);
  RuntimeShapes::SetEnabled(renderer,true);
  Require(!Test::staticEnabled&&bound.nativeEnabled,
          "native enabled requests exposed a companion before its pose was ready");
  RuntimeShapes::RetireRenderer(renderer);
  RuntimeShapes::SetEnabled(renderer,true);
  Require(!Test::staticEnabled,"native enabled request exposed a pooled companion during reload");
  RuntimeShapes::RegisterRenderer(renderer,mesh,true);
  auto& ready=RuntimeShapes::bound.at(renderer);
  Require(!Test::staticEnabled&&ready.nativeEnabled&&ready.modelReady,
          "replacement binding lost native intent or exposed a companion at rest");
  Rig rig;
  rig.companions.emplace(renderer,Companion{Ref::Make(renderer,true)});
  const BoneTarget key{"Partner","Root/Hip"};
  RuntimeGameBones::renderers.emplace(renderer,Renderer{nullptr,&rig,{key},{},{}});
  rig.bones[key].transform=Ref::Make(Test::bone,true);
  UpdateCompanions(rig,true);
  Require(!Test::staticEnabled,"playback exposed a companion before writing its pose");
  rig.bones.at(key).written=true;
  UpdateCompanions(rig,true);
  Require(Test::staticEnabled,"playback did not show the posed companion");
  RuntimeShapes::SetEnabled(renderer,false);
  Require(!Test::staticEnabled,"playing companion overrode the native visibility request");
  RuntimeShapes::SetEnabled(renderer,true);
  Require(Test::staticEnabled,"native visibility request did not restore a posed companion");
  UpdateCompanions(rig,false);
  Require(!Test::staticEnabled,"stopping playback did not hide the companion");
  RuntimeGameBones::renderers.erase(renderer);
  Test::Reset();
  RuntimeShapes::enabled=false;
  RuntimeShapes::api.getEnabled=previousGetter;
  RuntimeShapes::originalEnabledSetter=previousSetter;
 }
 auto keys=GameFaceAnimation::LinearKeys({0,0,0,1,0.5f,0.5f,0.5f},6);
 Require(keys.size()==5&&keys[1].time==2&&keys[1].outTangent==1&&
         keys[2].inTangent==1&&keys[2].outTangent==-0.5f&&keys.back().time==6,
         "native facial curves did not preserve linear ramps and constant spans");
 {
  using namespace GameFaceAnimation;
  // Sweetpie Avatar's first bone affected by the left-eye closure control.
  const FaceOffset neutral{{-0.05095888f,0.07753184f,0.01827658f},{28.014284f,-70.00012f,-90.00039f},{1,1,1}};
  const FaceOffset blink{{0.014514199f,-0.0053504994f,0.0024060698f},{35.17096f,19.034014f,-38.834507f},{}};
  const auto open=ComposeFaceBone(neutral,{});
  const auto closed=ComposeFaceBone(neutral,blink);
  Require(RuntimeBones::SameRotation({open[3],open[4],open[5],open[6]},
                                    {-0.25332463f,0.53371771f,0.46383895f,0.66017079f})&&
          std::abs(closed[0]-open[0]-blink.position[0])<1e-6f&&
          !RuntimeBones::SameRotation({open[3],open[4],open[5],open[6]},{closed[3],closed[4],closed[5],closed[6]}),
          "facial bone pose did not reproduce the game Avatar neutral basis and blink offset");
 }
 {
  const auto previousInvoke=il2cpp_runtime_invoke;
  struct Fixture {
   int plays=0,stops=0;
   float time=0,weight=0;
   uint32_t mask=0;
   int maskWrites=0;
  };
  static Fixture fixture;
  fixture={};
  const auto oldFace=GameFaceAnimation::api;
  GameFaceAnimation::api.play=(void*)0x9105;GameFaceAnimation::api.stop=(void*)0x9106;
  GameFaceAnimation::api.ready=(void*)0x9107;
  GameFaceAnimation::api.getParts=(void*)0x9108;GameFaceAnimation::api.setParts=(void*)0x9109;
  il2cpp_runtime_invoke=[](void* method,void* self,void** args,void** error)->void* {
   static unsigned char yes=1;
   switch(uintptr_t(method)){
    case 0x9105:
     Require(*static_cast<float*>(args[4])==0,"native face clock was allowed to drift");
     ++fixture.plays;fixture.weight=*static_cast<float*>(args[2]);fixture.time=*static_cast<float*>(args[3]);return nullptr;
    case 0x9106:++fixture.stops;return nullptr;
    case 0x9107:return &yes;
    case 0x9108:return &fixture.mask;
    case 0x9109:fixture.mask=*static_cast<uint32_t*>(args[0]);++fixture.maskWrites;return nullptr;
    default:return Test::Invoke(method,self,args,error);
   }
  };
  auto animator=Test::prefabTransform;
  GameFaceAnimation::TrackPlayback face;
  auto& tracker=GameFaceAnimation::api.tracker;
  face.Apply(animator,animator,tracker,0.5f,1);
  face.Apply(animator,animator,tracker,0.5f,1);
  face.Apply(animator,animator,tracker,1.25f,0.75f);
  face.Stop(animator,tracker);
  face.Stop(animator,tracker);
  Require(fixture.plays==2&&fixture.time==1.25f&&fixture.weight==0.75f&&fixture.stops==1,
          "native face was not updated by the timeline or released on stop");
  {
   GameFaceAnimation::PoseParts parts(animator);
   parts.Enable(0x13);
   Require(fixture.mask==0x13,"native face update could not apply eyes and mouth with an empty game mask");
  }
  Require(fixture.mask==0&&fixture.maskWrites==2,"native face update did not restore the empty game mask");
  fixture.mask=0x100;
  {
   GameFaceAnimation::PoseParts parts(animator);
   parts.Enable(0x2);
   Require(fixture.mask==0x102,"native face update dropped existing game mask bits");
  }
  {
   GameFaceAnimation::PoseParts parts(animator);
   parts.Enable(0);
  }
  Require(fixture.mask==0x100&&fixture.maskWrites==4,"idle native face update modified the game mask");
  il2cpp_runtime_invoke=previousInvoke;
  GameFaceAnimation::api=oldFace;
 }
 Package a,b;a.id="GameRigA";b.id="GameRigB";
 ShapeAnimation clip;clip.id="Shared";clip.duration=4;clip.speedVariable="$speed";clip.clipClock=true;
 clip.boneTracks={{"Native","Root/Hip",{}},{"Partner","Root/Hip",{}}};
 clip.tracks["$matched"]={0,1};clip.tracks["$absent"]={0,1};
 for(auto package:{&a,&b}){
  package->defaults[clip.speedVariable]=1;
  package->shapeAnimations[clip.id]=clip;
 }
 auto graph=std::make_shared<const std::vector<Package>>(std::vector<Package>{a,b});
 auto controls=RuntimeControls::Prepare(graph,EiemGlobalConfig{});
 RuntimeControls::Swap(controls);
 auto& first=RuntimeControls::animations.at(a.id);
 auto& second=RuntimeControls::animations.at(b.id);
 AnimatorRigs shared,other;
 shared.packages[a.id].package=a.id;shared.packages[b.id].package=b.id;
 other.packages[a.id].package=a.id;
 first.Play(clip);first.Advance(a,a.defaults,1);
 Require(first.clips.at(clip.id).time==1&&first.boneOutput.empty()&&
         first.output.at("$matched")==0.25&&first.output.at("$absent")==0.25,
         "clip clock did not advance the game rig and scalar outputs together");
 Require(first.gameBonePaths.count("Native")&&first.gameBonePaths.count("Partner"),
         "shared clip did not index both skeletons");
 second.Play(clip);
 Require(SelectActive(shared)==&shared.packages.at(b.id)&&SelectActive(other)==&other.packages.at(a.id),
         "latest game rig activation collided across model instances");
 second.Stop(clip);
 Require(SelectActive(shared)==&shared.packages.at(a.id),"stopping newer Mod did not release game rig ownership");
 auto next=RuntimeControls::Prepare(graph,EiemGlobalConfig{});
 RuntimeControls::MergeLive(next);
 RuntimeControls::Swap(next);
 Require(SelectActive(shared)==&shared.packages.at(a.id)&&RuntimeControls::animations.at(a.id).clips.at(clip.id).time==1,
         "F10 lost compatible clip clock or selected Mod");
 ShapeTarget shapes;
 BindShapeChannels(shapes,{{"Present",2},{"Ambiguous",-1},{"Unmapped",4}},
                   {{"Present","$matched"},{"Missing","$absent"},{"Ambiguous","$matched"}},
                   {"$matched","$absent"});
 Require(shapes.channels.size()==1&&shapes.channels.at(2).variable=="$matched",
         "missing, ambiguous, or unmapped native shapes were bound");
 EiemAuthorBoneAnimation::Skeleton mixed;
 mixed.nodes={{"",-1},{"Root",0},{"Root/Bip001",1},{"Root/Bip001/Left",2},
              {"Root/Bip001/Left/Bone",3},{"Root/Bip001/Right",2},{"Root/Bip001/Right/Bone",5}};
 mixed.nodes[5].source=false;
 auto previousParent=RuntimeBones::methods.parent;
 RuntimeBones::methods.parent=FullResourceReload::api.parent;
 std::map<BoneTarget,std::pair<void*,bool>> resolved;
 ResolveGameSkeleton(Test::bip,Test::prefabTransform,mixed,
                     {"Root/Bip001/Left/Bone","Root/Bip001/Right","Root/Bip001/Right/Bone"},
                     "Native",resolved);
 RuntimeBones::methods.parent=previousParent;
 Require(resolved.size()==1&&resolved.at({"Native","Root/Bip001/Left/Bone"})==std::make_pair(Test::leftBone,true),
         "mixed Skeleton rejected native animation or resolved an authored branch as native");
 RuntimeControls::Swap(controls);
 std::cout<<"PASS game rig clip clock, independent skeleton tracks, Mod arbitration, F10 and exact shape binding\n";
}
void AudioBgmInstanceRegression(){
 namespace A=Entry::RuntimeAudio;
 static void* const manager=(void*)0xEE01;
 static void* const first=(void*)0xEE02;
 static void* const second=(void*)0xEE03;
 static void* current=first;
 static bool rejectRelease=false;
 static std::vector<std::pair<void*,bool>> calls;
 current=first;rejectRelease=false;calls.clear();
 const auto oldFrame=RuntimeShapes::lastFrame;
 RuntimeShapes::lastFrame=0;
 A::bgmApi={{(void*)0xEE01,false},(void*)0xEE02,(void*)0xEE03,(void*)0xEE04};
 auto oldField=il2cpp_field_get_value;
 auto oldInvoke=il2cpp_runtime_invoke;
 il2cpp_field_get_value=[](void* self,void* field,void* out){
  Require(self==Test::instance&&field==(void*)0xEE01,"BGM audioManager receiver/field differs");
  *static_cast<void**>(out)=manager;
 };
 il2cpp_runtime_invoke=[](void* method,void* self,void** args,void** error)->void*{
  *error=nullptr;
  if(method==(void*)0xEE02){
   Require(self==manager,"get_music receiver differs");
   return current;
  }
  if(method==(void*)0xEE03||method==(void*)0xEE04){
   const bool mute=method==(void*)0xEE03;
   Require((self==first||self==second)&&args&&Entry::String(args[0])=="EFF.Audio","mute token/receiver differs");
   calls.emplace_back(self,mute);
   if(!mute&&rejectRelease)*error=first;
   return nullptr;
  }
  return Test::Invoke(method,self,args,error);
 };
 A::SetGameBgmMuted(true);
 A::SetGameBgmMuted(true);
 Require(calls==decltype(calls){{first,true}},"BGM mute was not acquired exactly once");
 RuntimeShapes::lastFrame+=30;
 current=second;rejectRelease=true;A::SetGameBgmMuted(true);
 Require(calls==decltype(calls){{first,true},{first,false}}&&A::mutedMusic.Get()==first,
   "failed BGM handoff released the original owner or muted a second instance");
 rejectRelease=false;A::SetGameBgmMuted(true);
 Require(calls==decltype(calls){{first,true},{first,false},{first,false},{second,true}}&&A::mutedMusic.Get()==second,
   "BGM owner handoff used the wrong music instance");
 rejectRelease=true;A::YieldToGame();
 Require(A::mutedMusic.Get()==second,"failed unmute lost the owned music instance");
 rejectRelease=false;A::YieldToGame();A::SetGameBgmMuted(false);
 Require(!A::mutedMusic.Get()&&calls.size()==6&&calls.back()==std::make_pair(second,false),
   "BGM did not retry release exactly once on the original receiver");
 A::bgmApi={};il2cpp_field_get_value=oldField;il2cpp_runtime_invoke=oldInvoke;
 RuntimeShapes::lastFrame=oldFrame;
 std::cout<<"PASS author BGM mute: exact receiver, single token, music instance handoff, retryable native takeover\n";
}

void InstalledEffectUIRegression(const std::filesystem::path& root){
 namespace D=Entry::EffectDebug;namespace I=EiemNativeGenerationIdentity;
 auto catalog=std::make_shared<EiemDemandAuthorResources::Catalog>(root);
 Package package;EiemAuthorControlMetadata::Apply(catalog->Directory().runtime,package);catalog->BindEffects(package);
 size_t renderers=0;
 for(const auto& row:package.effects){
  const auto& effect=*row.second.native;
  for(size_t i=0;i<effect.bundles.size();++i){
   auto source=D::SourceInput(effect,i);
   auto bound=EiemEffectRelocation::Bind(source,i,effect.gameResources,[](const auto&){
     return EiemEffectRelocation::Reference{"CAB-11111111111111111111111111111111",11};
    },effect.authorResources,[](const auto&){
     return EiemEffectRelocation::Reference{"CAB-22222222222222222222222222222222",22};
    });
   auto inspect=[](const I::View& view){
    std::map<std::pair<size_t,int64_t>,bool> flags;
    EiemNativeRandomAccess::Reader reader(view->Size(),[view](size_t at,unsigned char* out,size_t count){
      Require(view->ReadAt(at,out,count)==count,"installed effect fixture truncated");
    });
    for(size_t m=0;m<reader.directory.members.size();++m){
     const auto& member=reader.directory.members[m];if(!(member.flags&4))continue;
     const auto layout=reader.Layout(member);
     for(const auto& object:layout.objects){
      const auto& type=layout.types.at(object.second.type);if(type.classId!=199)continue;
      auto fields=reader.Fields(member,layout,object.first,{"m_RenderInUI"});
      flags.emplace(std::make_pair(m,object.first),Integer(fields.at("m_RenderInUI"))!=0);
     }
    }
    return flags;
   };
   const auto authoredFlags=inspect(bound);
   auto names=I::Collect(1,{bound});
   auto isolated=I::Isolate(bound,names,"effect/fixture/0");
   const auto isolatedFlags=inspect(isolated);
   Require(authoredFlags==isolatedFlags,"effect isolation mutated authored m_RenderInUI");
   for(const auto& flag:isolatedFlags){
    Require(!flag.second,"installed 3D effect enabled m_RenderInUI (triggers HGUIParticleComponent culling on 3D CharUI camera)");
    ++renderers;
   }
  }
 }
 Require(renderers!=0,"installed effect fixture contained no particle renderer");
 std::cout<<"PASS installed effect 3D/UI renderer preservation: renderers="<<renderers<<" authored m_RenderInUI=0 preserved for 3D World & CharUI cameras\n";
}

int main(int argc,char** argv){
 using namespace Test;using namespace FullResourceReload;
 using FullResourceReload::Bundle;
 try{
  Setup();Reset();
  struct UIWeaponApiFixtureLifetime {~UIWeaponApiFixtureLifetime(){FullResourceReload::uiWeaponDependenciesApi={};}} uiWeaponApiLifetime;
  if(argc==2&&std::string(argv[1])=="--audio-bgm-instance"){AudioBgmInstanceRegression();return 0;}
  if(argc==3&&std::string(argv[1])=="--installed-effect-ui"){InstalledEffectUIRegression(std::filesystem::u8path(argv[2]));return 0;}
  if(argc==2&&std::string(argv[1])=="--profile-load-misses"){ProfileLoadMisses();return 0;}
  if(argc==2&&std::string(argv[1])=="--game-rig-animation"){GameRigAnimationRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--story-controls"){
   StoryCloneControlRegression(true,true);StoryCloneControlRegression(true,true,false);
   StoryCloneControlRegression(false,true,true,true);return 0;}
  if(argc==2&&std::string(argv[1])=="--global-material-owners"){GlobalMaterialCloneRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--shared-world-ui-weapon"){Entry::logFile=stdout;SharedWorldUIWeaponGenerationRegression();Entry::logFile=nullptr;return 0;}
  if(argc==2&&std::string(argv[1])=="--weapon-owner-closure"){Entry::logFile=stdout;ParentWeaponGenerationRegression(true);ParentWeaponGenerationRegression(true,false);Entry::logFile=nullptr;std::cout<<"PASS weapon-only F10 uses native owner, detached weapon, absent observation, unrelated character isolation and retry\n";return 0;}
  if(argc==2&&std::string(argv[1])=="--unloaded-prefab-proxy"){PrefabProxyAlreadyUnloadedRegression();std::cout<<"PASS historical unloaded prefab proxy retirement preserves the active-holder barrier\n";return 0;}
  if(argc==2&&std::string(argv[1])=="--retained-world-owner"){PrefabProxyRetainedWorldOwnerRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--stage-prefab-lifetime"){StagePrefabLifetimeRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--pending-face-preset"){PendingFacePresetRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--installed-controls"){StandaloneControlPublicationRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--ini-render-generation"){IniRenderGenerationRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--toggle-mods"){ToggleModsRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--character-appearance"){CharacterAppearanceRegression();return 0;}
  if(argc==3&&std::string(argv[1])=="--installed-character-appearance"){InstalledCharacterAppearanceRegression(argv[2]);return 0;}
  if(argc==2&&std::string(argv[1])=="--issue6-selection"){VanillaGenerationSelectionRegression();std::cout<<"PASS issue6 vanilla selection\n";return 0;}
  if(argc==2&&std::string(argv[1])=="--issue6-handoff"){NativeSourceHandoffRegression();std::cout<<"PASS issue6 native handoff\n";return 0;}
  if(argc==2&&std::string(argv[1])=="--cross-group-root"){CrossGroupRootDeclarationRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--synthetic-unload"){SyntheticUnloadDependencyRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--synthetic-proxy-lifecycle"){SyntheticProxySyncLifecycleRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--shared-metadata-alias"){SharedMetadataAliasRouteRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--demand-world-reload-turn"){DemandWorldReloadTurnRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--demand-ui-owner-retire"){DemandUIOwnerRetirementRegression();DemandUIPendingRequestRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--effect-resource-lifetime"){EffectSharedResourceLifetimeRegression();CachedResourceLogicalUsageRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--generation-root-lifetime"){PreparedGenerationRootLifetimeRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--lazy-animation-owners"){LazyAnimationOwnerLifetimeRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--retarget-native-routes"){NativeSourceRouteIsolationRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--retired-generation-index"){RetiredGenerationRouteIndexRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--dead-proxy-observations"){DeadProxyObservationRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--deferred-shared-retirement"){DeferredSharedRetirementRegression();return 0;}
  if(argc==2&&std::string(argv[1])=="--removed-dependency-mesh"){Entry::logFile=stdout;RemovedDependencyMeshGenerationRegression();RemovedDependencyMeshGenerationRegression(true);RemovedDependencyMeshGenerationRegression(true,true);RemovedDependencyMeshGenerationRegression(true,false,false,true);Entry::logFile=nullptr;return 0;}
  if(argc==2&&std::string(argv[1])=="--shared-carrier-isolation"){SharedCarrierIsolationAndReclaimRegression();return 0;}
  if(argc==3&&std::string(argv[1])=="--effect-shared-inputs"){RealEffectSharedInputRegression(std::filesystem::u8path(argv[2]));return 0;}
  if(argc==8&&std::string(argv[1])=="--material-vfs"){EmbeddedMaterialVfsRegression(argv[2],argv[3],argv[4],argv[5],argv[6],argv[7]);return 0;}
  if(argc==9&&std::string(argv[1])=="--material-vfs-source"){EmbeddedMaterialVfsRegression(argv[2],argv[3],argv[4],argv[5],argv[6],argv[7],argv[8]);return 0;}
  ReloadDispatchRegression();
  AssemblyAddressRegression();
  SerializedBoneAddressRegression();
  MaterialShaderRegression();
  WeaponMountBeforeReloadRegression();
  StartupDependencyRegression();
  StartupDependencyListBindingRegression();
  StartupDependencyHookRegression();
  auto check=[](const char* name,auto action){try{action();}catch(const std::exception& e){throw std::runtime_error(std::string(name)+": "+e.what());}};
  check("shared asynchronous Stage Prefab lifetime",StagePrefabLifetimeRegression);
  check("pending native face preset",PendingFacePresetRegression);
  check("negative face cache story and revision isolation",FaceNegativeCacheInvalidationRegression);
  check("Stage weak Animator and part swap visibility",StageCachedOwnershipRegression);
  check("idle stream lifetime",IdleStreamLifetimeRegression);
  check("same-CAB Bundle reload",NativeBundleIdentityReloadRegression);
  check("same-CAB native source handoff",NativeSourceHandoffRegression);
  check("game prefab proxy cache invalidation",PrefabProxyInvalidationRegression);
  check("partially unloaded prefab proxies",PrefabProxyPartialInvalidationRegression);
  check("historical unloaded prefab proxies",PrefabProxyAlreadyUnloadedRegression);
  check("demand F10 throttles and quickly defers retained prefab proxies",PrefabProxyRetainedWaitRegression);
  check("demand F10 keeps the world owner while a foreign prefab proxy is retained",PrefabProxyRetainedWorldOwnerRegression);
  check("raw asset startup binds addressless abstract interface",RawAssetApiBindingRegression);
  check("demand F10 routes retained Bundles by generation and restores deleted targets",VersionedGenerationRouteRegression);
  check("demand F10 isolates native Prefab cache lookup and retirement from retained preloads",RetainedPrefabCacheGenerationRegression);
  check("demand F10 reuses cached source views across dependency groups",PreparedRootViewCacheRegression);
  check("failed target inspection does not stall repeated character/UI roots",FailedTargetInspectionRegression);
  check("cross-scene cached root retains authored dependencies",CrossGroupRootDeclarationRegression);
  check("effect author Resource shared lifetime",EffectSharedResourceLifetimeRegression);
  check("prepared generation Prefab lifetime",PreparedGenerationRootLifetimeRegression);
  check("native source routes cannot bypass the generation graph",NativeSourceRouteIsolationRegression);
  check("retired generation reclaims native and VFS routes",RetiredGenerationRouteIndexRegression);
  check("collected native proxy observations are removed",DeadProxyObservationRegression);
  check("queued shared retirement progresses without another request",DeferredSharedRetirementRegression);
  check("removed dependency-only Mesh restores native resources",[]{RemovedDependencyMeshGenerationRegression();RemovedDependencyMeshGenerationRegression(true);RemovedDependencyMeshGenerationRegression(true,true);RemovedDependencyMeshGenerationRegression(true,false,true);});
  check("story PFB late Mesh dependency discovery",[]{RemovedDependencyMeshGenerationRegression(true,false,false,true);});
  check("shared carrier CAB isolation across postmodel/uimodel/reclaim",SharedCarrierIsolationAndReclaimRegression);
  check("cached Resource logical source lifetime",CachedResourceLogicalUsageRegression);
  check("synthetic unload releases native and authored dependencies",SyntheticUnloadDependencyRegression);
  check("generation Prefab retains native dependencies",VersionedRootNativeDependenciesRegression);
  check("synthetic resource dependency ownership",SyntheticInputDirectOwnershipRegression);
  check("synthetic dependencies remain visible during asynchronous readiness polls",SyntheticDependenciesOutsideTreeRegression);
  check("synthetic synchronous game-proxy lifecycle",SyntheticProxySyncLifecycleRegression);
  check("matched PFB queues authored dependency edges",SharedMetadataAliasRouteRegression);
  std::cout<<"PASS demand synthetic dependencies and sync game-proxy lifecycle: matched lazy view, out-of-tree dependency polls, direct fast path, existing async promotion, terminal failure/unload, no unmatched loads\n";
  check("matched Prefab routes past old proxy cache and unrelated lookup stays lazy",PrefabProxyLookupGenerationRegression);
  check("demand F10 invalidates cached prefab without active owner",OwnerlessCachedPrefabGenerationRegression);
  check("demand F10 vanilla logical owners and same-name isolation",VanillaGenerationSelectionRegression);
  check("demand F10 direct Prefab weapon without instantiate proxy",DirectPrefabGenerationRegression);
  check("demand F10 world/UI share a hidden weapon Prefab",SharedWorldUIWeaponGenerationRegression);
  check("demand F10 respects direct Prefab leases and retries unchanged bytes",DirectPrefabLeaseAndRetryRegression);
  check("demand F10 unchanged retry captures new holders",DirectPrefabNewHolderRetryRegression);
  check("demand F10 still requires pooled Prefab cache evidence",PooledPrefabEvidenceRegression);
  check("demand F10 parent lifecycle recreates its direct weapon",[]{ParentWeaponGenerationRegression();});
  check("demand F10 weapon-only native ownership closure",[]{ParentWeaponGenerationRegression(true);ParentWeaponGenerationRegression(true,false);});
  std::cout<<"PASS direct Prefab F10: no instantiate proxy, native deferred unload/shared handles, unchanged retry, parent weapon retirement and rebuild, pooled provenance guard\n";
  check("demand F10 Mod failure isolation",DemandGenerationModIsolationRegression);
  check("character appearance composition and restoration",CharacterAppearanceRegression);
  check("unified INI installed generation retention",ControlProgramGenerationRegression);
  check("native stream read views",NativeStreamViewRegression);
  check("static Renderer verification and visibility",[]{
    Reset();staticRenderers=true;staticSkinCalls=0;staticEnabled=1;
    RuntimeShapes::api.getComponent=(void*)107;RuntimeShapes::api.filterMesh=(void*)108;RuntimeShapes::api.filterType=(void*)109;RuntimeShapes::api.getEnabled=(void*)110;
    auto prepared=Test::Prepare();auto plan=*prepared->plan;plan.parts.at("marker").bones.clear();
    auto& target=plan.roots[0].assembly.sources[0].targets[0];target.bones.clear();target.root.clear();target.hasRoot=false;
    VerifyPrefab(candidate,plan,plan.roots[0]);Require(!staticSkinCalls,"static verification touched skinning APIs");
    Require(!RuntimeShapes::SourceMesh(material),"non-Mesh Renderer invoked skin getter");
    auto specs=RuntimeShapes::specs;auto variables=RuntimeShapes::variables;auto setter=RuntimeShapes::originalEnabledSetter;
    RuntimeShapes::specs["marker"]={"static","part","marker","",2,{},{},{},{}};auto& spec=RuntimeShapes::specs.at("marker");spec.visible=EiemExpression::Make();spec.visible->op=EiemExpression::Variable;spec.visible->variable="shown";RuntimeShapes::variables["static"]["shown"]=0;
    RuntimeShapes::originalEnabledSetter=[](void*,bool value){staticEnabled=value;};
    RuntimeShapes::RegisterRenderer(newRenderer,RuntimeShapes::SourceMesh(newRenderer));Require(!staticEnabled&&RuntimeShapes::bound.at(newRenderer).filter.Get()==filterObject,"static visibility/filter binding failed");
    RuntimeShapes::variables["static"]["shown"]=1;RuntimeShapes::ApplyVisibility(newRenderer,RuntimeShapes::bound.at(newRenderer),spec);Require(staticEnabled,"static visibility did not return");
    RuntimeShapes::bound.clear();RuntimeShapes::specs=std::move(specs);RuntimeShapes::variables=std::move(variables);RuntimeShapes::originalEnabledSetter=setter;staticRenderers=false;Reset();
  });
  check("UI model completion visibility",UIControlCompletionRegression);
  check("reused Renderer restores native visibility across Mesh ownership changes",[]{
    Reset();RuntimeShapes::enabled=true;
    auto setter=RuntimeShapes::originalEnabledSetter;
    auto getter=RuntimeShapes::originalEnabledGetter;
    auto name=RuntimeShapes::api.name;
    auto mainThread=RuntimeShapes::visibilityThread.exchange(GetCurrentThreadId());
    RuntimeShapes::api.name=(void*)4;
    RuntimeShapes::api.getEnabled=(void*)110;
    RuntimeShapes::originalEnabledGetter=[](void*){return staticEnabled!=0;};
    RuntimeShapes::originalEnabledSetter=[](void* renderer,bool value){
      Require(renderer==oldRenderer,"restoring visibility touched a different Renderer");
      staticEnabled=value;
    };
    auto method=il2cpp_runtime_invoke;
    static bool oldMeshReleased=false;
    il2cpp_runtime_invoke=[](void* fn,void* self,void** args,void** error)->void*{
      if(fn==(void*)4&&self==newMesh){*error=nullptr;return StringValue("VanillaMesh");}
      if(fn==(void*)2&&args[0]==oldMesh&&oldMeshReleased){*error=nullptr;return &no;}
      return Invoke(fn,self,args,error);
    };
    auto& spec=RuntimeShapes::specs.at("marker");
    spec.package="Reusable";
    RuntimeShapes::variables[spec.package]={};
    spec.visible=EiemExpression::Make();
    enum class Handoff { Frame, Registration, ReleasedMesh, RetiredRenderer };
    enum class NativeDisable { Never, BeforeSwap, AfterSwap };
    for(auto handoff:{Handoff::Frame,Handoff::Registration,Handoff::ReleasedMesh,Handoff::RetiredRenderer})
    for(auto nativeDisable:{NativeDisable::Never,NativeDisable::BeforeSwap,NativeDisable::AfterSwap}){
      identitySameMesh=false;oldMeshReleased=false;staticEnabled=1;
      RuntimeShapes::RegisterRenderer(oldRenderer,oldMesh);
      Require(!staticEnabled,"old author part was not hidden");
      if(nativeDisable==NativeDisable::BeforeSwap)RuntimeShapes::SetEnabled(oldRenderer,false);
      if(handoff==Handoff::RetiredRenderer){
        RuntimeShapes::RetireRenderer(oldRenderer);
        Require(!staticEnabled,"retirement changed an authored Mesh the game still owned");
      }
      identitySameMesh=true;
      oldMeshReleased=handoff==Handoff::ReleasedMesh;
      Require(RuntimeShapes::GetEnabled(oldRenderer)==(nativeDisable!=NativeDisable::BeforeSwap),
              "the game read author visibility while the reused Renderer switched Meshes");
      if(nativeDisable==NativeDisable::AfterSwap)RuntimeShapes::SetEnabled(oldRenderer,false);
      if(handoff==Handoff::Registration||handoff==Handoff::RetiredRenderer)
        RuntimeShapes::RegisterRenderer(oldRenderer,newMesh);
      else RuntimeShapes::ApplyOutputs(2);
      Require(bool(staticEnabled)==(nativeDisable==NativeDisable::Never)&&!RuntimeShapes::bound.count(oldRenderer)&&
              !RuntimeShapes::retiredNativeIntents.count(oldRenderer),
              "a reused native Renderer retained the previous author's visibility");
    }
    oldMeshReleased=false;
    il2cpp_runtime_invoke=method;
    RuntimeShapes::api.name=name;
    RuntimeShapes::originalEnabledSetter=setter;
    RuntimeShapes::originalEnabledGetter=getter;
    RuntimeShapes::visibilityThread=mainThread;
    RuntimeShapes::enabled=false;
    RuntimeShapes::variables.erase("Reusable");
    Reset();
    std::cout<<"PASS reused Renderer restores the game's enabled state when a Mod relinquishes its Mesh\n";
  });
  check("UI delayed completion keeps displayed model",UIDelayedCompletionRegression);
  check("UI asynchronous proxy retains candidate route",UILateProxyRoutingRegression);
  check("UI wait retains newly cached prefab aliases",UIWaitCachedAliasRegression);
  check("UI wait rejects a newly cached unprepared root",UIWaitNewCachedRootRegression);
  check("UI delayed completion through Frame",UIDelayedFrameRegression);
  check("independent world Animator handoff on its reload turn",DemandWorldReloadTurnRegression);
  check("UI page state before demand release",DemandUIPageReleaseRegression);
  check("ended UI owner reference retirement",DemandUIOwnerRetirementRegression);
  check("exact pending UI request and demand cancellation",DemandUIPendingRequestRegression);
  check("UI model lifecycle reload",UIModelReloadRegression);
  check("synchronous world owner",SynchronousOwnerRegression);
  check("unrelated prefab allocation",UnrelatedPrefabAllocationRegression);
  check("stream lifetime reentrant identity",StreamLifetimeReentryRegression);
  check("unowned Renderer rejection details",OwnershipRejectionDetailsRegression);
  check("provisional material-controller Renderer coverage",ProvisionalRendererOwnershipRegression);
  check("LoadModel release ownership",LoadReleaseOwnershipRegression);
  check("internal main-model ownership",InternalMainModelOwnershipRegression);
  check("bone verification cost",BoneVerificationCostRegression);
  check("UI page API binding",UIPageApiBindingRegression);
  check("UI Lua exception details",UILuaExceptionRegression);
  check("UI encrypted script loading",UIEncryptedLoadRegression);
  check("UI controls without page transfer API",UIControlWithoutPageApiRegression);
  check("background candidate readiness",BackgroundReadyRegression);check("compiled same-content snapshot",CompiledSnapshotRegression);
  check("enum",EnumRegression);check("bones",BonePathRegression);check("root paths",RootPathRegression);check("managers",ManagerContractRegression);
  check("production capture completion",ProductionCaptureCompletionRegression);
  check("lazy animation owners",LazyAnimationOwnerLifetimeRegression);
  check("game rig animation",GameRigAnimationRegression);
  check("audio BGM instance ownership and retry",AudioBgmInstanceRegression);
  check("Material property bindings",MaterialBindingRegression);check("standby prop lifecycle",PerformLifecycleRegression);check("native performance preloads",PerformPreloadRegression);
#if defined(EIEM_DIAGNOSTICS)
  check("animation attachment probe contract",AnimationAttachmentProbeRegression);check("unmodified skin probe contract",UnmodifiedSkinProbeRegression);check("actual performance attachment probe",PerformanceProbeRegression);check("native resource release probe",PerformanceReleaseProbeRegression);
#endif
  check("native lifecycle",NativeLifecycleRegression);check("typed character audio",[]{typedAudioOnly=true;NativeLifecycleRegression();typedAudioOnly=false;});check("texture identity",TextureIdentityRegression);check("shared material identity",SharedMaterialIdentityRegression);check("load scheduling",PrewarmScheduleRegression);check("committed retry",CommittedRetryRegression);check("released pool",ReleasedPoolRegression);check("complex released pool",ComplexReleasedPoolRegression);check("nested complex release",NestedComplexReleaseRegression);check("display virtual override",DisplayOverrideRegression);check("native byte stream ownership",NativeByteStreamRegression);
  check("selected Bundle closure",SelectedBundleClosureRegression);
  check("consecutive F10 Bundle reuse and ownership",RepeatedBundleReloadRegression);
  check("latest publication",LatestPublicationRegression);check("offline failure cancellation",OfflineRejectionRegression);check("startup",StartupNoWorldRegression);check("Mesh gate",ChangedMeshGateRegression);check("retirement",RetirementRegression);
  check("published startup Frame",StartupAlreadyPublishedRegression);
  check("world Frame",[]{FullFrameRegression(false);});check("display Frame",[]{FullFrameRegression(true);});
  check("generic world Frame",[]{FullFrameRegression(false,false,false,true);});check("generic display Frame",[]{FullFrameRegression(true,false,false,true);});
  check("consecutive world F10",SequentialWorldRegression);
  check("part callback owners",PartOwnerRegression);
  check("same entity auxiliary helpers",AuxiliaryHelperRegression);
  check("other character without previous Mod bindings",OtherCharacterOwnerRegression);
  check("model completion control registration",ModelControlRegistrationRegression);
  check("Timeline clones inherit the shared Mod controls",[]{StoryCloneControlRegression();StoryCloneControlRegression(true);StoryCloneControlRegression(true,true);StoryCloneControlRegression(true,true,false);StoryCloneControlRegression(false,true,true,true);});
  check("global material rules observe original native Prefab owners",GlobalMaterialCloneRegression);
  check("dependency-only weapon logical Bundle route",DependencyOnlyMeshRouteRegression);
  check("part callback binding",PartCallbackBindingRegression);
  check("add first/current vanilla character",[]{FullFrameRegression(false,true);});check("delete last world Mod",[]{FullFrameRegression(false,true,true);});
  check("delete last display Mod",[]{FullFrameRegression(true,true,true);});check("membership preflight",MembershipPreflightRegression);
  check("pristine identity",PristineIdentityRegression);check("Mod set native commit",ModSetCommitRegression);check("idle pools",IdlePoolRegression);
  check("cached prefab generation",CachedPrefabGenerationRegression);
  auto graph=std::make_shared<const std::vector<Package>>();std::atomic_store(&published,graph);
  // Fail AFTER a new native instance exists. Restore routes and rebuild through
  // the game lifecycle, then verify the old native Mesh identities.
  {auto a=MakeAttempt();rejectVertex=true;bool rejected=false;try{Rebuild(a);}catch(const std::exception&){rejected=true;}
   Require(rejected&&generation==2&&std::atomic_load(&published)==graph&&currentRoot==restoredRoot&&MeshProfile(currentRoot)==a.owners.front().originalMeshes,"failed resource transaction did not restore native owner/graph");
   Require(removeCalls==2&&discardCalls==2&&loadCalls==2&&std::atomic_load(&routes)->empty(),"rollback lifecycle order/routes invalid");
  }
  Reset();
  {auto a=MakeAttempt();Rebuild(a);Require(a.phase==Phase::Passed&&generation==3&&currentRoot==newRoot&&a.cloneCount==1,"valid full resource transaction did not publish migrated owner");
   Require(removeCalls==1&&discardCalls==1&&loadCalls==1&&followCalls==1,"normal game lifecycle called more than once");
   auto count=cloneCalls;sourceAlive=false;Clone(source);Require(cloneCalls==count+1,"retired-source passthrough lost original call");
  }
  Reset();
  {Attempt a;a.phase=Phase::Reject;Lease lease;lease.handle=RuntimeShapes::Ref::Make(leaseHandle,false);a.leases.push_back(lease);
   Bundle b;b.request=RuntimeShapes::Ref::Make(createRequest,false);b.object=RuntimeShapes::Ref::Make(bundle,false);b.owned=true;a.bundles.emplace(0,b);
   Drain(a);Require(!disposeCalls&&!unloadCalls&&a.phase==Phase::Reject,"inflight native work was released");done=1;Drain(a);Require(disposeCalls==1&&unloadCalls==1&&a.phase==Phase::Drained,"completed rejected generation not drained exactly once");
   Drain(a);Require(disposeCalls==1&&unloadCalls==1,"repeated cleanup double disposed/unloaded");
  }
  Reset();
  {Attempt a;a.phase=Phase::Reject;Lease l;l.handle=RuntimeShapes::Ref::Make(leaseHandle,false);l.done=true;a.leases.push_back(l);
   throwDispose=true;bool threw=false;try{Drain(a);}catch(const std::exception&){threw=true;}
   Require(threw&&a.phase==Phase::Drained&&disposeCalls==1,"throwing lease Dispose was not quarantined");Drain(a);Require(disposeCalls==1,"throwing lease Dispose repeated");
  }
  Reset();
  {Attempt a;a.phase=Phase::Reject;a.exposed=true;Lease l;l.handle=RuntimeShapes::Ref::Make(leaseHandle,false);l.done=true;a.leases.push_back(l);Drain(a);Require(!disposeCalls&&a.phase==Phase::Drained,"exposed generation lost game dependency lease");}
  {Attempt a;a.phase=Phase::Reject;a.bundles.emplace(0,Bundle{});Drain(a);Require(a.phase==Phase::Drained,"pre-native load failure polled null request or stuck");}
  uiWeaponDependenciesApi={};std::atomic_store(&routes,std::shared_ptr<const Routes>(std::make_shared<Routes>()));Require(handles.empty(),"fixture GC handles leaked");
  std::cout<<"PASS full resource transaction (mock native APIs): rule archive stream ABI and async/lazy roots; stripped stream methods via engine icalls; failed/unmatched rule preserves original load; six native prefab factories preserve arguments; native animation resume/weapons/audio lifecycle; stale animation reproduced; old Mesh/Texture identity rejection with animated rollback; exact typed static/instance manager getters; startup zero extra native requests; full Frame world/display -> commit; delayed UI completion retains displayed models; mixed UI/world frames, cancellation and supersession; eight consecutive world reloads without resetting state; asynchronous/display/retired callback owners; structural callback binding; full bone paths; enum ABI; superseded tickets; rollback; native retirement\n";
 }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}

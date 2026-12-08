#pragma once
namespace MaterialAnimationTest {
using namespace Entry;namespace M=RuntimeMaterials;
std::map<void*,std::map<int,float>> blocks,slots,globals;
std::map<void*,std::map<int,std::array<float,4>>> vectors,slotVectors;
std::map<void*,void*> assignedMaterials;std::map<void*,std::map<int,std::array<float,4>>> materialVectors;
std::map<void*,std::vector<void*>> extraMaterials;
void* nativeOverlay=reinterpret_cast<void*>(0xBD10);
MInfo getTagMethod{reinterpret_cast<void*>(1)};
std::set<void*> materialClones;unsigned nextMaterial=0;
std::map<void*,bool> rendererVisibility;
std::map<void*,std::set<std::string>> keywords;
std::map<std::string,int> dissolveProperties{{"_Progress",51},{"_OtherProgress",52},{"_Cutoff",53},{"_Direction",54}};
std::array<float,6> dissolveBounds{4,10,0,2,1,1};
std::array<float,16> dissolveTransform{2,0,0,0, 0,2,0,0, 0,0,2,0, 0,0,0,1};
unsigned char keywordEnabled=0;uint32_t keywordIndex=0,keywordCount=2;
std::map<void*,void*> dissolveMask;
std::set<void*> inactiveDissolveObjects, forcedOffDissolveRenderers;
std::set<void*> renderedObjects;
int shadowMode=1;
unsigned writes=0,materialReads=0,failMaskReads=0;int propertyId=42;unsigned char empty=0;
void* Invoke(void* method,void* self,void** args,void** error){
 if(method==&getTagMethod){
  *error=nullptr;
  Require(String(args[0])==EiemDemandMaterialAssembly::scopedMaterialTag&&!*static_cast<bool*>(args[1]),
          "material ownership tag searched shader fallbacks or used the wrong tag");
  return il2cpp_string_new(self==Test::material?"1":"");
 }
 auto m=uintptr_t(method);if(m<1000)return EffectTest::Invoke(method,self,args,error);*error=nullptr;
 Require(GetCurrentThreadId()==EffectTest::unityThread,"material worker called Unity");
 if(m==1000){
  std::vector<void*> materials{assignedMaterials.count(self)?assignedMaterials.at(self):Test::material};
  auto extra=extraMaterials.find(self);
  if(extra!=extraMaterials.end())materials.insert(materials.end(),extra->second.begin(),extra->second.end());
  return Test::Array(materials);
 }
 if(m==1001)return &Test::yes;if(m==1002){auto property=dissolveProperties.find(String(args[0]));return property==dissolveProperties.end()?&propertyId:&property->second;}if(m==1003)return nullptr;
 if(m==1004){blocks[args[0]]=slots[self];vectors[args[0]]=slotVectors[self];return nullptr;}
 if(m==1005){blocks[args[0]]=globals[self];vectors[args[0]].clear();return nullptr;}
 if(m==1006){empty=blocks[self].empty();return &empty;}
 if(m==1007){blocks[self][*(int*)args[0]]=*(float*)args[1];return nullptr;}
 if(m==1008){blocks[self]=blocks[args[0]];return nullptr;}
 if(m==1009){std::array<float,4> value;std::copy_n((float*)args[1],4,value.begin());vectors[self][*(int*)args[0]]=value;return nullptr;}
 if(m==1010){auto clone=(void*)(uintptr_t(0xBC00)+ ++nextMaterial);materialClones.insert(clone);return clone;}
 if(m==1011){++materialReads;return assignedMaterials.count(self)?assignedMaterials.at(self):Test::material;}
 if(m==1012){M::SetMaterial(self,args[0]);return nullptr;}
 if(m==1013){Require(materialClones.count(self),"animation mutated a shared source Material");std::array<float,4> value;std::copy_n((float*)args[1],4,value.begin());materialVectors[self][*(int*)args[0]]=value;return nullptr;}
 if(m==1014){Require(materialClones.count(self),"animation mutated a shared source Material");return nullptr;}
 if(m==1015){Require(materialClones.count(self),"animation reset a shared source Material");materialVectors[self]=materialVectors[args[0]];return nullptr;}
 if(m==1016){auto offset=32+sizeof(void*)*size_t(*(int*)args[1]);memcpy(static_cast<unsigned char*>(self)+offset,args,sizeof(void*));return nullptr;}
 if(m==1017)return (void*)0xBD11;
 if(m==1018)return il2cpp_string_new("Fixture/Character");
 if(m==1019||m==1020){Require(materialClones.count(self),"dissolve changed a shared Material");auto name=String(args[0]);if(m==1019)keywords[self].insert(name);else keywords[self].erase(name);return nullptr;}
 if(m==1021){keywordEnabled=keywords[self].count(String(args[0]))!=0;return &keywordEnabled;}
 if(m==1022)return &shadowMode;
 if(m==1023){const auto name=String(args[1]);keywordIndex=name=="FIRST"?0:name=="SECOND"?1:2;return &keywordIndex;}
 if(m==1024)return &keywordCount;
 if(m==1025)return dissolveBounds.data();
 if(m==1026){Require(self==Test::newRenderer,"cutoff sampled an unrelated renderer");return (void*)0xBD12;}
 if(m==1027){Require(self==(void*)0xBD12,"cutoff did not use the local renderer transform");return dissolveTransform.data();}
 if(m==1028){Require(materialClones.count(self),"dissolve mask changed a shared Material");dissolveMask[self]=args[1];return nullptr;}
 if(m==1029)return nullptr;
 if(m==1030)return self;
 if(m==1031)return inactiveDissolveObjects.count(self)?&Test::no:&Test::yes;
 if(m==1032)return forcedOffDissolveRenderers.count(self)?&Test::yes:&Test::no;
 if(m==1033){if(failMaskReads){--failMaskReads;throw std::runtime_error("mask read failed");}return Test::resourceSource;}
 if(m==1034)return renderedObjects.count(self)?&Test::yes:&Test::no;
 if(m==1035)return vectors[self][*(int*)args[0]].data();
 if(m==1036)return materialVectors[self][*(int*)args[0]].data();
 throw std::runtime_error("unexpected material fixture method");
}
void BindGameTagMethod(){
 const auto previous=std::make_tuple(il2cpp_class_get_methods,il2cpp_method_get_name,il2cpp_method_get_param_count,
   il2cpp_method_get_flags,il2cpp_method_get_return_type,il2cpp_method_get_param,il2cpp_type_get_name);
 il2cpp_class_get_methods=[](void*,void** it)->void*{
  if(*it)return nullptr;
  return *it=&getTagMethod;
 };
 il2cpp_method_get_name=[](void*){return "GetTag";};
 il2cpp_method_get_param_count=[](void*)->uint32_t{return 2;};
 il2cpp_method_get_flags=[](void*,uint32_t*)->uint32_t{return 0x86;};
 il2cpp_method_get_return_type=[](void*)->void*{return const_cast<char*>("System.String");};
 il2cpp_method_get_param=[](void*,uint32_t index)->void*{return const_cast<char*>(index?"System.Boolean":"System.String");};
 il2cpp_type_get_name=[](void* type){return static_cast<const char*>(type);};
 M::BindScopedMaterialTag((void*)0xBD21);
 std::tie(il2cpp_class_get_methods,il2cpp_method_get_name,il2cpp_method_get_param_count,
   il2cpp_method_get_flags,il2cpp_method_get_return_type,il2cpp_method_get_param,il2cpp_type_get_name)=previous;
}
void Checks(){
 il2cpp_runtime_invoke=Invoke;M::api.blockClass=(void*)0xB001;M::api.materials=(void*)1000;M::api.has=(void*)1001;M::api.propertyId=(void*)1002;M::api.ctor=(void*)1003;
 M::api.getSlot=(void*)1004;M::api.getGlobal=(void*)1005;M::api.empty=(void*)1006;M::api.setFloat=(void*)1007;M::api.copy=(void*)1008;M::enabled=true;
 M::api.clone=(void*)1010;M::api.sharedMaterial=(void*)1011;M::api.setSharedMaterial=(void*)1012;M::api.materialVector=(void*)1013;M::api.materialFloat=(void*)1014;
 M::api.copyMaterial=(void*)1015;M::api.arraySet=(void*)1016;
 M::originalSetMaterial=[](void* renderer,void* material){assignedMaterials[renderer]=material;};
 M::originalSetMaterialArray=[](void* renderer,void* array){
   auto materials=FullResourceReload::ReferenceArray(array);
   assignedMaterials[renderer]=materials.empty()?nullptr:materials.front();
   extraMaterials[renderer]=materials.empty()?materials:std::vector<void*>(materials.begin()+1,materials.end());
 };
 M::originalSlot=[](void* renderer,void* block,int slot){Require(slot==0,"material animation wrote unrelated slot");slots[renderer]=block?blocks[block]:std::map<int,float>{};slotVectors[renderer]=block?vectors[block]:std::map<int,std::array<float,4>>{};++writes;};
 M::originalGlobal=[](void* renderer,void* block){globals[renderer]=block?blocks[block]:std::map<int,float>{};};
 M::originalGetSlot=[](void* renderer,void* block,int){blocks[block]=slots[renderer];vectors[block]=slotVectors[renderer];};
 Package a,b;a.id="A";b.id="B";a.materialTracks["$a"]={"MaterialBody","_Threshold","FLOAT",0};b.materialTracks["$b"]={"MaterialBody","_Threshold","FLOAT",0};
 a.defaults["$shown"]=1;
 auto& toggle=a.bindings.emplace_back();toggle.id="ToggleBar";toggle.type="cycle";toggle.variable="$shown";toggle.key={VK_NUMPAD4,0};toggle.values={1,0};
 auto state=RuntimeControls::Prepare(std::make_shared<const std::vector<Package>>(std::vector<Package>{a,b}),EiemGlobalConfig{});RuntimeControls::Swap(state);
 RuntimeControls::animations[a.id].output["$a"]=.25;RuntimeControls::animations[b.id].output["$b"]=.75;RuntimeControls::Changed(a.id);RuntimeControls::Changed(b.id);
 globals[Test::oldRenderer]={{42,8},{99,12}};globals[Test::newRenderer]={{42,9},{99,15}};
 RuntimeControls::Spec sa;sa.package=a.id;sa.material="MaterialBody";sa.part="PartA";sa.marker="A";auto sb=sa;sb.package=b.id;sb.marker="B";
 auto scoped=sa;scoped.scopedMaterial=true;
 BindGameTagMethod();
 assignedMaterials[Test::unrelatedRenderer]=nativeOverlay;
 M::Register(Test::unrelatedRenderer,Test::oldMesh,scoped);
 Require(!M::bound.count(Test::unrelatedRenderer),"scope-mismatched renderer animated its retained game material");
 assignedMaterials.erase(Test::unrelatedRenderer);
 auto overlay=nativeOverlay;
 extraMaterials[Test::oldRenderer]={overlay};
 M::Register(Test::oldRenderer,Test::oldMesh,scoped);
 Require(M::bound.count(Test::oldRenderer),"scoped animation skipped its installed material when the game exposes GetTag with two arguments");
 M::Register(Test::newRenderer,Test::newMesh,sb);M::revision=RuntimeControls::revision;M::Frame();
 Require(M::bound.count(Test::oldRenderer)&&extraMaterials.at(Test::oldRenderer)==std::vector<void*>{overlay},
         "native extra material slot suppressed slot-zero controls or was replaced");
 Require(assignedMaterials.at(Test::oldRenderer)!=assignedMaterials.at(Test::newRenderer),"independent model/mod animations shared one mutable Material instance");
 Require(slots[Test::oldRenderer].at(42)==.25f&&slots[Test::newRenderer].at(42)==.75f&&slots[Test::oldRenderer].at(99)==12,"shared material/mod isolation or game global block preservation failed");
 auto gameBlock=(void*)0xB010;blocks[gameBlock]={{42,5},{99,22}};M::SetSlot(Test::oldRenderer,gameBlock,0);
 Require(slots[Test::oldRenderer].at(42)==.25f&&slots[Test::oldRenderer].at(99)==22,"game property block update lost animation or unrelated fields");
 auto readback=(void*)0xB011;M::GetSlot(Test::oldRenderer,readback,0);Require(blocks[readback].at(42)==5&&blocks[readback].at(99)==22,"game readback captured private animated values into its own state");
 auto cachedMaterial=assignedMaterials.at(Test::oldRenderer);
 auto skillMaterial=(void*)0xBD20;
 M::SetMaterialArray(Test::oldRenderer,Test::Array(std::vector<void*>{skillMaterial,overlay}));
 Require(assignedMaterials.at(Test::oldRenderer)==skillMaterial&&slots.at(Test::oldRenderer).at(42)==5&&
         !EffectTest::destroyed.count(cachedMaterial),"whole-slot swap kept author overrides on the skill or destroyed its possible restore value");
 blocks[gameBlock]={{42,7},{99,24}};M::SetSlot(Test::oldRenderer,gameBlock,0);
 RuntimeControls::animations[a.id].output["$a"]=.5;RuntimeControls::Changed(a.id);M::Frame();
 Require(slots.at(Test::oldRenderer)==blocks.at(gameBlock)&&assignedMaterials.at(Test::oldRenderer)==skillMaterial,
         "author update rewrote the temporary skill material or its block");
 M::SetMaterialArray(Test::oldRenderer,Test::Array(std::vector<void*>{cachedMaterial,overlay}));
 Require(assignedMaterials.at(Test::oldRenderer)==cachedMaterial&&slots.at(Test::oldRenderer).at(42)==.5f&&
         slots.at(Test::oldRenderer).at(99)==24&&extraMaterials.at(Test::oldRenderer)==std::vector<void*>{overlay},
         "restored slot lost the latest author value, native block, or overlay");
 auto clonesBefore=materialClones.size();
 for(int i=0;i<32;++i){M::SetMaterial(Test::oldRenderer,skillMaterial);M::SetMaterial(Test::oldRenderer,Test::material);}
 Require(assignedMaterials.at(Test::oldRenderer)==cachedMaterial&&materialClones.size()==clonesBefore,
         "repeated skill swaps created additional private materials");
 M::SetMaterial(Test::oldRenderer,skillMaterial);
 RuntimeControls::animations[a.id].output.clear();RuntimeControls::Changed(a.id);M::Frame();
 M::SetMaterial(Test::oldRenderer,cachedMaterial);
 Require(assignedMaterials.at(Test::oldRenderer)==Test::material&&slots.at(Test::oldRenderer).at(42)==7&&
         !EffectTest::destroyed.count(cachedMaterial),"stopping during a skill did not restore unanimated author material safely");
 auto arraySetter=M::originalSetMaterialArray;
 M::originalSetMaterialArray=nullptr;
 RuntimeControls::animations[a.id].output["$a"]=.5;RuntimeControls::Changed(a.id);M::Frame();
 assignedMaterials[Test::oldRenderer]=skillMaterial;
 M::Frame();Require(slots.at(Test::oldRenderer).at(42)==7,"missing assignment hook left an author block on a native effect");
 assignedMaterials[Test::oldRenderer]=Test::material;
 M::Frame();Require(assignedMaterials.at(Test::oldRenderer)==cachedMaterial&&slots.at(Test::oldRenderer).at(42)==.5f,
                   "missing assignment hook did not recover the author's slot on the next frame");
 M::originalSetMaterialArray=arraySetter;
 RuntimeControls::animations[a.id].output.clear();RuntimeControls::Changed(a.id);M::Frame();
 auto readsBeforeVanilla=materialReads;
 M::SetMaterial(Test::unrelatedRenderer,skillMaterial);
 Require(materialReads==readsBeforeVanilla&&assignedMaterials.at(Test::unrelatedRenderer)==skillMaterial,
         "native material setter consulted or changed an unbound Renderer");
 blocks[gameBlock]={{42,5},{99,22}};
 RuntimeControls::animations[a.id].output.clear();RuntimeControls::Changed(a.id);M::SetSlot(Test::oldRenderer,gameBlock,0);M::Frame();Require(slots[Test::oldRenderer].at(42)==5&&slots[Test::oldRenderer].at(99)==22,"stop/game slot update did not restore latest game slot block");
 Require(assignedMaterials.at(Test::oldRenderer)==Test::material,"stop retained an animated Material instead of restoring the donor");
 blocks[gameBlock]={{42,17},{99,31}};M::SetGlobal(Test::newRenderer,gameBlock);Require(slots[Test::newRenderer].at(42)==.75f&&slots[Test::newRenderer].at(99)==31,"global game updates lost while animated slot active");
 RuntimeControls::animations[b.id].output.clear();RuntimeControls::Changed(b.id);M::Frame();Require(slots[Test::newRenderer].empty()&&globals[Test::newRenderer].at(42)==17,"stop failed to remove originally absent material block");
 RuntimeControls::animations[b.id].output["$b"]=.75;RuntimeControls::Changed(b.id);M::Frame();auto frozenWrites=writes;auto frozenReads=materialReads;
 M::Frame();Require(writes==frozenWrites&&materialReads==frozenReads,"paused/constant material animation repeated native material reads or block writes");RuntimeControls::animations[b.id].output.clear();RuntimeControls::Changed(b.id);M::Frame();
 auto before=writes;M::Frame();Require(writes==before,"idle material player kept rewriting native blocks");
 M::Forget(Test::oldRenderer);M::Forget(Test::newRenderer);
 // An original renderer with no RuntimeMaterials binding can still consume a
 // global rule. A mapped renderer keeps its author block under that rule.
 namespace O=RuntimeMaterialOverrides;
 FullResourceReload::api.shader=(void*)1017;
 auto nameMethod=RuntimeShapes::api.name;RuntimeShapes::api.name=(void*)1018;
 const auto componentsMethod=FullResourceReload::api.components;
 FullResourceReload::api.components=(void*)5;
 EiemControlRenderRules::MaterialOverride globalRule;
 globalRule.shader="Fixture/Character";globalRule.property="_Threshold";globalRule.values[0]=.8f;
 globalRule.path="assets/original.prefab";
 auto originalRenderer=Test::unrelatedRenderer;
 globals[originalRenderer]={{42,3},{99,21}};
 auto& originalPart=FullResourceReload::liveParts[Test::unrelatedPart];
 originalPart.part=RuntimeShapes::Ref::Make(Test::unrelatedPart,true);
 originalPart.root=RuntimeShapes::Ref::Make(Test::unrelatedRoot,true);
 originalPart.path="Assets/Original.prefab";
 RuntimeControls::materialOverrides={globalRule};++RuntimeControls::materialOverrideRevision;
 O::Frame();
 Require(slots[originalRenderer].at(42)==.8f&&slots[originalRenderer].at(99)==21&&!M::bound.count(originalRenderer),
         "global material override depended on a character Mod or lost the native global block");
 blocks[gameBlock]={{42,5},{99,27}};
 M::SetSlot(originalRenderer,gameBlock,0);
 M::GetSlot(originalRenderer,readback,0);
 Require(slots[originalRenderer].at(42)==.8f&&slots[originalRenderer].at(99)==27&&blocks[readback].at(42)==5,
         "global overlay overwrote the game's slot baseline");
 M::SetSlot(originalRenderer,nullptr,0);
 blocks[gameBlock]={{42,6},{99,32}};
 M::SetGlobal(originalRenderer,gameBlock);
 Require(slots[originalRenderer].at(42)==.8f&&slots[originalRenderer].at(99)==32,
         "global override did not track a native clear and subsequent global update");
 auto initialWrites=writes;
 O::Frame();Require(writes==initialWrites,"unchanged global overrides rewrote slot blocks");
 RuntimeControls::materialOverrides.front().values[0]=.9f;++RuntimeControls::materialOverrideRevision;
 O::Frame();Require(slots[originalRenderer].at(42)==.9f&&writes==initialWrites+1,
                   "global slider reinstalled unrelated slot baselines");
 auto beforeOwnerChange=writes;
 auto originalBaseline=O::renderers.at(originalRenderer).slots.at(0).baseline.Get();
 FullResourceReload::liveMaterialClones[Test::restoredRoot]={
   RuntimeShapes::Ref::Make(Test::restoredRoot,true),"assets/unrelated.prefab"};
 ++FullResourceReload::materialCloneRevision;
 O::Frame();
 Require(writes==beforeOwnerChange&&O::renderers.at(originalRenderer).slots.at(0).baseline.Get()==originalBaseline,
         "an unrelated model load rebuilt a live renderer's global override");
 FullResourceReload::liveMaterialClones.erase(Test::restoredRoot);++FullResourceReload::materialCloneRevision;
 O::Frame();
 Require(writes==beforeOwnerChange,"an unrelated model release rewrote a live renderer's global override");
 FullResourceReload::liveParts.erase(Test::unrelatedPart);++FullResourceReload::ownerRevision;
 O::Frame();
 Require(slots[originalRenderer].empty()&&globals[originalRenderer].at(42)==6,
         "global material override failed to restore the native global block");
 RuntimeControls::materialOverrides.clear();++RuntimeControls::materialOverrideRevision;O::Frame();
 FullResourceReload::api.components=componentsMethod;
 RuntimeShapes::api.name=nameMethod;
 // The world pool can return all LOD children even when one material slot
 // is unavailable. The remaining children must still join the control set.
 auto savedSpecs=RuntimeShapes::specs;
 const bool shapesEnabled=RuntimeShapes::enabled.load();
 auto shapeGeneration=RuntimeShapes::packageGeneration;
 auto savedGetter=RuntimeShapes::originalEnabledGetter;
 auto savedSetter=RuntimeShapes::originalEnabledSetter;
 auto savedRoot=Test::currentRoot;
 auto savedPart=FullResourceReload::liveParts.at(Test::mainPart);
 RuntimeShapes::enabled=true;RuntimeShapes::packageGeneration=generation.load();
 RuntimeShapes::originalEnabledGetter=[](void* renderer){return rendererVisibility.at(renderer);};
 RuntimeShapes::originalEnabledSetter=[](void* renderer,bool visible){rendererVisibility[renderer]=visible;};
 rendererVisibility={{Test::oldRenderer,true},{Test::newRenderer,true}};
 auto bar=sa;bar.marker="marker";bar.visible=EiemExpression::Make();bar.visible->op=EiemExpression::Variable;bar.visible->variable="$shown";
 RuntimeShapes::specs={{bar.marker,bar}};
 Test::controlRenderers[Test::oldRoot]={Test::oldRenderer,Test::newRenderer};
 Test::currentRoot=Test::oldRoot;
 assignedMaterials[Test::oldRenderer]=nullptr;
 FullResourceReload::RecordPartFinished(Test::mainPart);
 Require(RuntimeShapes::bound.count(Test::newRenderer)&&RuntimeShapes::bound.at(Test::newRenderer).modelReady,
         "missing material aborted registration before the next LOD");
 Require(!M::bound.count(Test::oldRenderer)&&M::bound.count(Test::newRenderer),
         "missing material suppressed a valid sibling's tracks");
 auto queue=[&](EiemControlPanel::Action action,std::string name={}){
   auto view=RuntimeControls::panel.Read();
   Require(RuntimeControls::panel.Submit({view->revision,view->scope,action,a.id,std::move(name),0}),"panel command queue");
   RuntimeControls::PanelCommands(true);
 };
 auto sampleKey=[](const EiemKeyChord& chord){return chord.vk==VK_NUMPAD4;};
 auto releaseKey=[](const EiemKeyChord&){return false;};
 M::SetMaterial(Test::newRenderer,skillMaterial);
 RuntimeControls::panel.open=false;
 RuntimeControls::PollControls(true,.016,releaseKey);
 RuntimeControls::PollControls(true,.016,sampleKey);RuntimeShapes::ApplyOutputs(0);
 Require(!rendererVisibility.at(Test::oldRenderer)&&!rendererVisibility.at(Test::newRenderer)&&
         assignedMaterials.at(Test::newRenderer)==skillMaterial,"physical toggle interfered with a native skill material");
 RuntimeControls::PollControls(true,.016,releaseKey);
 RuntimeControls::PollControls(true,.016,sampleKey);RuntimeShapes::ApplyOutputs(1);
 RuntimeControls::PollControls(true,.016,releaseKey);
 Require(rendererVisibility.at(Test::oldRenderer)&&rendererVisibility.at(Test::newRenderer),"physical toggle did not restore both LODs");
 RuntimeControls::panel.open=true;
 queue(EiemControlPanel::Action::Keyboard);
 queue(EiemControlPanel::Action::Invoke,toggle.id);
 RuntimeShapes::ApplyOutputs(0);
 Require(!RuntimeControls::keySwitchEnabled.at(a.id)&&!rendererVisibility.at(Test::oldRenderer)&&!rendererVisibility.at(Test::newRenderer),
         "panel switch did not hide both LODs with physical keys disabled");
 Require(assignedMaterials.at(Test::newRenderer)==skillMaterial,"panel visibility changed the native skill material");
 queue(EiemControlPanel::Action::Invoke,toggle.id);
 RuntimeShapes::ApplyOutputs(1);
 Require(rendererVisibility.at(Test::oldRenderer)&&rendererVisibility.at(Test::newRenderer),"panel switch left a LOD hidden");
 // Transition arbitration and retirement use the real Renderer/slot adapters.
 M::SetMaterial(Test::newRenderer,Test::material);
 RuntimeControls::panel.open=false;
 const auto oldShader=FullResourceReload::api.shader;
 const auto oldName=RuntimeShapes::api.name;
 const auto oldDissolveProfiles=RuntimeControls::renderRules.activeDissolves;
 FullResourceReload::api.shader=(void*)1017;RuntimeShapes::api.name=(void*)1018;
 M::api.keywordOn=(void*)1019;M::api.keywordOff=(void*)1020;M::api.keywordEnabled=(void*)1021;
 M::api.shadowMode=(void*)1022;M::api.keywordIndex=(void*)1023;M::api.keywordCount=(void*)1024;
 auto makeProfile=[](const char* keyword,const char* property){
   auto profile=std::make_shared<EiemControlRenderRules::Dissolve>();profile->shader="Fixture/Character";
   profile->keyword=keyword;profile->progress=property;profile->seconds=.25f;return profile;
 };
 auto unsupported=makeProfile("UNDECLARED","_Progress"),firstProfile=makeProfile("FIRST","_Progress"),secondProfile=makeProfile("SECOND","_OtherProgress");
 auto change=[&](bool visible,RuntimeControls::DissolveProfiles profiles,bool nativeRefresh=false){
   RuntimeControls::variables.at(a.id).at("$shown")=visible;RuntimeControls::Changed(a.id);
   RuntimeControls::renderRules.activeDissolves=std::make_shared<const RuntimeControls::DissolveProfiles>(std::move(profiles));
   RuntimeControls::partTransitions[{a.id,bar.part}]={visible,RuntimeControls::renderRules.activeDissolves};
   if(nativeRefresh){
    RuntimeShapes::SetEnabled(Test::newRenderer,true);
    Require(rendererVisibility.at(Test::newRenderer),
            "native enable refresh hid the part before the dissolve started");
   }
   RuntimeShapes::ApplyVisibility(Test::newRenderer,RuntimeShapes::bound.at(Test::newRenderer),bar,true);
 };
 const auto renderer=Test::newRenderer;
 M::DissolveFrame(0);
 RuntimeControls::animations[a.id].output["$a"]=.25;RuntimeControls::Changed(a.id);M::Frame();
 const auto dissolveCopy=assignedMaterials.at(renderer);
 RuntimeControls::DissolveProfiles candidates;
 for(int i=0;i<9;++i){
   auto other=makeProfile("FIRST","_Progress");other->shader="Fixture/Other";
   candidates.push_back(std::move(other));
 }
 candidates.insert(candidates.end(),{unsupported,firstProfile,secondProfile});
 change(false,std::move(candidates));M::DissolveFrame(.125);
 Require(M::DissolveVisibility(renderer)==true&&rendererVisibility.at(renderer)&&slots.at(renderer).at(51)==.5f&&
         keywords.at(dissolveCopy)==std::set<std::string>{"FIRST"},"compatible primary dissolve was not selected");
 change(true,{secondProfile});
 Require(M::bound.at(renderer).dissolve->amount==.5f&&keywords.at(dissolveCopy)==std::set<std::string>{"SECOND"}&&
         !slots.at(renderer).count(51)&&assignedMaterials.at(renderer)==dissolveCopy,"reversal restarted progress or retained the previous recipe");
 M::DissolveFrame(.25);
 Require(!M::DissolveVisibility(renderer)&&keywords.at(dissolveCopy).empty()&&slots.at(renderer).at(42)==.25f&&
         assignedMaterials.at(renderer)==dissolveCopy,"dissolve completion lost the running material animation");
 M::api.rendererBounds=(void*)1025;M::api.setVector=(void*)1009;
 const auto oldTransform=RuntimeShapes::api.transform,oldLocalToWorld=RuntimeShapes::api.localToWorld;
 RuntimeShapes::api.transform=(void*)1026;RuntimeShapes::api.localToWorld=(void*)1027;
 auto sweep=makeProfile("FIRST","_Progress");
 sweep->visible=sweep->hidden=.2f;
 sweep->cutoff=EiemControlRenderRules::Dissolve::Cutoff{"_Cutoff","_Direction",{0,-1,0},.125f};
 change(false,{sweep},true);
 Require(slots.at(renderer).at(53)==-8.75f&&slots.at(renderer).at(51)==.2f&&
         slotVectors.at(renderer).at(54)==M::Components{0,-1,0,0}&&
         materialVectors.at(dissolveCopy).at(54)==M::Components{0,-1,0,0},
         "directional dissolve did not begin outside the local mesh bounds");
 M::DissolveFrame(.125);
 Require(slots.at(renderer).at(53)==-10&&slots.at(renderer).at(51)==.2f,
         "directional dissolve did not sweep the midpoint at a fixed noise threshold");
 change(true,{sweep});
 Require(slots.at(renderer).at(53)==-10,"directional dissolve jumped on reversal");
 dissolveBounds[1]=12;
 M::DissolveFrame(.0625);
 Require(slots.at(renderer).at(53)==-11.375f,"directional reversal did not track the moving renderer");
 M::DissolveFrame(.25);
 Require(!M::DissolveVisibility(renderer)&&!slots.at(renderer).count(53)&&!slotVectors.at(renderer).count(54)&&
         !materialVectors.at(dissolveCopy).count(54),"directional dissolve left overlays after completion");
 auto opposite=std::make_shared<EiemControlRenderRules::Dissolve>(*sweep);
 opposite->cutoff->reverse=true;
 dissolveTransform={0,2,0,0, -2,0,0,0, 0,0,2,0, 8,9,0,1};
 change(false,{opposite});
 Require(slots.at(renderer).at(53)==1.5f&&slotVectors.at(renderer).at(54)==M::Components{1,0,0,0},
         "cutoff did not project the rotated axis or select the opposite endpoint");
 M::DissolveFrame(.25);
 change(true,{firstProfile});M::DissolveFrame(.25);
  auto worldSweep=std::make_shared<EiemControlRenderRules::Dissolve>(*sweep);
  worldSweep->cutoff->worldSpace=true;
  change(false,{worldSweep},true);
  Require(slots.at(renderer).at(53)==-10.75f&&slotVectors.at(renderer).at(54)==M::Components{0,-1,0,0},
          "world cutoff followed the rotated Renderer instead of starting below its world bounds");
  M::DissolveFrame(.125);
  Require(slots.at(renderer).at(53)==-12&&rendererVisibility.at(renderer),
          "world cutoff did not sweep the world midpoint while the Renderer was visible");
  M::DissolveFrame(.125);
  Require(!rendererVisibility.at(renderer)&&!M::DissolveVisibility(renderer),"world cutoff did not hide at completion");
  change(true,{firstProfile});M::DissolveFrame(.25);
  const bool priorLoader=FullResourceReload::enabled;
  const auto priorDone=Test::done;
  FullResourceReload::enabled=true;
  M::dissolveTextureType=RuntimeShapes::Ref::Make((void*)0xBD13,false);
  M::api.texture=(void*)1028;M::api.blockTexture=(void*)1029;
  auto masked=std::make_shared<EiemControlRenderRules::Dissolve>(*worldSweep);
  masked->texture="assets/test-dissolve.png";masked->mask="_Mask";
  Test::done=0;
  const auto requests=Test::leaseRequests;
  change(false,{masked});
  Require(rendererVisibility.at(renderer)&&keywords.at(dissolveCopy).empty()&&Test::leaseRequests==requests+1,
          "cold mask skipped the first switch's dissolve or used a material before it was ready");
  M::DissolveFrame(.125);
  Require(rendererVisibility.at(renderer)&&!slots.at(renderer).count(53),
          "waiting for the mask changed the rendered state");
  Test::done=1;
  M::DissolveFrame(.125);
  Require(rendererVisibility.at(renderer)&&slots.at(renderer).at(53)==-10.75f&&
          dissolveMask.at(dissolveCopy)==Test::resourceSource,
          "first switch did not start the dissolve from its original endpoint when the mask arrived");
  M::DissolveFrame(.125);
  Require(slots.at(renderer).at(53)==-12,"mask load time advanced the dissolve clock");
  M::DissolveFrame(.125);
  Require(!rendererVisibility.at(renderer),"first switch never applied its final visibility");
  change(true,{masked});
  Require(rendererVisibility.at(renderer)&&Test::leaseRequests==requests+1,"warm mask was not reused immediately");
  M::DissolveFrame(.25);
  change(false,{firstProfile});M::DissolveFrame(.25);
  auto slowMask=std::make_shared<EiemControlRenderRules::Dissolve>(*masked);
  slowMask->texture="assets/slow-dissolve.png";
  Test::done=0;
  change(true,{slowMask});
  Require(!rendererVisibility.at(renderer)&&M::DissolveVisibility(renderer)==false,
          "incoming part appeared unmasked while waiting");
  change(false,{slowMask});
  Require(!rendererVisibility.at(renderer)&&!M::DissolveVisibility(renderer),
          "reversing a pending transition did not preserve the original hidden state");
  change(true,{slowMask});M::DissolveFrame(.251);
  Require(rendererVisibility.at(renderer)&&!M::DissolveVisibility(renderer)&&keywords.at(dissolveCopy).empty(),
          "slow mask did not release the switch at the wait limit");
  Test::done=1;M::DissolveFrame(0);
  Require(rendererVisibility.at(renderer)&&keywords.at(dissolveCopy).empty(),
          "late completion replayed a switch that already took effect");
  ++RuntimeControls::revision;M::DissolveFrame(0);--RuntimeControls::revision;
  // A failed native mask must neither occupy a warm cache slot nor prevent
  // a different mask from completing during the same Unity frame.
  const auto savedGetMask=FullResourceReload::api.get;
  const auto disposedBefore=Test::disposeCalls;
  Require(M::RequestDissolveTexture("assets/a-failed-mask.png"),"failed mask fixture did not submit");
  Require(M::RequestDissolveTexture("assets/z-next-mask.png"),"second mask fixture did not submit");
  FullResourceReload::api.get=(void*)1033;
  failMaskReads=1;
  M::DissolveFrame(0);
  FullResourceReload::api.get=savedGetMask;
  Require(!M::dissolveTextures.count("assets/a-failed-mask.png")&&Test::disposeCalls==disposedBefore+1&&
          M::dissolveTextures.at("assets/z-next-mask.png").lease.source.Get()==Test::resourceSource,
          "failed mask retained its native lease or stalled another mask");
  ++RuntimeControls::revision;M::DissolveFrame(0);--RuntimeControls::revision;
  Require(M::dissolveTextures.empty()&&Test::disposeCalls==disposedBefore+2,"retired masks were not disposed exactly once");
  Test::done=priorDone;
  FullResourceReload::enabled=priorLoader;
  M::dissolveTextureType={};
 RuntimeShapes::api.transform=oldTransform;RuntimeShapes::api.localToWorld=oldLocalToWorld;
 change(false,{firstProfile});M::SetMaterial(renderer,skillMaterial);
 Require(!rendererVisibility.at(renderer)&&!M::DissolveVisibility(renderer)&&assignedMaterials.at(renderer)==skillMaterial,
         "native material swap kept a hidden authored part visible or overwrote the skill material");
 M::SetMaterial(renderer,dissolveCopy);change(true,{firstProfile});M::DissolveFrame(.25);
 change(false,{firstProfile});
 auto& renderBinding=RuntimeShapes::bound.at(renderer);renderBinding.nativeEnabled=false;RuntimeShapes::WriteVisibility(renderer,renderBinding);M::DissolveFrame(0);
 Require(!M::DissolveVisibility(renderer)&&!rendererVisibility.at(renderer),"native disable did not cancel dissolve");
 renderBinding.nativeEnabled=true;change(true,{firstProfile});M::DissolveFrame(.25);
 change(false,{firstProfile});RuntimeControls::panel.modsHidden=true;M::DissolveFrame(0);
 Require(!rendererVisibility.at(renderer)&&keywords.at(dissolveCopy).empty(),"F11 retained an active dissolve");
 RuntimeControls::panel.modsHidden=false;change(true,{firstProfile});
 ++RuntimeControls::revision;M::DissolveFrame(0);
 Require(!M::DissolveVisibility(renderer)&&keywords.at(dissolveCopy).empty()&&rendererVisibility.at(renderer),"F10 retained an active dissolve");
 --RuntimeControls::revision;
 // A long session switches different retail model instances while their
 // renderers are all still alive. A temporary material must not occupy a
 // slot for the entire lifetime of its renderer.
 auto savedClassGetter=il2cpp_object_get_class;
 il2cpp_object_get_class=[](void* object)->void*{
   const auto address=uintptr_t(object);
   return address>=0x20000&&address<0x21000?Test::skinClass:Test::GetClass(object);
 };
 const auto savedRendererObject=RuntimeShapes::api.rendererGameObject;
 const auto savedActiveHierarchy=RuntimeShapes::api.activeInHierarchy;
 const auto savedForceOff=RuntimeShapes::api.forceRenderingOff;
 RuntimeShapes::api.rendererGameObject=(void*)1030;
 RuntimeShapes::api.activeInHierarchy=(void*)1031;
 RuntimeShapes::api.forceRenderingOff=(void*)1032;
 RuntimeControls::partTransitions[{a.id,bar.part}]={false,std::make_shared<const RuntimeControls::DissolveProfiles>(RuntimeControls::DissolveProfiles{firstProfile})};
 for(unsigned i=0;i<129;++i){
   auto partRenderer=(void*)(uintptr_t(0x20000)+i*16);
   auto& part=RuntimeShapes::bound[partRenderer];
   part.renderer=RuntimeShapes::Ref::Make(partRenderer,true);
   part.mesh=RuntimeShapes::Ref::Make(Test::oldMesh,false);
   part.authorVisible=false;
   rendererVisibility[partRenderer]=true;
   M::BeginDissolve(partRenderer,Test::oldMesh,bar,true,false);
   Require(M::DissolveVisibility(partRenderer)==true,"old switches exhausted the slots for new renderers");
   M::DissolveFrame(.5);
   Require(!rendererVisibility.at(partRenderer)&&assignedMaterials.at(partRenderer)==Test::material,
           "completed dissolve did not restore the native material and final visibility");
 }
 auto hiddenRenderer=(void*)0x20000;
 const auto savedRendererVisible=RuntimeShapes::api.rendererVisible;
 RuntimeShapes::api.rendererVisible=(void*)1034;
 auto background=std::make_shared<RuntimeShapes::ModelVisibility>();
 background->renderers.push_back(RuntimeShapes::Ref::Make(hiddenRenderer,true));
 auto foreground=std::make_shared<RuntimeShapes::ModelVisibility>();
 auto foregroundPart=(void*)0x20800;
 auto visibleSibling=(void*)0x20810;
 foreground->renderers.push_back(RuntimeShapes::Ref::Make(visibleSibling,true));
 renderedObjects.insert(visibleSibling);
 for(unsigned i=0;i<129;++i){
   auto partRenderer=(void*)(uintptr_t(0x20000)+i*16);
   auto& part=RuntimeShapes::bound.at(partRenderer);
   part.modelVisibility=partRenderer==foregroundPart?foreground:background;
   rendererVisibility[partRenderer]=true;
   M::BeginDissolve(partRenderer,Test::oldMesh,bar,true,false);
 }
 Require(M::DissolveVisibility(foregroundPart)==true&&M::dissolving.size()==1,
         "offscreen instances exhausted the shared shortcut budget before the visible model");
 M::DissolveFrame(.5);
 RuntimeControls::partTransitions.at({a.id,bar.part}).visible=true;
 RuntimeShapes::bound.at(foregroundPart).authorVisible=true;
 M::BeginDissolve(foregroundPart,Test::oldMesh,bar,false,true);
 Require(M::DissolveVisibility(foregroundPart)==true,
         "an author-hidden part could not dissolve in on a rendered model");
 M::DissolveFrame(.5);
 RuntimeShapes::api.rendererVisible=savedRendererVisible;
 renderedObjects.clear();
 RuntimeControls::partTransitions.at({a.id,bar.part}).visible=true;
 RuntimeShapes::bound.at(hiddenRenderer).authorVisible=true;
 inactiveDissolveObjects.insert(hiddenRenderer);
 M::BeginDissolve(hiddenRenderer,Test::oldMesh,bar,false,true);
 Require(!M::DissolveVisibility(hiddenRenderer),"an inactive model reserved a dissolve slot");
 inactiveDissolveObjects.clear();
 forcedOffDissolveRenderers.insert(hiddenRenderer);
 M::BeginDissolve(hiddenRenderer,Test::oldMesh,bar,false,true);
 Require(!M::DissolveVisibility(hiddenRenderer),"a native force-off renderer reserved a dissolve slot");
 forcedOffDissolveRenderers.clear();
 M::BeginDissolve(hiddenRenderer,Test::oldMesh,bar,false,true);
 Require(M::DissolveVisibility(hiddenRenderer)==true,"the reactivated model could not dissolve");
 M::SetMaterial(hiddenRenderer,skillMaterial);
 Require(!M::bound.count(hiddenRenderer)&&assignedMaterials.at(hiddenRenderer)==skillMaterial,
         "a native material swap kept a temporary dissolve binding");
 for(unsigned i=0;i<129;++i){
   auto partRenderer=(void*)(uintptr_t(0x20000)+i*16);
   Require(!M::bound.count(partRenderer),"completed dissolves kept temporary materials on living renderers");
   RuntimeShapes::bound.erase(partRenderer);
 }
 il2cpp_object_get_class=savedClassGetter;
 RuntimeShapes::api.rendererGameObject=savedRendererObject;
 RuntimeShapes::api.activeInHierarchy=savedActiveHierarchy;
 RuntimeShapes::api.forceRenderingOff=savedForceOff;
 RuntimeControls::partTransitions.clear();
 RuntimeControls::renderRules.activeDissolves=oldDissolveProfiles;
 FullResourceReload::api.shader=oldShader;RuntimeShapes::api.name=oldName;
 std::cout<<"PASS dissolve: shader compatibility, cold and warm masks, directional sweep and reversal, animation restoration, native material changes, F10 and F11\n";
 RuntimeControls::animations[a.id].output["$a"]=.25;RuntimeControls::Changed(a.id);M::Frame();
 auto pooledMaterial=assignedMaterials.at(Test::newRenderer);
 Require(materialClones.count(pooledMaterial),"pool fixture did not install a private material");
 auto savedComponents=FullResourceReload::api.components;
 auto savedRelease=FullResourceReload::originalPartReleased;
 FullResourceReload::api.components=(void*)5;Test::currentRoot=Test::oldRoot;
 FullResourceReload::originalPartReleased=[](void*,void*){
   auto pooledMaterial=M::bound.at(Test::newRenderer).animatedMaterial.Get();
   Require(assignedMaterials.at(Test::newRenderer)==Test::material,
           "native model pool received an active animated material");
   Require(!EffectTest::destroyed.count(pooledMaterial),"copy died before the native release callback finished");
   M::SetMaterial(Test::newRenderer,pooledMaterial);
   Require(assignedMaterials.at(Test::newRenderer)==Test::material,"pool callback restored a retiring animated material");
   M::SetMaterialArray(Test::newRenderer,Test::Array(std::vector<void*>{Test::material,nativeOverlay,pooledMaterial}));
 };
 FullResourceReload::PartReleased(Test::mainPart,nullptr);
 Require(!M::bound.count(Test::newRenderer)&&EffectTest::destroyed.count(pooledMaterial)&&
         extraMaterials.at(Test::newRenderer)==std::vector<void*>({overlay,Test::material}),
         "releasing a pooled model retained its animated material");
 FullResourceReload::originalPartReleased=savedRelease;
 FullResourceReload::api.components=savedComponents;Test::currentRoot=savedRoot;
 FullResourceReload::liveParts.emplace(Test::mainPart,std::move(savedPart));
 Test::controlRenderers.erase(Test::oldRoot);
 RuntimeShapes::retiredNativeIntents.clear();
 RuntimeShapes::specs=std::move(savedSpecs);RuntimeShapes::enabled=shapesEnabled;
 RuntimeShapes::packageGeneration=shapeGeneration;
 RuntimeShapes::originalEnabledGetter=savedGetter;
 RuntimeShapes::originalEnabledSetter=savedSetter;
 assignedMaterials[Test::oldRenderer]=Test::material;
 // A live renderer is itself a sample consumer, including after its loader's
 // temporary native Bundle proxy has retired. Exercise the real lazy player,
 // vector setter and per-slot write together instead of injecting output.
 Package uv;uv.id="UV";auto activity=std::make_shared<EiemAnimationSamples::Activity>();
 auto samples=std::make_shared<EiemAnimationSamples::Source>();samples->activity=activity;
 unsigned reads=0;samples->read=[&](){++reads;EiemAnimationSamples::Data data;data.scalar={{1,-1,1},{0,0,0},{0,0,0},{1,-1,1}};return data;};
 ShapeAnimation clip;clip.id="Rotate";clip.duration=2;clip.speedVariable="$speed";clip.loop=clip.autoplay=true;clip.sampleSource=samples;uv.defaults["$speed"]=1;
 for(unsigned i=0;i<4;++i){auto variable="$uv"+std::to_string(i);uv.defaults[variable]=i==0||i==3?1:0;uv.materialTracks[variable]={"MaterialBody","_MainTexUVRotateMat","VECTOR",i};clip.tracks[variable]={};clip.scalarChannels[variable]=i;}
 uv.materialTracks["$binding_RuleTrim"]={"MaterialTrim","_MainTexUVRotateMat","VECTOR",0,{},"$uv0"};
 uv.shapeAnimations.emplace(clip.id,clip);
 auto uvState=RuntimeControls::Prepare(std::make_shared<const std::vector<Package>>(std::vector<Package>{uv}),EiemGlobalConfig{});RuntimeControls::Swap(uvState);
 Require(reads==0,"unmatched material autoplay eagerly read samples");
 M::api.setVector=(void*)1009;M::api.getVector=(void*)1035;M::api.getMaterialVector=(void*)1036;
 materialVectors[Test::material][42]={1,2,3,4};
 auto uvSpec=sa;uvSpec.package=uv.id;
 M::Register(Test::oldRenderer,Test::oldMesh,uvSpec);M::revision=RuntimeControls::revision;
 RuntimeControls::AdvanceAnimations(1);M::Frame();
 Require(reads==1&&slotVectors[Test::oldRenderer].count(42)&&slotVectors[Test::oldRenderer].at(42)[0]==-1,"live material renderer did not activate and apply sampled UV matrix");
 Require(assignedMaterials.count(Test::oldRenderer)&&materialClones.count(assignedMaterials.at(Test::oldRenderer))&&materialVectors[assignedMaterials.at(Test::oldRenderer)].at(42)[0]==-1,"material-buffer rendering still saw a static shared Material while the property block advanced");
 auto trimSpec=uvSpec;trimSpec.material="MaterialTrim";
 M::Register(Test::newRenderer,Test::newMesh,trimSpec);M::Frame();
 Require(slotVectors[Test::newRenderer].at(42)==std::array<float,4>{-1,2,3,4}&&reads==1,
         "an additional Material Rule did not reuse the running sample or preserve the other vector components");
 auto& uvPlayer=RuntimeControls::animations.at(uv.id);
 uvPlayer.Stop(clip);M::Frame();
 Require(!M::bound.at(Test::oldRenderer).installed&&!M::bound.at(Test::newRenderer).installed,
         "stopping a clip left an override active on a material or inherited its default");
 uvPlayer.Play(clip);RuntimeControls::Changed(uv.id);
 RuntimeControls::AdvanceAnimations(1);M::Frame();
 M::Forget(Test::newRenderer);
 // A control-only publication can happen while the game has borrowed the
 // slot. It must keep the established material and its owner alive.
 struct ShapeBindings {decltype(RuntimeShapes::bound) saved;ShapeBindings(){saved.swap(RuntimeShapes::bound);}~ShapeBindings(){RuntimeShapes::bound.clear();saved.swap(RuntimeShapes::bound);}} shapeBindings;
 RuntimeShapes::Bound model;model.renderer=RuntimeShapes::Ref::Make(Test::oldRenderer,true);model.mesh=RuntimeShapes::Ref::Make(Test::oldMesh,false);model.marker=uvSpec.marker;model.modelReady=true;RuntimeShapes::bound.emplace(Test::oldRenderer,std::move(model));
 auto retiredMaterial=assignedMaterials.at(Test::oldRenderer);auto newDonor=(void*)0xBD00;
 M::SetMaterial(Test::oldRenderer,skillMaterial);
 auto reload=RuntimeControls::Prepare(std::make_shared<const std::vector<Package>>(std::vector<Package>{uv}),EiemGlobalConfig{});reload.specs.emplace(uvSpec.marker,uvSpec);RuntimeControls::MergeLive(reload);RuntimeControls::Swap(reload);M::Frame();
 Require(!EffectTest::destroyed.count(retiredMaterial)&&M::bound.at(Test::oldRenderer).sourceMaterial.Get()==Test::material&&
         assignedMaterials.at(Test::oldRenderer)==skillMaterial,"control-only F10 retired or adopted the temporary material");
 M::SetMaterial(Test::oldRenderer,retiredMaterial);
 Require(assignedMaterials.at(Test::oldRenderer)==retiredMaterial&&materialVectors.at(retiredMaterial).at(42)[0]==-1,
         "the original slot did not resume after a control-only F10 during a skill");
 M::Forget(Test::oldRenderer);
 M::SetMaterial(Test::oldRenderer,newDonor);
 M::Register(Test::oldRenderer,Test::oldMesh,uvSpec);M::Frame();
 Require(EffectTest::destroyed.count(retiredMaterial)&&M::bound.at(Test::oldRenderer).sourceMaterial.Get()==newDonor&&assignedMaterials.at(Test::oldRenderer)!=retiredMaterial,
         "new material owner reused the previous generation's base or copy");
 Require(RuntimeControls::animations.at(uv.id).clips.at(clip.id).time==1&&materialVectors.at(assignedMaterials.at(Test::oldRenderer)).at(42)[0]==-1,"F10 failed to reapply compatible animation phase to the new Material");
 M::Register(Test::newRenderer,Test::newMesh,uvSpec);M::Forget(Test::oldRenderer);
 RuntimeControls::AdvanceAnimations(.5);M::Frame();Require(activity->owners!=0&&slotVectors[Test::newRenderer].at(42)[0]==0,"one renderer retirement stopped another material instance");
 M::Forget(Test::newRenderer);RuntimeControls::AdvanceAnimations(.1);Require(activity->owners==0&&RuntimeControls::animations.at(uv.id).output.empty(),"final material renderer retirement retained sample ownership");
 for(auto clone:materialClones)Require(EffectTest::destroyed.count(clone),"stopped/released material animation leaked its native clone");
 M::api={};M::enabled=false;M::originalSetMaterial=nullptr;M::originalSetMaterialArray=nullptr;
 RuntimeControls::animations.clear();RuntimeControls::variables.clear();RuntimeControls::effectiveValues.clear();RuntimeControls::continuousChannels.clear();RuntimeControls::controlGraph.reset();il2cpp_runtime_invoke=EffectTest::Invoke;
 std::cout<<"PASS material runtime: extra slots, native swaps and restoration, control-only F10, private copy reuse and pool retirement, independent Mods/LODs and Ins controls, unchanged idle material\n";
}
}

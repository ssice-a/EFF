#pragma once
namespace MaterialAnimationTest {
using namespace Entry;namespace M=RuntimeMaterials;
std::map<void*,std::map<int,float>> blocks,slots,globals;
std::map<void*,std::map<int,std::array<float,4>>> vectors,slotVectors;
std::map<void*,void*> assignedMaterials;std::map<void*,std::map<int,std::array<float,4>>> materialVectors;
std::map<void*,std::vector<void*>> extraMaterials;
void* nativeOverlay=reinterpret_cast<void*>(0xBD10);
std::set<void*> materialClones;unsigned nextMaterial=0;
std::map<void*,bool> rendererVisibility;
unsigned writes=0,materialReads=0;int propertyId=42;unsigned char empty=0;
void* Invoke(void* method,void* self,void** args,void** error){
 auto m=uintptr_t(method);if(m<1000)return EffectTest::Invoke(method,self,args,error);*error=nullptr;
 Require(GetCurrentThreadId()==EffectTest::unityThread,"material worker called Unity");
 if(m==1000){
  std::vector<void*> materials{assignedMaterials.count(self)?assignedMaterials.at(self):Test::material};
  auto extra=extraMaterials.find(self);
  if(extra!=extraMaterials.end())materials.insert(materials.end(),extra->second.begin(),extra->second.end());
  return Test::Array(materials);
 }
 if(m==1001)return &Test::yes;if(m==1002)return &propertyId;if(m==1003)return nullptr;
 if(m==1004){blocks[args[0]]=slots[self];return nullptr;}if(m==1005){blocks[args[0]]=globals[self];return nullptr;}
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
 throw std::runtime_error("unexpected material fixture method");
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
 auto overlay=nativeOverlay;
 extraMaterials[Test::oldRenderer]={overlay};
 M::Register(Test::oldRenderer,Test::oldMesh,sa);M::Register(Test::newRenderer,Test::newMesh,sb);M::revision=RuntimeControls::revision;M::Frame();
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
 M::SetMaterial(Test::newRenderer,Test::material);
 RuntimeControls::panel.open=false;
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
 uv.shapeAnimations.emplace(clip.id,clip);
 auto uvState=RuntimeControls::Prepare(std::make_shared<const std::vector<Package>>(std::vector<Package>{uv}),EiemGlobalConfig{});RuntimeControls::Swap(uvState);
 Require(reads==0,"unmatched material autoplay eagerly read samples");
 M::api.setVector=(void*)1009;auto uvSpec=sa;uvSpec.package=uv.id;
 M::Register(Test::oldRenderer,Test::oldMesh,uvSpec);M::revision=RuntimeControls::revision;
 RuntimeControls::AdvanceAnimations(1);M::Frame();
 Require(reads==1&&slotVectors[Test::oldRenderer].count(42)&&slotVectors[Test::oldRenderer].at(42)[0]==-1,"live material renderer did not activate and apply sampled UV matrix");
 Require(assignedMaterials.count(Test::oldRenderer)&&materialClones.count(assignedMaterials.at(Test::oldRenderer))&&materialVectors[assignedMaterials.at(Test::oldRenderer)].at(42)[0]==-1,"material-buffer rendering still saw a static shared Material while the property block advanced");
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

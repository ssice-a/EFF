#pragma once
namespace Entry { namespace FullResourceReload {
// The loader callback resumes a one-shot coroutine. Bind the existing page
// item through its own API instead; do not replay that coroutine or replace
// the Lua item which the page, formation cache and tick closures reference.
inline const char* UIPageFactorySource=R"EFF_UI_PAGE(
return function(loader, oldGo)
    if not PhaseManager or not NotNull(oldGo) then return nil end
    local charItemClass = require_ex("Phase/PhaseItem/PhaseCharItem").PhaseCharItem
    local stack = PhaseManager:GetPhaseStack()
    local phase, item
    for i = stack:BottomIndex(), stack:TopIndex() do
        local current = stack:Get(i)
        if current and not current.m_destroyed and current.modelLoader == loader then
            for candidate in pairs(current.m_phaseItems) do
                if HL.Is(candidate, charItemClass) and candidate.go == oldGo and candidate.uiModelMono and candidate.animator then
                    assert(not item, "ambiguous UI page owner")
                    phase, item = current, candidate
                end
            end
        end
    end
    if not item then return nil end
    local stagedBind, pageState, detached
    local usePageController = HL.TryGet(phase, "m_charItem") == item and
        HL.TryGet(phase, "_SwitchCharacterControllerState") ~= nil
    local function detachPageModel()
        -- This is also the native PhaseCharItem destruction state. In
        -- particular, OnJumpPage can attempt to start an idle callback even
        -- while m_charItemInitComplete is false. Its model check uses go.
        item.go, item.uiModelMono, item.animator = nil, nil, nil
        detached = true
    end
    local function stopPageCallbacks()
        if phase.m_spMotionUpdateKey then phase:_ToggleChrSPMotionCor(false) end
        phase:_CleanupLookAtIK()
        phase.m_lookAtTickKey, phase.m_lookAtTween = -1, nil
        phase.m_charItemInitComplete = false
    end
    local function suspendPage(releasing)
        if HL.TryGet(phase, "m_charItem") ~= item or not HL.TryGet(phase, "_ToggleChrSPMotionCor") then return end
        local lookAt = oldGo:GetComponent("LookAtIK")
        pageState = {ready = phase.m_charItemInitComplete, lookAtPending = phase.m_lookAtTickKey > 0}
        if NotNull(lookAt) then
            pageState.lookAtTarget = lookAt.solver.target
            pageState.lookAtWeight = lookAt.solver.IKPositionWeight
        end
        stopPageCallbacks()
        if releasing then detachPageModel() end
    end
    local function resumePageActions()
        if not pageState then return end
        local actions = phase.m_actionsAfterCharItemInitCompleted
        while not phase.m_destroyed and phase.m_charItem == item and phase.m_charItemInitComplete and actions:Count() > 0 do
            local action = actions:Pop()
            if action then
                local ok, reason = pcall(action)
                if not ok then logger.error(ELogChannel.GamePlay, tostring(reason)) end
            end
        end
    end
    local function bindPage(bind, go)
        bind(go)
        if not pageState then return end
        local states = PhaseConst.EPhaseState
        local hidden = phase.state == states.TransitionBehind or phase.state == states.Deactivated
        if usePageController then
            -- Match the game's character-page setup. The native switch also
            -- drives the separate decoration animators and resets UI effects.
            local pages = UIConst.CHAR_INFO_PAGE_TYPE
            local page = phase.m_curPage
            local from, to = phase:_GetControllerStateIndex(page, page)
            local isProfileShow = page == pages.PROFILE_SHOW
            if isProfileShow then
                from = UIConst.PHASE_CHAR_ITEM_ANIMATOR_INDEX_DICT.OVERVIEW
            elseif page == pages.UPGRADE then
                from = -1
            end
            phase.m_charItemInitComplete = pageState.ready
            phase:_RefreshWeaponAnimState()
            item:SwitchWeaponState(CS.Beyond.Gameplay.View.CharUIModelMono.WeaponState.HIDE)
            if from and to then phase:_SwitchCharacterControllerState(item, from, to, not isProfileShow) end
            item.uiModelMono:ForceUpdateAnimator()
            if hidden then item.uiModelMono:PauseAnimator(true)
            elseif isProfileShow then phase:_ToggleChrSPMotionCor(true) end
            return
        end
        local lookAt = go:GetComponent("LookAtIK")
        if NotNull(lookAt) and pageState.lookAtWeight ~= nil then
            lookAt.solver.target = pageState.lookAtTarget
            lookAt.solver:SetLookAtWeight(pageState.lookAtWeight)
        end
        if not hidden then
            if NotNull(lookAt) and pageState.lookAtPending then
                local _, toIndex = phase:_GetControllerStateIndex(phase.m_curPage, phase.m_curPage)
                if toIndex then phase:_HandleLookAtIK(item, toIndex, false) end
            end
            if phase.m_curPage == UIConst.CHAR_INFO_PAGE_TYPE.PROFILE_SHOW then phase:_ToggleChrSPMotionCor(true) end
        end
        phase.m_charItemInitComplete = pageState.ready
    end
    return function(newGo, operation)
        if phase.m_destroyed or not phase.m_phaseItems[item] then return false end
        if pageState and phase.m_charItem ~= item then return false end
        if detached then
            if item.go ~= nil then return false end
        elseif item.go ~= oldGo then return false end
        if not stagedBind and not NotNull(oldGo) then return false end
        if newGo == nil and operation ~= "release" then return true end
        local bind = stagedBind
        if not bind then
            local transform = oldGo.transform
            local parent, pos, rot, scale = transform.parent, transform.localPosition, transform.localRotation, transform.localScale
            local sibling, layer, visible, name = transform:GetSiblingIndex(), oldGo.layer, oldGo.activeSelf, oldGo.name
            local animator = item.animator
            local speed, params, states
            if not usePageController then
                speed, params, states = animator.speed, {}, {}
                for i = 0, animator.parameterCount - 1 do
                    local p = animator:GetParameter(i)
                    if p.type == CS.UnityEngine.AnimatorControllerParameterType.Float then
                        params[p.nameHash] = {p.type, "SetFloat", animator:GetFloat(p.nameHash)}
                    elseif p.type == CS.UnityEngine.AnimatorControllerParameterType.Int then
                        params[p.nameHash] = {p.type, "SetInteger", animator:GetInteger(p.nameHash)}
                    elseif p.type == CS.UnityEngine.AnimatorControllerParameterType.Bool then
                        params[p.nameHash] = {p.type, "SetBool", animator:GetBool(p.nameHash)}
                    end
                end
                for i = 0, animator.layerCount - 1 do
                    local state = animator:GetCurrentAnimatorStateInfo(i)
                    states[#states + 1] = {i, state.fullPathHash, state.normalizedTime, animator:GetLayerWeight(i)}
                end
            end
            local lightGroups = HL.TryGet(phase, "m_templateId2LightGroup")
            local lightGroup = lightGroups and lightGroups[item.charId]
            bind = function(go)
                local newMono = go:GetComponent("CharUIModelMono")
                local newAnimator = go:GetComponent("Animator")
                assert(NotNull(newMono) and NotNull(newAnimator), "candidate lost UI page components")
                local view = item.m_tmpViewData
                item:BindGameObject(go)
                item.uiModelMono:ChangeLayer(layer)
                item.uiModelMono:LoadDecoItems()
                item:ReloadWeapon(true)
                if lightGroup and NotNull(lightGroup.go) then item.uiModelMono:InitLightFollower(lightGroup.go.transform) end
                if view and not usePageController then
                    if view.weaponState then item:SwitchWeaponState(view.weaponState, view.ignoreStatic) end
                    if view.integerName then item:SetInteger(view.integerName, view.integer) end
                    if view.boolName then item:SetBool(view.boolName, view.bool) end
                end
                if params then
                    local target = item.animator
                    for i = 0, target.parameterCount - 1 do
                        local p = target:GetParameter(i)
                        local saved = params[p.nameHash]
                        if saved and saved[1] == p.type then target[saved[2]](target, p.nameHash, saved[3]) end
                    end
                    for _, s in ipairs(states) do
                        if s[1] < target.layerCount then
                            target:SetLayerWeight(s[1], s[4])
                            if s[2] ~= 0 and target:HasState(s[1], s[2]) then target:Play(s[2], s[1], s[3]) end
                        end
                    end
                    target.speed = speed
                    target:Update(0)
                end
                if NotNull(parent) then go.transform:SetParent(parent, false) end
                go.transform.localPosition, go.transform.localRotation, go.transform.localScale = pos, rot, scale
                go.transform:SetSiblingIndex(sibling)
                go.name = name
                item:SetVisible(visible)
                assert(item.go == go and item.uiModelMono == go:GetComponent("CharUIModelMono") and item.animator == go:GetComponent("Animator"), "UI page binding did not transfer")
            end
        end
        -- Demand F10 releases the old native loader handle before requesting
        -- the new generation. Capture page state while that model is alive;
        -- completion must not dereference the unloaded old GameObject.
        if not stagedBind then suspendPage(operation == "release") end
        if operation == "release" then stagedBind = bind; return true end
        local ok, reason = pcall(bindPage, bind, newGo)
        if not ok then
            if not detached and NotNull(oldGo) then
                local restored, restoreReason = pcall(bindPage, bind, oldGo)
                assert(restored, "UI page rollback failed: " .. tostring(restoreReason))
                pageState = nil
            elseif detached and item.go == newGo then
                stopPageCallbacks()
                detachPageModel()
            end
            error(reason)
        end
        oldGo = newGo
        stagedBind = nil
        detached = nil
        resumePageActions()
        pageState = nil
        return true
    end
end
)EFF_UI_PAGE";
Ref uiPageFactory;
Ref uiPageFactoryManager;
void BindUIPageApi(void* managerClass,void* functionClass,void* arrayClass,void* objectClass,void* exceptionClass){
 Require(objectClass,"UI page object structure unavailable");
 auto arraySet=Method(arrayClass,"SetValue",{"System.Object","System.Int32"},"System.Void",false);
 auto luaInstance=Method(managerClass,"get_instance",{},"Beyond.Lua.LuaManager",true);
 auto luaDo=Method(managerClass,"DoString",{"System.String"},"System.Object[]",false);
 auto luaCall=Method(functionClass,"Call",{"System.Object[]"},"System.Object[]",false);
 api.uiArraySet=arraySet;api.uiLuaInstance=luaInstance;api.uiLuaDo=luaDo;api.uiLuaCall=luaCall;api.uiObjectClass=objectClass;
 api.uiLuaExceptionMessage=Exact(exceptionClass,"get_Message",{},"System.String",false);
}
void BindUIPageCodec(void* cipherClass,void* cryptoClass,void* stringClass){
 auto key=Method(cipherClass,"GetKey",{},"System.String",true);
 auto encode=Method(cryptoClass,"EncryptToBase64String",{"System.String","System.String"},"System.String",true);
 auto decode=Method(cipherClass,"DecryptLuaString",{"System.String"},"System.String",true);
 auto equals=Method(stringClass,"Equals",{"System.String","System.String"},"System.Boolean",true);
 api.uiLuaKey=key;api.uiLuaEncode=encode;api.uiLuaDecode=decode;api.uiLuaCodeEquals=equals;
}
Ref CallUILua(const Ref& function,const std::vector<void*>& values){
 auto arguments=Ref::Make(il2cpp_array_new(api.uiObjectClass,values.size()),false);Require(arguments.Get(),"UI page argument allocation failed");
 for(size_t i=0;i<values.size();++i){int index=int(i);void* args[]={values[i],&index};Call(api.uiArraySet,arguments.Get(),args);}
 void* args[]={arguments.Get()};void* exception=nullptr;
 auto result=il2cpp_runtime_invoke(api.uiLuaCall,function.Get(),args,&exception);
 if(exception){
  auto exceptionRef=Ref::Make(exception,false);std::string message="managed exception";
  if(api.uiLuaExceptionMessage){void* formattingError=nullptr;auto text=Ref::Make(il2cpp_runtime_invoke(api.uiLuaExceptionMessage,exceptionRef.Get(),nullptr,&formattingError),false);
   if(!formattingError&&text.Get())message=String(text.Get());}
  throw std::runtime_error("game UI page Lua call failed: "+message);
 }
 return Ref::Make(result,false);
}
Ref CaptureUIPage(void* loader,void* root){
 Require(api.uiLuaInstance&&api.uiLuaDo&&api.uiLuaCall&&api.uiArraySet&&api.uiObjectClass&&api.uiLuaKey&&api.uiLuaEncode&&api.uiLuaDecode&&api.uiLuaCodeEquals,"game UI page API unavailable; original model retained");
 auto manager=Ref::Make(Call(api.uiLuaInstance),false);Require(manager.Get(),"game LuaManager instance unavailable");
 if(uiPageFactory.Get()&&uiPageFactoryManager.Get()!=manager.Get()){
  uiPageFactory={};
  uiPageFactoryManager={};
 }
 if(!uiPageFactory.Get()){
  // This game's loadbuffer always passes long chunks through LuaCypher. Use
  // its current key and codec; no fixed key, decryption hook or script files.
  auto code=Ref::Make(il2cpp_string_new(UIPageFactorySource),false);
  auto key=Ref::Make(Call(api.uiLuaKey),false);Require(key.Get(),"game Lua cipher key unavailable");
  void* encodeArgs[]={code.Get(),key.Get()};auto encoded=Ref::Make(Call(api.uiLuaEncode,nullptr,encodeArgs),false);Require(encoded.Get(),"game UI page adapter encoding failed");
  void* args[]={encoded.Get()};auto decoded=Ref::Make(Call(api.uiLuaDecode,nullptr,args),false);
  void* equalArgs[]={code.Get(),decoded.Get()};Require(RuntimeShapes::Scalar<unsigned char>(api.uiLuaCodeEquals,nullptr,equalArgs)!=0,"game UI page adapter codec round trip differs");
  auto output=Ref::Make(Call(api.uiLuaDo,manager.Get(),args),false);Require(output.Get(),"game Lua loader returned no page adapter values");
  auto result=ReferenceArray(output.Get());Require(result.size()==1&&result.front(),"game UI page adapter unavailable");uiPageFactory=Ref::Make(result.front(),false);uiPageFactoryManager=Ref::Make(manager.Get(),true);
  Log("[FULL-RELOAD-UI-PAGE-LOAD] gameCodec=1 roundTripVerified=1 factoryReturned=1");
 }
 auto output=CallUILua(uiPageFactory,{loader,root});Require(output.Get(),"UI page lookup returned no values");auto result=ReferenceArray(output.Get());Require(result.size()==1&&result.front(),"UI loader instance has no game page item binding");
 return Ref::Make(result.front(),false);
}
bool BindUIPage(const Ref& binding,void* root=nullptr,bool releasing=false){
 std::vector<void*> arguments{root};Ref operation;
 if(releasing){operation=Ref::Make(il2cpp_string_new("release"),false);arguments.push_back(operation.Get());}
 auto output=CallUILua(binding,arguments);Require(output.Get(),"UI page binding returned no values");auto result=ReferenceArray(output.Get());Require(result.size()==1&&result.front(),"UI page binding returned no result");
 auto klass=il2cpp_object_get_class(result.front());Require(klass&&strcmp(il2cpp_class_get_name(klass),"Boolean")==0&&strcmp(il2cpp_class_get_namespace(klass),"System")==0,"UI page binding returned a different type");
 unsigned char accepted=0;Require(CopyRaw(il2cpp_object_unbox(result.front()),&accepted,sizeof(accepted)),"UI page binding result unavailable");return accepted!=0;
}
} } // namespace Entry::FullResourceReload

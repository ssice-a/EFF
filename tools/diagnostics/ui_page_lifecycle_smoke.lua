-- Execute the production Lua adapter, including destruction between release
-- and asynchronous completion. The C++ API fixture cannot model Unity nulls.
local header = assert(io.open(arg[1] or "src/eiem_entry_ui_page.h", "rb"))
local text = header:read("*a")
header:close()
local source = assert(text:match('R"EFF_UI_PAGE%((.-)%)EFF_UI_PAGE"'), "adapter source missing")
local charClass, loader = {}, {}
local phase, item
PhaseCharInfo = {}
PhaseConst = {EPhaseState = {TransitionBehind = 1, Deactivated = 2}}
UIConst = {CHAR_INFO_PAGE_TYPE = {PROFILE_SHOW = 1}}
function NotNull(value) return value ~= nil and value.alive ~= false end
HL = {
    Is = function(value, class) return value == item and class == charClass or value == phase and class == PhaseCharInfo end,
    TryGet = function(value, name) return value[name] end
}
function require_ex() return {PhaseCharItem = charClass} end
CS = {UnityEngine = {AnimatorControllerParameterType = {Float = 1, Int = 2, Bool = 3}},
    Beyond = {Gameplay = {View = {CharUIModelMono = {WeaponState = {HIDE = 0}}}}}}
local stack = {}
function stack:BottomIndex() return 1 end
function stack:TopIndex() return 1 end
function stack:Get() return phase end
PhaseManager = {GetPhaseStack = function() return stack end}

local function model(name)
    local go = {alive = true, name = name, layer = 13, activeSelf = true}
    local transform = {parent = {}, localPosition = {1, 2, 3}, localRotation = {0, 0, 0, 1}, localScale = {2, 2, 2}, sibling = 4}
    function transform:GetSiblingIndex() return self.sibling end
    function transform:SetSiblingIndex(value) self.sibling = value end
    function transform:SetParent(value) self.parent = value end
    local animator = {speed = 1.5, runtimeAnimatorController = {}, parameterCount = 1, layerCount = 1}
    function animator:GetParameter() return {type = 1, nameHash = 77} end
    function animator:GetFloat() return .75 end
    function animator:GetCurrentAnimatorStateInfo() return {fullPathHash = 99, normalizedTime = .25} end
    function animator:GetLayerWeight() return .8 end
    function animator:SetFloat(hash, value) self.float = value end
    function animator:SetLayerWeight(layer, value) self.weight = value end
    function animator:HasState() return true end
    function animator:Play(hash, layer, time) self.time = time end
    function animator:Update() end
    local mono = {}
    local lookAt = {solver = {target = {}, IKPositionWeight = .42}}
    function lookAt.solver:SetLookAtWeight(weight) self.IKPositionWeight = weight end
    function mono:ChangeLayer(value) go.layer = value end
    function mono:LoadDecoItems() end
    function go:GetComponent(kind)
        if kind == "Animator" then return animator end
        if kind == "CharUIModelMono" then return mono end
        if kind == "LookAtIK" then return lookAt end
    end
    go.transform = transform
    return go
end
local function setup()
    local old = model("old")
    item = {go = old, uiModelMono = old:GetComponent("CharUIModelMono"), animator = old:GetComponent("Animator"), charId = "test"}
    function item:BindGameObject(go)
        assert(NotNull(go), "attempted to bind a destroyed model")
        self.go, self.uiModelMono, self.animator = go, go:GetComponent("CharUIModelMono"), go:GetComponent("Animator")
    end
    function item:ReloadWeapon() end
    function item:SwitchWeaponState(value) self.weaponState = value end
    function item:SetVisible(value) self.go.activeSelf = value end
    phase = {modelLoader = loader, m_phaseItems = {[item] = true}}
    local factory = assert((loadstring or load)(source))()
    return old, assert(factory(loader, old))
end
local old, bind = setup()
local pos = old.transform.localPosition
assert(bind(nil), "live validation failed")
assert(bind(nil, "release"), "release preparation failed")
old.alive = false -- UIModelLoader.UnloadGameObject before async completion.
local candidate = model("candidate")
local controller = candidate:GetComponent("Animator").runtimeAnimatorController
assert(bind(candidate), "completed F10 rejected its page after unloading the old model")
assert(item.go == candidate and candidate.transform.localPosition == pos, "page transform was not handed off")
assert(item.animator.runtimeAnimatorController == controller and item.animator.time == .25 and item.animator.speed == 1.5, "animation state was not handed off")
assert(item.animator.float == .75 and item.animator.weight == .8, "animator parameters or layer state lost")
assert(bind(nil, "release"));candidate.alive = false
local second = model("second")
assert(bind(second) and item.go == second, "consecutive UI reload failed")
old, bind = setup();assert(bind(model("legacy")), "live transactional binding regressed")
old, bind = setup();assert(bind(nil, "release"));old.alive = false;phase.m_destroyed = true
assert(not bind(model("closed")), "closed page was resurrected")
old, bind = setup();assert(bind(nil, "release"));old.alive = false;item.go = model("external")
assert(not bind(model("stale")), "stale completion overwrote the game's new page owner")
for _, releasesBeforeCompletion in ipairs({true, false}) do
    old, bind = setup()
    phase.m_charItem = item
    phase.m_charItemInitComplete = true
    phase.m_curPage = UIConst.CHAR_INFO_PAGE_TYPE.PROFILE_SHOW
    phase.m_lookAtTickKey = 2
    local gazeWasStopped = false
    function phase:_CleanupLookAtIK() gazeWasStopped = true end
    function phase:_GetControllerStateIndex() return 2, 2 end
    function phase:_HandleLookAtIK(newItem)
        assert(newItem.go ~= old and NotNull(newItem.go), "gaze stayed bound to the outgoing model")
        self.m_lookAtTickKey = 3
    end
    local actions = {}
    phase.m_actionsAfterCharItemInitCompleted = {
        Count = function() return #actions end,
        Pop = function() return table.remove(actions, 1) end,
    }
    local lateTick
    function phase:_ToggleChrSPMotionCor(enabled)
        local captured = self.m_charItem.go
        if not captured then return end -- native page can call this during OnJumpPage
        assert(NotNull(captured), "native idle lifecycle used an unloaded model")
        self.m_spMotionUpdateKey = enabled and 1 or nil
        lateTick = enabled and function()
            assert(NotNull(captured), "native idle tick retained the outgoing Animator")
            return captured:GetComponent("Animator")
        end or nil
    end
    phase:_ToggleChrSPMotionCor(true)
    assert(lateTick() == item.animator)
    if releasesBeforeCompletion then
        assert(bind(nil, "release"))
        -- Unity can destroy the old model at the end of the frame. A native
        -- page transition in between must not capture its Animator again.
        phase:_ToggleChrSPMotionCor(true)
        old.alive = false
        assert(not lateTick and not phase.m_charItemInitComplete, "native page callbacks can still read the released model")
        assert(gazeWasStopped and phase.m_lookAtTickKey == -1, "native gaze callback remained attached during release")
    end
    local replacement = model("new idle owner")
    local ran = false
    actions[1] = function()
        assert(item.go == replacement and phase.m_charItemInitComplete, "deferred page action still used the outgoing model")
        ran = true
    end
    assert(bind(replacement))
    old.alive = false
    assert(phase.m_charItemInitComplete and lateTick() == replacement:GetComponent("Animator"), "native idle was not reattached to the replacement")
    assert(gazeWasStopped and phase.m_lookAtTickKey == 3, "native gaze callback did not reattach")
    assert(replacement:GetComponent("LookAtIK").solver.target == old:GetComponent("LookAtIK").solver.target, "gaze target was not preserved")
    assert(ran and #actions == 0, "native page action was lost during F10")
end
print("PASS production UI page adapter: async handoff, native page readiness and idle callbacks, animator/transform state, consecutive reload, live binding and ended/replaced owners")

-- PhaseCharInfo drives the character and separate decoration animators via
-- the same page switch. A raw Animator.Play only moves the character.
local profileShow, overview = 1, 2
UIConst.CHAR_INFO_PAGE_TYPE.OVERVIEW = overview
UIConst.PHASE_CHAR_ITEM_ANIMATOR_INDEX_DICT = {OVERVIEW = overview}
for _, scenario in ipairs({{profileShow}, {overview}, {profileShow, PhaseConst.EPhaseState.Deactivated}}) do
    local pageDuringLoad, stateDuringLoad = scenario[1], scenario[2]
    old, bind = setup()
    phase.m_charItem = item
    phase.m_charItemInitComplete = true
    phase.m_curPage = profileShow
    phase.m_lookAtTickKey = -1
    function phase:_CleanupLookAtIK() end
    function phase:_ToggleChrSPMotionCor(enabled)
        self.m_spMotionUpdateKey = enabled and 1 or nil
    end
    function phase:_GetControllerStateIndex(from, to) return from, to end
    function phase:_RefreshWeaponAnimState() end
    function phase:_SwitchCharacterControllerState(newItem, _, to)
        local deco = newItem.uiModelMono
        assert(deco.loaded, "page switch ran before decoration setup")
        assert(newItem.weaponState == CS.Beyond.Gameplay.View.CharUIModelMono.WeaponState.HIDE,
            "page switch skipped the native weapon setup")
        deco.page = to -- analogue of PhaseCharItem's DecoItemSetInteger/SetTrigger
        newItem.animator.page = to
    end
    phase.m_actionsAfterCharItemInitCompleted = {Count = function() return 0 end}
    bind = assert(assert(load(source))()(loader, old))
    assert(bind(nil, "release"))
    old.alive = false
    phase.m_curPage = pageDuringLoad
    phase.state = stateDuringLoad
    local replacement = model("new page owner")
    local mono = replacement:GetComponent("CharUIModelMono")
    function mono:LoadDecoItems() self.loaded = true end
    function mono:ForceUpdateAnimator()
        self.ready = self.page == pageDuringLoad and replacement:GetComponent("Animator").page == self.page
    end
    function mono:PauseAnimator(value) self.paused = value end
    assert(bind(replacement))
    assert(mono.ready, "native character and idle decoration did not enter the current page together")
    assert(item.animator.time == nil, "raw Animator.Play restored outgoing character state in the new page")
    assert((phase.m_spMotionUpdateKey ~= nil) == (pageDuringLoad == profileShow and not stateDuringLoad),
        "idle callback disagrees with the current page")
    assert((mono.paused == true) == (stateDuringLoad ~= nil), "background page resumed its Animator")
end
print("PASS production UI page adapter: native character and decoration transition after F10, including a page change during loading")

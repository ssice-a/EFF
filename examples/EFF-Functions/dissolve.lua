-- Apply only the material operations the equipped shader supports.
-- Sweep the cutoff across the mesh, with the sprint mask on the edge.
local profile = {
    seconds = 0.78,
    keyword = "VFX_CHARACTER_DISSOLVE",
    progress = "_DissolveScheduleOffset",
    -- The shader remaps this threshold as 2.02 * value - 1.01.
    -- 0.75 centers the noise around the moving plane.
    visible = 0.75,
    hidden = 0.75,
    cutoff = {
        position = "_CutOffPosY",
        direction = "_CutOffDirection",
        space = "world",
        axis = {0, -1, 0}, -- Dissolve from the bottom up.
        padding = 0.15,
    },
    mask = "_DissolveTex",
    texture = "assets/beyond/arts/effects/commonassets/arts/t_texture/mask/science/t_fx_flow_144_m.png",
    floats = {
        _UseCutOff = 1,
        _UseDissolve = 0.06,
        _DissolveEdgeSharp = 1,
        _DissolveEmissiveEdge = 0.08,
    },
    colors = {
        _DissolveEmissiveColor = {0, 6.901961, 23.968628, 1},
    },
}

profile.shader = "HGRP/CharacterNPR"
mod.dissolve_profile("character", profile)
profile.shader = "HGRP/CharacterNPR_Skin"
mod.dissolve_profile("skin", profile)
profile.shader = "HGRP/CharacterNPR_VFX"
mod.dissolve_profile("vfx", profile)
profile.shader = "HGRP/CharacterNPR_Hair"
mod.dissolve_profile("hair", profile)

return {
    on_switch = function(event)
        if event.source == "keyboard" then
            mod.transition("character")
            mod.transition("skin")
            mod.transition("vfx")
            mod.transition("hair")
        end
    end,
}

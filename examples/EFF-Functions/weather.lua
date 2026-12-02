return {
    on_environment = function()
        if mod.get("$weather_override") == 0 then
            return
        end
        if mod.get("$wetness") ~= 0 then
            mod.set_environment("wetness", mod.get("$wetness_intensity"))
        end
        if mod.get("$snow") ~= 0 then
            mod.set_environment("snow", mod.get("$snow_intensity"))
        end
    end,
}

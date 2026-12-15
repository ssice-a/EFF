#include "core/SkillTimeline.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>

#include <glm/gtc/quaternion.hpp>
#include <nlohmann/json.hpp>

namespace ev {
namespace {

using json = nlohmann::json;

std::string toLowerCopy(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

float readFloat(const json& obj, const char* key, float def) {
    if (obj.is_object() && obj.contains(key) && obj[key].is_number()) {
        return obj[key].get<float>();
    }
    return def;
}

std::int32_t readInt(const json& obj, const char* key, std::int32_t def) {
    if (obj.is_object() && obj.contains(key) && obj[key].is_number_integer()) {
        return obj[key].get<std::int32_t>();
    }
    if (obj.is_object() && obj.contains(key) && obj[key].is_number()) {
        return static_cast<std::int32_t>(std::lround(obj[key].get<double>()));
    }
    return def;
}

bool readBool(const json& obj, const char* key, bool def) {
    if (obj.is_object() && obj.contains(key) && obj[key].is_boolean()) {
        return obj[key].get<bool>();
    }
    return def;
}

std::string readStr(const json& obj, const char* key, const std::string& def = "") {
    if (obj.is_object() && obj.contains(key) && obj[key].is_string()) {
        return obj[key].get<std::string>();
    }
    return def;
}

glm::vec3 readVec3(const json& obj, const char* key, const glm::vec3& def) {
    if (!obj.is_object() || !obj.contains(key)) return def;
    const auto& v = obj[key];
    if (v.is_array() && v.size() >= 3) {
        return glm::vec3(v[0].get<float>(), v[1].get<float>(), v[2].get<float>());
    }
    if (v.is_object()) {
        return glm::vec3(readFloat(v, "x", def.x), readFloat(v, "y", def.y), readFloat(v, "z", def.z));
    }
    return def;
}

SkillEffectActionEvent parseEffectAction(const json& row, float defaultFps) {
    SkillEffectActionEvent evt;
    const json& cfg = (row.contains("effectActionCfg") && row["effectActionCfg"].is_object())
        ? row["effectActionCfg"]
        : row;

    evt.fps = std::max(1.0f, readFloat(row, "fps", readFloat(cfg, "fps", defaultFps)));
    evt.startFrame = readInt(row, "_startFrame", readInt(row, "startFrame", -999999));
    if (evt.startFrame == -999999) {
        evt.startFrame = static_cast<std::int32_t>(std::lround(readFloat(row, "startSec", 0.0f) * evt.fps));
    }
    evt.endFrame = readInt(row, "_endFrame", readInt(row, "endFrame", -999999));
    if (evt.endFrame == -999999) {
        const float es = readFloat(row, "endSec", static_cast<float>(evt.startFrame) / evt.fps + 1.0f);
        evt.endFrame = static_cast<std::int32_t>(std::lround(es * evt.fps));
    }

    evt.effectName = readStr(cfg, "effectName", readStr(row, "effectName", readStr(row, "name", "EffectAction")));
    if (cfg.contains("mountPoint")) {
        if (cfg["mountPoint"].is_number_integer()) {
            evt.mountPointId = cfg["mountPoint"].get<std::int32_t>();
            evt.mountPointName = SkillTimelineLoader::mountPointIdToName(evt.mountPointId);
        } else if (cfg["mountPoint"].is_string()) {
            evt.mountPointName = cfg["mountPoint"].get<std::string>();
        }
    }
    if (cfg.contains("mountPointName") && cfg["mountPointName"].is_string()) {
        evt.mountPointName = cfg["mountPointName"].get<std::string>();
    }
    evt.mountPointId = readInt(cfg, "mountPointId", evt.mountPointId);
    if (evt.mountPointName.empty() && evt.mountPointId != 0) {
        evt.mountPointName = SkillTimelineLoader::mountPointIdToName(evt.mountPointId);
    }

    evt.moveType = static_cast<SkillEffectMoveType>(readInt(cfg, "moveType", static_cast<int>(evt.moveType)));
    evt.rotType = static_cast<SkillEffectRotType>(readInt(cfg, "rotType", static_cast<int>(evt.rotType)));
    evt.directionRef = static_cast<SkillEffectDirectionType>(readInt(cfg, "directionRef", static_cast<int>(evt.directionRef)));

    evt.positionOffset = readVec3(cfg, "positionOffset", glm::vec3(0.0f));
    evt.rotationOffsetEuler = readVec3(cfg, "rotationOffset", glm::vec3(0.0f));
    evt.scale = readVec3(cfg, "scale", glm::vec3(1.0f));

    evt.releaseByAction = readBool(cfg, "releaseByAction", readBool(row, "releaseByAction", true));
    evt.isMainCharacterActive = readBool(cfg, "isMainCharacterActive", readBool(row, "isMainCharacterActive", true));
    evt.provenance = readStr(row, "provenance", readStr(row, "byteRange", ""));
    evt.packagePath = readStr(row, "packagePath", readStr(cfg, "packagePath", ""));
    return evt;
}

SkillAnimEntry parseSkillEntry(const json& obj, float fallbackFps) {
    SkillAnimEntry entry;
    entry.skillId = readStr(obj, "skillId", readStr(obj, "stateName", readStr(obj, "name", "SkillEntry")));
    entry.fps = std::max(1.0f, readFloat(obj, "fps", fallbackFps));
    entry.animName = readStr(obj, "animName", "");
    entry.startFrame = readInt(obj, "_startFrame", readInt(obj, "startFrame", 0));
    entry.endFrame = readInt(obj, "_endFrame", readInt(obj, "endFrame", 90));
    entry.durationSec = readFloat(obj, "duration", readFloat(obj, "durationSec",
        static_cast<float>(std::max(1, entry.endFrame - entry.startFrame)) / entry.fps));
    entry.speed = readFloat(obj, "speed", 1.0f);
    entry.blendInSec = readFloat(obj, "blendInTime", readFloat(obj, "blendInSec", 0.1f));
    entry.blendOutSec = readFloat(obj, "blendOutTime", readFloat(obj, "blendOutSec", 0.3f));

    if (obj.contains("playAnimation") && obj["playAnimation"].is_object()) {
        const auto& pa = obj["playAnimation"];
        entry.animName = readStr(pa, "animName", entry.animName);
        entry.startFrame = readInt(pa, "_startFrame", readInt(pa, "startFrame", entry.startFrame));
        entry.endFrame = readInt(pa, "_endFrame", readInt(pa, "endFrame", entry.endFrame));
        entry.durationSec = readFloat(pa, "duration", entry.durationSec);
        entry.speed = readFloat(pa, "speed", entry.speed);
        entry.blendInSec = readFloat(pa, "blendInTime", entry.blendInSec);
        entry.blendOutSec = readFloat(pa, "blendOutTime", entry.blendOutSec);
    }

    auto collectEffects = [&](const json& arr) {
        if (!arr.is_array()) return;
        for (const auto& item : arr) {
            if (!item.is_object()) continue;
            const std::string t = readStr(item, "type", "");
            if (t == "PlayAnimation" || (item.contains("animName") && !item.contains("effectActionCfg") && !item.contains("effectName"))) {
                entry.animName = readStr(item, "animName", entry.animName);
                entry.startFrame = readInt(item, "_startFrame", readInt(item, "startFrame", entry.startFrame));
                entry.endFrame = readInt(item, "_endFrame", readInt(item, "endFrame", entry.endFrame));
                entry.durationSec = readFloat(item, "duration", entry.durationSec);
                entry.speed = readFloat(item, "speed", entry.speed);
                entry.blendInSec = readFloat(item, "blendInTime", entry.blendInSec);
                entry.blendOutSec = readFloat(item, "blendOutTime", entry.blendOutSec);
                continue;
            }
            if (t.empty() || t == "EffectAction" || item.contains("effectActionCfg") || item.contains("effectName")) {
                entry.effectActions.push_back(parseEffectAction(item, entry.fps));
            }
        }
    };

    if (obj.contains("effectActions")) collectEffects(obj["effectActions"]);
    if (obj.contains("effects")) collectEffects(obj["effects"]);
    if (obj.contains("effectTriggers")) collectEffects(obj["effectTriggers"]);
    if (obj.contains("timelineActions")) collectEffects(obj["timelineActions"]);
    if (obj.contains("records")) collectEffects(obj["records"]);
    return entry;
}

} // namespace

bool SkillTimelineLoader::loadFromFile(const std::filesystem::path& jsonPath, SkillTimelineDocument& outDoc, std::string& outError) {
    outDoc.clear();
    outError.clear();

    std::ifstream in(jsonPath);
    if (!in) {
        outError = "Failed opening skill/animation timeline file: " + jsonPath.string();
        return false;
    }

    json j;
    try {
        in >> j;
    } catch (const std::exception& ex) {
        outError = std::string("Invalid skill timeline JSON: ") + ex.what();
        return false;
    }

    if (!j.is_object() && !j.is_array()) {
        outError = "Skill timeline JSON root must be an object or array";
        return false;
    }

    outDoc.sourcePath = jsonPath;
    if (j.is_array()) {
        outDoc.sourceFormat = "skill-data";
        for (const auto& item : j) {
            if (item.is_object()) outDoc.entries.push_back(parseSkillEntry(item, 30.0f));
        }
    } else {
        const std::string fmt = readStr(j, "format", "");
        if (fmt == "EFF_ACTION_TRIGGERS_V1" || j.contains("skills")) {
            outDoc.sourceFormat = fmt.empty() ? "eff-action-config" : fmt;
            const json& arr = j.contains("skills") ? j["skills"] : json::array();
            for (const auto& item : arr) {
                if (item.is_object()) outDoc.entries.push_back(parseSkillEntry(item, readFloat(j, "fps", 30.0f)));
            }
        } else if (fmt == "animation-config" || j.contains("states") || (j.contains("clips") && j["clips"].is_object())) {
            outDoc.sourceFormat = "animation-config";
            if (j.contains("states") && j["states"].is_array()) {
                for (const auto& st : j["states"]) {
                    if (st.is_object()) outDoc.entries.push_back(parseSkillEntry(st, readFloat(j, "fps", 30.0f)));
                }
            } else if (j.contains("clips") && j["clips"].is_object()) {
                for (const auto& [clipName, val] : j["clips"].items()) {
                    if (!val.is_object()) continue;
                    SkillAnimEntry e = parseSkillEntry(val, readFloat(j, "fps", 30.0f));
                    if (e.animName.empty()) e.animName = clipName;
                    if (e.skillId.empty() || e.skillId == "SkillEntry") e.skillId = clipName;
                    outDoc.entries.push_back(std::move(e));
                }
            }
        } else {
            outDoc.sourceFormat = fmt.empty() ? "skill-data" : fmt;
            outDoc.entries.push_back(parseSkillEntry(j, readFloat(j, "fps", 30.0f)));
        }
    }

    if (outDoc.entries.empty()) {
        outError = "No SkillData or AnimationConfig entries found in JSON";
        return false;
    }

    outDoc.readOnly = (outDoc.sourceFormat != "eff-action-config" && outDoc.sourceFormat != "EFF_ACTION_TRIGGERS_V1");
    outDoc.activeEntryIndex = 0;
    if (!outDoc.entries[0].effectActions.empty()) {
        outDoc.activeEventIndex = 0;
    }
    return true;
}

bool SkillTimelineLoader::saveEffTriggerPreset(const SkillTimelineDocument& doc, const std::filesystem::path& outPath, std::string& outError) {
    outError.clear();
    json root;
    root["format"] = "EFF_ACTION_TRIGGERS_V1";
    root["readOnlySource"] = doc.sourcePath.filename().string();
    root["skills"] = json::array();

    for (const auto& entry : doc.entries) {
        json sj;
        sj["skillId"] = entry.skillId;
        sj["animName"] = entry.animName;
        sj["fps"] = entry.fps;
        sj["startFrame"] = entry.startFrame;
        sj["endFrame"] = entry.endFrame;
        sj["duration"] = entry.durationSec;
        sj["speed"] = entry.speed;
        sj["blendInTime"] = entry.blendInSec;
        sj["blendOutTime"] = entry.blendOutSec;
        sj["effectActions"] = json::array();
        for (const auto& evt : entry.effectActions) {
            json ej;
            ej["effectName"] = evt.effectName;
            ej["startFrame"] = evt.startFrame;
            ej["endFrame"] = evt.endFrame;
            ej["fps"] = evt.fps;
            ej["mountPointId"] = evt.mountPointId;
            ej["mountPointName"] = evt.mountPointName;
            ej["moveType"] = static_cast<int>(evt.moveType);
            ej["rotType"] = static_cast<int>(evt.rotType);
            ej["directionRef"] = static_cast<int>(evt.directionRef);
            ej["positionOffset"] = {evt.positionOffset.x, evt.positionOffset.y, evt.positionOffset.z};
            ej["rotationOffset"] = {evt.rotationOffsetEuler.x, evt.rotationOffsetEuler.y, evt.rotationOffsetEuler.z};
            ej["scale"] = {evt.scale.x, evt.scale.y, evt.scale.z};
            ej["releaseByAction"] = evt.releaseByAction;
            ej["isMainCharacterActive"] = evt.isMainCharacterActive;
            if (!evt.provenance.empty()) ej["provenance"] = evt.provenance;
            if (!evt.packagePath.empty()) ej["packagePath"] = evt.packagePath;
            sj["effectActions"].push_back(std::move(ej));
        }
        root["skills"].push_back(std::move(sj));
    }

    if (outPath.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(outPath.parent_path(), ec);
    }
    std::ofstream out(outPath);
    if (!out) {
        outError = "Failed writing EFF trigger preset: " + outPath.string();
        return false;
    }
    out << root.dump(2) << "\n";
    return true;
}

std::string SkillTimelineLoader::mountPointIdToName(std::int32_t mountPointId) {
    switch (mountPointId) {
        case 1:   return "Root";
        case 52:  return "VBHit";
        case 58:  return "Pelvis";
        case 62:  return "WepL";
        case 63:  return "WepR";
        case 64:  return "WepL";
        case 66:  return "FootL";
        case 67:  return "FootR";
        case 151: return "WepR";
        case 153: return "Pelvis";
        case 154: return "Mount#154";
        case 155: return "Mount#155";
        case 156: return "Mount#156";
        case 157: return "Mount#157";
        case 158: return "Mount#158";
        case 159: return "Mount#159";
        case 160: return "Mount#160";
        default: return mountPointId > 0 ? ("Mount#" + std::to_string(mountPointId)) : "";
    }
}

std::int32_t SkillTimelineLoader::resolveMountBoneIndex(const CharacterModel& charModel, const std::string& mountPointName) {
    if (mountPointName.empty() || charModel.bones.empty()) return -1;
    const std::string target = toLowerCopy(mountPointName);

    // 1. Exact path or leaf bone name match
    for (std::size_t i = 0; i < charModel.bones.size(); ++i) {
        if (toLowerCopy(charModel.bones[i].path) == target || toLowerCopy(charModel.bones[i].name) == target) {
            return static_cast<std::int32_t>(i);
        }
    }
    // 2. Direct substring match
    for (std::size_t i = 0; i < charModel.bones.size(); ++i) {
        if (toLowerCopy(charModel.bones[i].path).find(target) != std::string::npos) {
            return static_cast<std::int32_t>(i);
        }
    }
    // 3. Confirmed Endfield mount aliases -> common rig bone names
    auto findFirstAny = [&](std::initializer_list<const char*> candidates) -> std::int32_t {
        for (const char* cand : candidates) {
            for (std::size_t i = 0; i < charModel.bones.size(); ++i) {
                if (toLowerCopy(charModel.bones[i].name).find(cand) != std::string::npos) {
                    return static_cast<std::int32_t>(i);
                }
            }
        }
        return -1;
    };
    if (target == "wepr" || target == "weaponr") return findFirstAny({"prop1", "wep_r", "weapons_base_r", "r_hand", "r hand", "hand_r", "righthand"});
    if (target == "wepl" || target == "weaponl") return findFirstAny({"prop2", "wep_l", "weapons_base_l", "l_hand", "l hand", "hand_l", "lefthand"});
    if (target == "footl")                       return findFirstAny({"l_foot", "foot_l", "leftfoot"});
    if (target == "footr")                       return findFirstAny({"r_foot", "foot_r", "rightfoot"});
    if (target == "pelvis" || target == "hips")  return findFirstAny({"pelvis", "hips"});
    if (target == "vbhit" || target == "hit")    return findFirstAny({"spine2", "spine1", "chest", "pelvis"});
    if (target == "head")                         return findFirstAny({"head"});
    if (target == "root")                         return 0;
    if (target == "mount#154" || target == "mount#155" || target == "mount#156" ||
        target == "mount#157" || target == "mount#158" || target == "mount#159") {
        // Buff floating halo / energy shards attached on back armor or chain bones
        const char* chainSub = (target == "mount#154") ? "l_bone_chain_1"
            : (target == "mount#155") ? "r_bone_chain_1"
            : (target == "mount#156") ? "l_bone_chain_2"
            : (target == "mount#157") ? "r_bone_chain_2"
            : (target == "mount#158") ? "l_bone_chain_3"
            : "r_bone_chain_3";
        const std::int32_t hit = findFirstAny({chainSub, "beijia_jnt", "spine2"});
        if (hit >= 0) return hit;
    }
    if (target == "mount#160") {
        const std::int32_t hit = findFirstAny({"bip001_head", "head", "bip001_spine2", "spine2"});
        if (hit >= 0) return hit;
    }
    return -1;
}

bool SkillTimelineLoader::applyEventToPreview(
    const SkillTimelineDocument& doc,
    std::int32_t entryIdx,
    std::int32_t eventIdx,
    CharacterModel& charModel,
    float& outSuggestedDurationSec) {
    if (entryIdx < 0 || static_cast<std::size_t>(entryIdx) >= doc.entries.size()) return false;
    const auto& entry = doc.entries[static_cast<std::size_t>(entryIdx)];

    // Bind matching character animation clip when present (exact substring, underscore-insensitive, or Unity state alias)
    if (!entry.animName.empty() && !charModel.animations.empty()) {
        auto stripUnderscores = [](const std::string& s) {
            std::string r;
            r.reserve(s.size());
            for (char c : s) {
                if (c != '_') r.push_back(c);
            }
            return r;
        };
        auto findClip = [&](const std::string& pattern) -> std::int32_t {
            if (pattern.empty()) return -1;
            const std::string patLow = toLowerCopy(pattern);
            for (std::size_t i = 0; i < charModel.animations.size(); ++i) {
                if (toLowerCopy(charModel.animations[i].name).find(patLow) != std::string::npos) {
                    return static_cast<std::int32_t>(i);
                }
            }
            const std::string patFlat = stripUnderscores(patLow);
            for (std::size_t i = 0; i < charModel.animations.size(); ++i) {
                if (stripUnderscores(toLowerCopy(charModel.animations[i].name)).find(patFlat) != std::string::npos) {
                    return static_cast<std::int32_t>(i);
                }
            }
            return -1;
        };

        std::int32_t matchedClip = findClip(entry.animName);
        if (matchedClip < 0) {
            const std::string want = toLowerCopy(entry.animName);
            static const std::pair<const char*, const char*> kAliases[] = {
                {"skill01_end", "normal_skill02"},
                {"skill01", "normal_skill01"},
                {"ultskill01", "normal_skill_ult_01"},
                {"ultskill02", "normal_skill_ult_02"},
                {"ultimateskill", "skill_ult"},
                {"ultattack01", "attack_ult_01"},
                {"ultattack02", "attack_ult_02"},
                {"ultattack03", "attack_ult_03"},
                {"ultattack04", "attack_ult_04"},
                {"plungingattackstart", "air_atk_start"},
                {"plungingattackloop", "air_atk_loop"},
                {"plungingattackend", "air_atk_end"},
                {"dodge", "dodge_f_l"},
            };
            for (const auto& kv : kAliases) {
                if (want == kv.first) {
                    matchedClip = findClip(kv.second);
                    if (matchedClip >= 0) break;
                }
            }
        }
        if (matchedClip >= 0) {
            charModel.activeAnimIndex = matchedClip;
        }
    }
    charModel.animSpeed = entry.speed;
    outSuggestedDurationSec = std::max(entry.durationSec,
        static_cast<float>(std::max(1, entry.endFrame)) / std::max(1.0f, entry.fps));

    if (eventIdx < 0 || static_cast<std::size_t>(eventIdx) >= entry.effectActions.size()) {
        charModel.triggerOffsetSec = static_cast<float>(entry.startFrame) / std::max(1.0f, entry.fps);
        charModel.triggerEndSec = -1.0f;
        return true;
    }

    const auto& evt = entry.effectActions[static_cast<std::size_t>(eventIdx)];
    charModel.triggerOffsetSec = evt.startSec();
    charModel.triggerEndSec = (doc.enforceActionWindow && evt.releaseByAction) ? evt.endSec() : -1.0f;
    charModel.mountFollowRotation = (evt.rotType != SkillEffectRotType::Stationary);
    charModel.mountLocalOffset = evt.positionOffset;
    charModel.mountLocalRotation = glm::quat(glm::radians(evt.rotationOffsetEuler));
    if (!evt.mountPointName.empty()) {
        const std::int32_t resolved = resolveMountBoneIndex(charModel, evt.mountPointName);
        if (resolved >= 0) {
            charModel.mountBoneIndex = resolved;
        }
    }
    outSuggestedDurationSec = std::max(outSuggestedDurationSec, evt.endSec());
    return true;
}

std::vector<std::pair<std::int32_t, std::int32_t>> SkillTimelineLoader::findSkillEventsForAnim(
    const SkillTimelineDocument& doc,
    const std::string& animClipName) {
    std::vector<std::pair<std::int32_t, std::int32_t>> matches;
    if (animClipName.empty()) return matches;
    const std::string target = toLowerCopy(animClipName);

    auto normMatch = [&](const std::string& cand) {
        const std::string cl = toLowerCopy(cand);
        if (cl.empty()) return false;
        if (cl == target) return true;
        return cl.find(target) != std::string::npos || target.find(cl) != std::string::npos;
    };

    for (std::size_t ei = 0; ei < doc.entries.size(); ++ei) {
        const auto& entry = doc.entries[ei];
        if (!normMatch(entry.animName) && !normMatch(entry.skillId)) continue;
        if (entry.effectActions.empty()) {
            matches.emplace_back(static_cast<std::int32_t>(ei), -1);
        } else {
            for (std::size_t ai = 0; ai < entry.effectActions.size(); ++ai) {
                matches.emplace_back(static_cast<std::int32_t>(ei), static_cast<std::int32_t>(ai));
            }
        }
    }
    return matches;
}

std::filesystem::path SkillTimelineLoader::resolveEffectDirByName(
    const std::filesystem::path& effectsRoot,
    const std::string& effectName,
    const std::vector<std::filesystem::path>* extraCandidates) {
    if (effectName.empty()) return {};
    std::string target = toLowerCopy(effectName);
    if (const auto dot = target.rfind(".prefab"); dot != std::string::npos) target = target.substr(0, dot);
    if (const auto ext = target.rfind(".efffx"); ext != std::string::npos) target = target.substr(0, ext);
    if (const auto slash = target.rfind('/'); slash != std::string::npos) target = target.substr(slash + 1);

    std::error_code ec;
    auto isPkg = [&](const std::filesystem::path& p) {
        return std::filesystem::is_directory(p, ec) &&
               std::filesystem::exists(p / "runtime" / "runtime-assets.json", ec);
    };
    if (!effectsRoot.empty() && std::filesystem::is_directory(effectsRoot, ec)) {
        const auto direct = effectsRoot / (target + ".efffx");
        if (isPkg(direct)) return direct;
        for (const auto& ent : std::filesystem::directory_iterator(effectsRoot, ec)) {
            if (!ent.is_directory()) continue;
            if (toLowerCopy(ent.path().stem().string()) == target && isPkg(ent.path())) {
                return ent.path();
            }
        }
    }
    if (extraCandidates) {
        for (const auto& cand : *extraCandidates) {
            if (toLowerCopy(cand.stem().string()) == target && isPkg(cand)) {
                return cand;
            }
        }
    }
    return {};
}

std::vector<std::filesystem::path> SkillTimelineLoader::findMatchingEffectsForAnim(
    const std::string& animClipName,
    const std::vector<std::filesystem::path>& availableEffects) {
    std::vector<std::filesystem::path> hits;
    if (animClipName.empty()) return hits;
    std::string low = toLowerCopy(animClipName);
    // Strip leading "a_actor_char_" / "a_actor_" prefix so "relax_sp_01" matches "p_laevat_relax_sp_01", etc.
    for (const char* prefix : {"a_actor_", "a_"}) {
        if (low.rfind(prefix, 0) == 0) low = low.substr(std::strlen(prefix));
    }
    std::string shortTok = low;
    if (const auto firstUs = shortTok.find('_'); firstUs != std::string::npos) {
        const std::string prefixActor = shortTok.substr(0, firstUs);
        const std::string rest = shortTok.substr(firstUs + 1);
        for (const auto& p : availableEffects) {
            const std::string stem = toLowerCopy(p.stem().string());
            if (stem.find(rest) != std::string::npos &&
                (stem.find(prefixActor) != std::string::npos || prefixActor == "common")) {
                hits.push_back(p);
            }
        }
    }
    if (hits.empty()) {
        for (const auto& p : availableEffects) {
            if (toLowerCopy(p.stem().string()).find(low) != std::string::npos) {
                hits.push_back(p);
            }
        }
    }
    return hits;
}

const char* SkillTimelineLoader::moveTypeName(SkillEffectMoveType v) {
    switch (v) {
        case SkillEffectMoveType::Stationary:   return "Stationary (0)";
        case SkillEffectMoveType::FollowTarget: return "FollowTarget (1)";
        case SkillEffectMoveType::FollowCamera: return "FollowCamera (2)";
        case SkillEffectMoveType::FollowSlot:   return "FollowSlot (3)";
        case SkillEffectMoveType::FollowSource: return "FollowSource (4)";
        default: return "Unknown";
    }
}

const char* SkillTimelineLoader::rotTypeName(SkillEffectRotType v) {
    switch (v) {
        case SkillEffectRotType::Stationary:   return "Stationary (0)";
        case SkillEffectRotType::FollowTarget: return "FollowTarget (1)";
        default: return "Unknown";
    }
}

const char* SkillTimelineLoader::directionTypeName(SkillEffectDirectionType v) {
    switch (v) {
        case SkillEffectDirectionType::None:   return "None (-1)";
        case SkillEffectDirectionType::Target: return "Target (0)";
        case SkillEffectDirectionType::Source: return "Source (1)";
        default: return "Unknown";
    }
}

} // namespace ev

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include <glm/glm.hpp>

#include "core/CharacterTypes.h"

namespace ev {

enum class SkillEffectMoveType : std::int32_t {
    Stationary = 0,
    FollowTarget = 1,
    FollowCamera = 2,
    FollowSlot = 3,
    FollowSource = 4
};

enum class SkillEffectRotType : std::int32_t {
    Stationary = 0,
    FollowTarget = 1
};

enum class SkillEffectDirectionType : std::int32_t {
    None = -1,
    Target = 0,
    Source = 1
};

struct SkillEffectActionEvent {
    std::string effectName;
    std::int32_t startFrame = 0;
    std::int32_t endFrame = 60;
    float fps = 30.0f;

    std::int32_t mountPointId = 0;
    std::string mountPointName;

    SkillEffectMoveType moveType = SkillEffectMoveType::FollowTarget;
    SkillEffectRotType rotType = SkillEffectRotType::FollowTarget;
    SkillEffectDirectionType directionRef = SkillEffectDirectionType::Source;

    glm::vec3 positionOffset{0.0f};
    glm::vec3 rotationOffsetEuler{0.0f};
    glm::vec3 scale{1.0f};

    bool releaseByAction = true;
    bool isMainCharacterActive = true;
    std::string provenance;
    std::string packagePath;

    [[nodiscard]] float startSec() const {
        return static_cast<float>(startFrame) / std::max(1.0f, fps);
    }

    [[nodiscard]] float endSec() const {
        return static_cast<float>(std::max(startFrame, endFrame)) / std::max(1.0f, fps);
    }

    [[nodiscard]] bool isActiveAt(float timelineSec) const {
        if (timelineSec < startSec()) return false;
        if (releaseByAction && endFrame >= startFrame && timelineSec > endSec()) return false;
        return true;
    }
};

struct SkillAnimEntry {
    std::string skillId;
    std::string animName;
    float fps = 30.0f;
    std::int32_t startFrame = 0;
    std::int32_t endFrame = 90;
    float durationSec = 3.0f;
    float speed = 1.0f;
    float blendInSec = 0.1f;
    float blendOutSec = 0.3f;
    std::vector<SkillEffectActionEvent> effectActions;
};

struct SkillTimelineDocument {
    std::string sourceFormat; // "skill-data", "animation-config", "eff-action-config"
    std::filesystem::path sourcePath;
    bool readOnly = true;
    std::vector<SkillAnimEntry> entries;
    std::int32_t activeEntryIndex = -1;
    std::int32_t activeEventIndex = -1;
    bool enforceActionWindow = true;

    void clear() {
        sourceFormat.clear();
        sourcePath.clear();
        readOnly = true;
        entries.clear();
        activeEntryIndex = -1;
        activeEventIndex = -1;
        enforceActionWindow = true;
    }

    [[nodiscard]] bool valid() const { return !entries.empty(); }

    [[nodiscard]] const SkillAnimEntry* activeEntry() const {
        if (activeEntryIndex < 0 || static_cast<std::size_t>(activeEntryIndex) >= entries.size()) return nullptr;
        return &entries[static_cast<std::size_t>(activeEntryIndex)];
    }

    [[nodiscard]] const SkillEffectActionEvent* activeEvent() const {
        const auto* e = activeEntry();
        if (!e || activeEventIndex < 0 || static_cast<std::size_t>(activeEventIndex) >= e->effectActions.size()) return nullptr;
        return &e->effectActions[static_cast<std::size_t>(activeEventIndex)];
    }
};

class SkillTimelineLoader {
public:
    static bool loadFromFile(const std::filesystem::path& jsonPath, SkillTimelineDocument& outDoc, std::string& outError);
    static bool saveEffTriggerPreset(const SkillTimelineDocument& doc, const std::filesystem::path& outPath, std::string& outError);

    [[nodiscard]] static std::string mountPointIdToName(std::int32_t mountPointId);
    [[nodiscard]] static std::int32_t resolveMountBoneIndex(const CharacterModel& charModel, const std::string& mountPointName);

    static bool applyEventToPreview(
        const SkillTimelineDocument& doc,
        std::int32_t entryIdx,
        std::int32_t eventIdx,
        CharacterModel& charModel,
        float& outSuggestedDurationSec
    );

    [[nodiscard]] static std::vector<std::pair<std::int32_t, std::int32_t>> findSkillEventsForAnim(
        const SkillTimelineDocument& doc,
        const std::string& animClipName
    );

    [[nodiscard]] static std::filesystem::path resolveEffectDirByName(
        const std::filesystem::path& effectsRoot,
        const std::string& effectName,
        const std::vector<std::filesystem::path>* extraCandidates = nullptr
    );

    [[nodiscard]] static std::vector<std::filesystem::path> findMatchingEffectsForAnim(
        const std::string& animClipName,
        const std::vector<std::filesystem::path>& availableEffects
    );

    [[nodiscard]] static const char* moveTypeName(SkillEffectMoveType v);
    [[nodiscard]] static const char* rotTypeName(SkillEffectRotType v);
    [[nodiscard]] static const char* directionTypeName(SkillEffectDirectionType v);
};

} // namespace ev

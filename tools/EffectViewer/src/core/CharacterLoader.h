#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "core/CharacterTypes.h"

namespace ev {

struct CharacterPoseResult {
    std::vector<glm::mat4> boneWorldMatrices;
    std::vector<glm::vec3> boneWorldPositions;
    glm::mat4 mountWorldMatrix{1.0f};
    bool hasMount = false;
};

class CharacterLoader {
public:
    // Loads a character/weapon .eff directory (EFFSKEL v2, EFFMESH v6, EFFMAT v1, PNG textures).
    // If mod.ini is present, binds submesh materials and textures directly from [Render*] / [Material*] sections.
    static bool loadEffPackage(const std::filesystem::path& effDir,
                               CharacterModel& outModel,
                               std::string& error);

    // Parses EFFSKEL v2 binary file directly.
    static bool loadEffSkel(const std::filesystem::path& skelPath,
                            CharacterModel& outModel,
                            std::string& error);

    // Parses EFFMESH v6 binary file directly.
    static bool loadEffMesh(const std::filesystem::path& meshPath,
                            CharMeshPart& outMesh,
                            std::string& error);

    // Loads .effanim (EFFANM2 + EFF_ANIMATION_ACL/1 or EFF_ANIMATION_SAMPLES/1),
    // .eanim (EFF_ANIMATION_LIBRARY JSON), or .anim.json (EFF_EFFECT_ANIM) onto outModel.animations.
    static bool loadAnimationFile(const std::filesystem::path& animPath,
                                  CharacterModel& outModel,
                                  std::string& error);

    // Generates built-in procedural reference poses/swings matched to outModel.bones.
    static void appendProceduralTestClips(CharacterModel& model);

    // Re-resolves CharAnimClip tracks and CharMeshPart bone palettes against model.boneIndexByPath.
    static void resolveBindings(CharacterModel& model);

    // Evaluates local pose -> hierarchical world matrices -> mount transform at timeSec.
    static void evaluatePose(const CharacterModel& model,
                             float timeSec,
                             CharacterPoseResult& outPose);
};

} // namespace ev

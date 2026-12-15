#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "core/AssetTypes.h"
#include "core/CharacterTypes.h"

namespace ev {

struct AnimMatFloatSample {
    std::size_t nodeIndex = 0;
    std::uint32_t propertyHash = 0; // Unity TypeTree CRC28 + top4 channel nibble
    float value = 0.0f;
};

struct EvaluatedPackagePose {
    std::vector<glm::vec3> localPositions;
    std::vector<glm::quat> localRotations;
    std::vector<glm::vec3> localScales;
    std::vector<glm::mat4> worldMatrices;
    std::vector<bool> nodeAnimated;
    std::vector<bool> nodeActive;
    std::unordered_map<std::size_t, float> emissionRateOverrides;
    std::vector<AnimMatFloatSample> matFloatSamples;
};

class AnimationEvaluator {
public:
    static std::uint32_t crc32Ascii(std::string_view s);

    static bool loadEffectAnimJson(const std::filesystem::path& path,
                                   const std::string& identity,
                                   EffectAnimClip& outClip,
                                   std::string& error);

    static float evaluateFloatKeys(const std::vector<AnimKeyScalar>& keys, float t, float fallback = 0.0f);
    static glm::vec3 evaluateVec3Keys(const std::vector<AnimKeyVec3>& keys, float t, const glm::vec3& fallback);
    static glm::quat evaluateQuatKeys(const std::vector<AnimKeyQuat>& keys, float t, const glm::quat& fallback);

    // Converts Unity XYZ Euler angles (deg) using Unity's Z -> X -> Y intrinsic convention (Ry * Rx * Rz).
    static glm::quat unityEulerDegToQuat(const glm::vec3& deg);

    // Builds relative path lookup map matching Unity AnimationClip paths ("" for root, "child/grandchild").
    static std::unordered_map<std::string, std::int32_t> buildNodePathMap(const EffectPackage& pkg);

    // Evaluates active EffectPackage::animations at timeSec non-destructively (does not mutate base nodes)
    // and computes hierarchical world matrices rooted under rootParentWorld (e.g., character mount transform).
    static void evaluatePackagePose(const EffectPackage& pkg,
                                    float timeSec,
                                    const glm::mat4& rootParentWorld,
                                    EvaluatedPackagePose& outPose,
                                    bool ignoreStaticRootTransform = false);
};

} // namespace ev

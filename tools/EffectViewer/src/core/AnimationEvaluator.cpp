#include "core/AnimationEvaluator.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>

#include <glm/gtc/matrix_transform.hpp>
#include <nlohmann/json.hpp>

namespace ev {
namespace {

float readFinite(const nlohmann::json& j, float fallback, bool* outMissingOrNull = nullptr) {
    if (j.is_number()) {
        const double v = j.get<double>();
        if (std::isfinite(v)) {
            if (outMissingOrNull) *outMissingOrNull = false;
            return static_cast<float>(v);
        }
    }
    if (outMissingOrNull) *outMissingOrNull = true;
    return fallback;
}

float evalHermite(float t0, float v0, float outSlope0,
                  float t1, float v1, float inSlope1,
                  bool stepped, float t) {
    if (stepped || t1 <= t0) return v0;
    const float dt = t1 - t0;
    const float u = std::clamp((t - t0) / dt, 0.0f, 1.0f);
    const float u2 = u * u;
    const float u3 = u2 * u;
    const float h00 = 2.0f * u3 - 3.0f * u2 + 1.0f;
    const float h10 = u3 - 2.0f * u2 + u;
    const float h01 = -2.0f * u3 + 3.0f * u2;
    const float h11 = u3 - u2;
    return h00 * v0 + h10 * (dt * outSlope0) + h01 * v1 + h11 * (dt * inSlope1);
}

template <typename KeyT, typename EvalComponentFn>
void sampleKeySeries(const std::vector<KeyT>& keys, float t, EvalComponentFn&& evalSeg) {
    if (keys.empty()) return;
    if (keys.size() == 1 || t <= keys.front().t) {
        evalSeg(keys.front(), keys.front(), keys.front().t, true);
        return;
    }
    if (t >= keys.back().t) {
        evalSeg(keys.back(), keys.back(), keys.back().t, true);
        return;
    }
    auto it = std::upper_bound(keys.begin(), keys.end(), t,
        [](float val, const KeyT& k) { return val < k.t; });
    if (it == keys.begin()) {
        evalSeg(keys.front(), keys.front(), keys.front().t, true);
        return;
    }
    const KeyT& k1 = *it;
    const KeyT& k0 = *(it - 1);
    evalSeg(k0, k1, t, false);
}

} // namespace

bool AnimationEvaluator::loadEffectAnimJson(const std::filesystem::path& path,
                                            const std::string& identity,
                                            EffectAnimClip& outClip,
                                            std::string& error) {
    std::ifstream in(path);
    if (!in) {
        error = "Failed opening animation JSON: " + path.string();
        return false;
    }
    nlohmann::json j;
    try {
        in >> j;
    } catch (const std::exception& ex) {
        error = "Failed parsing animation JSON (" + path.string() + "): " + ex.what();
        return false;
    }

    if (j.value("format", "") != "EFF_EFFECT_ANIM") {
        error = "Unsupported animation format in " + path.string();
        return false;
    }

    outClip = EffectAnimClip{};
    outClip.identity = identity.empty() ? j.value("identity", "") : identity;
    outClip.name = j.value("name", path.stem().string());
    outClip.filePath = path;
    outClip.sampleRate = readFinite(j.contains("sampleRate") ? j["sampleRate"] : nlohmann::json{}, 60.0f);
    outClip.stopTime = readFinite(j.contains("stopTime") ? j["stopTime"] : nlohmann::json{}, 0.0f);
    outClip.wrapMode = j.contains("wrapMode") && j["wrapMode"].is_number_integer() ? j["wrapMode"].get<std::int32_t>() : 0;
    outClip.loopTime = (j.contains("loopTime") && j["loopTime"].is_boolean() && j["loopTime"].get<bool>()) ||
                       outClip.wrapMode == 2;

    auto readVec3Track = [](const nlohmann::json& tj) -> AnimVec3Track {
        AnimVec3Track tr;
        if (tj.contains("path") && tj["path"].is_string()) tr.path = tj["path"].get<std::string>();
        if (!tj.contains("keys") || !tj["keys"].is_array()) return tr;
        for (const auto& kj : tj["keys"]) {
            AnimKeyVec3 k;
            k.t = readFinite(kj.contains("t") ? kj["t"] : nlohmann::json{}, 0.0f);
            for (int c = 0; c < 3; ++c) {
                if (kj.contains("v") && kj["v"].is_array() && kj["v"].size() > static_cast<size_t>(c))
                    k.v[c] = readFinite(kj["v"][c], 0.0f);
                bool inNull = false, outNull = false;
                if (kj.contains("inS") && kj["inS"].is_array() && kj["inS"].size() > static_cast<size_t>(c))
                    k.inS[c] = readFinite(kj["inS"][c], 0.0f, &inNull);
                if (kj.contains("outS") && kj["outS"].is_array() && kj["outS"].size() > static_cast<size_t>(c))
                    k.outS[c] = readFinite(kj["outS"][c], 0.0f, &outNull);
                k.stepped[c] = inNull && outNull;
            }
            tr.keys.push_back(k);
        }
        return tr;
    };

    for (const auto& tj : j.value("translations", nlohmann::json::array())) {
        outClip.translations.push_back(readVec3Track(tj));
    }
    for (const auto& tj : j.value("scales", nlohmann::json::array())) {
        outClip.scales.push_back(readVec3Track(tj));
    }
    for (const auto& tj : j.value("eulers", nlohmann::json::array())) {
        outClip.eulers.push_back(readVec3Track(tj));
    }

    for (const auto& tj : j.value("rotations", nlohmann::json::array())) {
        AnimQuatTrack tr;
        if (tj.contains("path") && tj["path"].is_string()) tr.path = tj["path"].get<std::string>();
        if (tj.contains("keys") && tj["keys"].is_array()) {
            for (const auto& kj : tj["keys"]) {
                AnimKeyQuat k;
                k.t = readFinite(kj.contains("t") ? kj["t"] : nlohmann::json{}, 0.0f);
                for (int c = 0; c < 4; ++c) {
                    if (kj.contains("v") && kj["v"].is_array() && kj["v"].size() > static_cast<size_t>(c))
                        k.v[c] = readFinite(kj["v"][c], c == 3 ? 1.0f : 0.0f);
                    bool inNull = false, outNull = false;
                    if (kj.contains("inS") && kj["inS"].is_array() && kj["inS"].size() > static_cast<size_t>(c))
                        k.inS[c] = readFinite(kj["inS"][c], 0.0f, &inNull);
                    if (kj.contains("outS") && kj["outS"].is_array() && kj["outS"].size() > static_cast<size_t>(c))
                        k.outS[c] = readFinite(kj["outS"][c], 0.0f, &outNull);
                    k.stepped[c] = inNull && outNull;
                }
                tr.keys.push_back(k);
            }
        }
        outClip.rotations.push_back(std::move(tr));
    }

    for (const auto& tj : j.value("floats", nlohmann::json::array())) {
        AnimFloatTrack tr;
        if (tj.contains("path") && tj["path"].is_string()) tr.path = tj["path"].get<std::string>();
        if (tj.contains("attribute") && tj["attribute"].is_string()) {
            tr.attributeName = tj["attribute"].get<std::string>();
            if (tr.attributeName.rfind("material.", 0) == 0) {
                try { tr.attribute = static_cast<std::uint32_t>(std::stoul(tr.attributeName.substr(9))); } catch (...) {}
            } else if (tr.attributeName.rfind("ParticleSystem_", 0) == 0) {
                try { tr.attribute = static_cast<std::uint32_t>(std::stoul(tr.attributeName.substr(15))); } catch (...) {}
            } else if (!tr.attributeName.empty()) {
                tr.attribute = crc32Ascii(tr.attributeName);
            }
        } else {
            tr.attribute = tj.contains("attribute") && tj["attribute"].is_number_unsigned()
                ? tj["attribute"].get<std::uint32_t>()
                : (tj.contains("attribute") && tj["attribute"].is_number_integer()
                    ? static_cast<std::uint32_t>(tj["attribute"].get<std::int64_t>())
                    : 0u);
        }
        tr.classId = tj.contains("classId") && tj["classId"].is_number_integer() ? tj["classId"].get<std::int32_t>() : 0;
        if (tj.contains("keys") && tj["keys"].is_array()) {
            for (const auto& kj : tj["keys"]) {
                AnimKeyScalar k;
                k.t = readFinite(kj.contains("t") ? kj["t"] : nlohmann::json{}, 0.0f);
                k.v = readFinite(kj.contains("v") ? kj["v"] : nlohmann::json{}, 0.0f);
                bool inNull = false, outNull = false;
                k.inS = readFinite(kj.contains("inS") ? kj["inS"] : nlohmann::json{}, 0.0f, &inNull);
                k.outS = readFinite(kj.contains("outS") ? kj["outS"] : nlohmann::json{}, 0.0f, &outNull);
                k.stepped = inNull && outNull;
                tr.keys.push_back(k);
            }
        }
        outClip.floats.push_back(std::move(tr));
    }

    return true;
}

float AnimationEvaluator::evaluateFloatKeys(const std::vector<AnimKeyScalar>& keys, float t, float fallback) {
    float out = fallback;
    sampleKeySeries(keys, t, [&](const AnimKeyScalar& k0, const AnimKeyScalar& k1, float tt, bool exact) {
        out = exact ? k0.v : evalHermite(k0.t, k0.v, k0.outS, k1.t, k1.v, k1.inS, k0.stepped, tt);
    });
    return out;
}

glm::vec3 AnimationEvaluator::evaluateVec3Keys(const std::vector<AnimKeyVec3>& keys, float t, const glm::vec3& fallback) {
    glm::vec3 out = fallback;
    sampleKeySeries(keys, t, [&](const AnimKeyVec3& k0, const AnimKeyVec3& k1, float tt, bool exact) {
        if (exact) {
            out = k0.v;
            return;
        }
        for (int c = 0; c < 3; ++c) {
            out[c] = evalHermite(k0.t, k0.v[c], k0.outS[c], k1.t, k1.v[c], k1.inS[c], k0.stepped[c], tt);
        }
    });
    return out;
}

glm::quat AnimationEvaluator::evaluateQuatKeys(const std::vector<AnimKeyQuat>& keys, float t, const glm::quat& fallback) {
    glm::vec4 raw(fallback.x, fallback.y, fallback.z, fallback.w);
    sampleKeySeries(keys, t, [&](const AnimKeyQuat& k0, const AnimKeyQuat& k1, float tt, bool exact) {
        if (exact) {
            raw = k0.v;
            return;
        }
        for (int c = 0; c < 4; ++c) {
            raw[c] = evalHermite(k0.t, k0.v[c], k0.outS[c], k1.t, k1.v[c], k1.inS[c], k0.stepped[c], tt);
        }
    });
    const float lenSq = glm::dot(raw, raw);
    if (lenSq < 1e-8f) return fallback;
    raw /= std::sqrt(lenSq);
    return glm::quat(raw.w, raw.x, raw.y, raw.z);
}

glm::quat AnimationEvaluator::unityEulerDegToQuat(const glm::vec3& deg) {
    const glm::vec3 rad = glm::radians(deg);
    const glm::quat qx = glm::angleAxis(rad.x, glm::vec3(1.0f, 0.0f, 0.0f));
    const glm::quat qy = glm::angleAxis(rad.y, glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::quat qz = glm::angleAxis(rad.z, glm::vec3(0.0f, 0.0f, 1.0f));
    // Unity intrinsic Z->X->Y corresponds to Qy * Qx * Qz
    return glm::normalize(qy * qx * qz);
}

std::uint32_t AnimationEvaluator::crc32Ascii(std::string_view s) {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (unsigned char ch : s) {
        crc ^= ch;
        for (int b = 0; b < 8; ++b) {
            crc = (crc & 1u) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

std::unordered_map<std::string, std::int32_t> AnimationEvaluator::buildNodePathMap(const EffectPackage& pkg) {
    std::unordered_map<std::string, std::int32_t> map;
    for (std::size_t i = 0; i < pkg.nodes.size(); ++i) {
        if (static_cast<std::int32_t>(i) == pkg.rootNodeIndex || pkg.nodes[i].parentIndex < 0) {
            map[""] = static_cast<std::int32_t>(i);
            continue;
        }
        std::vector<std::string> parts;
        std::int32_t cur = static_cast<std::int32_t>(i);
        int guard = 0;
        while (cur >= 0 && static_cast<std::size_t>(cur) < pkg.nodes.size() && guard++ < 64) {
            const auto& n = pkg.nodes[static_cast<std::size_t>(cur)];
            if (n.parentIndex < 0 || cur == pkg.rootNodeIndex) break;
            parts.push_back(n.name);
            cur = n.parentIndex;
        }
        std::reverse(parts.begin(), parts.end());
        std::string rel;
        for (std::size_t p = 0; p < parts.size(); ++p) {
            if (p > 0) rel += '/';
            rel += parts[p];
        }
        map.try_emplace(rel, static_cast<std::int32_t>(i));
    }
    return map;
}

void AnimationEvaluator::evaluatePackagePose(const EffectPackage& pkg,
                                             float timeSec,
                                             const glm::mat4& rootParentWorld,
                                             EvaluatedPackagePose& outPose,
                                             bool ignoreStaticRootTransform) {
    const std::size_t n = pkg.nodes.size();
    outPose.localPositions.resize(n);
    outPose.localRotations.resize(n);
    outPose.localScales.resize(n);
    outPose.worldMatrices.assign(n, glm::mat4(1.0f));
    outPose.nodeAnimated.assign(n, false);
    outPose.nodeActive.resize(n);
    outPose.emissionRateOverrides.clear();
    outPose.matFloatSamples.clear();

    for (std::size_t i = 0; i < n; ++i) {
        outPose.localPositions[i] = pkg.nodes[i].localPosition;
        outPose.localRotations[i] = pkg.nodes[i].localRotation;
        outPose.localScales[i] = pkg.nodes[i].localScale;
        outPose.nodeActive[i] = pkg.nodes[i].activeSelf;
    }

    if (pkg.applyEffectAnim && !pkg.animations.empty()) {
        std::size_t clipIdx = (pkg.activeEffectAnimIndex >= 0 &&
                               static_cast<std::size_t>(pkg.activeEffectAnimIndex) < pkg.animations.size())
            ? static_cast<std::size_t>(pkg.activeEffectAnimIndex)
            : 0u;
        float tSample = std::max(0.0f, timeSec);
        if (pkg.effectAnimation.present && pkg.effectAnimation.enabled && pkg.effectAnimation.isEnableChangeState &&
            !pkg.effectAnimation.startClipIdentity.empty() && !pkg.effectAnimation.loopClipIdentity.empty()) {
            const auto& activeClip = pkg.animations[clipIdx];
            if (activeClip.identity == pkg.effectAnimation.startClipIdentity &&
                activeClip.stopTime > 1e-5f && tSample > activeClip.stopTime) {
                for (std::size_t ci = 0; ci < pkg.animations.size(); ++ci) {
                    if (pkg.animations[ci].identity == pkg.effectAnimation.loopClipIdentity) {
                        tSample -= activeClip.stopTime;
                        clipIdx = ci;
                        break;
                    }
                }
            }
        }
        const auto& clip = pkg.animations[clipIdx];
        const auto pathMap = buildNodePathMap(pkg);

        if (clip.stopTime > 1e-5f) {
            if (clip.loopTime) {
                tSample = std::fmod(tSample, clip.stopTime);
            } else {
                tSample = std::clamp(tSample, 0.0f, clip.stopTime);
            }
        }

        for (const auto& tr : clip.translations) {
            if (auto it = pathMap.find(tr.path); it != pathMap.end()) {
                const std::size_t idx = static_cast<std::size_t>(it->second);
                outPose.localPositions[idx] = evaluateVec3Keys(tr.keys, tSample, outPose.localPositions[idx]);
                outPose.nodeAnimated[idx] = true;
            }
        }
        for (const auto& tr : clip.rotations) {
            if (auto it = pathMap.find(tr.path); it != pathMap.end()) {
                const std::size_t idx = static_cast<std::size_t>(it->second);
                outPose.localRotations[idx] = evaluateQuatKeys(tr.keys, tSample, outPose.localRotations[idx]);
                outPose.nodeAnimated[idx] = true;
            }
        }
        for (const auto& tr : clip.eulers) {
            if (auto it = pathMap.find(tr.path); it != pathMap.end()) {
                const std::size_t idx = static_cast<std::size_t>(it->second);
                const glm::vec3 deg = evaluateVec3Keys(tr.keys, tSample, glm::degrees(glm::eulerAngles(outPose.localRotations[idx])));
                outPose.localRotations[idx] = unityEulerDegToQuat(deg);
                outPose.nodeAnimated[idx] = true;
            }
        }
        for (const auto& tr : clip.scales) {
            if (auto it = pathMap.find(tr.path); it != pathMap.end()) {
                const std::size_t idx = static_cast<std::size_t>(it->second);
                outPose.localScales[idx] = evaluateVec3Keys(tr.keys, tSample, outPose.localScales[idx]);
                outPose.nodeAnimated[idx] = true;
            }
        }
        for (const auto& tr : clip.floats) {
            auto it = pathMap.find(tr.path);
            if (it == pathMap.end()) continue;
            const std::size_t idx = static_cast<std::size_t>(it->second);
            const float val = evaluateFloatKeys(tr.keys, tSample, 0.0f);
            if (tr.classId == 1 && (tr.attributeName == "m_IsActive" || tr.attribute == 2086281974u)) {
                outPose.nodeActive[idx] = (val >= 0.5f);
                outPose.nodeAnimated[idx] = true;
            } else if (tr.classId == 198 && (tr.attribute == 2883525743u || tr.attributeName == "EmissionModule.rateOverTime.scalar")) {
                outPose.emissionRateOverrides[idx] = std::max(0.0f, val);
                outPose.nodeAnimated[idx] = true;
            } else if ((tr.classId == 23 || tr.classId == 199) && tr.attribute != 0u) {
                outPose.matFloatSamples.push_back({idx, tr.attribute, val});
                outPose.nodeAnimated[idx] = true;
            }
        }
    }

    if (ignoreStaticRootTransform && pkg.rootNodeIndex >= 0 &&
        static_cast<std::size_t>(pkg.rootNodeIndex) < n &&
        !outPose.nodeAnimated[static_cast<std::size_t>(pkg.rootNodeIndex)]) {
        // Unity runtime Instantiate(prefab, mountPos, mountRot) ignores scene-editor root transforms unless root is animated.
        const std::size_t r = static_cast<std::size_t>(pkg.rootNodeIndex);
        outPose.localPositions[r] = glm::vec3(0.0f);
        outPose.localRotations[r] = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    }

    auto update = [&](auto& self, std::int32_t idx, const glm::mat4& parentMat) -> void {
        const std::size_t u = static_cast<std::size_t>(idx);
        const glm::mat4 t = glm::translate(glm::mat4(1.0f), outPose.localPositions[u]);
        const glm::mat4 r = glm::mat4_cast(outPose.localRotations[u]);
        const glm::mat4 s = glm::scale(glm::mat4(1.0f), outPose.localScales[u]);
        outPose.worldMatrices[u] = parentMat * (t * r * s);
        for (std::int32_t child : pkg.nodes[u].childIndices) {
            self(self, child, outPose.worldMatrices[u]);
        }
    };

    if (pkg.rootNodeIndex >= 0 && static_cast<std::size_t>(pkg.rootNodeIndex) < n) {
        update(update, pkg.rootNodeIndex, rootParentWorld);
    } else {
        for (std::size_t i = 0; i < n; ++i) {
            if (pkg.nodes[i].parentIndex < 0) {
                update(update, static_cast<std::int32_t>(i), rootParentWorld);
            }
        }
    }
}

} // namespace ev

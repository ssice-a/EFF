#include "core/ParticleSimulator.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace ev {
namespace {

std::uint32_t hashString(const std::string& s) {
    std::uint32_t h = 2166136261u;
    for (unsigned char c : s) {
        h ^= c;
        h *= 16777619u;
    }
    return h;
}

std::uint32_t mixU32(std::uint32_t x) {
    x += 0x9E3779B9u;
    x = (x ^ (x >> 16)) * 0x85EBCA6Bu;
    x = (x ^ (x >> 13)) * 0xC2B2AE35u;
    return x ^ (x >> 16);
}

float rand01(std::uint32_t seed, std::uint32_t streamId) {
    const std::uint32_t v = mixU32(seed ^ mixU32(streamId * 0x45D9F3Bu + 1u));
    return static_cast<float>(v & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

glm::vec3 safeNormalize(glm::vec3 v, glm::vec3 fallback = glm::vec3(0.0f, 1.0f, 0.0f)) {
    const float len2 = glm::dot(v, v);
    if (len2 < 1e-10f) return fallback;
    return v / std::sqrt(len2);
}

glm::mat3 eulerDegToMat3(const glm::vec3& deg) {
    const glm::vec3 r = glm::radians(deg);
    const glm::mat4 m =
        glm::rotate(glm::mat4(1.0f), r.y, glm::vec3(0.0f, 1.0f, 0.0f)) *
        glm::rotate(glm::mat4(1.0f), r.x, glm::vec3(1.0f, 0.0f, 0.0f)) *
        glm::rotate(glm::mat4(1.0f), r.z, glm::vec3(0.0f, 0.0f, 1.0f));
    return glm::mat3(m);
}

glm::vec3 pseudoCurlNoise(glm::vec3 p, float freq, float scroll) {
    const glm::vec3 q = p * std::max(0.01f, freq) + glm::vec3(scroll, scroll * 0.7f, -scroll * 0.5f);
    return glm::vec3(
        std::sin(q.y * 1.7f + std::cos(q.z * 2.3f)),
        std::cos(q.z * 1.9f + std::sin(q.x * 2.1f)),
        std::sin(q.x * 2.3f - std::cos(q.y * 1.5f))
    );
}

struct TrailSample {
    glm::vec3 pos{0.0f};
    glm::vec3 rot{0.0f};
    float particleSize = 1.0f;
    glm::vec4 particleColor{1.0f};
    float particleNormAge = 0.0f;
    float spawnSimTime = 0.0f;
    float trailLifetime = 1.0f;
};

struct DeadTrailChain {
    std::vector<TrailSample> samples;
    float rColor = 0.5f;
    float rWidth = 0.5f;
};

struct LiveParticle {
    glm::vec3 pos{0.0f};
    glm::vec3 vel{0.0f};
    glm::vec3 prevEmitterWorldVel{0.0f};
    glm::vec3 startSize{1.0f};
    glm::vec3 startRot{0.0f};
    glm::vec3 rot{0.0f};
    glm::vec4 startColor{1.0f};
    float age = 0.0f;
    float lifetime = 1.0f;
    std::uint32_t seed = 0;
    float rSizeCurve = 0.5f;
    float rRotCurve = 0.5f;
    float rColorCurve = 0.5f;
    float rVelCurve = 0.5f;
    float rNoise = 0.5f;
    float rUvFrame = 0.5f;
    float rUvRow = 0.5f;
    float rCustom = 0.5f;
    float rTrail = 0.5f;
    bool trailActive = false;
    std::vector<TrailSample> trailSamples;
};

struct SubTriggerEvent {
    std::size_t targetNodeIndex = 0;
    float triggerVfxTime = 0.0f;
    glm::vec3 worldPos{0.0f};
    glm::vec3 worldVel{0.0f};
    glm::vec4 color{1.0f};
    glm::vec3 size3{1.0f};
    glm::vec3 rotRad{0.0f};
    int inheritProps = 0;
    std::uint32_t seed = 0;
};

void sampleShapeSpawn(
    const EffectPackage& pkg,
    const ParticleShapeModule& shape,
    std::uint32_t seed,
    glm::vec3& outLocalPos,
    glm::vec3& outLocalDir) {
    outLocalPos = glm::vec3(0.0f);
    outLocalDir = glm::vec3(0.0f, 0.0f, 1.0f);
    if (!shape.enabled) return;

    const float u1 = rand01(seed, 10u);
    const float u2 = rand01(seed, 11u);
    const float u3 = rand01(seed, 12u);

    switch (shape.type) {
    case 0: // Sphere
    case 2: // Hemisphere
    {
        const float phi = glm::radians(shape.arcDeg) * u1;
        float cosTheta = 2.0f * u2 - 1.0f;
        if (shape.type == 2) cosTheta = std::abs(cosTheta);
        const float sinTheta = std::sqrt(std::max(0.0f, 1.0f - cosTheta * cosTheta));
        const glm::vec3 dir(sinTheta * std::cos(phi), cosTheta, sinTheta * std::sin(phi));
        const float rMin = shape.radius * (1.0f - std::clamp(shape.radiusThickness, 0.0f, 1.0f));
        const float r = std::cbrt(rMin * rMin * rMin + u3 * (shape.radius * shape.radius * shape.radius - rMin * rMin * rMin));
        outLocalPos = dir * r;
        outLocalDir = dir;
        break;
    }
    case 4: // Cone (along +Z in Unity Shuriken)
    {
        const float ang = glm::radians(shape.arcDeg) * u1;
        const float rMin = shape.radius * (1.0f - std::clamp(shape.radiusThickness, 0.0f, 1.0f));
        const float rad = std::sqrt(rMin * rMin + u2 * (shape.radius * shape.radius - rMin * rMin));
        const glm::vec2 disk(std::cos(ang), std::sin(ang));
        const float halfCone = glm::radians(std::clamp(shape.angleDeg, 0.0f, 89.0f));
        const float radialFactor = (shape.radius > 1e-4f) ? (rad / shape.radius) : 0.0f;
        outLocalPos = glm::vec3(disk * rad, u3 * 0.01f);
        outLocalDir = safeNormalize(glm::vec3(disk * (std::tan(halfCone) * radialFactor), 1.0f));
        break;
    }
    case 5: // Box
    {
        outLocalPos = glm::vec3(u1 - 0.5f, u2 - 0.5f, u3 - 0.5f);
        outLocalDir = glm::vec3(0.0f, 0.0f, 1.0f);
        break;
    }
    case 6: // Mesh
    {
        if (!shape.meshIdentity.empty()) {
            if (auto mit = pkg.meshIndexById.find(shape.meshIdentity); mit != pkg.meshIndexById.end()) {
                const auto& mesh = pkg.meshes[mit->second];
                if (!mesh.vertices.empty()) {
                    const std::size_t idx = static_cast<std::size_t>(u1 * static_cast<float>(mesh.vertices.size())) % mesh.vertices.size();
                    outLocalPos = mesh.vertices[idx].pos;
                    outLocalDir = safeNormalize(glm::vec3(mesh.vertices[idx].normal), safeNormalize(outLocalPos));
                    break;
                }
            }
        }
        // Fallback if mesh wasn't inline-exported
        const float phi = glm::two_pi<float>() * u1;
        const float cosTheta = 2.0f * u2 - 1.0f;
        const float sinTheta = std::sqrt(std::max(0.0f, 1.0f - cosTheta * cosTheta));
        outLocalPos = glm::vec3(sinTheta * std::cos(phi), cosTheta, sinTheta * std::sin(phi)) * 0.5f;
        outLocalDir = safeNormalize(outLocalPos);
        break;
    }
    case 10: // Circle
    {
        const float ang = glm::radians(shape.arcDeg) * u1;
        const float rad = shape.radius * std::sqrt(u2);
        outLocalPos = glm::vec3(std::cos(ang) * rad, std::sin(ang) * rad, 0.0f);
        outLocalDir = safeNormalize(outLocalPos, glm::vec3(1.0f, 0.0f, 0.0f));
        break;
    }
    default: // Edge/fallback
        outLocalPos = glm::vec3((u1 - 0.5f) * 2.0f * shape.radius, 0.0f, 0.0f);
        outLocalDir = glm::vec3(0.0f, 1.0f, 0.0f);
        break;
    }

    if (shape.randomPositionAmount > 0.0f) {
        outLocalPos += glm::vec3(rand01(seed, 13u) - 0.5f, rand01(seed, 14u) - 0.5f, rand01(seed, 15u) - 0.5f) * (2.0f * shape.randomPositionAmount);
    }
    if (shape.sphericalDirectionAmount > 0.0f) {
        outLocalDir = safeNormalize(glm::mix(outLocalDir, safeNormalize(outLocalPos), shape.sphericalDirectionAmount));
    }
    if (shape.randomDirectionAmount > 0.0f) {
        const glm::vec3 rndDir = safeNormalize(glm::vec3(rand01(seed, 16u) - 0.5f, rand01(seed, 17u) - 0.5f, rand01(seed, 18u) - 0.5f));
        outLocalDir = safeNormalize(glm::mix(outLocalDir, rndDir, shape.randomDirectionAmount));
    }

    const glm::mat3 rot = eulerDegToMat3(shape.rotationDeg);
    outLocalPos = rot * (outLocalPos * shape.scale) + shape.position;
    outLocalDir = safeNormalize(rot * outLocalDir);
}

glm::vec4 computeUvRect(const ParticleUVModule& uv, float normAge, float ageSec, float speedMag, float rFrame, float rRow, float rFlipU, float rFlipV) {
    if (!uv.enabled || (uv.tilesX <= 1 && uv.tilesY <= 1)) {
        return {0.0f, 0.0f, 1.0f, 1.0f};
    }
    const int tx = std::max(1, uv.tilesX);
    const int ty = std::max(1, uv.tilesY);
    const int totalTiles = tx * ty;

    auto evalProgress = [&](int spanTiles) -> float {
        if (uv.timeMode == 2) {
            return (ageSec * std::max(0.0f, uv.fps)) / static_cast<float>(std::max(1, spanTiles));
        }
        if (uv.timeMode == 1) {
            return speedMag * uv.frameOverTime.evaluate(normAge, rFrame) * uv.cycles;
        }
        return uv.frameOverTime.evaluate(normAge, rFrame) * uv.cycles;
    };

    const float startF = uv.startFrame.evaluate(normAge, rFrame);
    int c = 0;
    int r = 0;
    if (uv.rowMode == 1) {
        float frame01 = 0.0f;
        if (uv.frameOverTime.minMaxState == 3 && uv.timeMode == 0) {
            frame01 = std::clamp(uv.frameOverTime.evaluate(normAge, rFrame), 0.0f, 0.9999f);
        } else {
            const float f = startF + evalProgress(tx);
            frame01 = f - std::floor(f);
        }
        const int row = (uv.rowIndex >= 0 && uv.rowIndex < ty)
            ? static_cast<int>(std::floor(rRow * static_cast<float>(ty))) % ty
            : static_cast<int>(std::floor(frame01 * static_cast<float>(ty))) % ty;
        const int col = static_cast<int>(std::floor(frame01 * static_cast<float>(tx))) % tx;
        const int tileIdx = std::clamp(row * tx + col, 0, totalTiles - 1);
        c = tileIdx % tx;
        r = tileIdx / tx;
    } else {
        const float f = startF + evalProgress(totalTiles);
        const float tProgress = f - std::floor(f);
        const int colIdx = static_cast<int>(std::floor(tProgress * static_cast<float>(totalTiles))) % totalTiles;
        c = colIdx % tx;
        r = colIdx / tx;
    }

    float uScale = 1.0f / static_cast<float>(tx);
    float vScale = 1.0f / static_cast<float>(ty);
    float uOff = static_cast<float>(c) * uScale;
    float vOff = static_cast<float>(ty - 1 - r) * vScale;
    if (uv.flipU > 0.0f && rFlipU < uv.flipU) {
        uOff += uScale;
        uScale = -uScale;
    }
    if (uv.flipV > 0.0f && rFlipV < uv.flipV) {
        vOff += vScale;
        vScale = -vScale;
    }
    return {uOff, vOff, uScale, vScale};
}

} // namespace

float AnimationCurve::evaluate(float t) const {
    if (keys.empty()) return 0.0f;
    if (keys.size() == 1 || t <= keys.front().time) return keys.front().value;
    if (t >= keys.back().time) return keys.back().value;

    for (std::size_t i = 0; i + 1 < keys.size(); ++i) {
        const auto& k0 = keys[i];
        const auto& k1 = keys[i + 1];
        if (t <= k1.time) {
            const float dt = k1.time - k0.time;
            if (dt <= 1e-6f) return k1.value;
            if (!std::isfinite(k0.outSlope) || !std::isfinite(k1.inSlope)) {
                return k0.value;
            }
            const float u = std::clamp((t - k0.time) / dt, 0.0f, 1.0f);
            const float u2 = u * u;
            const float u3 = u2 * u;
            const float h00 = 2.0f * u3 - 3.0f * u2 + 1.0f;
            const float h10 = u3 - 2.0f * u2 + u;
            const float h01 = -2.0f * u3 + 3.0f * u2;
            const float h11 = u3 - u2;
            return h00 * k0.value + h10 * (k0.outSlope * dt) + h01 * k1.value + h11 * (k1.inSlope * dt);
        }
    }
    return keys.back().value;
}

float MinMaxCurve::evaluate(float normalizedTime, float random01) const {
    const float t = std::clamp(normalizedTime, 0.0f, 1.0f);
    const float r = std::clamp(random01, 0.0f, 1.0f);
    switch (minMaxState) {
    case 0: // Constant
        return scalar;
    case 1: // Curve
        return maxCurve.keys.empty() ? scalar : maxCurve.evaluate(t) * scalar;
    case 2: // TwoCurves
    {
        const float mn = minCurve.keys.empty() ? minScalar : minCurve.evaluate(t) * minScalar;
        const float mx = maxCurve.keys.empty() ? scalar : maxCurve.evaluate(t) * scalar;
        return glm::mix(mn, mx, r);
    }
    case 3: // TwoConstants
        return glm::mix(minScalar, scalar, r);
    default:
        return scalar;
    }
}

glm::vec4 Gradient::evaluate(float t) const {
    const float nt = std::clamp(t, 0.0f, 1.0f);
    glm::vec3 rgb(1.0f);
    if (!colorKeys.empty()) {
        if (colorKeys.size() == 1 || nt <= colorKeys.front().time) {
            rgb = colorKeys.front().color;
        } else if (nt >= colorKeys.back().time) {
            rgb = colorKeys.back().color;
        } else {
            for (std::size_t i = 0; i + 1 < colorKeys.size(); ++i) {
                const auto& c0 = colorKeys[i];
                const auto& c1 = colorKeys[i + 1];
                if (nt <= c1.time) {
                    if (mode == 1) {
                        rgb = c1.color;
                    } else {
                        const float span = std::max(1e-5f, c1.time - c0.time);
                        rgb = glm::mix(c0.color, c1.color, (nt - c0.time) / span);
                    }
                    break;
                }
            }
        }
    }

    float a = 1.0f;
    if (!alphaKeys.empty()) {
        if (alphaKeys.size() == 1 || nt <= alphaKeys.front().time) {
            a = alphaKeys.front().alpha;
        } else if (nt >= alphaKeys.back().time) {
            a = alphaKeys.back().alpha;
        } else {
            for (std::size_t i = 0; i + 1 < alphaKeys.size(); ++i) {
                const auto& a0 = alphaKeys[i];
                const auto& a1 = alphaKeys[i + 1];
                if (nt <= a1.time) {
                    if (mode == 1) {
                        a = a1.alpha;
                    } else {
                        const float span = std::max(1e-5f, a1.time - a0.time);
                        a = glm::mix(a0.alpha, a1.alpha, (nt - a0.time) / span);
                    }
                    break;
                }
            }
        }
    }
    return glm::vec4(rgb, a);
}

glm::vec4 MinMaxGradient::evaluate(float normalizedTime, float random01) const {
    const float t = std::clamp(normalizedTime, 0.0f, 1.0f);
    const float r = std::clamp(random01, 0.0f, 1.0f);
    switch (minMaxState) {
    case 0:
        return maxColor;
    case 1:
        return maxGradient.evaluate(t);
    case 2:
        return glm::mix(minColor, maxColor, r);
    case 3:
        return glm::mix(minGradient.evaluate(t), maxGradient.evaluate(t), r);
    case 4:
        return maxGradient.evaluate(r);
    default:
        return maxColor;
    }
}

namespace sim_helpers {

inline void decomposeScaleRot(const glm::mat4& m, glm::vec3& outScale, glm::mat3& outRot) {
    outScale = glm::vec3(
        std::max(1e-5f, glm::length(glm::vec3(m[0]))),
        std::max(1e-5f, glm::length(glm::vec3(m[1]))),
        std::max(1e-5f, glm::length(glm::vec3(m[2])))
    );
    outRot = glm::mat3(
        glm::vec3(m[0]) / outScale.x,
        glm::vec3(m[1]) / outScale.y,
        glm::vec3(m[2]) / outScale.z
    );
}

inline glm::vec3 evalSizeMultiplier(const ParticleSystemData& ps, float nt, float speedMag, float rCurve) {
    glm::vec3 mult(1.0f);
    if (ps.sizeOverLifetime.enabled) {
        const float sx = ps.sizeOverLifetime.x.evaluate(nt, rCurve);
        mult.x *= sx;
        mult.y *= ps.sizeOverLifetime.separateAxes ? ps.sizeOverLifetime.y.evaluate(nt, rCurve) : sx;
        mult.z *= ps.sizeOverLifetime.separateAxes ? ps.sizeOverLifetime.z.evaluate(nt, rCurve) : sx;
    }
    if (ps.sizeBySpeed.enabled) {
        const float span = std::max(1e-4f, ps.sizeBySpeed.range.y - ps.sizeBySpeed.range.x);
        const float sn = std::clamp((speedMag - ps.sizeBySpeed.range.x) / span, 0.0f, 1.0f);
        const float sx = ps.sizeBySpeed.x.evaluate(sn, rCurve);
        mult.x *= sx;
        mult.y *= ps.sizeBySpeed.separateAxes ? ps.sizeBySpeed.y.evaluate(sn, rCurve) : sx;
        mult.z *= ps.sizeBySpeed.separateAxes ? ps.sizeBySpeed.z.evaluate(sn, rCurve) : sx;
    }
    return mult;
}

inline glm::vec4 evalColorMultiplier(const ParticleSystemData& ps, float nt, float speedMag, float rCurve) {
    glm::vec4 col(1.0f);
    if (ps.colorOverLifetimeEnabled) {
        col *= ps.colorOverLifetime.evaluate(nt, rCurve);
    }
    if (ps.colorBySpeed.enabled) {
        const float span = std::max(1e-4f, ps.colorBySpeed.range.y - ps.colorBySpeed.range.x);
        const float sn = std::clamp((speedMag - ps.colorBySpeed.range.x) / span, 0.0f, 1.0f);
        col *= ps.colorBySpeed.gradient.evaluate(sn, rCurve);
    }
    return col;
}

inline float wrapPositiveCycle(float t, float cycleDur) {
    const float m = std::fmod(t, cycleDur);
    return (m < 0.0f) ? (m + cycleDur) : m;
}

void simulateInstance(
    const EffectPackage& pkg,
    std::size_t ni,
    float timelineSeconds,
    const ParticleSimulator::NodePoseSampleFn& sampleNodeAt,
    float instanceDelayOffset,
    const glm::vec3* overrideOriginWorld,
    const SubTriggerEvent* inheritedSubTrigger,
    bool forceSingleInheritedParticle,
    ParticleSimulator::EmitterOutput& inOutEmitter,
    std::vector<SubTriggerEvent>& outSubTriggers) {
    const auto& node = pkg.nodes[ni];
    const auto& ps = node.particleSystem;

    const float speedMul = std::max(0.01f, ps.simulationSpeed);
    const float logicDelay = (pkg.applyLogicDelay && pkg.effectSetting.present) ? pkg.effectSetting.delay : 0.0f;
    const float effectiveDelay = ps.startDelay + logicDelay + instanceDelayOffset;
    const float rawTime = (timelineSeconds - effectiveDelay) * speedMul;
    if (rawTime < 0.0f) return;

    const float cycleDur = std::max(0.05f, ps.lengthInSec);
    float simStart = (ps.prewarm && ps.looping && !inheritedSubTrigger) ? -cycleDur : 0.0f;
    float simEnd = rawTime;
    if (rawTime - simStart > 30.0f) {
        if (ps.looping && !inheritedSubTrigger && !ps.subModule.enabled) {
            const float keepWindow = std::max(cycleDur * 2.0f, std::max(1.0f, ps.startLifetime) + cycleDur);
            const float targetStart = std::max(0.0f, rawTime - keepWindow);
            simStart = std::floor(targetStart / cycleDur) * cycleDur;
        } else {
            simEnd = simStart + 30.0f;
        }
    }

    constexpr float kDt = 1.0f / 60.0f;
    std::uint32_t baseSeed = ps.randomSeed != 0 ? ps.randomSeed : hashString(node.identity);
    if (inheritedSubTrigger) baseSeed ^= inheritedSubTrigger->seed;
    const bool isWorldSpace = ps.moveWithTransform;

    const ParticleSimulator::NodePoseSample endSample = sampleNodeAt
        ? sampleNodeAt(ni, std::max(0.0f, timelineSeconds - logicDelay))
        : ParticleSimulator::NodePoseSample{node.worldMatrix, node.localScale, node.activeSelf, -1.0f};
    const glm::mat4 endWorldM = endSample.worldMatrix;
    glm::vec3 endWorldScale(1.0f);
    glm::mat3 endWorldRot(1.0f);
    decomposeScaleRot(endWorldM, endWorldScale, endWorldRot);

    glm::mat4 stepWorldM = endWorldM;
    glm::vec3 stepWorldScale = endWorldScale;
    glm::mat3 stepWorldRot = endWorldRot;
    glm::vec3 prevStepPos = overrideOriginWorld ? *overrideOriginWorld : glm::vec3(stepWorldM[3]);
    bool hasPrevStepPos = false;

    std::vector<LiveParticle> live;
    live.reserve(std::min<std::size_t>(static_cast<std::size_t>(ps.maxNumParticles), 256));
    std::vector<DeadTrailChain> deadTrailChains;
    float emitAccum = 0.0f;
    float distAccum = 0.0f;
    std::uint32_t spawnCounter = 0;

    auto recordSubTriggers = [&](const LiveParticle& p, int triggerType, float eventSimT,
                                 const glm::vec3& curEmitterPos, const glm::mat3& curRot,
                                 const glm::vec3& curScale) {
        if (!ps.subModule.enabled) return;
        const float eventVfxTime = effectiveDelay + eventSimT / speedMul;
        const float nt = std::clamp(p.age / std::max(0.05f, p.lifetime), 0.0f, 1.0f);
        const glm::vec3 wPos = isWorldSpace
            ? p.pos
            : (curEmitterPos + curRot * (p.pos * ((ps.scalingMode == 0) ? curScale : glm::vec3(1.0f))));
        const glm::vec3 wVel = isWorldSpace ? p.vel : (curRot * p.vel);
        const glm::vec3 curSize = p.startSize * evalSizeMultiplier(ps, nt, glm::length(wVel), p.rSizeCurve);
        const glm::vec4 curColor = p.startColor * evalColorMultiplier(ps, nt, glm::length(wVel), p.rColorCurve);
        for (std::size_t si = 0; si < ps.subModule.subEmitters.size(); ++si) {
            const auto& se = ps.subModule.subEmitters[si];
            if (se.type != triggerType || se.targetNodeIndex < 0) continue;
            if (static_cast<std::size_t>(se.targetNodeIndex) >= pkg.nodes.size() || se.targetNodeIndex == static_cast<std::int32_t>(ni)) continue;
            const auto& targetNode = pkg.nodes[static_cast<std::size_t>(se.targetNodeIndex)];
            if (!targetNode.hasParticleSystem || !targetNode.particleSystem.enabled) continue;
            if (targetNode.deletedInEdit || !targetNode.visible) continue;
            const std::uint32_t seSeed = mixU32(p.seed ^ static_cast<std::uint32_t>((triggerType + 1) * 7919 + si * 101));
            if (rand01(seSeed, 0u) <= se.emitProbability) {
                SubTriggerEvent ev;
                ev.targetNodeIndex = static_cast<std::size_t>(se.targetNodeIndex);
                ev.triggerVfxTime = eventVfxTime;
                ev.worldPos = wPos;
                ev.worldVel = wVel;
                ev.color = curColor;
                ev.size3 = curSize;
                ev.rotRad = p.rot;
                ev.inheritProps = se.properties;
                ev.seed = seSeed;
                outSubTriggers.push_back(ev);
            }
        }
    };

    auto spawnOne = [&](float initialAge, float simTimeNow, const glm::vec3& stepEmitterWorldVel) {
        if (static_cast<int>(live.size()) >= ps.maxNumParticles) return;
        const std::uint32_t pSeed = mixU32(baseSeed ^ (++spawnCounter * 0x9E3779B9u));

        LiveParticle p;
        p.seed = pSeed;
        p.lifetime = std::max(0.05f, ps.startLifetimeCurve.evaluate(0.0f, rand01(pSeed, 1u)));
        if (initialAge >= p.lifetime) return;
        p.age = initialAge;

        glm::vec3 localPos{0.0f};
        glm::vec3 localDir{0.0f, 0.0f, 1.0f};
        sampleShapeSpawn(pkg, ps.shape, pSeed, localPos, localDir);

        const float spd = ps.startSpeedCurve.evaluate(0.0f, rand01(pSeed, 2u));
        const glm::vec3 originW = overrideOriginWorld ? *overrideOriginWorld : glm::vec3(stepWorldM[3]);
        if (isWorldSpace) {
            const glm::vec3 scaledLocalPos = (ps.scalingMode == 2) ? (localPos * stepWorldScale) : localPos;
            p.pos = originW + stepWorldRot * scaledLocalPos;
            p.vel = safeNormalize(stepWorldRot * localDir, glm::vec3(0.0f, 1.0f, 0.0f)) * spd;
        } else {
            p.pos = (ps.scalingMode == 2) ? (localPos * stepWorldScale) : localPos;
            p.vel = safeNormalize(localDir, glm::vec3(0.0f, 0.0f, 1.0f)) * spd;
        }

        const float rVel = rand01(pSeed, 23u);
        if (ps.inheritVelocity.enabled) {
            const float ivScale = ps.inheritVelocity.curve.evaluate(0.0f, rVel);
            const glm::vec3 addVel = isWorldSpace
                ? (stepEmitterWorldVel * ivScale)
                : (glm::transpose(stepWorldRot) * (stepEmitterWorldVel * ivScale));
            p.vel += addVel;
        }
        p.prevEmitterWorldVel = stepEmitterWorldVel;

        const float szX = ps.startSizeCurve.evaluate(0.0f, rand01(pSeed, 3u));
        const float szY = ps.size3D ? ps.startSizeYCurve.evaluate(0.0f, rand01(pSeed, 4u)) : szX;
        const float szZ = ps.size3D ? ps.startSizeZCurve.evaluate(0.0f, rand01(pSeed, 5u)) : szX;
        p.startSize = glm::vec3(szX, szY, szZ);

        const float rotZ = ps.startRotationZCurve.evaluate(0.0f, rand01(pSeed, 6u));
        const float rotX = ps.rotation3D ? ps.startRotationXCurve.evaluate(0.0f, rand01(pSeed, 7u)) : 0.0f;
        const float rotY = ps.rotation3D ? ps.startRotationYCurve.evaluate(0.0f, rand01(pSeed, 8u)) : 0.0f;
        p.startRot = glm::vec3(rotX, rotY, rotZ);
        p.rot = p.startRot;

        p.startColor = ps.startColorGradient.evaluate(0.0f, rand01(pSeed, 9u));
        if (inheritedSubTrigger) {
            if (inheritedSubTrigger->inheritProps & 1) p.startColor *= inheritedSubTrigger->color;
            if (inheritedSubTrigger->inheritProps & 2) p.startSize *= inheritedSubTrigger->size3;
            if (inheritedSubTrigger->inheritProps & 4) {
                p.startRot += inheritedSubTrigger->rotRad;
                p.rot = p.startRot;
            }
        }

        p.rSizeCurve = rand01(pSeed, 20u);
        p.rRotCurve = rand01(pSeed, 21u);
        p.rColorCurve = rand01(pSeed, 22u);
        p.rVelCurve = rVel;
        p.rNoise = rand01(pSeed, 24u);
        p.rUvFrame = rand01(pSeed, 25u);
        p.rUvRow = rand01(pSeed, 26u);
        p.rCustom = rand01(pSeed, 27u);
        p.rTrail = rand01(pSeed, 28u);

        if (ps.trail.enabled && ps.trail.mode == 0 && rand01(pSeed, 29u) <= ps.trail.ratio) {
            p.trailActive = true;
            float baseTrailLife = std::max(0.05f, ps.trail.lifetime.evaluate(0.0f, p.rTrail));
            if (ps.trail.sizeAffectsLifetime) baseTrailLife *= std::max(0.1f, szX);
            TrailSample s0;
            s0.pos = p.pos;
            s0.rot = p.rot;
            s0.particleSize = szX;
            s0.particleColor = p.startColor;
            s0.particleNormAge = 0.0f;
            s0.spawnSimTime = simTimeNow - initialAge;
            s0.trailLifetime = baseTrailLife;
            p.trailSamples.push_back(s0);
        }

        live.push_back(p);
        recordSubTriggers(live.back(), /*Birth=*/0, simTimeNow, originW, stepWorldRot, stepWorldScale);
    };

    float curT = simStart;
    bool didSingleInherited = false;
    const int totalSteps = static_cast<int>(std::ceil((simEnd - simStart) / kDt));
    for (int step = 0; step <= totalSteps; ++step) {
        ParticleSimulator::NodePoseSample stepPose{endWorldM, node.localScale, true, -1.0f};
        if (sampleNodeAt) {
            const float animTimeAtStep = std::max(0.0f, (effectiveDelay - logicDelay) + curT / speedMul);
            stepPose = sampleNodeAt(ni, animTimeAtStep);
            if (!overrideOriginWorld) {
                stepWorldM = stepPose.worldMatrix;
                decomposeScaleRot(stepWorldM, stepWorldScale, stepWorldRot);
            }
        }

        const float nextT = std::min(simEnd, simStart + static_cast<float>(step + 1) * kDt);
        const float dt = std::max(0.0f, nextT - curT);
        const glm::vec3 curStepPos = overrideOriginWorld ? *overrideOriginWorld : glm::vec3(stepWorldM[3]);
        glm::vec3 stepEmitterWorldVel(0.0f);
        float stepDistMoved = 0.0f;
        if (hasPrevStepPos && dt > 1e-5f) {
            const glm::vec3 deltaPos = curStepPos - prevStepPos;
            stepDistMoved = glm::length(deltaPos);
            stepEmitterWorldVel = deltaPos / dt;
        } else if (inheritedSubTrigger) {
            stepEmitterWorldVel = inheritedSubTrigger->worldVel;
        }
        prevStepPos = curStepPos;
        hasPrevStepPos = true;

        if (dt > 0.0f) {
            const glm::mat3 spaceRot = isWorldSpace ? stepWorldRot : glm::mat3(1.0f);
            const glm::mat3 worldSpaceToSimRot = isWorldSpace ? glm::mat3(1.0f) : glm::transpose(stepWorldRot);
            const float minDist = std::max(0.01f, ps.trail.minVertexDistance);
            const float minDist2 = minDist * minDist;

            for (auto& lp : live) {
                const float nt = std::clamp(lp.age / lp.lifetime, 0.0f, 1.0f);
                if (ps.inheritVelocity.enabled && ps.inheritVelocity.mode == 1) {
                    const float ivScale = ps.inheritVelocity.curve.evaluate(nt, lp.rVelCurve);
                    const glm::vec3 deltaVelW = (stepEmitterWorldVel - lp.prevEmitterWorldVel) * ivScale;
                    lp.vel += isWorldSpace ? deltaVelW : (worldSpaceToSimRot * deltaVelW);
                    lp.prevEmitterWorldVel = stepEmitterWorldVel;
                }
                glm::vec3 stepVel = lp.vel;
                if (ps.velocityOverLifetime.enabled) {
                    const glm::vec3 vMod(
                        ps.velocityOverLifetime.x.evaluate(nt, lp.rVelCurve),
                        ps.velocityOverLifetime.y.evaluate(nt, lp.rVelCurve),
                        ps.velocityOverLifetime.z.evaluate(nt, lp.rVelCurve)
                    );
                    stepVel += ps.velocityOverLifetime.inWorldSpace ? (worldSpaceToSimRot * vMod) : (spaceRot * vMod);
                }
                if (ps.forceOverLifetime.enabled) {
                    const glm::vec3 fMod(
                        ps.forceOverLifetime.x.evaluate(nt, lp.rVelCurve),
                        ps.forceOverLifetime.y.evaluate(nt, lp.rVelCurve),
                        ps.forceOverLifetime.z.evaluate(nt, lp.rVelCurve)
                    );
                    lp.vel += (ps.forceOverLifetime.inWorldSpace ? (worldSpaceToSimRot * fMod) : (spaceRot * fMod)) * dt;
                }
                const float grav = ps.gravityModifierCurve.evaluate(nt, lp.rVelCurve);
                if (std::abs(grav) > 1e-5f) {
                    const glm::vec3 gVec(0.0f, -9.81f * grav * dt, 0.0f);
                    lp.vel += worldSpaceToSimRot * gVec;
                }
                if (ps.noise.enabled) {
                    const float str = ps.noise.strength.evaluate(nt, lp.rNoise);
                    const float scr = ps.noise.scrollSpeed.evaluate(nt, lp.rNoise) * (curT + dt);
                    stepVel += pseudoCurlNoise(lp.pos, ps.noise.frequency, scr) * str;
                }
                if (ps.clampVelocity.enabled) {
                    const float limit = std::max(0.0f, ps.clampVelocity.magnitude.evaluate(nt, lp.rVelCurve));
                    const float speedNow = glm::length(stepVel);
                    if (speedNow > limit && speedNow > 1e-5f) {
                        const float excess = speedNow - limit;
                        const float damped = speedNow - excess * std::clamp(ps.clampVelocity.dampen, 0.0f, 1.0f);
                        stepVel = stepVel * (damped / speedNow);
                        lp.vel = stepVel;
                    }
                }
                lp.pos += stepVel * dt;
                if (ps.rotationOverLifetime.enabled) {
                    lp.rot.z += ps.rotationOverLifetime.z.evaluate(nt, lp.rRotCurve) * dt;
                    if (ps.rotationOverLifetime.separateAxes) {
                        lp.rot.x += ps.rotationOverLifetime.x.evaluate(nt, lp.rRotCurve) * dt;
                        lp.rot.y += ps.rotationOverLifetime.y.evaluate(nt, lp.rRotCurve) * dt;
                    }
                }
                if (ps.rotationBySpeed.enabled) {
                    const float span = std::max(1e-4f, ps.rotationBySpeed.range.y - ps.rotationBySpeed.range.x);
                    const float sn = std::clamp((glm::length(stepVel) - ps.rotationBySpeed.range.x) / span, 0.0f, 1.0f);
                    lp.rot.z += ps.rotationBySpeed.z.evaluate(sn, lp.rRotCurve) * dt;
                    if (ps.rotationBySpeed.separateAxes) {
                        lp.rot.x += ps.rotationBySpeed.x.evaluate(sn, lp.rRotCurve) * dt;
                        lp.rot.y += ps.rotationBySpeed.y.evaluate(sn, lp.rRotCurve) * dt;
                    }
                }
                lp.age += dt;

                if (lp.trailActive && lp.age < lp.lifetime) {
                    const glm::vec3 d = lp.trailSamples.empty() ? glm::vec3(1e5f) : (lp.pos - lp.trailSamples.back().pos);
                    if (glm::dot(d, d) >= minDist2) {
                        const float ntNew = std::clamp(lp.age / lp.lifetime, 0.0f, 1.0f);
                        const glm::vec3 szM = evalSizeMultiplier(ps, ntNew, glm::length(stepVel), lp.rSizeCurve);
                        const float sz = lp.startSize.x * szM.x;
                        float baseTrailLife = std::max(0.05f, ps.trail.lifetime.evaluate(ntNew, lp.rTrail));
                        if (ps.trail.sizeAffectsLifetime) baseTrailLife *= std::max(0.1f, sz);
                        TrailSample s;
                        s.pos = lp.pos;
                        s.rot = lp.rot;
                        s.particleSize = sz;
                        s.particleColor = lp.startColor * evalColorMultiplier(ps, ntNew, glm::length(stepVel), lp.rColorCurve);
                        s.particleNormAge = ntNew;
                        s.spawnSimTime = nextT;
                        s.trailLifetime = baseTrailLife;
                        lp.trailSamples.push_back(s);
                    }
                }
            }

            live.erase(
                std::remove_if(live.begin(), live.end(), [&](const LiveParticle& p) {
                    if (p.age < p.lifetime) return false;
                    recordSubTriggers(p, /*Death=*/2, nextT, curStepPos, stepWorldRot, stepWorldScale);
                    if (p.trailActive && !ps.trail.dieWithParticles && !p.trailSamples.empty()) {
                        DeadTrailChain chain;
                        chain.samples = p.trailSamples;
                        chain.rColor = p.rColorCurve;
                        chain.rWidth = p.rTrail;
                        deadTrailChains.push_back(std::move(chain));
                    }
                    return true;
                }),
                live.end()
            );
        }

        const float localCycleTime = ps.looping ? wrapPositiveCycle(curT, cycleDur) : curT;
        const bool emitting = ps.emissionEnabled && stepPose.active && (ps.looping || (curT >= 0.0f && curT <= cycleDur));
        if (emitting) {
            const float cycleNorm = std::clamp(localCycleTime / cycleDur, 0.0f, 1.0f);
            if (dt > 0.0f) {
                const float rate = (stepPose.emissionRateOverride >= 0.0f)
                    ? stepPose.emissionRateOverride
                    : std::max(0.0f, ps.rateOverTimeCurve.evaluate(cycleNorm, rand01(baseSeed, 100u)));
                emitAccum += rate * dt;
                while (emitAccum >= 1.0f) {
                    emitAccum -= 1.0f;
                    spawnOne(dt * 0.5f, curT, stepEmitterWorldVel);
                }
                const float distRate = std::max(0.0f, ps.rateOverDistanceCurve.evaluate(cycleNorm, rand01(baseSeed, 101u)));
                if (distRate > 1e-4f && stepDistMoved > 1e-5f) {
                    distAccum += distRate * stepDistMoved;
                    while (distAccum >= 1.0f) {
                        distAccum -= 1.0f;
                        spawnOne(dt * 0.5f, curT, stepEmitterWorldVel);
                    }
                }
            }

            const float prevLocal = ps.looping ? wrapPositiveCycle(curT - dt, cycleDur) : (curT - dt);
            const bool wrapped = ps.looping && (localCycleTime < prevLocal);
            for (std::size_t bi = 0; bi < ps.bursts.size(); ++bi) {
                const auto& b = ps.bursts[bi];
                const int maxCycles = b.cycleCount <= 0 ? 1000 : b.cycleCount;
                for (int rep = 0; rep < maxCycles; ++rep) {
                    const float bTime = b.time + static_cast<float>(rep) * std::max(0.001f, b.repeatInterval);
                    if (bTime > cycleDur) break;
                    const bool hit = wrapped
                        ? (bTime >= 0.0f && bTime <= localCycleTime) || (bTime > prevLocal && bTime <= cycleDur)
                        : ((step == 0 && bTime == 0.0f) || (dt > 0.0f && bTime > prevLocal && bTime <= localCycleTime));
                    if (hit) {
                        const std::uint32_t bSeed = mixU32(baseSeed ^ static_cast<std::uint32_t>(bi * 97 + rep * 13 + step));
                        if (rand01(bSeed, 1u) <= b.probability) {
                            const int cnt = std::max(0, static_cast<int>(std::round(b.count.evaluate(cycleNorm, rand01(bSeed, 2u)))));
                            for (int k = 0; k < cnt; ++k) spawnOne(0.0f, curT, stepEmitterWorldVel);
                        }
                    }
                }
            }
        } else if (forceSingleInheritedParticle && !didSingleInherited && curT >= 0.0f) {
            didSingleInherited = true;
            spawnOne(0.0f, curT, stepEmitterWorldVel);
        }
        curT = nextT;
    }

    const glm::vec3 nodeScale = (ps.scalingMode == 0) ? endWorldScale :
                                (ps.scalingMode == 1) ? glm::abs(endSample.localScale) : glm::vec3(1.0f);
    const glm::vec3 posScale = (ps.scalingMode == 0) ? endWorldScale : glm::vec3(1.0f);
    const glm::vec3 endOriginW = overrideOriginWorld ? *overrideOriginWorld : glm::vec3(endWorldM[3]);
    auto toWorldPos = [&](const glm::vec3& simPos, bool trailWorldFlag) -> glm::vec3 {
        if (isWorldSpace || trailWorldFlag) return simPos;
        return endOriginW + endWorldRot * (simPos * posScale);
    };

    auto appendRibbonFromSamples = [&](const std::vector<TrailSample>& samples, float rWidth, float rColor, float parentNt, bool applyLifeColor) {
        SimulatedTrailRibbon ribbon;
        ribbon.textureMode = ps.trail.textureMode;
        ribbon.worldSpace = true;
        for (const auto& s : samples) {
            const float sAge = simEnd - s.spawnSimTime;
            if (sAge > s.trailLifetime) continue;
            SimulatedTrailPoint tp;
            tp.position = toWorldPos(s.pos, false);
            tp.age = std::max(0.0f, sAge);
            tp.lifetime = s.trailLifetime;
            tp.width = s.particleSize;
            tp.color = s.particleColor;
            ribbon.points.push_back(tp);
        }
        const std::size_t m = ribbon.points.size();
        if (m < 2) return;
        for (std::size_t idx = 0; idx < m; ++idx) {
            const float u = static_cast<float>(idx) / static_cast<float>(m - 1);
            float w = ps.trail.widthOverTrail.evaluate(1.0f - u, rWidth);
            if (ps.trail.sizeAffectsWidth) w *= std::max(0.05f, ribbon.points[idx].width);
            ribbon.points[idx].width = std::max(0.002f, w);
            glm::vec4 col = ps.trail.inheritParticleColor ? ribbon.points[idx].color : glm::vec4(1.0f);
            if (applyLifeColor) col *= ps.trail.colorOverLifetime.evaluate(parentNt, rColor);
            col *= ps.trail.colorOverTrail.evaluate(1.0f - u, rWidth);
            ribbon.points[idx].color = col;
            if (idx > 0) ribbon.totalLength += glm::length(ribbon.points[idx].position - ribbon.points[idx - 1].position);
        }
        inOutEmitter.trailRibbons.push_back(std::move(ribbon));
    };

    inOutEmitter.particles.reserve(inOutEmitter.particles.size() + live.size());
    for (const auto& lp : live) {
        const float nt = std::clamp(lp.age / lp.lifetime, 0.0f, 1.0f);
        SimulatedParticle sp;
        if (isWorldSpace) {
            sp.position = lp.pos;
            sp.velocity = lp.vel;
        } else {
            sp.position = endOriginW + endWorldRot * (lp.pos * posScale);
            sp.velocity = endWorldRot * lp.vel;
        }
        const float speedMag = glm::length(sp.velocity);
        sp.size3 = lp.startSize * nodeScale * evalSizeMultiplier(ps, nt, speedMag, lp.rSizeCurve);
        sp.rotationRad = lp.rot;
        sp.emitterWorldRot = glm::normalize(glm::quat_cast(glm::mat4(endWorldRot)));
        sp.color = lp.startColor * evalColorMultiplier(ps, nt, speedMag, lp.rColorCurve);
        sp.uvRect = computeUvRect(ps.textureSheet, nt, lp.age, speedMag, lp.rUvFrame, lp.rUvRow, rand01(lp.seed, 30u), rand01(lp.seed, 31u));
        if (ps.customData.enabled) {
            if (ps.customData.mode0 == 1) {
                sp.custom1 = glm::vec4(
                    ps.customData.vector0[0].evaluate(nt, lp.rCustom),
                    ps.customData.vector0[1].evaluate(nt, lp.rCustom),
                    ps.customData.vector0[2].evaluate(nt, lp.rCustom),
                    ps.customData.vector0[3].evaluate(nt, lp.rCustom)
                );
            } else if (ps.customData.mode0 == 2) {
                sp.custom1 = ps.customData.color0.evaluate(nt, lp.rCustom);
            }
            if (ps.customData.mode1 == 1) {
                sp.custom2 = glm::vec4(
                    ps.customData.vector1[0].evaluate(nt, lp.rCustom),
                    ps.customData.vector1[1].evaluate(nt, lp.rCustom),
                    ps.customData.vector1[2].evaluate(nt, lp.rCustom),
                    ps.customData.vector1[3].evaluate(nt, lp.rCustom)
                );
            } else if (ps.customData.mode1 == 2) {
                sp.custom2 = ps.customData.color1.evaluate(nt, lp.rCustom);
            }
        }
        sp.particleSeed = lp.seed;
        sp.age = lp.age;
        sp.lifetime = lp.lifetime;
        sp.normalizedAge = nt;
        inOutEmitter.particles.push_back(sp);

        if (ps.trail.enabled && ps.trail.mode == 0 && lp.trailActive) {
            std::vector<TrailSample> samples = lp.trailSamples;
            TrailSample head;
            head.pos = lp.pos;
            head.particleSize = sp.size3.x;
            head.particleColor = sp.color;
            head.particleNormAge = nt;
            head.spawnSimTime = simEnd;
            head.trailLifetime = std::max(0.05f, ps.trail.lifetime.evaluate(nt, lp.rTrail));
            if (samples.empty() || glm::length(head.pos - samples.back().pos) > 1e-4f) {
                samples.push_back(head);
            }
            if (samples.size() >= 2) {
                appendRibbonFromSamples(samples, lp.rTrail, lp.rColorCurve, nt, true);
                if (!inOutEmitter.trailRibbons.empty()) {
                    inOutEmitter.trailRibbons.back().custom1 = sp.custom1;
                    inOutEmitter.trailRibbons.back().custom2 = sp.custom2;
                }
            }
        }
    }

    if (ps.trail.enabled && ps.trail.mode == 0 && !deadTrailChains.empty()) {
        for (const auto& chain : deadTrailChains) {
            appendRibbonFromSamples(chain.samples, chain.rWidth, chain.rColor, 1.0f, false);
        }
    }

    if (ps.trail.enabled && ps.trail.mode == 1 && live.size() >= 2 &&
        (!inheritedSubTrigger || ps.trail.splitSubEmitterRibbons)) {
        const std::size_t rc = static_cast<std::size_t>(std::max(1, ps.trail.ribbonCount));
        for (std::size_t rIdx = 0; rIdx < rc; ++rIdx) {
            SimulatedTrailRibbon ribbon;
            ribbon.textureMode = ps.trail.textureMode;
            ribbon.worldSpace = ps.trail.worldSpace;
            std::vector<std::size_t> indices;
            for (std::size_t k = rIdx; k < live.size(); k += rc) indices.push_back(k);
            if (indices.size() < 2) continue;
            // Oldest particles first -> newest head last
            std::stable_sort(indices.begin(), indices.end(), [&](std::size_t a, std::size_t b) {
                return live[a].age > live[b].age;
            });
            for (std::size_t idx = 0; idx < indices.size(); ++idx) {
                const auto& lp = live[indices[idx]];
                const float nt = std::clamp(lp.age / lp.lifetime, 0.0f, 1.0f);
                const glm::vec3 wPos = toWorldPos(lp.pos, false);
                const float u = static_cast<float>(idx) / static_cast<float>(indices.size() - 1);
                const glm::vec3 pSize = lp.startSize * nodeScale * evalSizeMultiplier(ps, nt, glm::length(lp.vel), lp.rSizeCurve);
                SimulatedTrailPoint tp;
                tp.position = wPos;
                tp.age = lp.age;
                tp.lifetime = lp.lifetime;
                float w = ps.trail.widthOverTrail.evaluate(1.0f - u, lp.rTrail);
                if (ps.trail.sizeAffectsWidth) w *= std::max(0.05f, pSize.x);
                tp.width = std::max(0.002f, w);
                glm::vec4 col(1.0f);
                if (ps.trail.inheritParticleColor) {
                    col *= lp.startColor * evalColorMultiplier(ps, nt, glm::length(lp.vel), lp.rColorCurve);
                }
                col *= ps.trail.colorOverLifetime.evaluate(nt, lp.rColorCurve);
                col *= ps.trail.colorOverTrail.evaluate(1.0f - u, lp.rTrail);
                tp.color = col;
                ribbon.points.push_back(tp);
                if (idx > 0) ribbon.totalLength += glm::length(ribbon.points[idx].position - ribbon.points[idx - 1].position);
            }
            inOutEmitter.trailRibbons.push_back(std::move(ribbon));
        }
    }
}

inline void buildMergedRibbonTrails(const ParticleSystemData& ps, ParticleSimulator::EmitterOutput& out) {
    if (!ps.trail.enabled || ps.trail.mode != 1 || ps.trail.splitSubEmitterRibbons) return;
    if (!out.trailRibbons.empty() || out.particles.size() < 2) return;
    const std::size_t rc = static_cast<std::size_t>(std::max(1, ps.trail.ribbonCount));
    for (std::size_t rIdx = 0; rIdx < rc; ++rIdx) {
        SimulatedTrailRibbon ribbon;
        ribbon.textureMode = ps.trail.textureMode;
        ribbon.worldSpace = ps.trail.worldSpace;
        std::vector<std::size_t> indices;
        for (std::size_t k = rIdx; k < out.particles.size(); k += rc) indices.push_back(k);
        if (indices.size() < 2) continue;
        std::stable_sort(indices.begin(), indices.end(), [&](std::size_t a, std::size_t b) {
            return out.particles[a].age > out.particles[b].age;
        });
        for (std::size_t idx = 0; idx < indices.size(); ++idx) {
            const auto& sp = out.particles[indices[idx]];
            const float u = static_cast<float>(idx) / static_cast<float>(indices.size() - 1);
            SimulatedTrailPoint tp;
            tp.position = sp.position;
            tp.age = sp.age;
            tp.lifetime = sp.lifetime;
            float w = ps.trail.widthOverTrail.evaluate(1.0f - u, 0.5f);
            if (ps.trail.sizeAffectsWidth) w *= std::max(0.05f, sp.size3.x);
            tp.width = std::max(0.002f, w);
            glm::vec4 col = ps.trail.inheritParticleColor ? sp.color : glm::vec4(1.0f);
            col *= ps.trail.colorOverLifetime.evaluate(sp.normalizedAge, 0.5f);
            col *= ps.trail.colorOverTrail.evaluate(1.0f - u, 0.5f);
            tp.color = col;
            ribbon.points.push_back(tp);
            if (idx > 0) ribbon.totalLength += glm::length(ribbon.points[idx].position - ribbon.points[idx - 1].position);
        }
        out.trailRibbons.push_back(std::move(ribbon));
    }
}

} // namespace sim_helpers

void ParticleSimulator::simulatePackage(const EffectPackage& pkg, float timelineSeconds) {
    simulatePackage(pkg, timelineSeconds, NodePoseSampleFn{});
}

void ParticleSimulator::simulatePackage(const EffectPackage& pkg,
                                        float timelineSeconds,
                                        const WorldPoseFn& sampleNodeWorldAt) {
    if (!sampleNodeWorldAt) {
        simulatePackage(pkg, timelineSeconds, NodePoseSampleFn{});
        return;
    }
    simulatePackage(pkg, timelineSeconds, [&](std::size_t ni, float t) -> NodePoseSample {
        NodePoseSample s;
        s.worldMatrix = sampleNodeWorldAt(ni, t);
        if (ni < pkg.nodes.size()) {
            s.localScale = pkg.nodes[ni].localScale;
            s.active = pkg.nodes[ni].activeSelf;
        }
        return s;
    });
}

void ParticleSimulator::simulatePackage(const EffectPackage& pkg,
                                        float timelineSeconds,
                                        const NodePoseSampleFn& sampleNodeAt) {
    emitters_.clear();
    totalParticles_ = 0;

    std::vector<bool> nodeCanBeAnimActivated(pkg.nodes.size(), false);
    if (pkg.applyEffectAnim && !pkg.animations.empty()) {
        std::unordered_map<std::string, std::int32_t> relMap;
        std::function<void(std::int32_t, const std::string&)> walkPaths = [&](std::int32_t idx, const std::string& path) {
            if (idx < 0 || static_cast<std::size_t>(idx) >= pkg.nodes.size()) return;
            relMap[path] = idx;
            for (std::int32_t ch : pkg.nodes[static_cast<std::size_t>(idx)].childIndices) {
                const auto& cn = pkg.nodes[static_cast<std::size_t>(ch)];
                walkPaths(ch, path.empty() ? cn.name : (path + "/" + cn.name));
            }
        };
        if (pkg.rootNodeIndex >= 0) {
            walkPaths(pkg.rootNodeIndex, "");
        } else {
            for (std::size_t i = 0; i < pkg.nodes.size(); ++i) {
                if (pkg.nodes[i].parentIndex < 0) walkPaths(static_cast<std::int32_t>(i), "");
            }
        }
        for (const auto& clip : pkg.animations) {
            for (const auto& tr : clip.floats) {
                if (tr.classId == 1 && (tr.attributeName == "m_IsActive" || tr.attribute == 2086281974u)) {
                    if (auto it = relMap.find(tr.path); it != relMap.end()) {
                        std::function<void(std::int32_t)> markChildren = [&](std::int32_t cIdx) {
                            if (cIdx < 0 || static_cast<std::size_t>(cIdx) >= pkg.nodes.size()) return;
                            nodeCanBeAnimActivated[static_cast<std::size_t>(cIdx)] = true;
                            for (std::int32_t ch : pkg.nodes[static_cast<std::size_t>(cIdx)].childIndices) markChildren(ch);
                        };
                        markChildren(it->second);
                    }
                }
            }
        }
    }

    auto canSimulateNode = [&](std::size_t ni) -> bool {
        if (ni >= pkg.nodes.size()) return false;
        if (pkg.isNodeEffectiveVisible(static_cast<std::int32_t>(ni))) return true;
        if (!nodeCanBeAnimActivated[ni]) return false;
        const bool soloMode = pkg.anySoloActive();
        bool foundSolo = false;
        for (std::int32_t cur = static_cast<std::int32_t>(ni); cur >= 0; cur = pkg.nodes[static_cast<std::size_t>(cur)].parentIndex) {
            const auto& n = pkg.nodes[static_cast<std::size_t>(cur)];
            if (n.deletedInEdit || !n.visible) return false;
            if (!n.activeSelf && !nodeCanBeAnimActivated[static_cast<std::size_t>(cur)]) return false;
            if (n.solo) foundSolo = true;
        }
        return !soloMode || foundSolo;
    };

    std::vector<EmitterOutput> outputsByNode(pkg.nodes.size());
    std::vector<bool> nodeActive(pkg.nodes.size(), false);
    std::vector<SubTriggerEvent> pendingTriggers;

    for (std::size_t ni = 0; ni < pkg.nodes.size(); ++ni) {
        const auto& node = pkg.nodes[ni];
        if (!canSimulateNode(ni)) continue;

        if (node.hasParticleSystem && node.particleSystem.enabled && !node.particleSystem.isSubEmitterTarget) {
            outputsByNode[ni].nodeIndex = ni;
            nodeActive[ni] = true;
            sim_helpers::simulateInstance(
                pkg, ni, timelineSeconds, sampleNodeAt,
                /*instanceDelayOffset=*/0.0f,
                /*overrideOriginWorld=*/nullptr,
                /*inheritedSubTrigger=*/nullptr,
                /*forceSingleInheritedParticle=*/false,
                outputsByNode[ni], pendingTriggers);
        }

        if (node.hasVfxTrailRenderer && node.vfxTrailRenderer.enabled) {
            const auto& vt = node.vfxTrailRenderer;
            const float relT = timelineSeconds - vt.delay;
            if (relT > 1e-4f && relT <= vt.duration) {
                const float lookback = std::min(vt.timeLength, 1.5f);
                const float tStart = std::max(0.0f, relT - lookback) + vt.delay;
                const float tEnd = timelineSeconds;
                constexpr int kTrailSteps = 40;
                SimulatedTrailRibbon rb;
                rb.textureMode = vt.textureMode;
                rb.worldSpace = true;
                glm::vec3 localAxis(1.0f, 0.0f, 0.0f);
                if (vt.bladeDirAxis == 1) localAxis = glm::vec3(0.0f, 1.0f, 0.0f);
                else if (vt.bladeDirAxis == 2) localAxis = glm::vec3(0.0f, 0.0f, 1.0f);

                for (int si = 0; si <= kTrailSteps; ++si) {
                    const float u = static_cast<float>(si) / static_cast<float>(kTrailSteps);
                    const float ts = tStart + (tEnd - tStart) * u;
                    glm::mat4 wm = node.worldMatrix;
                    if (sampleNodeAt) {
                        const auto samp = sampleNodeAt(ni, ts);
                        if (!samp.active && si < kTrailSteps) continue;
                        wm = samp.worldMatrix;
                    }
                    const glm::vec3 pos(wm[3]);
                    const float wMul = vt.widthCurve.keys.empty() ? 1.0f : vt.widthCurve.evaluate(1.0f - u);
                    const float width = std::max(0.002f, vt.widthScale * wMul);
                    SimulatedTrailPoint pt;
                    pt.position = pos;
                    pt.width = width;
                    pt.color = (vt.colorGradient.colorKeys.empty() && vt.colorGradient.alphaKeys.empty())
                        ? glm::vec4(1.0f) : vt.colorGradient.evaluate(1.0f - u);
                    pt.age = (1.0f - u) * lookback;
                    pt.lifetime = lookback;
                    if (vt.useBladeDirMesh) {
                        glm::vec3 axisW = glm::vec3(wm * glm::vec4(localAxis, 0.0f));
                        const float al = glm::length(axisW);
                        axisW = (al > 1e-5f) ? (axisW / al) : localAxis;
                        pt.hasBladeEdges = true;
                        pt.bladeHilt = pos + axisW * (-0.5f * width - vt.bladeAnchor * width);
                        pt.bladeTip  = pos + axisW * ( 0.5f * width - vt.bladeAnchor * width);
                    }
                    if (!rb.points.empty()) {
                        const float seg = glm::length(pos - rb.points.back().position);
                        if (seg < 1e-5f && !pt.hasBladeEdges) continue;
                        rb.totalLength += seg;
                    }
                    rb.points.push_back(pt);
                }
                if (rb.points.size() >= 2 && (rb.totalLength > 1e-4f || vt.useBladeDirMesh)) {
                    outputsByNode[ni].nodeIndex = ni;
                    nodeActive[ni] = true;
                    outputsByNode[ni].trailRibbons.push_back(std::move(rb));
                }
            }
        }
    }

    constexpr int kMaxSubDepth = 4;
    for (int depth = 0; depth < kMaxSubDepth && !pendingTriggers.empty(); ++depth) {
        std::vector<SubTriggerEvent> nextTriggers;
        const std::size_t limit = std::min<std::size_t>(pendingTriggers.size(), 128u);
        for (std::size_t ti = 0; ti < limit; ++ti) {
            const auto& trig = pendingTriggers[ti];
            const std::size_t targetNi = trig.targetNodeIndex;
            outputsByNode[targetNi].nodeIndex = targetNi;
            nodeActive[targetNi] = true;
            sim_helpers::simulateInstance(
                pkg, targetNi, timelineSeconds, sampleNodeAt,
                /*instanceDelayOffset=*/trig.triggerVfxTime - pkg.nodes[targetNi].particleSystem.startDelay,
                /*overrideOriginWorld=*/&trig.worldPos,
                /*inheritedSubTrigger=*/&trig,
                /*forceSingleInheritedParticle=*/true,
                outputsByNode[targetNi], nextTriggers);
        }
        pendingTriggers = std::move(nextTriggers);
    }

    for (std::size_t ni = 0; ni < pkg.nodes.size(); ++ni) {
        if (!nodeActive[ni]) continue;
        sim_helpers::buildMergedRibbonTrails(pkg.nodes[ni].particleSystem, outputsByNode[ni]);
        totalParticles_ += outputsByNode[ni].particles.size();
        emitters_.push_back(std::move(outputsByNode[ni]));
    }
}

const ParticleSimulator::EmitterOutput* ParticleSimulator::findEmitter(std::size_t nodeIndex) const {
    for (const auto& e : emitters_) {
        if (e.nodeIndex == nodeIndex) return &e;
    }
    return nullptr;
}

} // namespace ev

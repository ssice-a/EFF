#include "core/AnimationEvaluator.h"
#include "core/EffectPackageLoader.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <unordered_map>

#include <glm/gtc/matrix_transform.hpp>

namespace ev {
namespace {

class BinReader {
public:
    explicit BinReader(std::span<const std::uint8_t> data) : data_(data) {}

    [[nodiscard]] bool canRead(std::size_t bytes) const { return pos_ + bytes <= data_.size(); }
    [[nodiscard]] std::size_t remaining() const { return data_.size() - pos_; }
    [[nodiscard]] std::size_t position() const { return pos_; }

    template <typename T>
    bool read(T& out) {
        if (!canRead(sizeof(T))) return false;
        std::memcpy(&out, data_.data() + pos_, sizeof(T));
        pos_ += sizeof(T);
        return true;
    }

    bool readBytes(void* dst, std::size_t count) {
        if (!canRead(count)) return false;
        if (count > 0) std::memcpy(dst, data_.data() + pos_, count);
        pos_ += count;
        return true;
    }

    bool readAlignedString(std::string& out) {
        std::int32_t len = 0;
        if (!read(len) || len < 0 || !canRead(static_cast<std::size_t>(len))) return false;
        out.assign(reinterpret_cast<const char*>(data_.data() + pos_), static_cast<std::size_t>(len));
        pos_ += static_cast<std::size_t>(len);
        const std::size_t pad = (4 - (static_cast<std::size_t>(len) & 3u)) & 3u;
        if (!canRead(pad)) return false;
        pos_ += pad;
        return true;
    }

private:
    std::span<const std::uint8_t> data_;
    std::size_t pos_ = 0;
};

bool readFileBytes(const std::filesystem::path& path, std::vector<std::uint8_t>& out, std::string& error) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) {
        error = "Failed to open file: " + path.string();
        return false;
    }
    const auto endPos = in.tellg();
    if (endPos < 0) {
        error = "Invalid file size: " + path.string();
        return false;
    }
    out.resize(static_cast<std::size_t>(endPos));
    in.seekg(0, std::ios::beg);
    if (!out.empty() && !in.read(reinterpret_cast<char*>(out.data()), endPos)) {
        error = "Failed reading file: " + path.string();
        return false;
    }
    return true;
}

bool readJsonFile(const std::filesystem::path& path, nlohmann::json& out, std::string& error) {
    std::ifstream in(path);
    if (!in) {
        error = "Failed to open JSON: " + path.string();
        return false;
    }
    try {
        in >> out;
        return true;
    } catch (const std::exception& e) {
        error = "Invalid JSON in " + path.string() + ": " + e.what();
        return false;
    }
}

std::string readStringKey(const nlohmann::json& j, const char* key, const std::string& fallback = "") {
    if (!j.is_object() || !j.contains(key)) return fallback;
    const auto& v = j[key];
    return v.is_string() ? v.get<std::string>() : fallback;
}

int readIntKey(const nlohmann::json& j, const char* key, int fallback = 0) {
    if (!j.is_object() || !j.contains(key)) return fallback;
    const auto& v = j[key];
    return v.is_number() ? v.get<int>() : fallback;
}

float readFloatKey(const nlohmann::json& j, const char* key, float fallback = 0.0f) {
    if (!j.is_object() || !j.contains(key)) return fallback;
    const auto& v = j[key];
    return v.is_number() ? v.get<float>() : fallback;
}

glm::vec3 readVec3(const nlohmann::json& j, glm::vec3 fallback = glm::vec3(0.0f)) {
    if (!j.is_object()) return fallback;
    return {
        readFloatKey(j, "x", fallback.x),
        readFloatKey(j, "y", fallback.y),
        readFloatKey(j, "z", fallback.z)
    };
}

glm::vec4 readColor(const nlohmann::json& j, glm::vec4 fallback = glm::vec4(1.0f)) {
    if (!j.is_object()) return fallback;
    return {
        readFloatKey(j, "r", fallback.r),
        readFloatKey(j, "g", fallback.g),
        readFloatKey(j, "b", fallback.b),
        readFloatKey(j, "a", fallback.a)
    };
}

glm::quat readQuat(const nlohmann::json& j) {
    if (!j.is_object()) return {1.0f, 0.0f, 0.0f, 0.0f};
    return glm::normalize(glm::quat(
        readFloatKey(j, "w", 1.0f),
        readFloatKey(j, "x", 0.0f),
        readFloatKey(j, "y", 0.0f),
        readFloatKey(j, "z", 0.0f)
    ));
}

bool readBoolKey(const nlohmann::json& j, const char* key, bool fallback) {
    if (!j.contains(key)) return fallback;
    const auto& v = j[key];
    if (v.is_boolean()) return v.get<bool>();
    if (v.is_number_integer()) return v.get<int>() != 0;
    if (v.is_number_float()) return v.get<double>() != 0.0;
    return fallback;
}

float readScalarOrCurve(const nlohmann::json& j, float fallback) {
    if (j.is_number()) return j.get<float>();
    if (j.is_object() && j.contains("scalar") && j["scalar"].is_number()) {
        return j["scalar"].get<float>();
    }
    return fallback;
}

std::string findRefByField(const nlohmann::json& row, const std::string& field) {
    if (!row.contains("references") || !row["references"].is_array()) return {};
    for (const auto& r : row["references"]) {
        if (readStringKey(r, "field") == field) {
            return readStringKey(r, "identity");
        }
    }
    return {};
}

std::vector<std::string> findRefsWithPrefix(const nlohmann::json& row, const std::string& prefix) {
    std::vector<std::string> res;
    if (!row.contains("references") || !row["references"].is_array()) return res;
    for (const auto& r : row["references"]) {
        const std::string f = readStringKey(r, "field");
        const std::string id = readStringKey(r, "identity");
        if (f.rfind(prefix, 0) == 0 && !id.empty()) {
            res.push_back(id);
        }
    }
    return res;
}

void writeFloatMember(std::vector<std::uint8_t>& buf, const ParamMemberMeta& m, const float* vals, std::size_t count) {
    if (m.byteOffset < 0) return;
    const std::size_t maxFloats = static_cast<std::size_t>(std::max(1, m.rows * m.cols));
    const std::size_t n = std::min(count, maxFloats);
    const std::size_t off = static_cast<std::size_t>(m.byteOffset);
    if (off + n * sizeof(float) > buf.size()) return;
    std::memcpy(buf.data() + off, vals, n * sizeof(float));
}

ParamConstantBufferMeta parseConstantBufferJson(const nlohmann::json& cbj) {
    ParamConstantBufferMeta cb;
    cb.name = readStringKey(cbj, "name");
    cb.size = readIntKey(cbj, "size", 0);
    if (cbj.contains("params") && cbj["params"].is_array()) {
        for (const auto& pj : cbj["params"]) {
            ParamMemberMeta pm;
            pm.name = readStringKey(pj, "name");
            pm.type = readIntKey(pj, "type", 0);
            pm.rows = readIntKey(pj, "rows", 1);
            pm.cols = readIntKey(pj, "cols", 1);
            pm.arraySize = readIntKey(pj, "arraySize", 0);
            pm.flags = readIntKey(pj, "flags", 0);
            pm.byteOffset = readIntKey(pj, "byteOffset", 0);
            cb.params.push_back(std::move(pm));
        }
    }
    return cb;
}

AnimationCurve readAnimationCurve(const nlohmann::json& j) {
    AnimationCurve c;
    if (!j.is_object()) return c;
    c.preInfinity = readIntKey(j, "m_PreInfinity", 2);
    c.postInfinity = readIntKey(j, "m_PostInfinity", 2);
    if (j.contains("m_Curve") && j["m_Curve"].is_array()) {
        for (const auto& k : j["m_Curve"]) {
            if (!k.is_object()) continue;
            CurveKeyframe kf;
            kf.time = readFloatKey(k, "time", 0.0f);
            kf.value = readFloatKey(k, "value", 0.0f);
            kf.inSlope = readFloatKey(k, "inSlope", 0.0f);
            kf.outSlope = readFloatKey(k, "outSlope", 0.0f);
            c.keys.push_back(kf);
        }
    }
    return c;
}

MinMaxCurve readMinMaxCurve(const nlohmann::json& j, float fallbackScalar) {
    MinMaxCurve mc;
    mc.scalar = fallbackScalar;
    mc.minScalar = fallbackScalar;
    if (j.is_number()) {
        mc.scalar = j.get<float>();
        mc.minScalar = mc.scalar;
        return mc;
    }
    if (!j.is_object()) return mc;
    mc.minMaxState = readIntKey(j, "minMaxState", 0);
    mc.scalar = readFloatKey(j, "scalar", fallbackScalar);
    mc.minScalar = readFloatKey(j, "minScalar", mc.scalar);
    if (j.contains("maxCurve")) mc.maxCurve = readAnimationCurve(j["maxCurve"]);
    if (j.contains("minCurve")) mc.minCurve = readAnimationCurve(j["minCurve"]);
    return mc;
}

Gradient readGradient(const nlohmann::json& j) {
    Gradient g;
    if (!j.is_object()) return g;
    g.mode = readIntKey(j, "m_Mode", 0);
    const int nColor = std::clamp(readIntKey(j, "m_NumColorKeys", 0), 0, 8);
    const int nAlpha = std::clamp(readIntKey(j, "m_NumAlphaKeys", 0), 0, 8);
    for (int i = 0; i < nColor; ++i) {
        const std::string keyName = "key" + std::to_string(i);
        const std::string timeName = "ctime" + std::to_string(i);
        const glm::vec4 col = readColor(j.value(keyName, nlohmann::json{}), glm::vec4(1.0f));
        const float tm = static_cast<float>(readIntKey(j, timeName.c_str(), 0)) / 65535.0f;
        g.colorKeys.push_back({tm, glm::vec3(col)});
    }
    for (int i = 0; i < nAlpha; ++i) {
        const std::string keyName = "key" + std::to_string(i);
        const std::string timeName = "atime" + std::to_string(i);
        const glm::vec4 col = readColor(j.value(keyName, nlohmann::json{}), glm::vec4(1.0f));
        const float tm = static_cast<float>(readIntKey(j, timeName.c_str(), 0)) / 65535.0f;
        g.alphaKeys.push_back({tm, col.a});
    }
    return g;
}

MinMaxGradient readMinMaxGradient(const nlohmann::json& j) {
    MinMaxGradient mg;
    if (!j.is_object()) return mg;
    mg.minMaxState = readIntKey(j, "minMaxState", 0);
    mg.minColor = readColor(j.value("minColor", nlohmann::json{}), glm::vec4(1.0f));
    mg.maxColor = readColor(j.value("maxColor", nlohmann::json{}), glm::vec4(1.0f));
    if (j.contains("minGradient")) mg.minGradient = readGradient(j["minGradient"]);
    if (j.contains("maxGradient")) mg.maxGradient = readGradient(j["maxGradient"]);
    return mg;
}

void readParticleSystemModules(const nlohmann::json& compJson, const nlohmann::json& row, ParticleSystemData& ps) {
    ps.enabled = readBoolKey(compJson, "m_Enabled", true);
    ps.lengthInSec = readFloatKey(compJson, "lengthInSec", 5.0f);
    ps.looping = readBoolKey(compJson, "looping", true);
    ps.prewarm = readBoolKey(compJson, "prewarm", false);
    ps.startDelay = readScalarOrCurve(compJson.value("startDelay", nlohmann::json{}), 0.0f);
    ps.simulationSpeed = readFloatKey(compJson, "simulationSpeed", 1.0f);
    ps.moveWithTransform = readBoolKey(compJson, "moveWithTransform", false);
    ps.scalingMode = readIntKey(compJson, "scalingMode", 1);
    ps.autoRandomSeed = readBoolKey(compJson, "autoRandomSeed", true);
    ps.randomSeed = compJson.contains("randomSeed") && compJson["randomSeed"].is_number()
        ? compJson["randomSeed"].get<std::uint32_t>() : 0u;

    if (compJson.contains("InitialModule") && compJson["InitialModule"].is_object()) {
        const auto& im = compJson["InitialModule"];
        ps.enabled = readBoolKey(im, "enabled", ps.enabled);
        ps.maxNumParticles = std::max(1, readIntKey(im, "maxNumParticles", 1000));
        ps.size3D = readBoolKey(im, "size3D", false);
        ps.rotation3D = readBoolKey(im, "rotation3D", false);
        ps.startLifetimeCurve = readMinMaxCurve(im.value("startLifetime", nlohmann::json{}), 1.0f);
        ps.startSpeedCurve = readMinMaxCurve(im.value("startSpeed", nlohmann::json{}), 0.0f);
        ps.startSizeCurve = readMinMaxCurve(im.value("startSize", nlohmann::json{}), 1.0f);
        ps.startSizeYCurve = readMinMaxCurve(im.value("startSizeY", nlohmann::json{}), 1.0f);
        ps.startSizeZCurve = readMinMaxCurve(im.value("startSizeZ", nlohmann::json{}), 1.0f);
        ps.startRotationXCurve = readMinMaxCurve(im.value("startRotationX", nlohmann::json{}), 0.0f);
        ps.startRotationYCurve = readMinMaxCurve(im.value("startRotationY", nlohmann::json{}), 0.0f);
        ps.startRotationZCurve = readMinMaxCurve(im.value("startRotation", nlohmann::json{}), 0.0f);
        ps.gravityModifierCurve = readMinMaxCurve(im.value("gravityModifier", nlohmann::json{}), 0.0f);
        ps.startColorGradient = readMinMaxGradient(im.value("startColor", nlohmann::json{}));

        ps.startLifetime = ps.startLifetimeCurve.scalar;
        ps.startSpeed = ps.startSpeedCurve.scalar;
        ps.startSize = ps.startSizeCurve.scalar;
        ps.startColor = ps.startColorGradient.maxColor;
    }

    if (compJson.contains("EmissionModule") && compJson["EmissionModule"].is_object()) {
        const auto& em = compJson["EmissionModule"];
        ps.emissionEnabled = readBoolKey(em, "enabled", true);
        ps.rateOverTimeCurve = readMinMaxCurve(em.value("rateOverTime", nlohmann::json{}), 10.0f);
        ps.rateOverDistanceCurve = readMinMaxCurve(em.value("rateOverDistance", nlohmann::json{}), 0.0f);
        ps.rateOverTime = ps.rateOverTimeCurve.scalar;
        if (em.contains("m_Bursts") && em["m_Bursts"].is_array()) {
            for (const auto& bj : em["m_Bursts"]) {
                if (!bj.is_object()) continue;
                ParticleBurst b;
                b.time = readFloatKey(bj, "time", 0.0f);
                b.count = readMinMaxCurve(bj.value("countCurve", nlohmann::json{}), 1.0f);
                b.cycleCount = readIntKey(bj, "cycleCount", 1);
                b.repeatInterval = readFloatKey(bj, "repeatInterval", 0.01f);
                b.probability = readFloatKey(bj, "probability", 1.0f);
                ps.bursts.push_back(std::move(b));
            }
        }
    }

    if (compJson.contains("ShapeModule") && compJson["ShapeModule"].is_object()) {
        const auto& sm = compJson["ShapeModule"];
        ps.shape.enabled = readBoolKey(sm, "enabled", false);
        ps.shape.type = readIntKey(sm, "type", 4);
        ps.shape.angleDeg = readFloatKey(sm, "angle", 25.0f);
        ps.shape.length = readFloatKey(sm, "length", 5.0f);
        ps.shape.radiusThickness = readFloatKey(sm, "radiusThickness", 1.0f);
        if (sm.contains("radius") && sm["radius"].is_object()) {
            ps.shape.radius = readFloatKey(sm["radius"], "value", 1.0f);
        } else {
            ps.shape.radius = readFloatKey(sm, "radius", 1.0f);
        }
        if (sm.contains("arc") && sm["arc"].is_object()) {
            ps.shape.arcDeg = readFloatKey(sm["arc"], "value", 360.0f);
        }
        ps.shape.position = readVec3(sm.value("m_Position", nlohmann::json{}));
        ps.shape.rotationDeg = readVec3(sm.value("m_Rotation", nlohmann::json{}));
        ps.shape.scale = readVec3(sm.value("m_Scale", nlohmann::json{}), glm::vec3(1.0f));
        ps.shape.randomDirectionAmount = readFloatKey(sm, "randomDirectionAmount", 0.0f);
        ps.shape.sphericalDirectionAmount = readFloatKey(sm, "sphericalDirectionAmount", 0.0f);
        ps.shape.randomPositionAmount = readFloatKey(sm, "randomPositionAmount", 0.0f);
        ps.shape.alignToDirection = readBoolKey(sm, "alignToDirection", false);
        ps.shape.meshIdentity = findRefByField(row, "$.ShapeModule.m_Mesh");
    }

    if (compJson.contains("SizeModule") && compJson["SizeModule"].is_object()) {
        const auto& sz = compJson["SizeModule"];
        ps.sizeOverLifetime.enabled = readBoolKey(sz, "enabled", false);
        ps.sizeOverLifetime.separateAxes = readBoolKey(sz, "separateAxes", false);
        ps.sizeOverLifetime.x = readMinMaxCurve(sz.value("curve", nlohmann::json{}), 1.0f);
        ps.sizeOverLifetime.y = readMinMaxCurve(sz.value("y", nlohmann::json{}), 1.0f);
        ps.sizeOverLifetime.z = readMinMaxCurve(sz.value("z", nlohmann::json{}), 1.0f);
    }

    if (compJson.contains("RotationModule") && compJson["RotationModule"].is_object()) {
        const auto& rt = compJson["RotationModule"];
        ps.rotationOverLifetime.enabled = readBoolKey(rt, "enabled", false);
        ps.rotationOverLifetime.separateAxes = readBoolKey(rt, "separateAxes", false);
        ps.rotationOverLifetime.x = readMinMaxCurve(rt.value("x", nlohmann::json{}), 0.0f);
        ps.rotationOverLifetime.y = readMinMaxCurve(rt.value("y", nlohmann::json{}), 0.0f);
        ps.rotationOverLifetime.z = readMinMaxCurve(rt.value("curve", nlohmann::json{}), 0.0f);
    }

    if (compJson.contains("ColorModule") && compJson["ColorModule"].is_object()) {
        const auto& cm = compJson["ColorModule"];
        ps.colorOverLifetimeEnabled = readBoolKey(cm, "enabled", false);
        ps.colorOverLifetime = readMinMaxGradient(cm.value("gradient", nlohmann::json{}));
    }

    auto readVelMod = [](const nlohmann::json& vj, ParticleVelocityModule& out) {
        out.enabled = readBoolKey(vj, "enabled", false);
        out.inWorldSpace = readBoolKey(vj, "inWorldSpace", false);
        out.x = readMinMaxCurve(vj.value("x", nlohmann::json{}), 0.0f);
        out.y = readMinMaxCurve(vj.value("y", nlohmann::json{}), 0.0f);
        out.z = readMinMaxCurve(vj.value("z", nlohmann::json{}), 0.0f);
    };
    if (compJson.contains("VelocityModule") && compJson["VelocityModule"].is_object()) {
        readVelMod(compJson["VelocityModule"], ps.velocityOverLifetime);
    }
    if (compJson.contains("ForceModule") && compJson["ForceModule"].is_object()) {
        readVelMod(compJson["ForceModule"], ps.forceOverLifetime);
    }
    if (compJson.contains("ClampVelocityModule") && compJson["ClampVelocityModule"].is_object()) {
        const auto& cv = compJson["ClampVelocityModule"];
        ps.clampVelocity.enabled = readBoolKey(cv, "enabled", false);
        ps.clampVelocity.magnitude = readMinMaxCurve(cv.value("magnitude", nlohmann::json{}), 100.0f);
        ps.clampVelocity.dampen = readFloatKey(cv, "dampen", 0.0f);
        ps.clampVelocity.separateAxes = readBoolKey(cv, "separateAxes", false);
    }
    if (compJson.contains("NoiseModule") && compJson["NoiseModule"].is_object()) {
        const auto& nm = compJson["NoiseModule"];
        ps.noise.enabled = readBoolKey(nm, "enabled", false);
        ps.noise.strength = readMinMaxCurve(nm.value("strength", nlohmann::json{}), 1.0f);
        ps.noise.frequency = readFloatKey(nm, "frequency", 0.5f);
        ps.noise.scrollSpeed = readMinMaxCurve(nm.value("scrollSpeed", nlohmann::json{}), 0.0f);
        ps.noise.damping = readBoolKey(nm, "damping", true);
    }
    if (compJson.contains("UVModule") && compJson["UVModule"].is_object()) {
        const auto& uv = compJson["UVModule"];
        ps.textureSheet.enabled = readBoolKey(uv, "enabled", false);
        ps.textureSheet.mode = readIntKey(uv, "mode", 0);
        ps.textureSheet.timeMode = readIntKey(uv, "timeMode", 0);
        ps.textureSheet.fps = readFloatKey(uv, "fps", 30.0f);
        ps.textureSheet.tilesX = std::max(1, readIntKey(uv, "tilesX", 1));
        ps.textureSheet.tilesY = std::max(1, readIntKey(uv, "tilesY", 1));
        ps.textureSheet.rowMode = readIntKey(uv, "rowMode", 0);
        ps.textureSheet.rowIndex = readIntKey(uv, "rowIndex", 0);
        ps.textureSheet.cycles = readFloatKey(uv, "cycles", 1.0f);
        ps.textureSheet.frameOverTime = readMinMaxCurve(uv.value("frameOverTime", nlohmann::json{}), 1.0f);
        ps.textureSheet.startFrame = readMinMaxCurve(uv.value("startFrame", nlohmann::json{}), 0.0f);
        ps.textureSheet.flipU = readFloatKey(uv, "flipU", 0.0f);
        ps.textureSheet.flipV = readFloatKey(uv, "flipV", 0.0f);
    }
    if (compJson.contains("CustomDataModule") && compJson["CustomDataModule"].is_object()) {
        const auto& cd = compJson["CustomDataModule"];
        ps.customData.enabled = readBoolKey(cd, "enabled", false);
        ps.customData.mode0 = readIntKey(cd, "mode0", 0);
        ps.customData.vectorComponentCount0 = readIntKey(cd, "vectorComponentCount0", 4);
        for (int c = 0; c < 4; ++c) {
            const std::string key = "vector0_" + std::to_string(c);
            ps.customData.vector0[static_cast<std::size_t>(c)] = readMinMaxCurve(cd.value(key, nlohmann::json{}), 0.0f);
        }
        ps.customData.color0 = readMinMaxGradient(cd.value("color0", nlohmann::json{}));
        ps.customData.mode1 = readIntKey(cd, "mode1", 0);
        ps.customData.vectorComponentCount1 = readIntKey(cd, "vectorComponentCount1", 4);
        for (int c = 0; c < 4; ++c) {
            const std::string key = "vector1_" + std::to_string(c);
            ps.customData.vector1[static_cast<std::size_t>(c)] = readMinMaxCurve(cd.value(key, nlohmann::json{}), 0.0f);
        }
        ps.customData.color1 = readMinMaxGradient(cd.value("color1", nlohmann::json{}));
    }

    auto readRangeVec2 = [](const nlohmann::json& j) -> glm::vec2 {
        if (!j.is_object()) return glm::vec2{0.0f, 1.0f};
        return glm::vec2{readFloatKey(j, "x", 0.0f), readFloatKey(j, "y", 1.0f)};
    };
    if (compJson.contains("InheritVelocityModule") && compJson["InheritVelocityModule"].is_object()) {
        const auto& iv = compJson["InheritVelocityModule"];
        ps.inheritVelocity.enabled = readBoolKey(iv, "enabled", false);
        ps.inheritVelocity.mode = readIntKey(iv, "m_Mode", 0);
        ps.inheritVelocity.curve = readMinMaxCurve(iv.value("m_Curve", nlohmann::json{}), 0.0f);
    }
    if (compJson.contains("SizeBySpeedModule") && compJson["SizeBySpeedModule"].is_object()) {
        const auto& sbs = compJson["SizeBySpeedModule"];
        ps.sizeBySpeed.enabled = readBoolKey(sbs, "enabled", false);
        ps.sizeBySpeed.separateAxes = readBoolKey(sbs, "separateAxes", false);
        ps.sizeBySpeed.x = readMinMaxCurve(sbs.value("curve", nlohmann::json{}), 1.0f);
        ps.sizeBySpeed.y = readMinMaxCurve(sbs.value("y", nlohmann::json{}), 1.0f);
        ps.sizeBySpeed.z = readMinMaxCurve(sbs.value("z", nlohmann::json{}), 1.0f);
        ps.sizeBySpeed.range = readRangeVec2(sbs.value("range", nlohmann::json{}));
    }
    if (compJson.contains("RotationBySpeedModule") && compJson["RotationBySpeedModule"].is_object()) {
        const auto& rbs = compJson["RotationBySpeedModule"];
        ps.rotationBySpeed.enabled = readBoolKey(rbs, "enabled", false);
        ps.rotationBySpeed.separateAxes = readBoolKey(rbs, "separateAxes", false);
        ps.rotationBySpeed.x = readMinMaxCurve(rbs.value("x", nlohmann::json{}), 0.0f);
        ps.rotationBySpeed.y = readMinMaxCurve(rbs.value("y", nlohmann::json{}), 0.0f);
        ps.rotationBySpeed.z = readMinMaxCurve(rbs.value("curve", nlohmann::json{}), 0.0f);
        ps.rotationBySpeed.range = readRangeVec2(rbs.value("range", nlohmann::json{}));
    }
    if (compJson.contains("ColorBySpeedModule") && compJson["ColorBySpeedModule"].is_object()) {
        const auto& cbs = compJson["ColorBySpeedModule"];
        ps.colorBySpeed.enabled = readBoolKey(cbs, "enabled", false);
        ps.colorBySpeed.gradient = readMinMaxGradient(cbs.value("gradient", nlohmann::json{}));
        ps.colorBySpeed.range = readRangeVec2(cbs.value("range", nlohmann::json{}));
    }
    if (compJson.contains("SubModule") && compJson["SubModule"].is_object()) {
        const auto& sm = compJson["SubModule"];
        ps.subModule.enabled = readBoolKey(sm, "enabled", false);
        if (sm.contains("subEmitters") && sm["subEmitters"].is_array()) {
            const auto& arr = sm["subEmitters"];
            ps.subModule.subEmitters.reserve(arr.size());
            for (std::size_t k = 0; k < arr.size(); ++k) {
                const auto& entryJson = arr[k];
                ParticleSubEmitterEntry entry;
                entry.emitterIdentity = findRefByField(row, "$.SubModule.subEmitters[" + std::to_string(k) + "].emitter");
                entry.type = readIntKey(entryJson, "type", 0);
                entry.properties = readIntKey(entryJson, "properties", 0);
                entry.emitProbability = readFloatKey(entryJson, "emitProbability", 1.0f);
                ps.subModule.subEmitters.push_back(std::move(entry));
            }
        }
    }
    if (compJson.contains("TrailModule") && compJson["TrailModule"].is_object()) {
        const auto& tm = compJson["TrailModule"];
        ps.trail.enabled = readBoolKey(tm, "enabled", false);
        ps.trail.mode = readIntKey(tm, "mode", 0);
        ps.trail.ratio = readFloatKey(tm, "ratio", 1.0f);
        ps.trail.lifetime = readMinMaxCurve(tm.value("lifetime", nlohmann::json{}), 1.0f);
        ps.trail.minVertexDistance = readFloatKey(tm, "minVertexDistance", 0.2f);
        ps.trail.textureMode = readIntKey(tm, "textureMode", 0);
        ps.trail.ribbonCount = std::max(1, readIntKey(tm, "ribbonCount", 1));
        ps.trail.worldSpace = readBoolKey(tm, "worldSpace", false);
        ps.trail.dieWithParticles = readBoolKey(tm, "dieWithParticles", true);
        ps.trail.sizeAffectsWidth = readBoolKey(tm, "sizeAffectsWidth", true);
        ps.trail.sizeAffectsLifetime = readBoolKey(tm, "sizeAffectsLifetime", false);
        ps.trail.inheritParticleColor = readBoolKey(tm, "inheritParticleColor", true);
        ps.trail.splitSubEmitterRibbons = readBoolKey(tm, "splitSubEmitterRibbons", false);
        ps.trail.attachRibbonsToTransform = readBoolKey(tm, "attachRibbonsToTransform", false);
        ps.trail.colorOverLifetime = readMinMaxGradient(tm.value("colorOverLifetime", nlohmann::json{}));
        ps.trail.widthOverTrail = readMinMaxCurve(tm.value("widthOverTrail", nlohmann::json{}), 1.0f);
        ps.trail.colorOverTrail = readMinMaxGradient(tm.value("colorOverTrail", nlohmann::json{}));
    }
}

bool readShaderMetadata(const std::filesystem::path& path, ShaderAsset& shader, std::string& error) {
    nlohmann::json j;
    if (!readJsonFile(path, j, error)) return false;
    shader.name = readStringKey(j, "name", shader.name);
    if (j.contains("keywordNames") && j["keywordNames"].is_array()) {
        for (const auto& kw : j["keywordNames"]) {
            if (kw.is_string()) shader.keywordNames.push_back(kw.get<std::string>());
        }
    }
    if (j.contains("properties") && j["properties"].is_array()) {
        for (const auto& p : j["properties"]) {
            ShaderPropertyMeta sp;
            sp.name = readStringKey(p, "name");
            sp.description = readStringKey(p, "description");
            sp.type = readIntKey(p, "type", 0);
            sp.flags = p.contains("flags") && p["flags"].is_number() ? p["flags"].get<std::uint32_t>() : 0u;
            if (p.contains("defaultValue") && p["defaultValue"].is_array()) {
                for (std::size_t i = 0; i < 4 && i < p["defaultValue"].size(); ++i) {
                    if (p["defaultValue"][i].is_number()) sp.defValue[i] = p["defaultValue"][i].get<float>();
                }
            }
            sp.defTexName = readStringKey(p, "defaultTextureName");
            sp.defTexDim = readIntKey(p, "defaultTextureDim", 2);
            shader.properties.push_back(std::move(sp));
        }
    }
    auto readFloatState = [](const nlohmann::json& st, const char* key) -> FloatStateVal {
        FloatStateVal v;
        if (st.contains(key) && st[key].is_object()) {
            v.val = readFloatKey(st[key], "val", 0.0f);
            v.name = readStringKey(st[key], "name");
        }
        return v;
    };
    if (j.contains("subShaders") && j["subShaders"].is_array()) {
        for (const auto& ss : j["subShaders"]) {
            ShaderSubShaderMeta sub;
            sub.index = readIntKey(ss, "index", 0);
            sub.lod = readIntKey(ss, "lod", 0);
            if (ss.contains("passes") && ss["passes"].is_array()) {
                for (const auto& pj : ss["passes"]) {
                    ShaderPassMeta pass;
                    pass.index = readIntKey(pj, "index", 0);
                    pass.name = readStringKey(pj, "name");
                    if (pj.contains("state") && pj["state"].is_object()) {
                        const auto& st = pj["state"];
                        if (st.contains("rtBlend") && st["rtBlend"].is_array() && !st["rtBlend"].empty()) {
                            const auto& b0 = st["rtBlend"][0];
                            pass.state.srcBlend = readFloatState(b0, "srcBlend");
                            pass.state.destBlend = readFloatState(b0, "destBlend");
                            pass.state.srcBlendAlpha = readFloatState(b0, "srcBlendAlpha");
                            pass.state.destBlendAlpha = readFloatState(b0, "destBlendAlpha");
                            pass.state.blendOp = readFloatState(b0, "blendOp");
                            pass.state.blendOpAlpha = readFloatState(b0, "blendOpAlpha");
                            pass.state.colMask = readFloatState(b0, "colMask");
                        }
                        pass.state.zTest = readFloatState(st, "zTest");
                        pass.state.zWrite = readFloatState(st, "zWrite");
                        pass.state.culling = readFloatState(st, "culling");
                    }
                    if (pj.contains("commonConstantBuffers") && pj["commonConstantBuffers"].is_array()) {
                        for (const auto& cbj : pj["commonConstantBuffers"]) {
                            pass.commonConstantBuffers.push_back(parseConstantBufferJson(cbj));
                        }
                    }
                    if (pj.contains("vulkanVariants") && pj["vulkanVariants"].is_array()) {
                        for (const auto& vj : pj["vulkanVariants"]) {
                            ShaderVariantRef vr;
                            vr.group = readIntKey(vj, "group", 0);
                            vr.blobIndex = readIntKey(vj, "blobIndex", -1);
                            vr.paramBlobIndex = readIntKey(vj, "paramBlobIndex", -1);
                            if (vj.contains("keywords") && vj["keywords"].is_array()) {
                                for (const auto& kw : vj["keywords"]) {
                                    if (kw.is_string()) vr.keywords.push_back(kw.get<std::string>());
                                }
                            }
                            pass.vulkanVariants.push_back(std::move(vr));
                        }
                    }
                    sub.passes.push_back(std::move(pass));
                }
            }
            shader.subShaders.push_back(std::move(sub));
        }
    }
    return true;
}

} // namespace

const ParamConstantBufferMeta* ShaderPassMeta::findCommonCb(const std::string& cbName) const {
    for (const auto& cb : commonConstantBuffers) {
        if (cb.name == cbName) return &cb;
    }
    return nullptr;
}

const ParamConstantBufferMeta* ParamBlobData::findCb(const std::string& cbName) const {
    for (const auto& cb : constantBuffers) {
        if (cb.name == cbName) return &cb;
    }
    return nullptr;
}

const ParamDescriptorSetMeta* ParamBlobData::findSet(std::int32_t setId) const {
    for (const auto& ds : descriptorSets) {
        if (ds.setId == setId) return &ds;
    }
    return nullptr;
}

bool EffectPackage::anySoloActive() const {
    for (const auto& n : nodes) {
        if (!n.deletedInEdit && n.solo) return true;
    }
    return false;
}

bool EffectPackage::isNodeEffectiveVisible(std::int32_t nodeIdx) const {
    if (nodeIdx < 0 || static_cast<std::size_t>(nodeIdx) >= nodes.size()) return false;
    const bool soloMode = anySoloActive();
    if (soloMode) {
        bool foundSolo = false;
        for (std::int32_t cur = nodeIdx; cur >= 0; cur = nodes[static_cast<std::size_t>(cur)].parentIndex) {
            const auto& n = nodes[static_cast<std::size_t>(cur)];
            if (n.deletedInEdit || !n.visible || !n.activeSelf) return false;
            if (n.solo) foundSolo = true;
        }
        return foundSolo;
    }
    for (std::int32_t cur = nodeIdx; cur >= 0; cur = nodes[static_cast<std::size_t>(cur)].parentIndex) {
        const auto& n = nodes[static_cast<std::size_t>(cur)];
        if (n.deletedInEdit || !n.visible || !n.activeSelf) return false;
    }
    return true;
}

bool EffectPackage::isNodeRenderableForFrame(std::int32_t nodeIdx, const std::vector<bool>* animActive) const {
    if (nodeIdx < 0 || static_cast<std::size_t>(nodeIdx) >= nodes.size()) return false;
    const bool soloMode = anySoloActive();
    bool foundSolo = false;
    for (std::int32_t cur = nodeIdx; cur >= 0; cur = nodes[static_cast<std::size_t>(cur)].parentIndex) {
        const std::size_t u = static_cast<std::size_t>(cur);
        const auto& n = nodes[u];
        const bool isActive = (animActive != nullptr && u < animActive->size()) ? (*animActive)[u] : n.activeSelf;
        if (n.deletedInEdit || !n.visible || !isActive) return false;
        if (n.solo) foundSolo = true;
    }
    return !soloMode || foundSolo;
}

std::int32_t EffectPackage::duplicateEmitterNode(std::int32_t sourceIdx) {
    if (sourceIdx < 0 || static_cast<std::size_t>(sourceIdx) >= nodes.size()) return -1;
    if (sourceIdx == rootNodeIndex || nodes[static_cast<std::size_t>(sourceIdx)].deletedInEdit) return -1;

    const SceneNode src = nodes[static_cast<std::size_t>(sourceIdx)];
    SceneNode copy = src;
    copy.isCloned = true;
    copy.deletedInEdit = false;
    copy.solo = false;
    copy.childIndices.clear();
    copy.templateNodeIdentity = src.isCloned ? src.templateNodeIdentity : src.identity;
    copy.templateTransformIdentity = src.isCloned ? src.templateTransformIdentity : src.transformIdentity;
    copy.templatePsIdentity = src.isCloned ? src.templatePsIdentity : src.particleSystem.identity;
    copy.templatePrIdentity = src.isCloned ? src.templatePrIdentity : src.particleRenderer.identity;

    // Pick unique synthetic cab:pathId identities that do not collide with any existing node/component
    std::string cab = "EFF_SYNTH";
    if (const auto colon = src.identity.rfind(':'); colon != std::string::npos) {
        cab = src.identity.substr(0, colon);
    }
    auto idUsed = [&](const std::string& cand) {
        for (const auto& n : nodes) {
            if (n.identity == cand || n.transformIdentity == cand ||
                n.particleSystem.identity == cand || n.particleRenderer.identity == cand) {
                return true;
            }
        }
        return false;
    };
    std::int64_t nextSeq = -900000000000000000LL - static_cast<std::int64_t>(nodes.size()) * 16LL;
    auto allocId = [&]() -> std::string {
        while (true) {
            const std::string cand = cab + ":" + std::to_string(nextSeq--);
            if (!idUsed(cand)) return cand;
        }
    };

    copy.identity = allocId();
    copy.transformIdentity = allocId();
    copy.gameObjectJsonPath.clear();
    copy.transformJsonPath.clear();
    if (copy.hasParticleSystem) {
        copy.particleSystem.identity = allocId();
        copy.particleSystem.objectJsonPath.clear();
        copy.particleSystem.isSubEmitterTarget = false;
    }
    if (copy.hasParticleRenderer) {
        copy.particleRenderer.identity = allocId();
        copy.particleRenderer.objectJsonPath.clear();
    }

    // Generate distinct friendly name
    std::string baseName = src.name.empty() ? "Emitter" : src.name;
    for (int k = 1; k <= 999; ++k) {
        const std::string cand = baseName + "_复制" + std::to_string(k);
        bool exists = false;
        for (const auto& n : nodes) {
            if (!n.deletedInEdit && n.name == cand) { exists = true; break; }
        }
        if (!exists) { copy.name = cand; break; }
    }

    const std::int32_t newIdx = static_cast<std::int32_t>(nodes.size());
    nodes.push_back(std::move(copy));
    if (nodes[static_cast<std::size_t>(newIdx)].parentIndex >= 0 &&
        static_cast<std::size_t>(nodes[static_cast<std::size_t>(newIdx)].parentIndex) < nodes.size()) {
        nodes[static_cast<std::size_t>(nodes[static_cast<std::size_t>(newIdx)].parentIndex)].childIndices.push_back(newIdx);
    }
    recomputeWorldMatrices();
    return newIdx;
}

std::int32_t EffectPackage::createEmptyGroupNode(std::int32_t parentIdx, const std::string& desiredName) {
    if (nodes.empty()) return -1;
    std::int32_t pIdx = (parentIdx >= 0 && static_cast<std::size_t>(parentIdx) < nodes.size() &&
                         !nodes[static_cast<std::size_t>(parentIdx)].deletedInEdit)
        ? parentIdx
        : rootNodeIndex;
    if (pIdx < 0 || static_cast<std::size_t>(pIdx) >= nodes.size()) pIdx = 0;

    SceneNode grp;
    std::string cab = "EFF_LOCAL";
    if (const auto colon = nodes[static_cast<std::size_t>(pIdx)].identity.rfind(':'); colon != std::string::npos) {
        cab = nodes[static_cast<std::size_t>(pIdx)].identity.substr(0, colon);
    }
    std::int64_t nextSeq = -950000000000000000LL - static_cast<std::int64_t>(nodes.size()) * 8LL;
    auto allocLocal = [&]() { return cab + ":" + std::to_string(nextSeq--); };
    grp.identity = allocLocal();
    grp.transformIdentity = allocLocal();
    grp.parentTransformIdentity = nodes[static_cast<std::size_t>(pIdx)].transformIdentity;
    grp.parentIndex = pIdx;
    grp.isCloned = false; // Local preview organizer node
    grp.activeSelf = true;
    grp.visible = true;

    std::string baseName = desiredName.empty() ? "Group" : desiredName;
    for (int k = 1; k <= 999; ++k) {
        const std::string cand = (k == 1 && !desiredName.empty()) ? baseName : (baseName + "_" + std::to_string(k));
        bool exists = false;
        for (const auto& n : nodes) {
            if (!n.deletedInEdit && n.name == cand) { exists = true; break; }
        }
        if (!exists) { grp.name = cand; break; }
    }

    const std::int32_t newIdx = static_cast<std::int32_t>(nodes.size());
    nodes.push_back(std::move(grp));
    nodes[static_cast<std::size_t>(pIdx)].childIndices.push_back(newIdx);
    recomputeWorldMatrices();
    return newIdx;
}

bool EffectPackage::markNodeDeleted(std::int32_t nodeIdx, bool deleted) {
    if (nodeIdx < 0 || static_cast<std::size_t>(nodeIdx) >= nodes.size()) return false;
    if (nodeIdx == rootNodeIndex) return false;
    auto markRec = [&](auto& self, std::int32_t idx) -> void {
        if (idx < 0 || static_cast<std::size_t>(idx) >= nodes.size()) return;
        auto& n = nodes[static_cast<std::size_t>(idx)];
        n.deletedInEdit = deleted;
        if (deleted) n.solo = false;
        for (std::int32_t ch : n.childIndices) self(self, ch);
    };
    markRec(markRec, nodeIdx);
    return true;
}

void EffectPackage::recomputeWorldMatrices() {
    auto update = [this](auto& self, std::int32_t idx, const glm::mat4& parentMat) -> void {
        auto& n = nodes[static_cast<std::size_t>(idx)];
        const glm::mat4 t = glm::translate(glm::mat4(1.0f), n.localPosition);
        const glm::mat4 r = glm::mat4_cast(n.localRotation);
        const glm::mat4 s = glm::scale(glm::mat4(1.0f), n.localScale);
        n.worldMatrix = parentMat * (t * r * s);
        for (std::int32_t child : n.childIndices) {
            self(self, child, n.worldMatrix);
        }
    };
    if (rootNodeIndex >= 0 && static_cast<std::size_t>(rootNodeIndex) < nodes.size()) {
        update(update, rootNodeIndex, glm::mat4(1.0f));
    } else {
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            if (nodes[i].parentIndex < 0) update(update, static_cast<std::int32_t>(i), glm::mat4(1.0f));
        }
    }
}

void EffectPackage::computeContentBounds(glm::vec3& outMin, glm::vec3& outMax) const {
    glm::vec3 mn(1e9f), mx(-1e9f);
    bool any = false;
    auto expandPoint = [&](const glm::vec3& p, float r) {
        mn = glm::min(mn, p - glm::vec3(r));
        mx = glm::max(mx, p + glm::vec3(r));
        any = true;
    };
    for (const auto& n : nodes) {
        if (n.deletedInEdit) continue;
        if (!n.hasParticleRenderer && !n.hasParticleSystem && !n.hasMeshRenderer) continue;
        const glm::vec3 worldPos = glm::vec3(n.worldMatrix[3]);
        const float sx = glm::length(glm::vec3(n.worldMatrix[0]));
        const float sy = glm::length(glm::vec3(n.worldMatrix[1]));
        const float sz = glm::length(glm::vec3(n.worldMatrix[2]));
        const float maxScale = std::max({sx, sy, sz, 0.25f});
        float pad = 0.5f * maxScale;
        if (n.hasParticleSystem) {
            pad = std::max(pad, n.particleSystem.startSize * maxScale * 0.6f);
        }
        expandPoint(worldPos, pad);
    }
    if (!any && !meshes.empty()) {
        outMin = meshes.front().boundsMin;
        outMax = meshes.front().boundsMax;
        return;
    }
    if (!any) {
        outMin = glm::vec3(-1.0f, 0.0f, -1.0f);
        outMax = glm::vec3(1.0f, 2.0f, 1.0f);
        return;
    }
    outMin = mn;
    outMax = mx;
}

bool EffectPackageLoader::loadTexBin(const std::filesystem::path& path, TextureAsset& out, std::string& error) {
    std::vector<std::uint8_t> raw;
    if (!readFileBytes(path, raw, error)) return false;
    BinReader r(raw);
    char magic[8]{};
    std::int32_t ver = 0;
    std::int32_t payloadBytes = 0;
    if (!r.readBytes(magic, 8) || std::memcmp(magic, "EFFTEXB1", 8) != 0 ||
        !r.read(ver) || ver != 1 ||
        !r.read(out.width) || !r.read(out.height) || !r.read(out.textureFormat) ||
        !r.read(out.dimension) || !r.read(out.mipCount) || !r.read(out.imageCount) ||
        !r.read(out.colorSpace) || !r.read(out.filterMode) || !r.read(out.aniso) ||
        !r.read(out.mipBias) || !r.read(out.wrapU) || !r.read(out.wrapV) ||
        !r.read(out.wrapW) || !r.read(payloadBytes) || payloadBytes < 0 ||
        !r.canRead(static_cast<std::size_t>(payloadBytes))) {
        error = "Corrupt EFFTEXB1 header in " + path.string();
        return false;
    }
    out.payload.resize(static_cast<std::size_t>(payloadBytes));
    r.readBytes(out.payload.data(), out.payload.size());
    out.filePath = path;
    return true;
}

bool EffectPackageLoader::loadMeshBin(const std::filesystem::path& path, MeshAsset& out, std::string& error) {
    std::vector<std::uint8_t> raw;
    if (!readFileBytes(path, raw, error)) return false;
    BinReader r(raw);
    char magic[8]{};
    std::int32_t ver = 0;
    std::uint32_t vCount = 0, iCount = 0, attrMask = 0, uvMask = 0;
    std::array<std::int32_t, 8> uvDims{};
    std::int32_t subCount = 0;
    if (!r.readBytes(magic, 8) || std::memcmp(magic, "EFFMSHB1", 8) != 0 ||
        !r.read(ver) || ver != 1 ||
        !r.read(vCount) || !r.read(iCount) || !r.read(attrMask) || !r.read(uvMask) ||
        !r.readBytes(uvDims.data(), sizeof(uvDims)) ||
        !r.read(out.boundsMin) || !r.read(out.boundsMax) ||
        !r.read(subCount) || subCount < 0) {
        error = "Corrupt EFFMSHB1 header in " + path.string();
        return false;
    }

    out.submeshes.resize(static_cast<std::size_t>(subCount));
    for (int s = 0; s < subCount; ++s) {
        auto& sub = out.submeshes[static_cast<std::size_t>(s)];
        if (!r.read(sub.firstIndex) || !r.read(sub.indexCount) || !r.read(sub.topology) ||
            !r.read(sub.baseVertex) || !r.read(sub.firstVertex) || !r.read(sub.vertexCount) ||
            !r.read(sub.boundsMin) || !r.read(sub.boundsMax)) {
            error = "Truncated submesh table in " + path.string();
            return false;
        }
    }

    out.indices.resize(iCount);
    if (!r.readBytes(out.indices.data(), static_cast<std::size_t>(iCount) * sizeof(std::uint32_t))) {
        error = "Truncated mesh indices in " + path.string();
        return false;
    }

    out.vertices.assign(vCount, VfxVertex{});
    std::vector<float> tmp;
    auto readFloats = [&](std::size_t elems) -> bool {
        tmp.resize(elems);
        return r.readBytes(tmp.data(), elems * sizeof(float));
    };

    if (!readFloats(static_cast<std::size_t>(vCount) * 3)) {
        error = "Truncated positions in " + path.string();
        return false;
    }
    for (std::uint32_t v = 0; v < vCount; ++v) {
        out.vertices[v].pos = {tmp[v * 3 + 0], tmp[v * 3 + 1], tmp[v * 3 + 2]};
    }
    if (attrMask & 1u) {
        if (!readFloats(static_cast<std::size_t>(vCount) * 3)) return false;
        for (std::uint32_t v = 0; v < vCount; ++v) {
            out.vertices[v].normal = {tmp[v * 3 + 0], tmp[v * 3 + 1], tmp[v * 3 + 2], 0.0f};
        }
    }
    if (attrMask & 2u) {
        if (!readFloats(static_cast<std::size_t>(vCount) * 4)) return false;
        for (std::uint32_t v = 0; v < vCount; ++v) {
            out.vertices[v].tangent = {tmp[v * 4 + 0], tmp[v * 4 + 1], tmp[v * 4 + 2], tmp[v * 4 + 3]};
        }
    }
    if (attrMask & 4u) {
        if (!readFloats(static_cast<std::size_t>(vCount) * 4)) return false;
        for (std::uint32_t v = 0; v < vCount; ++v) {
            out.vertices[v].color = {tmp[v * 4 + 0], tmp[v * 4 + 1], tmp[v * 4 + 2], tmp[v * 4 + 3]};
        }
    }
    for (int u = 0; u < 8; ++u) {
        if ((uvMask & (1u << u)) == 0) continue;
        const int dim = std::max(1, uvDims[u]);
        if (!readFloats(static_cast<std::size_t>(vCount) * static_cast<std::size_t>(dim))) return false;
        if (u == 0) {
            for (std::uint32_t v = 0; v < vCount; ++v) {
                out.vertices[v].uv01.x = tmp[v * dim + 0];
                out.vertices[v].uv01.y = dim >= 2 ? tmp[v * dim + 1] : 0.0f;
            }
        } else if (u == 1) {
            for (std::uint32_t v = 0; v < vCount; ++v) {
                out.vertices[v].uv01.z = tmp[v * dim + 0];
                out.vertices[v].uv01.w = dim >= 2 ? tmp[v * dim + 1] : 0.0f;
            }
        } else if (u == 2) {
            out.uv2.resize(vCount, glm::vec4(0.0f));
            for (std::uint32_t v = 0; v < vCount; ++v) {
                out.uv2[v].x = tmp[v * dim + 0];
                out.uv2[v].y = dim >= 2 ? tmp[v * dim + 1] : 0.0f;
                out.uv2[v].z = dim >= 3 ? tmp[v * dim + 2] : 0.0f;
                out.uv2[v].w = dim >= 4 ? tmp[v * dim + 3] : 0.0f;
            }
        } else if (u == 3) {
            out.uv3.resize(vCount, glm::vec4(0.0f));
            for (std::uint32_t v = 0; v < vCount; ++v) {
                out.uv3[v].x = tmp[v * dim + 0];
                out.uv3[v].y = dim >= 2 ? tmp[v * dim + 1] : 0.0f;
                out.uv3[v].z = dim >= 3 ? tmp[v * dim + 2] : 0.0f;
                out.uv3[v].w = dim >= 4 ? tmp[v * dim + 3] : 0.0f;
            }
        }
    }
    if ((attrMask & 8u) != 0u) {
        std::vector<std::int32_t> bi(static_cast<std::size_t>(vCount) * 4u, 0);
        if (!r.readBytes(bi.data(), bi.size() * sizeof(std::int32_t))) return false;
        if (!readFloats(static_cast<std::size_t>(vCount) * 4u)) return false;
        out.skinBoneIndices.resize(vCount, glm::ivec4(0));
        out.skinBoneWeights.resize(vCount, glm::vec4(0.0f));
        for (std::uint32_t v = 0; v < vCount; ++v) {
            out.skinBoneIndices[v] = {bi[v * 4 + 0], bi[v * 4 + 1], bi[v * 4 + 2], bi[v * 4 + 3]};
            out.skinBoneWeights[v] = {tmp[v * 4 + 0], tmp[v * 4 + 1], tmp[v * 4 + 2], tmp[v * 4 + 3]};
        }
    }
    out.filePath = path;
    return true;
}

ParamBlobData EffectPackageLoader::parseParamBlobJson(const nlohmann::json& j) {
    ParamBlobData data;
    data.version = readIntKey(j, "version", 0);
    if (j.contains("constantBuffers") && j["constantBuffers"].is_array()) {
        for (const auto& cbj : j["constantBuffers"]) {
            data.constantBuffers.push_back(parseConstantBufferJson(cbj));
        }
    }
    if (j.contains("descriptorSets") && j["descriptorSets"].is_array()) {
        for (const auto& dsj : j["descriptorSets"]) {
            ParamDescriptorSetMeta ds;
            ds.name = readStringKey(dsj, "name");
            ds.setId = readIntKey(dsj, "setId", 0);
            ds.maxBindingIndex = readIntKey(dsj, "maxBindingIndex", 0);
            if (dsj.contains("bindings") && dsj["bindings"].is_array()) {
                for (const auto& bj : dsj["bindings"]) {
                    ParamBindingMeta b;
                    b.name = readStringKey(bj, "name");
                    b.binding = readIntKey(bj, "binding", 0);
                    b.descriptorType = readIntKey(bj, "descriptorType", 0);
                    b.arrayOrStage = bj.contains("arrayOrStage") && bj["arrayOrStage"].is_number() ? bj["arrayOrStage"].get<std::uint32_t>() : 0u;
                    b.packedInfo = bj.contains("packedInfo") && bj["packedInfo"].is_number() ? bj["packedInfo"].get<std::uint32_t>() : 0u;
                    ds.bindings.push_back(std::move(b));
                }
            }
            data.descriptorSets.push_back(std::move(ds));
        }
    }
    return data;
}

bool EffectPackageLoader::loadParamBlobJson(const std::filesystem::path& path, ParamBlobData& out, std::string& error) {
    nlohmann::json j;
    if (!readJsonFile(path, j, error)) return false;
    out = parseParamBlobJson(j);
    return true;
}

bool EffectPackageLoader::parseParamBlobBinary(std::span<const std::uint8_t> bytes, ParamBlobData& out, std::string& error) {
    BinReader r(bytes);
    std::int32_t numCb = 0;
    if (!r.read(out.version) || out.version != 202506210 || !r.read(numCb) || numCb < 0) {
        error = "Invalid binary ParamBlob header";
        return false;
    }
    auto readMember = [&](ParamMemberMeta& m) -> bool {
        return r.readAlignedString(m.name) && r.read(m.type) && r.read(m.rows) &&
               r.read(m.cols) && r.read(m.arraySize) && r.read(m.flags) && r.read(m.byteOffset);
    };
    out.constantBuffers.resize(static_cast<std::size_t>(numCb));
    for (int c = 0; c < numCb; ++c) {
        auto& cb = out.constantBuffers[static_cast<std::size_t>(c)];
        std::int32_t np = 0, ns = 0;
        if (!r.readAlignedString(cb.name) || !r.read(cb.size) || !r.read(np) || np < 0) return false;
        cb.params.resize(static_cast<std::size_t>(np));
        for (int p = 0; p < np; ++p) {
            if (!readMember(cb.params[static_cast<std::size_t>(p)])) return false;
        }
        if (!r.read(ns) || ns < 0) return false;
        for (int s = 0; s < ns; ++s) {
            std::string sName;
            std::int32_t off = 0, arr = 0, stride = 0, mc = 0;
            if (!r.readAlignedString(sName) || !r.read(off) || !r.read(arr) || !r.read(stride) || !r.read(mc) || mc < 0) return false;
            for (int m = 0; m < mc; ++m) {
                ParamMemberMeta dummy;
                if (!readMember(dummy)) return false;
            }
        }
    }
    std::int32_t nres = 0;
    if (!r.read(nres) || nres < 0) return false;
    for (int i = 0; i < nres; ++i) {
        std::string rName;
        std::int32_t rt = 0, a = 0, b = 0;
        std::uint32_t packed = 0;
        if (!r.readAlignedString(rName) || !r.read(rt) || !r.read(packed) || !r.read(a)) return false;
        if (rt == 0 && !r.read(b)) return false;
    }
    std::int32_t nds = 0;
    if (!r.read(nds) || nds < 0) return false;
    out.descriptorSets.resize(static_cast<std::size_t>(nds));
    for (int d = 0; d < nds; ++d) {
        auto& ds = out.descriptorSets[static_cast<std::size_t>(d)];
        std::int32_t nb = 0;
        if (!r.readAlignedString(ds.name) || !r.read(ds.setId) || !r.read(nb) || !r.read(ds.maxBindingIndex) || nb < 0)
            return false;
        ds.bindings.resize(static_cast<std::size_t>(nb));
        for (int b = 0; b < nb; ++b) {
            auto& bind = ds.bindings[static_cast<std::size_t>(b)];
            if (!r.readAlignedString(bind.name) || !r.read(bind.binding) ||
                !r.read(bind.descriptorType) || !r.read(bind.arrayOrStage) || !r.read(bind.packedInfo))
                return false;
        }
    }
    return r.remaining() == 0;
}

void EffectPackageLoader::packUnityPerMaterial(
    const ParamConstantBufferMeta& cb,
    const ShaderAsset* shader,
    const MaterialAsset& material,
    const std::map<std::string, TextureAsset>& texturesById,
    std::vector<std::uint8_t>& outBytes,
    const ParamConstantBufferMeta* commonCb) {
    const std::int32_t targetSize = std::max(cb.size, commonCb ? commonCb->size : 0);
    outBytes.assign(static_cast<std::size_t>(std::max(0, targetSize)), 0);
    if (outBytes.empty()) return;

    std::unordered_map<std::string, const ParamMemberMeta*> byName;
    if (commonCb != nullptr) {
        for (const auto& p : commonCb->params) byName[p.name] = &p;
    }
    for (const auto& p : cb.params) byName[p.name] = &p;

    // Seed engine per-object opacity default (=1.0) before material overrides.
    if (auto it = byName.find("_perObjOpacity"); it != byName.end()) {
        const float one = 1.0f;
        writeFloatMember(outBytes, *it->second, &one, 1);
    }

    // 1. Seed Shader default values
    if (shader != nullptr) {
        for (const auto& sp : shader->properties) {
            if (auto it = byName.find(sp.name); it != byName.end()) {
                const int cnt = (sp.type == 0 || sp.type == 1) ? 4 : 1;
                writeFloatMember(outBytes, *it->second, sp.defValue.data(), static_cast<std::size_t>(cnt));
            }
            if (sp.type == 4) {
                const float defaultSt[4] = {1.0f, 1.0f, 0.0f, 0.0f};
                if (auto st = byName.find(sp.name + "_ST"); st != byName.end()) {
                    writeFloatMember(outBytes, *st->second, defaultSt, 4);
                }
                const float defaultTexel[4] = {1.0f / 64.0f, 1.0f / 64.0f, 64.0f, 64.0f};
                if (auto ts = byName.find(sp.name + "_TexelSize"); ts != byName.end()) {
                    writeFloatMember(outBytes, *ts->second, defaultTexel, 4);
                }
            }
        }
    }

    // 2. Apply Material scalar floats, ints, and vec4 colors
    for (const auto& [name, val] : material.floatProps) {
        if (auto it = byName.find(name); it != byName.end()) {
            writeFloatMember(outBytes, *it->second, &val, 1);
        }
    }
    for (const auto& [name, val] : material.intProps) {
        if (auto it = byName.find(name); it != byName.end()) {
            const float fval = static_cast<float>(val);
            writeFloatMember(outBytes, *it->second, &fval, 1);
        }
    }
    for (const auto& [name, vec] : material.colorProps) {
        if (auto it = byName.find(name); it != byName.end()) {
            writeFloatMember(outBytes, *it->second, &vec.x, 4);
        }
    }

    // 3. Apply Texture _ST and _TexelSize
    for (const auto& tp : material.texProps) {
        const float st[4] = {tp.scale.x, tp.scale.y, tp.offset.x, tp.offset.y};
        if (auto it = byName.find(tp.name + "_ST"); it != byName.end()) {
            writeFloatMember(outBytes, *it->second, st, 4);
        }
        if (auto tit = texturesById.find(tp.textureIdentity); tit != texturesById.end() &&
            tit->second.width > 0 && tit->second.height > 0) {
            const float w = static_cast<float>(tit->second.width);
            const float h = static_cast<float>(tit->second.height);
            const float texel[4] = {1.0f / w, 1.0f / h, w, h};
            if (auto ts = byName.find(tp.name + "_TexelSize"); ts != byName.end()) {
                writeFloatMember(outBytes, *ts->second, texel, 4);
            }
        }
    }
}

bool EffectPackageLoader::loadPackage(const std::filesystem::path& efffxDir, EffectPackage& out, std::string& error) {
    out = EffectPackage{};
    out.rootDir = efffxDir;

    nlohmann::json effectJson, runtimeJson;
    if (!readJsonFile(efffxDir / "effect.json", effectJson, error)) return false;
    if (!readJsonFile(efffxDir / "runtime" / "runtime-assets.json", runtimeJson, error)) return false;

    out.prefabPath = readStringKey(effectJson, "prefab");
    out.rootIdentity = readStringKey(effectJson, "root");

    // Load binary assets from runtime-assets.json
    for (const auto& t : runtimeJson.value("textures", nlohmann::json::array())) {
        if (t.contains("error") || !t.contains("file") || !t["file"].is_string()) continue;
        TextureAsset tex;
        tex.identity = readStringKey(t, "identity");
        tex.name = readStringKey(t, "name");
        tex.textureFormatName = readStringKey(t, "textureFormatName");
        std::string texErr;
        if (loadTexBin(efffxDir / t["file"].get<std::string>(), tex, texErr)) {
            out.textureIndexById[tex.identity] = out.textures.size();
            out.textures.push_back(std::move(tex));
        } else {
            out.warnings.push_back(texErr);
        }
    }

    for (const auto& m : runtimeJson.value("meshes", nlohmann::json::array())) {
        if (m.contains("error") || !m.contains("file") || !m["file"].is_string()) continue;
        MeshAsset mesh;
        mesh.identity = readStringKey(m, "identity");
        mesh.name = readStringKey(m, "name");
        std::string meshErr;
        if (loadMeshBin(efffxDir / m["file"].get<std::string>(), mesh, meshErr)) {
            out.meshIndexById[mesh.identity] = out.meshes.size();
            out.meshes.push_back(std::move(mesh));
        } else {
            out.warnings.push_back(meshErr);
        }
    }

    for (const auto& s : runtimeJson.value("shaders", nlohmann::json::array())) {
        if (s.contains("error") || !s.contains("file") || !s["file"].is_string()) continue;
        ShaderAsset shader;
        shader.identity = readStringKey(s, "identity");
        shader.name = readStringKey(s, "name");
        shader.metadataPath = efffxDir / s["file"].get<std::string>();
        if (s.contains("vkBlobContainer") && s["vkBlobContainer"].is_string()) {
            shader.vkBlobPath = efffxDir / s["vkBlobContainer"].get<std::string>();
        }
        std::string shErr;
        if (readShaderMetadata(shader.metadataPath, shader, shErr)) {
            out.shaderIndexById[shader.identity] = out.shaders.size();
            out.shaders.push_back(std::move(shader));
        } else {
            out.warnings.push_back(shErr);
        }
    }

    for (const auto& a : runtimeJson.value("animations", nlohmann::json::array())) {
        if (a.contains("error") || !a.contains("file") || !a["file"].is_string()) continue;
        EffectAnimClip clip;
        std::string animErr;
        if (AnimationEvaluator::loadEffectAnimJson(efffxDir / a["file"].get<std::string>(),
                                                   readStringKey(a, "identity"),
                                                   clip,
                                                   animErr)) {
            out.animations.push_back(std::move(clip));
        } else {
            out.warnings.push_back(animErr);
        }
    }

    for (const auto& mj : runtimeJson.value("materials", nlohmann::json::array())) {
        MaterialAsset mat;
        mat.identity = readStringKey(mj, "identity");
        mat.name = readStringKey(mj, "name");
        mat.shaderIdentity = readStringKey(mj, "shaderIdentity");
        mat.renderQueue = readIntKey(mj, "renderQueue", 3000);
        for (const auto& kw : mj.value("validKeywords", nlohmann::json::array())) {
            if (kw.is_string()) mat.validKeywords.push_back(kw.get<std::string>());
        }
        mat.liveKeywords = mat.validKeywords;
        for (const auto& dp : mj.value("disabledPasses", nlohmann::json::array())) {
            if (dp.is_string()) mat.disabledPasses.push_back(dp.get<std::string>());
        }
        for (const auto& fp : mj.value("floatProps", nlohmann::json::array())) {
            const std::string key = readStringKey(fp, "first");
            if (!key.empty() && fp.contains("second") && fp["second"].is_number())
                mat.floatProps[key] = fp["second"].get<float>();
        }
        for (const auto& ip : mj.value("intProps", nlohmann::json::array())) {
            const std::string key = readStringKey(ip, "first");
            if (!key.empty() && ip.contains("second") && ip["second"].is_number())
                mat.intProps[key] = ip["second"].get<std::int32_t>();
        }
        for (const auto& cp : mj.value("colorProps", nlohmann::json::array())) {
            const std::string key = readStringKey(cp, "first");
            if (!key.empty() && cp.contains("second"))
                mat.colorProps[key] = readColor(cp["second"]);
        }
        for (const auto& tp : mj.value("texProps", nlohmann::json::array())) {
            MaterialTexProp prop;
            prop.name = readStringKey(tp, "name");
            prop.textureIdentity = readStringKey(tp, "textureIdentity");
            if (tp.contains("scale") && tp["scale"].is_object())
                prop.scale = {readFloatKey(tp["scale"], "x", 1.0f), readFloatKey(tp["scale"], "y", 1.0f)};
            if (tp.contains("offset") && tp["offset"].is_object())
                prop.offset = {readFloatKey(tp["offset"], "x", 0.0f), readFloatKey(tp["offset"], "y", 0.0f)};
            prop.uvSetIndex = readIntKey(tp, "uvSetIndex", 0);
            mat.texProps.push_back(std::move(prop));
        }
        for (const auto& mv : mj.value("matchedVariants", nlohmann::json::array())) {
            MaterialPassVariant v;
            v.subShaderIndex = readIntKey(mv, "subShaderIndex", 0);
            v.subShaderLod = readIntKey(mv, "subShaderLod", 0);
            v.passIndex = readIntKey(mv, "passIndex", 0);
            v.passName = readStringKey(mv, "passName");
            v.blobIndex = readIntKey(mv, "blobIndex", -1);
            v.paramBlobIndex = readIntKey(mv, "paramBlobIndex", -1);
            for (const auto& kw : mv.value("matchedKeywords", nlohmann::json::array())) {
                if (kw.is_string()) v.matchedKeywords.push_back(kw.get<std::string>());
            }
            if (mv.contains("vertexSpv") && mv["vertexSpv"].is_string())
                v.vertexSpvPath = efffxDir / mv["vertexSpv"].get<std::string>();
            if (mv.contains("fragmentSpv") && mv["fragmentSpv"].is_string())
                v.fragmentSpvPath = efffxDir / mv["fragmentSpv"].get<std::string>();
            if (mv.contains("paramJson") && mv["paramJson"].is_string()) {
                const std::string pRel = mv["paramJson"].get<std::string>();
                v.paramJsonPath = efffxDir / pRel;
                if (!out.paramBlobsByFile.contains(pRel)) {
                    ParamBlobData pbd;
                    std::string pbErr;
                    if (loadParamBlobJson(v.paramJsonPath, pbd, pbErr)) {
                        out.paramBlobsByFile.emplace(pRel, std::move(pbd));
                    } else {
                        out.warnings.push_back(pbErr);
                    }
                }
            }
            mat.matchedVariants.push_back(std::move(v));
        }
        out.materialIndexById[mat.identity] = out.materials.size();
        out.materials.push_back(std::move(mat));
    }

    // Build object lookup map from effect.json to hydrate scene hierarchy, source JSON paths & particle components.
    std::unordered_map<std::string, const nlohmann::json*> objectRows;
    if (effectJson.contains("objects") && effectJson["objects"].is_array()) {
        for (const auto& obj : effectJson["objects"]) {
            const std::string id = readStringKey(obj, "identity");
            if (!id.empty()) objectRows[id] = &obj;
        }
    }
    for (auto& mat : out.materials) {
        if (auto oit = objectRows.find(mat.identity); oit != objectRows.end()) {
            mat.objectJsonPath = readStringKey(*oit->second, "data");
        }
        if (mat.objectJsonPath.empty()) continue;
        const std::filesystem::path matJsonFile = efffxDir / mat.objectJsonPath;
        if (!std::filesystem::exists(matJsonFile)) continue;

        nlohmann::json mjObj;
        std::string warn;
        if (!readJsonFile(matJsonFile, mjObj, warn)) continue;

        const std::int32_t rq = readIntKey(mjObj, "m_CustomRenderQueue", -1);
        if (rq >= 0) mat.renderQueue = rq;
        if (mjObj.contains("m_ValidKeywords") && mjObj["m_ValidKeywords"].is_array()) {
            mat.validKeywords.clear();
            for (const auto& kw : mjObj["m_ValidKeywords"]) {
                if (kw.is_string()) mat.validKeywords.push_back(kw.get<std::string>());
            }
            mat.liveKeywords = mat.validKeywords;
        }
        if (mjObj.contains("m_SavedProperties") && mjObj["m_SavedProperties"].is_object()) {
            const auto& sp = mjObj["m_SavedProperties"];
            for (const auto& kv : sp.value("m_Floats", nlohmann::json::array())) {
                const std::string key = readStringKey(kv, "first");
                if (!key.empty() && kv.contains("second") && kv["second"].is_number())
                    mat.floatProps[key] = kv["second"].get<float>();
            }
            for (const auto& kv : sp.value("m_Ints", nlohmann::json::array())) {
                const std::string key = readStringKey(kv, "first");
                if (!key.empty() && kv.contains("second") && kv["second"].is_number())
                    mat.intProps[key] = kv["second"].get<std::int32_t>();
            }
            for (const auto& kv : sp.value("m_Colors", nlohmann::json::array())) {
                const std::string key = readStringKey(kv, "first");
                if (!key.empty() && kv.contains("second"))
                    mat.colorProps[key] = readColor(kv["second"]);
            }
            for (const auto& kv : sp.value("m_TexEnvs", nlohmann::json::array())) {
                const std::string key = readStringKey(kv, "first");
                if (key.empty() || !kv.contains("second") || !kv["second"].is_object()) continue;
                for (auto& tp : mat.texProps) {
                    if (tp.name == key) {
                        if (kv["second"].contains("m_Scale") && kv["second"]["m_Scale"].is_object()) {
                            tp.scale = {readFloatKey(kv["second"]["m_Scale"], "x", 1.0f),
                                        readFloatKey(kv["second"]["m_Scale"], "y", 1.0f)};
                        }
                        if (kv["second"].contains("m_Offset") && kv["second"]["m_Offset"].is_object()) {
                            tp.offset = {readFloatKey(kv["second"]["m_Offset"], "x", 0.0f),
                                         readFloatKey(kv["second"]["m_Offset"], "y", 0.0f)};
                        }
                        break;
                    }
                }
            }
        }
    }

    const auto& vStreamsJson = runtimeJson.contains("particleVertexStreams")
        ? runtimeJson["particleVertexStreams"]
        : nlohmann::json::object();

    std::unordered_map<std::string, std::int32_t> nodeByTransform;
    const auto& hierarchy = effectJson.value("hierarchy", nlohmann::json::array());
    out.nodes.reserve(hierarchy.size());
    for (const auto& h : hierarchy) {
        SceneNode node;
        node.identity = readStringKey(h, "identity");
        node.name = readStringKey(h, "name");
        node.transformIdentity = readStringKey(h, "transform");
        node.parentTransformIdentity = readStringKey(h, "parent");

        if (auto it = objectRows.find(node.identity); it != objectRows.end()) {
            const std::string rel = readStringKey(*it->second, "data");
            if (!rel.empty()) {
                node.gameObjectJsonPath = rel;
                nlohmann::json goJson;
                std::string goErr;
                if (readJsonFile(efffxDir / rel, goJson, goErr)) {
                    node.activeSelf = readBoolKey(goJson, "m_IsActive", true);
                }
            }
        }

        if (auto it = objectRows.find(node.transformIdentity); it != objectRows.end()) {
            const std::string rel = readStringKey(*it->second, "data");
            if (!rel.empty()) {
                node.transformJsonPath = rel;
                nlohmann::json txJson;
                std::string txErr;
                if (readJsonFile(efffxDir / rel, txJson, txErr)) {
                    node.localPosition = readVec3(txJson.value("m_LocalPosition", nlohmann::json{}));
                    node.localRotation = readQuat(txJson.value("m_LocalRotation", nlohmann::json{}));
                    node.localScale = readVec3(txJson.value("m_LocalScale", nlohmann::json{}), glm::vec3(1.0f));
                }
            }
        }

        for (const auto& compIdJ : h.value("components", nlohmann::json::array())) {
            if (!compIdJ.is_string()) continue;
            const std::string compId = compIdJ.get<std::string>();
            auto oit = objectRows.find(compId);
            if (oit == objectRows.end()) continue;
            const auto& row = *oit->second;
            const int cid = readIntKey(row, "classId", 0);
            const std::string compRel = readStringKey(row, "data");
            if (compRel.empty()) continue;
            nlohmann::json compJson;
            std::string cErr;
            if (!readJsonFile(efffxDir / compRel, compJson, cErr)) continue;

            if (cid == 198) { // ParticleSystem
                node.hasParticleSystem = true;
                auto& ps = node.particleSystem;
                ps.identity = compId;
                ps.objectJsonPath = compRel;
                readParticleSystemModules(compJson, row, ps);
            } else if (cid == 199) { // ParticleSystemRenderer
                node.hasParticleRenderer = true;
                auto& pr = node.particleRenderer;
                pr.identity = compId;
                pr.objectJsonPath = compRel;
                pr.enabled = readBoolKey(compJson, "m_Enabled", true);
                pr.renderMode = readIntKey(compJson, "m_RenderMode", 0);
                pr.alignment = readIntKey(compJson, "m_RenderAlignment", 0);
                pr.sortingOrder = readIntKey(compJson, "m_SortingOrder", 0);
                pr.pivot = readVec3(compJson.value("m_Pivot", nlohmann::json{}));
                pr.flip = readVec3(compJson.value("m_Flip", nlohmann::json{}));
                pr.velocityScale = readFloatKey(compJson, "m_VelocityScale", 0.0f);
                pr.lengthScale = readFloatKey(compJson, "m_LengthScale", 2.0f);
                pr.meshIdentity = findRefByField(row, "$.m_Mesh");
                pr.materialIdentities = findRefsWithPrefix(row, "$.m_Materials[");
                if (vStreamsJson.contains(compId) && vStreamsJson[compId].contains("streams")) {
                    for (const auto& vs : vStreamsJson[compId]["streams"]) {
                        pr.vertexStreams.push_back({readIntKey(vs, "id", 0), readStringKey(vs, "name")});
                    }
                }
            } else if (cid == 33) { // MeshFilter
                node.staticMeshIdentity = findRefByField(row, "$.m_Mesh");
            } else if (cid == 23) { // MeshRenderer
                node.hasMeshRenderer = true;
                node.staticMaterialIdentities = findRefsWithPrefix(row, "$.m_Materials[");
            } else if (cid == 120) { // LineRenderer
                node.hasLineRenderer = true;
                auto& lr = node.lineRenderer;
                lr.enabled = readBoolKey(compJson, "m_Enabled", true);
                lr.sortingOrder = readIntKey(compJson, "m_SortingOrder", 0);
                lr.useWorldSpace = readBoolKey(compJson, "m_UseWorldSpace", false);
                lr.loop = readBoolKey(compJson, "m_Loop", false);
                lr.materialIdentities = findRefsWithPrefix(row, "$.m_Materials[");
                if (compJson.contains("m_Positions") && compJson["m_Positions"].is_array()) {
                    for (const auto& pj : compJson["m_Positions"]) {
                        lr.positions.push_back(readVec3(pj));
                    }
                }
                if (compJson.contains("m_Parameters") && compJson["m_Parameters"].is_object()) {
                    const auto& pm = compJson["m_Parameters"];
                    lr.widthMultiplier = readFloatKey(pm, "widthMultiplier", 0.05f);
                    lr.textureMode = readIntKey(pm, "textureMode", 0);
                    if (pm.contains("widthCurve")) lr.widthCurve = readAnimationCurve(pm["widthCurve"]);
                    if (pm.contains("colorGradient")) lr.colorGradient = readGradient(pm["colorGradient"]);
                }
            } else if (cid == 137) { // SkinnedMeshRenderer
                node.hasSkinnedMeshRenderer = true;
                auto& sr = node.skinnedMeshRenderer;
                sr.enabled = readBoolKey(compJson, "m_Enabled", true);
                sr.sortingOrder = readIntKey(compJson, "m_SortingOrder", 0);
                sr.meshIdentity = findRefByField(row, "$.m_Mesh");
                sr.materialIdentities = findRefsWithPrefix(row, "$.m_Materials[");
                sr.boneTransformIdentities = findRefsWithPrefix(row, "$.m_Bones[");
                sr.rootBoneIdentity = findRefByField(row, "$.m_RootBone");
            } else if (cid == 114) { // MonoBehaviour (EffectSetting / EffectAnimation / Endfield VFX scripts)
                const std::string scriptCls = row.contains("script") && row["script"].is_object()
                    ? readStringKey(row["script"], "class")
                    : readStringKey(row, "name");
                if (!scriptCls.empty() && scriptCls != "EffectSetting" && scriptCls != "EffectAnimation") {
                    node.scriptTags.push_back(scriptCls);
                }
                if (scriptCls == "EffectSetting" || compJson.contains("effectLogicCfg")) {
                    auto& es = out.effectSetting;
                    es.present = true;
                    es.identity = compId;
                    es.objectJsonPath = compRel;
                    es.enabled = readBoolKey(compJson, "m_Enabled", true);
                    es.bboxMode = readIntKey(compJson, "bboxMode", 0);
                    es.bboxMin = readVec3(compJson.value("bboxMin", nlohmann::json{}), glm::vec3(-1.0f));
                    es.bboxMax = readVec3(compJson.value("bboxMax", nlohmann::json{}), glm::vec3(1.0f));
                    if (compJson.contains("effectLogicCfg") && compJson["effectLogicCfg"].is_object()) {
                        const auto& lc = compJson["effectLogicCfg"];
                        es.isLoop = readBoolKey(lc, "isLoop", false);
                        es.duration = readFloatKey(lc, "duration", 5.0f);
                        es.randomDelay = readBoolKey(lc, "randomDelay", false);
                        es.delay = readFloatKey(lc, "delay", 0.0f);
                        es.fadeoutTime = readFloatKey(lc, "fadeoutTime", 0.0f);
                        es.timeScaleMode = readIntKey(lc, "timeScaleMode", 0);
                    }
                    if (compJson.contains("effectEntityRenderVfxCfg") && compJson["effectEntityRenderVfxCfg"].is_object()) {
                        const auto& vc = compJson["effectEntityRenderVfxCfg"];
                        if (vc.contains("vfxNames") && vc["vfxNames"].is_array()) {
                            for (const auto& vn : vc["vfxNames"]) {
                                if (vn.is_string()) {
                                    const std::string s = vn.get<std::string>();
                                    if (!s.empty()) es.referencedVfxNames.push_back(s);
                                }
                            }
                        }
                    }
                    es.cullDis = readFloatKey(compJson, "cullDis", 100.0f);
                    es.cullDisable = readBoolKey(compJson, "_isCullDisable", false);
                    es.grounded = readBoolKey(compJson, "grounded", false);
                } else if (scriptCls == "EffectAnimation" || compJson.contains("startAnimationClip")) {
                    auto& ea = out.effectAnimation;
                    ea.present = true;
                    ea.identity = compId;
                    ea.objectJsonPath = compRel;
                    ea.enabled = readBoolKey(compJson, "m_Enabled", true);
                    ea.isEnableChangeState = readBoolKey(compJson, "isEnableChangeState", false);
                    ea.startClipIdentity = findRefByField(row, "$.startAnimationClip");
                    ea.loopClipIdentity = findRefByField(row, "$.loopAnimationClip");
                    ea.endClipIdentity = findRefByField(row, "$.endAnimationClip");
                } else if (scriptCls == "VFXTrailRenderer" || (compJson.contains("timeLength") && compJson.contains("widthScale"))) {
                    node.hasVfxTrailRenderer = true;
                    auto& tr = node.vfxTrailRenderer;
                    tr.enabled = readBoolKey(compJson, "m_Enabled", true);
                    tr.delay = readFloatKey(compJson, "delay", 0.0f);
                    tr.duration = readFloatKey(compJson, "duration", 9999.0f);
                    tr.timeLength = std::max(0.02f, readFloatKey(compJson, "timeLength", 0.5f));
                    tr.widthScale = readFloatKey(compJson, "widthScale", 1.0f);
                    tr.textureMode = readIntKey(compJson, "textureMode", 0);
                    tr.useBladeDirMesh = readBoolKey(compJson, "useBladeDirMesh", false);
                    tr.bladeDirAxis = readIntKey(compJson, "bladeDirAxis", 0);
                    tr.bladeAnchor = readFloatKey(compJson, "bladeAnchor", 0.0f);
                    if (compJson.contains("widthCurve")) tr.widthCurve = readAnimationCurve(compJson["widthCurve"]);
                    if (compJson.contains("gradientColor")) tr.colorGradient = readGradient(compJson["gradientColor"]);
                } else if (scriptCls == "VFXBillBoard" || compJson.contains("billboardMode")) {
                    node.hasVfxBillboard = true;
                    node.billboardMode = readIntKey(compJson, "billboardMode", 0);
                    if (compJson.contains("rotation")) node.billboardRotationDeg = readVec3(compJson["rotation"]);
                } else if (scriptCls == "VFXFollowBoneTool" || compJson.contains("followRotation")) {
                    node.hasFollowBoneTool = true;
                    node.followBoneRotation = readBoolKey(compJson, "followRotation", true);
                }
            } else if (cid != 1 && cid != 4 && cid != 95 && cid != 108 && cid != 205) {
                const std::string typeName = readStringKey(row, "type");
                if (!typeName.empty()) {
                    node.scriptTags.push_back(typeName);
                }
            }
        }

        const std::int32_t idx = static_cast<std::int32_t>(out.nodes.size());
        if (!node.transformIdentity.empty()) nodeByTransform[node.transformIdentity] = idx;
        if (node.identity == out.rootIdentity) out.rootNodeIndex = idx;
        out.nodes.push_back(std::move(node));
    }

    for (std::size_t i = 0; i < out.nodes.size(); ++i) {
        if (!out.nodes[i].parentTransformIdentity.empty()) {
            if (auto pit = nodeByTransform.find(out.nodes[i].parentTransformIdentity); pit != nodeByTransform.end()) {
                out.nodes[i].parentIndex = pit->second;
                out.nodes[static_cast<std::size_t>(pit->second)].childIndices.push_back(static_cast<std::int32_t>(i));
            }
        }
    }

    // Resolve SubModule PPtr targets (ParticleSystem identity -> node index).
    std::unordered_map<std::string, std::int32_t> nodeByPsId;
    for (std::size_t i = 0; i < out.nodes.size(); ++i) {
        if (out.nodes[i].hasParticleSystem && !out.nodes[i].particleSystem.identity.empty()) {
            nodeByPsId[out.nodes[i].particleSystem.identity] = static_cast<std::int32_t>(i);
        }
    }
    for (auto& n : out.nodes) {
        if (!n.hasParticleSystem) continue;
        for (auto& se : n.particleSystem.subModule.subEmitters) {
            if (se.emitterIdentity.empty()) continue;
            if (auto it = nodeByPsId.find(se.emitterIdentity); it != nodeByPsId.end()) {
                se.targetNodeIndex = it->second;
                out.nodes[static_cast<std::size_t>(it->second)].particleSystem.isSubEmitterTarget = true;
            }
        }
    }

    out.recomputeWorldMatrices();
    return true;
}

} // namespace ev

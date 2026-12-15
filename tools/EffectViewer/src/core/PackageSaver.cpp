#include "core/PackageSaver.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <unordered_map>
#include <unordered_set>

#include <nlohmann/json.hpp>

namespace fs = std::filesystem;

namespace ev {
namespace {

bool readBinaryFile(const fs::path& p, std::string& outBytes, std::string& error) {
    std::ifstream in(p, std::ios::binary | std::ios::ate);
    if (!in) {
        error = "Failed opening file: " + p.string();
        return false;
    }
    const auto sz = in.tellg();
    if (sz < 0) {
        error = "Failed sizing file: " + p.string();
        return false;
    }
    outBytes.resize(static_cast<size_t>(sz));
    in.seekg(0, std::ios::beg);
    if (!outBytes.empty() && !in.read(outBytes.data(), static_cast<std::streamsize>(outBytes.size()))) {
        error = "Failed reading file: " + p.string();
        return false;
    }
    return true;
}

std::string sha256HexUpper(const std::string& bytes) {
    static constexpr std::array<uint32_t, 64> K = {
        0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
        0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
        0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
        0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
        0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
        0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
        0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
        0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
    };
    std::array<uint32_t, 8> h = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };
    const uint64_t bitLen = static_cast<uint64_t>(bytes.size()) * 8ULL;
    std::vector<uint8_t> padded(bytes.begin(), bytes.end());
    padded.push_back(0x80u);
    while ((padded.size() % 64) != 56) padded.push_back(0x00u);
    for (int i = 7; i >= 0; --i) {
        padded.push_back(static_cast<uint8_t>((bitLen >> (i * 8)) & 0xFFu));
    }

    auto rotr = [](uint32_t x, uint32_t n) -> uint32_t { return (x >> n) | (x << (32u - n)); };
    for (size_t off = 0; off < padded.size(); off += 64) {
        std::array<uint32_t, 64> w{};
        for (int i = 0; i < 16; ++i) {
            w[i] = (static_cast<uint32_t>(padded[off + i * 4]) << 24) |
                   (static_cast<uint32_t>(padded[off + i * 4 + 1]) << 16) |
                   (static_cast<uint32_t>(padded[off + i * 4 + 2]) << 8) |
                   static_cast<uint32_t>(padded[off + i * 4 + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            const uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            const uint32_t ch = (e & f) ^ ((~e) & g);
            const uint32_t temp1 = hh + S1 + ch + K[i] + w[i];
            const uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const uint32_t temp2 = S0 + maj;
            hh = g; g = f; f = e; e = d + temp1;
            d = c; c = b; b = a; a = temp1 + temp2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d;
        h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }

    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(64);
    for (uint32_t v : h) {
        for (int shift = 28; shift >= 0; shift -= 4) {
            out.push_back(kHex[(v >> shift) & 0xFu]);
        }
    }
    return out;
}

bool writeTextFile(const fs::path& p, const std::string& content, std::string& error) {
    std::error_code ec;
    if (p.has_parent_path()) fs::create_directories(p.parent_path(), ec);
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    if (!out) {
        error = "Failed writing file: " + p.string();
        return false;
    }
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    if (!out) {
        error = "Write error: " + p.string();
        return false;
    }
    return true;
}

void setFloatIfChanged(nlohmann::json& j, float newVal) {
    if (j.is_number() && std::abs(j.get<double>() - static_cast<double>(newVal)) <= 1e-6) {
        return;
    }
    j = newVal;
}

void setVec3IfChanged(nlohmann::json& j, const glm::vec3& v) {
    if (!j.is_object()) {
        j = nlohmann::json{{"x", v.x}, {"y", v.y}, {"z", v.z}};
        return;
    }
    setFloatIfChanged(j["x"], v.x);
    setFloatIfChanged(j["y"], v.y);
    setFloatIfChanged(j["z"], v.z);
}

void setQuatIfChanged(nlohmann::json& j, const glm::quat& q) {
    if (!j.is_object()) {
        j = nlohmann::json{{"x", q.x}, {"y", q.y}, {"z", q.z}, {"w", q.w}};
        return;
    }
    setFloatIfChanged(j["x"], q.x);
    setFloatIfChanged(j["y"], q.y);
    setFloatIfChanged(j["z"], q.z);
    setFloatIfChanged(j["w"], q.w);
}

void setColorIfChanged(nlohmann::json& j, const glm::vec4& c) {
    if (!j.is_object()) {
        j = nlohmann::json{{"r", c.r}, {"g", c.g}, {"b", c.b}, {"a", c.a}};
        return;
    }
    setFloatIfChanged(j["r"], c.r);
    setFloatIfChanged(j["g"], c.g);
    setFloatIfChanged(j["b"], c.b);
    setFloatIfChanged(j["a"], c.a);
}

void writeBoolPreservingType(nlohmann::json& parent, const char* key, bool val) {
    if (parent.contains(key) && parent[key].is_number_integer()) {
        parent[key] = val ? 1 : 0;
    } else {
        parent[key] = val;
    }
}

void updateMinMaxScalar(nlohmann::json& j, const char* key, float val) {
    if (!j.contains(key)) {
        j[key] = nlohmann::json{{"minMaxState", 0}, {"scalar", val}, {"minScalar", val}};
        return;
    }
    if (j[key].is_number()) {
        setFloatIfChanged(j[key], val);
    } else if (j[key].is_object()) {
        setFloatIfChanged(j[key]["scalar"], val);
    }
}

void writeAnimationCurve(nlohmann::json& j, const AnimationCurve& curve) {
    if (!j.is_object()) j = nlohmann::json::object();
    if (!j.contains("m_PreInfinity") || j["m_PreInfinity"].get<int>() != curve.preInfinity)
        j["m_PreInfinity"] = curve.preInfinity;
    if (!j.contains("m_PostInfinity") || j["m_PostInfinity"].get<int>() != curve.postInfinity)
        j["m_PostInfinity"] = curve.postInfinity;
    if (!j.contains("m_RotationOrder")) j["m_RotationOrder"] = 4;

    bool changed = !j.contains("m_Curve") || !j["m_Curve"].is_array() || j["m_Curve"].size() != curve.keys.size();
    if (!changed) {
        const auto& arr = j["m_Curve"];
        for (std::size_t i = 0; i < curve.keys.size(); ++i) {
            const auto& k = arr[i];
            if (!k.is_object() ||
                !k.contains("time") || std::abs(k["time"].get<double>() - curve.keys[i].time) > 1e-5 ||
                !k.contains("value") || std::abs(k["value"].get<double>() - curve.keys[i].value) > 1e-5 ||
                !k.contains("inSlope") || std::abs(k["inSlope"].get<double>() - curve.keys[i].inSlope) > 1e-5 ||
                !k.contains("outSlope") || std::abs(k["outSlope"].get<double>() - curve.keys[i].outSlope) > 1e-5) {
                changed = true;
                break;
            }
        }
    }
    if (!changed) return;

    nlohmann::json arr = nlohmann::json::array();
    for (std::size_t i = 0; i < curve.keys.size(); ++i) {
        nlohmann::json kf = (j.contains("m_Curve") && j["m_Curve"].is_array() && i < j["m_Curve"].size() && j["m_Curve"][i].is_object())
            ? j["m_Curve"][i]
            : nlohmann::json{{"weightedMode", 0}, {"inWeight", 0.33333334f}, {"outWeight", 0.33333334f}};
        setFloatIfChanged(kf["time"], curve.keys[i].time);
        setFloatIfChanged(kf["value"], curve.keys[i].value);
        setFloatIfChanged(kf["inSlope"], curve.keys[i].inSlope);
        setFloatIfChanged(kf["outSlope"], curve.keys[i].outSlope);
        arr.push_back(std::move(kf));
    }
    j["m_Curve"] = std::move(arr);
}

void writeMinMaxCurve(nlohmann::json& parent, const char* key, const MinMaxCurve& mc) {
    if (!parent.contains(key)) {
        parent[key] = nlohmann::json::object();
    }
    if (parent[key].is_number()) {
        setFloatIfChanged(parent[key], mc.scalar);
        return;
    }
    auto& obj = parent[key];
    if (!obj.contains("minMaxState") || obj["minMaxState"].get<int>() != mc.minMaxState)
        obj["minMaxState"] = mc.minMaxState;
    setFloatIfChanged(obj["scalar"], mc.scalar);
    setFloatIfChanged(obj["minScalar"], mc.minScalar);
    if (!mc.maxCurve.keys.empty() || obj.contains("maxCurve")) {
        writeAnimationCurve(obj["maxCurve"], mc.maxCurve);
    }
    if (!mc.minCurve.keys.empty() || obj.contains("minCurve")) {
        writeAnimationCurve(obj["minCurve"], mc.minCurve);
    }
}

void writeGradient(nlohmann::json& j, const Gradient& g) {
    if (!j.is_object()) j = nlohmann::json::object();
    if (!j.contains("m_Mode") || j["m_Mode"].get<int>() != g.mode) j["m_Mode"] = g.mode;
    const int nColor = static_cast<int>(std::min<std::size_t>(8u, g.colorKeys.size()));
    const int nAlpha = static_cast<int>(std::min<std::size_t>(8u, g.alphaKeys.size()));
    if (!j.contains("m_NumColorKeys") || j["m_NumColorKeys"].get<int>() != nColor) j["m_NumColorKeys"] = nColor;
    if (!j.contains("m_NumAlphaKeys") || j["m_NumAlphaKeys"].get<int>() != nAlpha) j["m_NumAlphaKeys"] = nAlpha;

    for (int i = 0; i < 8; ++i) {
        const std::string kName = "key" + std::to_string(i);
        const std::string cName = "ctime" + std::to_string(i);
        const std::string aName = "atime" + std::to_string(i);
        if (!j.contains(kName) || !j[kName].is_object()) {
            j[kName] = {{"r", 0.0f}, {"g", 0.0f}, {"b", 0.0f}, {"a", 0.0f}};
        }
        if (i < nColor) {
            setFloatIfChanged(j[kName]["r"], g.colorKeys[static_cast<std::size_t>(i)].color.r);
            setFloatIfChanged(j[kName]["g"], g.colorKeys[static_cast<std::size_t>(i)].color.g);
            setFloatIfChanged(j[kName]["b"], g.colorKeys[static_cast<std::size_t>(i)].color.b);
            const int ct = std::clamp(static_cast<int>(std::lround(g.colorKeys[static_cast<std::size_t>(i)].time * 65535.0f)), 0, 65535);
            if (!j.contains(cName) || j[cName].get<int>() != ct) j[cName] = ct;
        }
        if (i < nAlpha) {
            setFloatIfChanged(j[kName]["a"], g.alphaKeys[static_cast<std::size_t>(i)].alpha);
            const int at = std::clamp(static_cast<int>(std::lround(g.alphaKeys[static_cast<std::size_t>(i)].time * 65535.0f)), 0, 65535);
            if (!j.contains(aName) || j[aName].get<int>() != at) j[aName] = at;
        }
    }
}

void writeMinMaxGradient(nlohmann::json& parent, const char* key, const MinMaxGradient& mg) {
    if (!parent.contains(key) || !parent[key].is_object()) {
        parent[key] = nlohmann::json::object();
    }
    auto& obj = parent[key];
    if (!obj.contains("minMaxState") || obj["minMaxState"].get<int>() != mg.minMaxState)
        obj["minMaxState"] = mg.minMaxState;
    setColorIfChanged(obj["minColor"], mg.minColor);
    setColorIfChanged(obj["maxColor"], mg.maxColor);
    if (!mg.maxGradient.colorKeys.empty() || !mg.maxGradient.alphaKeys.empty() || obj.contains("maxGradient")) {
        writeGradient(obj["maxGradient"], mg.maxGradient);
    }
    if (!mg.minGradient.colorKeys.empty() || !mg.minGradient.alphaKeys.empty() || obj.contains("minGradient")) {
        writeGradient(obj["minGradient"], mg.minGradient);
    }
}

struct PendingObjectEdit {
    std::string identity;
    std::string relPath;
    fs::path absPath;
    std::string rawBaselineBytes;
    nlohmann::json after;
    bool effEditable = true;
};

std::string toLowerAscii(std::string s) {
    for (char& ch : s) {
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    }
    return s;
}

bool parseIdentityCabAndPid(const std::string& id, std::string& outCab, std::int64_t& outPid) {
    const auto colon = id.rfind(':');
    if (colon == std::string::npos || colon == 0 || colon + 1 >= id.size()) return false;
    outCab = id.substr(0, colon);
    try {
        std::size_t pos = 0;
        const std::string tail = id.substr(colon + 1);
        outPid = std::stoll(tail, &pos, 10);
        return pos == tail.size() && outPid != 0;
    } catch (...) {
        return false;
    }
}

nlohmann::json makePPtr(std::int64_t pathId) {
    return nlohmann::json{{"m_FileID", 0}, {"m_PathID", pathId}};
}

void patchTransformJson(nlohmann::json& after, const SceneNode& node) {
    setVec3IfChanged(after["m_LocalPosition"], node.localPosition);
    setQuatIfChanged(after["m_LocalRotation"], node.localRotation);
    setVec3IfChanged(after["m_LocalScale"], node.localScale);
}

void patchParticleSystemJson(nlohmann::json& after, const ParticleSystemData& ps, bool forceDisableEmission = false) {
    if (after.contains("m_Enabled")) writeBoolPreservingType(after, "m_Enabled", ps.enabled);
    setFloatIfChanged(after["lengthInSec"], ps.lengthInSec);
    writeBoolPreservingType(after, "looping", ps.looping);
    if (after.contains("prewarm") || ps.prewarm) writeBoolPreservingType(after, "prewarm", ps.prewarm);
    setFloatIfChanged(after["simulationSpeed"], ps.simulationSpeed);
    updateMinMaxScalar(after, "startDelay", ps.startDelay);

    if (after.contains("InitialModule") && after["InitialModule"].is_object()) {
        auto& im = after["InitialModule"];
        writeBoolPreservingType(im, "enabled", ps.enabled);
        if (im.contains("maxNumParticles") || ps.maxNumParticles != 1000) im["maxNumParticles"] = ps.maxNumParticles;
        writeBoolPreservingType(im, "size3D", ps.size3D);
        writeBoolPreservingType(im, "rotation3D", ps.rotation3D);
        MinMaxCurve lt = ps.startLifetimeCurve; lt.scalar = ps.startLifetime;
        MinMaxCurve sp = ps.startSpeedCurve; sp.scalar = ps.startSpeed;
        MinMaxCurve sz = ps.startSizeCurve; sz.scalar = ps.startSize;
        MinMaxGradient col = ps.startColorGradient; col.maxColor = ps.startColor;
        writeMinMaxCurve(im, "startLifetime", lt);
        writeMinMaxCurve(im, "startSpeed", sp);
        writeMinMaxCurve(im, "startSize", sz);
        if (ps.size3D || im.contains("startSizeY")) writeMinMaxCurve(im, "startSizeY", ps.startSizeYCurve);
        if (ps.size3D || im.contains("startSizeZ")) writeMinMaxCurve(im, "startSizeZ", ps.startSizeZCurve);
        if (ps.rotation3D || im.contains("startRotationX")) writeMinMaxCurve(im, "startRotationX", ps.startRotationXCurve);
        if (ps.rotation3D || im.contains("startRotationY")) writeMinMaxCurve(im, "startRotationY", ps.startRotationYCurve);
        if (im.contains("startRotation")) writeMinMaxCurve(im, "startRotation", ps.startRotationZCurve);
        if (im.contains("gravityModifier")) writeMinMaxCurve(im, "gravityModifier", ps.gravityModifierCurve);
        writeMinMaxGradient(im, "startColor", col);
    }
    if (after.contains("EmissionModule") && after["EmissionModule"].is_object()) {
        auto& em = after["EmissionModule"];
        writeBoolPreservingType(em, "enabled", forceDisableEmission ? false : ps.emissionEnabled);
        MinMaxCurve rt = ps.rateOverTimeCurve; rt.scalar = ps.rateOverTime;
        writeMinMaxCurve(em, "rateOverTime", rt);
        if (em.contains("rateOverDistance")) writeMinMaxCurve(em, "rateOverDistance", ps.rateOverDistanceCurve);
        if (em.contains("m_Bursts") || !ps.bursts.empty()) {
            const auto& oldArr = (em.contains("m_Bursts") && em["m_Bursts"].is_array())
                ? em["m_Bursts"]
                : nlohmann::json::array();
            nlohmann::json newArr = nlohmann::json::array();
            for (std::size_t bi = 0; bi < ps.bursts.size(); ++bi) {
                const auto& b = ps.bursts[bi];
                nlohmann::json bj = (bi < oldArr.size() && oldArr[bi].is_object())
                    ? oldArr[bi]
                    : nlohmann::json::object();
                setFloatIfChanged(bj["time"], b.time);
                writeMinMaxCurve(bj, "countCurve", b.count);
                if (!bj.contains("cycleCount") || bj["cycleCount"].get<int>() != b.cycleCount) bj["cycleCount"] = b.cycleCount;
                setFloatIfChanged(bj["repeatInterval"], b.repeatInterval);
                setFloatIfChanged(bj["probability"], b.probability);
                newArr.push_back(std::move(bj));
            }
            if (oldArr != newArr) {
                em["m_Bursts"] = std::move(newArr);
                if (em.contains("m_BurstCount")) em["m_BurstCount"] = static_cast<int>(ps.bursts.size());
            }
        }
    }
    if (after.contains("ShapeModule") && after["ShapeModule"].is_object()) {
        auto& sm = after["ShapeModule"];
        writeBoolPreservingType(sm, "enabled", ps.shape.enabled);
        if (!sm.contains("type") || sm["type"].get<int>() != ps.shape.type) sm["type"] = ps.shape.type;
        setFloatIfChanged(sm["angle"], ps.shape.angleDeg);
        setFloatIfChanged(sm["length"], ps.shape.length);
        setFloatIfChanged(sm["radiusThickness"], ps.shape.radiusThickness);
        if (sm.contains("radius") && sm["radius"].is_object()) {
            setFloatIfChanged(sm["radius"]["value"], ps.shape.radius);
        } else {
            setFloatIfChanged(sm["radius"], ps.shape.radius);
        }
        if (sm.contains("arc") && sm["arc"].is_object()) {
            setFloatIfChanged(sm["arc"]["value"], ps.shape.arcDeg);
        }
        setVec3IfChanged(sm["m_Position"], ps.shape.position);
        setVec3IfChanged(sm["m_Rotation"], ps.shape.rotationDeg);
        setVec3IfChanged(sm["m_Scale"], ps.shape.scale);
        setFloatIfChanged(sm["randomDirectionAmount"], ps.shape.randomDirectionAmount);
        setFloatIfChanged(sm["sphericalDirectionAmount"], ps.shape.sphericalDirectionAmount);
        setFloatIfChanged(sm["randomPositionAmount"], ps.shape.randomPositionAmount);
        if (sm.contains("alignToDirection") || ps.shape.alignToDirection) {
            writeBoolPreservingType(sm, "alignToDirection", ps.shape.alignToDirection);
        }
    }
    if (after.contains("SizeModule") && after["SizeModule"].is_object()) {
        auto& sz = after["SizeModule"];
        writeBoolPreservingType(sz, "enabled", ps.sizeOverLifetime.enabled);
        writeBoolPreservingType(sz, "separateAxes", ps.sizeOverLifetime.separateAxes);
        writeMinMaxCurve(sz, "curve", ps.sizeOverLifetime.x);
        writeMinMaxCurve(sz, "y", ps.sizeOverLifetime.y);
        writeMinMaxCurve(sz, "z", ps.sizeOverLifetime.z);
    }
    if (after.contains("RotationModule") && after["RotationModule"].is_object()) {
        auto& rm = after["RotationModule"];
        writeBoolPreservingType(rm, "enabled", ps.rotationOverLifetime.enabled);
        writeBoolPreservingType(rm, "separateAxes", ps.rotationOverLifetime.separateAxes);
        writeMinMaxCurve(rm, "x", ps.rotationOverLifetime.x);
        writeMinMaxCurve(rm, "y", ps.rotationOverLifetime.y);
        writeMinMaxCurve(rm, "curve", ps.rotationOverLifetime.z);
    }
    if (after.contains("ColorModule") && after["ColorModule"].is_object()) {
        auto& cm = after["ColorModule"];
        writeBoolPreservingType(cm, "enabled", ps.colorOverLifetimeEnabled);
        writeMinMaxGradient(cm, "gradient", ps.colorOverLifetime);
    }
    if (after.contains("VelocityModule") && after["VelocityModule"].is_object()) {
        auto& vm = after["VelocityModule"];
        writeBoolPreservingType(vm, "enabled", ps.velocityOverLifetime.enabled);
        writeBoolPreservingType(vm, "inWorldSpace", ps.velocityOverLifetime.inWorldSpace);
        writeMinMaxCurve(vm, "x", ps.velocityOverLifetime.x);
        writeMinMaxCurve(vm, "y", ps.velocityOverLifetime.y);
        writeMinMaxCurve(vm, "z", ps.velocityOverLifetime.z);
    }
    if (after.contains("NoiseModule") && after["NoiseModule"].is_object()) {
        auto& nm = after["NoiseModule"];
        writeBoolPreservingType(nm, "enabled", ps.noise.enabled);
        writeMinMaxCurve(nm, "strength", ps.noise.strength);
        setFloatIfChanged(nm["frequency"], ps.noise.frequency);
        writeMinMaxCurve(nm, "scrollSpeed", ps.noise.scrollSpeed);
        writeBoolPreservingType(nm, "damping", ps.noise.damping);
    }
    if (after.contains("UVModule") && after["UVModule"].is_object()) {
        auto& uv = after["UVModule"];
        writeBoolPreservingType(uv, "enabled", ps.textureSheet.enabled);
        if (uv.contains("mode")) uv["mode"] = ps.textureSheet.mode;
        if (uv.contains("timeMode")) uv["timeMode"] = ps.textureSheet.timeMode;
        if (uv.contains("fps")) setFloatIfChanged(uv["fps"], ps.textureSheet.fps);
        uv["tilesX"] = ps.textureSheet.tilesX;
        uv["tilesY"] = ps.textureSheet.tilesY;
        if (uv.contains("rowMode")) uv["rowMode"] = ps.textureSheet.rowMode;
        if (uv.contains("rowIndex")) uv["rowIndex"] = ps.textureSheet.rowIndex;
        if (uv.contains("cycles")) setFloatIfChanged(uv["cycles"], ps.textureSheet.cycles);
        if (uv.contains("frameOverTime")) writeMinMaxCurve(uv, "frameOverTime", ps.textureSheet.frameOverTime);
        if (uv.contains("startFrame")) writeMinMaxCurve(uv, "startFrame", ps.textureSheet.startFrame);
        if (uv.contains("flipU")) setFloatIfChanged(uv["flipU"], ps.textureSheet.flipU);
        if (uv.contains("flipV")) setFloatIfChanged(uv["flipV"], ps.textureSheet.flipV);
    }
    if (after.contains("CustomDataModule") && after["CustomDataModule"].is_object()) {
        auto& cd = after["CustomDataModule"];
        writeBoolPreservingType(cd, "enabled", ps.customData.enabled);
        if (cd.contains("mode0")) cd["mode0"] = ps.customData.mode0;
        if (cd.contains("mode1")) cd["mode1"] = ps.customData.mode1;
        for (int c = 0; c < 4; ++c) {
            const std::string k0 = "vector0_" + std::to_string(c);
            const std::string k1 = "vector1_" + std::to_string(c);
            if (cd.contains(k0)) writeMinMaxCurve(cd, k0.c_str(), ps.customData.vector0[static_cast<std::size_t>(c)]);
            if (cd.contains(k1)) writeMinMaxCurve(cd, k1.c_str(), ps.customData.vector1[static_cast<std::size_t>(c)]);
        }
        if (cd.contains("color0")) writeMinMaxGradient(cd, "color0", ps.customData.color0);
        if (cd.contains("color1")) writeMinMaxGradient(cd, "color1", ps.customData.color1);
    }
    if (after.contains("InheritVelocityModule") && after["InheritVelocityModule"].is_object()) {
        auto& iv = after["InheritVelocityModule"];
        writeBoolPreservingType(iv, "enabled", ps.inheritVelocity.enabled);
        iv["m_Mode"] = ps.inheritVelocity.mode;
        updateMinMaxScalar(iv, "m_Curve", ps.inheritVelocity.curve.scalar);
    }
    if (after.contains("SizeBySpeedModule") && after["SizeBySpeedModule"].is_object()) {
        auto& sbs = after["SizeBySpeedModule"];
        writeBoolPreservingType(sbs, "enabled", ps.sizeBySpeed.enabled);
        if (sbs.contains("range") && sbs["range"].is_object()) {
            setFloatIfChanged(sbs["range"]["x"], ps.sizeBySpeed.range.x);
            setFloatIfChanged(sbs["range"]["y"], ps.sizeBySpeed.range.y);
        }
    }
    if (after.contains("RotationBySpeedModule") && after["RotationBySpeedModule"].is_object()) {
        auto& rbs = after["RotationBySpeedModule"];
        writeBoolPreservingType(rbs, "enabled", ps.rotationBySpeed.enabled);
        if (rbs.contains("range") && rbs["range"].is_object()) {
            setFloatIfChanged(rbs["range"]["x"], ps.rotationBySpeed.range.x);
            setFloatIfChanged(rbs["range"]["y"], ps.rotationBySpeed.range.y);
        }
    }
    if (after.contains("ColorBySpeedModule") && after["ColorBySpeedModule"].is_object()) {
        auto& cbs = after["ColorBySpeedModule"];
        writeBoolPreservingType(cbs, "enabled", ps.colorBySpeed.enabled);
        if (cbs.contains("range") && cbs["range"].is_object()) {
            setFloatIfChanged(cbs["range"]["x"], ps.colorBySpeed.range.x);
            setFloatIfChanged(cbs["range"]["y"], ps.colorBySpeed.range.y);
        }
    }
    if (after.contains("SubModule") && after["SubModule"].is_object()) {
        auto& sm = after["SubModule"];
        writeBoolPreservingType(sm, "enabled", ps.subModule.enabled);
        if (sm.contains("subEmitters") && sm["subEmitters"].is_array()) {
            auto& arr = sm["subEmitters"];
            const std::size_t n = std::min(arr.size(), ps.subModule.subEmitters.size());
            for (std::size_t k = 0; k < n; ++k) {
                arr[k]["type"] = ps.subModule.subEmitters[k].type;
                arr[k]["properties"] = ps.subModule.subEmitters[k].properties;
                setFloatIfChanged(arr[k]["emitProbability"], ps.subModule.subEmitters[k].emitProbability);
            }
        }
    }
    if (after.contains("TrailModule") && after["TrailModule"].is_object()) {
        auto& tm = after["TrailModule"];
        writeBoolPreservingType(tm, "enabled", ps.trail.enabled);
        tm["mode"] = ps.trail.mode;
        setFloatIfChanged(tm["ratio"], ps.trail.ratio);
        writeMinMaxCurve(tm, "lifetime", ps.trail.lifetime);
        setFloatIfChanged(tm["minVertexDistance"], ps.trail.minVertexDistance);
        tm["textureMode"] = ps.trail.textureMode;
        tm["ribbonCount"] = ps.trail.ribbonCount;
        writeBoolPreservingType(tm, "worldSpace", ps.trail.worldSpace);
        writeBoolPreservingType(tm, "dieWithParticles", ps.trail.dieWithParticles);
        writeBoolPreservingType(tm, "sizeAffectsWidth", ps.trail.sizeAffectsWidth);
        writeBoolPreservingType(tm, "sizeAffectsLifetime", ps.trail.sizeAffectsLifetime);
        writeBoolPreservingType(tm, "inheritParticleColor", ps.trail.inheritParticleColor);
        writeMinMaxGradient(tm, "colorOverLifetime", ps.trail.colorOverLifetime);
        writeMinMaxCurve(tm, "widthOverTrail", ps.trail.widthOverTrail);
        writeMinMaxGradient(tm, "colorOverTrail", ps.trail.colorOverTrail);
    }
}

void patchParticleRendererJson(nlohmann::json& after, const ParticleRendererData& pr, bool forceDisable = false) {
    writeBoolPreservingType(after, "m_Enabled", forceDisable ? false : pr.enabled);
    after["m_RenderMode"] = pr.renderMode;
    setFloatIfChanged(after["m_VelocityScale"], pr.velocityScale);
    setFloatIfChanged(after["m_LengthScale"], pr.lengthScale);
    after["m_SortingOrder"] = pr.sortingOrder;
}

struct EmitterExportPlan {
    nlohmann::json added = nlohmann::json::array();
    nlohmann::json removed = nlohmann::json::array();
    std::unordered_set<std::string> removedIdsLower;
};

bool loadBaselineObjectJson(const fs::path& rootDir,
                            const nlohmann::json& objRow,
                            nlohmann::json& outJson,
                            std::string& error) {
    const std::string rel = objRow.value("data", "");
    if (rel.empty()) {
        error = "Emitter template object missing baseline JSON path";
        return false;
    }
    std::string bytes;
    if (!readBinaryFile(rootDir / rel, bytes, error)) return false;
    try {
        outJson = nlohmann::json::parse(bytes);
    } catch (const std::exception& ex) {
        error = "Failed parsing emitter template JSON (" + rel + "): " + ex.what();
        return false;
    }
    return outJson.is_object();
}

bool buildEmitterExportPlan(const EffectPackage& pkg,
                            const nlohmann::json& effectJson,
                            EmitterExportPlan& outPlan,
                            std::string& error) {
    outPlan = EmitterExportPlan{};
    std::unordered_map<std::string, const nlohmann::json*> objectsById;
    std::unordered_set<std::string> usedIdsLower;
    if (effectJson.contains("objects") && effectJson["objects"].is_array()) {
        for (const auto& obj : effectJson["objects"]) {
            if (!obj.is_object()) continue;
            const std::string id = obj.value("identity", "");
            if (id.empty()) continue;
            const std::string low = toLowerAscii(id);
            objectsById[low] = &obj;
            usedIdsLower.insert(low);
        }
    }

    std::unordered_map<std::string, const nlohmann::json*> hierarchyById;
    std::unordered_map<std::string, std::string> txToGoIdLower;
    if (effectJson.contains("hierarchy") && effectJson["hierarchy"].is_array()) {
        for (const auto& h : effectJson["hierarchy"]) {
            if (!h.is_object()) continue;
            const std::string id = h.value("identity", "");
            const std::string tx = h.value("transform", "");
            if (id.empty()) continue;
            const std::string low = toLowerAscii(id);
            hierarchyById[low] = &h;
            if (!tx.empty()) txToGoIdLower[toLowerAscii(tx)] = low;
        }
    }

    const std::string rootIdLower = toLowerAscii(effectJson.value("root", pkg.rootIdentity));

    // 1. Determine original nodes eligible for emitters.removed (children before parent).
    std::unordered_set<std::string> candidateRemoved;
    for (const auto& node : pkg.nodes) {
        if (node.isCloned || !node.deletedInEdit || node.identity.empty()) continue;
        const std::string idLow = toLowerAscii(node.identity);
        if (idLow == rootIdLower) continue;
        auto hit = hierarchyById.find(idLow);
        if (hit == hierarchyById.end()) continue;
        const auto& h = *hit->second;

        bool hasPs = false;
        bool allSupportedParsed = true;
        auto checkObj = [&](const std::string& cidStr, int* outCid = nullptr) {
            auto oit = objectsById.find(toLowerAscii(cidStr));
            if (oit == objectsById.end()) return false;
            const auto& row = *oit->second;
            if (row.value("state", "") != "parsed") return false;
            const int cid = row.value("classId", 0);
            if (cid != 1 && cid != 4 && cid != 114 && cid != 198 && cid != 199) return false;
            if (outCid) *outCid = cid;
            return true;
        };
        if (!checkObj(node.identity)) allSupportedParsed = false;
        if (h.contains("components") && h["components"].is_array()) {
            for (const auto& cj : h["components"]) {
                if (!cj.is_string()) { allSupportedParsed = false; break; }
                int cid = 0;
                if (!checkObj(cj.get<std::string>(), &cid)) { allSupportedParsed = false; break; }
                if (cid == 198) hasPs = true;
            }
        }
        if (hasPs && allSupportedParsed) candidateRemoved.insert(idLow);
    }

    // Prune any node whose hierarchy children are not also in candidateRemoved
    bool pruned = true;
    while (pruned) {
        pruned = false;
        for (auto it = candidateRemoved.begin(); it != candidateRemoved.end(); ) {
            const auto& h = *hierarchyById[*it];
            bool ok = true;
            if (h.contains("children") && h["children"].is_array()) {
                for (const auto& childTxJ : h["children"]) {
                    if (!childTxJ.is_string()) { ok = false; break; }
                    auto cit = txToGoIdLower.find(toLowerAscii(childTxJ.get<std::string>()));
                    if (cit == txToGoIdLower.end() || !candidateRemoved.count(cit->second)) {
                        ok = false;
                        break;
                    }
                }
            }
            if (!ok) {
                it = candidateRemoved.erase(it);
                pruned = true;
            } else {
                ++it;
            }
        }
    }

    std::unordered_set<std::string> emittedRemoved;
    auto emitRemovedPostOrder = [&](auto& self, const std::string& idLow) -> void {
        if (emittedRemoved.count(idLow)) return;
        const auto& h = *hierarchyById[idLow];
        if (h.contains("children") && h["children"].is_array()) {
            for (const auto& childTxJ : h["children"]) {
                if (!childTxJ.is_string()) continue;
                auto cit = txToGoIdLower.find(toLowerAscii(childTxJ.get<std::string>()));
                if (cit != txToGoIdLower.end() && candidateRemoved.count(cit->second)) {
                    self(self, cit->second);
                }
            }
        }
        emittedRemoved.insert(idLow);
        outPlan.removedIdsLower.insert(idLow);
        outPlan.removed.push_back(h.value("identity", ""));
    };
    for (const auto& idLow : candidateRemoved) emitRemovedPostOrder(emitRemovedPostOrder, idLow);

    // 2. Collect active cloned emitters and allocate verified unique IDs per node.
    struct CloneDecl {
        std::size_t nodeIndex = 0;
        std::string cabLower;
        std::string goId, txId, psId, prId;
        std::int64_t goPid = 0, txPid = 0, psPid = 0, prPid = 0;
        std::string tplGoId, tplTxId, tplPsId, tplPrId;
        std::vector<int> compOrder; // classIds {4,198,199} in template order
        std::string parentTxId;
        std::int64_t parentTxPid = 0;
    };
    std::vector<CloneDecl> clones;
    std::unordered_map<std::size_t, std::size_t> cloneIdxByNodeIndex;
    std::int64_t nextSynthPid = -910000000000000000LL;

    auto allocOrKeepId = [&](const std::string& preferred, const std::string& cabLower, std::int64_t& outPid) -> std::string {
        std::string c;
        std::int64_t p = 0;
        if (parseIdentityCabAndPid(preferred, c, p) &&
            toLowerAscii(c) == cabLower &&
            !usedIdsLower.count(toLowerAscii(preferred))) {
            outPid = p;
            usedIdsLower.insert(toLowerAscii(preferred));
            return cabLower + ":" + std::to_string(p);
        }
        while (true) {
            const std::int64_t candPid = nextSynthPid--;
            const std::string cand = cabLower + ":" + std::to_string(candPid);
            const std::string low = toLowerAscii(cand);
            if (!usedIdsLower.count(low)) {
                usedIdsLower.insert(low);
                outPid = candPid;
                return cand;
            }
        }
    };

    for (std::size_t i = 0; i < pkg.nodes.size(); ++i) {
        const auto& node = pkg.nodes[i];
        if (!node.isCloned || node.deletedInEdit) continue;
        if (!node.hasParticleSystem || !node.hasParticleRenderer) {
            error = "新增复制的发射器缺少 ParticleSystem/ParticleSystemRenderer，无法导出到 EFF：" + node.name;
            return false;
        }
        const std::string tplGoLow = toLowerAscii(node.templateNodeIdentity);
        auto hit = hierarchyById.find(tplGoLow);
        auto goRowIt = objectsById.find(tplGoLow);
        if (hit == hierarchyById.end() || goRowIt == objectsById.end()) {
            error = "复制节点缺少原预制体模板映射，无法导出到 EFF：" + node.name;
            return false;
        }
        const auto& tplGoRow = *goRowIt->second;
        if (tplGoRow.value("state", "") != "parsed" || tplGoRow.value("classId", 0) != 1) {
            error = "复制节点的模板 GameObject 未完全解析：" + node.name;
            return false;
        }
        const std::string nativeCab = tplGoRow.contains("native") && tplGoRow["native"].is_object()
            ? tplGoRow["native"].value("cab", "") : "";
        if (nativeCab.empty()) {
            error = "模板对象缺少 native.cab：" + node.templateNodeIdentity;
            return false;
        }
        const std::string cabLower = toLowerAscii(nativeCab);

        CloneDecl decl;
        decl.nodeIndex = i;
        decl.cabLower = cabLower;
        decl.tplGoId = tplGoRow.value("identity", "");

        const auto& h = *hit->second;
        if (h.contains("components") && h["components"].is_array()) {
            for (const auto& cj : h["components"]) {
                if (!cj.is_string()) continue;
                const std::string cidStr = cj.get<std::string>();
                auto oit = objectsById.find(toLowerAscii(cidStr));
                if (oit == objectsById.end()) continue;
                const auto& row = *oit->second;
                if (row.value("state", "") != "parsed") continue;
                const std::string compCab = row.contains("native") && row["native"].is_object()
                    ? toLowerAscii(row["native"].value("cab", "")) : "";
                if (compCab != cabLower) continue;
                const int cid = row.value("classId", 0);
                if (cid == 4 && decl.tplTxId.empty()) {
                    decl.tplTxId = row.value("identity", "");
                    decl.compOrder.push_back(4);
                } else if (cid == 198 && decl.tplPsId.empty()) {
                    decl.tplPsId = row.value("identity", "");
                    decl.compOrder.push_back(198);
                } else if (cid == 199 && decl.tplPrId.empty()) {
                    decl.tplPrId = row.value("identity", "");
                    decl.compOrder.push_back(199);
                }
            }
        }
        if (decl.tplTxId.empty() || decl.tplPsId.empty() || decl.tplPrId.empty()) {
            error = "模板发射器缺少 Transform/ParticleSystem/ParticleSystemRenderer（或存在跨 cab）：" + node.name;
            return false;
        }

        decl.goId = allocOrKeepId(node.identity, cabLower, decl.goPid);
        decl.txId = allocOrKeepId(node.transformIdentity, cabLower, decl.txPid);
        decl.psId = allocOrKeepId(node.particleSystem.identity, cabLower, decl.psPid);
        decl.prId = allocOrKeepId(node.particleRenderer.identity, cabLower, decl.prPid);

        cloneIdxByNodeIndex[i] = clones.size();
        clones.push_back(std::move(decl));
    }

    // Resolve parents for each clone (after all clone IDs are finalized)
    for (auto& decl : clones) {
        const auto& node = pkg.nodes[decl.nodeIndex];
        std::string candParentTx;
        if (node.parentIndex >= 0 && static_cast<std::size_t>(node.parentIndex) < pkg.nodes.size()) {
            const auto pIdx = static_cast<std::size_t>(node.parentIndex);
            if (!pkg.nodes[pIdx].deletedInEdit) {
                if (auto cit = cloneIdxByNodeIndex.find(pIdx); cit != cloneIdxByNodeIndex.end()) {
                    if (clones[cit->second].cabLower == decl.cabLower) {
                        candParentTx = clones[cit->second].txId;
                    }
                } else if (!outPlan.removedIdsLower.count(toLowerAscii(pkg.nodes[pIdx].identity))) {
                    candParentTx = pkg.nodes[pIdx].transformIdentity;
                }
            }
        }
        std::string pc;
        std::int64_t pp = 0;
        if (!parseIdentityCabAndPid(candParentTx, pc, pp) || toLowerAscii(pc) != decl.cabLower) {
            if (pkg.rootNodeIndex >= 0 && static_cast<std::size_t>(pkg.rootNodeIndex) < pkg.nodes.size()) {
                candParentTx = pkg.nodes[static_cast<std::size_t>(pkg.rootNodeIndex)].transformIdentity;
                parseIdentityCabAndPid(candParentTx, pc, pp);
            }
        }
        if (!parseIdentityCabAndPid(candParentTx, pc, pp) || toLowerAscii(pc) != decl.cabLower) {
            error = "新增发射器的父级 Transform 不在同一 native cab 或不可用：" + node.name;
            return false;
        }
        decl.parentTxId = toLowerAscii(candParentTx);
        decl.parentTxPid = pp;
    }

    // Emit GameObject, Transform, PS, PR added declarations
    for (const auto& decl : clones) {
        const auto& node = pkg.nodes[decl.nodeIndex];
        nlohmann::json goJson, txJson, psJson, prJson;
        if (!loadBaselineObjectJson(pkg.rootDir, *objectsById[toLowerAscii(decl.tplGoId)], goJson, error)) return false;
        if (!loadBaselineObjectJson(pkg.rootDir, *objectsById[toLowerAscii(decl.tplTxId)], txJson, error)) return false;
        if (!loadBaselineObjectJson(pkg.rootDir, *objectsById[toLowerAscii(decl.tplPsId)], psJson, error)) return false;
        if (!loadBaselineObjectJson(pkg.rootDir, *objectsById[toLowerAscii(decl.tplPrId)], prJson, error)) return false;

        goJson["m_Name"] = node.name.empty() ? "Emitter_Clone" : node.name;
        writeBoolPreservingType(goJson, "m_IsActive", node.activeSelf);
        // Must match declaration order in emitters.added (tx, ps, pr) for EiemEffectEmitterEdits.
        goJson["m_Component"] = nlohmann::json::array({
            nlohmann::json{{"component", makePPtr(decl.txPid)}},
            nlohmann::json{{"component", makePPtr(decl.psPid)}},
            nlohmann::json{{"component", makePPtr(decl.prPid)}}
        });

        txJson["m_GameObject"] = makePPtr(decl.goPid);
        txJson["m_Father"] = makePPtr(decl.parentTxPid);
        nlohmann::json childrenArr = nlohmann::json::array();
        const std::string myTxLower = toLowerAscii(decl.txId);
        for (const auto& other : clones) {
            if (other.parentTxId == myTxLower) {
                childrenArr.push_back(makePPtr(other.txPid));
            }
        }
        txJson["m_Children"] = std::move(childrenArr);
        patchTransformJson(txJson, node);

        psJson["m_GameObject"] = makePPtr(decl.goPid);
        patchParticleSystemJson(psJson, node.particleSystem, false);

        prJson["m_GameObject"] = makePPtr(decl.goPid);
        patchParticleRendererJson(prJson, node.particleRenderer, false);

        outPlan.added.push_back({{"identity", decl.goId}, {"template", decl.tplGoId}, {"data", std::move(goJson)}});
        outPlan.added.push_back({{"identity", decl.txId}, {"template", decl.tplTxId}, {"data", std::move(txJson)}});
        outPlan.added.push_back({{"identity", decl.psId}, {"template", decl.tplPsId}, {"data", std::move(psJson)}});
        outPlan.added.push_back({{"identity", decl.prId}, {"template", decl.tplPrId}, {"data", std::move(prJson)}});
    }

    return true;
}

template <typename MutateFn>
bool collectIfModified(const fs::path& rootDir,
                       const std::string& relPath,
                       const std::string& identity,
                       bool effEditable,
                       MutateFn&& mutate,
                       std::vector<PendingObjectEdit>& outEdits,
                       std::unordered_set<std::string>& seenRelPaths,
                       std::string& error) {
    if (relPath.empty()) return true;
    if (!seenRelPaths.insert(relPath).second) return true;
    const fs::path absPath = rootDir / relPath;
    const fs::path pristinePath = rootDir / ".viewer_pristine" / relPath;
    const fs::path readPath = fs::exists(pristinePath) ? pristinePath : absPath;
    if (!fs::exists(readPath)) return true;

    std::string rawBytes;
    if (!readBinaryFile(readPath, rawBytes, error)) return false;

    nlohmann::json before;
    try {
        before = nlohmann::json::parse(rawBytes);
    } catch (const std::exception& ex) {
        error = "Failed parsing JSON for save (" + absPath.string() + "): " + ex.what();
        return false;
    }

    nlohmann::json after = before;
    mutate(after);
    if (before == after) return true;

    PendingObjectEdit item;
    item.identity = identity;
    item.relPath = relPath;
    item.absPath = absPath;
    item.rawBaselineBytes = std::move(rawBytes);
    item.after = std::move(after);
    item.effEditable = effEditable;
    outEdits.push_back(std::move(item));
    return true;
}

bool collectAllModifiedObjects(const EffectPackage& pkg,
                               std::vector<PendingObjectEdit>& outEdits,
                               std::string& error,
                               const std::unordered_set<std::string>* effRemovedIdsLower = nullptr) {
    outEdits.clear();
    if (pkg.rootDir.empty() || !fs::exists(pkg.rootDir)) {
        error = "Invalid package root directory";
        return false;
    }

    std::unordered_set<std::string> seenRelPaths;

    for (const auto& node : pkg.nodes) {
        if (node.isCloned) continue;
        if (effRemovedIdsLower && effRemovedIdsLower->count(toLowerAscii(node.identity))) {
            continue;
        }
        const bool fallbackDeleted = node.deletedInEdit;

        if (!collectIfModified(
                pkg.rootDir, node.gameObjectJsonPath, node.identity, /*effEditable=*/false,
                [&](nlohmann::json& after) {
                    writeBoolPreservingType(after, "m_IsActive", fallbackDeleted ? false : node.activeSelf);
                    if (!node.name.empty() && after.contains("m_Name") && after["m_Name"].is_string()) {
                        if (after["m_Name"].get<std::string>() != node.name) after["m_Name"] = node.name;
                    }
                },
                outEdits, seenRelPaths, error)) {
            return false;
        }

        if (!fallbackDeleted) {
            if (!collectIfModified(
                    pkg.rootDir, node.transformJsonPath, node.transformIdentity, /*effEditable=*/true,
                    [&](nlohmann::json& after) { patchTransformJson(after, node); },
                    outEdits, seenRelPaths, error)) {
                return false;
            }
        }

        if (node.hasParticleSystem) {
            const auto& ps = node.particleSystem;
            if (!collectIfModified(
                    pkg.rootDir, ps.objectJsonPath, ps.identity, /*effEditable=*/true,
                    [&](nlohmann::json& after) { patchParticleSystemJson(after, ps, fallbackDeleted); },
                    outEdits, seenRelPaths, error)) {
                return false;
            }
        }

        if (node.hasParticleRenderer) {
            const auto& pr = node.particleRenderer;
            if (!collectIfModified(
                    pkg.rootDir, pr.objectJsonPath, pr.identity, /*effEditable=*/true,
                    [&](nlohmann::json& after) { patchParticleRendererJson(after, pr, fallbackDeleted); },
                    outEdits, seenRelPaths, error)) {
                return false;
            }
        }
    }

    for (const auto& mat : pkg.materials) {
        if (!collectIfModified(
                pkg.rootDir, mat.objectJsonPath, mat.identity, /*effEditable=*/true,
                [&](nlohmann::json& after) {
                    after["m_CustomRenderQueue"] = mat.renderQueue;
                    after["m_ValidKeywords"] = mat.liveKeywords;

                    if (after.contains("m_SavedProperties") && after["m_SavedProperties"].is_object()) {
                        auto& sp = after["m_SavedProperties"];
                        if (sp.contains("m_Floats") && sp["m_Floats"].is_array()) {
                            for (auto& kv : sp["m_Floats"]) {
                                if (!kv.contains("first") || !kv["first"].is_string()) continue;
                                const std::string key = kv["first"].get<std::string>();
                                if (auto it = mat.floatProps.find(key); it != mat.floatProps.end()) {
                                    setFloatIfChanged(kv["second"], it->second);
                                }
                            }
                        }
                        if (sp.contains("m_Ints") && sp["m_Ints"].is_array()) {
                            for (auto& kv : sp["m_Ints"]) {
                                if (!kv.contains("first") || !kv["first"].is_string()) continue;
                                const std::string key = kv["first"].get<std::string>();
                                if (auto it = mat.intProps.find(key); it != mat.intProps.end()) {
                                    kv["second"] = it->second;
                                }
                            }
                        }
                        if (sp.contains("m_Colors") && sp["m_Colors"].is_array()) {
                            for (auto& kv : sp["m_Colors"]) {
                                if (!kv.contains("first") || !kv["first"].is_string()) continue;
                                const std::string key = kv["first"].get<std::string>();
                                if (auto it = mat.colorProps.find(key); it != mat.colorProps.end()) {
                                    setColorIfChanged(kv["second"], it->second);
                                }
                            }
                        }
                        if (sp.contains("m_TexEnvs") && sp["m_TexEnvs"].is_array()) {
                            for (auto& kv : sp["m_TexEnvs"]) {
                                if (!kv.contains("first") || !kv["first"].is_string() || !kv["second"].is_object()) continue;
                                const std::string key = kv["first"].get<std::string>();
                                for (const auto& tp : mat.texProps) {
                                    if (tp.name == key) {
                                        if (kv["second"].contains("m_Scale") && kv["second"]["m_Scale"].is_object()) {
                                            setFloatIfChanged(kv["second"]["m_Scale"]["x"], tp.scale.x);
                                            setFloatIfChanged(kv["second"]["m_Scale"]["y"], tp.scale.y);
                                        }
                                        if (kv["second"].contains("m_Offset") && kv["second"]["m_Offset"].is_object()) {
                                            setFloatIfChanged(kv["second"]["m_Offset"]["x"], tp.offset.x);
                                            setFloatIfChanged(kv["second"]["m_Offset"]["y"], tp.offset.y);
                                        }
                                        break;
                                    }
                                }
                            }
                        }
                    }
                },
                outEdits, seenRelPaths, error)) {
            return false;
        }
    }

    if (pkg.effectSetting.present && !pkg.effectSetting.objectJsonPath.empty()) {
        const auto& es = pkg.effectSetting;
        if (!collectIfModified(
                pkg.rootDir, es.objectJsonPath, es.identity, /*effEditable=*/true,
                [&](nlohmann::json& after) {
                    writeBoolPreservingType(after, "m_Enabled", es.enabled);
                    after["bboxMode"] = es.bboxMode;
                    setVec3IfChanged(after["bboxMin"], es.bboxMin);
                    setVec3IfChanged(after["bboxMax"], es.bboxMax);
                    if (after.contains("effectLogicCfg") && after["effectLogicCfg"].is_object()) {
                        auto& lc = after["effectLogicCfg"];
                        writeBoolPreservingType(lc, "isLoop", es.isLoop);
                        setFloatIfChanged(lc["duration"], es.duration);
                        writeBoolPreservingType(lc, "randomDelay", es.randomDelay);
                        setFloatIfChanged(lc["delay"], es.delay);
                        setFloatIfChanged(lc["fadeoutTime"], es.fadeoutTime);
                        lc["timeScaleMode"] = es.timeScaleMode;
                    }
                    setFloatIfChanged(after["cullDis"], es.cullDis);
                    writeBoolPreservingType(after, "_isCullDisable", es.cullDisable);
                    writeBoolPreservingType(after, "grounded", es.grounded);
                },
                outEdits, seenRelPaths, error)) {
            return false;
        }
    }

    if (pkg.effectAnimation.present && !pkg.effectAnimation.objectJsonPath.empty()) {
        const auto& ea = pkg.effectAnimation;
        if (!collectIfModified(
                pkg.rootDir, ea.objectJsonPath, ea.identity, /*effEditable=*/true,
                [&](nlohmann::json& after) {
                    writeBoolPreservingType(after, "m_Enabled", ea.enabled);
                    writeBoolPreservingType(after, "isEnableChangeState", ea.isEnableChangeState);
                },
                outEdits, seenRelPaths, error)) {
            return false;
        }
    }

    return true;
}

} // namespace

bool PackageSaver::saveEdits(const EffectPackage& pkg, SaveResult& outResult, std::string& error) {
    outResult = SaveResult{};
    std::vector<PendingObjectEdit> edits;
    if (!collectAllModifiedObjects(pkg, edits, error)) return false;

    for (const auto& edit : edits) {
        const fs::path pristinePath = pkg.rootDir / ".viewer_pristine" / edit.relPath;
        if (!fs::exists(pristinePath)) {
            if (!writeTextFile(pristinePath, edit.rawBaselineBytes, error)) return false;
        }
        if (!writeTextFile(edit.absPath, edit.after.dump(2) + "\n", error)) return false;
        outResult.filesWritten++;
        outResult.modifiedRelativePaths.push_back(edit.relPath);
    }
    return true;
}

bool PackageSaver::exportEffEdits(const EffectPackage& pkg,
                                   const fs::path& outEditsJsonPath,
                                   SaveResult& outResult,
                                   std::string& error) {
    outResult = SaveResult{};
    if (pkg.rootDir.empty() || !fs::exists(pkg.rootDir)) {
        error = "Invalid package root directory";
        return false;
    }

    const fs::path manifestPath = pkg.rootDir / "source" / "manifest.json";
    const fs::path effectPath = pkg.rootDir / "effect.json";
    if (!fs::exists(manifestPath)) {
        error = "Missing EFF source baseline: " + manifestPath.string();
        return false;
    }
    if (!fs::exists(effectPath)) {
        error = "Missing effect.json: " + effectPath.string();
        return false;
    }

    std::string manifestBytes;
    std::string effectBytes;
    if (!readBinaryFile(manifestPath, manifestBytes, error)) return false;
    if (!readBinaryFile(effectPath, effectBytes, error)) return false;

    nlohmann::json effectJson;
    try {
        effectJson = nlohmann::json::parse(effectBytes);
    } catch (const std::exception& ex) {
        error = std::string("Failed parsing effect.json: ") + ex.what();
        return false;
    }

    EmitterExportPlan emitterPlan;
    if (!buildEmitterExportPlan(pkg, effectJson, emitterPlan, error)) return false;

    std::vector<PendingObjectEdit> edits;
    if (!collectAllModifiedObjects(pkg, edits, error, &emitterPlan.removedIdsLower)) return false;

    nlohmann::json objectsJson = nlohmann::json::array();
    std::unordered_set<std::string> seenIdentities;
    for (const auto& edit : edits) {
        if (!edit.effEditable) continue;
        if (edit.identity.empty()) {
            error = "Edited object has empty identity: " + edit.relPath;
            return false;
        }
        if (!seenIdentities.insert(edit.identity).second) continue;

        objectsJson.push_back(nlohmann::json{
            {"identity", edit.identity},
            {"sourceDataSha256", sha256HexUpper(edit.rawBaselineBytes)},
            {"data", edit.after}
        });
        outResult.filesWritten++;
        outResult.modifiedRelativePaths.push_back(edit.relPath);
    }

    nlohmann::json doc = {
        {"format", "EFF_EFFECT_EDIT"},
        {"version", 1},
        {"sourceManifestSha256", sha256HexUpper(manifestBytes)},
        {"sourceEffectSha256", sha256HexUpper(effectBytes)},
        {"objects", std::move(objectsJson)}
    };

    if (!emitterPlan.added.empty() || !emitterPlan.removed.empty()) {
        outResult.filesWritten += static_cast<int>(emitterPlan.added.size() + emitterPlan.removed.size());
        doc["emitters"] = nlohmann::json{
            {"added", std::move(emitterPlan.added)},
            {"removed", std::move(emitterPlan.removed)}
        };
    }

    return writeTextFile(outEditsJsonPath, doc.dump(2) + "\n", error);
}

} // namespace ev

#include "core/CharacterLoader.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <regex>
#include <sstream>

#include <glm/gtc/matrix_transform.hpp>
#include <nlohmann/json.hpp>

#pragma warning(push, 0)
#include <acl/core/ansi_allocator.h>
#include <acl/decompression/decompress.h>
#pragma warning(pop)

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wincodec.h>
#endif

#include "core/AnimationEvaluator.h"

namespace fs = std::filesystem;

namespace ev {
namespace {

bool readFileBytes(const fs::path& p, std::vector<std::uint8_t>& out, std::string& error) {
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
    out.resize(static_cast<std::size_t>(sz));
    in.seekg(0, std::ios::beg);
    if (!out.empty() && !in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size()))) {
        error = "Failed reading file: " + p.string();
        return false;
    }
    return true;
}

class DotNetReader {
public:
    explicit DotNetReader(const std::vector<std::uint8_t>& bytes) : buf_(bytes.data()), size_(bytes.size()) {}

    bool readBytes(void* dst, std::size_t n) {
        if (n > size_ - pos_) return false;
        if (n > 0) std::memcpy(dst, buf_ + pos_, n);
        pos_ += n;
        return true;
    }

    template <typename T>
    bool read(T& out) {
        return readBytes(&out, sizeof(T));
    }

    bool read7BitEncodedInt(std::uint32_t& out) {
        std::uint32_t result = 0;
        std::uint32_t shift = 0;
        for (int i = 0; i < 5; ++i) {
            std::uint8_t b = 0;
            if (!read(b)) return false;
            result |= static_cast<std::uint32_t>(b & 0x7Fu) << shift;
            if ((b & 0x80u) == 0) {
                out = result;
                return true;
            }
            shift += 7;
        }
        return false;
    }

    bool readDotNetString(std::string& out) {
        std::uint32_t len = 0;
        if (!read7BitEncodedInt(len) || len > size_ - pos_) return false;
        out.assign(reinterpret_cast<const char*>(buf_ + pos_), len);
        pos_ += len;
        return true;
    }

    bool readFloatArray(std::vector<float>& out) {
        std::int32_t cnt = 0;
        if (!read(cnt) || cnt < 0) return false;
        const std::size_t bytes = static_cast<std::size_t>(cnt) * sizeof(float);
        if (bytes > size_ - pos_) return false;
        out.resize(static_cast<std::size_t>(cnt));
        return readBytes(out.data(), bytes);
    }

    std::size_t pos() const { return pos_; }
    std::size_t size() const { return size_; }

private:
    const std::uint8_t* buf_ = nullptr;
    std::size_t size_ = 0;
    std::size_t pos_ = 0;
};

class Le64Reader {
public:
    Le64Reader(const std::uint8_t* data, std::size_t size) : data_(data), size_(size) {}

    bool readU64(std::uint64_t& out) {
        if (8 > size_ - pos_) return false;
        std::memcpy(&out, data_ + pos_, 8);
        pos_ += 8;
        return true;
    }

    bool readF64(double& out) {
        if (8 > size_ - pos_) return false;
        std::memcpy(&out, data_ + pos_, 8);
        pos_ += 8;
        return std::isfinite(out);
    }

    bool readString(std::string& out) {
        std::uint64_t len = 0;
        if (!readU64(len) || len > size_ - pos_) return false;
        out.assign(reinterpret_cast<const char*>(data_ + pos_), static_cast<std::size_t>(len));
        pos_ += static_cast<std::size_t>(len);
        return true;
    }

    bool skip(std::size_t n) {
        if (n > size_ - pos_) return false;
        pos_ += n;
        return true;
    }

    const std::uint8_t* ptr() const { return data_ + pos_; }
    std::size_t remaining() const { return size_ - pos_; }
    std::size_t pos() const { return pos_; }

private:
    const std::uint8_t* data_ = nullptr;
    std::size_t size_ = 0;
    std::size_t pos_ = 0;
};

std::string trimCopy(const std::string& s) {
    std::size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    std::size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

std::string toLowerAscii(std::string s) {
    for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}

std::int32_t parseLodFromName(const std::string& name) {
    const std::string low = toLowerAscii(name);
    const auto pos = low.rfind("_lod");
    if (pos != std::string::npos && pos + 4 < low.size() && std::isdigit(static_cast<unsigned char>(low[pos + 4]))) {
        return static_cast<std::int32_t>(low[pos + 4] - '0');
    }
    return -1;
}

std::string boneLeafNormalized(const std::string& path) {
    const auto slash = path.rfind('/');
    std::string leaf = (slash == std::string::npos) ? path : path.substr(slash + 1);
    std::string out;
    out.reserve(leaf.size());
    for (char ch : leaf) {
        const unsigned char u = static_cast<unsigned char>(ch);
        if (std::isalnum(u)) out.push_back(static_cast<char>(std::tolower(u)));
    }
    return out;
}

bool decodePngWicBottomUp(const fs::path& pngPath, std::uint32_t& outW, std::uint32_t& outH,
                          std::vector<std::uint8_t>& outRgba, std::string& error) {
#ifdef _WIN32
    HRESULT hrCo = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool needUninit = (hrCo == S_OK || hrCo == S_FALSE);

    IWICImagingFactory* factory = nullptr;
    IWICBitmapDecoder* decoder = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICFormatConverter* converter = nullptr;

    auto cleanup = [&]() {
        if (converter) converter->Release();
        if (frame) frame->Release();
        if (decoder) decoder->Release();
        if (factory) factory->Release();
        if (needUninit) CoUninitialize();
    };

    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_IWICImagingFactory, reinterpret_cast<void**>(&factory));
    if (FAILED(hr) || !factory) {
        cleanup();
        error = "WIC factory creation failed";
        return false;
    }

    const std::wstring wpath = pngPath.wstring();
    hr = factory->CreateDecoderFromFilename(wpath.c_str(), nullptr, GENERIC_READ,
                                            WICDecodeMetadataCacheOnLoad, &decoder);
    if (FAILED(hr) || !decoder) {
        cleanup();
        error = "WIC failed decoding: " + pngPath.string();
        return false;
    }

    hr = decoder->GetFrame(0, &frame);
    if (FAILED(hr) || !frame) {
        cleanup();
        error = "WIC GetFrame failed: " + pngPath.string();
        return false;
    }

    UINT w = 0, h = 0;
    frame->GetSize(&w, &h);
    if (w == 0 || h == 0) {
        cleanup();
        error = "Zero-sized PNG: " + pngPath.string();
        return false;
    }

    hr = factory->CreateFormatConverter(&converter);
    if (FAILED(hr) || !converter) {
        cleanup();
        error = "WIC CreateFormatConverter failed";
        return false;
    }

    hr = converter->Initialize(frame, GUID_WICPixelFormat32bppRGBA,
                               WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
    if (FAILED(hr)) {
        cleanup();
        error = "WIC RGBA conversion failed: " + pngPath.string();
        return false;
    }

    const UINT stride = w * 4u;
    std::vector<std::uint8_t> topDown(static_cast<std::size_t>(stride) * h);
    hr = converter->CopyPixels(nullptr, stride, static_cast<UINT>(topDown.size()), topDown.data());
    cleanup();
    if (FAILED(hr)) {
        error = "WIC CopyPixels failed: " + pngPath.string();
        return false;
    }

    // Flip vertically so row 0 matches Unity bottom-up UV (v=0) just like EFFTEXB1
    outRgba.resize(topDown.size());
    for (UINT y = 0; y < h; ++y) {
        const std::uint8_t* srcRow = topDown.data() + static_cast<std::size_t>(h - 1 - y) * stride;
        std::uint8_t* dstRow = outRgba.data() + static_cast<std::size_t>(y) * stride;
        std::memcpy(dstRow, srcRow, stride);
    }
    outW = static_cast<std::uint32_t>(w);
    outH = static_cast<std::uint32_t>(h);
    return true;
#else
    (void)pngPath; (void)outW; (void)outH; (void)outRgba;
    error = "PNG decoding requires Windows WIC";
    return false;
#endif
}

struct IniSection {
    std::string name;
    std::unordered_map<std::string, std::string> kv;
};

std::vector<IniSection> parseIniFile(const fs::path& p) {
    std::vector<IniSection> sections;
    std::ifstream in(p);
    if (!in) return sections;
    std::string line;
    IniSection cur;
    bool inSec = false;
    while (std::getline(in, line)) {
        const std::string t = trimCopy(line);
        if (t.empty() || t[0] == ';') continue;
        if (t.front() == '[' && t.back() == ']') {
            if (inSec) sections.push_back(std::move(cur));
            cur = IniSection{};
            cur.name = t.substr(1, t.size() - 2);
            inSec = true;
            continue;
        }
        const auto eq = t.find('=');
        if (inSec && eq != std::string::npos) {
            cur.kv[trimCopy(t.substr(0, eq))] = trimCopy(t.substr(eq + 1));
        }
    }
    if (inSec) sections.push_back(std::move(cur));
    return sections;
}

struct EffMatInfo {
    std::string name;
    std::string diffuseTexId;
    std::string bumpTexId;
    std::string metallicTexId;
    std::string emissionTexId;
    std::string maskTexId;
    std::string rampTexId;
    std::string outlineMaskTexId;
    std::string shadowLutTexId;
    std::string specRampTexId;
    std::string sdfLightmapTexId;
    glm::vec4 baseColor{1.0f};
    glm::vec4 emissionColor{0.0f, 0.0f, 0.0f, 1.0f};
    glm::vec4 outlineTintColor{0.0f, 0.0f, 0.0f, 1.0f};
    std::int32_t cullMode = 2;
    std::int32_t surfaceType = 0;
    std::int32_t blendMode = 0;
    std::int32_t srcBlend = 1;
    std::int32_t dstBlend = 0;
    bool alphaClip = false;
    float alphaClipThreshold = 0.5f;
    bool useGrayAsAlpha = false;
    bool useBumpMap = false;
    bool useMetallicGlossMap = false;
    bool useEmission = false;
    bool useDiffRampMap = false;
    bool isHairShadow = false;
    bool isVfxShell = false;
    bool enableOutline = false;
    bool outlineAverageNormal = true;
    bool enableOutlineMask = false;
    bool outlineTintEnable = false;
    bool useShadowLutTex = false;
    bool useSpecRampMap = false;
    bool useSDFLightmap = false;
    float bumpScale = 1.0f;
    float metallic = 0.0f;
    float smoothness = 0.35f;
    float emissionBrightness = 1.0f;
    float alphaMultiplier = 1.0f;
    float specularIntensity = 1.0f;
    float outlineWidth = 0.5f;
    float outlineOffsetZ = 0.0f;
    float outlineColorBrightness = 0.5f;
    float outlineColorSaturation = 1.5f;
    float shadowColorBrightness = 0.55f;
    float shadowColorSaturation = 1.2f;
    float anisotropyIntensity = 0.0f;
};

EffMatInfo parseEffMat(const fs::path& p) {
    EffMatInfo info;
    std::ifstream in(p);
    if (!in) return info;
    std::string line;
    std::string fallbackTex;
    bool hasBaseColor = false;
    bool hasTintColor = false;
    float anisoEnable = 0.0f;
    float anisoStrength = 1.0f;
    glm::vec4 tintColor{1.0f};
    glm::vec4 rawEmissive{0.0f, 0.0f, 0.0f, 1.0f};
    auto parseVec4 = [](const std::string& s, glm::vec4& out) {
        std::stringstream ss(s);
        float r = 1, g = 1, b = 1, a = 1;
        char c1 = 0, c2 = 0, c3 = 0;
        if (ss >> r >> c1 >> g >> c2 >> b >> c3 >> a) {
            out = glm::vec4(r, g, b, a);
            return true;
        }
        return false;
    };
    auto parseFloat = [](const std::string& s, float& out) {
        try {
            out = std::stof(s);
            return true;
        } catch (...) {
            return false;
        }
    };

    while (std::getline(in, line)) {
        const std::string t = trimCopy(line);
        const auto eq = t.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = trimCopy(t.substr(0, eq));
        const std::string v = trimCopy(t.substr(eq + 1));
        if (k == "name") info.name = v;
        else if (k == "texture._BaseMap" || k == "texture._MainTex") {
            if (info.diffuseTexId.empty() || k == "texture._BaseMap") info.diffuseTexId = v;
        } else if (k == "texture._BumpMap" || k == "texture._NormalMap") {
            info.bumpTexId = v;
        } else if (k == "texture._MetallicGlossMap") {
            info.metallicTexId = v;
        } else if (k == "texture._EmissionMap" || k == "texture._EmissionTex") {
            info.emissionTexId = v;
        } else if (k == "texture._MaskTex" || k == "texture._VFXSpecialBlendTex") {
            if (info.maskTexId.empty() || k == "texture._MaskTex") info.maskTexId = v;
        } else if (k == "texture._DiffRampMap") {
            info.rampTexId = v;
        } else if (k == "texture._OutlineMask") {
            info.outlineMaskTexId = v;
        } else if (k == "texture._ShadowLutTex") {
            info.shadowLutTexId = v;
        } else if (k == "texture._SpecRampMap") {
            info.specRampTexId = v;
        } else if (k == "texture._SDFLightmap") {
            info.sdfLightmapTexId = v;
        } else if (k.rfind("texture.", 0) == 0 && fallbackTex.empty() &&
                   k.find("Normal") == std::string::npos && k.find("Bump") == std::string::npos &&
                   k.find("Mask") == std::string::npos && k.find("SDF") == std::string::npos &&
                   k.find("Ramp") == std::string::npos && k.find("Metallic") == std::string::npos &&
                   k.find("Emission") == std::string::npos && k.find("Lut") == std::string::npos &&
                   k.find("Outline") == std::string::npos && k.find("Stroke") == std::string::npos) {
            fallbackTex = v;
        } else if (k == "value4._BaseColor" || k == "value4._Color") {
            hasBaseColor = parseVec4(v, info.baseColor) || hasBaseColor;
        } else if (k == "value4._TintColor") {
            hasTintColor = parseVec4(v, tintColor) || hasTintColor;
        } else if (k == "value4._EmissionColor") {
            parseVec4(v, rawEmissive);
        } else if (k == "value4._OutlineTintColor") {
            parseVec4(v, info.outlineTintColor);
        } else if (k == "float._Cull" || k == "float._CullMode") {
            float f = 2.0f;
            if (parseFloat(v, f)) info.cullMode = std::clamp(static_cast<int>(std::lround(f)), 0, 2);
        } else if (k == "float._SurfaceType") {
            float f = 0.0f;
            if (parseFloat(v, f)) info.surfaceType = (f > 0.5f) ? 1 : 0;
        } else if (k == "float._BlendMode") {
            float f = 0.0f;
            if (parseFloat(v, f)) info.blendMode = static_cast<int>(std::lround(f));
        } else if (k == "float._SrcBlend") {
            float f = 1.0f;
            if (parseFloat(v, f)) info.srcBlend = static_cast<int>(std::lround(f));
        } else if (k == "float._DstBlend") {
            float f = 0.0f;
            if (parseFloat(v, f)) info.dstBlend = static_cast<int>(std::lround(f));
        } else if (k == "float._AlphaClip" || k == "float._EnableAlphaTest") {
            float f = 0.0f;
            if (parseFloat(v, f) && f > 0.5f) info.alphaClip = true;
        } else if (k == "float._AlphaClipThreshold" || k == "float._Cutoff") {
            float f = 0.5f;
            if (parseFloat(v, f)) info.alphaClipThreshold = std::clamp(f, 0.01f, 0.99f);
        } else if (k == "float._UseGrayAsAlpha") {
            float f = 0.0f;
            if (parseFloat(v, f) && f > 0.5f) info.useGrayAsAlpha = true;
        } else if (k == "float._UseBumpMap") {
            float f = 0.0f;
            if (parseFloat(v, f) && f > 0.5f) info.useBumpMap = true;
        } else if (k == "float._BumpScale") {
            parseFloat(v, info.bumpScale);
        } else if (k == "float._UseMetallicGlossMap") {
            float f = 0.0f;
            if (parseFloat(v, f) && f > 0.5f) info.useMetallicGlossMap = true;
        } else if (k == "float._Metallic") {
            parseFloat(v, info.metallic);
        } else if (k == "float._Smoothness") {
            parseFloat(v, info.smoothness);
        } else if (k == "float._UseEmission") {
            float f = 0.0f;
            if (parseFloat(v, f) && f > 0.5f) info.useEmission = true;
        } else if (k == "float._EmissionBrightness") {
            parseFloat(v, info.emissionBrightness);
        } else if (k == "float._UseDiffRampMap") {
            float f = 0.0f;
            if (parseFloat(v, f) && f > 0.5f) info.useDiffRampMap = true;
        } else if (k == "float._EnableOutline") {
            float f = 0.0f;
            if (parseFloat(v, f)) info.enableOutline = (f > 0.5f);
        } else if (k == "float._OutlineAverageNormal") {
            float f = 1.0f;
            if (parseFloat(v, f)) info.outlineAverageNormal = (f > 0.5f);
        } else if (k == "float._EnableOutlineMask") {
            float f = 0.0f;
            if (parseFloat(v, f)) info.enableOutlineMask = (f > 0.5f);
        } else if (k == "float._OutlineTintEnable") {
            float f = 0.0f;
            if (parseFloat(v, f)) info.outlineTintEnable = (f > 0.5f);
        } else if (k == "float._OutlineWidth") {
            parseFloat(v, info.outlineWidth);
        } else if (k == "float._OutlineOffsetZ") {
            parseFloat(v, info.outlineOffsetZ);
        } else if (k == "float._OutlineColorBrightness") {
            parseFloat(v, info.outlineColorBrightness);
        } else if (k == "float._OutlineColorSaturation") {
            parseFloat(v, info.outlineColorSaturation);
        } else if (k == "float._ShadowColorBrightness") {
            parseFloat(v, info.shadowColorBrightness);
        } else if (k == "float._ShadowColorSaturation") {
            parseFloat(v, info.shadowColorSaturation);
        } else if (k == "float._UseShadowLutTex") {
            float f = 0.0f;
            if (parseFloat(v, f)) info.useShadowLutTex = (f > 0.5f);
        } else if (k == "float._UseSpecRampMap") {
            float f = 0.0f;
            if (parseFloat(v, f)) info.useSpecRampMap = (f > 0.5f);
        } else if (k == "float._UseSDFLightmap") {
            float f = 0.0f;
            if (parseFloat(v, f)) info.useSDFLightmap = (f > 0.5f);
        } else if (k == "float._Specular") {
            parseFloat(v, info.specularIntensity);
        } else if (k == "float._Anisotropy") {
            parseFloat(v, anisoEnable);
        } else if (k == "float._AnisotropyIntensity") {
            parseFloat(v, anisoStrength);
        } else if (k == "float._TintColorAlpha" || k == "float._VFXColorAlpha") {
            parseFloat(v, info.alphaMultiplier);
        }
    }

    const std::string lowName = toLowerAscii(info.name);
    info.isHairShadow = (lowName.find("hairshadow") != std::string::npos);
    info.isVfxShell = (lowName.find("vfx") != std::string::npos || lowName.find("potential") != std::string::npos);
    if (anisoEnable > 0.5f) {
        info.anisotropyIntensity = std::clamp(anisoStrength, 0.0f, 3.0f);
    }
    if (!hasBaseColor && hasTintColor) info.baseColor = tintColor;
    if (info.diffuseTexId.empty()) {
        info.diffuseTexId = !fallbackTex.empty() ? fallbackTex : info.maskTexId;
    }
    if (!info.bumpTexId.empty() && !info.useBumpMap) {
        info.useBumpMap = true;
    }
    if (!info.metallicTexId.empty() && !info.useMetallicGlossMap) {
        info.useMetallicGlossMap = true;
    }
    if (info.useEmission && !info.emissionTexId.empty()) {
        info.emissionColor = glm::vec4(glm::vec3(rawEmissive) * std::clamp(info.emissionBrightness, 0.0f, 12.0f), 1.0f);
    } else {
        info.emissionColor = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
    }
    if (info.isVfxShell) {
        info.surfaceType = 1;
        info.blendMode = (info.blendMode == 0 && info.srcBlend == 1 && info.dstBlend == 10) ? 1 : info.blendMode;
    }
    return info;
}

struct EffAclWriter final : public acl::track_writer {
    CharAnimClip& clip;
    std::size_t frame = 0;

    explicit EffAclWriter(CharAnimClip& c) : clip(c) {}

    void RTM_SIMD_CALL write_rotation(std::uint32_t trackIdx, rtm::quatf_arg0 q) {
        if (trackIdx >= clip.tracks.size() || frame >= clip.tracks[trackIdx].samples.size()) return;
        float xyzw[4]{};
        rtm::quat_store(q, xyzw);
        clip.tracks[trackIdx].samples[frame].rot = glm::normalize(glm::quat(xyzw[3], xyzw[0], xyzw[1], xyzw[2]));
    }

    void RTM_SIMD_CALL write_translation(std::uint32_t trackIdx, rtm::vector4f_arg0 v) {
        if (trackIdx >= clip.tracks.size() || frame >= clip.tracks[trackIdx].samples.size()) return;
        float xyz[3]{};
        rtm::vector_store3(v, xyz);
        clip.tracks[trackIdx].samples[frame].pos = glm::vec3(xyz[0], xyz[1], xyz[2]);
    }

    void RTM_SIMD_CALL write_scale(std::uint32_t trackIdx, rtm::vector4f_arg0 v) {
        if (trackIdx >= clip.tracks.size() || frame >= clip.tracks[trackIdx].samples.size()) return;
        float xyz[3]{};
        rtm::vector_store3(v, xyz);
        clip.tracks[trackIdx].samples[frame].scale = glm::vec3(xyz[0], xyz[1], xyz[2]);
    }
};

struct AclBindingRow {
    std::uint64_t channel = 0;
    std::uint64_t node = 0;
    std::string skeleton;
    std::string path;
};

bool decodeEffAnimBinary(const fs::path& animPath, CharAnimClip& outClip, std::string& error) {
    std::vector<std::uint8_t> raw;
    if (!readFileBytes(animPath, raw, error)) return false;

    std::size_t payloadOffset = 0;
    std::vector<AclBindingRow> bindings;

    if (raw.size() >= 12 && std::memcmp(raw.data(), "EFFANM2\0", 8) == 0) {
        std::uint32_t metaSize = 0;
        std::memcpy(&metaSize, raw.data() + 8, 4);
        if (metaSize > raw.size() - 12) {
            error = "Truncated EFFANM2 metadata in " + animPath.string();
            return false;
        }
        Le64Reader mr(raw.data() + 12, metaSize);
        std::uint64_t count = 0;
        if (!mr.readU64(count) || count > 16384) {
            error = "Invalid EFFANM2 binding count in " + animPath.string();
            return false;
        }
        bindings.resize(static_cast<std::size_t>(count));
        for (std::uint64_t i = 0; i < count; ++i) {
            auto& b = bindings[static_cast<std::size_t>(i)];
            if (!mr.readU64(b.channel) || !mr.readU64(b.node) ||
                !mr.readString(b.skeleton) || !mr.readString(b.path)) {
                error = "Truncated EFFANM2 binding row in " + animPath.string();
                return false;
            }
        }
        payloadOffset = 12 + static_cast<std::size_t>(metaSize);
    }

    if (payloadOffset >= raw.size()) {
        error = "Missing animation payload in " + animPath.string();
        return false;
    }

    Le64Reader pr(raw.data() + payloadOffset, raw.size() - payloadOffset);
    std::string fmt;
    if (!pr.readString(fmt)) {
        error = "Truncated animation format string in " + animPath.string();
        return false;
    }

    outClip = CharAnimClip{};
    outClip.name = animPath.stem().string();
    outClip.sourcePath = animPath;
    outClip.loop = true;

    if (fmt == "EFF_ANIMATION_ACL/1") {
        std::uint64_t frames = 0, scalars = 0, bones = 0;
        if (!pr.readU64(frames) || !pr.readU64(scalars) || !pr.readU64(bones) ||
            frames < 2 || bones > 16384 || scalars > 65535) {
            error = "Invalid ACL header dimensions in " + animPath.string();
            return false;
        }
        // Skip scalar [lo, hi] limits (2 doubles each) + scalar buffer
        if (!pr.skip(static_cast<std::size_t>(scalars) * 16u)) {
            error = "Truncated ACL scalar limits";
            return false;
        }
        std::uint64_t scalarBytes = 0;
        if (!pr.readU64(scalarBytes) || !pr.skip(static_cast<std::size_t>(scalarBytes))) {
            error = "Truncated ACL scalar buffer";
            return false;
        }
        std::uint64_t boneBytes = 0;
        if (!pr.readU64(boneBytes) || boneBytes < 32 || boneBytes > pr.remaining()) {
            error = "Invalid ACL bone buffer in " + animPath.string();
            return false;
        }

        acl::ansi_allocator alloc;
        void* alignedBuf = alloc.allocate(static_cast<std::size_t>(boneBytes), alignof(acl::compressed_tracks));
        if (!alignedBuf) {
            error = "ACL allocation failed";
            return false;
        }
        std::memcpy(alignedBuf, pr.ptr(), static_cast<std::size_t>(boneBytes));

        const auto* tracks = static_cast<const acl::compressed_tracks*>(alignedBuf);
        const acl::error_result validErr = tracks->is_valid(true);
        if (validErr.any() || !std::isfinite(tracks->get_sample_rate()) || tracks->get_sample_rate() <= 0.0f) {
            alloc.deallocate(alignedBuf, static_cast<std::size_t>(boneBytes));
            error = std::string("ACL compressed_tracks invalid: ") + validErr.c_str();
            return false;
        }

        outClip.sourceKind = "effanim-acl";
        outClip.sampleRate = tracks->get_sample_rate();
        outClip.duration = static_cast<float>(frames - 1) / std::max(1.0f, outClip.sampleRate);
        outClip.tracks.resize(static_cast<std::size_t>(bones));
        for (std::size_t t = 0; t < outClip.tracks.size(); ++t) {
            outClip.tracks[t].samples.resize(static_cast<std::size_t>(frames));
        }
        for (const auto& b : bindings) {
            if (b.channel < outClip.tracks.size()) {
                outClip.tracks[static_cast<std::size_t>(b.channel)].bonePath = b.path;
            }
        }

        acl::decompression_context<acl::default_transform_decompression_settings> ctx;
        if (!ctx.initialize(*tracks)) {
            alloc.deallocate(alignedBuf, static_cast<std::size_t>(boneBytes));
            error = "ACL decompression_context initialize failed";
            return false;
        }

        EffAclWriter writer(outClip);
        for (writer.frame = 0; writer.frame < static_cast<std::size_t>(frames); ++writer.frame) {
            const float sampleT = static_cast<float>(writer.frame) / outClip.sampleRate;
            ctx.seek(sampleT, acl::sample_rounding_policy::nearest);
            ctx.decompress_tracks(writer);
        }
        alloc.deallocate(alignedBuf, static_cast<std::size_t>(boneBytes));
        return true;
    }

    if (fmt == "EFF_ANIMATION_SAMPLES/1") {
        std::uint64_t scalarTrackCount = 0;
        if (!pr.readU64(scalarTrackCount) || scalarTrackCount > 65535) {
            error = "Invalid EFF_ANIMATION_SAMPLES scalar count";
            return false;
        }
        for (std::uint64_t i = 0; i < scalarTrackCount; ++i) {
            std::uint64_t cnt = 0;
            if (!pr.readU64(cnt) || !pr.skip(static_cast<std::size_t>(cnt) * 8u)) {
                error = "Truncated EFF_ANIMATION_SAMPLES scalar track";
                return false;
            }
        }
        std::uint64_t boneTrackCount = 0;
        if (!pr.readU64(boneTrackCount) || boneTrackCount > 16384) {
            error = "Invalid EFF_ANIMATION_SAMPLES bone count";
            return false;
        }
        outClip.sourceKind = "effanim-samples";
        outClip.sampleRate = 60.0f;
        outClip.tracks.resize(static_cast<std::size_t>(boneTrackCount));
        for (const auto& b : bindings) {
            if (b.channel < outClip.tracks.size()) {
                outClip.tracks[static_cast<std::size_t>(b.channel)].bonePath = b.path;
            }
        }
        std::size_t maxFrames = 0;
        for (std::uint64_t t = 0; t < boneTrackCount; ++t) {
            std::uint64_t fCnt = 0;
            if (!pr.readU64(fCnt) || fCnt < 2 || fCnt > 10000000) {
                error = "Invalid EFF_ANIMATION_SAMPLES frame count";
                return false;
            }
            maxFrames = std::max(maxFrames, static_cast<std::size_t>(fCnt));
            auto& samples = outClip.tracks[static_cast<std::size_t>(t)].samples;
            samples.resize(static_cast<std::size_t>(fCnt));
            for (std::uint64_t f = 0; f < fCnt; ++f) {
                double vals[10]{};
                for (int c = 0; c < 10; ++c) {
                    if (!pr.readF64(vals[c])) {
                        error = "Non-finite EFF_ANIMATION_SAMPLES TRS sample";
                        return false;
                    }
                }
                auto& s = samples[static_cast<std::size_t>(f)];
                s.pos = glm::vec3(static_cast<float>(vals[0]), static_cast<float>(vals[1]), static_cast<float>(vals[2]));
                s.rot = glm::normalize(glm::quat(static_cast<float>(vals[6]), static_cast<float>(vals[3]),
                                                 static_cast<float>(vals[4]), static_cast<float>(vals[5])));
                s.scale = glm::vec3(static_cast<float>(vals[7]), static_cast<float>(vals[8]), static_cast<float>(vals[9]));
            }
        }
        outClip.duration = maxFrames > 1 ? static_cast<float>(maxFrames - 1) / outClip.sampleRate : 0.1f;
        return true;
    }

    error = "Unsupported .effanim payload format: " + fmt;
    return false;
}

bool decodeEanimJson(const fs::path& animPath, CharacterModel& model, std::string& error) {
    std::ifstream in(animPath);
    if (!in) {
        error = "Failed opening .eanim: " + animPath.string();
        return false;
    }
    nlohmann::json j;
    try {
        in >> j;
    } catch (const std::exception& ex) {
        error = "Failed parsing .eanim JSON: " + std::string(ex.what());
        return false;
    }
    if (j.value("format", "") != "EFF_ANIMATION_LIBRARY") {
        error = "Expected EFF_ANIMATION_LIBRARY format in " + animPath.string();
        return false;
    }

    for (const auto& cj : j.value("clips", nlohmann::json::array())) {
        CharAnimClip clip;
        clip.name = cj.value("name", animPath.stem().string());
        clip.sourceKind = "eanim";
        clip.sourcePath = animPath;
        clip.duration = cj.value("duration", 0.0f);
        clip.loop = cj.value("loop", true);

        std::vector<float> clipTimes;
        for (const auto& t : cj.value("times", nlohmann::json::array())) {
            if (t.is_number()) clipTimes.push_back(t.get<float>());
        }
        if (clipTimes.size() >= 2 && clip.duration > 1e-4f) {
            clip.sampleRate = static_cast<float>(clipTimes.size() - 1) / clip.duration;
        }

        for (const auto& tj : cj.value("tracks", nlohmann::json::array())) {
            CharAnimTrack tr;
            tr.bonePath = tj.value("path", "");
            if (tj.contains("times") && tj["times"].is_array()) {
                for (const auto& tv : tj["times"]) {
                    if (tv.is_number()) tr.times.push_back(tv.get<float>());
                }
            } else {
                tr.times = clipTimes;
            }
            for (const auto& sj : tj.value("samples", nlohmann::json::array())) {
                if (!sj.is_array() || sj.size() < 10) continue;
                CharTransformSample s;
                s.pos = glm::vec3(sj[0].get<float>(), sj[1].get<float>(), sj[2].get<float>());
                s.rot = glm::normalize(glm::quat(sj[6].get<float>(), sj[3].get<float>(), sj[4].get<float>(), sj[5].get<float>()));
                s.scale = glm::vec3(sj[7].get<float>(), sj[8].get<float>(), sj[9].get<float>());
                tr.samples.push_back(s);
            }
            if (!tr.samples.empty()) {
                clip.tracks.push_back(std::move(tr));
            }
        }
        if (!clip.tracks.empty()) {
            model.animations.push_back(std::move(clip));
        }
    }
    return true;
}

std::int32_t findBoneByTokens(const CharacterModel& model, std::initializer_list<const char*> preferredSubstrs) {
    for (const char* sub : preferredSubstrs) {
        const std::string needle = toLowerAscii(sub);
        for (std::size_t i = 0; i < model.bones.size(); ++i) {
            const std::string lp = toLowerAscii(model.bones[i].name);
            if (lp == needle) return static_cast<std::int32_t>(i);
        }
        for (std::size_t i = 0; i < model.bones.size(); ++i) {
            const std::string lp = toLowerAscii(model.bones[i].path);
            if (lp.find(needle) != std::string::npos) return static_cast<std::int32_t>(i);
        }
    }
    return -1;
}

} // namespace

bool CharacterLoader::loadEffSkel(const fs::path& skelPath, CharacterModel& outModel, std::string& error) {
    std::vector<std::uint8_t> raw;
    if (!readFileBytes(skelPath, raw, error)) return false;

    DotNetReader r(raw);
    char magic[8]{};
    std::int32_t ver = 0;
    std::string basis;
    std::int32_t nodeCount = 0;
    if (!r.readBytes(magic, 8) || std::memcmp(magic, "EFFSKEL\0", 8) != 0 ||
        !r.read(ver) || (ver != 1 && ver != 2) ||
        !r.readDotNetString(basis) ||
        !r.read(nodeCount) || nodeCount < 0 || nodeCount > 16384) {
        error = "Corrupt EFFSKEL header in " + skelPath.string();
        return false;
    }

    outModel.bones.clear();
    outModel.boneIndexByPath.clear();
    outModel.bones.resize(static_cast<std::size_t>(nodeCount));

    for (std::int32_t i = 0; i < nodeCount; ++i) {
        auto& b = outModel.bones[static_cast<std::size_t>(i)];
        float qxyzw[4]{0, 0, 0, 1};
        if (!r.readDotNetString(b.path) ||
            !r.read(b.parentIndex) ||
            !r.readBytes(&b.localPos, 12) ||
            !r.readBytes(qxyzw, 16) ||
            !r.readBytes(&b.localScale, 12)) {
            error = "Truncated EFFSKEL bone record in " + skelPath.string();
            return false;
        }
        b.localRot = glm::normalize(glm::quat(qxyzw[3], qxyzw[0], qxyzw[1], qxyzw[2]));
        const auto slash = b.path.rfind('/');
        b.name = b.path.empty() ? "<Root>" : (slash == std::string::npos ? b.path : b.path.substr(slash + 1));
        outModel.boneIndexByPath[b.path] = i;
    }
    return true;
}

bool CharacterLoader::loadEffMesh(const fs::path& meshPath, CharMeshPart& outMesh, std::string& error) {
    std::vector<std::uint8_t> raw;
    if (!readFileBytes(meshPath, raw, error)) return false;

    DotNetReader r(raw);
    char magic[8]{};
    std::int32_t ver = 0;
    std::string basis, source;
    std::int32_t vertCount = 0;
    if (!r.readBytes(magic, 8) || std::memcmp(magic, "EFFMESH\0", 8) != 0 ||
        !r.read(ver) || ver < 5 || ver > 8 ||
        !r.readDotNetString(basis) || !r.readDotNetString(source) ||
        !r.readDotNetString(outMesh.name) || !r.read(vertCount) || vertCount < 0) {
        error = "Corrupt EFFMESH header in " + meshPath.string();
        return false;
    }

    outMesh.filePath = meshPath;
    if (outMesh.name.empty()) outMesh.name = meshPath.stem().string();
    outMesh.lodLevel = parseLodFromName(outMesh.name);
    const std::string lowName = toLowerAscii(outMesh.name);
    if (lowName.find("vfxpart") != std::string::npos || lowName.find("_skill_") != std::string::npos) {
        outMesh.visible = false;
    }

    std::vector<float> pos, norm, tang, col;
    std::array<std::vector<float>, 8> uvs;
    if (!r.readFloatArray(pos) || !r.readFloatArray(norm) ||
        !r.readFloatArray(tang) || !r.readFloatArray(col)) {
        error = "Truncated EFFMESH vertex streams in " + meshPath.string();
        return false;
    }
    for (int ch = 0; ch < 8; ++ch) {
        if (!r.readFloatArray(uvs[ch])) {
            error = "Truncated EFFMESH UV channel in " + meshPath.string();
            return false;
        }
    }

    std::int32_t idxCount = 0;
    if (!r.read(idxCount) || idxCount < 0) {
        error = "Corrupt EFFMESH index count in " + meshPath.string();
        return false;
    }
    outMesh.indices.resize(static_cast<std::size_t>(idxCount));
    if (idxCount > 0 && !r.readBytes(outMesh.indices.data(), static_cast<std::size_t>(idxCount) * 4u)) {
        error = "Truncated EFFMESH indices in " + meshPath.string();
        return false;
    }

    std::int32_t subCount = 0;
    if (!r.read(subCount) || subCount < 0) {
        error = "Corrupt EFFMESH submesh count in " + meshPath.string();
        return false;
    }
    outMesh.submeshes.resize(static_cast<std::size_t>(subCount));
    for (std::int32_t s = 0; s < subCount; ++s) {
        std::int32_t topo = 0;
        std::uint32_t firstIdx = 0, sIdxCnt = 0, baseV = 0, firstV = 0, sVertCnt = 0;
        if (!r.read(topo) || !r.read(firstIdx) || !r.read(sIdxCnt) ||
            !r.read(baseV) || !r.read(firstV) || !r.read(sVertCnt)) {
            error = "Truncated EFFMESH submesh table in " + meshPath.string();
            return false;
        }
        auto& sub = outMesh.submeshes[static_cast<std::size_t>(s)];
        sub.firstIndex = firstIdx;
        sub.indexCount = sIdxCnt;
        sub.baseVertex = baseV;
    }

    std::int32_t skinCount = 0;
    if (!r.read(skinCount) || skinCount < 0) {
        error = "Corrupt EFFMESH skin count in " + meshPath.string();
        return false;
    }
    outMesh.vertices.assign(static_cast<std::size_t>(vertCount), SkinnedVertex{});

    const std::size_t uv0Stride = (vertCount > 0 && !uvs[0].empty()) ? (uvs[0].size() / static_cast<std::size_t>(vertCount)) : 0;
    const std::size_t uv2Stride = (vertCount > 0 && !uvs[2].empty()) ? (uvs[2].size() / static_cast<std::size_t>(vertCount)) : 0;
    glm::vec3 bMin(1e9f), bMax(-1e9f);
    for (std::int32_t v = 0; v < vertCount; ++v) {
        auto& dst = outMesh.vertices[static_cast<std::size_t>(v)];
        if (static_cast<std::size_t>(v) * 3 + 2 < pos.size()) {
            dst.pos = glm::vec3(pos[v * 3 + 0], pos[v * 3 + 1], pos[v * 3 + 2]);
            bMin = glm::min(bMin, dst.pos);
            bMax = glm::max(bMax, dst.pos);
        }
        if (static_cast<std::size_t>(v) * 3 + 2 < norm.size()) {
            dst.normal = glm::vec3(norm[v * 3 + 0], norm[v * 3 + 1], norm[v * 3 + 2]);
        }
        if (static_cast<std::size_t>(v) * 4 + 3 < tang.size()) {
            dst.tangent = glm::vec4(tang[v * 4 + 0], tang[v * 4 + 1], tang[v * 4 + 2], tang[v * 4 + 3]);
        }
        if (uv0Stride >= 2 && static_cast<std::size_t>(v) * uv0Stride + 1 < uvs[0].size()) {
            dst.uv = glm::vec2(uvs[0][v * uv0Stride + 0], uvs[0][v * uv0Stride + 1]);
        }
        if (uv2Stride >= 2 && static_cast<std::size_t>(v) * uv2Stride + 1 < uvs[2].size()) {
            dst.outlineAttr = glm::vec4(uvs[2][v * uv2Stride + 0], uvs[2][v * uv2Stride + 1], 1.0f, 0.0f);
        }
    }
    outMesh.boundsMin = vertCount > 0 ? bMin : glm::vec3(0.0f);
    outMesh.boundsMax = vertCount > 0 ? bMax : glm::vec3(0.0f);

    for (std::int32_t s = 0; s < skinCount; ++s) {
        float w[4]{0, 0, 0, 0};
        std::int32_t bi[4]{0, 0, 0, 0};
        if (!r.readBytes(w, 16) || !r.readBytes(bi, 16)) {
            error = "Truncated EFFMESH skin weights in " + meshPath.string();
            return false;
        }
        if (s < vertCount) {
            auto& dst = outMesh.vertices[static_cast<std::size_t>(s)];
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) {
                if (bi[k] < 0 || !std::isfinite(w[k]) || w[k] < 0.0f) {
                    w[k] = 0.0f;
                    bi[k] = 0;
                }
                sum += w[k];
            }
            if (sum > 1e-6f) {
                for (int k = 0; k < 4; ++k) w[k] /= sum;
            } else {
                w[0] = 1.0f; w[1] = w[2] = w[3] = 0.0f;
                bi[0] = 0;
            }
            dst.boneWeights = glm::vec4(w[0], w[1], w[2], w[3]);
            dst.boneIndices = glm::uvec4(static_cast<std::uint32_t>(bi[0]), static_cast<std::uint32_t>(bi[1]),
                                         static_cast<std::uint32_t>(bi[2]), static_cast<std::uint32_t>(bi[3]));
        }
    }

    std::int32_t bpCount = 0;
    if (r.read(bpCount) && bpCount > 0 && bpCount <= 4096) {
        outMesh.bindPoses.resize(static_cast<std::size_t>(bpCount));
        if (!r.readBytes(outMesh.bindPoses.data(), static_cast<std::size_t>(bpCount) * 64u)) {
            outMesh.bindPoses.clear();
        }
    }

    std::int32_t hashCount = 0;
    if (r.read(hashCount) && hashCount > 0 && hashCount <= 4096) {
        std::vector<std::uint32_t> tmp(static_cast<std::size_t>(hashCount));
        (void)r.readBytes(tmp.data(), tmp.size() * 4u);
    }

    std::int32_t pathCount = 0;
    if (r.read(pathCount) && pathCount > 0 && pathCount <= 4096) {
        outMesh.bonePaths.resize(static_cast<std::size_t>(pathCount));
        for (std::int32_t i = 0; i < pathCount; ++i) {
            if (!r.readDotNetString(outMesh.bonePaths[static_cast<std::size_t>(i)])) {
                outMesh.bonePaths.resize(static_cast<std::size_t>(i));
                break;
            }
        }
    }
    return true;
}

bool CharacterLoader::loadEffPackage(const fs::path& effDir, CharacterModel& outModel, std::string& error) {
    if (effDir.empty() || !fs::exists(effDir)) {
        error = "Character .eff directory does not exist: " + effDir.string();
        return false;
    }

    outModel.clear();
    outModel.rootDir = effDir;
    fs::path clean = effDir.lexically_normal();
    if (!clean.has_filename() && clean.has_parent_path()) clean = clean.parent_path();
    outModel.name = clean.filename().string();

    // 1. Parse mod.ini sections if available
    const fs::path modIni = effDir / "mod.ini";
    std::unordered_map<std::string, std::string> texSecToRelPath;
    std::unordered_map<std::string, int> texSecToColorSpace;
    std::unordered_map<std::string, int> texSecToWrap;
    std::unordered_map<std::string, EffMatInfo> matSecToInfo;
    std::unordered_map<std::string, std::string> meshSecToRelPath;
    std::unordered_map<std::string, std::string> meshRelToSec;
    std::unordered_map<std::string, std::string> skelSecToRelPath;
    std::vector<IniSection> renderSections;

    if (fs::exists(modIni)) {
        for (const auto& sec : parseIniFile(modIni)) {
            if (sec.name.rfind("Texture", 0) == 0) {
                if (auto it = sec.kv.find("path"); it != sec.kv.end()) {
                    texSecToRelPath[sec.name] = it->second;
                }
                if (auto lit = sec.kv.find("linear"); lit != sec.kv.end()) {
                    const std::string low = toLowerAscii(lit->second);
                    texSecToColorSpace[sec.name] = (low == "true" || low == "1") ? 0 : 1;
                }
                if (auto wit = sec.kv.find("wrap"); wit != sec.kv.end()) {
                    try { texSecToWrap[sec.name] = std::stoi(wit->second); } catch (...) {}
                }
            } else if (sec.name.rfind("Material", 0) == 0) {
                if (auto it = sec.kv.find("path"); it != sec.kv.end()) {
                    const fs::path matPath = effDir / it->second;
                    if (fs::exists(matPath)) {
                        matSecToInfo[sec.name] = parseEffMat(matPath);
                    }
                }
            } else if (sec.name.rfind("Mesh", 0) == 0) {
                if (auto it = sec.kv.find("path"); it != sec.kv.end()) {
                    meshSecToRelPath[sec.name] = it->second;
                    meshRelToSec[it->second] = sec.name;
                }
            } else if (sec.name.rfind("Skeleton", 0) == 0) {
                if (auto it = sec.kv.find("path"); it != sec.kv.end()) {
                    skelSecToRelPath[sec.name] = it->second;
                }
            } else if (sec.name.rfind("Render", 0) == 0) {
                renderSections.push_back(sec);
            }
        }
    }

    // 2. Load Skeleton (.skeleton)
    fs::path chosenSkel;
    if (!skelSecToRelPath.empty()) {
        chosenSkel = effDir / skelSecToRelPath.begin()->second;
    } else if (fs::exists(effDir / "skeletons")) {
        for (const auto& entry : fs::directory_iterator(effDir / "skeletons")) {
            if (entry.is_regular_file() && entry.path().extension() == ".skeleton") {
                chosenSkel = entry.path();
                break;
            }
        }
    }
    if (!chosenSkel.empty() && fs::exists(chosenSkel)) {
        std::string skErr;
        if (!loadEffSkel(chosenSkel, outModel, skErr)) {
            outModel.warnings.push_back(skErr);
        }
    }

    // Helper to lazily decode texture referenced by a submesh
    auto ensureTexture = [&](const std::string& texSec, int defaultColorSpace) -> std::string {
        if (texSec.empty()) return "";
        auto it = texSecToRelPath.find(texSec);
        if (it == texSecToRelPath.end()) return "";
        const std::string& relPath = it->second;
        int cs = defaultColorSpace;
        if (auto cit = texSecToColorSpace.find(texSec); cit != texSecToColorSpace.end()) {
            cs = cit->second;
        }
        int wrap = 0;
        if (auto wit = texSecToWrap.find(texSec); wit != texSecToWrap.end()) {
            wrap = wit->second;
        }
        if (auto existingIt = outModel.textureIndexByRelPath.find(relPath);
            existingIt != outModel.textureIndexByRelPath.end()) {
            if (cs == 0) {
                outModel.textures[existingIt->second].colorSpace = 0;
            }
            if (wrap != 0) {
                outModel.textures[existingIt->second].wrapMode = wrap;
            }
            return relPath;
        }
        const fs::path absTex = effDir / relPath;
        if (!fs::exists(absTex)) return "";

        CharTexture tex;
        tex.id = texSec;
        tex.relPath = relPath;
        tex.colorSpace = cs;
        tex.wrapMode = wrap;
        std::string texErr;
        if (decodePngWicBottomUp(absTex, tex.width, tex.height, tex.rgba8, texErr)) {
            outModel.textureIndexByRelPath[relPath] = outModel.textures.size();
            outModel.textures.push_back(std::move(tex));
            return relPath;
        }
        outModel.warnings.push_back(texErr);
        return "";
    };

    // Build map from Mesh section name -> Render submesh material info
    std::unordered_map<std::string, const IniSection*> renderByMeshSec;
    for (const auto& rs : renderSections) {
        if (auto it = rs.kv.find("mesh"); it != rs.kv.end()) {
            renderByMeshSec.try_emplace(it->second, &rs);
        }
    }

    // 3. Load all meshes under meshes/*.mesh (dedup cleanly)
    const fs::path meshesDir = effDir / "meshes";
    if (fs::exists(meshesDir)) {
        std::vector<fs::path> meshPaths;
        for (const auto& entry : fs::directory_iterator(meshesDir)) {
            if (entry.is_regular_file() && entry.path().extension() == ".mesh") {
                meshPaths.push_back(entry.path());
            }
        }
        std::sort(meshPaths.begin(), meshPaths.end());

        for (const auto& mp : meshPaths) {
            CharMeshPart part;
            std::string mErr;
            if (!loadEffMesh(mp, part, mErr)) {
                outModel.warnings.push_back(mErr);
                continue;
            }
            const std::string rel = fs::relative(mp, effDir).generic_string();
            if (auto secIt = meshRelToSec.find(rel); secIt != meshRelToSec.end()) {
                if (auto rit = renderByMeshSec.find(secIt->second); rit != renderByMeshSec.end()) {
                    const IniSection& rs = *rit->second;
                    for (std::size_t s = 0; s < part.submeshes.size(); ++s) {
                        const std::string matKey = "material." + std::to_string(s);
                        if (auto mit = rs.kv.find(matKey); mit != rs.kv.end()) {
                            if (auto infoIt = matSecToInfo.find(mit->second); infoIt != matSecToInfo.end()) {
                                const auto& mi = infoIt->second;
                                auto& sm = part.submeshes[s];
                                sm.materialName = mi.name;
                                sm.baseColor = mi.baseColor;
                                sm.emissionColor = mi.emissionColor;
                                sm.cullMode = mi.cullMode;
                                sm.surfaceType = mi.surfaceType;
                                sm.blendMode = mi.blendMode;
                                sm.srcBlend = mi.srcBlend;
                                sm.dstBlend = mi.dstBlend;
                                sm.alphaClip = mi.alphaClip;
                                sm.alphaClipThreshold = mi.alphaClipThreshold;
                                sm.useGrayAsAlpha = mi.useGrayAsAlpha;
                                sm.useBumpMap = mi.useBumpMap;
                                sm.useMetallicGlossMap = mi.useMetallicGlossMap;
                                sm.useEmission = mi.useEmission;
                                sm.useDiffRampMap = mi.useDiffRampMap;
                                sm.isHairShadow = mi.isHairShadow;
                                sm.isVfxShell = mi.isVfxShell;
                                sm.enableOutline = mi.enableOutline;
                                sm.outlineAverageNormal = mi.outlineAverageNormal;
                                sm.enableOutlineMask = mi.enableOutlineMask;
                                sm.outlineTintEnable = mi.outlineTintEnable;
                                sm.useShadowLutTex = mi.useShadowLutTex;
                                sm.useSpecRampMap = mi.useSpecRampMap;
                                sm.useSDFLightmap = mi.useSDFLightmap;
                                sm.bumpScale = mi.bumpScale;
                                sm.metallic = mi.metallic;
                                sm.smoothness = mi.smoothness;
                                sm.alphaMultiplier = mi.alphaMultiplier;
                                sm.specularIntensity = mi.specularIntensity;
                                sm.outlineWidth = mi.outlineWidth;
                                sm.outlineOffsetZ = mi.outlineOffsetZ;
                                sm.outlineColorBrightness = mi.outlineColorBrightness;
                                sm.outlineColorSaturation = mi.outlineColorSaturation;
                                sm.shadowColorBrightness = mi.shadowColorBrightness;
                                sm.shadowColorSaturation = mi.shadowColorSaturation;
                                sm.anisotropyIntensity = mi.anisotropyIntensity;
                                sm.outlineTintColor = mi.outlineTintColor;
                                const int baseColorSpace = (mi.useGrayAsAlpha || mi.isVfxShell) ? 0 : 1;
                                sm.diffuseTexRelPath = ensureTexture(mi.diffuseTexId, baseColorSpace);
                                sm.normalTexRelPath = mi.useBumpMap ? ensureTexture(mi.bumpTexId, 0) : "";
                                sm.metallicTexRelPath = mi.useMetallicGlossMap ? ensureTexture(mi.metallicTexId, 0) : "";
                                sm.emissionTexRelPath = mi.useEmission ? ensureTexture(mi.emissionTexId, 1) : "";
                                sm.maskTexRelPath = ensureTexture(mi.maskTexId, 0);
                                sm.rampTexRelPath = mi.useDiffRampMap ? ensureTexture(mi.rampTexId, 0) : "";
                                sm.outlineMaskTexRelPath = (mi.enableOutline && mi.enableOutlineMask) ? ensureTexture(mi.outlineMaskTexId, 0) : "";
                                sm.shadowLutTexRelPath = mi.useShadowLutTex ? ensureTexture(mi.shadowLutTexId, 1) : "";
                                sm.specRampTexRelPath = mi.useSpecRampMap ? ensureTexture(mi.specRampTexId, 0) : "";
                                sm.sdfLightmapTexRelPath = mi.useSDFLightmap ? ensureTexture(mi.sdfLightmapTexId, 0) : "";
                            }
                        }
                    }
                }
            }
            if (!part.submeshes.empty() && toLowerAscii(part.name).find("_vfx") != std::string::npos) {
                bool allDefault = true;
                for (const auto& sm : part.submeshes) {
                    if (sm.materialName != "DefaultHGMaterial") { allDefault = false; break; }
                }
                if (allDefault) part.visible = false;
            }
            outModel.meshes.push_back(std::move(part));
        }
    }

    // Default mount on character Root so full-body VFX prefabs align cleanly in character space.
    outModel.mountBoneIndex = findBoneByTokens(outModel, {
        "Root", "Bip001", "Bip001_Pelvis", "weapons_base_R_a_01_jnt", "Bip001_R_Hand"
    });

    // Load any sibling .effanim / .eanim files inside animations/ if present
    const fs::path animDir = effDir / "animations";
    if (fs::exists(animDir)) {
        for (const auto& entry : fs::directory_iterator(animDir)) {
            if (!entry.is_regular_file()) continue;
            const std::string ext = toLowerAscii(entry.path().extension().string());
            if (ext == ".effanim" || ext == ".eanim") {
                std::string aErr;
                if (!loadAnimationFile(entry.path(), outModel, aErr)) {
                    outModel.warnings.push_back(aErr);
                }
            }
        }
    }

    appendProceduralTestClips(outModel);
    resolveBindings(outModel);

    // Recompute part bounds in true rest pose world space (handles FBX Z-up -> Y-up bindPoses)
    if (!outModel.bones.empty()) {
        const std::int32_t savedAnim = outModel.activeAnimIndex;
        outModel.activeAnimIndex = -1;
        CharacterPoseResult restPose;
        evaluatePose(outModel, 0.0f, restPose);
        outModel.activeAnimIndex = savedAnim;

        for (auto& mesh : outModel.meshes) {
            if (mesh.vertices.empty()) continue;
            glm::vec3 bMin(1e9f), bMax(-1e9f);
            for (const auto& v : mesh.vertices) {
                glm::vec3 wp = v.pos;
                if (!mesh.boneMapIndices.empty()) {
                    const std::size_t bi = std::min<std::size_t>(v.boneIndices.x, mesh.boneMapIndices.size() - 1);
                    const std::int32_t sb = mesh.boneMapIndices[bi];
                    if (sb >= 0 && static_cast<std::size_t>(sb) < restPose.boneWorldMatrices.size() &&
                        bi < mesh.bindPoses.size()) {
                        wp = glm::vec3(restPose.boneWorldMatrices[static_cast<std::size_t>(sb)] * mesh.bindPoses[bi] * glm::vec4(v.pos, 1.0f));
                    }
                }
                bMin = glm::min(bMin, wp);
                bMax = glm::max(bMax, wp);
            }
            mesh.boundsMin = bMin;
            mesh.boundsMax = bMax;
        }
    }

    if (!outModel.valid()) {
        error = "No skeleton or meshes found in " + effDir.string();
        return false;
    }
    return true;
}

bool CharacterLoader::loadAnimationFile(const fs::path& animPath, CharacterModel& outModel, std::string& error) {
    if (!fs::exists(animPath)) {
        error = "Animation file not found: " + animPath.string();
        return false;
    }
    const std::string ext = toLowerAscii(animPath.extension().string());

    if (ext == ".eanim") {
        if (!decodeEanimJson(animPath, outModel, error)) return false;
        resolveBindings(outModel);
        return true;
    }

    if (ext == ".json") {
        EffectAnimClip eclip;
        if (!AnimationEvaluator::loadEffectAnimJson(animPath, "", eclip, error)) return false;

        CharAnimClip clip;
        clip.name = eclip.name;
        clip.sourceKind = "anim-json";
        clip.sourcePath = animPath;
        clip.sampleRate = std::max(1.0f, eclip.sampleRate);
        clip.duration = std::max(0.05f, eclip.stopTime);
        clip.loop = eclip.loopTime;
        const std::size_t frameCount = std::max<std::size_t>(2, static_cast<std::size_t>(std::ceil(clip.duration * clip.sampleRate)) + 1);

        std::unordered_map<std::string, std::size_t> trackByPath;
        auto getOrCreateTrack = [&](const std::string& path) -> CharAnimTrack& {
            if (auto it = trackByPath.find(path); it != trackByPath.end()) {
                return clip.tracks[it->second];
            }
            trackByPath[path] = clip.tracks.size();
            CharAnimTrack tr;
            tr.bonePath = path;
            tr.samples.resize(frameCount);
            if (auto bit = outModel.boneIndexByPath.find(path); bit != outModel.boneIndexByPath.end()) {
                const auto& bone = outModel.bones[static_cast<std::size_t>(bit->second)];
                for (auto& s : tr.samples) {
                    s.pos = bone.localPos;
                    s.rot = bone.localRot;
                    s.scale = bone.localScale;
                }
            }
            clip.tracks.push_back(std::move(tr));
            return clip.tracks.back();
        };

        for (const auto& t : eclip.translations) {
            auto& tr = getOrCreateTrack(t.path);
            for (std::size_t f = 0; f < frameCount; ++f) {
                const float ts = clip.duration * static_cast<float>(f) / static_cast<float>(frameCount - 1);
                tr.samples[f].pos = AnimationEvaluator::evaluateVec3Keys(t.keys, ts, tr.samples[f].pos);
            }
        }
        for (const auto& r : eclip.rotations) {
            auto& tr = getOrCreateTrack(r.path);
            for (std::size_t f = 0; f < frameCount; ++f) {
                const float ts = clip.duration * static_cast<float>(f) / static_cast<float>(frameCount - 1);
                tr.samples[f].rot = AnimationEvaluator::evaluateQuatKeys(r.keys, ts, tr.samples[f].rot);
            }
        }
        for (const auto& e : eclip.eulers) {
            auto& tr = getOrCreateTrack(e.path);
            for (std::size_t f = 0; f < frameCount; ++f) {
                const float ts = clip.duration * static_cast<float>(f) / static_cast<float>(frameCount - 1);
                const glm::vec3 deg = AnimationEvaluator::evaluateVec3Keys(e.keys, ts, glm::vec3(0.0f));
                tr.samples[f].rot = AnimationEvaluator::unityEulerDegToQuat(deg);
            }
        }
        for (const auto& s : eclip.scales) {
            auto& tr = getOrCreateTrack(s.path);
            for (std::size_t f = 0; f < frameCount; ++f) {
                const float ts = clip.duration * static_cast<float>(f) / static_cast<float>(frameCount - 1);
                tr.samples[f].scale = AnimationEvaluator::evaluateVec3Keys(s.keys, ts, tr.samples[f].scale);
            }
        }

        if (!clip.tracks.empty()) {
            outModel.animations.push_back(std::move(clip));
            outModel.activeAnimIndex = static_cast<std::int32_t>(outModel.animations.size() - 1);
            resolveBindings(outModel);
        }
        return true;
    }

    CharAnimClip clip;
    if (!decodeEffAnimBinary(animPath, clip, error)) return false;
    outModel.animations.push_back(std::move(clip));
    outModel.activeAnimIndex = static_cast<std::int32_t>(outModel.animations.size() - 1);
    resolveBindings(outModel);
    return true;
}

void CharacterLoader::appendProceduralTestClips(CharacterModel& model) {
    if (model.bones.empty()) return;

    // 0: Static Bind Rest Pose
    {
        CharAnimClip rest;
        rest.name = "[Built-in] Rest Pose";
        rest.sourceKind = "procedural";
        rest.duration = 1.0f;
        rest.sampleRate = 30.0f;
        rest.loop = true;
        model.animations.push_back(std::move(rest));
    }

    // Build subtle procedural clips tailored to found Bip001/character bones
    const std::int32_t pelvis = findBoneByTokens(model, {"Bip001_Pelvis", "Pelvis", "Hips"});
    const std::int32_t spine1 = findBoneByTokens(model, {"Bip001_Spine1", "Bip001_Spine", "Spine1"});
    const std::int32_t rArm = findBoneByTokens(model, {"Bip001_R_UpperArm", "R_UpperArm", "RightArm"});
    const std::int32_t rFore = findBoneByTokens(model, {"Bip001_R_Forearm", "R_Forearm", "RightForeArm"});
    const std::int32_t rHand = findBoneByTokens(model, {"Bip001_R_Hand", "R_Hand", "RightHand"});
    const std::int32_t wepR = findBoneByTokens(model, {"weapons_base_R_a_01_jnt", "WepR"});

    auto makeAnimatedTrack = [&](std::int32_t boneIdx, std::size_t frames, auto&& poseFn) -> CharAnimTrack {
        CharAnimTrack tr;
        const auto& b = model.bones[static_cast<std::size_t>(boneIdx)];
        tr.bonePath = b.path;
        tr.targetBoneIndex = boneIdx;
        tr.samples.resize(frames);
        for (std::size_t f = 0; f < frames; ++f) {
            const float u = static_cast<float>(f) / static_cast<float>(frames - 1);
            tr.samples[f].pos = b.localPos;
            tr.samples[f].rot = b.localRot;
            tr.samples[f].scale = b.localScale;
            poseFn(u, b, tr.samples[f]);
        }
        return tr;
    };

    // 1: Idle Breathe (2.4s loop)
    {
        CharAnimClip idle;
        idle.name = "[Built-in] Idle Breathe";
        idle.sourceKind = "procedural";
        idle.duration = 2.4f;
        idle.sampleRate = 30.0f;
        idle.loop = true;
        const std::size_t frames = 73;
        if (pelvis >= 0) {
            idle.tracks.push_back(makeAnimatedTrack(pelvis, frames, [](float u, const SkelBone& b, CharTransformSample& s) {
                s.pos.y = b.localPos.y + 0.015f * std::sin(u * 6.283185f);
            }));
        }
        if (spine1 >= 0) {
            idle.tracks.push_back(makeAnimatedTrack(spine1, frames, [](float u, const SkelBone& b, CharTransformSample& s) {
                s.rot = glm::normalize(b.localRot * glm::angleAxis(0.04f * std::sin(u * 6.283185f), glm::vec3(0, 0, 1)));
            }));
        }
        if (rArm >= 0) {
            idle.tracks.push_back(makeAnimatedTrack(rArm, frames, [](float u, const SkelBone& b, CharTransformSample& s) {
                s.rot = glm::normalize(b.localRot * glm::angleAxis(0.05f * std::sin(u * 6.283185f), glm::vec3(1, 0, 0)));
            }));
        }
        model.animations.push_back(std::move(idle));
    }

    // 2: Skill Slash Swing (1.6s loop - drives spine twist + right arm slash + weapon arc for trail testing)
    {
        CharAnimClip slash;
        slash.name = "[Built-in] Skill Slash Arc";
        slash.sourceKind = "procedural";
        slash.duration = 1.6f;
        slash.sampleRate = 60.0f;
        slash.loop = true;
        const std::size_t frames = 97;
        auto swingCurve = [](float u) -> float {
            if (u < 0.2f) return -0.7f * std::sin((u / 0.2f) * 1.570796f);
            if (u < 0.55f) {
                const float k = (u - 0.2f) / 0.35f;
                return -0.7f + 1.8f * (k * k * (3.0f - 2.0f * k));
            }
            const float k = (u - 0.55f) / 0.45f;
            return 1.1f * (1.0f - k * k * (3.0f - 2.0f * k));
        };
        if (spine1 >= 0) {
            slash.tracks.push_back(makeAnimatedTrack(spine1, frames, [&](float u, const SkelBone& b, CharTransformSample& s) {
                s.rot = glm::normalize(b.localRot * glm::angleAxis(0.35f * swingCurve(u), glm::vec3(0, 1, 0)));
            }));
        }
        if (rArm >= 0) {
            slash.tracks.push_back(makeAnimatedTrack(rArm, frames, [&](float u, const SkelBone& b, CharTransformSample& s) {
                const float a = swingCurve(u);
                s.rot = glm::normalize(b.localRot *
                    glm::angleAxis(0.75f * a, glm::vec3(0, 1, 0)) *
                    glm::angleAxis(0.45f * std::abs(a), glm::vec3(0, 0, 1)));
            }));
        }
        if (rFore >= 0) {
            slash.tracks.push_back(makeAnimatedTrack(rFore, frames, [&](float u, const SkelBone& b, CharTransformSample& s) {
                s.rot = glm::normalize(b.localRot * glm::angleAxis(0.4f * swingCurve(u), glm::vec3(0, 0, 1)));
            }));
        }
        if (rHand >= 0) {
            slash.tracks.push_back(makeAnimatedTrack(rHand, frames, [&](float u, const SkelBone& b, CharTransformSample& s) {
                s.rot = glm::normalize(b.localRot * glm::angleAxis(0.3f * swingCurve(u), glm::vec3(1, 0, 0)));
            }));
        }
        if (wepR >= 0) {
            slash.tracks.push_back(makeAnimatedTrack(wepR, frames, [&](float u, const SkelBone& b, CharTransformSample& s) {
                s.pos = b.localPos + glm::vec3(0.18f * swingCurve(u), 0.12f * std::sin(u * 3.14159f), 0.14f * std::cos(u * 3.14159f));
                s.rot = glm::normalize(b.localRot * glm::angleAxis(0.8f * swingCurve(u), glm::vec3(0, 1, 0)));
            }));
        }
        model.animations.push_back(std::move(slash));
    }
}

void CharacterLoader::resolveBindings(CharacterModel& model) {
    // Build normalized leaf map for unique fallback matching (e.g., Rig_Girl <-> chr_0035)
    std::unordered_map<std::string, std::int32_t> uniqueLeaf;
    std::unordered_map<std::string, int> leafCount;
    for (std::size_t i = 0; i < model.bones.size(); ++i) {
        const std::string lf = boneLeafNormalized(model.bones[i].path);
        if (!lf.empty()) leafCount[lf]++;
    }
    for (std::size_t i = 0; i < model.bones.size(); ++i) {
        const std::string lf = boneLeafNormalized(model.bones[i].path);
        if (!lf.empty() && leafCount[lf] == 1) uniqueLeaf[lf] = static_cast<std::int32_t>(i);
    }

    auto resolveBone = [&](const std::string& p) -> std::int32_t {
        if (auto it = model.boneIndexByPath.find(p); it != model.boneIndexByPath.end()) {
            return it->second;
        }
        const std::string lf = boneLeafNormalized(p);
        if (auto it = uniqueLeaf.find(lf); it != uniqueLeaf.end()) {
            return it->second;
        }
        return -1;
    };

    for (auto& mesh : model.meshes) {
        mesh.boneMapIndices.resize(mesh.bonePaths.size(), -1);
        for (std::size_t i = 0; i < mesh.bonePaths.size(); ++i) {
            mesh.boneMapIndices[i] = resolveBone(mesh.bonePaths[i]);
        }
    }

    for (auto& clip : model.animations) {
        for (auto& tr : clip.tracks) {
            if (tr.targetBoneIndex >= 0 && static_cast<std::size_t>(tr.targetBoneIndex) < model.bones.size()) {
                continue;
            }
            tr.targetBoneIndex = resolveBone(tr.bonePath);
        }
    }
}

void CharacterLoader::evaluatePose(const CharacterModel& model, float timeSec, CharacterPoseResult& outPose) {
    const std::size_t nb = model.bones.size();
    outPose.boneWorldMatrices.assign(nb, glm::mat4(1.0f));
    outPose.boneWorldPositions.assign(nb, glm::vec3(0.0f));
    outPose.hasMount = false;
    outPose.mountWorldMatrix = glm::mat4(1.0f);

    if (nb == 0) {
        const glm::mat4 baseM = glm::translate(glm::mat4(1.0f), model.modelPosition) * glm::mat4_cast(model.modelRotation);
        outPose.mountWorldMatrix = baseM * glm::translate(glm::mat4(1.0f), model.mountLocalOffset) * glm::mat4_cast(model.mountLocalRotation);
        return;
    }

    std::vector<glm::vec3> lPos(nb);
    std::vector<glm::quat> lRot(nb);
    std::vector<glm::vec3> lScale(nb);
    for (std::size_t i = 0; i < nb; ++i) {
        lPos[i] = model.bones[i].localPos;
        lRot[i] = model.bones[i].localRot;
        lScale[i] = model.bones[i].localScale;
    }

    if (model.activeAnimIndex >= 0 && static_cast<std::size_t>(model.activeAnimIndex) < model.animations.size()) {
        const auto& clip = model.animations[static_cast<std::size_t>(model.activeAnimIndex)];
        float tSample = std::max(0.0f, timeSec * model.animSpeed);
        if (clip.duration > 1e-5f) {
            tSample = clip.loop ? std::fmod(tSample, clip.duration) : std::clamp(tSample, 0.0f, clip.duration);
        } else {
            tSample = 0.0f;
        }

        for (const auto& tr : clip.tracks) {
            if (tr.targetBoneIndex < 0 || static_cast<std::size_t>(tr.targetBoneIndex) >= nb || tr.samples.empty()) {
                continue;
            }
            const std::size_t bi = static_cast<std::size_t>(tr.targetBoneIndex);
            CharTransformSample s0{}, s1{};
            float alpha = 0.0f;

            if (tr.samples.size() == 1 || tSample <= 0.0f) {
                s0 = s1 = tr.samples.front();
            } else if (!tr.times.empty() && tr.times.size() == tr.samples.size()) {
                if (tSample >= tr.times.back()) {
                    s0 = s1 = tr.samples.back();
                } else {
                    auto it = std::upper_bound(tr.times.begin(), tr.times.end(), tSample);
                    const std::size_t i1 = static_cast<std::size_t>(std::max<std::ptrdiff_t>(1, it - tr.times.begin()));
                    const std::size_t i0 = i1 - 1;
                    s0 = tr.samples[i0];
                    s1 = tr.samples[i1];
                    const float span = std::max(1e-6f, tr.times[i1] - tr.times[i0]);
                    alpha = std::clamp((tSample - tr.times[i0]) / span, 0.0f, 1.0f);
                }
            } else {
                const float f = std::clamp(tSample * clip.sampleRate, 0.0f, static_cast<float>(tr.samples.size() - 1));
                const std::size_t i0 = static_cast<std::size_t>(f);
                const std::size_t i1 = std::min(tr.samples.size() - 1, i0 + 1);
                alpha = f - static_cast<float>(i0);
                s0 = tr.samples[i0];
                s1 = tr.samples[i1];
            }

            lPos[bi] = glm::mix(s0.pos, s1.pos, alpha);
            const glm::quat q1 = (glm::dot(s0.rot, s1.rot) < 0.0f) ? -s1.rot : s1.rot;
            lRot[bi] = glm::normalize(glm::slerp(s0.rot, q1, alpha));
            lScale[bi] = glm::mix(s0.scale, s1.scale, alpha);

            const auto& bn = model.bones[bi].name;
            if (model.inPlace && (bi == 0 || bn == "Root" || bn == "Bip001" ||
                                  bn == "Bip001_Pelvis" || bn == "Pelvis" || bn == "Hips")) {
                lPos[bi].x = model.bones[bi].localPos.x;
                lPos[bi].z = model.bones[bi].localPos.z;
            }
        }
    }

    const glm::mat4 modelMat = glm::translate(glm::mat4(1.0f), model.modelPosition) * glm::mat4_cast(model.modelRotation);

    // Parent index is strictly < i in EFFSKEL, still handle out-of-order parents safely
    std::vector<std::uint8_t> computed(nb, 0);
    auto computeWorld = [&](auto& self, std::size_t i) -> glm::mat4 {
        if (computed[i]) return outPose.boneWorldMatrices[i];
        const glm::mat4 localM =
            glm::translate(glm::mat4(1.0f), lPos[i]) *
            glm::mat4_cast(lRot[i]) *
            glm::scale(glm::mat4(1.0f), lScale[i]);
        const std::int32_t par = model.bones[i].parentIndex;
        const glm::mat4 parentM = (par >= 0 && static_cast<std::size_t>(par) < nb && static_cast<std::size_t>(par) != i)
            ? self(self, static_cast<std::size_t>(par))
            : modelMat;
        outPose.boneWorldMatrices[i] = parentM * localM;
        outPose.boneWorldPositions[i] = glm::vec3(outPose.boneWorldMatrices[i][3]);
        computed[i] = 1;
        return outPose.boneWorldMatrices[i];
    };

    for (std::size_t i = 0; i < nb; ++i) {
        (void)computeWorld(computeWorld, i);
    }

    if (model.mountBoneIndex >= 0 && static_cast<std::size_t>(model.mountBoneIndex) < nb) {
        outPose.hasMount = true;
        const glm::mat4 boneW = outPose.boneWorldMatrices[static_cast<std::size_t>(model.mountBoneIndex)];
        glm::mat4 baseMount(1.0f);
        if (model.mountFollowRotation) {
            baseMount = boneW;
        } else {
            baseMount = glm::translate(glm::mat4(1.0f), glm::vec3(boneW[3]));
        }
        outPose.mountWorldMatrix = baseMount *
            glm::translate(glm::mat4(1.0f), model.mountLocalOffset) *
            glm::mat4_cast(model.mountLocalRotation);
    } else {
        outPose.mountWorldMatrix = modelMat *
            glm::translate(glm::mat4(1.0f), model.mountLocalOffset) *
            glm::mat4_cast(model.mountLocalRotation);
    }
}

} // namespace ev

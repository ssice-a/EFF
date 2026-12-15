#include "core/VkShaderCache.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include <lz4.h>
#include <smolv.h>

#include "core/EffectPackageLoader.h"

namespace ev {
namespace {

bool readLittleEndianStream(std::ifstream& in, std::int32_t& v) {
    return static_cast<bool>(in.read(reinterpret_cast<char*>(&v), sizeof(v)));
}

int detectSpirvStage(std::span<const std::uint32_t> spv, int fallbackSlot) {
    if (spv.size() >= 5 && spv[0] == 0x07230203u) {
        std::size_t idx = 5;
        while (idx < spv.size()) {
            const std::uint32_t w0 = spv[idx];
            const std::uint32_t op = w0 & 0xFFFFu;
            const std::uint32_t wc = w0 >> 16;
            if (wc == 0 || idx + wc > spv.size()) break;
            if (op == 15 && wc >= 2) { // OpEntryPoint: 0=Vertex, 4=Fragment
                return static_cast<int>(spv[idx + 1]);
            }
            idx += wc;
        }
    }
    return fallbackSlot == 0 ? 0 : 4;
}

} // namespace

bool VkShaderCache::loadSpirvFile(const std::filesystem::path& path, std::vector<std::uint32_t>& outWords, std::string& error) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) {
        error = "Failed to open SPIR-V: " + path.string();
        return false;
    }
    const auto sz = in.tellg();
    if (sz < 20 || (sz % 4) != 0) {
        error = "Invalid SPIR-V byte length: " + path.string();
        return false;
    }
    outWords.resize(static_cast<std::size_t>(sz) / 4);
    in.seekg(0, std::ios::beg);
    if (!in.read(reinterpret_cast<char*>(outWords.data()), sz)) {
        error = "Failed reading SPIR-V: " + path.string();
        return false;
    }
    if (outWords[0] != 0x07230203u) {
        error = "Invalid SPIR-V magic in " + path.string();
        return false;
    }
    return true;
}

namespace {

std::vector<SpirvVertexInput> reflectSpirvIoVariables(std::span<const std::uint32_t> spvWords, std::uint32_t storageClass) {
    std::vector<SpirvVertexInput> result;
    if (spvWords.size() < 5 || spvWords[0] != 0x07230203u) return result;

    std::unordered_map<std::uint32_t, std::uint32_t> idToLoc;
    std::unordered_map<std::uint32_t, std::uint32_t> intTypes; // typeId -> signedness (0=uint, 1=sint)
    std::unordered_map<std::uint32_t, std::pair<std::uint32_t, std::uint32_t>> vecTypes; // typeId -> {elemType, count}
    std::unordered_map<std::uint32_t, std::uint32_t> ptrTypes; // typeId -> pointeeType
    std::vector<std::pair<std::uint32_t, std::uint32_t>> vars; // {varId, ptrTypeId}

    std::size_t idx = 5;
    while (idx < spvWords.size()) {
        const std::uint32_t w0 = spvWords[idx];
        const std::uint32_t op = w0 & 0xFFFFu;
        const std::uint32_t wc = w0 >> 16;
        if (wc == 0 || idx + wc > spvWords.size()) break;
        if (op == 71 && wc >= 4 && spvWords[idx + 2] == 30u) { // OpDecorate(id, Location=30, val)
            idToLoc[spvWords[idx + 1]] = spvWords[idx + 3];
        } else if (op == 21 && wc >= 4) { // OpTypeInt(id, width, signedness)
            intTypes[spvWords[idx + 1]] = spvWords[idx + 3];
        } else if (op == 23 && wc >= 4) { // OpTypeVector(id, componentType, componentCount)
            vecTypes[spvWords[idx + 1]] = {spvWords[idx + 2], spvWords[idx + 3]};
        } else if (op == 32 && wc >= 4) { // OpTypePointer(id, storageClass, type)
            ptrTypes[spvWords[idx + 1]] = spvWords[idx + 3];
        } else if (op == 59 && wc >= 4 && spvWords[idx + 3] == storageClass) { // OpVariable(resultType, resultId, sc)
            vars.emplace_back(spvWords[idx + 2], spvWords[idx + 1]);
        }
        idx += wc;
    }

    for (const auto& [varId, ptrTypeId] : vars) {
        const auto lit = idToLoc.find(varId);
        if (lit == idToLoc.end()) continue;

        std::uint32_t typeId = ptrTypeId;
        if (const auto pit = ptrTypes.find(typeId); pit != ptrTypes.end()) {
            typeId = pit->second;
        }
        std::uint32_t comps = 1;
        if (const auto vit = vecTypes.find(typeId); vit != vecTypes.end()) {
            comps = std::clamp(vit->second.second, 1u, 4u);
            typeId = vit->second.first;
        }
        SpirvVertexInput info;
        info.location = lit->second;
        info.components = comps;
        if (const auto iit = intTypes.find(typeId); iit != intTypes.end()) {
            info.isUint = (iit->second == 0u);
            info.isSint = (iit->second != 0u);
        }
        result.push_back(info);
    }

    std::sort(result.begin(), result.end(), [](const SpirvVertexInput& a, const SpirvVertexInput& b) {
        return a.location < b.location;
    });
    result.erase(std::unique(result.begin(), result.end(), [](const SpirvVertexInput& a, const SpirvVertexInput& b) {
        return a.location == b.location;
    }), result.end());
    return result;
}

} // namespace

std::vector<SpirvVertexInput> VkShaderCache::readSpirvVertexInputs(std::span<const std::uint32_t> spvWords) {
    return reflectSpirvIoVariables(spvWords, 1u);
}

std::vector<std::uint32_t> VkShaderCache::readSpirvInputLocations(std::span<const std::uint32_t> spvWords) {
    const auto inputs = readSpirvVertexInputs(spvWords);
    std::vector<std::uint32_t> locations;
    locations.reserve(inputs.size());
    for (const auto& in : inputs) {
        locations.push_back(in.location);
    }
    return locations;
}

std::uint32_t VkShaderCache::readSpirvFragmentOutputCount(std::span<const std::uint32_t> spvWords) {
    const auto outs = reflectSpirvIoVariables(spvWords, 3u);
    if (outs.empty()) return 0u;
    return std::max<std::uint32_t>(static_cast<std::uint32_t>(outs.size()), outs.back().location + 1u);
}

const ShaderVariantRef* VkShaderCache::matchVariant(
    const ShaderAsset& shader,
    std::int32_t subShaderIndex,
    std::int32_t passIndex,
    const std::vector<std::string>& materialKeywords) {
    if (subShaderIndex < 0 || static_cast<std::size_t>(subShaderIndex) >= shader.subShaders.size()) return nullptr;
    const auto& sub = shader.subShaders[static_cast<std::size_t>(subShaderIndex)];
    if (passIndex < 0 || static_cast<std::size_t>(passIndex) >= sub.passes.size()) return nullptr;
    const auto& variants = sub.passes[static_cast<std::size_t>(passIndex)].vulkanVariants;
    if (variants.empty()) return nullptr;

    std::unordered_set<std::string> active(materialKeywords.begin(), materialKeywords.end());
    const bool hasEnableMv = std::find(shader.keywordNames.begin(), shader.keywordNames.end(), "HG_ENABLE_MV") != shader.keywordNames.end();
    if (hasEnableMv) active.insert("HG_ENABLE_MV");

    auto scoreFn = [&](const ShaderVariantRef& v) -> int {
        bool allInActive = true;
        int matched = 0, extraPenalty = 0;
        for (const auto& kw : v.keywords) {
            if (active.contains(kw)) {
                matched++;
            } else {
                allInActive = false;
                if (kw.rfind("STEREO_", 0) == 0 || kw == "HG_EDITOR" || kw == "DEBUG_REGULAR" ||
                    kw == "DEBUG_FULLSCREEN" || kw == "UNITY_SINGLE_PASS_STEREO") {
                    extraPenalty += 10000;
                } else {
                    extraPenalty += 100;
                }
            }
        }
        if (allInActive && v.keywords.size() == active.size()) {
            return 1000000 + v.group * 100;
        }
        const int missing = static_cast<int>(active.size()) - matched;
        return matched * 1000 - missing * 10 - extraPenalty + v.group;
    };

    const ShaderVariantRef* best = &variants[0];
    int bestScore = scoreFn(variants[0]);
    for (std::size_t i = 1; i < variants.size(); ++i) {
        const int s = scoreFn(variants[i]);
        if (s > bestScore) {
            bestScore = s;
            best = &variants[i];
        }
    }
    return best;
}

bool VkShaderCache::ensureLoaded(const std::filesystem::path& vkBlobPath, std::string& error) {
    const std::string key = vkBlobPath.string();
    if (loadedContainers_.contains(key)) return true;

    std::ifstream in(vkBlobPath, std::ios::binary);
    if (!in) {
        error = "Failed to open vkblob container: " + key;
        return false;
    }
    char magic[8]{};
    std::int32_t ver = 0, subCount = 0;
    if (!in.read(magic, 8) || std::memcmp(magic, "EFFVKSH1", 8) != 0 ||
        !readLittleEndianStream(in, ver) || ver != 1 ||
        !readLittleEndianStream(in, subCount) || subCount < 0) {
        error = "Invalid EFFVKSH1 header in " + key;
        return false;
    }

    std::unordered_map<std::int32_t, CachedSubShaderSegments> containerMap;
    for (int s = 0; s < subCount; ++s) {
        std::int32_t subIdx = 0, lod = 0, compType = 0, segCount = 0;
        if (!readLittleEndianStream(in, subIdx) || !readLittleEndianStream(in, lod) ||
            !readLittleEndianStream(in, compType) || !readLittleEndianStream(in, segCount) || segCount < 0) {
            error = "Corrupt SubShader entry in " + key;
            return false;
        }
        CachedSubShaderSegments cached;
        cached.segments.resize(static_cast<std::size_t>(segCount));
        for (int i = 0; i < segCount; ++i) {
            std::int32_t cLen = 0, uLen = 0;
            if (!readLittleEndianStream(in, cLen) || !readLittleEndianStream(in, uLen) || cLen < 0 || uLen < 0) {
                error = "Corrupt segment sizes in " + key;
                return false;
            }
            std::vector<std::uint8_t> comp(static_cast<std::size_t>(cLen));
            if (cLen > 0 && !in.read(reinterpret_cast<char*>(comp.data()), cLen)) {
                error = "Truncated segment payload in " + key;
                return false;
            }
            if (uLen == 0) continue;
            if (cLen == uLen || compType == 0) {
                cached.segments[static_cast<std::size_t>(i)] = std::move(comp);
            } else if (compType == 3) {
                cached.segments[static_cast<std::size_t>(i)].resize(static_cast<std::size_t>(uLen));
                const int dec = LZ4_decompress_safe(
                    reinterpret_cast<const char*>(comp.data()),
                    reinterpret_cast<char*>(cached.segments[static_cast<std::size_t>(i)].data()),
                    cLen,
                    uLen
                );
                if (dec != uLen) {
                    error = "LZ4 decompression failed in " + key;
                    return false;
                }
            } else {
                error = "Unsupported compression type in " + key;
                return false;
            }
        }
        if (!cached.segments.empty() && cached.segments[0].size() >= 4) {
            const auto& seg0 = cached.segments[0];
            std::int32_t tableCount = 0;
            std::memcpy(&tableCount, seg0.data(), 4);
            if (tableCount < 0 || static_cast<std::size_t>(tableCount) * 12 > seg0.size() - 4) {
                error = "Corrupt segment 0 table in " + key;
                return false;
            }
            cached.table.resize(static_cast<std::size_t>(tableCount));
            std::memcpy(cached.table.data(), seg0.data() + 4, static_cast<std::size_t>(tableCount) * 12);
        }
        containerMap[subIdx] = std::move(cached);
    }
    loadedContainers_.emplace(key, std::move(containerMap));
    return true;
}

bool VkShaderCache::decodeVariantFromVkBlob(
    const ShaderAsset& shader,
    std::int32_t subShaderIndex,
    std::int32_t blobIndex,
    std::int32_t paramBlobIndex,
    DecodedVariantPayload& out,
    std::string& error) {
    if (!ensureLoaded(shader.vkBlobPath, error)) return false;
    const auto& subMap = loadedContainers_.at(shader.vkBlobPath.string());
    auto subIt = subMap.find(subShaderIndex);
    if (subIt == subMap.end()) {
        error = "SubShader index not found in vkblob container";
        return false;
    }
    const auto& sub = subIt->second;
    if (blobIndex < 0 || static_cast<std::size_t>(blobIndex) >= sub.table.size()) {
        error = "Shader blobIndex out of bounds";
        return false;
    }
    const auto& progRef = sub.table[static_cast<std::size_t>(blobIndex)];
    if (progRef.seg < 0 || static_cast<std::size_t>(progRef.seg) >= sub.segments.size()) {
        error = "Shader segment index out of bounds";
        return false;
    }
    const auto& seg = sub.segments[static_cast<std::size_t>(progRef.seg)];
    if (progRef.offset < 0 || progRef.length <= 28 ||
        static_cast<std::size_t>(progRef.offset + progRef.length) > seg.size()) {
        error = "Shader entry slice out of bounds";
        return false;
    }

    const std::uint8_t* ptr = seg.data() + progRef.offset;
    std::size_t pos = 0;
    auto readI32 = [&](std::int32_t& v) {
        if (pos + 4 > static_cast<std::size_t>(progRef.length)) return false;
        std::memcpy(&v, ptr + pos, 4);
        pos += 4;
        return true;
    };

    std::int32_t ver = 0, ptype = 0, kwCount = 0;
    if (!readI32(ver) || !readI32(ptype) || ptype != 25 || pos + 16 > static_cast<std::size_t>(progRef.length)) {
        error = "Invalid Vulkan GPU program header";
        return false;
    }
    pos += 16;
    if (!readI32(kwCount) || kwCount < 0) return false;
    out.matchedKeywords.clear();
    out.matchedKeywords.reserve(static_cast<std::size_t>(kwCount));
    for (int k = 0; k < kwCount; ++k) {
        std::int32_t sl = 0;
        if (!readI32(sl) || sl < 0 || pos + static_cast<std::size_t>(sl) > static_cast<std::size_t>(progRef.length)) return false;
        out.matchedKeywords.emplace_back(reinterpret_cast<const char*>(ptr + pos), static_cast<std::size_t>(sl));
        pos += static_cast<std::size_t>(sl);
        pos = (pos + 3) & ~std::size_t(3);
    }

    std::int32_t codeLen = 0;
    if (!readI32(codeLen) || codeLen < 8 || pos + static_cast<std::size_t>(codeLen) > static_cast<std::size_t>(progRef.length)) {
        error = "Corrupt Vulkan GPU program code payload";
        return false;
    }
    const std::uint8_t* code = ptr + pos;
    std::int32_t minOff = codeLen;
    out.vertexSpirv.clear();
    out.fragmentSpirv.clear();

    for (int slot = 0; slot < 9 && (4 + (slot + 1) * 8) <= minOff; ++slot) {
        std::int32_t so = 0, ss = 0;
        std::memcpy(&so, code + 4 + slot * 8, 4);
        std::memcpy(&ss, code + 8 + slot * 8, 4);
        if (ss <= 0) continue;
        if (so < 0 || so + ss > codeLen) {
            error = "SMOL-V slice out of range";
            return false;
        }
        if (so < minOff) minOff = so;

        const std::size_t decSize = smolv::GetDecodedBufferSize(code + so, static_cast<std::size_t>(ss));
        if (decSize == 0 || (decSize % 4) != 0) {
            error = "SMOL-V GetDecodedBufferSize failed";
            return false;
        }
        std::vector<std::uint32_t> spv(decSize / 4);
        if (!smolv::Decode(code + so, static_cast<std::size_t>(ss), spv.data(), decSize)) {
            error = "SMOL-V Decode failed";
            return false;
        }
        const int stage = detectSpirvStage(spv, slot);
        if (stage == 0) out.vertexSpirv = std::move(spv);
        else if (stage == 4) out.fragmentSpirv = std::move(spv);
    }

    if (paramBlobIndex >= 0 && static_cast<std::size_t>(paramBlobIndex) < sub.table.size()) {
        const auto& pRef = sub.table[static_cast<std::size_t>(paramBlobIndex)];
        if (pRef.seg >= 0 && static_cast<std::size_t>(pRef.seg) < sub.segments.size()) {
            const auto& pSeg = sub.segments[static_cast<std::size_t>(pRef.seg)];
            if (pRef.offset >= 0 && static_cast<std::size_t>(pRef.offset + pRef.length) <= pSeg.size()) {
                EffectPackageLoader::parseParamBlobBinary(
                    std::span<const std::uint8_t>(pSeg.data() + pRef.offset, static_cast<std::size_t>(pRef.length)),
                    out.params,
                    error
                );
            }
        }
    }

    out.blobIndex = blobIndex;
    out.paramBlobIndex = paramBlobIndex;
    return !out.vertexSpirv.empty() && !out.fragmentSpirv.empty();
}

} // namespace ev

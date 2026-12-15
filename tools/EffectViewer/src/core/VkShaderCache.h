#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <unordered_map>
#include <vector>

#include "core/AssetTypes.h"

namespace ev {

struct DecodedVariantPayload {
    std::vector<std::uint32_t> vertexSpirv;
    std::vector<std::uint32_t> fragmentSpirv;
    ParamBlobData params;
    std::int32_t blobIndex = -1;
    std::int32_t paramBlobIndex = -1;
    std::vector<std::string> matchedKeywords;
};

// Loads pre-decoded .spv/.param.json OR live-decompresses EFFVKSH1 (.vkblob.bin) via LZ4 + SMOL-V
// whenever material shader keywords are toggled interactively.
struct SpirvVertexInput {
    std::uint32_t location = 0;
    bool isUint = false;
    bool isSint = false;
    std::uint32_t components = 4;
};

class VkShaderCache {
public:
    static bool loadSpirvFile(const std::filesystem::path& path, std::vector<std::uint32_t>& outWords, std::string& error);
    static std::vector<SpirvVertexInput> readSpirvVertexInputs(std::span<const std::uint32_t> spvWords);
    static std::vector<std::uint32_t> readSpirvInputLocations(std::span<const std::uint32_t> spvWords);
    static std::uint32_t readSpirvFragmentOutputCount(std::span<const std::uint32_t> spvWords);

    static const ShaderVariantRef* matchVariant(
        const ShaderAsset& shader,
        std::int32_t subShaderIndex,
        std::int32_t passIndex,
        const std::vector<std::string>& materialKeywords
    );

    bool decodeVariantFromVkBlob(
        const ShaderAsset& shader,
        std::int32_t subShaderIndex,
        std::int32_t blobIndex,
        std::int32_t paramBlobIndex,
        DecodedVariantPayload& out,
        std::string& error
    );

private:
    struct SegTableEntry {
        std::int32_t offset = 0;
        std::int32_t length = 0;
        std::int32_t seg = 0;
    };
    struct CachedSubShaderSegments {
        std::vector<std::vector<std::uint8_t>> segments;
        std::vector<SegTableEntry> table;
    };

    bool ensureLoaded(const std::filesystem::path& vkBlobPath, std::string& error);

    // keyed by vkBlobPath.string() -> subShaderIndex -> segments
    std::unordered_map<std::string, std::unordered_map<std::int32_t, CachedSubShaderSegments>> loadedContainers_;
};

} // namespace ev

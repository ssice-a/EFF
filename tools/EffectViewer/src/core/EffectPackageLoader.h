#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "core/AssetTypes.h"

namespace ev {

class EffectPackageLoader {
public:
    static bool loadPackage(const std::filesystem::path& efffxDir, EffectPackage& out, std::string& error);
    static bool loadTexBin(const std::filesystem::path& path, TextureAsset& out, std::string& error);
    static bool loadMeshBin(const std::filesystem::path& path, MeshAsset& out, std::string& error);
    static bool loadParamBlobJson(const std::filesystem::path& path, ParamBlobData& out, std::string& error);
    static ParamBlobData parseParamBlobJson(const nlohmann::json& j);
    static bool parseParamBlobBinary(std::span<const std::uint8_t> bytes, ParamBlobData& out, std::string& error);

    static void packUnityPerMaterial(
        const ParamConstantBufferMeta& cb,
        const ShaderAsset* shader,
        const MaterialAsset& material,
        const std::map<std::string, TextureAsset>& texturesById,
        std::vector<std::uint8_t>& outBytes,
        const ParamConstantBufferMeta* commonCb = nullptr
    );
};

} // namespace ev

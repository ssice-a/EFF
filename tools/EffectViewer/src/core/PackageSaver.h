#pragma once

#include <string>
#include <vector>

#include "core/AssetTypes.h"

namespace ev {

struct SaveResult {
    int filesWritten = 0;
    std::vector<std::string> modifiedRelativePaths;
};

class PackageSaver {
public:
    // Writes modified transforms, active states, ParticleSystem/Renderer properties,
    // and Material keywords/floats/ints/colors/ST directly into objects/*.json inside pkg.rootDir.
    static bool saveEdits(const EffectPackage& pkg, SaveResult& outResult, std::string& error);

    // Writes an EFF_EFFECT_EDIT v1 document (suitable for `AnimeStudio.GUI.exe --build-eff-effects`)
    // referencing SHA-256 hashes of baseline source/manifest.json, effect.json, and objects/*.json
    // without mutating baseline objects/*.json or source/ snapshots inside pkg.rootDir.
    static bool exportEffEdits(const EffectPackage& pkg,
                               const std::filesystem::path& outEditsJsonPath,
                               SaveResult& outResult,
                               std::string& error);
};

} // namespace ev

#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "core/AssetTypes.h"

namespace ev {

struct NodeEditState {
    std::string identity;
    std::string name;
    std::string gameObjectJsonPath;
    std::string transformIdentity;
    std::string transformJsonPath;
    std::string parentTransformIdentity;
    std::int32_t parentIndex = -1;
    std::vector<std::int32_t> childIndices;

    glm::vec3 localPosition{0.0f};
    glm::quat localRotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 localScale{1.0f};
    bool activeSelf = true;
    bool visible = true;
    bool solo = false;
    bool deletedInEdit = false;
    bool isCloned = false;
    std::string templateNodeIdentity;
    std::string templateTransformIdentity;
    std::string templatePsIdentity;
    std::string templatePrIdentity;

    bool hasParticleSystem = false;
    ParticleSystemData particleSystem;
    bool hasParticleRenderer = false;
    ParticleRendererData particleRenderer;
    bool hasMeshRenderer = false;
    std::string staticMeshIdentity;
    std::vector<std::string> staticMaterialIdentities;
    bool hasLineRenderer = false;
    LineRendererData lineRenderer;
    bool hasVfxTrailRenderer = false;
    VfxTrailRendererData vfxTrailRenderer;
    bool hasVfxBillboard = false;
    int billboardMode = 0;
    glm::vec3 billboardRotationDeg{0.0f};
};

struct MaterialEditState {
    std::int32_t renderQueue = 3000;
    std::vector<std::string> liveKeywords;
    std::map<std::string, float> floatProps;
    std::map<std::string, std::int32_t> intProps;
    std::map<std::string, glm::vec4> colorProps;
    std::vector<glm::vec2> texScales;
    std::vector<glm::vec2> texOffsets;
};

struct PackageEditState {
    std::vector<NodeEditState> nodes;
    std::vector<MaterialEditState> materials;
    EffectSettingData effectSetting;
    EffectAnimationData effectAnimation;
    bool applyEffectAnim = true;
    bool applyLogicDelay = false;

    [[nodiscard]] bool equals(const PackageEditState& other) const;
};

struct PackageDiffEntry {
    std::string category;
    std::string target;
    std::string detail;
};

class EditHistory {
public:
    static constexpr std::size_t kMaxEntries = 64;

    [[nodiscard]] static PackageEditState capture(const EffectPackage& pkg);
    static void apply(const PackageEditState& state, EffectPackage& pkg);
    [[nodiscard]] static std::vector<PackageDiffEntry> diff(const PackageEditState& baseline,
                                                             const PackageEditState& current,
                                                             const EffectPackage& pkgContext);

    void reset(const EffectPackage& pkg);
    bool commitIfChanged(const EffectPackage& pkg, const std::string& label);

    bool undo(EffectPackage& pkg, std::string* outLabel = nullptr);
    bool redo(EffectPackage& pkg, std::string* outLabel = nullptr);

    [[nodiscard]] bool canUndo() const { return !entries_.empty() && cursor_ > 0; }
    [[nodiscard]] bool canRedo() const { return cursor_ + 1 < entries_.size(); }
    [[nodiscard]] std::size_t entryCount() const { return entries_.size(); }
    [[nodiscard]] std::size_t cursorIndex() const { return cursor_; }
    [[nodiscard]] std::string undoLabel() const;
    [[nodiscard]] std::string redoLabel() const;
    [[nodiscard]] const PackageEditState* baselineState() const;

private:
    struct Entry {
        std::string label;
        PackageEditState state;
    };

    std::vector<Entry> entries_;
    std::size_t cursor_ = 0;
};

} // namespace ev

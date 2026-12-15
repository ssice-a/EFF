#pragma once

#include <cstdint>
#include <functional>
#include <vector>

#include <glm/glm.hpp>

#include "core/AssetTypes.h"

namespace ev {

class ParticleSimulator {
public:
    using WorldPoseFn = std::function<glm::mat4(std::size_t nodeIndex, float vfxTimelineSec)>;

    struct NodePoseSample {
        glm::mat4 worldMatrix{1.0f};
        glm::vec3 localScale{1.0f};
        bool active = true;
        float emissionRateOverride = -1.0f;
    };
    using NodePoseSampleFn = std::function<NodePoseSample(std::size_t nodeIndex, float vfxTimelineSec)>;

    struct EmitterOutput {
        std::size_t nodeIndex = 0;
        std::vector<SimulatedParticle> particles;
        std::vector<SimulatedTrailRibbon> trailRibbons;
    };

    void simulatePackage(const EffectPackage& pkg, float timelineSeconds);
    void simulatePackage(const EffectPackage& pkg, float timelineSeconds, const WorldPoseFn& sampleNodeWorldAt);
    void simulatePackage(const EffectPackage& pkg, float timelineSeconds, const NodePoseSampleFn& sampleNodeAt);
    void reset() { emitters_.clear(); totalParticles_ = 0; }

    [[nodiscard]] const EmitterOutput* findEmitter(std::size_t nodeIndex) const;
    [[nodiscard]] const std::vector<EmitterOutput>& emitters() const { return emitters_; }
    [[nodiscard]] std::size_t totalAliveParticles() const { return totalParticles_; }

private:
    std::vector<EmitterOutput> emitters_;
    std::size_t totalParticles_ = 0;
};

} // namespace ev

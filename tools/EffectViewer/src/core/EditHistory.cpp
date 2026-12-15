#include "core/EditHistory.h"

#include <cmath>
#include <sstream>

namespace ev {
namespace {

bool approxEq(float a, float b, float eps = 1e-6f) {
    return std::abs(a - b) <= eps;
}

bool vec2Eq(const glm::vec2& a, const glm::vec2& b) {
    return approxEq(a.x, b.x) && approxEq(a.y, b.y);
}

bool vec3Eq(const glm::vec3& a, const glm::vec3& b) {
    return approxEq(a.x, b.x) && approxEq(a.y, b.y) && approxEq(a.z, b.z);
}

bool vec4Eq(const glm::vec4& a, const glm::vec4& b) {
    return approxEq(a.x, b.x) && approxEq(a.y, b.y) && approxEq(a.z, b.z) && approxEq(a.w, b.w);
}

bool quatEq(const glm::quat& a, const glm::quat& b) {
    return approxEq(a.x, b.x) && approxEq(a.y, b.y) && approxEq(a.z, b.z) && approxEq(a.w, b.w);
}

bool animCurveEq(const AnimationCurve& a, const AnimationCurve& b) {
    if (a.preInfinity != b.preInfinity || a.postInfinity != b.postInfinity || a.keys.size() != b.keys.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.keys.size(); ++i) {
        if (!approxEq(a.keys[i].time, b.keys[i].time) ||
            !approxEq(a.keys[i].value, b.keys[i].value) ||
            !approxEq(a.keys[i].inSlope, b.keys[i].inSlope) ||
            !approxEq(a.keys[i].outSlope, b.keys[i].outSlope)) {
            return false;
        }
    }
    return true;
}

bool minMaxCurveEq(const MinMaxCurve& a, const MinMaxCurve& b) {
    return a.minMaxState == b.minMaxState &&
           approxEq(a.scalar, b.scalar) &&
           approxEq(a.minScalar, b.minScalar) &&
           animCurveEq(a.maxCurve, b.maxCurve) &&
           animCurveEq(a.minCurve, b.minCurve);
}

bool gradientEq(const Gradient& a, const Gradient& b) {
    if (a.mode != b.mode || a.colorKeys.size() != b.colorKeys.size() || a.alphaKeys.size() != b.alphaKeys.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.colorKeys.size(); ++i) {
        if (!approxEq(a.colorKeys[i].time, b.colorKeys[i].time) || !vec3Eq(a.colorKeys[i].color, b.colorKeys[i].color)) {
            return false;
        }
    }
    for (std::size_t i = 0; i < a.alphaKeys.size(); ++i) {
        if (!approxEq(a.alphaKeys[i].time, b.alphaKeys[i].time) || !approxEq(a.alphaKeys[i].alpha, b.alphaKeys[i].alpha)) {
            return false;
        }
    }
    return true;
}

bool minMaxGradientEq(const MinMaxGradient& a, const MinMaxGradient& b) {
    return a.minMaxState == b.minMaxState &&
           vec4Eq(a.minColor, b.minColor) &&
           vec4Eq(a.maxColor, b.maxColor) &&
           gradientEq(a.minGradient, b.minGradient) &&
           gradientEq(a.maxGradient, b.maxGradient);
}

bool burstsEq(const std::vector<ParticleBurst>& a, const std::vector<ParticleBurst>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (!approxEq(a[i].time, b[i].time) ||
            !minMaxCurveEq(a[i].count, b[i].count) ||
            a[i].cycleCount != b[i].cycleCount ||
            !approxEq(a[i].repeatInterval, b[i].repeatInterval) ||
            !approxEq(a[i].probability, b[i].probability)) {
            return false;
        }
    }
    return true;
}

bool particleSystemEq(const ParticleSystemData& a, const ParticleSystemData& b) {
    if (a.enabled != b.enabled ||
        !approxEq(a.lengthInSec, b.lengthInSec) ||
        a.looping != b.looping ||
        a.prewarm != b.prewarm ||
        !approxEq(a.startDelay, b.startDelay) ||
        !approxEq(a.simulationSpeed, b.simulationSpeed) ||
        a.moveWithTransform != b.moveWithTransform ||
        a.scalingMode != b.scalingMode ||
        a.maxNumParticles != b.maxNumParticles ||
        !approxEq(a.startLifetime, b.startLifetime) ||
        !approxEq(a.startSpeed, b.startSpeed) ||
        !approxEq(a.startSize, b.startSize) ||
        !vec4Eq(a.startColor, b.startColor) ||
        !approxEq(a.rateOverTime, b.rateOverTime) ||
        !minMaxCurveEq(a.startLifetimeCurve, b.startLifetimeCurve) ||
        !minMaxCurveEq(a.startSpeedCurve, b.startSpeedCurve) ||
        !minMaxCurveEq(a.startSizeCurve, b.startSizeCurve) ||
        !minMaxCurveEq(a.startSizeYCurve, b.startSizeYCurve) ||
        !minMaxCurveEq(a.startSizeZCurve, b.startSizeZCurve) ||
        a.size3D != b.size3D ||
        !minMaxCurveEq(a.startRotationXCurve, b.startRotationXCurve) ||
        !minMaxCurveEq(a.startRotationYCurve, b.startRotationYCurve) ||
        !minMaxCurveEq(a.startRotationZCurve, b.startRotationZCurve) ||
        a.rotation3D != b.rotation3D ||
        !minMaxGradientEq(a.startColorGradient, b.startColorGradient) ||
        !minMaxCurveEq(a.gravityModifierCurve, b.gravityModifierCurve) ||
        a.emissionEnabled != b.emissionEnabled ||
        !minMaxCurveEq(a.rateOverTimeCurve, b.rateOverTimeCurve) ||
        !minMaxCurveEq(a.rateOverDistanceCurve, b.rateOverDistanceCurve) ||
        !burstsEq(a.bursts, b.bursts)) {
        return false;
    }

    if (a.shape.enabled != b.shape.enabled || a.shape.type != b.shape.type ||
        !approxEq(a.shape.angleDeg, b.shape.angleDeg) || !approxEq(a.shape.radius, b.shape.radius) ||
        !approxEq(a.shape.length, b.shape.length) || !approxEq(a.shape.arcDeg, b.shape.arcDeg) ||
        !approxEq(a.shape.radiusThickness, b.shape.radiusThickness) ||
        !approxEq(a.shape.randomDirectionAmount, b.shape.randomDirectionAmount) ||
        !approxEq(a.shape.sphericalDirectionAmount, b.shape.sphericalDirectionAmount) ||
        !approxEq(a.shape.randomPositionAmount, b.shape.randomPositionAmount) ||
        a.shape.alignToDirection != b.shape.alignToDirection ||
        !vec3Eq(a.shape.position, b.shape.position) || !vec3Eq(a.shape.rotationDeg, b.shape.rotationDeg) ||
        !vec3Eq(a.shape.scale, b.shape.scale)) {
        return false;
    }

    if (a.sizeOverLifetime.enabled != b.sizeOverLifetime.enabled ||
        a.sizeOverLifetime.separateAxes != b.sizeOverLifetime.separateAxes ||
        !minMaxCurveEq(a.sizeOverLifetime.x, b.sizeOverLifetime.x) ||
        !minMaxCurveEq(a.sizeOverLifetime.y, b.sizeOverLifetime.y) ||
        !minMaxCurveEq(a.sizeOverLifetime.z, b.sizeOverLifetime.z) ||
        a.rotationOverLifetime.enabled != b.rotationOverLifetime.enabled ||
        a.rotationOverLifetime.separateAxes != b.rotationOverLifetime.separateAxes ||
        !minMaxCurveEq(a.rotationOverLifetime.x, b.rotationOverLifetime.x) ||
        !minMaxCurveEq(a.rotationOverLifetime.y, b.rotationOverLifetime.y) ||
        !minMaxCurveEq(a.rotationOverLifetime.z, b.rotationOverLifetime.z) ||
        a.colorOverLifetimeEnabled != b.colorOverLifetimeEnabled ||
        !minMaxGradientEq(a.colorOverLifetime, b.colorOverLifetime) ||
        a.velocityOverLifetime.enabled != b.velocityOverLifetime.enabled ||
        a.velocityOverLifetime.inWorldSpace != b.velocityOverLifetime.inWorldSpace ||
        !minMaxCurveEq(a.velocityOverLifetime.x, b.velocityOverLifetime.x) ||
        !minMaxCurveEq(a.velocityOverLifetime.y, b.velocityOverLifetime.y) ||
        !minMaxCurveEq(a.velocityOverLifetime.z, b.velocityOverLifetime.z) ||
        a.noise.enabled != b.noise.enabled ||
        !minMaxCurveEq(a.noise.strength, b.noise.strength) ||
        !approxEq(a.noise.frequency, b.noise.frequency) ||
        !minMaxCurveEq(a.noise.scrollSpeed, b.noise.scrollSpeed) ||
        a.noise.damping != b.noise.damping ||
        a.textureSheet.enabled != b.textureSheet.enabled ||
        a.textureSheet.tilesX != b.textureSheet.tilesX ||
        a.textureSheet.tilesY != b.textureSheet.tilesY ||
        !approxEq(a.textureSheet.fps, b.textureSheet.fps) ||
        !minMaxCurveEq(a.textureSheet.startFrame, b.textureSheet.startFrame) ||
        !approxEq(a.textureSheet.flipU, b.textureSheet.flipU) ||
        !approxEq(a.textureSheet.flipV, b.textureSheet.flipV) ||
        a.customData.enabled != b.customData.enabled ||
        a.customData.mode0 != b.customData.mode0 ||
        a.customData.mode1 != b.customData.mode1) {
        return false;
    }

    if (a.inheritVelocity.enabled != b.inheritVelocity.enabled ||
        a.inheritVelocity.mode != b.inheritVelocity.mode ||
        !minMaxCurveEq(a.inheritVelocity.curve, b.inheritVelocity.curve) ||
        a.sizeBySpeed.enabled != b.sizeBySpeed.enabled || !vec2Eq(a.sizeBySpeed.range, b.sizeBySpeed.range) ||
        a.rotationBySpeed.enabled != b.rotationBySpeed.enabled || !vec2Eq(a.rotationBySpeed.range, b.rotationBySpeed.range) ||
        a.colorBySpeed.enabled != b.colorBySpeed.enabled || !vec2Eq(a.colorBySpeed.range, b.colorBySpeed.range)) {
        return false;
    }

    if (a.subModule.enabled != b.subModule.enabled ||
        a.subModule.subEmitters.size() != b.subModule.subEmitters.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.subModule.subEmitters.size(); ++i) {
        const auto& sa = a.subModule.subEmitters[i];
        const auto& sb = b.subModule.subEmitters[i];
        if (sa.targetNodeIndex != sb.targetNodeIndex || sa.type != sb.type ||
            sa.properties != sb.properties || !approxEq(sa.emitProbability, sb.emitProbability)) {
            return false;
        }
    }

    const auto& ta = a.trail;
    const auto& tb = b.trail;
    return ta.enabled == tb.enabled && ta.mode == tb.mode &&
           approxEq(ta.ratio, tb.ratio) && minMaxCurveEq(ta.lifetime, tb.lifetime) &&
           approxEq(ta.minVertexDistance, tb.minVertexDistance) &&
           ta.textureMode == tb.textureMode && ta.ribbonCount == tb.ribbonCount &&
           ta.worldSpace == tb.worldSpace && ta.dieWithParticles == tb.dieWithParticles &&
           ta.sizeAffectsWidth == tb.sizeAffectsWidth && ta.sizeAffectsLifetime == tb.sizeAffectsLifetime &&
           ta.inheritParticleColor == tb.inheritParticleColor &&
           minMaxGradientEq(ta.colorOverLifetime, tb.colorOverLifetime) &&
           minMaxCurveEq(ta.widthOverTrail, tb.widthOverTrail) &&
           minMaxGradientEq(ta.colorOverTrail, tb.colorOverTrail);
}

bool particleRendererEq(const ParticleRendererData& a, const ParticleRendererData& b) {
    return a.enabled == b.enabled && a.renderMode == b.renderMode &&
           a.alignment == b.alignment && a.sortingOrder == b.sortingOrder &&
           approxEq(a.velocityScale, b.velocityScale) && approxEq(a.lengthScale, b.lengthScale);
}

bool effectSettingEq(const EffectSettingData& a, const EffectSettingData& b) {
    return a.present == b.present && a.enabled == b.enabled && a.bboxMode == b.bboxMode &&
           vec3Eq(a.bboxMin, b.bboxMin) && vec3Eq(a.bboxMax, b.bboxMax) &&
           a.isLoop == b.isLoop && approxEq(a.duration, b.duration) &&
           a.randomDelay == b.randomDelay && approxEq(a.delay, b.delay) &&
           approxEq(a.fadeoutTime, b.fadeoutTime) && a.timeScaleMode == b.timeScaleMode &&
           approxEq(a.cullDis, b.cullDis) && a.cullDisable == b.cullDisable && a.grounded == b.grounded;
}

bool effectAnimationEq(const EffectAnimationData& a, const EffectAnimationData& b) {
    return a.present == b.present && a.enabled == b.enabled && a.isEnableChangeState == b.isEnableChangeState;
}

} // namespace

bool PackageEditState::equals(const PackageEditState& other) const {
    if (nodes.size() != other.nodes.size() || materials.size() != other.materials.size() ||
        !effectSettingEq(effectSetting, other.effectSetting) ||
        !effectAnimationEq(effectAnimation, other.effectAnimation) ||
        applyEffectAnim != other.applyEffectAnim ||
        applyLogicDelay != other.applyLogicDelay) {
        return false;
    }
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const auto& a = nodes[i];
        const auto& b = other.nodes[i];
        if (!vec3Eq(a.localPosition, b.localPosition) ||
            !quatEq(a.localRotation, b.localRotation) ||
            !vec3Eq(a.localScale, b.localScale) ||
            a.name != b.name || a.parentIndex != b.parentIndex || a.childIndices != b.childIndices ||
            a.activeSelf != b.activeSelf || a.visible != b.visible || a.solo != b.solo ||
            a.deletedInEdit != b.deletedInEdit || a.isCloned != b.isCloned ||
            a.hasParticleSystem != b.hasParticleSystem || a.hasParticleRenderer != b.hasParticleRenderer ||
            a.hasLineRenderer != b.hasLineRenderer || a.hasVfxTrailRenderer != b.hasVfxTrailRenderer ||
            a.hasVfxBillboard != b.hasVfxBillboard || a.billboardMode != b.billboardMode ||
            !vec3Eq(a.billboardRotationDeg, b.billboardRotationDeg)) {
            return false;
        }
        if (a.hasParticleSystem && !particleSystemEq(a.particleSystem, b.particleSystem)) return false;
        if (a.hasParticleRenderer && !particleRendererEq(a.particleRenderer, b.particleRenderer)) return false;
        if (a.hasLineRenderer && (a.lineRenderer.enabled != b.lineRenderer.enabled ||
            !approxEq(a.lineRenderer.widthMultiplier, b.lineRenderer.widthMultiplier) ||
            a.lineRenderer.loop != b.lineRenderer.loop)) return false;
        if (a.hasVfxTrailRenderer && (a.vfxTrailRenderer.enabled != b.vfxTrailRenderer.enabled ||
            !approxEq(a.vfxTrailRenderer.timeLength, b.vfxTrailRenderer.timeLength) ||
            !approxEq(a.vfxTrailRenderer.widthScale, b.vfxTrailRenderer.widthScale) ||
            !approxEq(a.vfxTrailRenderer.delay, b.vfxTrailRenderer.delay))) return false;
    }
    for (std::size_t i = 0; i < materials.size(); ++i) {
        const auto& a = materials[i];
        const auto& b = other.materials[i];
        if (a.renderQueue != b.renderQueue || a.liveKeywords != b.liveKeywords ||
            a.intProps != b.intProps || a.floatProps.size() != b.floatProps.size() ||
            a.colorProps.size() != b.colorProps.size() ||
            a.texScales.size() != b.texScales.size() || a.texOffsets.size() != b.texOffsets.size()) {
            return false;
        }
        for (const auto& [k, v] : a.floatProps) {
            auto it = b.floatProps.find(k);
            if (it == b.floatProps.end() || !approxEq(v, it->second)) return false;
        }
        for (const auto& [k, v] : a.colorProps) {
            auto it = b.colorProps.find(k);
            if (it == b.colorProps.end() || !vec4Eq(v, it->second)) return false;
        }
        for (std::size_t k = 0; k < a.texScales.size(); ++k) {
            if (!vec2Eq(a.texScales[k], b.texScales[k]) || !vec2Eq(a.texOffsets[k], b.texOffsets[k])) {
                return false;
            }
        }
    }
    return true;
}

PackageEditState EditHistory::capture(const EffectPackage& pkg) {
    PackageEditState st;
    st.nodes.reserve(pkg.nodes.size());
    for (const auto& n : pkg.nodes) {
        NodeEditState ne;
        ne.identity = n.identity;
        ne.name = n.name;
        ne.gameObjectJsonPath = n.gameObjectJsonPath;
        ne.transformIdentity = n.transformIdentity;
        ne.transformJsonPath = n.transformJsonPath;
        ne.parentTransformIdentity = n.parentTransformIdentity;
        ne.parentIndex = n.parentIndex;
        ne.childIndices = n.childIndices;
        ne.localPosition = n.localPosition;
        ne.localRotation = n.localRotation;
        ne.localScale = n.localScale;
        ne.activeSelf = n.activeSelf;
        ne.visible = n.visible;
        ne.solo = n.solo;
        ne.deletedInEdit = n.deletedInEdit;
        ne.isCloned = n.isCloned;
        ne.templateNodeIdentity = n.templateNodeIdentity;
        ne.templateTransformIdentity = n.templateTransformIdentity;
        ne.templatePsIdentity = n.templatePsIdentity;
        ne.templatePrIdentity = n.templatePrIdentity;
        ne.hasParticleSystem = n.hasParticleSystem;
        if (n.hasParticleSystem) ne.particleSystem = n.particleSystem;
        ne.hasParticleRenderer = n.hasParticleRenderer;
        if (n.hasParticleRenderer) ne.particleRenderer = n.particleRenderer;
        ne.hasMeshRenderer = n.hasMeshRenderer;
        ne.staticMeshIdentity = n.staticMeshIdentity;
        ne.staticMaterialIdentities = n.staticMaterialIdentities;
        ne.hasLineRenderer = n.hasLineRenderer;
        if (n.hasLineRenderer) ne.lineRenderer = n.lineRenderer;
        ne.hasVfxTrailRenderer = n.hasVfxTrailRenderer;
        if (n.hasVfxTrailRenderer) ne.vfxTrailRenderer = n.vfxTrailRenderer;
        ne.hasVfxBillboard = n.hasVfxBillboard;
        ne.billboardMode = n.billboardMode;
        ne.billboardRotationDeg = n.billboardRotationDeg;
        st.nodes.push_back(std::move(ne));
    }
    st.materials.reserve(pkg.materials.size());
    for (const auto& m : pkg.materials) {
        MaterialEditState me;
        me.renderQueue = m.renderQueue;
        me.liveKeywords = m.liveKeywords;
        me.floatProps = m.floatProps;
        me.intProps = m.intProps;
        me.colorProps = m.colorProps;
        me.texScales.reserve(m.texProps.size());
        me.texOffsets.reserve(m.texProps.size());
        for (const auto& tp : m.texProps) {
            me.texScales.push_back(tp.scale);
            me.texOffsets.push_back(tp.offset);
        }
        st.materials.push_back(std::move(me));
    }
    st.effectSetting = pkg.effectSetting;
    st.effectAnimation = pkg.effectAnimation;
    st.applyEffectAnim = pkg.applyEffectAnim;
    st.applyLogicDelay = pkg.applyLogicDelay;
    return st;
}

void EditHistory::apply(const PackageEditState& state, EffectPackage& pkg) {
    pkg.nodes.resize(state.nodes.size());
    for (std::size_t i = 0; i < state.nodes.size(); ++i) {
        const auto& src = state.nodes[i];
        auto& dst = pkg.nodes[i];
        dst.identity = src.identity;
        dst.name = src.name;
        dst.gameObjectJsonPath = src.gameObjectJsonPath;
        dst.transformIdentity = src.transformIdentity;
        dst.transformJsonPath = src.transformJsonPath;
        dst.parentTransformIdentity = src.parentTransformIdentity;
        dst.parentIndex = src.parentIndex;
        dst.childIndices = src.childIndices;
        dst.localPosition = src.localPosition;
        dst.localRotation = src.localRotation;
        dst.localScale = src.localScale;
        dst.activeSelf = src.activeSelf;
        dst.visible = src.visible;
        dst.solo = src.solo;
        dst.deletedInEdit = src.deletedInEdit;
        dst.isCloned = src.isCloned;
        dst.templateNodeIdentity = src.templateNodeIdentity;
        dst.templateTransformIdentity = src.templateTransformIdentity;
        dst.templatePsIdentity = src.templatePsIdentity;
        dst.templatePrIdentity = src.templatePrIdentity;
        dst.hasParticleSystem = src.hasParticleSystem;
        dst.particleSystem = src.hasParticleSystem ? src.particleSystem : ParticleSystemData{};
        dst.hasParticleRenderer = src.hasParticleRenderer;
        dst.particleRenderer = src.hasParticleRenderer ? src.particleRenderer : ParticleRendererData{};
        dst.hasMeshRenderer = src.hasMeshRenderer;
        dst.staticMeshIdentity = src.staticMeshIdentity;
        dst.staticMaterialIdentities = src.staticMaterialIdentities;
        dst.hasLineRenderer = src.hasLineRenderer;
        dst.lineRenderer = src.hasLineRenderer ? src.lineRenderer : LineRendererData{};
        dst.hasVfxTrailRenderer = src.hasVfxTrailRenderer;
        dst.vfxTrailRenderer = src.hasVfxTrailRenderer ? src.vfxTrailRenderer : VfxTrailRendererData{};
        dst.hasVfxBillboard = src.hasVfxBillboard;
        dst.billboardMode = src.billboardMode;
        dst.billboardRotationDeg = src.billboardRotationDeg;
    }

    const std::size_t mCount = std::min(state.materials.size(), pkg.materials.size());
    for (std::size_t i = 0; i < mCount; ++i) {
        const auto& src = state.materials[i];
        auto& dst = pkg.materials[i];
        if (dst.liveKeywords != src.liveKeywords) {
            dst.liveKeywords = src.liveKeywords;
            dst.variantDirty = true;
        }
        dst.renderQueue = src.renderQueue;
        dst.floatProps = src.floatProps;
        dst.intProps = src.intProps;
        dst.colorProps = src.colorProps;
        const std::size_t tCount = std::min(dst.texProps.size(), src.texScales.size());
        for (std::size_t ti = 0; ti < tCount; ++ti) {
            dst.texProps[ti].scale = src.texScales[ti];
            dst.texProps[ti].offset = src.texOffsets[ti];
        }
        dst.uboDirty = true;
    }

    pkg.effectSetting = state.effectSetting;
    pkg.effectAnimation = state.effectAnimation;
    pkg.applyEffectAnim = state.applyEffectAnim;
    pkg.applyLogicDelay = state.applyLogicDelay;
    pkg.recomputeWorldMatrices();
}

std::vector<PackageDiffEntry> EditHistory::diff(const PackageEditState& baseline,
                                                const PackageEditState& current,
                                                const EffectPackage& pkgContext) {
    std::vector<PackageDiffEntry> out;
    const std::size_t nCount = std::min({baseline.nodes.size(), current.nodes.size(), pkgContext.nodes.size()});
    for (std::size_t i = 0; i < nCount; ++i) {
        const auto& a = baseline.nodes[i];
        const auto& b = current.nodes[i];
        const std::string& nm = pkgContext.nodes[i].name;
        if (a.deletedInEdit != b.deletedInEdit) {
            out.push_back({"节点结构", nm, b.deletedInEdit ? "已标记删除该发射器/节点" : "已恢复节点"});
            continue;
        }
        if (b.deletedInEdit) continue;
        if (a.name != b.name) {
            out.push_back({"名称", nm, "节点重命名为 " + b.name});
        }
        if (!vec3Eq(a.localPosition, b.localPosition) ||
            !quatEq(a.localRotation, b.localRotation) ||
            !vec3Eq(a.localScale, b.localScale)) {
            out.push_back({"变换", nm, "局部位置 / 旋转 / 缩放已修改"});
        }
        if (a.activeSelf != b.activeSelf) {
            out.push_back({"节点", nm, std::string("启用状态 -> ") + (b.activeSelf ? "启用" : "禁用")});
        }
        if (a.hasParticleSystem && b.hasParticleSystem && !particleSystemEq(a.particleSystem, b.particleSystem)) {
            out.push_back({"粒子发射器", nm, "发射参数 / 曲线 / 颜色或模块已修改"});
        }
        if (a.hasParticleRenderer && b.hasParticleRenderer && !particleRendererEq(a.particleRenderer, b.particleRenderer)) {
            out.push_back({"粒子渲染器", nm, "渲染模式 / 排序 / 缩放已修改"});
        }
        if (a.hasLineRenderer && b.hasLineRenderer &&
            (a.lineRenderer.enabled != b.lineRenderer.enabled || !approxEq(a.lineRenderer.widthMultiplier, b.lineRenderer.widthMultiplier))) {
            out.push_back({"线渲染器 Line", nm, "宽度或开关状态已修改"});
        }
        if (a.hasVfxTrailRenderer && b.hasVfxTrailRenderer &&
            (a.vfxTrailRenderer.enabled != b.vfxTrailRenderer.enabled ||
             !approxEq(a.vfxTrailRenderer.timeLength, b.vfxTrailRenderer.timeLength) ||
             !approxEq(a.vfxTrailRenderer.widthScale, b.vfxTrailRenderer.widthScale))) {
            out.push_back({"刀光拖尾 Trail", nm, "拖尾时长或宽度倍率已修改"});
        }
    }
    for (std::size_t i = baseline.nodes.size(); i < current.nodes.size(); ++i) {
        const auto& b = current.nodes[i];
        if (!b.deletedInEdit) {
            out.push_back({"新增发射器", b.name, "由模板 " + b.templateNodeIdentity + " 复制新增"});
        }
    }

    const std::size_t mCount = std::min({baseline.materials.size(), current.materials.size(), pkgContext.materials.size()});
    for (std::size_t i = 0; i < mCount; ++i) {
        const auto& a = baseline.materials[i];
        const auto& b = current.materials[i];
        const std::string& nm = pkgContext.materials[i].name;
        if (a.liveKeywords != b.liveKeywords) {
            out.push_back({"Material", nm, "Shader keywords modified"});
        }
        for (const auto& [k, bv] : b.floatProps) {
            auto ait = a.floatProps.find(k);
            if (ait == a.floatProps.end() || !approxEq(ait->second, bv)) {
                out.push_back({"Material", nm, k + " float modified"});
            }
        }
        for (const auto& [k, bv] : b.colorProps) {
            auto ait = a.colorProps.find(k);
            if (ait == a.colorProps.end() || !vec4Eq(ait->second, bv)) {
                out.push_back({"Material", nm, k + " color modified"});
            }
        }
    }

    if (!effectSettingEq(baseline.effectSetting, current.effectSetting)) {
        out.push_back({"EffectSetting", "Root MonoBehaviour", "Logic/BBox/Cull parameters modified"});
    }
    if (!effectAnimationEq(baseline.effectAnimation, current.effectAnimation)) {
        out.push_back({"EffectAnimation", "Root MonoBehaviour", "Animation trigger flags modified"});
    }
    return out;
}

void EditHistory::reset(const EffectPackage& pkg) {
    entries_.clear();
    entries_.push_back({"Baseline", capture(pkg)});
    cursor_ = 0;
}

bool EditHistory::commitIfChanged(const EffectPackage& pkg, const std::string& label) {
    PackageEditState now = capture(pkg);
    if (entries_.empty()) {
        entries_.push_back({"Baseline", std::move(now)});
        cursor_ = 0;
        return false;
    }
    if (now.equals(entries_[cursor_].state)) {
        return false;
    }
    if (cursor_ + 1 < entries_.size()) {
        entries_.resize(cursor_ + 1);
    }
    if (entries_.size() >= kMaxEntries) {
        entries_.erase(entries_.begin());
        if (cursor_ > 0) --cursor_;
    }
    entries_.push_back({label, std::move(now)});
    cursor_ = entries_.size() - 1;
    return true;
}

bool EditHistory::undo(EffectPackage& pkg, std::string* outLabel) {
    if (!canUndo()) return false;
    if (outLabel) *outLabel = entries_[cursor_].label;
    --cursor_;
    apply(entries_[cursor_].state, pkg);
    return true;
}

bool EditHistory::redo(EffectPackage& pkg, std::string* outLabel) {
    if (!canRedo()) return false;
    ++cursor_;
    if (outLabel) *outLabel = entries_[cursor_].label;
    apply(entries_[cursor_].state, pkg);
    return true;
}

std::string EditHistory::undoLabel() const {
    return canUndo() ? entries_[cursor_].label : std::string();
}

std::string EditHistory::redoLabel() const {
    return canRedo() ? entries_[cursor_ + 1].label : std::string();
}

const PackageEditState* EditHistory::baselineState() const {
    return entries_.empty() ? nullptr : &entries_.front().state;
}

} // namespace ev

#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace ev {

struct CurveKeyframe {
    float time = 0.0f;
    float value = 0.0f;
    float inSlope = 0.0f;
    float outSlope = 0.0f;
};

struct AnimationCurve {
    std::vector<CurveKeyframe> keys;
    int preInfinity = 2;
    int postInfinity = 2;

    [[nodiscard]] float evaluate(float t) const;
};

// Unity MinMaxCurve: 0=Constant, 1=Curve, 2=TwoCurves, 3=TwoConstants
struct MinMaxCurve {
    int minMaxState = 0;
    float scalar = 1.0f;
    float minScalar = 1.0f;
    AnimationCurve maxCurve;
    AnimationCurve minCurve;

    [[nodiscard]] float evaluate(float normalizedTime, float random01 = 0.5f) const;
};

struct GradientColorKey {
    float time = 0.0f; // normalized [0..1]
    glm::vec3 color{1.0f};
};

struct GradientAlphaKey {
    float time = 0.0f; // normalized [0..1]
    float alpha = 1.0f;
};

struct Gradient {
    int mode = 0; // 0=Blend, 1=Fixed
    std::vector<GradientColorKey> colorKeys;
    std::vector<GradientAlphaKey> alphaKeys;

    [[nodiscard]] glm::vec4 evaluate(float t) const;
};

// Unity MinMaxGradient: 0=Color, 1=Gradient, 2=TwoColors, 3=TwoGradients, 4=RandomColor
struct MinMaxGradient {
    int minMaxState = 0;
    glm::vec4 minColor{1.0f};
    glm::vec4 maxColor{1.0f};
    Gradient minGradient;
    Gradient maxGradient;

    [[nodiscard]] glm::vec4 evaluate(float normalizedTime, float random01 = 0.5f) const;
};

struct ParticleBurst {
    float time = 0.0f;
    MinMaxCurve count;
    int cycleCount = 1;
    float repeatInterval = 0.01f;
    float probability = 1.0f;
};

struct ParticleShapeModule {
    bool enabled = false;
    int type = 4; // 0=Sphere, 2=Hemisphere, 4=Cone, 5=Box, 6=Mesh, 10=Circle, 12=Edge
    float angleDeg = 25.0f;
    float radius = 1.0f;
    float radiusThickness = 1.0f;
    float arcDeg = 360.0f;
    float length = 5.0f;
    glm::vec3 position{0.0f};
    glm::vec3 rotationDeg{0.0f};
    glm::vec3 scale{1.0f};
    std::string meshIdentity;
    float randomDirectionAmount = 0.0f;
    float sphericalDirectionAmount = 0.0f;
    float randomPositionAmount = 0.0f;
    bool alignToDirection = false;
};

struct ParticleSizeOverLifetimeModule {
    bool enabled = false;
    bool separateAxes = false;
    MinMaxCurve x;
    MinMaxCurve y;
    MinMaxCurve z;
};

struct ParticleRotationOverLifetimeModule {
    bool enabled = false;
    bool separateAxes = false;
    MinMaxCurve x;
    MinMaxCurve y;
    MinMaxCurve z;
};

struct ParticleVelocityModule {
    bool enabled = false;
    MinMaxCurve x;
    MinMaxCurve y;
    MinMaxCurve z;
    bool inWorldSpace = false;
};

struct ParticleClampVelocityModule {
    bool enabled = false;
    MinMaxCurve magnitude;
    float dampen = 0.0f;
    bool separateAxes = false;
};

struct ParticleNoiseModule {
    bool enabled = false;
    MinMaxCurve strength;
    float frequency = 0.5f;
    MinMaxCurve scrollSpeed;
    bool damping = true;
};

struct ParticleUVModule {
    bool enabled = false;
    int mode = 0; // 0=Grid, 1=Sprites
    int timeMode = 0; // 0=Lifetime, 1=Speed, 2=FPS
    float fps = 30.0f;
    int tilesX = 1;
    int tilesY = 1;
    int rowMode = 0; // 0=Custom, 1=Random
    int rowIndex = 0;
    float cycles = 1.0f;
    MinMaxCurve frameOverTime;
    MinMaxCurve startFrame;
    float flipU = 0.0f;
    float flipV = 0.0f;
};

struct ParticleCustomDataModule {
    bool enabled = false;
    int mode0 = 0; // 0=Disabled, 1=Vector, 2=Color
    int vectorComponentCount0 = 4;
    std::array<MinMaxCurve, 4> vector0{};
    MinMaxGradient color0;

    int mode1 = 0;
    int vectorComponentCount1 = 4;
    std::array<MinMaxCurve, 4> vector1{};
    MinMaxGradient color1;
};

struct ParticleInheritVelocityModule {
    bool enabled = false;
    int mode = 0; // 0=Initial, 1=Current
    MinMaxCurve curve;
};

struct ParticleSizeBySpeedModule {
    bool enabled = false;
    bool separateAxes = false;
    MinMaxCurve x;
    MinMaxCurve y;
    MinMaxCurve z;
    glm::vec2 range{0.0f, 1.0f};
};

struct ParticleRotationBySpeedModule {
    bool enabled = false;
    bool separateAxes = false;
    MinMaxCurve x;
    MinMaxCurve y;
    MinMaxCurve z;
    glm::vec2 range{0.0f, 1.0f};
};

struct ParticleColorBySpeedModule {
    bool enabled = false;
    MinMaxGradient gradient;
    glm::vec2 range{0.0f, 1.0f};
};

struct ParticleSubEmitterEntry {
    std::string emitterIdentity; // ParticleSystem identity (ClassID 198)
    std::int32_t targetNodeIndex = -1;
    int type = 0;       // 0=Birth, 1=Collision, 2=Death
    int properties = 0; // Bitmask: 1=Color, 2=Size, 4=Rotation, 8=Lifetime, 16=Duration
    float emitProbability = 1.0f;
};

struct ParticleSubModule {
    bool enabled = false;
    std::vector<ParticleSubEmitterEntry> subEmitters;
};

struct ParticleTrailModule {
    bool enabled = false;
    int mode = 0; // 0=PerParticle, 1=Ribbon
    float ratio = 1.0f;
    MinMaxCurve lifetime;
    float minVertexDistance = 0.2f;
    int textureMode = 0; // 0=Stretch, 1=Tile, 2=DistributePerSegment, 3=RepeatPerSegment
    int ribbonCount = 1;
    bool worldSpace = false;
    bool dieWithParticles = true;
    bool sizeAffectsWidth = true;
    bool sizeAffectsLifetime = false;
    bool inheritParticleColor = true;
    bool splitSubEmitterRibbons = false;
    bool attachRibbonsToTransform = false;
    MinMaxGradient colorOverLifetime;
    MinMaxCurve widthOverTrail;
    MinMaxGradient colorOverTrail;
};

struct SimulatedParticle {
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    glm::vec3 size3{1.0f};
    glm::vec3 rotationRad{0.0f};
    glm::quat emitterWorldRot{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec4 color{1.0f};
    glm::vec4 uvRect{0.0f, 0.0f, 1.0f, 1.0f}; // uOffset, vOffset, uScale, vScale
    glm::vec4 custom1{0.0f};
    glm::vec4 custom2{0.0f};
    std::uint32_t particleSeed = 0u;
    float age = 0.0f;
    float lifetime = 1.0f;
    float normalizedAge = 0.0f;
};

struct SimulatedTrailPoint {
    glm::vec3 position{0.0f};
    float width = 0.2f;
    glm::vec4 color{1.0f};
    float age = 0.0f;
    float lifetime = 1.0f;
    glm::vec3 bladeHilt{0.0f};
    glm::vec3 bladeTip{0.0f};
    bool hasBladeEdges = false;
};

struct SimulatedTrailRibbon {
    std::vector<SimulatedTrailPoint> points;
    int textureMode = 0; // 0=Stretch, 1=Tile, 2=DistributePerSegment, 3=RepeatPerSegment
    bool worldSpace = false;
    float totalLength = 0.0f;
    glm::vec4 custom1{0.0f};
    glm::vec4 custom2{0.0f};
};

} // namespace ev

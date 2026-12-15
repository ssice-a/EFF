#version 450
#include "character_ubo.glsl"

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUv;
layout(location = 3) in uvec4 inBoneIndices;
layout(location = 4) in vec4 inBoneWeights;
layout(location = 5) in vec4 inTangent;
layout(location = 6) in vec4 inOutlineAttr;

layout(location = 0) out vec2 outUv;

void main() {
    uint maxB = max(1u, uint(ubo.params.w));
    uvec4 bi = min(inBoneIndices, uvec4(maxB - 1u));
    float wSum = dot(inBoneWeights, vec4(1.0));
    vec4 w = (wSum > 1e-4) ? (inBoneWeights / wSum) : vec4(1.0, 0.0, 0.0, 0.0);

    mat4 skinMat =
        ssbo.bones[bi.x] * w.x +
        ssbo.bones[bi.y] * w.y +
        ssbo.bones[bi.z] * w.z +
        ssbo.bones[bi.w] * w.w;

    vec4 worldPos = skinMat * vec4(inPos, 1.0);
    outUv = inUv;
    vec4 clip = ubo.shadowViewProj * worldPos;
    clip.y = -clip.y;
    gl_Position = clip;
}

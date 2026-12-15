#version 450
#include "character_ubo.glsl"

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUv;
layout(location = 3) in uvec4 inBoneIndices;
layout(location = 4) in vec4 inBoneWeights;
layout(location = 5) in vec4 inTangent;
layout(location = 6) in vec4 inOutlineAttr;

layout(location = 0) out vec3 outWorldNormal;
layout(location = 1) out vec2 outUv;
layout(location = 2) out vec3 outViewDir;
layout(location = 3) out vec4 outWorldTangent;
layout(location = 4) out vec3 outWorldPos;
layout(location = 5) out vec3 outCurrClip;
layout(location = 6) out vec3 outPrevClip;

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

    mat4 prevSkinMat =
        ssbo.prevBones[bi.x] * w.x +
        ssbo.prevBones[bi.y] * w.y +
        ssbo.prevBones[bi.z] * w.z +
        ssbo.prevBones[bi.w] * w.w;

    vec4 worldPos = skinMat * vec4(inPos, 1.0);
    vec4 prevWorldPos = prevSkinMat * vec4(inPos, 1.0);

    mat3 normMat = mat3(skinMat);
    vec3 wn = normMat * inNormal;
    float nLen = length(wn);
    outWorldNormal = (nLen > 1e-5) ? (wn / nLen) : vec3(0.0, 1.0, 0.0);
    vec3 wt = normMat * inTangent.xyz;
    float tLen = length(wt);
    outWorldTangent = vec4((tLen > 1e-5) ? (wt / tLen) : vec3(0.0), inTangent.w);
    outWorldPos = worldPos.xyz;
    outUv = inUv;
    outViewDir = normalize(ubo.camPos.xyz - worldPos.xyz);

    vec4 currClipUnj = ubo.unjitteredViewProj * vec4(worldPos.xyz - ubo.camPos.xyz, 1.0);
    vec4 prevClipUnj = ubo.prevUnjitteredViewProj * vec4(prevWorldPos.xyz - ubo.prevCamPos.xyz, 1.0);
    outCurrClip = vec3(currClipUnj.xy, currClipUnj.w);
    outPrevClip = vec3(prevClipUnj.xy, prevClipUnj.w);

    vec4 clip = ubo.viewProj * vec4(worldPos.xyz - ubo.camPos.xyz, 1.0);
    clip.y = -clip.y;
    gl_Position = clip;
}

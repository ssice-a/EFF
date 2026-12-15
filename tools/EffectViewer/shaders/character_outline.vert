#version 450
#include "character_ubo.glsl"

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUv;
layout(location = 3) in uvec4 inBoneIndices;
layout(location = 4) in vec4 inBoneWeights;
layout(location = 5) in vec4 inTangent;
layout(location = 6) in vec4 inOutlineAttr; // xy=EFFMESH uv2 smooth tangent-space normal, z=valid

layout(set = 0, binding = 9) uniform sampler2D uOutlineMask;

layout(location = 0) out vec3 outWorldNormal;
layout(location = 1) out vec2 outUv;
layout(location = 2) out vec3 outWorldPos;
layout(location = 3) out vec3 outCurrClip;
layout(location = 4) out vec3 outPrevClip;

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

    vec3 worldPos = (skinMat * vec4(inPos, 1.0)).xyz;
    vec3 prevWorldPos = (prevSkinMat * vec4(inPos, 1.0)).xyz;

    mat3 normMat = mat3(skinMat);
    vec3 wn = normMat * inNormal;
    float nLen = length(wn);
    vec3 N = (nLen > 1e-5) ? (wn / nLen) : vec3(0.0, 1.0, 0.0);

    vec3 wt = normMat * inTangent.xyz;
    float tLen = length(wt);
    vec3 T = (tLen > 1e-5) ? (wt / tLen) : vec3(1.0, 0.0, 0.0);
    T = normalize(T - N * dot(N, T));
    vec3 B = cross(N, T) * ((inTangent.w < 0.0) ? -1.0 : 1.0);

    // Reconstruct smooth outline normal from EFFMESH uv2 when _OutlineAverageNormal > 0.5 (VS_719 L436-443)
    vec3 smoothN = N;
    if (ubo.auxFlags2.w > 0.5 && inOutlineAttr.z > 0.5) {
        vec2 oXY = inOutlineAttr.xy;
        float oZ = sqrt(max(0.0, 1.0 - clamp(dot(oXY, oXY), 0.0, 1.0)));
        smoothN = normalize(T * oXY.x + B * oXY.y + N * oZ);
    }

    vec4 clipJit = ubo.viewProj * vec4(worldPos - ubo.camPos.xyz, 1.0);
    vec4 currClipUnj = ubo.unjitteredViewProj * vec4(worldPos - ubo.camPos.xyz, 1.0);
    vec4 prevClipUnj = ubo.prevUnjitteredViewProj * vec4(prevWorldPos - ubo.prevCamPos.xyz, 1.0);
    float clipW = max(abs(clipJit.w), 1e-5);

    vec4 maskTex = (ubo.auxFlags2.y > 0.5) ? textureLod(uOutlineMask, inUv, 0.0) : vec4(1.0);
    float widthMask = (ubo.auxFlags2.y > 0.5) ? maskTex.r : 1.0;
    float offsetZMask = (ubo.auxFlags2.y > 0.5) ? maskTex.g : 1.0;

    float halfFov = max(ubo.viewportParams.w, 0.05);
    float aspect = max(ubo.viewportParams.z, 0.1);
    float invW = ubo.viewportParams.x;
    float invH = ubo.viewportParams.y;

    // Extract isotropic view-space XY direction before aspect projection, normalize, then scale to NDC
    vec3 clipAxisN = mat3(ubo.unjitteredViewProj) * smoothN;
    vec2 viewNxy = vec2(clipAxisN.x * aspect, clipAxisN.y);
    float dirLen = length(viewNxy);
    vec2 dirXY = (dirLen > 1e-6) ? (viewNxy / dirLen) : vec2(0.0);

    // Exact Endfield outline extrusion formula (VS_719 L456-458, VS_739 L460-462)
    float distAtten = clamp(clipW * (halfFov * 114.591568) * 0.04, 0.0, 1.0);
    vec2 extNdc = dirXY * vec2(1.0 / aspect, 1.0) * (ubo.outlineParams.x * (0.39269903 / halfFov)) * distAtten * 0.005;
    vec2 minPxNdc = vec2(invW, invH) * clamp(clipW, 0.0, 1.5707961 / halfFov);
    vec2 finalOffset = mix(extNdc, minPxNdc * sign(extNdc), lessThan(abs(extNdc), minPxNdc)) * widthMask;

    clipJit.xy += finalOffset;
    currClipUnj.xy += finalOffset;
    prevClipUnj.xy += finalOffset;

    // Exact rotation-invariant Reverse-Z view-space Z bias: P[3][2] = viewProj[3][2]
    float zBias = max(ubo.outlineParams.y * offsetZMask * 0.1, 0.0005);
    float shiftedW = max(clipW + zBias, 1e-4);
    clipJit.z -= ubo.viewProj[3][2] * (zBias / shiftedW);

    outWorldNormal = smoothN;
    outUv = inUv;
    outWorldPos = worldPos;
    outCurrClip = vec3(currClipUnj.xy, currClipUnj.w);
    outPrevClip = vec3(prevClipUnj.xy, prevClipUnj.w);

    clipJit.y = -clipJit.y;
    gl_Position = clipJit;
}

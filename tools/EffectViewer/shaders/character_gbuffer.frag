#version 450
#include "character_ubo.glsl"
#include "character_frag_helpers.glsl"

layout(set = 0, binding = 1) uniform sampler2D uBaseMap;
layout(set = 0, binding = 2) uniform sampler2D uBumpMap;
layout(set = 0, binding = 3) uniform sampler2D uMetallicMap;
layout(set = 0, binding = 4) uniform sampler2D uEmissionMap;
layout(set = 0, binding = 5) uniform sampler2D uRampMap;

layout(location = 0) in vec3 inWorldNormal;
layout(location = 1) in vec2 inUv;
layout(location = 2) in vec3 inViewDir;
layout(location = 3) in vec4 inWorldTangent;
layout(location = 4) in vec3 inWorldPos;
layout(location = 5) in vec3 inCurrClip;
layout(location = 6) in vec3 inPrevClip;

layout(location = 0) out vec4 outSlot0;
layout(location = 1) out vec4 outSlot1;
layout(location = 2) out vec4 outSlot2;
layout(location = 3) out vec4 outSlot3;
layout(location = 4) out vec4 outSlot4;

void main() {
    vec4 tex = (ubo.params.y > 0.5) ? texture(uBaseMap, inUv) : vec4(1.0);
    if (ubo.params.y > 1.5 && tex.a < max(0.02, ubo.matParams.w)) {
        discard;
    }

    vec3 N = normalize(inWorldNormal);
    if (!gl_FrontFacing) N = -N;
    if (ubo.matFlags.x > 0.5 && ubo.params.x < 1.5) {
        N = evComputePerturbedNormal(uBumpMap, N, inWorldTangent, inUv, inWorldPos, ubo.matParams.z);
    }

    int sMode = int(ubo.params.x + 0.5);
    vec4 pSample = (ubo.matFlags.y > 0.5) ? texture(uMetallicMap, inUv) : vec4(ubo.matParams.x, 1.0, 1.0, ubo.matParams.y);
    float metallic = clamp(max(ubo.matParams.x, pSample.r), 0.0, 1.0);
    // Endfield _P channel assignment (PS_693 L410-413): r=metallic, z=AO, a=smoothness
    float ao = clamp(pSample.z, 0.2, 1.0);
    float smoothness = clamp((ubo.matFlags.y > 0.5) ? pSample.a : ubo.matParams.y, 0.05, 0.98);

    vec3 albedo = (sMode == 1)
        ? vec3(0.42, 0.44, 0.47)
        : (tex.rgb * ubo.tintColor.rgb);

    vec3 emissive = vec3(0.0);
    if (sMode == 0 && ubo.matFlags.w > 2.5) {
        vec3 emTex = texture(uEmissionMap, inUv).rgb;
        emissive = min(emTex * ubo.emissiveColor.rgb, vec3(8.0));
    }

    float isVisibleChar = (sMode == 2) ? 0.0 : 1.0;
    float shadingTag = clamp(float(sMode) * 0.25, 0.0, 1.0);

    outSlot0 = vec4(emissive, 0.0);
    outSlot1 = evEncodeEndfieldMotion(inCurrClip, inPrevClip, 0.4);
    outSlot2 = vec4(shadingTag, isVisibleChar, (sMode == 1) ? 0.0 : metallic, (sMode == 1) ? 1.0 : ao);
    outSlot3 = vec4(evEncodeOctahedralNormal(N), (sMode == 1) ? 0.25 : smoothness, isVisibleChar);
    outSlot4 = vec4(albedo, isVisibleChar);
}

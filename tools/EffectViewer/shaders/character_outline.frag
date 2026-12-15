#version 450
#include "character_ubo.glsl"
#include "character_frag_helpers.glsl"

layout(set = 0, binding = 1) uniform sampler2D uBaseMap;
layout(set = 0, binding = 5) uniform sampler2D uRampMap;
layout(set = 0, binding = 6) uniform sampler2D uShadowMap;
layout(set = 0, binding = 7) uniform sampler2D uShadowLutTex;
layout(set = 0, binding = 9) uniform sampler2D uOutlineMask;

layout(location = 0) in vec3 inWorldNormal;
layout(location = 1) in vec2 inUv;
layout(location = 2) in vec3 inWorldPos;
layout(location = 3) in vec3 inCurrClip;
layout(location = 4) in vec3 inPrevClip;

layout(location = 0) out vec4 outHdrColor;
layout(location = 1) out vec4 outMotion;

float sampleShadowPcf5(vec3 worldPos, float bias) {
    vec4 shClip = ubo.shadowViewProj * vec4(worldPos, 1.0);
    vec2 shUv = shClip.xy * 0.5 + 0.5;
    shUv.y = 1.0 - (shClip.y * 0.5 + 0.5);
    float curZ = shClip.z / max(shClip.w, 1e-6);
    if (shUv.x <= 0.002 || shUv.x >= 0.998 || shUv.y <= 0.002 || shUv.y >= 0.998 || curZ <= 0.0 || curZ >= 1.0) {
        return 1.0;
    }
    float texel = max(ubo.lightDir.w, 1.0 / 1024.0);
    float sum = 0.0;
    sum += ((curZ + bias) >= textureLod(uShadowMap, shUv, 0.0).r) ? 1.0 : 0.0;
    sum += ((curZ + bias) >= textureLod(uShadowMap, shUv + vec2( texel, 0.0), 0.0).r) ? 1.0 : 0.0;
    sum += ((curZ + bias) >= textureLod(uShadowMap, shUv + vec2(-texel, 0.0), 0.0).r) ? 1.0 : 0.0;
    sum += ((curZ + bias) >= textureLod(uShadowMap, shUv + vec2(0.0,  texel), 0.0).r) ? 1.0 : 0.0;
    sum += ((curZ + bias) >= textureLod(uShadowMap, shUv + vec2(0.0, -texel), 0.0).r) ? 1.0 : 0.0;
    return sum * 0.2;
}

void main() {
    outMotion = evEncodeEndfieldMotion(inCurrClip, inPrevClip, 0.4);

    int sMode = int(ubo.params.x + 0.5);
    if (sMode >= 2) discard;

    vec4 tex = (ubo.params.y > 0.5) ? texture(uBaseMap, inUv) : vec4(1.0);
    if (ubo.params.y > 1.5 && tex.a < max(0.02, ubo.matParams.w)) {
        discard;
    }

    if (ubo.auxFlags2.y > 0.5) {
        float wMask = textureLod(uOutlineMask, inUv, 0.0).r;
        if (wMask < 0.02) discard;
    }

    if (sMode == 1) {
        // Clay Studio outline: clean neutral graphite ink
        outHdrColor = vec4(0.11, 0.12, 0.14, 1.0);
        return;
    }

    // Endfield Outline Albedo formula (PS_719_41048.glsl L397-405)
    vec3 baseOut = tex.rgb * ubo.tintColor.rgb * max(ubo.outlineParams.z, 0.05);
    vec3 satOut = mix(vec3(dot(baseOut, kEndfieldLuma)), baseOut, vec3(ubo.outlineParams.w));
    vec3 outAlbedo = (ubo.outlineTint.w > 0.5) ? ubo.outlineTint.rgb : max(satOut, vec3(0.0));
    outAlbedo *= 0.96;

    vec3 outShadowAlbedo = (ubo.auxFlags.w > 0.5)
        ? evSampleShadowLutStrip(uShadowLutTex, outAlbedo) * 0.96
        : mix(vec3(dot(outAlbedo, kEndfieldLuma)), outAlbedo * 0.65, 1.15);

    vec3 N = normalize(inWorldNormal);
    vec3 L = normalize(ubo.lightDir.xyz);
    vec3 L2 = normalize(vec3(-0.55, 0.25, -0.45));
    float ndl = dot(N, L);
    float halfLambert = ndl * 0.5 + 0.5;
    float shadow = sampleShadowPcf5(inWorldPos, 0.003);

    vec4 ramp = (ubo.auxFlags.x > 0.5)
        ? textureLod(uRampMap, vec2(clamp(halfLambert, 0.01, 0.99), 0.5), 0.0)
        : vec4(vec3(1.0), smoothstep(0.32, 0.55, halfLambert));
    float litWeight = clamp(ramp.a * shadow, 0.0, 1.0);

    vec3 sunCol = ubo.sunColorIntensity.rgb * ubo.sunColorIntensity.a;
    vec3 diffColor = mix(outShadowAlbedo, outAlbedo, litWeight) * sunCol;
    float keyIrr = mix(0.74, 0.98, litWeight);
    float fillIrr = max(dot(N, L2), 0.0) * 0.08 + mix(0.06, 0.12, N.y * 0.5 + 0.5);
    vec3 outCol = diffColor * (keyIrr + fillIrr);
    if (ubo.fogColorDensity.a > 1e-5) {
        float viewDist = length(ubo.camPos.xyz - inWorldPos);
        float fogAmount = 1.0 - exp(-max(0.0, viewDist - ubo.fogParams.x) * ubo.fogColorDensity.a);
        outCol = mix(outCol, ubo.fogColorDensity.rgb, clamp(fogAmount, 0.0, 0.95));
    }

    outHdrColor = vec4(outCol, 1.0);
}

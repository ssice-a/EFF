#version 450
#include "character_ubo.glsl"
#include "character_frag_helpers.glsl"

layout(set = 0, binding = 1) uniform sampler2D uBaseMap;
layout(set = 0, binding = 2) uniform sampler2D uBumpMap;
layout(set = 0, binding = 3) uniform sampler2D uMetallicMap;
layout(set = 0, binding = 4) uniform sampler2D uEmissionMap;
layout(set = 0, binding = 5) uniform sampler2D uRampMap;
layout(set = 0, binding = 6) uniform sampler2D uShadowMap;
layout(set = 0, binding = 7) uniform sampler2D uShadowLutTex;
layout(set = 0, binding = 8) uniform sampler2D uSpecRampMap;
layout(set = 0, binding = 12) uniform samplerCube uEnvCube;

layout(location = 0) in vec3 inWorldNormal;
layout(location = 1) in vec2 inUv;
layout(location = 2) in vec3 inViewDir;
layout(location = 3) in vec4 inWorldTangent;
layout(location = 4) in vec3 inWorldPos;
layout(location = 5) in vec3 inCurrClip;
layout(location = 6) in vec3 inPrevClip;

layout(location = 0) out vec4 outHdrColor;
layout(location = 1) out vec4 outMotion;

void main() {
    outMotion = vec4(0.5, 0.5, 0.0, 0.0);
    int sMode = int(ubo.params.x + 0.5);
    if (sMode == 2) discard;

    vec4 tex = (ubo.params.y > 0.5) ? texture(uBaseMap, inUv) : vec4(1.0);
    int specialMode = int(ubo.matFlags.w + 0.5);

    // Special Mode 2: Additive VFX Armor/Potential Shell
    if (specialMode == 2) {
        if (sMode == 1) discard;
        float mask = clamp(tex.r, 0.0, 1.0);
        if (mask < 0.02) discard;
        vec3 glow = ubo.tintColor.rgb * mask * 2.2;
        outHdrColor = vec4(glow, mask * clamp(ubo.emissiveColor.a, 0.0, 1.0));
        return;
    }

    // Special Mode 1: Under-hair forehead shadow
    if (specialMode == 1) {
        if (sMode == 1 || sMode == 3) discard;
        float sh = clamp(1.0 - tex.r, 0.0, 1.0);
        float a = sh * clamp(ubo.tintColor.a, 0.0, 1.0) * 0.45;
        if (a < 0.01) discard;
        outHdrColor = vec4(ubo.tintColor.rgb * 0.60, a);
        return;
    }

    // Grayscale alpha mask (eyeshadow / eyewhiteshadow)
    if (ubo.matFlags.z > 0.5) {
        if (sMode == 1 || sMode == 3) discard;
        float a = clamp(tex.r * ubo.tintColor.a, 0.0, 1.0) * 0.80;
        if (a < 0.01) discard;
        outHdrColor = vec4(ubo.tintColor.rgb * 0.72, a);
        return;
    }

    // Standard semi-transparent character materials (cloth_03, hairt_01)
    float alpha = clamp(tex.a * ubo.tintColor.a, 0.0, 1.0);
    if (alpha < 0.01) discard;
    outMotion = evEncodeEndfieldMotion(inCurrClip, inPrevClip, 0.4);

    vec3 albedo = (sMode == 1) ? vec3(0.42, 0.44, 0.47) : (tex.rgb * ubo.tintColor.rgb);
    if (sMode == 3) {
        outHdrColor = vec4(albedo, alpha);
        return;
    }

    vec3 N = normalize(inWorldNormal);
    if (!gl_FrontFacing) N = -N;
    if (ubo.matFlags.x > 0.5 && sMode == 0) {
        N = evComputePerturbedNormal(uBumpMap, N, inWorldTangent, inUv, inWorldPos, ubo.matParams.z);
    }

    vec3 V = normalize(inViewDir);
    vec3 L = normalize(ubo.lightDir.xyz);
    vec3 L2 = normalize(vec3(-0.55, 0.25, -0.45));
    vec3 H = normalize(L + V);

    vec4 pSample = (ubo.matFlags.y > 0.5) ? texture(uMetallicMap, inUv) : vec4(ubo.matParams.x, 1.0, 1.0, ubo.matParams.y);
    float metallic = (sMode == 1) ? 0.0 : clamp(max(ubo.matParams.x, pSample.r), 0.0, 1.0);
    float ao = (sMode == 1) ? 1.0 : clamp(pSample.z, 0.25, 1.0);
    float smoothness = (sMode == 1) ? 0.25 : clamp((ubo.matFlags.y > 0.5) ? pSample.a : ubo.matParams.y, 0.05, 0.98);
    float roughness = clamp(1.0 - smoothness, 0.08, 0.96);

    float ndl = dot(N, L);
    float halfLambert = ndl * 0.5 + 0.5;
    vec4 rampSample = (ubo.auxFlags.x > 0.5)
        ? textureLod(uRampMap, vec2(clamp(halfLambert, 0.01, 0.99), 0.5), 0.0)
        : vec4(vec3(1.0), smoothstep(0.32, 0.56, halfLambert));
    float litWeight = clamp(ao * rampSample.a, 0.0, 1.0);

    vec3 shadowDiff = (ubo.auxFlags.w > 0.5)
        ? evSampleShadowLutStrip(uShadowLutTex, albedo)
        : mix(vec3(dot(albedo * 0.5, kEndfieldLuma)), albedo * 0.5, vec3(1.2));
    vec3 effAlbedo = mix(shadowDiff, albedo, litWeight) * (1.0 - metallic * 0.85);
    vec3 sunCol = ubo.sunColorIntensity.rgb * ubo.sunColorIntensity.a;
    vec3 envIrr = textureLod(uEnvCube, N, 4.0).rgb;
    vec3 envSpec = textureLod(uEnvCube, reflect(-V, N), roughness * 4.0).rgb;
    vec3 keyIrradiance = mix(vec3(0.42, 0.41, 0.46), vec3(0.96, 0.93, 0.90), litWeight) * sunCol;
    float bounce = max(dot(N, L2), 0.0) * 0.14;
    vec3 hemiAmb = mix(ubo.ambientColorIbl.rgb * 0.65, ubo.ambientColorIbl.rgb * 1.25, N.y * 0.5 + 0.5);
    vec3 fillLight = vec3(bounce * 0.72, bounce * 0.78, bounce * 0.96) + mix(hemiAmb, envIrr * 0.35, clamp(ubo.ambientColorIbl.a * 0.35, 0.0, 1.0));

    float specExp = mix(10.0, 140.0, smoothness * smoothness);
    vec3 F0 = mix(vec3(0.04), albedo, metallic);
    float fres = pow(1.0 - max(dot(H, V), 0.0), 5.0);
    vec3 F = F0 + (vec3(1.0) - F0) * fres;
    vec3 spec = F * sunCol * pow(max(dot(N, H), 0.0), specExp) * (0.16 + 0.72 * (1.0 - roughness)) * smoothstep(-0.05, 0.18, ndl);
    float fresnelRim = pow(clamp(1.0 - max(dot(N, V), 0.0), 0.0, 1.0), 4.0);
    float rim = fresnelRim * 0.14 * smoothstep(-0.2, 0.4, ndl);

    vec3 lit = effAlbedo * (keyIrradiance + fillLight) + spec + F * envSpec * ubo.fogParams.y * 0.25 +
               mix(vec3(0.55, 0.65, 0.85), albedo, 0.50) * sunCol * rim;
    if (sMode == 0 && specialMode >= 3) {
        lit += min(texture(uEmissionMap, inUv).rgb * ubo.emissiveColor.rgb * 0.72, vec3(6.5));
    }
    if (ubo.fogColorDensity.a > 1e-5) {
        float viewDist = length(ubo.camPos.xyz - inWorldPos);
        float fogAmount = 1.0 - exp(-max(0.0, viewDist - ubo.fogParams.x) * ubo.fogColorDensity.a);
        lit = mix(lit, ubo.fogColorDensity.rgb, clamp(fogAmount, 0.0, 0.95));
    }

    outHdrColor = vec4(lit, alpha);
}

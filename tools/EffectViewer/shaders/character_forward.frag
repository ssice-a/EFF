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
layout(set = 0, binding = 10) uniform sampler2D uSdfLightmap;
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

float sampleShadowPcf9(vec3 worldPos, float bias) {
    vec4 shClip = ubo.shadowViewProj * vec4(worldPos, 1.0);
    vec2 shUv = shClip.xy * 0.5 + 0.5;
    shUv.y = 1.0 - (shClip.y * 0.5 + 0.5);
    float curZ = shClip.z / max(shClip.w, 1e-6);
    if (shUv.x <= 0.002 || shUv.x >= 0.998 || shUv.y <= 0.002 || shUv.y >= 0.998 || curZ <= 0.0 || curZ >= 1.0) {
        return 1.0;
    }
    float texel = max(ubo.lightDir.w, 1.0 / 1024.0);
    float sum = 0.0;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            float d = textureLod(uShadowMap, shUv + vec2(dx, dy) * texel, 0.0).r;
            sum += ((curZ + bias) >= d) ? 1.0 : 0.0;
        }
    }
    float edgeDist = min(min(shUv.x, 1.0 - shUv.x), min(shUv.y, 1.0 - shUv.y));
    float edgeFade = smoothstep(0.0, 0.04, edgeDist);
    return mix(1.0, sum / 9.0, edgeFade);
}

void main() {
    outMotion = evEncodeEndfieldMotion(inCurrClip, inPrevClip, 0.4);
    int sMode = int(ubo.params.x + 0.5);
    if (sMode != 0) discard;

    vec4 tex = (ubo.params.y > 0.5) ? texture(uBaseMap, inUv) : vec4(1.0);
    if (ubo.params.y > 1.5 && tex.a < max(0.02, ubo.matParams.w)) {
        discard;
    }
    vec3 litBase = tex.rgb * ubo.tintColor.rgb;

    vec3 N = normalize(inWorldNormal);
    if (!gl_FrontFacing) N = -N;
    if (ubo.matFlags.x > 0.5) {
        N = evComputePerturbedNormal(uBumpMap, N, inWorldTangent, inUv, inWorldPos, ubo.matParams.z);
    }

    vec3 V = normalize(inViewDir);
    vec3 L = normalize(ubo.lightDir.xyz);
    vec3 L2 = normalize(vec3(-L.x, 0.25, -L.z));
    vec3 H = normalize(L + V);

    // Endfield _P map layout (PS_693 L410-413): r=metallic, z=AO, a=smoothness
    vec4 pSample = (ubo.matFlags.y > 0.5) ? texture(uMetallicMap, inUv) : vec4(ubo.matParams.x, 1.0, 1.0, ubo.matParams.y);
    float metallic = clamp(max(ubo.matParams.x, pSample.r), 0.0, 1.0);
    float ao = clamp(pSample.z, 0.25, 1.0);
    float smoothness = clamp((ubo.matFlags.y > 0.5) ? pSample.a : ubo.matParams.y, 0.05, 0.98);
    vec3 dNdx = dFdx(N);
    vec3 dNdy = dFdy(N);
    float geomVar = dot(dNdx, dNdx) + dot(dNdy, dNdy);
    float baseRough = clamp(1.0 - smoothness, 0.08, 0.96);
    float roughness = sqrt(clamp(baseRough * baseRough + min(geomVar * 1.5, 0.16), 0.0064, 0.92));

    float specScale = clamp(ubo.shadowColorParams.z, 0.0, 2.0);
    float diffScale = 0.96 - 0.96 * metallic;
    vec3 diffAlbedo = litBase * diffScale;
    vec3 F0 = mix(vec3(0.04) * specScale, litBase, metallic);

    // Endfield Shadow Albedo: _ShadowLutTex 3D LUT strip OR _ShadowColorBrightness/Saturation (PS_673 L429, PS_693 L427)
    vec3 shadowDiff;
    if (ubo.auxFlags.w > 0.5) {
        shadowDiff = evSampleShadowLutStrip(uShadowLutTex, litBase) * diffScale;
    } else {
        vec3 sCol = litBase * max(ubo.shadowColorParams.x, 0.15);
        shadowDiff = mix(vec3(dot(sCol, kEndfieldLuma)), sCol, vec3(ubo.shadowColorParams.y)) * diffScale;
    }

    // Face SDF Lightmap shading (PS_678 L753-778) vs standard N.L ramp
    float ndl = dot(N, L);
    float ndlTerm = clamp(ndl * 0.5 + 0.5, 0.0, 1.0);
    float shadow = sampleShadowPcf9(inWorldPos, 0.0025 + 0.002 * (1.0 - max(ndl, 0.0)));

    float rampLookupU = ndlTerm;
    if (ubo.auxFlags2.z > 0.5) {
        // Horizontal SDF shadow transition around head forward/right frame
        vec2 headFwdXZ = normalize(vec2(ubo.headDirForward.x, ubo.headDirForward.z) + vec2(0.0, 1e-5));
        vec2 headRightXZ = normalize(vec2(ubo.headDirRight.x, ubo.headDirRight.z) + vec2(1e-5, 0.0));
        vec2 lightXZ = normalize(vec2(L.x, L.z) + vec2(1e-5));
        float lightRight = dot(headRightXZ, lightXZ);
        vec2 sdfUv = vec2((lightRight > 0.0) ? (1.0 - inUv.x) : inUv.x, inUv.y);
        float sdfThresh = (textureLod(uSdfLightmap, sdfUv, 0.0).r + textureLod(uSdfLightmap, sdfUv, 0.0).g) * 0.5;
        float lightFront = dot(headFwdXZ, lightXZ) * 0.5 + 0.5;
        float sdfLit = smoothstep(sdfThresh - 0.06, sdfThresh + 0.06, lightFront);
        rampLookupU = clamp(sdfLit * 0.78 + 0.11, 0.01, 0.99);
        // Face self-shadow doesn't receive harsh chin/brow polygon shadow map bias artifacts
        shadow = mix(0.65, 1.0, shadow);
    }

    vec4 rampSample = (ubo.auxFlags.x > 0.5)
        ? textureLod(uRampMap, vec2(clamp(rampLookupU, 0.01, 0.99), 0.5), 0.0)
        : vec4(vec3(1.0), smoothstep(0.32, 0.56, rampLookupU));
    float rampAlpha = rampSample.a;
    float minShadowRamp = min(min(ao, shadow), rampAlpha);

    // Endfield terminator chroma scatter + luma preservation (PS_693 L960-975)
    vec3 shadowDiffDark = mix(vec3(dot(shadowDiff, kEndfieldLuma)), shadowDiff * 0.65, 1.2);
    float terminatorMask = clamp((ao * shadow * rampAlpha) + rampAlpha, 0.0, 1.0);
    vec3 gradedShadow = mix(shadowDiffDark, shadowDiff, terminatorMask);
    vec3 scatterBase = mix(gradedShadow, diffAlbedo, vec3(minShadowRamp));
    float rampChroma = max(rampSample.r, max(rampSample.g, rampSample.b)) - min(rampSample.r, min(rampSample.g, rampSample.b));
    vec3 tintedScatter = scatterBase * mix(vec3(1.0), rampSample.rgb, vec3(rampChroma));
    float lumaBefore = dot(scatterBase, kEndfieldLuma);
    float lumaAfter = max(dot(tintedScatter, kEndfieldLuma), 1e-3);
    vec3 surfaceDiffAlbedo = mix(mix(shadowDiff, diffAlbedo, clamp(ao * rampAlpha, 0.0, 1.0)),
                                 tintedScatter * clamp(lumaBefore / lumaAfter, 0.0, 1.5),
                                 0.85);

    // Endfield shadow LUT / shadowTint already encodes darkened shadow reflectance (~0.55x); do not double-crush irradiance.
    float effShadow = mix(1.0, shadow, clamp(ubo.skyHorizonShadow.a, 0.0, 1.0));
    float effLitMix = min(min(ao, effShadow), rampAlpha);
    vec3 sunCol = ubo.sunColorIntensity.rgb * ubo.sunColorIntensity.a;
    vec3 envIrr = textureLod(uEnvCube, N, 4.0).rgb;
    vec3 envSpec = textureLod(uEnvCube, reflect(-V, N), roughness * 4.0).rgb;
    vec3 keyIrradiance = mix(vec3(0.76, 0.74, 0.78), vec3(0.96, 0.94, 0.92), effLitMix) * sunCol;
    float bounce = max(dot(N, L2), 0.0) * 0.12;
    vec3 hemiAmb = mix(ubo.ambientColorIbl.rgb * 0.55, ubo.ambientColorIbl.rgb * 1.15, N.y * 0.5 + 0.5);
    vec3 fillIrr = vec3(bounce * 0.72, bounce * 0.78, bounce * 0.96) + mix(hemiAmb, envIrr * 0.35, clamp(ubo.ambientColorIbl.a * 0.35, 0.0, 1.0));
    vec3 directDiff = surfaceDiffAlbedo * (keyIrradiance + fillIrr * mix(0.75, 1.0, ao));

    // Specular: GGX + _SpecRampMap + Hair Kajiya-Kay anisotropy (PS_693 L989, PS_702 L1098-1125)
    float ndh = max(dot(N, H), 0.0);
    float ndv = max(dot(N, V), 0.0);
    float alpha2 = roughness * roughness;
    float dDenom = (ndh * alpha2 - ndh) * ndh + 1.0;
    float ggxD = alpha2 / max(dDenom * dDenom, 1e-4);
    float specVis = shadow * smoothstep(-0.08, 0.22, ndl);

    vec3 specContrib = vec3(0.0);
    if (ubo.auxFlags2.x > 0.5 && ubo.auxFlags.y < 0.5) {
        vec3 specRampCol = textureLod(uSpecRampMap, vec2(clamp(ggxD * 0.18, 0.01, 0.99), roughness), 0.0).rgb;
        float fres = pow(1.0 - ndv, 5.0);
        vec3 F = F0 + (vec3(1.0) - F0) * fres;
        specContrib = F * specRampCol * (0.28 + 0.72 * (1.0 - roughness)) * specVis * ao;
    } else {
        float specExp = mix(10.0, 140.0, smoothness * smoothness);
        float fres = pow(1.0 - ndv, 5.0);
        vec3 F = F0 + (vec3(1.0) - F0) * fres;
        specContrib = F * pow(ndh, specExp) * (0.16 + 0.72 * (1.0 - roughness)) * specVis * ao;
    }

    if (ubo.auxFlags.y > 0.5) {
        // Hair Kajiya-Kay double strand highlight along shifted bitangent (PS_702 L1103-1116)
        vec3 T = normalize(inWorldTangent.xyz - N * dot(N, inWorldTangent.xyz));
        vec3 B = normalize(cross(N, T) * ((inWorldTangent.w < 0.0) ? -1.0 : 1.0));
        vec3 Bshift = normalize(B + N * 0.10);
        float bdh = dot(Bshift, H);
        float strandSin = sqrt(max(1e-4, 1.0 - bdh * bdh));
        float hairU = clamp(pow(strandSin, 24.0), 0.0, 1.0);
        vec3 hairRamp = (ubo.auxFlags2.x > 0.5)
            ? textureLod(uSpecRampMap, vec2(clamp(hairU, 0.01, 0.99), clamp(ndh * ndh, 0.01, 0.99)), 0.0).rgb
            : vec3(pow(strandSin, 48.0));
        float anisoW = max(ubo.shadowColorParams.w, 0.6);
        float hairBand = clamp(pow(strandSin, 36.0) * 1.4, 0.0, 1.0);
        specContrib += mix(litBase, vec3(1.0, 0.92, 0.90), 0.45) * max(hairRamp * hairU, vec3(hairBand * 0.35)) * (0.45 * anisoW) * mix(0.35, 1.0, shadow);
    }

    // Stylized Rim Highlight (PS_693 L1021)
    float fresnelRim = pow(clamp(1.0 - ndv, 0.0, 1.0), 4.0);
    float rimLitMask = smoothstep(-0.25, 0.45, ndl) * mix(0.25, 1.0, shadow);
    vec3 rimCol = mix(vec3(0.55, 0.65, 0.85), litBase, 0.50) * (fresnelRim * 0.14 * rimLitMask);

    vec3 lit = directDiff + specContrib * sunCol + F0 * envSpec * ubo.fogParams.y * 0.25 * ao + rimCol * sunCol;
    if (ubo.matFlags.w > 2.5) {
        vec3 emTex = texture(uEmissionMap, inUv).rgb;
        lit += min(emTex * ubo.emissiveColor.rgb * 0.72, vec3(6.5));
    }
    if (ubo.fogColorDensity.a > 1e-5) {
        float viewDist = length(ubo.camPos.xyz - inWorldPos);
        float fogAmount = 1.0 - exp(-max(0.0, viewDist - ubo.fogParams.x) * ubo.fogColorDensity.a);
        lit = mix(lit, ubo.fogColorDensity.rgb, clamp(fogAmount, 0.0, 0.95));
    }

    outHdrColor = vec4(lit, 1.0);
}

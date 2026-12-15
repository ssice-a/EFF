#version 450

layout(set = 0, binding = 0) uniform sampler2D uGbufAlbedo;
layout(set = 0, binding = 1) uniform sampler2D uGbufNormal;
layout(set = 0, binding = 2) uniform sampler2D uGbufTag;
layout(set = 0, binding = 3) uniform sampler2D uGbufEmissive;
layout(set = 0, binding = 4) uniform sampler2D uSceneDepth;
layout(set = 0, binding = 5) uniform sampler2D uShadowMap;
layout(set = 0, binding = 7) uniform samplerCube uEnvCube;

layout(set = 0, binding = 6) uniform DeferredGlobals {
    mat4 viewProj;          // camera-relative ViewProj (LH Reverse-Z before Y-flip)
    mat4 invViewProj;       // camera-relative InvViewProj (from LH clip)
    mat4 shadowViewProj;    // world-space shadow ortho ViewProj
    vec4 camPos;            // xyz = camera world position
    vec4 lightDir;          // xyz = directional light dir (from surface to light), w = shadowBias
    vec4 params;            // x = showGrid, y = skyPreset, z = shadowTexelSize, w = renderSkybox
    vec4 sunColorIntensity; // rgb = sun color, a = sun intensity
    vec4 ambientSkyIbl;     // rgb = ambient * intensity, a = iblIntensity
    vec4 skyHorizonShadow;  // rgb = horizon color, a = shadowStrength
    vec4 fogColorDensity;   // rgb = fog color, a = fogDensity
    vec4 fogParams;         // x = fogStartDist, y = iblReflectionStrength
} pc;

layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outOpaqueHdr;

vec3 decodeOctahedralNormal(vec2 encoded) {
    vec2 folded = encoded * 2.0 - 1.0;
    vec3 normal = vec3(
        folded.x,
        1.0 - abs(folded.x) - abs(folded.y),
        folded.y
    );
    if (normal.y < 0.0) {
        vec2 absZ = abs(normal.zx);
        normal.x = (1.0 - absZ.x) * (normal.x >= 0.0 ? 1.0 : -1.0);
        normal.z = (1.0 - absZ.y) * (normal.z >= 0.0 ? 1.0 : -1.0);
    }
    return normalize(normal);
}

float sampleShadowPcf9(vec3 worldPos, float bias) {
    vec4 shClip = pc.shadowViewProj * vec4(worldPos, 1.0);
    vec2 shUv = shClip.xy * 0.5 + 0.5;
    shUv.y = 1.0 - (shClip.y * 0.5 + 0.5);
    float curZ = shClip.z / max(shClip.w, 1e-6);
    if (shUv.x <= 0.002 || shUv.x >= 0.998 || shUv.y <= 0.002 || shUv.y >= 0.998 || curZ <= 0.0 || curZ >= 1.0) {
        return 1.0;
    }
    float texel = max(pc.params.z, 1.0 / 1024.0);
    float sum = 0.0;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            float d = textureLod(uShadowMap, shUv + vec2(dx, dy) * texel, 0.0).r;
            // Reverse-Z: fragment is lit when fragment depth + bias >= stored shadow depth
            sum += ((curZ + bias) >= d) ? 1.0 : 0.0;
        }
    }
    float edgeDist = min(min(shUv.x, 1.0 - shUv.x), min(shUv.y, 1.0 - shUv.y));
    float edgeFade = smoothstep(0.0, 0.04, edgeDist);
    return mix(1.0, sum / 9.0, edgeFade);
}

float gridLine(vec2 coord, float scale) {
    vec2 c = coord * scale;
    vec2 d = fwidth(c);
    vec2 g = abs(fract(c - 0.5) - 0.5) / max(d, vec2(1e-5));
    return 1.0 - min(min(g.x, g.y), 1.0);
}

vec3 studioSkyBg(int preset, float uvY) {
    vec3 bgBot = vec3(0.006, 0.007, 0.010);
    vec3 bgTop = vec3(0.014, 0.016, 0.022);
    if (preset == 1) {
        bgBot = vec3(0.16, 0.16, 0.17);
        bgTop = vec3(0.22, 0.22, 0.24);
    } else if (preset == 2) {
        bgBot = vec3(0.20, 0.23, 0.27);
        bgTop = vec3(0.36, 0.48, 0.68);
    } else if (preset == 3) {
        bgBot = vec3(0.015, 0.022, 0.045);
        bgTop = vec3(0.008, 0.012, 0.025);
    } else if (preset == 4) {
        bgBot = vec3(0.0);
        bgTop = vec3(0.0);
    }
    return mix(bgBot, bgTop, 1.0 - uvY);
}

void main() {
    float sceneDepth = textureLod(uSceneDepth, inUv, 0.0).r;
    vec4 gNormalSample = textureLod(uGbufNormal, inUv, 0.0);
    vec4 gTag = textureLod(uGbufTag, inUv, 0.0);
    vec4 gAlbedo = textureLod(uGbufAlbedo, inUv, 0.0);
    vec4 gEmissive = textureLod(uGbufEmissive, inUv, 0.0);

    vec2 ndc = inUv * 2.0 - 1.0;
    int preset = int(pc.params.y + 0.5);
    // Reconstruct camera-relative ray/world coordinate
    vec4 clipFar  = vec4(ndc.x, -ndc.y, 1e-4, 1.0);
    vec4 clipNear = vec4(ndc.x, -ndc.y, 0.99, 1.0);
    vec4 wNear = pc.invViewProj * clipNear; wNear.xyz /= wNear.w;
    vec4 wFar  = pc.invViewProj * clipFar;  wFar.xyz  /= wFar.w;
    vec3 rayDirNorm = normalize(wFar.xyz - wNear.xyz);

    vec3 skyColor = (pc.params.w > 0.5)
        ? textureLod(uEnvCube, rayDirNorm, 0.0).rgb
        : studioSkyBg(preset, inUv.y);
    vec3 outColor = skyColor;

    bool hasCharSurface = (sceneDepth > 1e-6) && (gTag.y > 0.5);
    int sMode = int(gTag.x * 4.0 + 0.5);
    if (hasCharSurface) {
        if (sMode == 3) {
            // Unlit base color / pure albedo inspection
            outColor = gAlbedo.rgb + gEmissive.rgb;
        } else {
            vec4 clipSurf = vec4(ndc.x, -ndc.y, sceneDepth, 1.0);
            vec4 relW = pc.invViewProj * clipSurf;
            vec3 relPos = relW.xyz / max(relW.w, 1e-6);
            vec3 worldPos = pc.camPos.xyz + relPos;
            float viewDist = length(relPos);

            vec3 N = decodeOctahedralNormal(gNormalSample.xy);
            vec3 V = normalize(-relPos);
            vec3 L = normalize(pc.lightDir.xyz);
            vec3 L2 = normalize(vec3(-L.x, 0.28, -L.z));
            vec3 H = normalize(L + V);

            float metallic = (sMode == 1) ? 0.0 : clamp(gTag.z, 0.0, 1.0);
            float ao = (sMode == 1) ? 1.0 : clamp(gTag.w, 0.25, 1.0);
            float smoothness = (sMode == 1) ? 0.25 : clamp(gNormalSample.z, 0.05, 0.98);
            float roughness = clamp(1.0 - smoothness, 0.08, 0.96);

            float ndl = dot(N, L);
            float halfLambert = ndl * 0.5 + 0.5;
            float shadow = sampleShadowPcf9(worldPos, max(0.0005, pc.lightDir.w) + 0.002 * (1.0 - max(ndl, 0.0)));
            float effShadow = mix(1.0, shadow, clamp(pc.skyHorizonShadow.a, 0.0, 1.0));
            float toonBand = mix(0.32, 1.0, smoothstep(0.34, 0.56, halfLambert) * mix(0.38, 1.0, effShadow));
            float bounce = max(dot(N, L2), 0.0) * 0.14;
            vec3 sunCol = pc.sunColorIntensity.rgb * pc.sunColorIntensity.a;
            vec3 envIrr = textureLod(uEnvCube, N, 4.0).rgb;
            vec3 envSpec = textureLod(uEnvCube, reflect(-V, N), roughness * 4.0).rgb;
            vec3 hemiAmbient = mix(pc.ambientSkyIbl.rgb * 0.8, pc.ambientSkyIbl.rgb * 1.25, N.y * 0.5 + 0.5);
            vec3 ambientIrr = mix(hemiAmbient, envIrr * 0.45, clamp(pc.ambientSkyIbl.a * 0.45, 0.0, 1.0));

            float specExp = mix(8.0, 140.0, smoothness * smoothness);
            vec3 F0 = mix(vec3(0.04), gAlbedo.rgb, metallic);
            float fres = pow(1.0 - max(dot(H, V), 0.0), 5.0);
            vec3 F = F0 + (vec3(1.0) - F0) * fres;
            vec3 spec = F * sunCol * pow(max(dot(N, H), 0.0), specExp) * (0.16 + 0.72 * (1.0 - roughness)) * effShadow * smoothstep(-0.05, 0.18, ndl);
            vec3 iblSpec = F * envSpec * pc.fogParams.y * (0.10 + 0.48 * (1.0 - roughness)) * ao;
            float rim = pow(clamp(1.0 - max(dot(N, V), 0.0), 0.0, 1.0), 4.0) * 0.15 * mix(0.25, 1.0, effShadow);

            vec3 directLight = (toonBand * sunCol * 0.84 + vec3(bounce * 0.72, bounce * 0.78, bounce * 0.96) + ambientIrr) * ao;
            outColor = gAlbedo.rgb * (1.0 - metallic * 0.85) * directLight + spec + iblSpec +
                       mix(vec3(0.55, 0.65, 0.85), gAlbedo.rgb, 0.45) * sunCol * rim + gEmissive.rgb;

            if (pc.fogColorDensity.a > 1e-5) {
                float fogAmount = 1.0 - exp(-max(0.0, viewDist - pc.fogParams.x) * pc.fogColorDensity.a);
                outColor = mix(outColor, pc.fogColorDensity.rgb, clamp(fogAmount, 0.0, 0.95));
            }
        }
    }

    // Reverse-Z depth-tested floor XZ grid + axes (occluded by G-Buffer character depth!)
    if (pc.params.x > 0.5) {
        vec3 rayOrig = pc.camPos.xyz + wNear.xyz;
        vec3 rayDir = wFar.xyz - wNear.xyz;
        if (abs(rayDir.y) > 1e-6) {
            float t = -rayOrig.y / rayDir.y;
            if (t > 0.0) {
                vec3 gridWorld = rayOrig + t * rayDir;
                vec3 gridRel = gridWorld - pc.camPos.xyz;
                vec4 gridClip = pc.viewProj * vec4(gridRel, 1.0);
                if (gridClip.w > 0.0) {
                    float gridDepth = clamp(gridClip.z / gridClip.w, 0.0, 1.0);
                    if (gridDepth > sceneDepth) {
                        float dist = length(gridRel);
                        float fade = 1.0 - smoothstep(14.0, 60.0, dist);
                        float minor = gridLine(gridWorld.xz, 1.0) * 0.10;
                        float major = gridLine(gridWorld.xz, 0.2) * 0.18;
                        vec3 gCol = mix(vec3(0.24, 0.26, 0.30), vec3(0.40, 0.43, 0.48), clamp(major / max(minor, 1e-4), 0.0, 1.0));
                        float gAlpha = max(minor, major) * fade;

                        vec2 d = max(fwidth(gridWorld.xz), vec2(1e-4));
                        float xAxis = 1.0 - smoothstep(0.0, d.y * 1.8, abs(gridWorld.z));
                        float zAxis = 1.0 - smoothstep(0.0, d.x * 1.8, abs(gridWorld.x));
                        if (xAxis > 0.01) {
                            gCol = mix(gCol, vec3(0.36, 0.12, 0.12), xAxis);
                            gAlpha = max(gAlpha, xAxis * 0.30 * fade);
                        }
                        if (zAxis > 0.01) {
                            gCol = mix(gCol, vec3(0.12, 0.22, 0.42), zAxis);
                            gAlpha = max(gAlpha, zAxis * 0.30 * fade);
                        }
                        if (gAlpha > 0.002) {
                            // Subtle contact shadow on grid beneath character
                            float floorShadow = mix(1.0, sampleShadowPcf9(gridWorld, 0.002), clamp(pc.skyHorizonShadow.a, 0.0, 1.0));
                            vec3 litGrid = gCol * mix(0.35, 1.0, floorShadow);
                            if (pc.fogColorDensity.a > 1e-5) {
                                float fogG = 1.0 - exp(-max(0.0, dist - pc.fogParams.x) * pc.fogColorDensity.a);
                                litGrid = mix(litGrid, pc.fogColorDensity.rgb, clamp(fogG, 0.0, 0.95));
                            }
                            outColor = mix(outColor, litGrid, gAlpha);
                        }
                    }
                }
            }
        }
    }

    // Store opaque alpha = 1.0 so transparent VFX pre-multiplied alpha blends cleanly on top of lit deferred frame!
    outOpaqueHdr = vec4(outColor, 1.0);
}

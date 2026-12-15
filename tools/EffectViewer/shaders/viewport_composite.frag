#version 450

// Endfield Post-Processing Composite (PS_1002_33643.glsl aligned):
// 1. Optional FXAA 3.11 edge smoothing when TAA is disabled or on single-frame Frame 0
// 2. 5-tap AMD FidelityFX CAS sharpening (-0.1875 peak, PS_1002 L212-279)
// 3. Bloom add + ACES soft-knee tone mapping + 3-channel screen dither (PS_1002 L302) + sRGB

layout(set = 0, binding = 0) uniform sampler2D uHdrColor;
layout(set = 0, binding = 1) uniform sampler2D uMotionColor;
layout(set = 0, binding = 2) uniform sampler2D uBloomTex;
layout(set = 0, binding = 3) uniform sampler2D uGbufNormal;
layout(set = 0, binding = 4) uniform sampler2D uGbufAlbedo;
layout(set = 0, binding = 5) uniform sampler2D uSceneDepth;
layout(set = 0, binding = 6) uniform sampler2D uColorLut;

layout(push_constant) uniform CompositePC {
    float exposure;
    int debugMode; // 0=Lit+Bloom ACES, 1=HDR Raw, 2=Alpha, 3=MotionVector, 4=GBufNormal, 5=GBufAlbedo, 6=SceneDepth, 7=Bloom
    float bloomIntensity;
    float bgPreset;
    int aaMode;      // 0=Off, 1=Endfield TAA+CAS, 2=Spatial FXAA+CAS
    float casStrength;
    float invW;
    float invH;
    float lutStrength;
    float ppChromatic;
    float ppRadialBlur;
    float ppBwFlash;
    float ppSceneDark;
    float pad0;
} pc;

vec3 sampleLog2ColorLut(vec3 linHdr) {
    // Match ViewportTarget::updateColorGradingLut (kLogMin=-8.5, kLogMax=6.5, 1024x32 32^3 strip)
    vec3 safeC = max(linHdr, vec3(1e-5));
    vec3 uvw = clamp((log2(safeC) - vec3(-8.5)) / 15.0, vec3(0.0), vec3(1.0));
    float sliceF = uvw.b * 31.0;
    float slice0 = min(30.0, floor(sliceF));
    float fracZ = clamp(sliceF - slice0, 0.0, 1.0);
    vec2 lutUv = (uvw.rg * 31.0) * vec2(1.0 / 1024.0, 1.0 / 32.0) + vec2(0.5 / 1024.0, 0.5 / 32.0);
    lutUv.x += slice0 * (1.0 / 32.0);
    vec3 s0 = textureLod(uColorLut, lutUv, 0.0).rgb;
    vec3 s1 = textureLod(uColorLut, lutUv + vec2(1.0 / 32.0, 0.0), 0.0).rgb;
    return mix(s0, s1, fracZ);
}

layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

vec3 acesFilm(vec3 x) {
    float maxC = max(x.r, max(x.g, x.b));
    if (maxC > 6.0) {
        vec3 hueDir = x / maxC;
        float softPeak = 6.0 + log2(1.0 + (maxC - 6.0) * 0.4) * 2.0;
        x = mix(x, hueDir * softPeak, 0.65);
    }
    const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

vec3 linearToSrgb(vec3 c) {
    vec3 lo = c * 12.92;
    vec3 hi = 1.055 * pow(max(c, vec3(0.0)), vec3(1.0 / 2.4)) - 0.055;
    return mix(lo, hi, step(vec3(0.0031308), c));
}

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

// Endfield 5-tap AMD FidelityFX CAS in linear HDR (PS_1002 L212-279 exact weight math):
// Unbounded HDR highlights (>= 1.0) naturally clamp peak -> 0.0, preventing haloing around emissive VFX/bloom.
vec3 applyEndfieldCas5(vec2 uv, float sharpness) {
    vec2 dx = vec2(pc.invW, 0.0);
    vec2 dy = vec2(0.0, pc.invH);

    vec3 c = max(textureLod(uHdrColor, uv, 0.0).rgb, vec3(0.0));
    if (sharpness <= 0.001) {
        return c;
    }

    vec3 n = max(textureLod(uHdrColor, uv - dy, 0.0).rgb, vec3(0.0));
    vec3 s = max(textureLod(uHdrColor, uv + dy, 0.0).rgb, vec3(0.0));
    vec3 w = max(textureLod(uHdrColor, uv - dx, 0.0).rgb, vec3(0.0));
    vec3 e = max(textureLod(uHdrColor, uv + dx, 0.0).rgb, vec3(0.0));

    float lc = c.r * 0.5 + c.g + c.b * 0.5;
    float ln = n.r * 0.5 + n.g + n.b * 0.5;
    float ls = s.r * 0.5 + s.g + s.b * 0.5;
    float lw = w.r * 0.5 + w.g + w.b * 0.5;
    float le = e.r * 0.5 + e.g + e.b * 0.5;

    vec3 mnRgb = min(c, min(min(w, e), min(n, s)));
    vec3 mxRgb = max(c, max(max(w, e), max(n, s)));

    vec3 dMin = -(mnRgb * 0.25) / max(mxRgb, vec3(1e-4));
    vec3 dMax = (1.0 - mxRgb) / min(4.0 * mnRgb - 4.0, vec3(-1e-4));
    vec3 amp = max(dMin, dMax);
    float peak = min(0.0, max(amp.r, max(amp.g, amp.b)));
    float maxL = max(lc, max(max(ln, ls), max(lw, le)));
    float minL = min(lc, min(min(ln, ls), min(lw, le)));
    float highPassContrast = clamp(abs(0.25 * (ln + ls + lw + le) - lc) / max(maxL - minL, 1e-4), 0.0, 1.0);
    float casW = max(-0.1875, peak) * sharpness * (1.0 - 0.5 * highPassContrast);

    return max((casW * (n + s + w + e) + c) / (4.0 * casW + 1.0), vec3(0.0));
}

// Fast FXAA 3.11 edge smoothing on linear tone-mapped image (used when aaMode==2 or TAA history unready)
float sampleFxaaLuma(vec2 uv) {
    vec3 h = max(textureLod(uHdrColor, uv, 0.0).rgb, vec3(0.0));
    vec3 m = acesFilm(h * pc.exposure);
    return dot(linearToSrgb(m), vec3(0.299, 0.587, 0.114));
}

vec3 sampleToneMappedSrgb(vec2 uv, vec3 bloom) {
    vec3 h = max(textureLod(uHdrColor, uv, 0.0).rgb, vec3(0.0));
    vec3 lin = max((h + bloom) * pc.exposure - vec3(0.0012), vec3(0.0));
    return linearToSrgb(acesFilm(lin));
}

vec3 applyFxaaLdr(vec2 uv, vec3 bloom) {
    vec2 rcp = vec2(pc.invW, pc.invH);
    vec3 rgbM = sampleToneMappedSrgb(uv, bloom);
    float lumaM = dot(rgbM, vec3(0.299, 0.587, 0.114));
    float lumaN = sampleFxaaLuma(uv + vec2( 0.0, -1.0) * rcp);
    float lumaS = sampleFxaaLuma(uv + vec2( 0.0,  1.0) * rcp);
    float lumaW = sampleFxaaLuma(uv + vec2(-1.0,  0.0) * rcp);
    float lumaE = sampleFxaaLuma(uv + vec2( 1.0,  0.0) * rcp);

    float rangeMin = min(lumaM, min(min(lumaN, lumaS), min(lumaW, lumaE)));
    float rangeMax = max(lumaM, max(max(lumaN, lumaS), max(lumaW, lumaE)));
    float range = rangeMax - rangeMin;
    if (range < max(0.04, rangeMax * 0.10)) {
        return rgbM;
    }

    float lumaNW = sampleFxaaLuma(uv + vec2(-1.0, -1.0) * rcp);
    float lumaNE = sampleFxaaLuma(uv + vec2( 1.0, -1.0) * rcp);
    float lumaSW = sampleFxaaLuma(uv + vec2(-1.0,  1.0) * rcp);
    float lumaSE = sampleFxaaLuma(uv + vec2( 1.0,  1.0) * rcp);

    float lumaNS = lumaN + lumaS;
    float lumaWE = lumaW + lumaE;
    float subpix = (2.0 * (lumaNS + lumaWE) + lumaNW + lumaNE + lumaSW + lumaSE) * (1.0 / 12.0);
    float subpixBlend = clamp(abs(subpix - lumaM) / range, 0.0, 1.0);
    subpixBlend = smoothstep(0.0, 1.0, subpixBlend);
    subpixBlend = subpixBlend * subpixBlend * 0.65;

    float edgeHorz = abs(-2.0 * lumaW + lumaNW + lumaSW) + abs(-2.0 * lumaM + lumaN + lumaS) * 2.0 + abs(-2.0 * lumaE + lumaNE + lumaSE);
    float edgeVert = abs(-2.0 * lumaN + lumaNW + lumaNE) + abs(-2.0 * lumaM + lumaW + lumaE) * 2.0 + abs(-2.0 * lumaS + lumaSW + lumaSE);
    bool isHorz = (edgeHorz >= edgeVert);

    float stepLen = isHorz ? rcp.y : rcp.x;
    float luma1 = isHorz ? lumaN : lumaW;
    float luma2 = isHorz ? lumaS : lumaE;
    float grad1 = luma1 - lumaM;
    float grad2 = luma2 - lumaM;
    bool dir1Steeper = abs(grad1) >= abs(grad2);
    float gradScaled = 0.25 * max(abs(grad1), abs(grad2));
    if (dir1Steeper) stepLen = -stepLen;

    float lumaLocalAvg = dir1Steeper ? 0.5 * (luma1 + lumaM) : 0.5 * (luma2 + lumaM);
    vec2 posB = uv;
    if (isHorz) posB.y += stepLen * 0.5;
    else        posB.x += stepLen * 0.5;

    vec2 offNP = isHorz ? vec2(rcp.x, 0.0) : vec2(0.0, rcp.y);
    vec2 uv1 = posB - offNP;
    vec2 uv2 = posB + offNP;
    float lumaEnd1 = 0.0;
    float lumaEnd2 = 0.0;
    bool done1 = false;
    bool done2 = false;
    float steps[4] = float[](1.0, 1.5, 2.0, 4.0);
    for (int i = 0; i < 4; ++i) {
        if (!done1) {
            lumaEnd1 = sampleFxaaLuma(uv1) - lumaLocalAvg;
            done1 = abs(lumaEnd1) >= gradScaled;
            if (!done1) uv1 -= offNP * steps[i];
        }
        if (!done2) {
            lumaEnd2 = sampleFxaaLuma(uv2) - lumaLocalAvg;
            done2 = abs(lumaEnd2) >= gradScaled;
            if (!done2) uv2 += offNP * steps[i];
        }
    }

    float dst1 = isHorz ? (uv.x - uv1.x) : (uv.y - uv1.y);
    float dst2 = isHorz ? (uv2.x - uv.x) : (uv2.y - uv.y);
    float dst = min(dst1, dst2);
    float spanLen = max(dst1 + dst2, 1e-4);
    float pixelOffset = max((-dst / spanLen) + 0.5, 0.0);
    bool goodSpan = ((dst1 < dst2) ? (lumaEnd1 < 0.0) : (lumaEnd2 < 0.0)) != ((lumaM - lumaLocalAvg) < 0.0);
    float finalOffset = max(goodSpan ? pixelOffset : 0.0, subpixBlend);

    vec2 sampleUv = uv;
    if (isHorz) sampleUv.y += finalOffset * stepLen;
    else        sampleUv.x += finalOffset * stepLen;
    return sampleToneMappedSrgb(sampleUv, bloom);
}

void main() {
    vec4 hdr = texture(uHdrColor, inUv);
    if (pc.debugMode == 2) {
        outColor = vec4(vec3(clamp(hdr.a, 0.0, 1.0)), 1.0);
        return;
    }
    if (pc.debugMode == 3) {
        vec4 mv = texture(uMotionColor, inUv);
        outColor = vec4(mv.xy, mv.w, 1.0);
        return;
    }
    if (pc.debugMode == 4) {
        vec4 gn = texture(uGbufNormal, inUv);
        vec3 n = (gn.w > 0.1) ? (decodeOctahedralNormal(gn.xy) * 0.5 + 0.5) : vec3(0.0);
        outColor = vec4(n, 1.0);
        return;
    }
    if (pc.debugMode == 5) {
        vec4 ga = texture(uGbufAlbedo, inUv);
        outColor = vec4(linearToSrgb(ga.rgb), 1.0);
        return;
    }
    if (pc.debugMode == 6) {
        float d = textureLod(uSceneDepth, inUv, 0.0).r;
        float vis = pow(clamp(d, 0.0, 1.0), 0.35);
        outColor = vec4(vec3(vis), 1.0);
        return;
    }
    if (pc.debugMode == 7) {
        vec3 bloomOnly = max(texture(uBloomTex, inUv).rgb, vec3(0.0)) * pc.exposure;
        outColor = vec4(linearToSrgb(acesFilm(bloomOnly)), 1.0);
        return;
    }

    vec3 bloom = max(texture(uBloomTex, inUv).rgb, vec3(0.0)) * max(0.0, pc.bloomIntensity);
    vec3 srgbOut;

    if (pc.debugMode == 1) {
        srgbOut = linearToSrgb(clamp(max(hdr.rgb, vec3(0.0)) * pc.exposure, 0.0, 1.0));
    } else if (pc.aaMode == 2) {
        // Spatial FXAA (single-frame or non-jittered path) + gentle CAS
        srgbOut = applyFxaaLdr(inUv, bloom);
    } else {
        // Endfield path: CAS sharpening BEFORE bloom add -> Log2 3D LUT -> VFXPP -> ACES + 3-channel dither
        vec3 hdrSharp = (pc.aaMode == 1) ? applyEndfieldCas5(inUv, pc.casStrength) : max(hdr.rgb, vec3(0.0));
        if (pc.ppRadialBlur > 0.001) {
            vec2 dir = inUv - vec2(0.5);
            vec3 acc = hdrSharp;
            for (int ri = 1; ri <= 4; ++ri) {
                float scale = 1.0 - float(ri) * 0.012 * pc.ppRadialBlur;
                acc += max(textureLod(uHdrColor, vec2(0.5) + dir * scale, 0.0).rgb, vec3(0.0));
            }
            hdrSharp = acc * 0.2;
        }
        if (pc.ppChromatic > 0.001) {
            vec2 off = (inUv - vec2(0.5)) * (0.006 * pc.ppChromatic);
            hdrSharp.r = max(textureLod(uHdrColor, inUv + off, 0.0).r, 0.0);
            hdrSharp.b = max(textureLod(uHdrColor, inUv - off, 0.0).b, 0.0);
        }
        vec3 linear = max((hdrSharp + bloom) * pc.exposure - vec3(0.0012), vec3(0.0));
        if (pc.ppSceneDark > 0.001) {
            float vig = clamp(length(inUv - vec2(0.5)) * 1.35, 0.0, 1.0);
            linear *= mix(1.0, mix(0.45, 0.20, vig), clamp(pc.ppSceneDark, 0.0, 1.0));
        }
        if (pc.lutStrength > 0.001) {
            linear = mix(linear, sampleLog2ColorLut(linear), clamp(pc.lutStrength, 0.0, 1.0));
        }
        if (pc.ppBwFlash > 0.001) {
            float luma = dot(linear, vec3(0.2126, 0.7152, 0.0722));
            float bw = smoothstep(0.12, 0.55, luma) * 1.8;
            linear = mix(linear, vec3(bw), clamp(pc.ppBwFlash, 0.0, 1.0));
        }
        srgbOut = linearToSrgb(acesFilm(linear));
    }

    // Endfield 3-channel screen dither (PS_1002 L302) to eliminate 8-bit gradient banding
    vec3 dither = fract(vec3(dot(vec2(171.0, 231.0), gl_FragCoord.xy)) *
                        vec3(0.009708738, 0.014084507, 0.010309278)) - vec3(0.5);
    outColor = vec4(clamp(srgbOut + dither * (0.35 / 255.0), 0.0, 1.0), 1.0);
}

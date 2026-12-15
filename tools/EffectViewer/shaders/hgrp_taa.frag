#version 450

// Endfield Temporal Anti-Aliasing Resolve (PS_895 + PS_913):
// - 3x3 Reverse-Z closest-depth velocity dilation
// - Endfield sqrt^4 motion decode + camera-relative reprojection fallback for sky/grid
// - 5-tap Catmull-Rom bicubic history reconstruction in Karis/Reinhard luma space
// - 3x3 YCoCg variance box clamping (gamma=1.25)

layout(set = 0, binding = 0) uniform sampler2D uHdrColor;
layout(set = 0, binding = 1) uniform sampler2D uMotionColor;
layout(set = 0, binding = 2) uniform sampler2D uSceneDepth;
layout(set = 0, binding = 3) uniform sampler2D uHistoryTex;

layout(set = 0, binding = 4) uniform TaaUBO {
    mat4 currInvUnjViewProj;
    mat4 prevUnjViewProj;
    vec4 camDelta;    // xyz = currCamPos - prevCamPos
    vec4 texelParams; // x=invW, y=invH, z=W, w=H
    vec4 taaParams;   // x=enabled (0/1), y=resetHistory (0/1), z=staticWeight(0.90), w=movingWeight(0.76)
} taa;

layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outResolvedHdr;

const vec3 kRec709Luma = vec3(0.2126, 0.7152, 0.0722);

vec3 rgbToYCoCg(vec3 c) {
    return vec3(
        dot(c, vec3( 1.0, 2.0,  1.0)),
        dot(c, vec3( 2.0, 0.0, -2.0)),
        dot(c, vec3(-1.0, 2.0, -1.0))
    );
}

vec3 yCoCgToRgb(vec3 ycc) {
    float y  = ycc.x * 0.25;
    float co = ycc.y * 0.25;
    float cg = ycc.z * 0.25;
    return max(vec3(0.0), vec3(y + co - cg, y + cg, y - co - cg));
}

vec3 karisCompress(vec3 ycc) {
    return ycc / max(1.0 + ycc.x * 0.25, 1e-4);
}

vec3 karisDecompress(vec3 cycc) {
    return cycc / max(1.0 - cycc.x * 0.25, 1e-3);
}

vec3 sampleHistoryCatmullRom5(vec2 uv) {
    vec2 texSize = taa.texelParams.zw;
    vec2 invSize = taa.texelParams.xy;
    vec2 samplePos = uv * texSize;
    vec2 tc = floor(samplePos - 0.5) + 0.5;
    vec2 f = samplePos - tc;
    vec2 f2 = f * f;
    vec2 f3 = f2 * f;

    vec2 w0 = f2 - 0.5 * (f3 + f);
    vec2 w1 = 1.5 * f3 - 2.5 * f2 + 1.0;
    vec2 w3 = 0.5 * (f3 - f2);
    vec2 w2 = 1.0 - w0 - w1 - w3;
    vec2 w12 = w1 + w2;

    vec2 tc0  = clamp((tc - 1.0) * invSize, vec2(0.0), vec2(1.0));
    vec2 tc12 = clamp((tc + w2 / max(w12, vec2(1e-5))) * invSize, vec2(0.0), vec2(1.0));
    vec2 tc3  = clamp((tc + 2.0) * invSize, vec2(0.0), vec2(1.0));

    vec2 coords[5] = vec2[](
        vec2(tc12.x, tc0.y),
        vec2(tc0.x,  tc12.y),
        vec2(tc12.x, tc12.y),
        vec2(tc3.x,  tc12.y),
        vec2(tc12.x, tc3.y)
    );
    float weights[5] = float[](
        w12.x * w0.y,
        w0.x  * w12.y,
        w12.x * w12.y,
        w3.x  * w12.y,
        w12.x * w3.y
    );

    vec3 acc = vec3(0.0);
    float wSum = 0.0;
    for (int i = 0; i < 5; ++i) {
        vec3 s = max(textureLod(uHistoryTex, coords[i], 0.0).rgb, vec3(0.0));
        float kw = 1.0 / (1.0 + dot(s, kRec709Luma));
        acc += (s * kw) * weights[i];
        wSum += weights[i];
    }
    vec3 res = acc / max(wSum, 1e-5);
    return res / max(1.0 - dot(res, kRec709Luma), 1e-3);
}

void main() {
    ivec2 maxPix = max(ivec2(taa.texelParams.zw) - ivec2(1), ivec2(0));
    ivec2 pix = clamp(ivec2(gl_FragCoord.xy), ivec2(0), maxPix);
    vec4 currCenter = texelFetch(uHdrColor, pix, 0);

    if (taa.taaParams.x < 0.5 || taa.taaParams.y > 0.5) {
        outResolvedHdr = currCenter;
        return;
    }

    // 1. 3x3 Reverse-Z closest-depth dilation for sharp foreground silhouette velocity (PS_895)
    ivec2 bestPix = pix;
    float bestDepth = -1.0;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            ivec2 p = clamp(pix + ivec2(dx, dy), ivec2(0), maxPix);
            float d = texelFetch(uSceneDepth, p, 0).r;
            if (d > bestDepth) {
                bestDepth = d;
                bestPix = p;
            }
        }
    }

    // 2. Decode Endfield motion or fallback to exact camera reprojection (background/grid)
    vec4 mvSample = texelFetch(uMotionColor, bestPix, 0);
    vec2 prevUv;
    if (mvSample.z > 0.5) {
        vec2 enc = mvSample.xy * 2.0 - 1.0;
        vec2 velUv = (enc * enc) * (enc * enc) * sign(enc);
        prevUv = inUv - velUv;
    } else {
        vec2 ndc = inUv * 2.0 - 1.0;
        vec4 clipCurr = vec4(ndc.x, -ndc.y, max(bestDepth, 1e-6), 1.0);
        vec4 currRel = taa.currInvUnjViewProj * clipCurr;
        currRel.xyz /= max(abs(currRel.w), 1e-6);
        vec3 prevRel = currRel.xyz + taa.camDelta.xyz;
        vec4 prevClip = taa.prevUnjViewProj * vec4(prevRel, 1.0);
        if (abs(prevClip.w) > 1e-6) {
            vec2 prevNdc = prevClip.xy / prevClip.w;
            prevUv = vec2(prevNdc.x * 0.5 + 0.5, 0.5 - prevNdc.y * 0.5);
        } else {
            prevUv = inUv;
        }
    }

    if (any(lessThan(prevUv, taa.texelParams.xy * 0.5)) ||
        any(greaterThan(prevUv, vec2(1.0) - taa.texelParams.xy * 0.5))) {
        outResolvedHdr = currCenter;
        return;
    }

    // 3. 3x3 YCoCg variance neighborhood computation (PS_913 L202-265, L393-410)
    vec3 m1 = vec3(0.0);
    vec3 m2 = vec3(0.0);
    vec3 currYccCenter = vec3(0.0);
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            ivec2 p = clamp(pix + ivec2(dx, dy), ivec2(0), maxPix);
            vec3 c = max(texelFetch(uHdrColor, p, 0).rgb, vec3(0.0));
            vec3 ycc = karisCompress(rgbToYCoCg(c));
            if (dx == 0 && dy == 0) {
                currYccCenter = ycc;
            }
            m1 += ycc;
            m2 += ycc * ycc;
        }
    }
    vec3 meanYcc = m1 * (1.0 / 9.0);
    vec3 stdYcc = sqrt(max(vec3(0.0), m2 * (1.0 / 9.0) - meanYcc * meanYcc));
    float gamma = mix(1.25, 0.90, smoothstep(2.0, 12.0, stdYcc.x));
    vec3 boxMin = min(currYccCenter, meanYcc - gamma * stdYcc);
    vec3 boxMax = max(currYccCenter, meanYcc + gamma * stdYcc);

    // 4. Catmull-Rom 5-tap bicubic history fetch + 3x3 YCoCg variance clamp
    vec3 histRgb = sampleHistoryCatmullRom5(prevUv);
    vec3 histYcc = clamp(karisCompress(rgbToYCoCg(histRgb)), boxMin, boxMax);

    float pixelSpeed = length((inUv - prevUv) * taa.texelParams.zw);
    float histWeight = mix(taa.taaParams.z, taa.taaParams.w, clamp(pixelSpeed * 0.12, 0.0, 1.0));
    histWeight = mix(histWeight, 0.55, clamp(mvSample.w * 0.35, 0.0, 0.6));

    vec3 blendedYcc = mix(currYccCenter, histYcc, histWeight);
    vec3 outRgb = yCoCgToRgb(karisDecompress(blendedYcc));
    outResolvedHdr = vec4(outRgb, currCenter.a);
}

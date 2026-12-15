#version 450

layout(set = 0, binding = 0) uniform sampler2D uSrcTex;
layout(set = 0, binding = 1) uniform sampler2D uDetailTex; // for additive upsample base mip

layout(push_constant) uniform BloomPC {
    vec4 texelMode; // xy = src 1/size, z = mode (0=Extract, 1=Downsample13, 2=UpsampleTentAdd), w = threshold
} pc;

layout(location = 0) in vec2 inUv;
layout(location = 0) out vec4 outColor;

vec3 sampleBox13(vec2 uv, vec2 ts) {
    vec3 a = textureLod(uSrcTex, uv + ts * vec2(-2.0, -2.0), 0.0).rgb;
    vec3 b = textureLod(uSrcTex, uv + ts * vec2( 0.0, -2.0), 0.0).rgb;
    vec3 c = textureLod(uSrcTex, uv + ts * vec2( 2.0, -2.0), 0.0).rgb;
    vec3 d = textureLod(uSrcTex, uv + ts * vec2(-1.0, -1.0), 0.0).rgb;
    vec3 e = textureLod(uSrcTex, uv + ts * vec2( 1.0, -1.0), 0.0).rgb;
    vec3 f = textureLod(uSrcTex, uv + ts * vec2(-2.0,  0.0), 0.0).rgb;
    vec3 g = textureLod(uSrcTex, uv, 0.0).rgb;
    vec3 h = textureLod(uSrcTex, uv + ts * vec2( 2.0,  0.0), 0.0).rgb;
    vec3 i = textureLod(uSrcTex, uv + ts * vec2(-1.0,  1.0), 0.0).rgb;
    vec3 j = textureLod(uSrcTex, uv + ts * vec2( 1.0,  1.0), 0.0).rgb;
    vec3 k = textureLod(uSrcTex, uv + ts * vec2(-2.0,  2.0), 0.0).rgb;
    vec3 l = textureLod(uSrcTex, uv + ts * vec2( 0.0,  2.0), 0.0).rgb;
    vec3 m = textureLod(uSrcTex, uv + ts * vec2( 2.0,  2.0), 0.0).rgb;

    vec3 outR = g * 0.125;
    outR += (d + e + i + j) * 0.125;
    outR += (a + b + f + g) * 0.03125;
    outR += (b + c + g + h) * 0.03125;
    outR += (f + g + k + l) * 0.03125;
    outR += (g + h + l + m) * 0.03125;
    return max(outR, vec3(0.0));
}

vec3 sampleTent9(vec2 uv, vec2 ts) {
    vec3 c = vec3(0.0);
    c += textureLod(uSrcTex, uv + ts * vec2(-1.0, -1.0), 0.0).rgb * 1.0;
    c += textureLod(uSrcTex, uv + ts * vec2( 0.0, -1.0), 0.0).rgb * 2.0;
    c += textureLod(uSrcTex, uv + ts * vec2( 1.0, -1.0), 0.0).rgb * 1.0;
    c += textureLod(uSrcTex, uv + ts * vec2(-1.0,  0.0), 0.0).rgb * 2.0;
    c += textureLod(uSrcTex, uv, 0.0).rgb * 4.0;
    c += textureLod(uSrcTex, uv + ts * vec2( 1.0,  0.0), 0.0).rgb * 2.0;
    c += textureLod(uSrcTex, uv + ts * vec2(-1.0,  1.0), 0.0).rgb * 1.0;
    c += textureLod(uSrcTex, uv + ts * vec2( 0.0,  1.0), 0.0).rgb * 2.0;
    c += textureLod(uSrcTex, uv + ts * vec2( 1.0,  1.0), 0.0).rgb * 1.0;
    return max(c / 16.0, vec3(0.0));
}

void main() {
    int mode = int(pc.texelMode.z + 0.5);
    vec2 ts = pc.texelMode.xy;
    if (mode == 0) {
        vec3 hdr = sampleBox13(inUv, ts);
        float lum = max(hdr.r, max(hdr.g, hdr.b));
        float th = max(0.15, pc.texelMode.w);
        float knee = th * 0.45;
        float soft = clamp(lum - th + knee, 0.0, 2.0 * knee);
        soft = (soft * soft) / max(4.0 * knee, 1e-4);
        float w = max(soft, lum - th) / max(lum, 1e-4);
        vec3 bloomSample = max(hdr * w, vec3(0.0));
        // Soft shoulder compression so high-intensity VFX (20..100) do not saturate at 64.0 and flood the viewport
        float bMax = max(bloomSample.r, max(bloomSample.g, bloomSample.b));
        if (bMax > 4.0) {
            float compressed = 4.0 + log2(1.0 + (bMax - 4.0) * 0.35) * 2.2;
            bloomSample *= min(compressed, 12.0) / bMax;
        }
        outColor = vec4(bloomSample, 1.0);
    } else if (mode == 1) {
        outColor = vec4(sampleBox13(inUv, ts), 1.0);
    } else {
        vec3 up = sampleTent9(inUv, ts);
        vec3 base = textureLod(uDetailTex, inUv, 0.0).rgb;
        outColor = vec4(base * 0.62 + up * 0.34, 1.0);
    }
}

// Fragment-only helper functions for Endfield character shaders

const vec3 kEndfieldLuma = vec3(0.2126729, 0.7151522, 0.0721750);

vec3 evLinearToSrgb(vec3 c) {
    vec3 safeC = max(c, vec3(0.0));
    vec3 lo = safeC * 12.92;
    vec3 hi = 1.055 * pow(safeC, vec3(1.0 / 2.4)) - 0.055;
    return clamp(mix(lo, hi, step(vec3(0.0031308), safeC)), vec3(0.0), vec3(1.0));
}

vec2 evEncodeOctahedralNormal(vec3 normal) {
    normal /= max(abs(normal.x) + abs(normal.y) + abs(normal.z), 1e-8);
    vec2 encoded = normal.xz;
    if (normal.y <= 0.0) {
        vec2 absE = abs(encoded.yx);
        encoded.x = (1.0 - absE.x) * (encoded.x >= 0.0 ? 1.0 : -1.0);
        encoded.y = (1.0 - absE.y) * (encoded.y >= 0.0 ? 1.0 : -1.0);
    }
    return clamp(encoded * 0.5 + 0.5, 0.0, 1.0);
}

// Endfield G-Buffer / Forward motion vector encoding (PS_895 / PS_913 compatible)
// v = currNdc - prevNdc (with v.y flipped into UV top-down space), stored as sqrt(sqrt(|v*0.5|))*sign(v)*0.5+0.5
vec4 evEncodeEndfieldMotion(vec3 currClip, vec3 prevClip, float reactiveAlpha) {
    vec2 currNdc = currClip.xy / max(abs(currClip.z), 1e-6);
    vec2 prevNdc = prevClip.xy / max(abs(prevClip.z), 1e-6);
    vec2 v = currNdc - prevNdc;
    v.y = -v.y;
    vec2 halfV = v * 0.5;
    vec2 enc = (sqrt(sqrt(abs(halfV) + vec2(1e-12))) * sign(halfV)) * 0.5 + 0.5;
    enc = mix(enc, vec2(0.5), lessThan(abs(halfV), vec2(1e-7)));
    return vec4(clamp(enc, 0.0, 1.0), 1.0, reactiveAlpha);
}

// Supports both Unity DXT5nm (normal.x in R*A, normal.y in G) and unpacked EFF _N.png (R,G,0,1)
vec3 evComputePerturbedNormal(sampler2D bumpTex, vec3 geomN, vec4 worldTan, vec2 uv, vec3 worldPos, float bumpScale) {
    vec4 bTex = texture(bumpTex, uv);
    bTex.w = bTex.w * bTex.x;
    vec2 nxy = (bTex.wy * 2.0 - vec2(1.0)) * bumpScale;
    float nz = sqrt(max(1e-8, 1.0 - clamp(dot(nxy, nxy), 0.0, 1.0)));
    vec3 tNorm = normalize(vec3(nxy.x, nxy.y, nz));

    vec3 T = worldTan.xyz;
    vec3 B = vec3(0.0);
    if (dot(T, T) > 0.01) {
        T = normalize(T - geomN * dot(geomN, T));
        float handedness = (worldTan.w < 0.0) ? -1.0 : 1.0;
        B = cross(geomN, T) * handedness;
    } else {
        vec3 dp1 = dFdx(worldPos);
        vec3 dp2 = dFdy(worldPos);
        vec2 duv1 = dFdx(uv);
        vec2 duv2 = dFdy(uv);
        vec3 dp2perp = cross(dp2, geomN);
        vec3 dp1perp = cross(geomN, dp1);
        T = dp2perp * duv1.x + dp1perp * duv2.x;
        B = dp2perp * duv1.y + dp1perp * duv2.y;
        float invMax = inversesqrt(max(dot(T, T), dot(B, B)) + 1e-8);
        T *= invMax;
        B *= invMax;
    }
    return normalize(T * tNorm.x + B * tNorm.y + geomN * tNorm.z);
}

// Endfield 1024x32 sRGB 32^3 Shadow LUT strip lookup (PS_673 L429-435, PS_719 L405-410 & L609)
vec3 evSampleShadowLutStrip(sampler2D lutTex, vec3 linearColor) {
    vec3 srgbC = evLinearToSrgb(linearColor);
    float sliceF = clamp(srgbC.b, 0.0, 1.0) * 31.0;
    float slice0 = min(30.0, floor(sliceF));
    float fracZ = clamp(sliceF - slice0, 0.0, 1.0);
    vec2 lutUv = (srgbC.rg * 31.0) * vec2(1.0 / 1024.0, 1.0 / 32.0) + vec2(0.5 / 1024.0, 0.5 / 32.0);
    lutUv.x += slice0 * (1.0 / 32.0);
    vec3 s0 = textureLod(lutTex, lutUv, 0.0).rgb;
    vec3 s1 = textureLod(lutTex, lutUv + vec2(1.0 / 32.0, 0.0), 0.0).rgb;
    return mix(s0, s1, fracZ);
}

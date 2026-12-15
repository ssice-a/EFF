#version 450

layout(push_constant) uniform GridPC {
    mat4 viewProj;
    mat4 invViewProj;
    vec4 camPos;
    vec4 params;
} pc;

layout(location = 0) in vec3 inNearRel;
layout(location = 1) in vec3 inFarRel;

layout(location = 0) out vec4 outColor;
layout(location = 1) out vec4 outMotion;

float gridLine(vec2 coord, float scale) {
    vec2 c = coord * scale;
    vec2 d = fwidth(c);
    vec2 g = abs(fract(c - 0.5) - 0.5) / max(d, vec2(1e-5));
    return 1.0 - min(min(g.x, g.y), 1.0);
}

void main() {
    vec3 rayOrig = pc.camPos.xyz + inNearRel;
    vec3 rayDir  = inFarRel - inNearRel;
    if (abs(rayDir.y) < 1e-6) discard;
    float t = -rayOrig.y / rayDir.y;
    if (t <= 0.0) discard;

    vec3 worldPos = rayOrig + t * rayDir;
    vec3 relPos = worldPos - pc.camPos.xyz;
    vec4 clip = pc.viewProj * vec4(relPos, 1.0);
    if (clip.w <= 0.0) discard;
    gl_FragDepth = clamp(clip.z / clip.w, 0.0, 1.0);

    float dist = length(relPos);
    float fade = 1.0 - smoothstep(pc.params.y * 0.25, pc.params.y, dist);
    if (fade <= 0.001) discard;

    float minor = gridLine(worldPos.xz, 1.0) * 0.22;
    float major = gridLine(worldPos.xz, 0.2) * 0.42;
    vec3 col = mix(vec3(0.26, 0.28, 0.32), vec3(0.45, 0.48, 0.54), clamp(major / max(minor, 1e-4), 0.0, 1.0));
    float alpha = max(minor, major) * fade;

    // Crisp X (red) and Z (blue) origin axes on the ground plane
    vec2 d = max(fwidth(worldPos.xz), vec2(1e-4));
    float xAxis = 1.0 - smoothstep(0.0, d.y * 1.8, abs(worldPos.z));
    float zAxis = 1.0 - smoothstep(0.0, d.x * 1.8, abs(worldPos.x));
    if (xAxis > 0.01) {
        col = mix(col, vec3(0.85, 0.24, 0.24), xAxis);
        alpha = max(alpha, xAxis * 0.85 * fade);
    }
    if (zAxis > 0.01) {
        col = mix(col, vec3(0.24, 0.46, 0.90), zAxis);
        alpha = max(alpha, zAxis * 0.85 * fade);
    }

    if (alpha <= 0.002) discard;
    outColor = vec4(col * alpha, alpha);
    outMotion = vec4(0.0);
}

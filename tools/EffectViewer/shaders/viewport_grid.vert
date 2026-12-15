#version 450

layout(push_constant) uniform GridPC {
    mat4 viewProj;     // column-major P * V_rot (Endfield LH Reverse-Z, before Y-flip)
    mat4 invViewProj;  // inverse of above
    vec4 camPos;       // xyz = camera world position
    vec4 params;       // x = gridScale, y = fadeDist, z = mode, w = axisSize
} pc;

layout(location = 0) out vec3 outNearWorldRel;
layout(location = 1) out vec3 outFarWorldRel;

void main() {
    // Fullscreen triangle in Vulkan NDC (+Y down) -> unflip Y to match Endfield clip before invViewProj
    vec2 uv = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
    vec2 vkNdc = uv * 2.0 - 1.0;
    vec2 clipXy = vec2(vkNdc.x, -vkNdc.y);

    // Reverse-Z: z=1 is near plane, z=0.0001 is far point in world-rel
    vec4 nearH = pc.invViewProj * vec4(clipXy, 1.0, 1.0);
    vec4 farH  = pc.invViewProj * vec4(clipXy, 1e-4, 1.0);
    outNearWorldRel = nearH.xyz / nearH.w;
    outFarWorldRel  = farH.xyz / farH.w;

    gl_Position = vec4(vkNdc, 0.0, 1.0);
}

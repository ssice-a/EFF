#version 450
#include "character_ubo.glsl"

layout(set = 0, binding = 1) uniform sampler2D uBaseMap;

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
    if (ubo.params.z > 0.5) {
        outHdrColor = vec4(ubo.tintColor.rgb, ubo.tintColor.a);
        return;
    }

    vec4 tex = (ubo.params.y > 0.5) ? texture(uBaseMap, inUv) : vec4(1.0);
    if (ubo.params.y > 1.5 && tex.a < max(0.02, ubo.matParams.w)) {
        discard;
    }
    if (ubo.params.x > 1.5 && ubo.params.x < 2.5) {
        outHdrColor = vec4(0.0);
        return;
    }
    outHdrColor = vec4(tex.rgb * ubo.tintColor.rgb, 1.0);
}

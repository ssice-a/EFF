#version 450
#include "character_ubo.glsl"

layout(set = 0, binding = 1) uniform sampler2D uBaseMap;

layout(location = 0) in vec2 inUv;

void main() {
    if (ubo.params.y > 1.5) {
        if (texture(uBaseMap, inUv).a < max(0.02, ubo.matParams.w)) {
            discard;
        }
    }
}

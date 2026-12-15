#version 450

layout(set = 0, binding = 0) uniform sampler2D uDepthTex;

layout(location = 0) in vec2 inUv;
layout(location = 0) out float outDepth;

void main() {
    outDepth = textureLod(uDepthTex, inUv, 0.0).r;
}

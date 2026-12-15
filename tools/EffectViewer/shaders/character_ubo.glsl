// Shared UBO/SSBO contract for EffectViewer Endfield character shaders

layout(set = 0, binding = 0) uniform CharDrawUBO {
    mat4 viewProj;               // Current (jittered when TAA active) camera-relative ViewProj
    mat4 unjitteredViewProj;     // Current unjittered camera-relative ViewProj (for motion vectors)
    mat4 prevUnjitteredViewProj; // Previous unjittered camera-relative ViewProj (for motion vectors)
    mat4 shadowViewProj;         // World-space directional shadow ViewProj
    vec4 camPos;                 // xyz = current camera world pos
    vec4 prevCamPos;             // xyz = previous camera world pos
    vec4 tintColor;              // rgba _BaseColor or debug line color
    vec4 params;                 // x=shadingMode (0=Lit,1=Clay,2=DepthOnly,3=Unlit), y=texMode(0/1/2), z=unlitLineMode, w=boneCount
    vec4 emissiveColor;          // rgb=_EmissionColor*_EmissionBrightness, a=alphaMultiplier
    vec4 matParams;              // x=metallic, y=smoothness, z=bumpScale, w=alphaClipThresh
    vec4 matFlags;               // x=hasBump, y=hasMetallicMap, z=useGrayAsAlpha, w=specialMode
    vec4 lightDir;               // xyz=directional light dir (to light), w=shadowTexelSize
    vec4 auxFlags;               // x=hasRampMap, y=isHair, z=isSkin, w=hasShadowLut
    vec4 auxFlags2;              // x=hasSpecRamp, y=hasOutlineMask, z=hasSdfLightmap, w=outlineAverageNormal
    vec4 outlineParams;          // x=outlineWidth, y=outlineOffsetZ, z=outlineBrightness, w=outlineSaturation
    vec4 outlineTint;            // rgb=outlineTintColor, w=outlineTintEnable
    vec4 shadowColorParams;      // x=shadowBrightness, y=shadowSaturation, z=specularIntensity, w=anisotropyIntensity
    vec4 viewportParams;         // x=invWidth, y=invHeight, z=aspect, w=halfFovYRad
    vec4 headDirForward;         // xyz=head forward world dir
    vec4 headDirRight;           // xyz=head right world dir
    vec4 sunColorIntensity;      // rgb=sunColor, a=sunIntensity
    vec4 ambientColorIbl;        // rgb=ambientColor*intensity, a=iblIntensity
    vec4 skyHorizonShadow;       // rgb=horizonColor, a=shadowStrength
    vec4 fogColorDensity;        // rgb=fogColor, a=fogDensity
    vec4 fogParams;              // x=fogStartDist, y=iblReflStrength
} ubo;

layout(std430, set = 0, binding = 11) readonly buffer CharBonesSSBO {
    mat4 bones[256];
    mat4 prevBones[256];
} ssbo;

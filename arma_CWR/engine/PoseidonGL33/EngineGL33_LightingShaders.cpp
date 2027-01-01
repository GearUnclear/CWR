// Remastered lighting shaders.
//
// A second program set, built next to the classic one in InitPixelShaders and
// selected at runtime by the Lighting setting (Remastered / Classic). The
// classic shader strings in EngineGL33_Shaders.cpp are untouched, so Classic is
// the legacy look bit for bit.
//
// What changes for geometry drawn through VSTransform (terrain, objects,
// vehicles, soldiers, trees, water):
//   - lighting is evaluated per fragment in linear HDR and tonemapped per
//     fragment (Khronos PBR Neutral without its toe), instead of a per-vertex
//     sum clamped to 1 before texturing;
//   - the sun is shadowed (shadow maps, terrain horizon, cloud field) while the
//     sky fill and local lights are not;
//   - the ambient is a sky hemisphere (zenith / ground bounce / a horizon
//     band that is warmer and brighter toward the sun) instead of a constant,
//     and loses light in valleys (terrain sky visibility);
//   - foliage (half-lit materials) is lit with the normal of an ellipsoid
//     fitted to its shape, so a tree crown has a lit side and a shaded side
//     instead of noise from scattered leaf cards;
//   - fog toward the sun takes the sky dome's sun glow, so distant ground
//     fades into the sky colour behind it;
//   - local lights (headlights, lamps, fires) are evaluated per fragment,
//     from the frame's tiled light list while it is on (lightTiles);
//   - glossy materials get normalised Blinn-Phong with a Fresnel boost and a
//     sky reflection.
// Fog, the night-eye desaturation, alpha test / alpha-to-coverage, the IsColored
// tint and the detail-texture modulation keep their classic order and space.
// Pre-lit geometry (VSScreen: sky, clouds, particles, 2D) passes through
// exactly as in the classic shaders, except under the sky table (feature
// switch `atmosphere`): the sky dome is then shaded from the physically based
// sky table (vLitMode 2, shadeSkyDome) and pre-lit world draws fade into the
// table's horizon colour with their fog (vLitMode -1); and under the clouds
// switches (`litClouds`, `skyCloudShadows`): the dome turns with the sky's
// drift, the dome's and the sky clouds' clouds are lit from their sun side
// (vLitMode 2 and -2) and the sun disk dims behind a dome cloud.
//
// A fragment shader is the common prelude followed by one main body per pixel
// shader. The prelude is split by concern (FragmentPiece in
// EngineGL33_Lighting.hpp) and RemasterFragmentCommon() joins the pieces in a
// fixed order: the header, the LitConstants block, the inputs and colour
// helpers, shadows, terrain and clouds, sky (EngineGL33_LightingShadersSky.cpp),
// local lights (EngineGL33_LightingShadersLights.cpp), surface
// (EngineGL33_LightingShadersSurface.cpp), shadeRemastered and finishFragment.
// A feature edits the piece of its concern. The LitConstants block is one
// string (LitConstantsBlock()) that every shader reading the rig pastes. The
// vertex shaders are standalone.

#include <PoseidonGL33/EngineGL33.hpp>
#include <PoseidonGL33/EngineGL33_Lighting.hpp>

#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>

// The photoreal camera's frame encoding (Graphics/Remaster/PhotoCamera.hpp
// CameraEncode / CameraDecode; photoLight): pre-exposed linear light as it is
// up to the knee (display gamma), the peak channel's code above it on the
// fold cK + (1 - cK) (1 - (knee / m)^p) / span, hue kept. The lit prelude's
// inputs piece holds the same text (a test checks it); every post pass that
// reads or writes the frame's colour pastes kCameraCodecGLSL.
namespace Poseidon::gl33lighting
{
const char kCameraCodecGLSL[] = R"(
const float kCamKnee = 0.6;          // kEncodeKnee
const float kCamMax = 16.0;          // kDecodeMax
const float kCamPower = 0.7;         // kEncodePower
const float kCamKneeCode = 0.792793; // kEncodeKnee^(1/2.2)
const float kCamFoldSpan = 0.899580; // 1 - (kEncodeKnee / kDecodeMax)^kEncodePower
vec3 camFold(vec3 lin) {
    lin = max(lin, vec3(0.0));
    float m = max(lin.r, max(lin.g, lin.b));
    if (m > kCamKnee) {
        float code = kCamKneeCode + (1.0 - kCamKneeCode) * (1.0 - pow(kCamKnee / min(m, kCamMax), kCamPower)) / kCamFoldSpan;
        lin *= pow(code, 2.2) / m;
    }
    return pow(lin, vec3(1.0 / 2.2));
}
vec3 camDecode(vec3 disp) {
    disp = max(disp, vec3(0.0));
    vec3 c = pow(disp, vec3(2.2));
    float code = max(disp.r, max(disp.g, disp.b));
    if (code <= kCamKneeCode) return c;
    float u = min((code - kCamKneeCode) / (1.0 - kCamKneeCode), 1.0);
    float q = max(1.0 - u * kCamFoldSpan, 1e-6);
    return c * (min(kCamKnee / pow(q, 1.0 / kCamPower), kCamMax) / pow(code, 2.2));
}
)";
} // namespace Poseidon::gl33lighting

namespace
{

// Shared varyings of the remastered set: the classic ones plus the world-space
// normal and a flat flag telling the fragment shader whether the vertex shader
// supplied a normal (VSTransform) or a pre-lit colour (VSScreen / VSShadow).
//
// The screen vertex shader is three pieces (kScreenVertexPieces): its head, the
// LitConstants block (the sky pass reads the camera basis and the sky table's
// blends from it) and its main.

static const char s_vsScreenRemasterHead[] = R"(#version 330 core
layout(std140) uniform VSConstants {
    mat4 _pad_proj;
    mat4 _pad_view;
    mat4 _pad_world;
    vec4 _pad_sunDir;
    vec4 _pad_ambient;
    vec4 _pad_diffuse;
    vec4 _pad_emissive;
    vec4 _pad_fog;
    vec4 _pad_camPos;
    vec4 _pad_spec;
    vec4 _pad_specEn;
    vec4 _pad_sunEn;
    vec4 vpScale;       // 21: {2/width, 2/height, TAA jitter x, y (NDC)}
};
)";

static const char s_vsScreenRemasterMain[] = R"(
layout(location = 0) in vec3 aPos;
layout(location = 1) in float aRhw;
layout(location = 2) in vec4 aColor;
layout(location = 3) in vec4 aSpecular;
layout(location = 4) in vec2 aUV0;
layout(location = 5) in vec2 aUV1;

out vec4 vColor;
out vec4 vSpecColor;
out vec2 vUV0;
out vec2 vUV1;
out float vFogTC;
out vec3 vWorldRel;
out vec3 vNormalW;
out vec4 vCrown;
flat out float vLitMode;
// The drawn object's origin, camera-relative (w 1; 0 where there is none: the
// pre-transformed and shadow draws): the fire spread burns a tree's crown
// away as one, by the burn at its foot.
flat out vec4 vObjOrigin;
// [glow-gpu] A kaiju's glow (EngineGL33::SetGlowStream; the object vertex
// shader writes it, every other one the stock values): the multiplier of the
// lit light, light added under the texture (as the emissive) and on top of it,
// both linear, and 1 while a glow stream is bound.
out vec3 vGlowMul;
out vec3 vGlowEmit;
out vec3 vGlowAdd;
out vec3 vGlowTop;
flat out float vGlowOn;

void main() {
    float w = 1.0 / aRhw;
    gl_Position.x = (aPos.x * vpScale.x - 1.0) * w;
    gl_Position.y = (1.0 - aPos.y * vpScale.y) * w;
    gl_Position.z = aPos.z * w;
    gl_Position.w = w;
    // TAA sub-pixel jitter: zero outside a jittered world pass, and then the
    // position is left exactly as computed.
    if (vpScale.z != 0.0 || vpScale.w != 0.0) gl_Position.xy += vpScale.zw * gl_Position.w;
    vColor = aColor;
    vSpecColor = aSpecular;
    vUV0 = aUV0;
    vUV1 = aUV1;
    vFogTC = aSpecular.a;
    vWorldRel = vec3(0.0);
    vNormalW = vec3(0.0, 1.0, 0.0);
    vCrown = vec4(0.0);
    vLitMode = 0.0; // pre-lit colour: the fragment shader passes it through
    vObjOrigin = vec4(0.0);
    vGlowMul = vec3(1.0);
    vGlowEmit = vec3(0.0);
    vGlowAdd = vec3(0.0);
    vGlowTop = vec3(0.0);
    vGlowOn = 0.0;
    // The sky's own clouds turn with the sky's drift (litSky.z, 0 unless a
    // clouds switch is on): the dome's texture turns about the zenith.
    bool dome = litSkyFwd.w > 0.5 && litSkyFwd.w < 1.5;
    if (dome && litSky.z != 0.0) vUV0.x += litSky.z;
    // The sky table and the lit clouds: the camera-relative point on the view
    // ray, from the vertex's screen position and the camera basis,
    // perspective-interpolated so the fragment shader gets an exact view
    // direction. The sky dome (sky mode 1) is shaded from the table and its
    // clouds lit (vLitMode 2); the sky clouds (sky mode 2) are lit (-2) and,
    // like every other pre-lit draw of the world (the far horizon polygon,
    // particles), fade into the table's horizon colour with their fog (-1).
    // The sun disk (sky mode 3) keeps its colour and its classic fog; under the
    // photoreal camera it gets the view ray too (its disc is drawn from the
    // sun's direction).
    if (litAtmo.x > 0.0 || litAtmo.z > 0.0 || litSky.x > 0.0 || litSky.z != 0.0 || litCamera.x > 0.5) {
        vec2 ndc = vec2(aPos.x * vpScale.x - 1.0, 1.0 - aPos.y * vpScale.y);
        vec3 rel = (litSkyFwd.xyz + ndc.x * litSkyRight.xyz + ndc.y * litSkyUp.xyz) * w;
        if (dome && (litAtmo.x > 0.0 || litSky.x > 0.0 || litSky.z != 0.0 || litXpClouds.x > 1.5)) {
            vWorldRel = rel;
            vLitMode = 2.0;
        } else if (litSkyFwd.w > 1.5 && litSkyFwd.w < 2.5 && litSky.x > 0.0) {
            vWorldRel = rel;
            vLitMode = -2.0;
        } else if (litAtmo.z > 0.0 && litSkyFwd.w < 2.5) {
            vWorldRel = rel;
            vLitMode = -1.0;
        } else if (litCamera.x > 0.5 && litSkyFwd.w > 2.5) {
            vWorldRel = rel;
        } else if (litFogCap.w > 0.0 && litSkyFwd.w < 0.5) {
            vWorldRel = rel; // the cloud field's night: the dusk in its fog (psNormal's fogC)
        }
    }
}
)";

static const char s_vsTransformRemasterGLSL[] = R"(#version 330 core
layout(std140) uniform VSConstants {
    mat4 proj;          // c0-c3
    mat4 view;          // c4-c7
    mat4 world;         // c8-c11
    vec4 sunDir;        // c12
    vec4 ambient;       // c13
    vec4 diffuse;       // c14
    vec4 emissive;      // c15
    vec4 fogParam;      // c16: {start, invRange, enabled, visibility floor (0 = none)}
    vec4 camPos;        // c17
    vec4 specular;      // c18: rgb + power(w)
    vec4 specEn;        // c19
    vec4 sunEn;         // c20
    vec4 vpScale;       // c21: zw TAA jitter (NDC)
    vec4 crownCenter;   // c22: xyz shape crown centre (model space), w = valid
    vec4 crownScale;    // c23: xyz 1 / crown half extents
    mat4 texMat0;       // c24-c27
    mat4 texMat1;       // c28-c31
    vec4 texCtrl;       // c32: {genTex0, genTex1, 0, 0}
    vec4 _padClassic[37]; // c33-c69: the classic VS's local lights and light matrix
    vec4 glowCtl;       // c70: x 1 while a kaiju's glow stream is bound (attributes 3 to 5), y the glow's exposure ratio
};

layout(std140) uniform WorldInstances {
    mat4 worldArr[256];
};

layout(location = 0) in vec3 pos;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 uv;
// [glow-gpu] A kaiju's glow (Engine::SetGlowStream, Game/Kaiju/KaijuGlow.cpp), read only while
// glowCtl.x is 1: the software path's looks as an affine map of its lit colour (display space),
// colour = lit * glowMul.rgb + emission, the top added on top of the texture, the fog lifted by
// glowMul.a. Emission and top are stored over kGlowRange (kGlowStreamRange).
layout(location = 3) in vec4 glowMul;
layout(location = 4) in vec4 glowEmit; // rgb emission, a the top's red
layout(location = 5) in vec2 glowTopGB;
const float kGlowRange = 4.0;

out vec4 vColor;
out vec4 vSpecColor;
out vec2 vUV0;
out vec2 vUV1;
out float vFogTC;
out vec3 vWorldRel;
out vec3 vNormalW;
out vec4 vCrown;
flat out float vLitMode;
// The drawn object's origin, camera-relative (w 1; 0 where there is none: the
// pre-transformed and shadow draws): the fire spread burns a tree's crown
// away as one, by the burn at its foot.
flat out vec4 vObjOrigin;
// [glow-gpu] A kaiju's glow (EngineGL33::SetGlowStream; the object vertex
// shader writes it, every other one the stock values): the multiplier of the
// lit light, light added under the texture (as the emissive) and on top of it,
// both linear, and 1 while a glow stream is bound.
out vec3 vGlowMul;
out vec3 vGlowEmit;
out vec3 vGlowAdd;
out vec3 vGlowTop;
flat out float vGlowOn;

void main() {
    vec4 worldPos    = worldArr[gl_InstanceID] * vec4(pos, 1.0);
#ifdef XP_FOLIAGE_WIND
    // (xp-foliage) Foliage in the wind: a draw with a forced-diffuse (leaf)
    // material (specEn.y) bends with the landscape's wind (specEn.zw, m/s)
    // and flutters. The bend grows with the square of the height in the
    // shape's box (CrownEllipsoid: the centre at 0.6 of the height) and with
    // the shape's height; its phase follows the tree's world position
    // (sunEn.zw is the camera's world xz) and the wind clock (sunEn.y, wrapped
    // at 200 pi, so every frequency is a multiple of 0.01). A calm still
    // breathes a little. The shadow map is not displaced.
    if (specEn.y > 0.5 && crownCenter.w > 0.5) {
        vec3 e = (pos - crownCenter.xyz) * crownScale.xyz;
        float up = clamp(e.y * 0.5 + 0.6, 0.0, 1.0);
        float height = 2.0 / max(crownScale.y, 1e-3);
        vec2 absXZ = worldArr[gl_InstanceID][3].xz + sunEn.zw;
        float t = sunEn.y;
        vec2 wind = specEn.zw;
        float speed = length(wind);
        vec2 dir = speed > 0.05 ? wind / speed : vec2(0.8, 0.6);
        float strength = (0.25 + 0.75 * clamp(speed / 6.0, 0.0, 1.5)) * float(XP_FOLIAGE_WIND);
        float ph = dot(absXZ, vec2(0.131, 0.173));
        float sway = 0.55 + 0.45 * sin(t * 0.37 + ph * 0.3); // gusts: a slow swell of the bend
        sway *= sin(t * 1.13 + ph) * 0.7 + sin(t * 2.71 + ph * 1.9) * 0.3;
        float bend = sway * strength * 0.008 * min(height, 25.0) * up * up;
        float flutter = sin(t * 6.83 + dot(pos, vec3(2.9, 1.7, 3.3)) + ph) * 0.025 * strength * up;
        worldPos.xz += dir * bend + vec2(flutter, -0.6 * flutter);
        worldPos.y += 0.5 * flutter - 0.15 * abs(bend);
    }
#endif
    // Many tree crowns have leaf cards with zero mesh normals: keep them zero
    // (normalizing a zero vector gives NaN); the fragment shader gives them the
    // crown's normal.
    vec3 worldNormal = mat3(worldArr[gl_InstanceID]) * normal;
    worldNormal     *= inversesqrt(max(dot(worldNormal, worldNormal), 1e-12));
    vec4 viewPos     = view * worldPos;
    gl_Position      = proj * viewPos;
    // TAA sub-pixel jitter (see vsScreenRemaster).
    if (vpScale.z != 0.0 || vpScale.w != 0.0) gl_Position.xy += vpScale.zw * gl_Position.w;
    vWorldRel        = worldPos.xyz; // camera-relative world position
    vNormalW         = worldNormal;
    vLitMode         = 1.0;
    vObjOrigin       = vec4(worldArr[gl_InstanceID][3].xyz, 1.0);
    // Crown frame for foliage: the position inside an ellipsoid fitted to the
    // shape (w = 1 on its surface) and the ellipsoid's outward normal, which
    // lights a tree crown as one volume instead of as scattered leaf cards.
    if (crownCenter.w > 0.5) {
        vec3 e = (pos - crownCenter.xyz) * crownScale.xyz;
        vCrown = vec4(mat3(worldArr[gl_InstanceID]) * (e * crownScale.xyz), length(e));
    } else {
        vCrown = vec4(0.0);
    }

    // The fragment shader lights per pixel. The vertex colour keeps the classic
    // sun term for the unlit fallback (PSFlat) and, above all, the classic
    // material alpha, which depends on N.L and fades objects in and out.
    float NdotL = max(0.0, dot(worldNormal, -sunDir.xyz));
    vec4 litColor;
    litColor.rgb = emissive.rgb + ambient.rgb * sunEn.x + diffuse.rgb * NdotL * sunEn.x;
    litColor.a   = emissive.a   + ambient.a   * sunEn.x + diffuse.a   * NdotL * sunEn.x;
    vColor = clamp(litColor, 0.0, 1.0);
    vSpecColor = vec4(0.0);

    float dist = length(worldPos.xyz - camPos.xyz);
    float fogFactor = clamp(1.0 - (dist - fogParam.x) * fogParam.y, 0.0, 1.0);
    // fogParam.w: the visibility floor of SetFogFloor (a far-drawn kaiju), as in
    // the classic VSTransform. It is 0 otherwise, and max() with 0 leaves the
    // clamped factor exactly as it was.
    vFogTC = (fogParam.z > 0.5) ? max(fogFactor, fogParam.w) : 1.0;

    // [glow-gpu] the glow to linear light, and the band's light through the fog.
    // The software path draws a band as a lerp of the lit colour toward the
    // band's colour, lit * mul + emit = mix(target, lit, mul) with target =
    // emit / (1 - mul): here the same lerp of the linear light toward the
    // target in linear (toLinear, the power 2.2), with the same weight, so a
    // band half way lies half way. Where nothing is drawn toward (mul 1: the
    // rim, the kaiju lights) emit is light added to the lit colour; it goes to
    // the fragment shader as it is (vGlowAdd, display, signed: lightAmb takes
    // light off), which adds it to the pixel's own light.
    if (glowCtl.x > 0.5) {
        vGlowMul = clamp(glowMul.rgb, 0.0, 1.0);
        vec3 e = glowEmit.rgb * kGlowRange;
        vec3 k = 1.0 - vGlowMul;
        vec3 target = e / max(k, vec3(1e-3));
        vec3 lerped = step(vec3(1e-3), k);
        vGlowEmit = pow(max(target, vec3(0.0)), vec3(2.2)) * k * lerped;
        vGlowAdd = e * (1.0 - lerped);
        vGlowTop = pow(max(vec3(glowEmit.a, glowTopGB) * kGlowRange, vec3(0.0)), vec3(2.2));
        // [garagon glow 7] on, carrying the glow's exposure ratio (glowCtl.y; 1 = as before)
        vGlowOn = glowCtl.y > 0.0 ? glowCtl.y : 1.0;
        vFogTC += (1.0 - vFogTC) * clamp(glowMul.a, 0.0, 1.0);
    } else {
        vGlowMul = vec3(1.0);
        vGlowEmit = vec3(0.0);
        vGlowAdd = vec3(0.0);
        vGlowTop = vec3(0.0);
        vGlowOn = 0.0;
    }

    vUV0 = (texCtrl.x > 0.5) ? (texMat0 * vec4(uv, 0, 1)).xy : uv;
    vUV1 = (texCtrl.y > 0.5) ? (texMat1 * vec4(uv, 0, 1)).xy : uv;
}
)";

static const char s_vsShadowRemasterGLSL[] = R"(#version 330 core
layout(std140) uniform VSConstants {
    mat4 proj;          // c0-c3
    mat4 view;          // c4-c7
    mat4 world;         // c8-c11
    vec4 sunDir;        // c12
    vec4 ambient;       // c13
    vec4 diffuse;       // c14
    vec4 emissive;      // c15
    vec4 fogParam;      // c16
    vec4 camPos;        // c17
    vec4 specular;      // c18
    vec4 specEn;        // c19
    vec4 sunEn;         // c20
    vec4 vpScale;       // c21: zw TAA jitter (NDC)
    vec4 _pad22;
    vec4 _pad23;
    mat4 texMat0;       // c24-c27
    mat4 texMat1;       // c28-c31
    vec4 texCtrl;       // c32
};

layout(std140) uniform WorldInstances {
    mat4 worldArr[256];
};

layout(location = 0) in vec3 pos;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 uv;

out vec4 vColor;
out vec4 vSpecColor;
out vec2 vUV0;
out vec2 vUV1;
out float vFogTC;
out vec3 vWorldRel;
out vec3 vNormalW;
out vec4 vCrown;
flat out float vLitMode;
// The drawn object's origin, camera-relative (w 1; 0 where there is none: the
// pre-transformed and shadow draws): the fire spread burns a tree's crown
// away as one, by the burn at its foot.
flat out vec4 vObjOrigin;
// [glow-gpu] A kaiju's glow (EngineGL33::SetGlowStream; the object vertex
// shader writes it, every other one the stock values): the multiplier of the
// lit light, light added under the texture (as the emissive) and on top of it,
// both linear, and 1 while a glow stream is bound.
out vec3 vGlowMul;
out vec3 vGlowEmit;
out vec3 vGlowAdd;
out vec3 vGlowTop;
flat out float vGlowOn;

void main() {
    vec4 worldPos = worldArr[gl_InstanceID] * vec4(pos, 1.0);
    gl_Position   = proj * view * worldPos;
    // TAA sub-pixel jitter (see vsScreenRemaster).
    if (vpScale.z != 0.0 || vpScale.w != 0.0) gl_Position.xy += vpScale.zw * gl_Position.w;
    vColor        = diffuse;
    vSpecColor    = vec4(0.0);
    vUV0          = (texCtrl.x > 0.5) ? (texMat0 * vec4(uv, 0, 1)).xy : uv;
    vUV1          = vUV0;
    vFogTC        = 1.0;
    vWorldRel     = vec3(0.0);
    vNormalW      = vec3(0.0, 1.0, 0.0);
    vCrown        = vec4(0.0);
    vLitMode      = 0.0;
    vObjOrigin    = vec4(0.0);
    vGlowMul = vec3(1.0);
    vGlowEmit = vec3(0.0);
    vGlowAdd = vec3(0.0);
    vGlowTop = vec3(0.0);
    vGlowOn = 0.0;
}
)";

// The fragment prelude by concern (FragmentPiece), joined in kFragmentPieces
// order. Each piece after the header starts with the blank line that separates
// it from the one before. Header: the version and the classic pixel constants.
static const char s_psRemasterHeader[] = R"(#version 330 core
layout(std140) uniform PSConstants {
    vec4 fogColor;     // c0
    vec4 alphaRef;     // c1: {ref, enabled, alphaToCoverage, flatDebug}
    vec4 shadowCtl;    // c2: {enable, bias, darkness, texelSize}
    vec4 constColor;   // c3: per-object IsColored tint (white = no-op)
    vec4 psC4;         // c4: water lightDir
    vec4 psC5;         // c5: grass grassCoef1
    vec4 psC6;         // c6: grass grassCoef2
    vec4 rgbEyeCoef;   // c7
    mat4 cascadeVP[4]; // c8-c23
    vec4 cascadeSplits;// c24
    vec4 cascadeCtl;   // c25: {count, fadeRange, biasBase, omniCount}
    vec4 camFwd;       // c26
};
)";

} // namespace

namespace Poseidon::gl33lighting
{

// The LitConstants block (binding 3): the one GLSL declaration of the LitConst
// layout in EngineGL33_Lighting.hpp. Every shader that reads the rig pastes this
// string (LitConstantsBlock(); the post air pass and the reflections' trace
// name it in kPostShaders); the layout test checks it slot by slot.
const char kLitConstantsBlockGLSL[] = R"(
// Remastered light rig and per-draw material, binding 3. Layout mirrors
// LitConst in EngineGL33_Lighting.hpp.
layout(std140) uniform LitConstants {
    vec4 litSunDir;       // 0: xyz toward the key light (the sun; the moon under the moon key), w = sun enabled (sunEn)
    vec4 litSun;          // 1: rgb key light radiance, w = its elevation (degrees)
    vec4 litZenith;       // 2: rgb sky irradiance on an up-facing surface, w = exposure
    vec4 litHorizon;      // 3: rgb on a vertical surface facing away from the sun, w = specular scale
    vec4 litGround;       // 4: rgb on a down-facing surface, w = local light scale
    vec4 litMoonDir;      // 5: xyz toward the moon
    vec4 litMoon;         // 6: rgb moon radiance
    vec4 litCamPos;       // 7: xyz camera world position
    vec4 litMatDiffuse;   // 8: rgb material diffuse (carries the user brightness)
    vec4 litMatAmbient;   // 9: rgb material ambient
    vec4 litMatForced;    // 10: rgb forced diffuse (normal-independent sun)
    vec4 litMatEmissive;  // 11: rgb emissive
    vec4 litMatSpecular;  // 12: rgb specular, w = power (0 = none)
    vec4 litTerrain;      // 13: x enabled, y 1/cellSize, z 1/size, w sky occlusion strength
    vec4 litTerrainSel0;  // 14: one-hot component of the first horizon direction
    vec4 litTerrainSel1;  // 15: one-hot component of the second horizon direction
    vec4 litTerrainSun;   // 16: x layer of dir 0, y layer of dir 1, z blend, w penumbra (degrees)
    vec4 litTerrainLift;  // 17: x lift start (m), y lift end (m), z sun shadow strength
    vec4 litCloud;        // 18: x cover, y transmission under a cloud, z 1/scale (1/m), w enabled
    vec4 litCloudOffset;  // 19: xy drift (m), z deck altitude (m), w edge softness
    vec4 litShadowDelta;  // 20: xyz camera move since the shadow pass, w filter radius (texels)
    vec4 litFlags;        // 21: x AO share to alpha, y world effects on, z debug view, w saturation
    vec4 litLightCount;   // 22: x the draw's lights, y tile size of the tiled list (0 = off), z its night factor
    vec4 litHorizonSun;   // 23: rgb on a vertical surface facing the sun, w = crowns lit as a canopy
    vec4 litFogSun;       // 24: rgb sky-dome sun glow added to the fog (display), w enabled
    vec4 litFogCap;       // 25: rgb fog colour limit (the sky texture colour), w the cloud field's night (fogColorToward)
    vec4 litLightPos[8];  // 26-33: xyz camera-relative, w start attenuation distance
    vec4 litLightColor[8];// 34-41: rgb diffuse radiance, w = spotlight
    vec4 litLightAmb[8];  // 42-49: rgb ambient radiance
    vec4 litLightDir[8];  // 50-57: xyz beam direction
    vec4 litMatClass;     // 58: wet weather: x surface class, y object kind (per draw), z lamp streaks on, w post reflects the wet ground
    vec4 litTaa;          // 59: x soft-shadow tap turn, y 1 = TAA frame, z taps per frame, w tan(sun radius)
    vec4 litPcss;         // 60: x search reach (m), y min filter (texels), z soft strength, w leaf lift (texels)
    vec4 litSkyRight;     // 61: xyz camera right * tan(fov x / 2), w Mie asymmetry g
    vec4 litSkyUp;        // 62: xyz camera up * tan(fov y / 2)
    vec4 litSkyFwd;       // 63: xyz camera forward, w sky mode (0 world, 1 dome, 2 sky clouds)
    vec4 litAtmo;         // 64: x dome blend, y overcast cloud floor, z aerial perspective blend, w cloud mask dead zone
    vec4 litAtmoCloudSun; // 65: rgb sun light on the sky clouds (linear), w sky light on them (linear)
    vec4 litAtmoGlow;     // 66: rgb classic dome sun glow (display), w sky saturation
    vec4 litAtmoDome;     // 67: rgb classic dome light (display), w hue (0 the original hue relit, 1 physical)
    vec4 litSky;          // 68: x lit-cloud strength, y sky-matched shadows on, z the dome's turn (u), w sky-through
    vec4 litSkyShadow;    // 69: xy shadow anchor - camera (m), z previous anchor's angle (rad), w its weight
    vec4 litSkySun;       // 70: xyz toward the sun, w its elevation (degrees): the sun the sky reads (skySunDir)
    vec4 litNight;        // 71: x physical lamps and low beams on, y lamp per start metre, z low-beam peak, w moon key share
    vec4 litPlanned;      // 72: allocated to the combat shadow mask (padding until it lands)
    vec4 litWeather;      // 73: wet weather: x surface wetness, y rain density, z puddle level, w time (s)
    vec4 litWater0;       // 74: x wave relief scale, y share of the next sea frame, z mean sky weight, w sky tint
    vec4 litWater1;       // 75: rgb sheen light (linear, the original sun's hue), w sheen's flat-normal share
    vec4 litCanopy;       // 76: long tree shadows: x strength (0 = off), yz sun-visibility map origin (m), w 1 / its extent
    vec4 litDetail;       // 77: terrain detail: x self-detail strength, y detail kept, z anti-tiling, w land draw
    vec4 litHaze;         // 78: aerial haze or volumetric fog: x classic fog factor scale minus 1 (0 = the classic fog)
    vec4 litSurface;      // 79: surfaces: x on, y specular strength, z canopy occlusion, w SH sky light weight
    vec4 litSurfCanopy;   // 80: the canopy heightfield: x height base (m), y height range (m), z 1 / extent, w valid
    vec4 litSurface2;     // 81: surfaces: x relief strength, y debug view (1 sky light, 2 canopy sky, 3 specular), z sky tint
    vec4 litSkySh[6];     // 82-87: the sky light's irradiance coefficients (rgb), sun frame (SurfaceLight.hpp)
    vec4 litSurface3;     // 88: surfaces: x cavity strength, y 1 = a vehicle interior (pre-lit fragments' share)
    vec4 litCamera;       // 89: photo camera: x 1 = write scene light (camEncode), y additive pre-lit scale, z sky scale, w pre-exposure
    vec4 litCameraLook;   // 90: photo camera's look: x weather veil, y lamp ambient kept, z lamp gain, w low-sun sky blue
    vec4 litWater2;       // 91: shore water: x parts mask (1 shallow, 2 foam, 4 wet sand, 8 wave masking; 0 off), y time (s), z sea surface (m), w swash line (m)
    vec4 litXpNight;      // 92: lamp shadows: x 0, y light bounce gain, z lamps in the combat mask, w 0
    vec4 litXpClouds;     // 93: volumetric clouds (POSEIDON_XP_CLOUDS): x 1 = the dome and sun disk read xpClouds, yz painted give-way range, w layer height / haze; x 2 = the cloud field's (no painted cloud); x 0: y 1 / shadow map size (0 off), z cloud base (m), w 1 + the field's mean shadow (0 the painted sky's)
    vec4 litBurnRect;     // 94: scorched ground: xy burn map's south-west corner (m), z 1 / its extent, w 1 + the day (0 night .. 1 day) = bound (0 off)
    vec4 litBurnGround;   // 95: its atlas: x burn rows' share of the height, y ground grid size (0 none), z 1 / width, w 1 / height
    vec4 litBurnHeat;     // 96: firelight heat grids: x size (0 none; embers, then the halo, side by side), y first row's v, z fire clock (s), w the plant table's first row (0 none)
    vec4 litPlumeInfo;    // 97: the fire's plume shadow: x blobs (0 none), y gain on their optical depth
    vec4 litPlume[16];    // 98-113: per blob: xy middle (world xz), z height, w optical depth; x sigma along, y across, zw wind dir
    vec4 litBurnLight;    // 114: the fire's own glow: x the rig's scale of a lux (the ember grid's), yzw 0 (0 off)
    vec4 litTransFog;     // 115: translucent fog: x the volume's far end (m), y slice spacing k, z slices, w 1 = on
    vec4 litTransFogScreen; // 116: translucent fog: xy 1 / the frame target's size
    vec4 litTransFogRect; // 117: translucent fog: the 3D viewport in the frame target's uv
};
)";

} // namespace Poseidon::gl33lighting

namespace
{

// Inputs: samplers, varyings and the colour space and tonemap helpers the
// later pieces use.
static const char s_psRemasterInputs[] = R"(
uniform sampler2D tex0;
// tex1 (the land's, the grass's and the sea's second texture) and the decal
// batch's array are declared by the mains that read them, so every program
// keeps within the 16 samplers a fragment stage is guaranteed: the object
// main declares decalLayers and burnMap, the land and grass mains tex1 and
// burnMap, the sea's tex1 and seaNext, on top of the 14 shared here.
uniform sampler2DArrayShadow shadowMap;    // unit 2, comparison sampler bound in remastered mode
uniform sampler2DArray terrainHorizon;     // unit 3: horizon angles (16-bit unorm), 4 directions per layer
uniform sampler2D terrainHeight;           // unit 4: r = height (m), g = sky visibility, ba = ground tint (r, b)
uniform sampler2D cloudNoise;              // unit 5: equalised tileable noise
uniform sampler2DArray shadowDepth;        // unit 6: the cascade array again, raw depth (soft-shadow blocker search)
uniform sampler2D skyLut;                  // unit 8: sky-view table (the sky table; Atmosphere.hpp)
uniform sampler2D skyDensity;              // unit 9: cloud density of the weather sky (SkyDensity.hpp)
uniform sampler2D canopySun;               // unit 15: the canopy's sun-visibility map (long tree shadows; Canopy.hpp)
uniform sampler2D canopyHeight;            // unit 10: the canopy heightfield, r top, g density (Canopy.hpp)
uniform sampler2D groundField;             // unit 12: the land's own colour per terrain vertex, a = built (wet weather)
// The surfaces' per-draw class (SurfaceLight.hpp; EngineGL33::ApplySurfaceClass
// sets it on the bound program): x SurfaceClass, y DrawKind, z 1 = a blending
// texture (glass, a canvas window, a sign).
uniform vec4 surfClass;

in vec4 vColor;
in vec4 vSpecColor;
in vec2 vUV0;
in vec2 vUV1;
in float vFogTC;
in vec3 vWorldRel;
flat in vec4 vObjOrigin;
in vec3 vNormalW;
in vec4 vCrown;
flat in float vLitMode;
// [glow-gpu] A kaiju's glow (the object vertex shader; stock elsewhere): the
// lit light's multiplier, light added under and on top of the texture (linear),
// and 1 while a glow stream is bound.
in vec3 vGlowMul;
in vec3 vGlowEmit;
in vec3 vGlowAdd; // light added to the lit colour (display, signed): the rim, the kaiju lights
in vec3 vGlowTop;
flat in float vGlowOn;

layout(location = 0) out vec4 fragColor;
// The surface target (the surfaces switch, SurfaceLight.hpp): r the share
// of the pixel's light the post pass's horizon occlusion may darken (sky,
// bounce and sky reflection, after the fog), g the square root of the albedo's
// luminance (the multi-bounce correction), b the direct sun's share (the
// contact shadows), a the occlusion's strength code (g_surfAoCode; pre-lit
// draws, smoke, put their alpha there and mix their nothing in by it). Written only while the world pass binds the target and the draw may
// write it (EngineGL33::UpdateSurfaceMask); ignored otherwise.
layout(location = 1) out vec4 fragSurf;
float g_surfShare = 0.0;
float g_surfSun = 0.0;
float g_surfAlbedo = 0.0;
// The occlusion's strength code in the target's alpha for opaque lit
// fragments: 0.5 the occlusion as set (surfAo), 1 static architecture
// (kSurfaceStaticAoBoost times it). A blending texture (glass, a window) is a
// cover: it writes no share at all, opaquely where it is not empty, so the
// post pass never darkens what is seen through it.
float g_surfAoCode = 0.5;
bool g_surfCover = false;
const float kSurfInteriorShare = 0.9;
// [garagon haze] The kaiju glow's haze target (attachment 3, EngineGL33_KaijuHaze.cpp): rgb the glow's own
// light on a fin (display-linear, before the camera, through the fog), a its view depth times its brightest
// channel (the resolve averages both alike, so a / max(rgb) is still the depth). Written only while the draw
// of a kaiju whose glow hazes binds it (EngineGL33::UpdateHazeMask); ignored otherwise. Taken from the glow's
// varyings at the end (finishFragment), never held through the lighting: a value kept live across the light
// loops cost every lit draw registers (lc_night +1.2 ms, +8 ms with 36 flares).
layout(location = 3) out vec4 fragHaze;

const vec3 kLuma = vec3(0.2126, 0.7152, 0.0722);

vec3 toLinear(vec3 c) { return pow(max(c, vec3(0.0)), vec3(2.2)); }
vec3 toDisplay(vec3 c) { return pow(max(c, vec3(0.0)), vec3(1.0 / 2.2)); }

// Khronos PBR Neutral without its toe (the toe would black out classic-level
// nights). Identity below 0.8, soft shoulder, hue kept, highlights whiten.
vec3 tonemapNeutral(vec3 c) {
    float peak = max(c.r, max(c.g, c.b));
    if (peak < 0.8) return c;
    const float d = 0.2;
    float newPeak = 1.0 - d * d / (peak + d - 0.8);
    c *= newPeak / peak;
    float g = 1.0 - 1.0 / (0.15 * (peak - newPeak) + 1.0);
    return mix(c, vec3(newPeak), g);
}

// The photoreal camera (photoLight, litCamera.x; Graphics/Remaster/
// PhotoCamera.hpp): the world's passes then write scene light, not a
// tonemapped colour, and the post composite is the camera (metered exposure,
// white balance, filmic curve). The light is stored at the frame's
// pre-exposure (litCamera.w) on the camera's encoding (camFold), so the
// composite can unfold it (camDecode).

const float kCamKnee = 0.6;          // kEncodeKnee
const float kCamMax = 16.0;          // kDecodeMax
const float kCamPower = 0.7;         // kEncodePower
const float kCamKneeCode = 0.792793; // kEncodeKnee^(1/2.2)
const float kCamFoldSpan = 0.899580; // 1 - (kEncodeKnee / kDecodeMax)^kEncodePower
vec3 camFold(vec3 lin) {
    lin = max(lin, vec3(0.0));
    float m = max(lin.r, max(lin.g, lin.b));
    if (m > kCamKnee) {
        float code = kCamKneeCode + (1.0 - kCamKneeCode) * (1.0 - pow(kCamKnee / min(m, kCamMax), kCamPower)) / kCamFoldSpan;
        lin *= pow(code, 2.2) / m;
    }
    return pow(lin, vec3(1.0 / 2.2));
}
vec3 camDecode(vec3 disp) {
    disp = max(disp, vec3(0.0));
    vec3 c = pow(disp, vec3(2.2));
    float code = max(disp.r, max(disp.g, disp.b));
    if (code <= kCamKneeCode) return c;
    float u = min((code - kCamKneeCode) / (1.0 - kCamKneeCode), 1.0);
    float q = max(1.0 - u * kCamFoldSpan, 1e-6);
    return c * (min(kCamKnee / pow(q, 1.0 / kCamPower), kCamMax) / pow(code, 2.2));
}
// Scene light (lit surfaces, the dome) to the stored value.
vec3 camEncode(vec3 lin) { return camFold(lin * litCamera.w); }
// Additive pre-lit draws (litFlags.x -1: fire, flashes, flares) scale their
// codes by litCamera.y (the camAdditive knob), so a stack of them stays out
// of the fold's top.
// The sun disk under the camera (PhotoCamera.hpp kSunDiscRadiusDeg,
// kSunDiscLevel): its angular radius (radians) and the light of its core,
// pre-exposed (past the curve's white at any exposure), and how far its
// colour goes to white (kSunDiscWhite).
const float kCamSunRadius = 0.007854; // kSunDiscRadiusDeg
const float kCamSunLevel = 12.0;      // kSunDiscLevel
const float kCamSunWhite = 0.85;      // kSunDiscWhite

// A lit fragment's radiance on the display: the shipped tonemap with the
// display saturation (litFlags.w), or under the camera the scene light itself
// (finishFragment encodes it after the fog).
vec3 litDisplay(vec3 radiance) {
    if (litCamera.x > 0.5) return toDisplay(max(radiance, vec3(0.0)));
    vec3 display = toDisplay(tonemapNeutral(radiance));
    float grey = dot(display, kLuma);
    return max(mix(vec3(grey), display, litFlags.w), vec3(0.0));
}
)";

// Shadows: the sun's visibility from the cascaded shadow maps.
static const char s_psRemasterShadows[] = R"(
// 12-tap Poisson disc; each tap is a hardware 2x2 comparison (bilinear PCF),
// so the penumbra is smooth without per-pixel noise.
const vec2 kPoisson[12] = vec2[](
    vec2(-0.326, -0.406), vec2(-0.840, -0.074), vec2(-0.696,  0.457), vec2(-0.203,  0.621),
    vec2( 0.962, -0.195), vec2( 0.473, -0.480), vec2( 0.519,  0.767), vec2( 0.185, -0.893),
    vec2( 0.507,  0.064), vec2( 0.896,  0.412), vec2(-0.322, -0.933), vec2(-0.792, -0.598));

// The stock filter: 12 hardware comparisons on the Poisson disc, `radius` in
// light-plane uv.
float pcfVisibility(vec2 suv, int c, float zRef, float radius) {
    float lit = 0.0;
    for (int k = 0; k < 12; ++k)
        lit += texture(shadowMap, vec4(suv + kPoisson[k] * radius, float(c), zRef));
    return lit / 12.0;
}

// Interleaved gradient noise: a value per pixel that differs from its
// neighbours, here the turn of the soft filter's tap pattern.
float shadowNoise(vec2 p) {
    return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715))));
}

// Contact-hardening soft sun shadow (PCSS, softShadows; SunShadows.hpp). The
// sun is a disk of angular radius atan(litTaa.w). A blocker search in the raw
// depth map (shadowDepth) finds the mean depth of what shadows the receiver
// within litPcss.x metres along the sun ray; the penumbra in the light plane is
// that distance times the radius' tangent, so the shadow is sharp where a
// caster meets the ground and soft at the far end of a long evening shadow.
// Taps are golden-angle (Vogel) spirals turned per pixel; each filter tap is a
// hardware 2x2 comparison. Without TAA the search takes 16 taps on the near
// tiers (8 on the frustum tiers, where it spans a few texels) and the filter
// 12, 24 or 32 by its width; in a TAA frame (litTaa.y) 4 of each, turned anew
// every frame (litTaa.x), and the history averages them. `zRef` is the
// receiver's biased depth, `ts` one texel in uv, `texelWorld` one texel in
// metres, `tanSlope` the receiver's tilt against the light (its depth rises
// across the kernel; terrain, which never casts, passes 0).
float pcssVisibility(vec2 suv, int c, float zRef, float ts, float texelWorld, float tanSlope) {
    float tanA = litTaa.w;
    float depthPerM = max(length(vec3(cascadeVP[c][0][2], cascadeVP[c][1][2], cascadeVP[c][2][2])), 1e-9);
    bool temporal = litTaa.y > 0.5;
    float turn = 6.2831853 * (shadowNoise(gl_FragCoord.xy) + litTaa.x);
    float slopeDepth = tanSlope * texelWorld * depthPerM; // depth per texel of tap offset
    float searchT = clamp(litPcss.x * tanA / texelWorld, 2.0, 48.0);
    int nSearch = temporal ? int(litTaa.z) : (c < int(cascadeCtl.w) ? 16 : 8);
    float z0 = texture(shadowDepth, vec3(suv, float(c))).r;
    float bSum = 0.0;
    float bN = 0.0;
    if (z0 < zRef) { bSum += z0; bN += 1.0; }
    for (int k = 0; k < 16; ++k) {
        if (k >= nSearch) break;
        float r = sqrt((float(k) + 0.5) / float(nSearch)) * searchT;
        float a = float(k) * 2.39996323 + turn;
        float zb = texture(shadowDepth, vec3(suv + vec2(cos(a), sin(a)) * (r * ts), float(c))).r;
        if (zb < zRef - r * slopeDepth) { bSum += zb; bN += 1.0; }
    }
    if (bN < 0.5) return 1.0;
    float dB = max(zRef - bSum / bN, 0.0) / depthPerM; // metres along the sun ray
    float rT = clamp(dB * tanA / texelWorld, litPcss.y, searchT);
    int nTaps = temporal ? int(litTaa.z) : (rT < 3.0 ? 12 : (rT < 10.0 ? 24 : 32));
    float lit = 0.0;
    for (int k = 0; k < 32; ++k) {
        if (k >= nTaps) break;
        float r = sqrt((float(k) + 0.5) / float(nTaps)) * rT;
        float a = float(k) * 2.39996323 + turn + 1.3;
        lit += texture(shadowMap, vec4(suv + vec2(cos(a), sin(a)) * (r * ts), float(c), zRef - r * slopeDepth));
    }
    return lit / float(nTaps);
}

// Sun visibility from the cascaded shadow maps: 1 = lit. Same tier selection,
// cross-fade and far fade as the classic shaders, re-anchored to the camera
// position the depth pass used. Casters self-shadow, so their lookup point is
// pushed out along the normal by a fraction of a texel facing the sun and up to
// two texels at grazing sun (no stripes on walls and leaf cards). The terrain
// never casts into the map and passes offsetScale 0, and up-facing surfaces fade
// the offset out: an offset there would slide every shadow away from its caster
// by metres at a low sun. Leaves (treeShadows) also move their lookup
// `leafLift` texels toward the sun: their two-sided cards are in the map, and
// no normal keeps a card at a grazing sun off its own depth.
float shadowMapVisibility(vec3 n, float nl, float offsetScale, float leafLift) {
    if (shadowCtl.x < 0.5) return 1.0;
    vec3 rel = vWorldRel + litShadowDelta.xyz;
    int nC = int(cascadeCtl.x);
    int omniN = int(cascadeCtl.w);
    float eyeDepth = dot(rel, camFwd.xyz);
    float dist3D = length(rel);
    int ci = nC;
    for (int i = 0; i < 4; ++i) {
        if (i >= nC) break;
        float metric = (i < omniN) ? dist3D : eyeDepth;
        if (metric <= cascadeSplits[i]) { ci = i; break; }
    }
    if (ci >= nC) return 1.0;
    float ts = shadowCtl.w;
    float prevEdge = (ci > 0) ? cascadeSplits[ci - 1] : 0.0;
    float ciMetric = (ci < omniN) ? dist3D : eyeDepth;
    float band = (cascadeSplits[ci] - prevEdge) * 0.15;
    float bw = (ci + 1 < nC) ? clamp((ciMetric - (cascadeSplits[ci] - band)) / max(band, 0.001), 0.0, 1.0) : 0.0;
    float litSum = 0.0;
    float wSum = 0.0;
    for (int p = 0; p < 4; ++p) {
        int c = ci + p;
        if (c >= nC) break;
        float w = (p == 0) ? (1.0 - bw) : ((wSum <= 0.0) ? 1.0 : ((p == 1) ? bw : 0.0));
        if (w <= 0.0) continue;
        float texelWorld = 2.0 * ts / max(length(vec3(cascadeVP[c][0][0], cascadeVP[c][1][0], cascadeVP[c][2][0])), 1e-6);
        float slope = sqrt(max(1.0 - nl * nl, 0.0));
        // Up-facing receivers (roads, decals, runways, roofs) do not need it
        // either: the depth pass stores back faces, so they never shadow
        // themselves, and an offset would shift their shadow edges against the
        // terrain beside them.
        float offset = texelWorld * offsetScale * (0.4 + 1.6 * slope) * (1.0 - smoothstep(0.75, 0.97, n.y));
        vec3 at = rel + n * offset;
        if (leafLift > 0.0) at += litSunDir.xyz * (leafLift * texelWorld);
        vec4 cp = cascadeVP[c] * vec4(at, 1.0);
        vec3 sc = cp.xyz / cp.w;
        vec2 suv = sc.xy * 0.5 + 0.5;
        if (suv.x > 0.0 && suv.x < 1.0 && suv.y > 0.0 && suv.y < 1.0 && sc.z > 0.0 && sc.z < 1.0) {
            float bias = cascadeCtl.z * float(c + 1) * float(c + 1);
            // Looser tiers cover more ground per texel: shrink their radius so
            // the penumbra width in metres stays comparable across tiers.
            float radius = ts * litShadowDelta.w / float(c + 1);
            // The soft filter (fading in over 2 degrees above the gate's edge)
            // or the stock one.
            float soft = litTaa.w > 0.0 ? litPcss.z : 0.0;
            float lit = 1.0;
            if (soft < 1.0) lit = pcfVisibility(suv, c, sc.z - bias, radius);
            if (soft > 0.0) {
                float tanSlope = offsetScale > 0.0 ? min(slope / max(nl, 0.25), 4.0) : 0.0;
                lit = mix(lit, pcssVisibility(suv, c, sc.z - bias, ts, texelWorld, tanSlope), soft);
            }
            litSum += w * lit;
            wSum += w;
        }
    }
    if (wSum <= 0.0) return 1.0;
    float lit = litSum / wSum;
    float lastSplit = cascadeSplits[nC - 1];
    // POSEIDON_XP_SHADOWBAND (camFwd.w 1): by distance from the eye, along a smoothstep.
    float fadeAt = camFwd.w > 0.5 ? dist3D : eyeDepth;
    float fade = clamp((lastSplit - fadeAt) / max(cascadeCtl.y, 0.001), 0.0, 1.0);
    if (camFwd.w > 0.5) fade = fade * fade * (3.0 - 2.0 * fade);
    return 1.0 - (1.0 - lit) * fade;
}
)";

} // namespace

namespace Poseidon::gl33lighting
{

// Terrain and clouds: the sun's visibility past the hills and under the broken
// cloud field, the valley sky visibility and the ground-bounce tint. The post
// air and fog passes paste it too (cloudSunVisibility; the fog also the dome's
// cloud cover and the canopy shadows).
const char kRemasterTerrainCloudsGLSL[] = R"(
// Colour of the light the ground below bounces (luminance 1; white when there
// is no map). Set by terrainSunVisibility, read by skyIrradiance.
vec3 g_groundTint = vec3(1.0);
// Height of the ground below the fragment (m; far below anything without a
// map). Set by terrainSunVisibility, read by canopySunVisibility.
float g_groundHeight = -1e6;

// Hills shadowing the sun, from the precomputed horizon map. Also returns the
// terrain sky visibility (valley floors see less sky) and sets the ground
// tint. Geometry well above the ground (roofs, tree crowns, aircraft) is
// lifted out of the shadow and the occlusion.
float terrainSunVisibility(vec3 posAbs, out float skyVisibility) {
    skyVisibility = 1.0;
    if (litTerrain.x < 0.5 || litFlags.y < 0.5) return 1.0;
    vec2 g = posAbs.xz * litTerrain.y; // grid units
    float last = 1.0 / litTerrain.z - 1.0;
    if (g.x < 0.0 || g.y < 0.0 || g.x > last || g.y > last) return 1.0;
    vec2 uv = (g + 0.5) * litTerrain.z;
    vec4 hs = texture(terrainHeight, uv);
    g_groundTint = vec3(hs.b, (1.0 - 0.2126 * hs.b - 0.0722 * hs.a) / 0.7152, hs.a);
    g_groundHeight = hs.x;
    float lift = smoothstep(litTerrainLift.x, litTerrainLift.y, posAbs.y - hs.x);
    skyVisibility = mix(1.0, mix(hs.g, 1.0, lift), litTerrain.w);
    float h0 = dot(texture(terrainHorizon, vec3(uv, litTerrainSun.x)), litTerrainSel0);
    float h1 = dot(texture(terrainHorizon, vec3(uv, litTerrainSun.y)), litTerrainSel1);
    float horizonDeg = mix(-5.0, 45.0, mix(h0, h1, litTerrainSun.z)); // TerrainHorizonMap::kMin/kMaxAngleDeg
    float soft = litTerrainSun.w;
    float vis = smoothstep(horizonDeg - soft, horizonDeg + soft, litSun.w);
    return mix(1.0, mix(vis, 1.0, lift), litTerrainLift.z);
}

// terrainSunVisibility's sky half alone, for a fragment that takes no sun
// (shadeRemastered at a keyless night): the same lookups up to its horizon
// taps, which it skips, so the terrain sky visibility, g_groundTint and
// g_groundHeight come out as terrainSunVisibility sets them. Keep the two in
// step.
void terrainSkyVisibility(vec3 posAbs, out float skyVisibility) {
    skyVisibility = 1.0;
    if (litTerrain.x < 0.5 || litFlags.y < 0.5) return;
    vec2 g = posAbs.xz * litTerrain.y; // grid units
    float last = 1.0 / litTerrain.z - 1.0;
    if (g.x < 0.0 || g.y < 0.0 || g.x > last || g.y > last) return;
    vec2 uv = (g + 0.5) * litTerrain.z;
    vec4 hs = texture(terrainHeight, uv);
    g_groundTint = vec3(hs.b, (1.0 - 0.2126 * hs.b - 0.0722 * hs.a) / 0.7152, hs.a);
    g_groundHeight = hs.x;
    float lift = smoothstep(litTerrainLift.x, litTerrainLift.y, posAbs.y - hs.x);
    skyVisibility = mix(1.0, mix(hs.g, 1.0, lift), litTerrain.w);
}

// ---- The sky's own clouds (feature switches litClouds and skyCloudShadows;
// Graphics/Remaster/SkyDensity.hpp holds the CPU mirrors and the constants) --
// The cloud-density map on unit 9, built from the weather sky texture: r broken
// cloud (whiter than the clearest sky of its row), g the row is grey all round
// (an overcast deck, counted as far as the weather is overcast), b darkness.
const float kSkyShadowDeck = 1800.0;         // kSkyShadowDeckAltitude (m above sea level)
const float kSkyShadowThreshold = 0.55;      // kSkyShadowThreshold
const float kSkyShadowEdge = 0.12;           // kSkyShadowEdge
const float kSkyShadowAnchorRadius = 1500.0; // kSkyShadowAnchorRadius (m)
const float kSkySunBehindCloud = 0.12;       // kSkySunBehindCloud: the sun disk's light behind a dome cloud

// SkyCloudDensity: broken cloud or the overcast deck, thicker where darker.
float skyCloudDensity(vec4 m) {
    float deck = m.g * (1.0 - smoothstep(0.35, 0.75, litSky.w));
    return max(m.r, deck) * mix(0.75 + 0.25 * m.b, 0.5 + 0.5 * m.b, deck);
}

// SkyDomeUv: the dome's texture coordinate of a world direction, from
// obloha.p3d's own mapping (u = azimuth / 180 deg, the texture wraps twice
// around the horizon; v piecewise over the rings at -15, 0.87, 29.5, 59.5 and
// 89 deg), turned with the sky (litSky.z).
vec2 skyDomeUv(vec3 w) {
    float az = atan(w.x, w.z) * 57.29578;
    float e = asin(clamp(w.y * inversesqrt(max(dot(w, w), 1e-12)), -1.0, 1.0)) * 57.29578;
    float v;
    if (e < 0.87) v = mix(1.0, 0.9869, clamp((e + 15.0) / 15.87, 0.0, 1.0));
    else if (e < 29.5) v = mix(0.9869, 0.5434, (e - 0.87) / 28.63);
    else if (e < 59.5) v = mix(0.5434, 0.1736, (e - 29.5) / 30.0);
    else v = mix(0.1736, 0.036, clamp((e - 59.5) / 29.5, 0.0, 1.0));
    return vec2(az / 180.0 + litSky.z, v);
}

// SkyShadowCover of the dome's cloud in a direction (seen from the camera).
float skyShadowCoverToward(vec3 w) {
    float d = skyCloudDensity(textureLod(skyDensity, skyDomeUv(w), 0.0));
    return smoothstep(kSkyShadowThreshold - kSkyShadowEdge, kSkyShadowThreshold + kSkyShadowEdge, d);
}

// The cloud shadow on a camera-relative point: projected along the sun to the
// deck, the deck point is looked up in the dome in the direction an anchor
// sees it (the camera's own view of the sky, from where the anchor stands,
// litSkyShadow.xy), so the cloud the player sees in the sky is the one whose
// shadow lies on the ground. While the anchor moves on, the old one's shadows
// fade out (litSkyShadow.zw).
float skyShadowCoverFrom(vec3 q, vec2 anchor) {
    vec3 w = q - vec3(anchor.x, 0.0, anchor.y);
    return w.y > 1.0 ? skyShadowCoverToward(w) : 0.0;
}
// The volumetric clouds' shadow map (POSEIDON_XP_CLOUDS, while litXpClouds.y
// is set outside the sky pass): r the sun's share through the march's own
// clouds from a point on their base (litXpClouds.z), in world xz, wrapping
// every 1 / litXpClouds.y metres around the camera's base point along the sun.
#ifndef XP_CLOUDS_SAMPLER
#define XP_CLOUDS_SAMPLER
uniform sampler2D xpClouds; // unit 17 (kXpCloudsUnit)
#endif
float domeCloudCoverToday(vec3 rel, vec3 l, float up) {
    vec3 q = rel + l * (max(kSkyShadowDeck - (rel.y + litCamPos.y), 0.0) / up);
    float c = skyShadowCoverFrom(q, litSkyShadow.xy);
    if (litSkyShadow.w > 0.0) {
        vec2 prev = litSkyShadow.xy + kSkyShadowAnchorRadius * vec2(cos(litSkyShadow.z), sin(litSkyShadow.z));
        c = mix(c, skyShadowCoverFrom(q, prev), litSkyShadow.w);
    }
    return c;
}
float domeCloudCover(vec3 rel) {
    vec3 l = litSunDir.xyz;
    float up = max(l.y, 0.06);
    if (litXpClouds.x < 0.5 && litXpClouds.y > 0.0) {
        // The clouds the march draws over this point, along the sun; today's
        // cover again toward the map's edge.
        float hb = litXpClouds.z;
        vec2 at = rel.xz + litCamPos.xz + l.xz * (max(hb - (rel.y + litCamPos.y), 0.0) / up);
        vec2 centre = litCamPos.xz + l.xz * (max(hb - litCamPos.y, 0.0) / up);
        vec2 e = abs(at - centre) * (2.0 * litXpClouds.y);
        float w = 1.0 - smoothstep(0.8, 0.95, max(e.x, e.y));
        float xc = 1.0 - textureLod(xpClouds, at * litXpClouds.y, 0.0).r;
        if (litXpClouds.w >= 1.0) return mix(litXpClouds.w - 1.0, xc, w); // the cloud field's mean past the map
        return w >= 1.0 ? xc : mix(domeCloudCoverToday(rel, l, up), xc, w);
    }
    return domeCloudCoverToday(rel, l, up);
}

// Broken-cloud shadows: the ground point is projected along the sun ray up to
// the cloud deck and looked up in a drifting noise field whose covered fraction
// matches the overcast. The noise is histogram-equalised and read once, and
// the soft edge is symmetric about the threshold and narrows toward a clear or
// a fully covered sky, so the covered fraction is exactly the overcast (no sun
// patches under a full overcast, no stray shadows under a clear sky). With the
// sky-matched shadows (litSky.y) the dome's own clouds cast them instead, at
// the transmission that keeps the field's mean (LightRig skyShadowCoverage).
float cloudSunVisibility(vec3 posAbs) {
    if (litCloud.w < 0.5 || litFlags.y < 0.5) return 1.0;
    if (litSky.y > 0.5) return mix(1.0, litCloud.y, domeCloudCover(posAbs - litCamPos.xyz));
    float up = max(litSunDir.y, 0.12);
    vec2 p = posAbs.xz + litSunDir.xz / up * (litCloudOffset.z - posAbs.y);
    float n = texture(cloudNoise, (p + litCloudOffset.xy) * litCloud.z).r;
    float cover = clamp(litCloud.x, 0.0, 1.0);
    float edge = litCloudOffset.w * clamp(4.0 * cover * (1.0 - cover), 0.0, 1.0);
    float covered = edge > 1e-4 ? smoothstep(1.0 - cover - edge, 1.0 - cover + edge, n) : step(1.0 - cover, n);
    return mix(1.0, litCloud.y, covered);
}

// The fire spread's plume shadow (FireSpreadWorld.hpp GetPlumeShadow): the sun
// ray from the point climbs to each blob's height and meets its soft Gaussian
// footprint there; the optical depths add and the direct sun keeps
// exp(-tau / sin(sun)) (consult eighth 1: about 60% less near the source, 40%
// at 1 km, 25% at 2 km). 1 while there is no plume (litPlumeInfo.x 0).
float plumeSunVisibility(vec3 posAbs) {
    if (litPlumeInfo.x < 0.5) return 1.0;
    float up = max(litSunDir.y, 0.15);
    float tau = 0.0;
    int n = int(litPlumeInfo.x + 0.5);
    for (int i = 0; i < 8; ++i) {
        if (i >= n) break;
        vec4 a = litPlume[2 * i];
        vec4 b = litPlume[2 * i + 1];
        vec2 d = posAbs.xz + litSunDir.xz / up * max(a.z - posAbs.y, 0.0) - a.xy;
        float u = dot(d, b.zw) / b.x;
        float v = (d.y * b.z - d.x * b.w) / b.y;
        tau += a.w * exp(-0.5 * (u * u + v * v));
    }
    return exp(-tau * litPlumeInfo.y / up);
}

// Long tree shadows beyond the shadow maps (canopyShadows; Canopy.hpp): the
// sun-visibility map traced through the canopy of every tree, bush, forest and
// building, read once. A texel holds r the ground's visibility, g the lowest
// raised receiver's (one that never shades itself), b the height above the
// ground below which a raised receiver (a crown, a wall, a roof) is in a
// neighbour's shadow (/ 48 m) and a that edge's softness (/ 16 m). It takes
// over where the shadow maps fade out (their far fade, or from 100 to 150 m
// without them) and fades out at the map's edge. 1 while off (litCanopy.x 0).
// Reads g_groundHeight: call it after terrainSunVisibility.
float canopySunVisibility(vec3 posAbs) {
    if (litCanopy.x <= 0.0 || litFlags.y < 0.5) return 1.0;
    int nC = int(cascadeCtl.x);
    bool maps = shadowCtl.x > 0.5 && nC > 0;
    vec3 rel = vWorldRel + litShadowDelta.xyz;
    bool radial = maps && camFwd.w > 0.5; // POSEIDON_XP_SHADOWBAND: the maps' own fade, mirrored
    float depth = maps ? (radial ? length(rel) : dot(rel, camFwd.xyz)) : length(vWorldRel);
    float reach = maps ? cascadeSplits[nC - 1] : 150.0;
    float fade = maps ? max(cascadeCtl.y, 1.0) : 50.0;
    float w = clamp((depth - (reach - fade)) / fade, 0.0, 1.0);
    if (radial) w = 1.0 - (1.0 - w) * (1.0 - w) * (1.0 + 2.0 * w);
    vec2 uv = (posAbs.xz - litCanopy.yz) * litCanopy.w;
    vec2 e = abs(uv - 0.5);
    w *= litCanopy.x * (1.0 - smoothstep(0.42, 0.48, max(e.x, e.y)));
    if (w <= 0.0) return 1.0;
    vec4 m = texture(canopySun, uv);
    float hr = posAbs.y - g_groundHeight;
    float h = m.b * 48.0;
    float s = max(m.a * 16.0, 0.25);
    float raised = mix(m.g, 1.0, smoothstep(h - s, h + s, max(hr, 1.5)));
    return mix(1.0, mix(m.r, raised, smoothstep(0.5, 1.5, hr)), w);
}
)";

} // namespace Poseidon::gl33lighting

namespace
{

// Sky, local lights and surface are in EngineGL33_LightingShaders{Sky,Lights,Surface}.cpp.

// Shade: one fragment's light (sun, sky, moon, local lights, emissive, gloss),
// tonemapped.
static const char s_psRemasterShade[] = R"(
// Sun visibility of the last shaded fragment (water reuses it for its glint).
float g_sunVisibility = 1.0;
// Share of the fragment's radiance that comes from combat light: the
// night-eye desaturation (finishFragment) is a model of dim moonlit vision; a
// surface lit by a flash or a fire keeps its colour.
float g_combatShare = 0.0;

// Tree crowns lit as a canopy (crownCanopy, litHorizonSun.w). The sun reaching a leaf crosses the crown in front of it:
// the path, in crown radii, from the leaf to the crown's surface toward the
// sun, with the crown taken as a sphere around the ellipsoid's centre (the
// leaf at |e| = vCrown.w along the gradient direction `cnDir`).
float crownSunPath(vec3 cnDir, float r, vec3 l) {
    vec3 p = cnDir * min(r, 1.0);
    float b = dot(p, l);
    float c = dot(p, p) - 1.0;
    return max(-b + sqrt(max(b * b - c, 0.0)), 0.0);
}

#ifdef XP_LEAF_TRANSMIT
// (xp-foliage) Backlit leaf transmission. The sun's visibility at a point given
// relative to the depth pass's camera (rel = vWorldRel + litShadowDelta.xyz):
// the first cascade that holds it, four hardware 2x2 comparisons around it, the
// same far fade as shadowMapVisibility. Cheap on purpose: it only weights a
// soft glow.
float g_xpSunOther = 1.0; // the hills', the cloud field's and the fire plume's sun visibility
float xpShadowPointVisibility(vec3 rel) {
    if (shadowCtl.x < 0.5) return 1.0;
    int nC = int(cascadeCtl.x);
    int omniN = int(cascadeCtl.w);
    float eyeDepth = dot(rel, camFwd.xyz);
    float dist3D = length(rel);
    for (int i = 0; i < 4; ++i) {
        if (i >= nC) break;
        float metric = (i < omniN) ? dist3D : eyeDepth;
        if (metric > cascadeSplits[i]) continue;
        vec4 cp = cascadeVP[i] * vec4(rel, 1.0);
        vec3 sc = cp.xyz / cp.w;
        vec2 suv = sc.xy * 0.5 + 0.5;
        if (suv.x <= 0.0 || suv.x >= 1.0 || suv.y <= 0.0 || suv.y >= 1.0 || sc.z <= 0.0 || sc.z >= 1.0) return 1.0;
        float z = sc.z - cascadeCtl.z * float(i + 1) * float(i + 1);
        float ts = shadowCtl.w * 1.5;
        float lit = texture(shadowMap, vec4(suv + vec2(ts, ts), float(i), z)) +
                    texture(shadowMap, vec4(suv + vec2(-ts, ts), float(i), z)) +
                    texture(shadowMap, vec4(suv + vec2(ts, -ts), float(i), z)) +
                    texture(shadowMap, vec4(suv + vec2(-ts, -ts), float(i), z));
        float fade = clamp((cascadeSplits[nC - 1] - eyeDepth) / max(cascadeCtl.y, 0.001), 0.0, 1.0);
        return 1.0 - (1.0 - lit * 0.25) * fade;
    }
    return 1.0;
}
#endif

// Lights a fragment of a VSTransform draw. `albedo` is the display-space surface
// colour (texture, tint and detail already applied); `terrain` marks surfaces
// that never cast into the shadow map. Returns the tonemapped display-space
// colour and the sky-light share of the radiance, which the post pass uses to
// apply ambient occlusion to the sky light only.
vec3 shadeRemastered(vec3 albedo, bool terrain, out float ambientShare) {
    vec3 n = vNormalW * inversesqrt(max(dot(vNormalW, vNormalW), 1e-12));
    vec3 posAbs = vWorldRel + litCamPos.xyz;
    vec3 v = -vWorldRel * inversesqrt(max(dot(vWorldRel, vWorldRel), 1e-12));
    vec3 l = litSunDir.xyz;
    float sunOn = litSunDir.w;

    // Foliage and other half-lit surfaces (a forced, normal-independent sun
    // term): leaf cards are two-sided and their normals scatter, so light them
    // with the crown's normal, wrap the terminator (light scatters through the
    // leaves), keep some sun inside the crown's own shadow and dim the sky fill
    // toward the crown's core.
    bool foliage = dot(litMatForced.rgb, kLuma) > 1e-4;
    bool crown = foliage && vCrown.w > 0.0;
    vec3 cn = crown ? vCrown.xyz * inversesqrt(max(dot(vCrown.xyz, vCrown.xyz), 1e-12)) : vec3(0.0);
    // A leaf card without a mesh normal (zero, see VSTransform) takes the
    // crown's normal for its sun, sky and shadow lookup.
    if (foliage && dot(n, n) < 0.25) n = cn;
    vec3 nCast = (foliage && dot(n, l) < 0.0) ? -n : n;
    vec3 nLight = n;
    // A crown lit as a canopy (crownCanopy; grass shades as terrain and keeps
    // its look): the sun reaching a leaf crosses the crown in front of it
    // (optical depth 1 per crown radius, a quarter of the sun passes whatever
    // the depth), the core sees less sky (0.45 of it, 0.6 without), and below
    // 35 degrees of sun, fully below 12, the crown takes 0.65 of the sun and
    // 0.75 of the sky: a low sun's wrapped terminator and the exposure meter
    // otherwise light the whole crown pale. `crownSun` and `crownSky` stay 1
    // and the stock values without it.
    bool canopy = crown && !terrain && litHorizonSun.w > 0.5;
    float crownSun = 1.0;
    float crownSky = 1.0;
    if (crown) {
        vec3 card = dot(n, cn) < 0.0 ? -n : n;
        vec3 blend = card * 0.3 + cn * 0.7;
        nLight = blend * inversesqrt(max(dot(blend, blend), 1e-12));
        crownSky = mix(canopy ? 0.45 : 0.6, 1.0, smoothstep(0.1, 0.95, vCrown.w));
    } else if (foliage) {
        nLight = nCast;
    }
    // The low sun's crown factors follow the sun, not the moon key: the
    // night's crowns keep them under the moon.
    if (canopy) {
        float lowSun = 1.0 - smoothstep(12.0, 35.0, skySunElevation());
        crownSun = mix(1.0, exp(-crownSunPath(cn, vCrown.w, l)), 0.75) * mix(1.0, 0.65, lowSun);
        crownSky *= mix(1.0, 0.75, lowSun);
    }

    float nl = max(dot(n, l), 0.0);
    float nlCast = max(dot(nCast, l), 0.0);
    float skyVisibility;
    // Leaves (not grass, which shades as terrain) lift their lookup toward the
    // sun: treeShadows' cure for the stripes a two-sided card casts on itself.
    float leafLift = (foliage && !terrain) ? litPcss.w : 0.0;
    bool surf = litSurface.x > 0.5;
    bool relief = surf && !foliage && dot(g_surfBumpN, g_surfBumpN) > 0.5;
    // A receiver that faces away from the sun takes none of it on a dry frame
    // (not a leaf, no forced diffuse, no relief normal turned toward the sun,
    // not the sun-visibility debug view): every use of sunVisibility below is
    // then times a term that is exactly 0 (sunTerm, the GGX and gloss lobes'
    // n.l), so the shadow map's taps are skipped. Wet frames keep them (a
    // puddle's level normal can face the sun on ground that does not).
    bool sunHidden = !foliage && all(equal(litMatForced.rgb, vec3(0.0))) && dot(n, l) <= 0.0 &&
                     !(relief && dot(g_surfBumpN, l) > 0.0) && litWeather.x <= 0.0 && litWeather.z <= 0.0 &&
                     !(litFlags.z > 0.5 && litFlags.z < 1.5);
    // A keyless night (the key light exactly 0: the sun more than 1.5 degrees
    // under the horizon and no moon key) takes no sun anywhere: every use of
    // sunVisibility is times litSun.rgb, so the shadow map (perhaps a stale
    // one: the depth pass stops at night), the hills' horizon, the cloud and
    // the canopy lookups are skipped, and only the terrain's sky half (the
    // valley sky visibility, the ground tint and height) is read. The debug
    // view of the sun's visibility keeps them all. The test is uniform.
    bool keyLit = any(notEqual(litSun.rgb, vec3(0.0))) || (litFlags.z > 0.5 && litFlags.z < 1.5);
    float sunVisibility = 1.0;
    if (keyLit) {
        float shadowVis = 1.0;
        if (!sunHidden) shadowVis = shadowMapVisibility(nCast, nlCast, terrain ? 0.0 : 1.0, leafLift);
#ifdef XP_LEAF_TRANSMIT
        // (xp-foliage) The same product, its hills', cloud field's and fire
        // plume's share kept for the leaf transmission below.
        float xpTerrainVis = terrainSunVisibility(posAbs, skyVisibility);
        float xpCloudVis = cloudSunVisibility(posAbs) * plumeSunVisibility(posAbs);
        sunVisibility = shadowVis * xpTerrainVis * xpCloudVis;
        g_xpSunOther = xpTerrainVis * xpCloudVis;
#else
        sunVisibility = shadowVis * terrainSunVisibility(posAbs, skyVisibility) * cloudSunVisibility(posAbs) *
                        plumeSunVisibility(posAbs);
#endif
        // Long tree shadows beyond the shadow maps (canopyShadows); 1 while off.
        sunVisibility *= canopySunVisibility(posAbs);
    } else {
        terrainSkyVisibility(posAbs, skyVisibility);
    }
    g_sunVisibility = sunVisibility;

    vec3 kd = litMatDiffuse.rgb;
    vec3 ka = litMatAmbient.rgb;
    float sunTerm = nl;
    float sunShadow = sunVisibility;
    if (foliage) {
        sunTerm = clamp((dot(nLight, l) + 0.35) / 1.35, 0.0, 1.0);
        sunShadow = mix(0.45, 1.0, sunVisibility) * crownSun;
    }
    // Surfaces and ambient light (litSurface.x): relief from the texture (the
    // sun term moves around its geometric value by at most
    // kSurfReliefSunLimit of it, faces turned from the sun stay unlit), the
    // sky light from the sky table's spherical harmonics and the sky the
    // canopy hides.
    if (relief)
        sunTerm = nl + clamp(dot(g_surfBumpDelta, l), -kSurfReliefSunLimit * nl, kSurfReliefSunLimit * nl);
    vec3 direct = litSun.rgb * (kd * sunTerm + litMatForced.rgb) * (sunShadow * sunOn);
#ifdef XP_LEAF_TRANSMIT
    // (xp-foliage) Backlit leaf transmission: sunlight that passes through the
    // leaves toward the eye. A forward lobe (Henyey-Greenstein, g 0.55, less
    // its value side-on, so a crown seen across the sun or with it behind the
    // eye takes nothing), the crown's optical depth on the way in (rims glow,
    // the core stays dark) and the sun's visibility where its path enters the
    // crown (a crown in another tree's or a hill's shadow does not glow). The
    // leaf's own shadow lookup is not used: it sits in its crown's shadow.
    if (crown && sunOn > 0.0 && keyLit) {
        float fwdCos = dot(-v, l);
        if (fwdCos > 0.0) {
            const float g = 0.55;
            float hgD = 1.0 + g * g - 2.0 * g * fwdCos;
            float lobe = (1.0 - g * g) * (inversesqrt(hgD) / hgD - pow(1.0 + g * g, -1.5));
            float path = crownSunPath(cn, vCrown.w, l);
            float radius = vCrown.w * inversesqrt(max(dot(vCrown.xyz, vCrown.xyz), 1e-12));
            float reach = min(path * radius, 12.0) + 0.75;
            float entry = xpShadowPointVisibility(vWorldRel + litShadowDelta.xyz + l * reach);
            float trans = float(XP_LEAF_TRANSMIT) * max(lobe, 0.0) * exp(-1.5 * path) * entry * g_xpSunOther;
            direct += litSun.rgb * kd * (trans * sunOn);
        }
    }
#endif
    float canopyVis = surf ? canopySkyVisibility(posAbs, nLight, foliage) : 1.0;
    vec3 skyIrr = surf ? surfaceSkyIrradiance(relief ? g_surfBumpN : nLight, foliage) : skyIrradiance(nLight);
    float groundShare = surf ? g_surfGroundShare : 0.0;
    // The shade (litSurface2.w): a clear day sky fills the shaded side of a
    // hull, a wall or a soldier with a fraction of the original's flat
    // ambient; the ground's warm bounce (its share of that light) stays, so
    // a hull's lower side and a wheel arch keep the sand's colour; leaves keep
    // theirs (their crowns are lit as a canopy).
    float shade = (surf && !foliage) ? litSurface2.w : 1.0;
    vec3 ambient = ka * skyIrr * (skyVisibility * crownSky * sunOn * canopyVis * mix(shade, 1.0, groundShare));
    if (surf && !foliage) {
        // Cavities: a pit of the texture loses sun and sky, a bump catches a
        // little more sun (never more sky: a lifted bump went blue-grey).
        // The sky a pit loses is held to 30%: deeper, a shadowed patch of
        // ground went to black stains.
        float pit = clamp(1.0 + kSurfCavityGain * g_surfCavity, 0.5, 1.25);
        direct *= pit;
        ambient *= clamp(pit, 0.7, 1.0);
        // A blending texture covers what is behind it (surfClass.z).
        g_surfCover = !terrain && surfClass.z > 0.5;
        int cls = int(surfClass.x + 0.5);
        g_surfAoCode = (!terrain && (int(surfClass.y + 0.5) == 3 || cls == 7 || cls == 8 || cls == 9 || cls == 13))
                           ? 1.0 : 0.5;
    }
    vec3 moon = kd * litMoon.rgb * (max(dot(nLight, litMoonDir.xyz), 0.0) * sunOn);
    // Classic adds local lights in display space before texturing and clamps
    // the sum at 1; taking that sum to linear keeps the authored size and
    // falloff of headlight and lamp pools (a linear sum would make them about
    // twice as wide). The same clamp keeps a lamp-lit surface from getting
    // brighter than the original's, where overlapping pools sum past 1.
    // The physical lamps and low beams (nightLights) add their own linear
    // light outside that clamp; leaves take them through the crown, as the sun.
    g_lightView = v;
    g_lightLeafNormal = nLight;
    g_lightLeaves = foliage;
    g_lightForced = litMatForced.rgb;
    vec3 local = toLinear(min(localLights(n, kd, ka) * litGround.w, vec3(1.0))) + g_physicalLocal * litGround.w;
    vec3 emissive = toLinear(min(litMatEmissive.rgb, vec3(1.5)));
    // Combat light: linear HDR, outside the classic clamp; none unless
    // the frame's combat lights are in the tiled list. The flash highlight is
    // for vehicles, glass and gear: the terrain's segments differ in specular
    // material, and a low flash's glint drew their borders on the ground.
    vec3 combat = kd * combatLights(n, nLight, foliage, v);
    // The fire spread's light on the ground round its flames and what stands
    // there (burnFireLight): irradiance on the rig's scale, as combat light.
    if (litBurnRect.w > 0.5) combat += kd * g_fireLight;
    vec3 combatGloss = terrain ? vec3(0.0) : litMatSpecular.rgb * g_combatSpec * litHorizon.w;

    vec3 a = toLinear(albedo);
    if (canopy) {
        // Light that bounces between leaves before it leaves the crown picks
        // up the leaf colour again: the canopy's albedo is the leaf's with its
        // saturation deepened (a power of 1.3) at the same luminance.
        vec3 p = pow(a, vec3(1.3));
        a = p * (dot(a, kLuma) / max(dot(p, kLuma), 1e-6));
    }
    // Wet weather (wetWeather): the rain darkens what soaks it up, lays a film
    // on what does not (its sky, sun and lamp reflections), and fills puddles.
    // litWeather is zero while the gate is off: nothing changes then.
    float wetKeep = 1.0;
    vec3 wetLit = vec3(0.0);
    vec3 wetEnv = vec3(0.0);
    float wetMirror = 0.0;
    if (litWeather.x > 0.0 || litWeather.z > 0.0)
        wetSurface(albedo, n, v, posAbs, skyVisibility, sunVisibility * sunOn, foliage, a, wetKeep, wetLit, wetEnv,
                   wetMirror);
    float exposure = litZenith.w;
    vec3 radiance;
    if (surf) {
        // Every surface reflects: the diffuse keeps what the reflection does
        // not take. Foliage reflects about its crown's normal.
        SurfaceSpec sp = surfaceSpecular(foliage ? nLight : (relief ? g_surfBumpN : n), v, a,
                                         foliage ? sunShadow : sunVisibility, terrain,
                                         foliage, skyVisibility * canopyVis * crownSky * shade);
        // Combat light shades as the local lights; its highlight adds.
        vec3 diffuseLight = a * (sp.diffuse * (direct + ambient + moon + local + combat) + emissive) * wetKeep;
        vec3 specSun = sp.sun * sunOn;
        vec3 specSky = sp.sky * sunOn;
        // Charred ground and objects (the fire spread, burnGround,
        // burnObject) are matt; never taken while litBurnRect.w is 0, and
        // g_burnSpec is 1 off the burn.
        if (litBurnRect.w > 0.5 && g_burnSpec < 1.0) {
            specSun *= g_burnSpec;
            specSky *= g_burnSpec;
        }
        radiance = (diffuseLight + specSun + specSky + g_physicalSpec * litGround.w + combatGloss + wetLit) * exposure +
                   wetEnv;
        float sum = max(dot(radiance, kLuma), 1e-5);
        // The ground's bounce counts at 0.3: the ground around a receiver is
        // that light's source more than its occluder. The local lights count
        // in full: lamps, fires and headlights cast no shadows, so the
        // occlusion is the only thing that grounds a lamp-lit street at night
        // (the foot of a wall, the ground under a bush or a hull). Leaves give
        // the occlusion kSurfLeafShare of their share: the search reads the
        // crown's scattered cards as deep pockets, and a crown seen against
        // the sky is lit through its gaps.
        // A puddle's mirror (wetMirror) is the reflections' pass's, not the
        // occlusion's.
        g_surfShare = clamp(dot((a * (ambient * (sp.diffuse * (1.0 - 0.7 * groundShare)) + sp.diffuse * local) *
                                     wetKeep +
                                 specSky) * exposure,
                                kLuma) / sum,
                            0.0, 1.0) *
                      (foliage ? kSurfLeafShare : 1.0) * (1.0 - wetMirror);
        // The sun's share for the contact shadows; none on leaves (their sun
        // is the shadow map's and the crown's, and a march through the cards
        // in front of a sunlit crown took its warm light).
        g_surfSun =
            foliage ? 0.0 : clamp(dot((a * direct * sp.diffuse * wetKeep + specSun) * exposure, kLuma) / sum, 0.0, 1.0);
        g_surfAlbedo = sqrt(clamp(dot(a, kLuma), 0.0, 1.0));
        // The surfaces' debug views (debug=12..14): the sky light a white surface
        // takes, the canopy's sky visibility, the specular alone.
        if (litSurface2.y > 0.5) {
            ambientShare = 0.0;
            if (litSurface2.y < 1.5)
                return toDisplay(tonemapNeutral(ka * skyIrr * (skyVisibility * canopyVis) * exposure));
            if (litSurface2.y < 2.5) return vec3(canopyVis);
            return toDisplay(tonemapNeutral((specSun + specSky) * exposure));
        }
    } else if (litBurnRect.w > 0.5 && g_burnSpec < 1.0) {
        // Charred and sooted objects (the fire spread, burnObject) are matt;
        // never taken while litBurnRect.w is 0, so the expression below is
        // the one of before, untouched.
        radiance = (a * (direct + ambient + moon + local + emissive + combat) * wetKeep +
                         glossy(n, v, sunVisibility) * (sunOn * g_burnSpec) + g_physicalSpec * litGround.w +
                         combatGloss + wetLit) *
                            exposure +
                        wetEnv;
    } else {
        radiance = (a * (direct + ambient + moon + local + emissive + combat) * wetKeep +
                         glossy(n, v, sunVisibility) * sunOn + g_physicalSpec * litGround.w + combatGloss + wetLit) *
                            exposure +
                        wetEnv;
    }
    // [glow-gpu] A kaiju's glow (Game/Kaiju/KaijuGlow.cpp: the software path's
    // band looks, rim, kaiju day light and glow heat, as an affine map of its lit
    // colour): the light is scaled, and the glow's own light is added under the
    // texture and on top of it at the brightness the software path draws it (a
    // pre-lit colour: not exposed with the frame; under the photoreal camera
    // taken back out of the frame's pre-exposure, as pre-lit draws are stored,
    // and at night given the lamps' and fires' gain (litGround.w, camLocal):
    // the night's exposure sits about 2.5 EV under the day's, and a glowing fin
    // is a light, as a lamp is). Its light keeps its colour under the night eye
    // (as combat light), and the
    // surface target's shares are of the light as it now is. A uniform branch:
    // other draws skip it.
    float glowKeep = 1.0;
    float glowShare = 0.0;
    if (vGlowOn > 0.0) {
        float before = max(dot(radiance, kLuma), 1e-5);
        // [garagon glow 7] times the exposure ratio (vGlowOn, 1 unless a glowLight kaiju holds the anchor)
        float glowUnit = litCamera.x > 0.5 ? litGround.w / max(litCamera.w, 1e-6) * vGlowOn : 1.0;
        vec3 emitted = (a * vGlowEmit + vGlowTop) * glowUnit;
        // Light the software path adds to the vertex's lit colour before the
        // texture (the rim, the kaiju lights by day, lightAmb's cut), clamped
        // at 1 there: added here to the pixel's own light in pre-lit units
        // (toLinear(lit + add) - lit), so a dark edge lifts as it does there.
        vec3 lightAdd = vec3(0.0);
        if (any(notEqual(vGlowAdd, vec3(0.0)))) {
            float toPre = litCamera.x > 0.5 ? litCamera.w : 1.0;
            vec3 litD = toDisplay(radiance * toPre / max(a, vec3(0.02)));
            vec3 sumD = min(max(litD + vGlowAdd, vec3(0.0)), max(litD, vec3(1.0)));
            lightAdd = a * (toLinear(sumD) - toLinear(litD)) / max(toPre, 1e-6);
        }
        vec3 glow = emitted + lightAdd;
        radiance = max(radiance * vGlowMul + glow, vec3(0.0));
        float after = max(dot(radiance, kLuma), 1e-5);
        glowKeep = dot(vGlowMul, kLuma);
        // [garagon glow 7] the light the glow casts on his own hide (lightAdd: the fin light, the kaiju
        // lights, the rim) keeps its colour under the night eye as the glow does; it was greyed by the
        // rod vision, so a blue fin light read white-grey on his back by night
        glowShare = clamp(dot(emitted + max(lightAdd, vec3(0.0)), kLuma) / after, 0.0, 1.0);
        float rescale = glowKeep * before / after;
        g_surfShare = clamp(g_surfShare * rescale, 0.0, 1.0);
        g_surfSun = clamp(g_surfSun * rescale, 0.0, 1.0);
    }
    float total = dot(radiance, kLuma);
    ambientShare = clamp(dot(a * ambient * wetKeep * exposure, kLuma) * glowKeep / max(total, 1e-5), 0.0, 1.0) * (1.0 - wetMirror);
    g_combatShare = clamp(dot((a * combat + combatGloss) * exposure, kLuma) * glowKeep / max(total, 1e-5), 0.0, 1.0);
    g_combatShare = max(g_combatShare, glowShare);
    // The fire spread's embers (burnEmbers): the ash's own glow, scene light
    // exposed with the frame (its light, burnFireLight, is in the combat
    // light above). It keeps its colour under the night eye, as combat light
    // does. Never taken while litBurnRect.w is 0.
    if (litBurnRect.w > 0.5 && any(greaterThan(g_fireEmit, vec3(0.0)))) {
        vec3 fire = g_fireEmit * exposure;
        radiance += fire;
        g_combatShare = max(g_combatShare, clamp(dot(fire, kLuma) / max(dot(radiance, kLuma), 1e-5), 0.0, 1.0));
    }
    if (foliage) ambientShare *= 0.5;

    if (litFlags.z > 0.5 && litFlags.z < 4.5) {
        // Debug views: 1 = sun visibility, 2 = terrain sky visibility, 3 = normal,
        // 4 = the albedo in display space (debug=7; LightRig.hpp kShaderDebugAlbedo).
        if (litFlags.z < 1.5) return vec3(sunVisibility);
        if (litFlags.z < 2.5) return vec3(skyVisibility);
        if (litFlags.z < 3.5) return nLight * 0.5 + 0.5;
        return albedo;
    }
    if (litFlags.z > 10.5) {
        // Debug view 11: the combat shadow mask's first channel as this surface
        // reads it, red where it falls outside last frame's mask.
        float vis = combatShadowVis(1);
        return g_combatMaskInside ? vec3(vis) : vec3(1.0, 0.0, 0.0);
    }
    vec3 display = litDisplay(radiance);
    // Debug view 6: the lights per tile of the tiled light list.
    return litFlags.z > 5.5 ? lightTileView(display) : display;
}
)";

// The fog in front of a translucent fragment (EngineGL33_PreFog.cpp): the
// opaque world is fogged before the translucent stage, by its own depth, and
// every draw after it (smoke, dust, fireballs, glass, roads, flames, sparks,
// rain) takes the fog in front of its own fragment from the translucent fog
// volume, which holds for each column of the fog grid the light scattered
// toward the eye (rgb) and the transmittance (a) up to each slice's far face,
// as the apply laid them on the opaque world at that depth. An alpha-blended
// fragment becomes C T + S over the fogged world (exact for one layer: the
// world behind keeps its own fog through the layer's 1 - alpha); an additive
// one C T (the air in front is already in the frame). With litTransFog.w 0
// (the opaque stage, a vehicle interior, an overlay, the HUD) nothing changes.
// The macro holds the text once for the prelude's Finish piece and for
// TransFogGLSL() (the flames, the sparks, the rain).
#define UD_TRANS_FOG_GLSL                                                                                              \
    R"(
#ifndef UD_NO_TRANS_FOG
uniform sampler3D transFog; // unit 26 (kTransFogUnit): rgb light toward the eye, a transmittance
#endif
// The fog in front of the point at view depth viewZ (m) under the frame
// target's pixel fragXY: rgb the light scattered toward the eye, a the
// transmittance (vec4(0, 0, 0, 1): none). The lookup is the fog apply's: the
// volume's texel s holds the far face of slice s, half a texel back; past the
// volume's far end the last slice (as the apply fogs the land there: a cut-off
// at 0.999 of it let glass, smoke and sparks out there pop clear of the fog).
vec4 transFogAt(vec2 fragXY, float viewZ) {
#ifndef UD_NO_TRANS_FOG
    if (litTransFog.w > 0.5 && viewZ > 0.0) {
        vec2 cuv = (fragXY * litTransFogScreen.xy - litTransFogRect.xy) / litTransFogRect.zw;
        float t = litTransFog.y < 1e-3 ? viewZ / litTransFog.x
                                       : log(1.0 + viewZ * (exp(litTransFog.y) - 1.0) / litTransFog.x) / litTransFog.y;
        float f = clamp(t, 0.0, 1.0) * litTransFog.z;
        vec4 v = textureLod(transFog, vec3(cuv, (f - 0.5) / litTransFog.z), 0.0);
        float k0 = clamp(f, 0.0, 1.0);
        return vec4(max(v.rgb, vec3(0.0)) * k0, mix(1.0, clamp(v.a, 0.0, 1.0), k0));
    }
#endif
    return vec4(0.0, 0.0, 0.0, 1.0);
}
// The fragment's light (linear, the frame's units: what camDecode or the 2.2
// power of the stored code gives back) through the fog in front of it.
// inscatter 1 for an alpha-blended or opaque draw, 0 for an additive one,
// the coverage for a premultiplied one.
vec3 transFogLight(vec3 lin, vec4 fog, float inscatter) {
    return lin * fog.a + fog.rgb * inscatter;
}
)"

// Finish: alpha, the night eye and fog, the tail every main ends with.
static const char s_psRemasterFinish[] = UD_TRANS_FOG_GLSL R"(
// The sun disk under the photoreal camera (sky mode 3; PhotoCamera.hpp
// kSunDiscRadiusDeg, kSunDiscLevel, kSunDiscWhite): a disc of kCamSunRadius
// around the sun's direction, anti-aliased over its rim, at kCamSunLevel in the
// colour of the sunlight through the air taken kCamSunWhite of the way to white
// (from 4 degrees up; a sensor clips every channel of the sun, so it burns
// white, and the hue-keeping curve held it at a pale peach); its glow is the
// sky's roll-off toward the sun (camSkyRolloff), the aureole and the bloom.
// The disc is round on the screen: the offset to the sun in pixels (the view
// ray's change per pixel solved in the sky's tangent plane) times the angle of
// a pixel of the same solid angle. The angle itself drew the rectilinear
// lens's oval near the frame's corners. Display coded, alpha its coverage
// (the sprite blends by alpha, so outside the disc the sky stays as the dome
// drew it).
vec4 camSunDisc() {
    if (dot(vWorldRel, vWorldRel) <= 0.0 || skySunElevation() < -1.0) return vec4(0.0);
    vec3 d = normalize(vWorldRel);
    vec3 s = skySunDir();
    float ang = atan(length(cross(d, s)), dot(d, s));
    float aa = max(fwidth(ang), 1e-5);
    vec3 dx = dFdx(d), dy = dFdy(d);
    float a11 = dot(dx, dx), a12 = dot(dx, dy), a22 = dot(dy, dy);
    float det = a11 * a22 - a12 * a12;
    if (det > 1e-24) {
        vec3 o = s - d;
        float b1 = dot(dx, o), b2 = dot(dy, o);
        vec2 px = vec2(a22 * b1 - a12 * b2, a11 * b2 - a12 * b1) / det;
        aa = sqrt(sqrt(det)); // the angle of a pixel of the same solid angle
        ang = length(px) * aa;
    }
    float disc = 1.0 - smoothstep(kCamSunRadius - aa, kCamSunRadius + aa, ang);
    vec3 sun = skySunRadiance();
    float pk = max(sun.r, max(sun.g, sun.b));
    vec3 chroma = pk > 1e-6 ? sun / pk : vec3(1.0);
    chroma = mix(chroma, vec3(1.0), kCamSunWhite * smoothstep(0.0, 4.0, skySunElevation()));
    return vec4(toDisplay(chroma * kCamSunLevel), disc);
}

#ifdef XP_ALPHA_MIPCOV
// (xp-foliage) The decal batch's switch, which the mip coverage below skips.
// With the switch off the object main alone holds this uniform. With it on,
// every remastered program has it from here (the object main then leaves its
// own out), and only the object program's batched decal draws set it.
uniform float decalLayerMode;
#endif

// Classic night-eye desaturation, fog and alpha handling, shared tail.
void finishFragment(vec4 r0, float ambientShare, bool nightEye) {
    // Under the photoreal camera the sun's quads (sky mode 3) draw its disc
    // in place of the sprite's painted halo and star, whichever main drew
    // them, dimmed behind a dome cloud as the sprite is.
    bool camSun = litCamera.x > 0.5 && litSkyFwd.w > 2.5 && litSkyFwd.w < 3.5 && vLitMode < 0.5 && vLitMode > -0.5;
    if (camSun) {
        r0 = camSunDisc();
        // Behind the volumetric clouds the disk keeps what they let through.
        // Its coverage alone: a thin cloud glows with the sun behind it, where
        // a dimmed disc drew a coin darker than the glow round it.
        if (litXpClouds.x > 1.5) {
            float through = xpCloudsToward(skySunDir()).a;
            r0.a *= through * through;
        }
        else if (litXpClouds.x > 0.5) r0 *= xpCloudsToward(skySunDir()).a;
        else if (litSky.y > 0.5) r0 *= mix(1.0, kSkySunBehindCloud, skyShadowCoverToward(skySunDir()));
        nightEye = false;
    }
#ifdef XP_ALPHA_MIPCOV
    // (xp-foliage) Alpha-tested cutouts (leaves, fences, wires) keep their
    // coverage as the texture minifies: averaged mips pull a card's alpha
    // under the cut, so distant crowns thin out to sticks. The alpha grows
    // by XP_ALPHA_MIPCOV per mip level of tex0 at vUV0 (lit draws only; the
    // decal layers read another texture). Derivatives taken before any branch.
    vec2 xpTexel = vec2(textureSize(tex0, 0));
    vec2 xpDx = dFdx(vUV0 * xpTexel);
    vec2 xpDy = dFdy(vUV0 * xpTexel);
    float xpLod = 0.5 * log2(max(max(dot(xpDx, xpDx), dot(xpDy, xpDy)), 1e-8));
    if ((alphaRef.z > 0.5 || alphaRef.y > 0.5) && decalLayerMode < 0.5 && !camSun && vLitMode > 0.5 && vLitMode < 1.5)
        r0.a *= 1.0 + max(xpLod, 0.0) * float(XP_ALPHA_MIPCOV);
#endif
    // The stars (sky mode 4) and the moon (5) behind the cloud field.
    if (litSkyFwd.w > 3.5 && litXpClouds.x > 1.5 && dot(vWorldRel, vWorldRel) > 0.0)
        r0.a *= smoothstep(0.55, 0.98, xpCloudsToward(normalize(vWorldRel)).a) *
                (litSkyFwd.w > 4.5 ? 1.0 : smoothstep(0.02, 0.16, normalize(vWorldRel).y)); // (no star through a far, hazy cloud, nor through the air low over the horizon; the moon rises and sets whole)
    if (alphaRef.z > 0.5) {
        // Alpha-to-coverage cutouts write coverage, and alpha-to-one makes the
        // covered samples 1, which the post pass reads as "no sky light to
        // occlude": leaves keep their light.
        float cov = clamp((r0.a - alphaRef.x) / max(fwidth(r0.a), 1e-4) + 0.5, 0.0, 1.0);
        if (cov <= 0.0) discard;
        r0.a = cov;
    } else {
        if (r0.a - alphaRef.x * alphaRef.y < 0.0) discard;
        // Opaque draws keep their alpha free (no blending reads it): store one
        // minus the share of sky light that survives the fog, for the post
        // pass's ambient occlusion. Pre-lit surfaces store 1 (nothing to
        // occlude), and so do alpha-tested cutouts, as they do under MSAA
        // (coverage, then alpha-to-one), so MSAA does not change their look.
        if (litFlags.x > 0.5) r0.a = alphaRef.y > 0.5 ? 1.0 : 1.0 - ambientShare * clamp(vFogTC, 0.0, 1.0);
    }
    if (nightEye) {
        float luminance = clamp(dot(r0.rgb, rgbEyeCoef.rgb), 0.0, 1.0);
        float nightBlend = clamp(luminance + rgbEyeCoef.a, 0.0, 1.0);
        // A surface lit by combat light keeps its colour (0 without one).
        nightBlend = max(nightBlend, sqrt(g_combatShare));
        // Lit surfaces fade toward a slightly cool grey of the same luminance:
        // the dark-adapted eye sees moonlit ground pale and cool, not neutral.
        // Only blue is raised, so a half-faded warm surface does not turn
        // green. Bright (lamp-lit) surfaces keep their own colour, as in classic.
        const vec3 kNightGrey = vec3(0.985, 0.995, 1.1);
        bool lit = vLitMode > 0.5 && vLitMode < 1.5;
        r0.rgb = mix(vec3(luminance) * (lit ? kNightGrey : vec3(1.0)), r0.rgb, nightBlend);
    }
    // Fog: lit geometry fades into the sky behind it (the sun glow, and with
    // the sky table the table's horizon colour in its own azimuth); pre-lit
    // world draws take the table's horizon colour too (vLitMode -1, set only
    // while the table's aerial perspective is on). The dome itself is unfogged.
    // The table is read only where fog shows (the near field has vFogTC 1, and
    // the mix below then ignores the fog colour).
    vec3 fogC = fogColor.rgb;
    // (The cloud field's night: the far horizon polygon stands in the dusk's
    // glow like the sky over it.)
    if (litFogCap.w > 0.0 && vLitMode < 0.5 && vFogTC < 1.0 && dot(vWorldRel, vWorldRel) > 0.0)
        fogC = fogColorToward(vWorldRel);
    if (vLitMode > 0.5 && vLitMode < 1.5) {
        fogC = fogColorToward(vWorldRel);
        if (litAtmo.z > 0.0 && vFogTC < 1.0) fogC = atmoFogColor(vWorldRel, fogC);
    } else if (vLitMode < -0.5 && litAtmo.z > 0.0 && vFogTC < 1.0) {
        fogC = atmoFogColor(vWorldRel, fogC);
    }
    // Under the photoreal camera lit surfaces and the dome (vLitMode 1, 2) are
    // scene light, stored at the frame's pre-exposure; pre-lit draws carry the
    // original's display colour (and the sun disk its own level) and are
    // stored as they are, so their fog colour (scene light) takes the
    // pre-exposure first.
    bool camScene = vLitMode > 0.5;
    if (litCamera.x > 0.5 && !camScene) fogC *= pow(max(litCamera.w, 0.0), 1.0 / 2.2);
    // With the aerial haze or the volumetric fog on (litHaze.x above 0) the
    // classic fog keeps only the view-distance edge: its start moves out
    // (AirMedium.hpp and VolumetricFog.hpp FogEdgeScale) and the post pass
    // takes over the distance before it.
    r0.rgb = mix(fogC, r0.rgb, min(vFogTC * (1.0 + litHaze.x), 1.0));
    // After the fog before the translucent stage (litTransFog.w): the fog in
    // front of this fragment at its own depth (the world behind it is fogged
    // already). Additive draws (litFlags.x -1) only fade.
    vec4 tFog = transFogAt(gl_FragCoord.xy, 1.0 / max(gl_FragCoord.w, 1e-6));
    bool tFogOn = tFog.a < 1.0 || max(tFog.r, max(tFog.g, tFog.b)) > 0.0;
    float tFogIn = litFlags.x < -0.5 ? 0.0 : 1.0;
    if (litCamera.x > 0.5) {
        vec3 lin = toLinear(r0.rgb);
        // The fog works in the frame's light (scene light at the frame's
        // pre-exposure): a lit fragment's light takes the pre-exposure first.
        if (tFogOn)
            r0.rgb = camFold(transFogLight(camScene ? lin * litCamera.w : lin, tFog, tFogIn));
        else
            r0.rgb = camScene ? camEncode(lin) : camFold(lin);
        if (litFlags.x < -0.5 && !camSun) r0.rgb *= litCamera.y;
        // The dome's smooth gradients (a sunset's glow) are stored in eight
        // bits and stretched by the camera's curve: half an LSB of white
        // noise breaks the steps into grain the TAA averages (without it,
        // concentric arcs under a low sun).
        if (vLitMode > 1.5 && vLitMode < 2.5) {
            uvec2 hp = uvec2(gl_FragCoord.xy);
            uint h = hp.x * 1973u + hp.y * 9277u + 26699u;
            h = (h ^ (h >> 15)) * 0x2c1b3c6du;
            h = (h ^ (h >> 12)) * 0x297a2d39u;
            h ^= h >> 15;
            r0.rgb += (float(h & 0xffffu) / 65535.0 - float(h >> 16) / 65535.0) * (0.5 / 255.0);
        }
    } else if (tFogOn) {
        r0.rgb = toDisplay(transFogLight(toLinear(r0.rgb), tFog, tFogIn));
    }
    fragColor = alphaRef.w > 0.5 ? vec4(1.0, 0.0, 0.0, 1.0) : r0;
    // The surface target: lit fragments hand the post pass what it may
    // darken, the fog's share excluded; pre-lit ones (sky, particles) nothing,
    // with their alpha, so smoke over a surface lowers that surface's share.
    float fogKeep = clamp(min(vFogTC * (1.0 + litHaze.x), 1.0), 0.0, 1.0);
    bool litFrag = vLitMode > 0.5 && vLitMode < 1.5;
    // A vehicle interior is drawn pre-lit: its fragments hand the occlusion
    // kSurfInteriorShare of their light (SurfaceLight.hpp kSurfaceInteriorShare).
    bool interiorPre = litSurface3.y > 0.5 && vLitMode > -1.5 && vLitMode < 0.5 && r0.a > 0.5;
    if (g_surfCover)
        fragSurf = vec4(0.0, g_surfAlbedo, 0.0, r0.a > 0.02 ? 1.0 : 0.0);
    else if (interiorPre)
        fragSurf = vec4(kSurfInteriorShare, sqrt(clamp(dot(toLinear(r0.rgb), kLuma), 0.0, 1.0)), 0.0, 0.5);
    else
        fragSurf = litFrag ? vec4(g_surfShare * fogKeep, g_surfAlbedo, g_surfSun * fogKeep, g_surfAoCode)
                           : vec4(0.0, 0.0, 0.0, r0.a);
    // [garagon haze] the kaiju glow's haze target: the glow a band draws (where the lit light is drawn toward
    // the glow, vGlowMul under 1), not the light it spills on his hide, before the frame's exposure, through the
    // fog; its depth carried by its brightness
    vec3 haze = vec3(0.0);
    if (vGlowOn > 0.0)
        haze = max(vGlowEmit + vGlowTop, vec3(0.0)) * (smoothstep(0.0, 0.5, 1.0 - dot(vGlowMul, kLuma)) * fogKeep);
    fragHaze = vec4(haze, max(haze.r, max(haze.g, haze.b)) / max(gl_FragCoord.w, 1e-6));
}
)";

static const char s_psNormalRemasterMain[] = R"(
// The decal batch (W4-1, EngineGL33_DecalBatch.cpp): one draw of consecutive
// decals reads each decal's own texture from its layer of this array (layer
// in vUV1.x) while decalLayerMode is 1; every other draw leaves it 0.
uniform sampler2DArray decalLayers;        // unit 16
#ifndef XP_ALPHA_MIPCOV
uniform float decalLayerMode; // (declared by the prelude's finishFragment under xp-foliage's XP_ALPHA_MIPCOV)
#endif
uniform sampler2D burnMap; // unit 21 (kBurnMapUnit): the fire spread's scorched ground (burnObject; read only while litBurnRect.w is 1)

void main() {
    vec4 t0 = decalLayerMode > 0.5 ? texture(decalLayers, vec3(vUV0, vUV1.x)) : texture(tex0, vUV0);
    vec4 r0;
    float ambientShare = 0.0;
    if (vLitMode > 1.5) {
        // The sky dome (the sky table and the lit clouds), over its pre-lit
        // classic colour.
        if (litXpClouds.x > 1.5) t0.rgb = litFogCap.rgb; // the cloud field: the painted sky's mean colour alone
        vec4 classic = vColor * t0;
        classic *= constColor;
        classic.rgb += vSpecColor.rgb;
        vec3 rgb = classic.rgb;
        if (litAtmo.x > 0.0) rgb = shadeSkyDome(t0, classic.rgb);
        else if (litXpClouds.x > 1.5) rgb = skyNightField(normalize(vWorldRel), rgb);
        else if (litSky.x > 0.0) rgb = litCloudsOverClassic(rgb, litCloudTermsDome(vUV0));
        r0 = vec4(rgb, classic.a);
    } else if (vLitMode > 0.5) {
        vec3 albedo = t0.rgb * constColor.rgb;
        // Charred objects (the fire spread): the draw's char class rides in
        // surfClass.w (0 never: men, vehicles, weapons, ground decals; 1 a
        // house, wall or rock; 2 a tree, bush or forest block), leaves are
        // the draws with a forced diffuse. Leaves scorch brown and burn away
        // over burnt-out ground (a bare trunk stays), trunks and branches
        // char, walls and rocks soot from the ground up. litBurnRect.w is 0
        // while the fire is off or nothing has burnt, and then nothing here
        // runs (a uniform branch). (followups) A burning wreck (3 and up) is
        // the next block's.
        if (litBurnRect.w > 0.5 && surfClass.w > 0.5 && surfClass.w < 2.5) {
            vec3 burnPos = vWorldRel + litCamPos.xyz;
            bool leaves = dot(litMatForced.rgb, kLuma) > 1e-4;
            vec3 nb = vNormalW * inversesqrt(max(dot(vNormalW, vNormalW), 1e-12));
            // A tree, a bush, a reed clump or an olive the fire came near
            // has its own fire (the plant table, burnPlantAt): its leaves and
            // bark follow it alone. The rest (a forest block, an object the
            // fire never reached) read the burn map.
            // The fragment's footprint (m), taken here where every fragment
            // of the draw is still running.
            float pixM = length(fwidth(vWorldRel));
            // The face the char's along-face coordinate runs on
            // (burnAlongFace), here too: the triangle's plane, turned to nb,
            // and the object's origin.
            vec3 faceN = cross(dFdx(vWorldRel), dFdy(vWorldRel));
            float faceL = dot(faceN, faceN);
            g_burnFaceN = faceL > 1e-24 ? faceN * (inversesqrt(faceL) * (dot(faceN, nb) < 0.0 ? -1.0 : 1.0)) : vec3(0.0);
            g_burnAnchor = vObjOrigin.w > 0.5 ? vec3(vObjOrigin.xz + litCamPos.xz, 1.0) : vec3(0.0);
            ivec2 plant = surfClass.w > 1.5 && vObjOrigin.w > 0.5
                              ? burnPlantAt(burnMap, vObjOrigin.xz + litCamPos.xz)
                              : ivec2(-1);
            if (plant.x >= 0) {
                vec3 origin = vObjOrigin.xyz + litCamPos.xyz;
                if (leaves) {
                    if (!plantLeaves(burnMap, plant, burnPos, origin, pixM, albedo)) discard;
                } else {
                    albedo = plantBark(burnMap, plant, albedo, burnPos, origin);
                }
            } else if (leaves) {
                // A tree's or a bush's crown scorches by the burn at its
                // foot as its trunk reads it (burnObjectAt), never split
                // along a texel edge of the map, and by the burn under each
                // leaf. Other objects' leaves, and draws without an origin,
                // read the burn under the fragment.
                // (fire round 5, the owner's "the foliage burned away when no
                // fire is touching it") The map is the ground's burn: a
                // surface fire under a crown (a stand's burning litter, or
                // burnt ground within kBurnObjectReach) never reached its
                // leaves, so here they never burn away (only a plant's own
                // fire, which knows whether it flared or torched, takes
                // them: plantLeaves above). They brown, and char black only
                // in the lower crown a surface fire's flames can reach
                // (kBurnLeafCharTop, browning only above kBurnLeafBrownTop).
                float bFrag = burnTexel(burnMap, (burnPos.xz - litBurnRect.xy) * litBurnRect.z);
                float bGone = surfClass.w > 1.5 && vObjOrigin.w > 0.5
                                  ? burnObjectAt(burnMap, vObjOrigin.xz + litCamPos.xz)
                                  : bFrag;
                float burn = max(bGone, bFrag);
                if (burn > 0.0) {
                    float above = burnPos.y - burnGroundY(burnMap, burnPos.xz, burnPos.y);
                    burn = min(burn, mix(1.0, kBurnLeafHighMax, smoothstep(kBurnLeafCharTop, kBurnLeafBrownTop, above)));
                    albedo = burnLeaves(albedo, burn, burnPos);
                }
            } else {
                float burn = burnObjectAt(burnMap, burnPos.xz);
                if (burn > 0.0) albedo = burnObject(burnMap, albedo, burn, burnPos, nb, surfClass.w > 1.5);
                // (buildings builder) a building the fire set alight has its
                // own look (burnBuilding): its soot climbing with its fire,
                // its burnt shell, what is left of a shed
                ivec2 bld = surfClass.w < 1.5 && vObjOrigin.w > 0.5
                                ? burnBuildingAt(burnMap, vObjOrigin.xz + litCamPos.xz)
                                : ivec2(-1);
                if (bld.x >= 0 && !burnBuilding(burnMap, bld, albedo, burnPos, nb)) discard;
            }
            // The flames' light on the object, fading out above
            // kFireLightHeight (leaves take it as a face turned sideways).
            float above = burnPos.y - burnGroundY(burnMap, burnPos.xz, burnPos.y);
            float lift = 1.0 - smoothstep(0.3 * kFireLightHeight, kFireLightHeight, above);
            if (lift > 0.0) burnFireLight(burnMap, burnPos.xz, leaves ? 0.0 : nb.y, lift);
        }
        // (followups) A wreck the fire burns (surfClass.w 3 and up, its char
        // and its shell's glow packed after it): its paint, glass, canvas and
        // tyres burn as its fire goes, its hot shell glows by night
        // (burnWreck). It takes no ground halo (burnFireLight): the halo at
        // its own flames' foot lit the whole body flat orange; the fire's
        // point lights light it, as before.
        if (litBurnRect.w > 0.5 && surfClass.w > 2.5) {
            vec3 burnPos = vWorldRel + litCamPos.xyz;
            vec3 nb = vNormalW * inversesqrt(max(dot(vNormalW, vNormalW), 1e-12));
            float originY = vObjOrigin.w > 0.5 ? vObjOrigin.y + litCamPos.y : burnPos.y;
            bool leaves = dot(litMatForced.rgb, kLuma) > 1e-4;
            if (!burnWreck(burnMap, surfClass.w, surfClass.x, albedo, burnPos, nb, originY, leaves)) discard;
        }
        // Relief and cavities (the surfaces switch): the texture's luminance as
        // a height, by the draw's surface class, fading out by 60 m; leaves,
        // glass and rubber take none.
        float reliefK = surfaceClassRelief(surfClass.x) * litSurface2.x;
        float cavityK = surfaceClassCavity(surfClass.x) * litSurface3.x;
        if (litSurface.x > 0.5 && (reliefK > 0.0 || cavityK > 0.0) && dot(litMatForced.rgb, kLuma) <= 1e-4) {
            vec2 d0x = dFdx(vUV0);
            vec2 d0y = dFdy(vUV0);
            vec3 sx = dFdx(vWorldRel);
            vec3 sy = dFdy(vWorldRel);
            float fadeR = 1.0 - smoothstep(25.0, 60.0, length(vWorldRel));
            if (fadeR > 0.0 && dot(vNormalW, vNormalW) > 0.25) {
                vec2 dB = surfaceReliefDelta(tex0, vUV0, d0x, d0y, false) *
                          (dot(constColor.rgb, vec3(0.3333)) * reliefK * fadeR);
                if (reliefK > 0.0)
                    g_surfBumpN = surfaceBumpNormal(vNormalW * inversesqrt(dot(vNormalW, vNormalW)), sx, sy, dB);
                if (cavityK > 0.0)
                    g_surfCavity = surfaceCavity(tex0, vUV0, d0x, d0y, false) *
                                   (dot(constColor.rgb, vec3(0.3333)) * cavityK * fadeR);
            }
        }
        r0.rgb = shadeRemastered(albedo, false, ambientShare);
        r0.a = vColor.a * t0.a * constColor.a;
    } else {
        r0 = vColor * t0;
        r0 *= constColor;
        r0.rgb += vSpecColor.rgb;
        // The sky clouds lit from their sun side (litClouds).
        if (vLitMode < -1.5) r0.rgb = litCloudsOverClassic(r0.rgb, litCloudTermsSheet(t0.a));
        // The sun disk behind a dome cloud (skyCloudShadows): its colour and
        // its coverage both, so it fades into the cloud whatever its blending
        // (a dimmed colour alone drew a dark disk over the sky).
        if (litSkyFwd.w > 2.5 && litXpClouds.x > 1.5)
            r0.a *= litSkyFwd.w < 3.5 && litCamera.x < 0.5 ? xpCloudsToward(skySunDir()).a : 1.0; // (finishFragment has the rest)
        else if (litSkyFwd.w > 2.5 && litXpClouds.x > 0.5)
            r0 *= xpCloudsToward(skySunDir()).a;
        else if (litSkyFwd.w > 2.5 && litSky.y > 0.5)
            r0 *= mix(1.0, kSkySunBehindCloud, skyShadowCoverToward(skySunDir()));
    }
    finishFragment(r0, ambientShare, true);
}
)";

// The terrain main (PSDetail: the land and, until the sea gets its own shader,
// the sea). Terrain detail (the C++ mirror of this math and its constants is Graphics/Remaster/TerrainDetail.hpp):
// every terrain square is one 128 px texture over 50 m, so from about 10 m to 150 m a texel covers 5 to 15 pixels and
// the slope is a bilinear smear. The land takes three luminance-only layers, each relative to the local mean, so hue
// and average brightness stay as authored:
//   - self-detail: the luminance high-pass of the square's own texture, zoomed
//     kTdZoom times and read near the fragment (grass from grass, rock from
//     rock), in cells of kTdCellTexels texels, each cell's patch rotated by
//     its own random angle; the four cells around the fragment are blended
//     keeping the grain's variance, then softly limited at +-kTdLimit. The
//     zoomed sample takes the zoomed derivatives, so it mip-maps away by itself
//     once the base texture is no longer magnified. Near the eye, where the
//     zoomed patch is itself magnified into soft blobs, it fades in with the
//     patch's mip level (kTdNearFromLod to kTdNearToLod) and leaves the
//     authored detail texture alone;
//   - detail kept: the detail texture's deviation from its mean, scaled up as
//     its mips average it out (at most kTdKeptCap);
//   - anti-tiling: a rotated, rescaled second detail sample mixed in where the
//     detail texture is minified.
// litDetail.xyz is zero while the switch or its gate is off, and litDetail.w
// is zero for the sea: then this is the stock terrain main. Nothing is
// evaluated beyond kTdMaxDistance (the frame gate's "terrain within 300 m").
static const char s_psDetailRemasterMain[] = R"(
uniform sampler2D tex1;
uniform sampler2D burnMap; // unit 21 (kBurnMapUnit): the fire spread's scorched ground (burnAt; read only while litBurnRect.w is 1)

// Terrain detail constants (Graphics/Remaster/TerrainDetail.hpp holds the same).
const float kTdZoom = 6.0;
const float kTdCellTexels = 2.0;
const float kTdJitterTexels = 6.0;
const float kTdLimit = 0.4;
const float kTdMinLocalMean = 0.04;
const float kTdFadeStart = 220.0;
const float kTdMaxDistance = 300.0;
const float kTdKeptCap = 2.0;
const float kTdKeptFadeStart = 150.0;
const float kTdNearFromLod = -3.5;
const float kTdNearToLod = -2.5;
const float kTdMaxAniso = 16.0;

float tdLum(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }

// The mip level the GPU picks (kTdMaxAniso anisotropy) for uv derivatives dx,
// dy on a texture of size ts.
float tdLod(vec2 dx, vec2 dy, vec2 ts) {
    float l1 = length(dx * ts);
    float l2 = length(dy * ts);
    float pmax = max(l1, l2);
    float pmin = max(min(l1, l2), 1e-6);
    return log2(max(pmax / min(kTdMaxAniso, pmax / pmin), 1e-6));
}

// Two values in [0, 1) from a cell index (Hoskins' hash22).
vec2 tdHash2(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.xx + p3.yz) * p3.zy);
}

// Self-detail at base uv `uv` (texture size ts, uv derivatives dx, dy): the
// variance-preserving blend of the four cells' relative luminance high-pass,
// zero mean, about -1..1.
float tdSelfDetail(vec2 uv, vec2 ts, vec2 dx, vec2 dy) {
    vec2 p = uv * ts; // base texel space
    vec2 g = p / kTdCellTexels - 0.5;
    vec2 i0 = floor(g);
    vec2 f = g - i0;
    vec2 gx = dx * kTdZoom;
    vec2 gy = dy * kTdZoom;
    float lpLod = log2(kTdZoom);
    float acc = 0.0;
    float w2 = 0.0;
    for (int k = 0; k < 4; ++k) {
        vec2 o = vec2(float(k & 1), float(k >> 1));
        vec2 cell = i0 + o;
        vec2 c = (cell + 0.5) * kTdCellTexels;
        vec2 jit = (tdHash2(cell + kTdZoom) - 0.5) * kTdJitterTexels;
        float a = 6.2831853 * tdHash2(cell + 17.0 + kTdZoom).x;
        mat2 R = mat2(cos(a), sin(a), -sin(a), cos(a));
        vec2 q = (c + R * ((p - c) * kTdZoom) + jit) / ts;
        float hf = tdLum(textureGrad(tex0, q, R * gx, R * gy).rgb);
        float lp = tdLum(textureLod(tex0, q, lpLod).rgb);
        vec2 ww = mix(1.0 - f, f, o);
        float w = ww.x * ww.y;
        acc += w * (hf - lp) / max(lp, kTdMinLocalMean);
        w2 += w * w;
    }
    return acc * inversesqrt(max(w2, 1e-4));
}

void main() {
    vec4 t0 = texture(tex0, vUV0);
    vec4 t1 = texture(tex1, vUV1);
    vec4 r0;
    float ambientShare = 0.0;
    if (vLitMode > 0.5 && vLitMode < 1.5) {
        // Detail modulation stays in display space, as in the classic shader,
        // so the terrain keeps its authored micro-contrast.
        float detail = t1.a * 2.0;
        float selfMod = 1.0;
        if (litDetail.w > 0.5 && (litDetail.x > 0.0 || litDetail.y > 0.0 || litDetail.z > 0.0)) {
            // Derivatives before the distance branch (non-uniform control flow).
            vec2 d0x = dFdx(vUV0);
            vec2 d0y = dFdy(vUV0);
            vec2 d1x = dFdx(vUV1);
            vec2 d1y = dFdy(vUV1);
            float dist = length(vWorldRel);
            if (dist < kTdMaxDistance) {
                float fade = 1.0 - smoothstep(kTdFadeStart, kTdMaxDistance, dist);
                vec2 ts0 = vec2(textureSize(tex0, 0));
                float selfW = litDetail.x * fade *
                             smoothstep(kTdNearFromLod, kTdNearToLod, tdLod(d0x, d0y, ts0) + log2(kTdZoom));
                if (selfW > 0.0) {
                    float m = selfW * tdSelfDetail(vUV0, ts0, d0x, d0y);
                    selfMod = 1.0 + m * inversesqrt(1.0 + m * m / (kTdLimit * kTdLimit));
                }
                float lod1 = tdLod(d1x, d1y, vec2(textureSize(tex1, 0)));
                float dMean = textureLod(tex1, vUV1, 16.0).a * 2.0; // the 1x1 mip: the texture's mean
                float dev = detail - dMean;
                float antiTile = litDetail.z * clamp(lod1, 0.0, 1.0) * fade;
                if (antiTile > 0.0) {
                    mat2 M = mat2(0.6, -0.8, 0.8, 0.6) * 0.87;
                    float dB = textureGrad(tex1, M * vUV1 + vec2(0.31, 0.57), M * d1x, M * d1y).a * 2.0 - dMean;
                    dev = mix(dev, (dev + dB) * 0.70710678, antiTile);
                }
                if (litDetail.y > 0.0) {
                    float boost = clamp(exp2(lod1 * 0.5 * litDetail.y), 1.0, kTdKeptCap);
                    dev *= mix(boost, 1.0, smoothstep(kTdKeptFadeStart, kTdMaxDistance, dist));
                }
                detail = max(dMean + dev, 0.0);
            }
        }
        vec3 albedo = t0.rgb * constColor.rgb * (detail * selfMod);
        // The land takes the rain (puddles, the grass share from the ground
        // field); the sea on this program does not.
        g_wetDraw = litDetail.w > 0.5 ? 1 : 3;
        // Relief (the surfaces switch): the detail texture's grain as a height
        // (its alpha, times the square's luminance, as the albedo takes it),
        // read from the texture around the fragment, fading out by 80 m.
        if (litSurface.x > 0.5 && (litSurface2.x > 0.0 || litSurface3.x > 0.0) && litDetail.w > 0.5) {
            vec2 r1x = dFdx(vUV1);
            vec2 r1y = dFdy(vUV1);
            vec3 sx = dFdx(vWorldRel);
            vec3 sy = dFdy(vWorldRel);
            float fadeR = 1.0 - smoothstep(30.0, 80.0, length(vWorldRel));
            if (fadeR > 0.0) {
                float base = dot(t0.rgb * constColor.rgb, kLuma) * 2.0;
                vec2 dB = surfaceReliefDelta(tex1, vUV1, r1x, r1y, true) *
                          (base * kSurfReliefHeight * litSurface2.x * fadeR);
                if (litSurface2.x > 0.0)
                    g_surfBumpN =
                        surfaceBumpNormal(vNormalW * inversesqrt(max(dot(vNormalW, vNormalW), 1e-12)), sx, sy, dB);
                // The grain's pits below its local mean lose sun and sky
                // (stones and ruts keep a micro-shadow under a high sun).
                g_surfCavity = surfaceCavity(tex1, vUV1, r1x, r1y, true) * (base * litSurface3.x * fadeR);
            }
            // ... and the square's own texture at a metre's scale (its texel
            // against the mean of about 11 texels around it: up close the
            // texture is magnified and a footprint-relative mean would be the
            // texel itself, so the mips are at least 0.5 and 3.5, and the
            // pixel's own footprint beyond that, or the far texels alias and
            // shimmer under the TAA jitter): ruts, tracks and stony patches,
            // fading out from 60 to 200 m.
            float fadeB = 1.0 - smoothstep(60.0, 200.0, length(vWorldRel));
            if (litSurface3.x > 0.0 && fadeB > 0.0) {
                vec2 ts0 = vec2(textureSize(tex0, 0));
                vec2 b0x = dFdx(vUV0) * ts0;
                vec2 b0y = dFdy(vUV0) * ts0;
                float lodB = max(0.5 * log2(max(max(dot(b0x, b0x), dot(b0y, b0y)), 1e-8)), 0.0);
                float bm = dot(textureLod(tex0, vUV0, max(lodB + 3.0, 3.5)).rgb, kLuma);
                float bf = dot(textureLod(tex0, vUV0, max(lodB, 0.5)).rgb, kLuma);
                // Held to a few percent of light: deeper, the texture's
                // metre-wide dark patches (colour, not pits) read as wet stains
                // at noon).
                g_surfCavity += clamp((bf - bm) * (kSurfBaseCavity * litSurface3.x * fadeB), -0.035, 0.03);
            }
        }
        // Scorched ground (the fire spread): the land burnt by a grass fire
        // turns to ash. litBurnRect.w is 0 while the fire is off or nothing
        // has burnt, and then nothing here runs (a uniform branch).
        if (litBurnRect.w > 0.5 && litDetail.w > 0.5) {
            vec2 burnXZ = vWorldRel.xz + litCamPos.xz;
            float burn = burnAt(burnMap, burnXZ);
            if (burn > 0.0) {
                albedo = burnGround(albedo, burn, burnXZ);
                // Embers in the ash of a cell still flaming.
                burnEmbers(burnMap, burnXZ);
            }
            // The flames' light on the land round them.
            burnFireLight(burnMap, burnXZ, vNormalW.y * inversesqrt(max(dot(vNormalW, vNormalW), 1e-12)), 1.0);
        }
        // Shore water's wet sand (litWater2): the land darkens below
        // the swash line, with a ragged edge.
        float shoreDark = 1.0;
        if (litWater2.x > 0.5 && litDetail.w > 0.5 && (int(litWater2.x + 0.5) & 4) != 0) {
            vec3 posW = vWorldRel + litCamPos.xyz;
            float ragged = 0.35 * (puddleNoise(posW.xz * 0.35) - 0.5);
            float wet = 1.0 - smoothstep(0.0, 0.45, posW.y - litWater2.w + ragged);
            shoreDark = mix(1.0, 0.7, wet);
        }
        // The surf's run-up (surfSwash): each wave's sheet of water runs up
        // the sand and slides back, foaming at its edge and leaving lace, the
        // sand it wetted drying over a few seconds. Not while the shore
        // ribbons draw the waves (litWater2.x 16, the Surf option at Ribbons).
        if (litWater2.x > 0.5 && (int(litWater2.x + 0.5) & 18) == 2) {
            vec3 posW = vWorldRel + litCamPos.xyz;
            float e = posW.y - litWater2.z;
            if (e > -0.3 && e < 0.9) {
                vec2 grad = surfFloorGrad(posW.xz);
                float slope = max(length(grad), 0.004);
                float x = e / slope;
                if (x < kSwashMax * 1.45) {
                    float reach, prevReach;
                    vec2 shore = posW.xz - grad * (x / slope); // the waterline point below
                    float tau = surfTime(shore, litWater2.y, reach, prevReach);
                    float fine = 1.0 - smoothstep(40.0, 120.0, length(vWorldRel));
                    float lace = puddleNoise(posW.xz * 1.3 + 17.0) * 0.6 + mix(0.5, puddleNoise(posW.xz * 4.1), fine) * 0.4;
                    vec3 sw = surfSwash(x, tau, reach, prevReach, slope, lace);
                    shoreDark = min(shoreDark, mix(1.0, 0.62, max(sw.x, sw.z)));
                    albedo = mix(albedo * shoreDark, vec3(kSurfFoamAlbedo), sw.y * 0.85);
                    shoreDark = 1.0;
                }
            }
        }
        albedo *= shoreDark;
        r0.rgb = shadeRemastered(albedo, true, ambientShare);
        r0.a = vColor.a * t0.a * constColor.a;
    } else {
        r0 = vColor * t0;
        r0 *= constColor;
        r0.rgb *= t1.a * 2.0;
        r0 += vSpecColor;
    }
    finishFragment(r0, ambientShare, true);
}
)";

static const char s_psGrassRemasterMain[] = R"(
uniform sampler2D tex1;
uniform sampler2D burnMap; // unit 21 (kBurnMapUnit): the fire spread's scorched ground (burnAt; read only while litBurnRect.w is 1)

// Near ground cover (the Graphics page's Ground Cover option;
// Landscape::DrawRect). No CWA data set ships the grass texture, so the blades
// are procedural: one candidate blade per cell of 1 / kGrassCells metres, its
// height, lean and presence hashed from the cell (world-anchored, so the field
// does not swim with the camera), a tapered disc in any horizontal cut.
// While psC5.x is set, the land within psC5.y metres is drawn once more,
// raised by the blades' height (psC6.a metres), and each fragment walks its
// view ray down through the blade layer to the ground, front to back, so the
// blades are continuous at any view angle and the land is shaded once per
// pixel. They fade out from kGrassFadeFrom of that distance.
// Where they grow: where the ground field reads as vegetation (the wet
// weather's land class) and no building stands near (the field's alpha:
// TerrainHorizonMap::groundBuilt), so a town's squares and yards stay bare
// whatever their ground's colour. Roads are drawn after and cover the blades.
// Where a cell is smaller than a pixel, the march takes the blades' mean cover
// instead of the cut (no sparkle), and only kGrassVeil of it: unresolved
// blades would only hide the land's own grain under a smear. Blades take the
// land's own colour (its square's texture), darker at the root and lighter at
// the tip, lit as the land.
const float kGrassCells = 45.0;     // candidate blades per metre along x and z
const float kGrassRadius = 0.16;    // blade half width at the root (cells)
const float kGrassJitter = 0.30;    // root offset from the cell centre (cells)
const float kGrassLean = 0.90;      // tip offset from the root (cells), growing with the height squared
const float kGrassMinHeight = 0.30; // shortest blade (share of the full height)
const float kGrassDensity = 0.90;   // share of cells with a blade on full grass
const float kGrassRoot = 0.80;      // albedo scale at the root ...
const float kGrassTip = 1.15;       // ... and at the tip
const float kGrassFadeFrom = 0.40;  // share of the end distance where the fade starts
const float kGrassVeil = 0.35;      // cover kept where the blades are under a pixel (the land's grain shows)
const float kGrassTaper = 0.8;      // blade width falls as (1 - height share)^kGrassTaper
const int kGrassMaxSteps = 40;      // march: samples per ray at most

vec4 grassHash4(vec2 c) {
    vec4 p4 = fract(vec4(c.xyxy) * vec4(0.1031, 0.1030, 0.0973, 0.1099));
    p4 += dot(p4, p4.wzxy + 33.33);
    return fract((p4.xxyz + p4.yzzw) * p4.zywx);
}

// The blades' cut at height share h through point p (cells), edges
// antialiased over aa cells; `tip` the covering blade's height share of its
// own length and `shade` its brightness (for the colour).
float grassCut(vec2 p, float h, float aa, float veg, out float tip, out float shade) {
    vec2 i0 = floor(p - 0.5);
    float cover = 0.0;
    tip = h;
    shade = 1.0;
    for (int k = 0; k < 4; ++k) {
        vec2 cell = i0 + vec2(float(k & 1), float(k >> 1));
        vec4 r = grassHash4(cell);
        if (r.w > veg * kGrassDensity) continue;
        float hb = mix(kGrassMinHeight, 1.0, r.z);
        if (h >= hb) continue;
        float s = h / hb;
        float a = 6.2831853 * r.x;
        vec2 root = cell + 0.5 + (r.xy - 0.5) * (2.0 * kGrassJitter);
        vec2 c = root + vec2(cos(a), sin(a)) * (kGrassLean * s * s);
        float rad = kGrassRadius * pow(1.0 - s, kGrassTaper);
        float m = 1.0 - smoothstep(rad - aa, rad + aa, length(p - c));
        if (m > cover) {
            tip = s;
            shade = 0.85 + 0.3 * r.y;
        }
        cover = 1.0 - (1.0 - cover) * (1.0 - m);
    }
    return cover;
}

// The blades at height share h on average (hb uniform above
// kGrassMinHeight): x the blades per cell taller than h, y their mean radius
// (cells), z their mean height share of their own length.
vec3 grassMean(float h, float veg) {
    float pTall = clamp((1.0 - h) / (1.0 - kGrassMinHeight), 0.0, 1.0);
    float hbMean = 0.5 * (max(h, kGrassMinHeight) + 1.0);
    float s = clamp(h / hbMean, 0.0, 1.0);
    return vec3(veg * kGrassDensity * pTall, kGrassRadius * pow(1.0 - s, kGrassTaper), s);
}

float grassColour(float tip, float shade) { return mix(kGrassRoot, kGrassTip, tip) * shade; }

// The march from the raised land's point posW (m) along the view ray
// rd over the ground's normal n, blades H metres tall: x the albedo scale of
// what the ray met, y its cover.
vec2 grassMarch(vec3 posW, vec3 rd, vec3 n, float H, float foot, float veg) {
    float dn = dot(rd, n);
    if (dn > -1e-4 || n.y < 0.2) return vec2(1.0, 0.0);
    // Height above the ground along the ray: H + t * dn / n.y.
    float tEnd = H * n.y / -dn;
    vec2 dxz = rd.xz * kGrassCells;
    float lenCells = length(dxz) * tEnd;
    float w = smoothstep(0.35, 1.0, foot);
    int steps = int(clamp(ceil(lenCells / mix(0.35, 1.5, w)), 3.0, float(kGrassMaxSteps)));
    float dt = tEnd / float(steps);
    float dCells = lenCells / float(steps);
    float aa = max(0.75 * foot, 0.02);
    vec2 p0 = posW.xz * kGrassCells;
    float T = 1.0;
    float acc = 0.0;
    for (int i = 0; i < kGrassMaxSteps; ++i) {
        if (i >= steps || T < 0.02) break;
        float t = (float(i) + 0.5) * dt;
        float h = 1.0 + t * dn / (n.y * H);
        float tip;
        float shade;
        float cut = grassCut(p0 + dxz * t, h, aa, veg, tip, shade);
        vec3 mean = grassMean(h, veg);
        // A ray crossing dCells meets mean.x * 2r * dCells blades on average.
        float meanCover = 1.0 - exp(-mean.x * 2.0 * mean.y * dCells);
        float m = mix(cut, meanCover, w);
        acc += T * m * mix(grassColour(tip, shade), grassColour(mean.z, 1.0), w);
        T *= 1.0 - m;
    }
    float cover = 1.0 - T;
    return vec2(cover > 1e-4 ? acc / cover : 1.0, cover);
}

void main() {
    vec4 t0 = texture(tex0, vUV0);
    vec4 t1 = texture(tex1, vUV1);
    if (psC5.x > 0.5) {
        vec3 posW = vWorldRel + litCamPos.xyz;
        vec2 p = posW.xz * kGrassCells;
        // Derivatives before any discard (they need the whole quad).
        vec2 fw = fwidth(p);
        float foot = max(fw.x, fw.y);
        vec3 baseC = textureLod(tex0, vUV0, 3.0).rgb;
        if (vFogTC < 0.0) discard;
        float dist = length(vWorldRel);
        float fade = 1.0 - smoothstep(psC5.y * kGrassFadeFrom, psC5.y, dist);
        if (fade <= 0.0 || !(vLitMode > 0.5 && vLitMode < 1.5)) discard;
        vec4 field = groundFieldAt(posW.xz);
        // The field's alpha: 1 on open land down to 0.75 where buildings
        // stand near (0 without a field: no class, so no town to keep bare).
        float open = field.a > 0.5 ? smoothstep(0.75, 1.0, field.a) : 1.0;
        float veg =
            (field.a > 0.5 ? wetVegetation(field.rgb) : 1.0) * mix(0.4, 1.0, wetVegetation(baseC)) * open;
        if (veg <= 0.01) discard;
        // Scorched ground (the fire spread), the same rule as the classic
        // clutter below: burnt blades are gone, singed ones darken, and the
        // flames light them. Nothing runs while litBurnRect.w is 0.
        float burn = 0.0;
        if (litBurnRect.w > 0.5) {
            burn = burnAt(burnMap, posW.xz);
            if (burn > kBurnGrassGone) discard;
        }
        vec3 n = vNormalW * inversesqrt(max(dot(vNormalW, vNormalW), 1e-12));
        vec2 g = grassMarch(posW, vWorldRel / max(dist, 1e-4), n, psC6.a, foot, veg);
        float alpha = g.y * fade * mix(1.0, kGrassVeil, smoothstep(0.35, 1.0, foot));
        if (alpha < 0.004) discard;
        g_wetDraw = 2; // grass clutter: wet blades, no puddles
        vec3 albedo = t0.rgb * constColor.rgb * g.x;
        if (litBurnRect.w > 0.5) {
            if (burn > 0.0) albedo = burnGrass(clamp(albedo, 0.0, 1.0), burn);
            burnFireLight(burnMap, posW.xz, 1.0, 1.0);
        }
        float ambientShare = 0.0;
        vec4 r0;
        r0.rgb = shadeRemastered(clamp(albedo, 0.0, 1.0), true, ambientShare);
        r0.a = alpha;
        finishFragment(r0, ambientShare, true);
        return;
    }
    if (vFogTC < 0.0) discard;
    vec4 r0;
    float ambientShare = 0.0;
    r0.a = clamp((psC5.a * 2.0 - 1.0) + t1.a, 0.0, 1.0);
    if (vLitMode > 0.5 && vLitMode < 1.5) {
        g_wetDraw = 2; // grass clutter: wet blades, no puddles
        vec3 albedo = clamp(t0.rgb * t1.rgb * 2.0, 0.0, 1.0);
        // Scorched ground (the fire spread): burnt grass is gone, singed
        // grass at the fire's edge darkens. litBurnRect.w is 0 while the fire
        // is off or nothing has burnt, and then nothing here runs.
        if (litBurnRect.w > 0.5) {
            vec2 burnXZ = vWorldRel.xz + litCamPos.xz;
            float burn = burnAt(burnMap, burnXZ);
            if (burn > kBurnGrassGone) discard;
            if (burn > 0.0) albedo = burnGrass(albedo, burn);
            // The flames' light on the blades round them (they shade as the
            // land does, up-facing).
            burnFireLight(burnMap, burnXZ, 1.0, 1.0);
        }
        r0.rgb = shadeRemastered(albedo, true, ambientShare);
    } else {
        r0.rgb = clamp(vColor.rgb * t0.rgb * t1.rgb * 2.0, 0.0, 1.0);
    }
    r0.a = clamp(psC6.a * r0.a * 2.0, 0.0, 1.0);
    finishFragment(r0, ambientShare, false);
}
)";

static const char s_psWaterRemasterMain[] = R"(
uniform sampler2D tex1;
// The sea (feature switch seaWaves, Graphics/Remaster/SeaWaves.hpp). The
// landscape's sea faces come here in Remastered with the switch on (the
// backend routes them between Engine::BeginSea and EndSea); off, they stay on
// the detail program. tex0 is the sea texture's animation frame (one repeat per
// 50 m), seaNext the frame it cross-fades into (litWater0.y of it) and tex1
// the specular detail texture (data/specular_dx.paa), whose alpha is a ripple
// pattern (32 repeats per 50 m through the detail texgen).
//
// The texture's brightness is taken as the wave height. Three layers (the
// texture, a swell copy at 0.27x frequency rotated 37 degrees, the ripples)
// give the wave normal. The texture-to-world mapping is solved per pixel from
// screen derivatives (exact on the flat sea, so no tangents are needed), and
// the finite-difference step follows the pixel footprint, so the gradient is
// filtered by the same mips as the colour. The sea is its lit texture under
// the sky reflected by Fresnel on that normal: a low mean share, so it never
// turns into a pale mirror, and the part of the Fresnel term that comes from
// the waves at full weight, so a facet tilted away from the viewer shows sky
// and one tilted toward shows water. The sun lays a broad lobe and a tight
// sparkle on the waves (the sparkle widens with the footprint, so distant
// glitter turns into sheen instead of aliasing), and the material's own broad
// lobe keeps the original's sheen in the original sun's hue (litWater1.rgb).
uniform sampler2D seaNext; // unit 11: the animation frame tex0 cross-fades into

const float kSeaWaveK = 0.8;          // metres of height per unit of texture luminance
const float kSeaSwellK = 1.2;         // the swell layer
const float kSeaRippleK = 0.004;      // the ripple layer
const float kSeaFrameRho = 0.75;      // gradient correlation of consecutive frames (SeaWaves.hpp)
const float kSeaSkyVar = 1.0;         // weight of the wave-driven part of the Fresnel term
const float kSeaBroadPow = 32.0;      // the sun path
const float kSeaBroadW = 2.5;
const float kSeaTightPow = 1500.0;    // the sparkle
const float kSeaTightW = 1.0;
const float kSeaFadeStart = 400.0;    // m: the waves fade from here ...
const float kSeaFadeEnd = 3000.0;     // ... to here,
const float kSeaFadeFloor = 0.35;     // ... down to this share
const float kSeaAnisoFloor = 0.3;     // wave share kept where the footprint exceeds the 16:1 filter
const float kSeaFarSkyStart = 1000.0; // m: the mean sky share fades from here ...
const float kSeaFarSkyEnd = 3000.0;   // ... to here,
const float kSeaFarSkyFloor = 0.5;    // ... down to this share: the far sea keeps its own colour

vec4 seaTex(vec2 uv) {
    vec4 a = texture(tex0, uv);
    return litWater0.y > 0.0 ? mix(a, texture(seaNext, uv), litWater0.y) : a;
}

float seaLum(vec2 uv) { return dot(seaTex(uv).rgb, kLuma); }

// World gradients of the two texture coordinates on the horizontal sea plane,
// gU = (du/dX, du/dZ), solved from the screen derivatives.
void seaUvGradients(vec2 uv, out vec2 gU, out vec2 gV) {
    vec2 dPx = dFdx(vWorldRel.xz), dPy = dFdy(vWorldRel.xz);
    vec2 dUx = dFdx(uv), dUy = dFdy(uv);
    float det = dPx.x * dPy.y - dPx.y * dPy.x;
    float id = abs(det) > 1e-12 ? 1.0 / det : 0.0;
    gU = vec2(dUx.x * dPy.y - dUy.x * dPx.y, dUy.x * dPx.x - dUx.x * dPy.x) * id;
    gV = vec2(dUx.y * dPy.y - dUy.y * dPx.y, dUy.y * dPx.x - dUx.y * dPy.x) * id;
}

// Finite-difference step in texture space, matched to what the anisotropic
// filter keeps.
float seaUvStep(vec2 uv, float texel) {
    float a = length(dFdx(uv)), b = length(dFdy(uv));
    return max(texel, max(min(a, b), max(a, b) / 16.0));
}

// World-space height gradient (metres per metre per unit of height) of the sea
// texture at uv, whose height there is h0.
vec2 seaGrad(vec2 uv, float h0, vec2 gU, vec2 gV, float e) {
    float hu = seaLum(uv + vec2(e, 0.0));
    float hv = seaLum(uv + vec2(0.0, e));
    return ((hu - h0) * gU + (hv - h0) * gV) / e;
}

// The same for the ripple pattern (tex1's alpha).
vec2 seaRippleGrad(vec2 uv, float h0, vec2 gU, vec2 gV, float e) {
    float hu = texture(tex1, uv + vec2(e, 0.0)).a;
    float hv = texture(tex1, uv + vec2(0.0, e)).a;
    return ((hu - h0) * gU + (hv - h0) * gV) / e;
}

// The sea's lit body under its flat normal: shadeRemastered without the gloss
// and the foliage branch, as linear radiance after exposure, with the sky
// light's share and the sun's visibility. The physical lamps and low beams
// (nightLights) leave localLights' classic sum, so the body adds them as
// shadeRemastered does: their linear light and their gleam on the material.
vec3 seaBody(vec3 albedo, out float ambientShare, out float sunVis) {
    vec3 n = vNormalW * inversesqrt(max(dot(vNormalW, vNormalW), 1e-12));
    vec3 posAbs = vWorldRel + litCamPos.xyz;
    float sunOn = litSunDir.w;
    float nl = max(dot(n, litSunDir.xyz), 0.0);
    float skyVisibility;
    // The sea casts nothing into the map and is no leaf: no offset, no lift.
    sunVis = shadowMapVisibility(n, nl, 0.0, 0.0) * terrainSunVisibility(posAbs, skyVisibility) *
             cloudSunVisibility(posAbs) * plumeSunVisibility(posAbs);
    g_sunVisibility = sunVis;
    vec3 kd = litMatDiffuse.rgb;
    vec3 ka = litMatAmbient.rgb;
    vec3 direct = litSun.rgb * (kd * nl + litMatForced.rgb) * (sunVis * sunOn);
    vec3 ambient = ka * skyIrradiance(n) * (skyVisibility * sunOn);
    vec3 moon = kd * litMoon.rgb * (max(dot(n, litMoonDir.xyz), 0.0) * sunOn);
    g_lightView = -vWorldRel * inversesqrt(max(dot(vWorldRel, vWorldRel), 1e-12));
    vec3 local = toLinear(min(localLights(n, kd, ka) * litGround.w, vec3(1.0))) + g_physicalLocal * litGround.w;
    vec3 emissive = toLinear(min(litMatEmissive.rgb, vec3(1.5)));
    vec3 a = toLinear(albedo);
    float exposure = litZenith.w;
    vec3 radiance = (a * (direct + ambient + moon + local + emissive) + g_physicalSpec * litGround.w) * exposure;
    ambientShare = clamp(dot(a * ambient * exposure, kLuma) / max(dot(radiance, kLuma), 1e-5), 0.0, 1.0);
    return radiance;
}

// ---- Shore water (litWater2, EngineGL33_Sea.cpp; first POSEIDON_XP_WATER): the shore.
// The water's depth comes from the terrain height map read on the landscape's
// own triangles (each grid square split along its (x+1, z)-(x, z+1) diagonal,
// LandscapeRender.cpp), so it is 0 exactly where the drawn ground meets the
// drawn sea and the shore effects hug the visible waterline.
const vec3 kXpSigma = vec3(0.75, 0.30, 0.24); // turbid coastal water's absorption (1/m), red first
const float kXpShallowMax = 8.0;     // m: deeper, the floor is gone (under 3% of it is left)
const float kXpBedWet = 0.62;        // the floor's colour, wet and under water
const vec3 kXpSand = vec3(0.62, 0.55, 0.42); // the floor without a ground field (display)
const float kXpCalm = 0.35;          // wave relief kept at the waterline
const float kXpCalmDepth = 1.2;      // m: full waves from here
const float kXpFoamAlbedo = 0.82;
const float kXpFoamMax = 0.85;
// The surf at a low sun and from afar (SHORE-FOAM, 2026-11-13). The first cut
// lost its surf at sunset and dawn: a low sun means a low tide (up to 5 m,
// Landscape::Simulate), so the waterline sits lower on the beach, where it is
// steeper, and a surf measured in depth alone shrank to a thread; the foam
// was lit like the flat sea (the sun's cosine on a level surface), so it took
// less light than the sloping sand beside it; and it faded out from 250 m.
// Now the waterline's fringe is measured in a depth that never grows faster
// than a beach of kXpSurfSlope would make it (beaches gentler than that are
// as before; the foam lines keep the true depth), foam is a heap of bubbles
// that takes the low sun by a cosine wrapped past the level surface's, and the
// surf stays to 2.5 km as a line at least kXpFringePx wide. A high sun on a
// gentle beach is as before.
const float kXpSurfSlope = 0.04;     // the fringe's depth grows at most this many metres per metre inshore of it
const float kXpFoamWrap = 1.0;       // the foam's sun: (cos + wrap) / (1 + wrap) instead of cos
const float kXpFringePx = 1.5;       // pixels: the waterline fringe's least width, in the depth it spans
const float kXpFoamFadeStart = 600.0; // m
const float kXpFoamFadeEnd = 2500.0;
const float kXpMaskFloor = 0.6;      // sky weight kept by a facet whose mirror ray is well below the horizon
const float kXpMaskSpan = 0.08;      // the ray's height below the horizon over which the sky goes

// The ground's height under world xz on the landscape's triangles; -1e4 off the map.
float xpFloorHeight(vec2 xz) {
    vec2 g = xz * litTerrain.y;
    float last = 1.0 / litTerrain.z - 1.0;
    if (g.x < 0.0 || g.y < 0.0 || g.x >= last || g.y >= last) return -1.0e4;
    vec2 i = floor(g);
    vec2 f = g - i;
    ivec2 p = ivec2(i);
    float h00 = texelFetch(terrainHeight, p, 0).r;
    float h10 = texelFetch(terrainHeight, p + ivec2(1, 0), 0).r;
    float h01 = texelFetch(terrainHeight, p + ivec2(0, 1), 0).r;
    if (f.x + f.y <= 1.0) return h00 + f.x * (h10 - h00) + f.y * (h01 - h00);
    float h11 = texelFetch(terrainHeight, p + ivec2(1, 1), 0).r;
    return h11 + (1.0 - f.x) * (h01 - h11) + (1.0 - f.y) * (h10 - h11);
}

// The cosine of a ray at cosine c above the water after refraction into it.
float xpRefractCos(float c) {
    return sqrt(max(1.0 - (1.0 - c * c) / 1.769, 0.0));
}

void main() {
    vec4 t1 = texture(tex1, vUV1);
    vec4 r0;
    float ambientShare = 0.0;
    // Derivatives first, in uniform control flow.
    vec2 gU, gV;
    seaUvGradients(vUV0, gU, gV);
    // XP shore: the water's depth and its change across the pixel, and the
    // fringe's depth (on a beach steeper than kXpSurfSlope, the depth that
    // beach would have at this distance from the waterline) and its change.
    int xpParts = int(litWater2.x + 0.5);
    float xpDep = 1.0e4;
    float xpDepW = 0.0;
    float xpSurf = 1.0e4;
    float xpSurfW = 0.0;
    float xpSlope = 0.0;      // the floor's slope (m per m); 0 where the water is 4 m deep or more
    vec2 xpGrad = vec2(0.0);  // its gradient (uphill)
    if (xpParts != 0 && litTerrain.x > 0.5) {
        vec3 posW = vWorldRel + litCamPos.xyz;
        xpDep = max(posW.y - xpFloorHeight(posW.xz), 0.0);
        xpDepW = fwidth(xpDep);
        xpSurf = xpDep;
        xpSurfW = xpDepW;
        if (xpDep < 4.0) {
            xpGrad = surfFloorGrad(posW.xz);
            xpSlope = length(xpGrad);
            float k = min(kXpSurfSlope / max(xpSlope, 1e-4), 1.0);
            xpSurf *= k;
            xpSurfW *= k;
        }
    }
    float e0 = seaUvStep(vUV0, 1.0 / 512.0);
    float e1 = seaUvStep(vUV1, 1.0 / 256.0);
    float foot = length(fwidth(vWorldRel.xz));
    float fa = length(dFdx(vUV0)), fb = length(dFdy(vUV0));
    float anisoRatio = min(fa, fb) / max(max(fa, fb), 1e-12);
    bool lit = vLitMode > 0.5 && vLitMode < 1.5;
    if (lit && litFlags.z < 0.5) {
        vec4 t0 = seaTex(vUV0);
        vec3 albedo = t0.rgb * constColor.rgb * (t1.a * 2.0);
        float dist = length(vWorldRel);
        // ---- The wave normal.
        vec2 grad = kSeaWaveK * seaGrad(vUV0, dot(t0.rgb, kLuma), gU, gV, e0);
        // The swell: the same texture at about 1/4 frequency, rotated 37 degrees.
        const mat2 R = mat2(0.7986, 0.6018, -0.6018, 0.7986) * 0.27;
        vec2 uvS = R * vUV0 + vec2(0.31, 0.57);
        vec2 gUs = R[0][0] * gU + R[1][0] * gV;
        vec2 gVs = R[0][1] * gU + R[1][1] * gV;
        float eS = max(1.0 / 512.0, e0 * 0.27);
        grad += kSeaSwellK * seaGrad(uvS, seaLum(uvS), gUs, gVs, eS);
        // The ripples: specular_dx's alpha at the detail tiling (vUV1 = 32 x vUV0).
        grad += kSeaRippleK * seaRippleGrad(vUV1, t1.a, gU * 32.0, gV * 32.0, e1);
        grad *= mix(kSeaFadeFloor, 1.0, 1.0 - smoothstep(kSeaFadeStart, kSeaFadeEnd, dist));
        // Beyond the 16:1 the anisotropic filter covers, the texture is
        // under-filtered along the view and its gradient aliases into
        // pixel-high stripes at grazing range: fewer waves there.
        grad *= clamp(16.0 * anisoRatio, kSeaAnisoFloor, 1.0);
        // Two frames mixed keep the relief of one (SeaCrossFadeGain).
        float w = litWater0.y;
        float spread = (1.0 - w) * (1.0 - w) + w * w + 2.0 * w * (1.0 - w) * kSeaFrameRho;
        grad *= litWater0.x * inversesqrt(max(spread, 1e-6));
        // XP shore: the waves calm over the last metre to the waterline.
        if ((xpParts & 1) != 0) grad *= mix(kXpCalm, 1.0, smoothstep(0.0, kXpCalmDepth, xpDep));
        vec3 n = normalize(vec3(-grad.x, 1.0, -grad.y));
        vec3 v = -vWorldRel * inversesqrt(max(dot(vWorldRel, vWorldRel), 1e-12));
        vec3 l = litSunDir.xyz;
        float sunOn = litSunDir.w;
        float exposure = litZenith.w;
        float sunVis;
        vec3 body = seaBody(albedo, ambientShare, sunVis);
        // XP shore: the light a flat surface takes here (the body over its
        // albedo; the lamps' gleam aside), for the floor and the foam.
        vec3 xpLight = vec3(0.0);
        if (xpParts != 0 && xpDep < kXpShallowMax) {
            xpLight = body / max(toLinear(albedo), vec3(1e-3));
            if ((xpParts & 1) != 0) {
                // The floor through the water: absorbed per channel along the
                // refracted path down from the sun and up to the eye; the
                // water's own colour (the body) fills in what it loses.
                vec4 field = groundFieldAt(vWorldRel.xz + litCamPos.xz);
                vec3 bed = toLinear(field.a > 0.5 ? field.rgb : kXpSand) * kXpBedWet;
                float path = 1.0 / max(xpRefractCos(max(v.y, 0.0)), 0.3) + 1.0 / max(xpRefractCos(max(l.y, 0.0)), 0.3);
                vec3 T = exp(-kXpSigma * (xpDep * path));
                body = bed * xpLight * T + body * (1.0 - T);
            }
        }
        // ---- The sky in the reflected direction, by Fresnel on the wave
        // normal: the mean share low (litWater0.z, less at a high sun and
        // beyond 1 km), the waves' share at full weight. At a high sun the
        // reflected sky also takes litWater0.w of the original fog colour.
        float nv = max(dot(n, v), 0.0);
        float F = 0.02 + 0.98 * pow(clamp(1.0 - nv, 0.0, 1.0), 5.0);
        float Ff = 0.02 + 0.98 * pow(1.0 - clamp(v.y, 0.0, 1.0), 5.0);
        vec3 r = reflect(-v, n);
        float xpRawY = r.y;
        r.y = max(r.y, 0.01);
        r = normalize(r);
        vec3 skyDisp = mix(skyReflection(r), fogColor.rgb, litWater0.w);
        vec3 sky = toLinear(skyDisp) * mix(1.0, 0.82, smoothstep(0.15, 0.9, r.y));
        float skyMean = litWater0.z * mix(kSeaFarSkyFloor, 1.0, 1.0 - smoothstep(kSeaFarSkyStart, kSeaFarSkyEnd, dist));
        float wSky = clamp(skyMean * Ff + kSeaSkyVar * (F - Ff), 0.0, 0.95);
        // XP wave masking: a facet whose mirror ray points below the horizon
        // sees the next wave, not the sky (the sky's clamp to the horizon made
        // those facets the brightest, a white crinkle on near water): most of
        // its sky weight goes back to the water's own colour.
        if ((xpParts & 8) != 0) wSky *= mix(kXpMaskFloor, 1.0, smoothstep(-kXpMaskSpan, 0.0, xpRawY));
        // ---- The sun: a broad path and a tight sparkle on the wave normal
        // (normalised Blinn-Phong, Schlick on v.h; the sparkle widens with the
        // footprint), and the original's sheen, the material's broad lobe in the
        // original sun's hue, on a normal that turns flat (litWater1.w) at a
        // high sun, a smooth wash as the original's per-vertex sheen.
        vec3 h = normalize(l + v);
        float nh = max(dot(n, h), 0.0);
        float vh = max(dot(v, h), 0.0);
        float Fh = 0.02 + 0.98 * pow(clamp(1.0 - vh, 0.0, 1.0), 5.0);
        float pT = kSeaTightPow / (1.0 + kSeaTightPow * 0.004 * foot);
        const float kInv8Pi = 0.0397887;
        float lobes = kSeaBroadW * (kSeaBroadPow + 8.0) * kInv8Pi * pow(nh, kSeaBroadPow) +
                      kSeaTightW * (pT + 8.0) * kInv8Pi * pow(nh, pT);
        vec3 nS = normalize(mix(n, vec3(0.0, 1.0, 0.0), litWater1.w));
        float nhS = max(dot(nS, h), 0.0);
        float pM = max(litMatSpecular.w, 1.0);
        float sheen = pow(nhS, pM) * (pM + 8.0) / 28.0 * (1.0 + 2.0 * pow(clamp(1.0 - vh, 0.0, 1.0), 5.0)) *
                      smoothstep(0.0, 0.15, dot(nS, l));
        vec3 sun = (litSun.rgb * (Fh * lobes * smoothstep(0.0, 0.04, l.y)) + litMatSpecular.rgb * litWater1.rgb * sheen) *
                   (sunVis * sunOn * litHorizon.w);
        vec3 radiance = body * (1.0 - wSky) + sky * wSky + sun * exposure;
        // XP surf: a broken fringe of foam at the waterline (it rides the drawn
        // sea level's wave) and, painted here unless the shore ribbons draw
        // them, waves that break, roll in as foam lines and reach the
        // waterline (surfTime; the land program draws their run-up), the
        // fringe swelling as each wave arrives, and the foam each wave leaves.
        // The whole surf fades with distance, the finer breakup below the
        // pixel's footprint.
        if ((xpParts & 2) != 0 && xpSurf < 1.5) {
            float t = litWater2.y;
            vec2 p = vWorldRel.xz + litCamPos.xz;
            float nA = puddleNoise(p * 0.42 + vec2(0.0, t * 0.05));
            float nB = mix(0.5, puddleNoise(p * 1.6 - vec2(t * 0.09, 0.0) + 31.0), clamp(0.6 / (3.0 * foot), 0.0, 1.0));
            float brk = nA * 0.6 + nB * 0.4;
            // The waterline's fringe (round 1's band).
            float edgeW = max(0.06 + 0.16 * brk, kXpFringePx * xpSurfW);
            float fringe = (1.0 - smoothstep(0.0, edgeW, xpSurf)) * smoothstep(0.2, 0.75, brk);
            float foam = fringe;
            // The painted waves (the Surf option at Painted). At Ribbons
            // (litWater2.x 16) the shore ribbons draw them and the fringe stays
            // as it is.
            if ((xpParts & 16) == 0) {
                // The waves (surfTime): this spot's time in its wave's cycle,
                // and the horizontal distance (m) out from the waterline.
                float reach, prevReach;
                float dx = xpSlope > 0.0 ? xpDep / max(xpSlope, 0.004) : 1.0e4;
                float dxW = xpSlope > 0.0 ? xpDepW / max(xpSlope, 0.004) : 1.0e4;
                vec2 shore = p + xpGrad / max(xpSlope, 0.004) * min(dx, 40.0); // the waterline point inshore
                float tau = surfTime(shore, t, reach, prevReach);
                float ta = surfArrive(reach);
                float since = tau - ta;                                   // s since this wave arrived (< 0: not yet)
                float sinceP = tau + kSurfPeriod - surfArrive(prevReach); // s since the wave before it arrived
                // The fringe is fullest as a wave arrives and thins as it
                // drains away (never below the first cut's steady band's 0.6).
                float swell = max(since < 0.0 ? smoothstep(-0.6, 0.0, since) : exp(-since / 2.5), exp(-sinceP / 2.5));
                // The bore: the breaking wave's foam line rolling in to the
                // waterline, a dense crest with its foam trailing offshore,
                // building up as it breaks.
                float off = dx - (kSurfZone * reach - kSurfSpeed * tau); // > 0 offshore of the line
                float wF = max(0.8, kXpFringePx * dxW);
                float bore = off < 0.0 ? 1.0 - smoothstep(0.0, wF, -off) : exp(-off / 3.0);
                bore *= (1.0 - smoothstep(-0.2, 0.8, since)) * smoothstep(0.0, 1.0, tau) * smoothstep(0.65, 1.05, reach) *
                        smoothstep(0.3, 0.6, brk + 0.3 * exp(-max(off, 0.0) / 1.5));
                // The foam the waves left over the inner surf, bursting.
                float rest = max(since > 0.0 ? smoothstep(0.0, 0.4, since) * exp(-since / 2.5) *
                                                   (1.0 - smoothstep(0.0, 0.35 * kSurfZone * reach, dx)) : 0.0,
                                 exp(-sinceP / 2.5) * (1.0 - smoothstep(0.0, 0.35 * kSurfZone * prevReach, dx))) *
                             smoothstep(0.45, 0.75, brk);
                foam = max(max(fringe * (0.6 + 0.4 * swell), bore), 0.5 * rest);
            }
            foam = clamp(foam, 0.0, 1.0) * kXpFoamMax * (1.0 - smoothstep(kXpFoamFadeStart, kXpFoamFadeEnd, dist));
            // The foam's light: the flat sea's, plus the sun the wrap adds.
            float ly = max(l.y, 0.0);
            float wrap = (ly + kXpFoamWrap) / (1.0 + kXpFoamWrap) * smoothstep(0.0, 0.04, l.y);
            vec3 foamLight = xpLight + litSun.rgb * litMatDiffuse.rgb * (max(wrap - ly, 0.0) * sunVis * sunOn * exposure);
            radiance = mix(radiance, foamLight * kXpFoamAlbedo, foam);
        }
        // The surface target: the body's sky light, as the stock share has it.
        g_surfShare = ambientShare * (1.0 - wSky);
        g_surfAlbedo = sqrt(clamp(dot(toLinear(albedo), kLuma), 0.0, 1.0));
        r0.rgb = litDisplay(radiance);
        r0.a = vColor.a * t0.a * constColor.a;
    } else if (lit) {
        // The debug views (sun visibility, sky visibility, normals) show the
        // sea as the detail program does.
        vec4 t0 = texture(tex0, vUV0);
        g_wetDraw = 3; // the sea is never wet
        r0.rgb = shadeRemastered(t0.rgb * constColor.rgb * (t1.a * 2.0), true, ambientShare);
        r0.a = vColor.a * t0.a * constColor.a;
    } else {
        vec4 t0 = texture(tex0, vUV0);
        r0 = vColor * t0;
        r0 *= constColor;
        r0.rgb *= t1.a * 2.0;
        r0 += vSpecColor;
    }
    finishFragment(r0, ambientShare, true);
}
)";

} // namespace

namespace Poseidon::gl33lighting
{

namespace
{
// The fragment prelude: these pieces in FragmentPiece order. The lighting lab's
// glsl_extract.py reads this table to assemble the same source.
const char* const kFragmentPieces[] = {
    s_psRemasterHeader,         // Header
    kLitConstantsBlockGLSL,     // LitConstants
    s_psRemasterInputs,         // Inputs
    s_psRemasterShadows,        // Shadows
    kRemasterTerrainCloudsGLSL, // TerrainClouds
    kRemasterSkyGLSL,           // Sky
    kRemasterPuddlesGLSL,       // Puddles
    kRemasterLightsGLSL,        // Lights
    kRemasterSurfaceGLSL,       // Surface
    s_psRemasterShade,          // Shade
    s_psRemasterFinish,         // Finish
};
static_assert(std::size(kFragmentPieces) == static_cast<size_t>(FragmentPiece::Count), "one entry per FragmentPiece");

// The screen vertex shader: these pieces in this order (the lighting lab's
// glsl_extract.py reads this table too).
const char* const kScreenVertexPieces[] = {
    s_vsScreenRemasterHead,
    kLitConstantsBlockGLSL,
    s_vsScreenRemasterMain,
};
} // namespace

const char* RemasterVertexSource(int vs)
{
    switch (vs)
    {
        case VSScreen:
        {
            // Joined once, on first use (thread-safe static).
            static const std::string screen = []
            {
                std::string joined;
                for (const char* piece : kScreenVertexPieces)
                    joined += piece;
                return joined;
            }();
            return screen.c_str();
        }
        case VSTransform:
        {
            // The experimental switches (XpFoliageDefines) after #version;
            // unset, the tip's text.
            static const std::string transform = WithXpDefines(s_vsTransformRemasterGLSL, XpFoliageDefines(false));
            return transform.c_str();
        }
        case VSShadow:
            return s_vsShadowRemasterGLSL;
        default:
            return nullptr;
    }
}

std::string XpFoliageDefines(bool all)
{
    struct Switch
    {
        const char* env;
        const char* define;
        const char* fallback;
    };
    static const Switch kSwitches[] = {
        {"POSEIDON_XP_LEAF_TRANSMIT", "XP_LEAF_TRANSMIT", "0.15"},
        {"POSEIDON_XP_ALPHA_MIPCOV", "XP_ALPHA_MIPCOV", "0.25"},
        {"POSEIDON_XP_FOLIAGE_WIND", "XP_FOLIAGE_WIND", "1.0"},
    };
    std::string out;
    for (const Switch& s : kSwitches)
    {
        const char* v = all ? nullptr : std::getenv(s.env);
        if (!all && (!v || !*v || std::strcmp(v, "0") == 0))
            continue;
        // "1" (or anything that is not a positive number) takes the default.
        const double value = v ? std::atof(v) : 0.0;
        std::string text = s.fallback;
        if (v && std::strcmp(v, "1") != 0 && value > 0.0 && value < 100.0)
            text = std::to_string(value);
        out += std::string("#define ") + s.define + " " + text + "\n";
    }
    return out;
}

bool XpFoliageWindOn()
{
    static const bool on = []
    {
        const char* v = std::getenv("POSEIDON_XP_FOLIAGE_WIND");
        return v && *v && std::strcmp(v, "0") != 0;
    }();
    return on;
}

std::string WithXpDefines(const char* src, const std::string& defines)
{
    std::string text = src ? src : "";
    if (defines.empty())
        return text;
    const size_t eol = text.find('\n');
    text.insert(eol == std::string::npos ? text.size() : eol + 1, defines);
    return text;
}

namespace
{
const char kTransFogGLSL[] = UD_TRANS_FOG_GLSL;
bool s_transFogSampler = true;
} // namespace

void SetTransFogSamplerAvailable(bool available)
{
    s_transFogSampler = available;
}

bool TransFogSamplerAvailable()
{
    return s_transFogSampler;
}

std::string TransFogGLSL()
{
    return std::string(s_transFogSampler ? "" : "#define UD_NO_TRANS_FOG 1\n") + kTransFogGLSL;
}

const char* RemasterFragmentCommon()
{
    // Joined once each, on first use (thread-safe statics). The experimental
    // switches (XpFoliageDefines) are read here, once per process. Without the
    // translucent fog volume's sampler (a context under 17 fragment units,
    // TransFogSamplerAvailable) the prelude is built without it.
    auto join = [](bool transFog)
    {
        std::string joined;
        for (const char* piece : kFragmentPieces)
            joined += piece;
        return WithXpDefines(joined.c_str(), XpFoliageDefines(false) + (transFog ? "" : "#define UD_NO_TRANS_FOG 1\n"));
    };
    static const std::string common = join(true);
    static const std::string commonNoFog = join(false);
    return s_transFogSampler ? common.c_str() : commonNoFog.c_str();
}

const char* RemasterFragmentPiece(FragmentPiece piece)
{
    const int i = static_cast<int>(piece);
    return i >= 0 && i < static_cast<int>(FragmentPiece::Count) ? kFragmentPieces[i] : nullptr;
}

const char* LitConstantsBlock()
{
    return kLitConstantsBlockGLSL;
}

const char* RemasterWaterMainStock()
{
    return s_psWaterRemasterMain;
}

std::string XpEarlyZFragmentSource(const std::string& src)
{
    static const std::string kVersion = "#version 330 core\n";
    if (src.compare(0, kVersion.size(), kVersion) != 0)
        return {};
    std::string out = src;
    out.insert(kVersion.size(),
               "#extension GL_ARB_shader_image_load_store : require\nlayout(early_fragment_tests) in;\n");
    return out;
}

const char* RemasterFragmentMain(int ps)
{
    switch (ps)
    {
        case PSNormal:
            return XpNormalMain(s_psNormalRemasterMain); // the shipped main unless an xp-particles switch is on
        case PSDetail:
            return s_psDetailRemasterMain;
        case PSGrass:
            return s_psGrassRemasterMain;
        case PSWater:
            // XP sea mirror, XP sea flow: the main that also writes the wave
            // slope, the main whose layers travel, or both (null: neither).
            if (const char* xp = SeaWaterMainXp())
                return xp;
            return s_psWaterRemasterMain;
        default:
            return nullptr; // PSFlat / PSShadow reuse the classic sources
    }
}

} // namespace Poseidon::gl33lighting

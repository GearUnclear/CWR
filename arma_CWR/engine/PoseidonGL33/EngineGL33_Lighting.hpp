#pragma once

#include <string>

// Remastered lighting: the shader sources, the LitConstants uniform layout and
// the texture units of the remastered inputs. See EngineGL33_LightingShaders.cpp
// for the shading model and Poseidon/Graphics/Remaster/LightRig.hpp for the
// light rig.

#include <string>

namespace Poseidon::remaster
{
enum class SeaFlowField; // XP sea flow (Graphics/Remaster/SeaFlow.hpp)
}

namespace Poseidon::gl33lighting
{

// Vertex shader of the remastered set for a VertexShaderID, or nullptr. The
// screen vertex shader is assembled from its pieces (kScreenVertexPieces: it
// pastes LitConstantsBlock() for the sky pass); the others are standalone.
const char* RemasterVertexSource(int vs);
// Fragment shaders are the common prelude followed by a main body. A null main
// means the pixel shader reuses its classic source (PSFlat, PSShadow).
const char* RemasterFragmentCommon();
const char* RemasterFragmentMain(int ps);
// Experiment xp-particles (EngineGL33_XpParticles.cpp): the switches read
// once from the environment, kXpSoftParticles (POSEIDON_XP_SOFT_PARTICLES=1)
// and kXpLitSmoke (POSEIDON_XP_LIT_SMOKE=1). Zero (the default) leaves every
// source, upload and draw as before; RemasterFragmentMain(PSNormal) then
// returns the shipped main unchanged.
constexpr int kXpSoftParticles = 1;
constexpr int kXpLitSmoke = 2;
int XpParticleFlags();
// The object main with the xp-particles code woven in when a switch is on;
// `shipped` itself otherwise.
const char* XpNormalMain(const char* shipped);
// The same for given switches (empty when `flags` is 0 or the anchor moved);
// the unit tests compile it.
std::string XpBuildNormalMain(const char* shipped, int flags);

// Experimental foliage switches (lane xp-foliage, default off). Each set
// POSEIDON_XP_* variable adds one `#define XP_<NAME> <value>` line after the
// #version line of RemasterFragmentCommon(); with none set the prelude is the
// plain join of its pieces. `all` returns every line at its default value (the
// shader compile test). Variables: POSEIDON_XP_LEAF_TRANSMIT (backlit leaf
// transmission on tree crowns; a value other than 1 is the strength, default
// 0.15) and POSEIDON_XP_ALPHA_MIPCOV (alpha-tested cutouts keep their coverage
// in the texture's smaller mips; a value other than 1 is the gain per mip
// level, default 0.25) and POSEIDON_XP_FOLIAGE_WIND (crowns and bushes sway
// and flutter in the landscape's wind in VSTransform; a value other than 1
// scales the amplitude). The same lines go after the #version line of the
// remastered VSTransform.
std::string XpFoliageDefines(bool all);
// POSEIDON_XP_FOLIAGE_WIND is set (read once): the VS constants then carry the
// wind clock, the camera's world xz, the wind and the foliage flag.
bool XpFoliageWindOn();
// `src` with `defines` inserted after its first line (the #version line).
std::string WithXpDefines(const char* src, const std::string& defines);

// xp-gpuprofile (POSEIDON_XP_EARLYZ): a fragment source with the early depth
// test layout after its "#version 330 core" line; empty if it has no such line.
std::string XpEarlyZFragmentSource(const std::string& src);

// XP sea mirror (Graphics/Remaster/SeaMirror.hpp, EngineGL33_XpSeaMirror.cpp):
// the water program's main and the reflection trace's source with the
// experiment's additions, built once from the stock text; null when an anchor
// is missing (the experiment then stays off). RemasterFragmentMain and the
// trace take these only while POSEIDON_XP_SEAMIRROR is on.
const char* SeaMirrorWaterMainXp();
const char* SeaMirrorTraceSourceXp();
// XP sea flow (Graphics/Remaster/SeaFlow.hpp): the water program's main with
// `field`'s travelling layers at `speed`, the dissolve's `rho` and whether it
// runs (`morph`), with or without the mirror's slope output; empty when an
// anchor is missing.
std::string SeaFlowWaterMainXp(bool mirror, float speed, float rho, bool morph, Poseidon::remaster::SeaFlowField field);
// The water program's main for this process's switches (POSEIDON_XP_SEAMIRROR,
// POSEIDON_XP_SEAFLOW); null with both off or an anchor missing (the stock
// main then draws).
const char* SeaWaterMainXp();
// The water program's stock main (RemasterFragmentMain(PSWater) with the
// experiment off).
const char* RemasterWaterMainStock();
// The trace's unit for the sea's slope target (a multisampled texture).
constexpr int kSeaMirrorWaveUnit = 6;

// The common prelude, split by concern:
// RemasterFragmentCommon() is these pieces joined in this order. A feature
// edits the piece of its concern. Overrides still replace the joined prelude
// whole (psRemasterCommon.glsl).
enum class FragmentPiece : int
{
    Header,        // #version and the classic PSConstants block
    LitConstants,  // LitConstantsBlock()
    Inputs,        // samplers, varyings, colour space and tonemap helpers
    Shadows,       // shadowMapVisibility
    TerrainClouds, // terrainSunVisibility, cloudSunVisibility, the dome mapping and the sky-matched shadows
    Sky,           // skyIrradiance, fogColorToward, the sky table, lit clouds (EngineGL33_LightingShadersSky.cpp)
    Puddles,       // wetPuddle, where standing water collects (EngineGL33_LightingShadersSurface.cpp)
    Lights,        // localLights (EngineGL33_LightingShadersLights.cpp)
    Surface,       // glossy, the wet weather's response (EngineGL33_LightingShadersSurface.cpp)
    Shade,         // shadeRemastered
    Finish,        // finishFragment
    Count,
};
const char* RemasterFragmentPiece(FragmentPiece piece);

// The pieces kept in files of their own (read them through RemasterFragmentPiece).
// The LitConstants block and the terrain and clouds piece are named here too:
// the post air and fog passes paste them, and the reflections' trace pastes the
// block, the sky piece and the puddles piece (kPostShaders).
extern const char kLitConstantsBlockGLSL[];
// The photoreal camera's frame encoding (camFold, camDecode; photoLight), which
// the post passes that read or write the frame's colour paste.
extern const char kCameraCodecGLSL[];
extern const char kRemasterTerrainCloudsGLSL[];
extern const char kRemasterSkyGLSL[];
extern const char kRemasterPuddlesGLSL[];
extern const char kRemasterLightsGLSL[];
extern const char kRemasterSurfaceGLSL[];
// The sky table's passes (EngineGL33_PostSkyTableShaders.cpp; read them through
// PostShaderSource).
extern const char kPostSkyTableHeaderGLSL[];
extern const char kPostSkyTableModelGLSL[];
extern const char kPostSkyViewMainGLSL[];
extern const char kPostSkyViewMeanMainGLSL[];
// The canopy's sun-visibility pass (EngineGL33_PostCanopyShaders.cpp; read it
// through PostShaderSource).
extern const char kPostCanopySunGLSL[];
// The air pass (EngineGL33_PostAirShaders.cpp; read them through
// PostShaderSource).
extern const char kPostAirMarchInputsGLSL[];
extern const char kPostAirCommonGLSL[];
extern const char kPostAirMarchHelpersGLSL[];
extern const char kPostAirMarchMainGLSL[];
extern const char kPostAirBlurGLSL[];
extern const char kPostAirMeanGLSL[];
extern const char kPostAirApplyInputsGLSL[];
extern const char kPostAirApplyMainGLSL[];
// The screen-space reflections' passes (EngineGL33_PostSsrShaders.cpp; read
// them through PostShaderSource).
extern const char kPostSsrTagGLSL[];
extern const char kPostSsrShareGLSL[];
extern const char kPostSsrTraceInputsGLSL[];
extern const char kPostSsrTraceMainGLSL[];
extern const char kPostSsrBlurGLSL[];
extern const char kPostSsrCompositeInputsGLSL[];
extern const char kPostSsrCompositeMainGLSL[];
// The combat shadow mask's passes (EngineGL33_PostCombatShaders.cpp; read them
// through PostShaderSource).
extern const char kPostCombatMaskGLSL[];
extern const char kPostCombatMaskBlurGLSL[];
// The surfaces' horizon occlusion (EngineGL33_PostSurfaceShaders.cpp;
// read it through PostShaderSource).
extern const char kPostGtaoInputsGLSL[];
extern const char kPostGtaoMainGLSL[];
extern const char kPostGtaoAccumGLSL[];
// The volumetric fog (the Air stage, EngineGL33_PostFogShaders.cpp; read them
// through PostShaderSource).
extern const char kPostFogInjectHeadGLSL[];
extern const char kPostFogSharedInputsGLSL[];
extern const char kPostFogSkyInputsGLSL[];
extern const char kPostFogMediumGLSL[];
extern const char kPostFogInjectMainGLSL[];
extern const char kPostFogIntegrateGLSL[];
extern const char kPostFogNearHeadGLSL[];
extern const char kPostFogNearMainGLSL[];
extern const char kPostFogRingGLSL[];
extern const char kPostFogRingMainGLSL[];
extern const char kPostFogApplyGLSL[];
extern const char kPostFogApplyMainGLSL[];
extern const char kPostFogGlowGLSL[];
extern const char kPostFogGlowMainGLSL[];
extern const char kPostFogLampGLSL[];
extern const char kPostFogTransHeadGLSL[];
extern const char kPostFogTransMainGLSL[];

// The LitConstants block (binding 3): the one GLSL declaration of the LitConst
// layout below. Every shader that reads the rig pastes this string instead of
// a copy of its own (today the fragment prelude).
const char* LitConstantsBlock();
// The shore ribbons' program (EngineGL33_ShoreRibbons.cpp): its own vertex
// shader (the LitConstants block pasted) and the fragment prelude with its main.
std::string ShoreRibbonVertexSource();
std::string ShoreRibbonFragmentSource();

// The fire spread's flame sheets (POSEIDON_XP_FIRESPREAD;
// EngineGL33_FireFlameShaders.cpp holds them, EngineGL33_FireFlames.cpp draws
// them): the instanced vertex shader and the flame's fragment shader, which
// pastes LitConstantsBlock() and kCameraCodecGLSL, each as the flipbook
// variant (`flipbook`: the simulated flames' physical fields,
// tools/firespread/flame_<style>.png) or the procedural fallback. Override
// stems vsFireFlames / psFireFlames and vsFireFlamesBook / psFireFlamesBook.
const char* FireFlameVertexSource(bool flipbook);
const char* FireFlameFragmentSource(bool flipbook);
// The flames' merge into the frame in the post pass (the linear flame target
// onto the decoded frame), a fragment shader for the post vertex shader
// (PostShaderSource(PostShader::Vertex)). Override stem psFireFlamesMerge.
const char* FireFlameMergeSource();
// The flames' depth for the smoke drawn after them (a fragment shader for the
// post vertex shader). Override stem psFireFlamesCoverDepth.
const char* FireFlameCoverDepthSource();
// The fire spread's sparks (EngineGL33_FireSparkShaders.cpp holds them,
// EngineGL33_FireSparks.cpp draws them): the instanced streak quad's vertex
// shader and the glow's fragment shader (pastes LitConstantsBlock() and
// kCameraCodecGLSL). Override stems vsFireSparks / psFireSparks.
const char* FireSparkVertexSource();
const char* FireSparkFragmentSource();
// The units the flame draw binds its own inputs to, around its draw only:
// the flipbook's texture array and the scene's depth (its soft fade), and
// the far book (fix 08). Past every unit the world programs use, with no
// sampler object on any.
constexpr int kFlameBookUnit = 18;
constexpr int kFlameDepthUnit = 19;
constexpr int kFlameFarUnit = 20;
// The far book's texel (fix 08; EngineGL33_FireFlameShaders.cpp, beside the
// flame's shader whose fields it must match) from one of the flipbook's (R
// the soot's temperature, G its optical depth, 0..255): rgba the luminous
// zone, the zone times its luminance relative to a 1650 K body's, its cover
// and the soot outside it, all linear in what they make on screen, so the
// far book's mips keep a far tongue's light (the flipbook's average its
// kelvin with the air before the zone's threshold: the realism audit's C13).
void FlameFarTexel(unsigned char r, unsigned char g, float out[4]);

// The post-pass shaders (EngineGL33_PostShaders.cpp; EngineGL33_PostFX.cpp
// runs the passes), each assembled from its pieces.
enum class PostShader : int
{
    Vertex, // the fullscreen triangle every pass draws
    Ao,
    AoBlur,
    BloomDown,
    BloomUp,
    Shafts,
    Composite,
    LinearDepth, // half-resolution view depth (the LinearDepth post stage)
    DebugDepth,  // that depth drawn over the frame (the DebugView stage, debug view 5)
    Taa,         // the TAA resolve into the history (the Temporal stage)
    TaaSharpen,  // the resolved frame back into the frame target (the Sharpen stage)
    // The sky table's two fullscreen passes. Not post stages: they run before
    // the world when the sun has moved (EngineGL33_SkyTable.cpp).
    SkyView,     // regions 0 and 1 of the sky-view table
    SkyViewMean, // the whole table: those two copied and each row's mean
    LumaSharpen, // the composited frame, sharpened in brightness only, into the frame target (Sharpen, TAA off)
    // The canopy's sun-visibility map. Not a post stage: it runs before
    // the world when the sun or the camera moved (EngineGL33_Canopy.cpp).
    CanopySun,
    // The Air stage (EngineGL33_PostAir.cpp): the half-resolution march
    // (beams, haze sun visibility, valley mist top), its depth-aware blur, the
    // beams' local mean, and the full-resolution apply (haze, mist, beams).
    AirMarch,
    AirBlur,
    AirMean,
    AirApply,
    // The screen-space reflections (the TagReadout and Ssr stages).
    SsrTag,       // a constant where the stencil test passes: the tags read out bit by bit
    SsrShare,     // the screen shares of water and wettable ground, on a small grid
    SsrTrace,     // the half-resolution trace: the reflection as a multiply and an add, and its spread
    SsrBlur,      // the trace gathered sideways over its spread (rough reflections have no hard outline)
    SsrComposite, // the reflections laid on the full-resolution frame
    // The combat shadow mask. Not post stages: they run at the start of
    // the world, from the previous frame's linear depth (EngineGL33_PostCombat.cpp).
    CombatMask,     // the trace toward each shadowed combat light, half resolution
    CombatMaskBlur, // its depth-aware blur, one axis per pass
    // The horizon-based ambient occlusion of the surfaces switch (the Ao stage
    // with the switch on; EngineGL33_PostSurfaceShaders.cpp).
    Gtao,
    GtaoAccum, // its occlusion accumulated over TAA frames, reprojected by depth
    // The photoreal camera's meter (photoLight): the resolved frame's log
    // luminance in kMeterWidth x kMeterHeight texels, read back by the CPU
    // (EngineGL33_Camera.cpp); run inside the Composite stage.
    Meter,
    // The volumetric fog (the Air stage, EngineGL33_PostFog.cpp): the froxel
    // volume's lighting, eight slices per draw; its front-to-back integration;
    // the half-resolution near field (the sun's beams, the lamps' light in the
    // air); and the full-resolution apply by each pixel's depth.
    FogInject,
    FogIntegrate,
    FogNear,
    FogApply,
    FogRing, // the horizon ring: the sky's colour above the land in every azimuth
    FogGlow, // the night glow: the frame's light blurred, laid into the fog at night
    // The far slice's depth put back after the resolve, and the far unit's
    // mark (EngineGL33::FarSliceDepth, a frame with a far-drawn unit only).
    FarDepth,
    // EX9-WEAK (Q-4, POSEIDON_XP_RENDERSCALE): the TAA resolve from a world
    // drawn below the window into a window-sized history (the Temporal stage).
    TaaUp,
    // Experimental switches (EngineGL33_XpPost.hpp), off by default: never
    // run unless their environment variable is set.
    XpCas,       // POSEIDON_XP_CAS: the TAA sharpen, contrast-adaptive, brightness only
    XpBloomDown, // POSEIDON_XP_BLOOM: 13-tap downsample, Karis average on the first level
    XpBloomUp,   // POSEIDON_XP_BLOOM: the upsample with a weight (the glow's extra tail)
    // [garagon haze] The kaiju glow's haze, its first level (EngineGL33_KaijuHaze.cpp): run inside the
    // Composite stage, only in a frame a glowing kaiju with a haze drew.
    HazeMask,
    // The fog before the translucent stage (EngineGL33_PreFog.cpp): the
    // translucent fog volume (rgb the light scattered toward the eye, a the
    // transmittance, at each slice's far face, the fog grid's layout) from the
    // volumetric fog (the air pass's comes from its apply program,
    // transGrid on); and the fogged opaque scene copied back into every
    // sample of the frame target.
    FogTrans,
    FogCopyBack,
    Count,
};
// The override file stem (vsPost, psPostAo, ...) and the assembled source.
const char* PostShaderName(PostShader shader);
const char* PostShaderSource(PostShader shader);
// The volumetric clouds' fragment sources (the experiment POSEIDON_XP_CLOUDS,
// EngineGL33_XpClouds.cpp): 0 the march, 1 the resolve; null past the end.
const char* XpCloudsShaderSource(int which);
// The cloud field's (EngineGL33_CloudField.cpp): 0 the march, 1 the resolve,
// 2 the cloud shadows; null past the end.
const char* CloudFieldShaderSource(int which);

// Uniform-buffer binding point of LitConstants (VS = 0, PS = 1, WorldInstances = 2).
constexpr unsigned int kLitBinding = 3;
// Uniform-buffer binding point of FrameLights, the frame's tiled light list
// (EngineGL33_LightingShadersLights.cpp, Graphics/Rendering/Lighting/FrameLights.hpp).
constexpr unsigned int kLightListBinding = 4;

// Texture units of the remastered inputs.
// Units 0 and 1 hold the material textures and 7 is the upload unit
// (EngineGL33::kUploadUnit); GL 3.3 guarantees 16 fragment units. GL33Bind
// caches units 0 to 7 only, so units 8 and up bind on every call.
constexpr int kShadowMapUnit = 2; // cascade array; a complete depth array from init on, never texture 0
constexpr int kTerrainHorizonUnit = 3;
constexpr int kTerrainHeightUnit = 4;
constexpr int kCloudNoiseUnit = 5;
// The cascade array again under a non-compare NEAREST sampler (the soft
// shadows' blocker search): like unit 2, a complete depth array from init
// on (the stand-in, then each cascade array as it is created).
constexpr int kShadowRawUnit = 6;
constexpr int kSkyLutUnit = 8;     // sky-view table (the sky table, EngineGL33_SkyTable.cpp); a stand-in until built
constexpr int kSkyDensityUnit = 9; // the weather sky's cloud density (EngineGL33_SkyClouds.cpp); a stand-in
constexpr int kLightTileUnit = 13; // per-tile light indices, usampler2D RGBA32UI (light list)
// The sea animation frame the water program cross-fades into (the sea,
// EngineGL33_Sea.cpp); a white stand-in outside the sea's draws.
constexpr int kSeaNextFrameUnit = 11;
// The canopy heightfield (EngineGL33_Canopy.cpp): sampled by the pass that
// builds the sun-visibility map and, for the sky it hides (the surfaces
// switch), by the world programs; holds a stand-in until the first canopy
// is uploaded.
constexpr int kCanopyUnit = 10;
// The canopy's sun-visibility map: a world-space map around the camera
// the world programs read beyond the shadow maps; a stand-in (all lit) until
// the first map is built.
constexpr int kCanopyVisUnit = 15;
// The combat shadow mask: RGBA8 at half resolution, one shadowed combat
// light per channel, in the previous frame's screen; a 1x1 white stand-in
// (nothing shadowed) until the first mask is built.
constexpr int kCombatMaskUnit = 14;
// The ground field (the wet weather's land classes; TerrainHorizonMap::
// groundColor): RGBA16, the land's own colour per terrain vertex, a = 1 where
// built; a transparent black stand-in (a = 0) until a map with ground colours
// is uploaded. The world programs and the reflections' trace read it (the
// trace binds it itself and unbinds it). It takes the unit the light list's
// data was allocated (the list keeps its lights in a uniform block,
// kLightListBinding, which the fragments of a tile read faster).
constexpr int kGroundFieldUnit = 12;
// The decal batch's texture array (W4-1, EngineGL33_DecalBatch.cpp): every
// decal texture of one surface shape, a layer each, read by the object
// program while a batched decal draw sets decalLayerMode. Units 0 to 15 are
// all taken; GL 3.3 guarantees 48 combined units, so 16 is a valid unit
// everywhere, and the program's sampler count stays within the 16 a fragment
// stage is guaranteed. Bound only around a batched draw.
constexpr int kDecalLayerUnit = 16;
// The volumetric clouds (the experiment POSEIDON_XP_CLOUDS,
// EngineGL33_XpClouds.cpp), one sampler (xpClouds) for two textures: during the
// sky pass's dome and sun draws the march's resolve (litXpClouds.x 1), after
// them the clouds' shadow map (litXpClouds.y set), which domeCloudCover reads
// in the world, air and fog passes. Like unit 16, a valid unit everywhere, and
// a world program's sampler count stays within 16.
constexpr int kXpCloudsUnit = 17;
// The fire spread's scorched ground (POSEIDON_XP_FIRESPREAD,
// World/Simulation/FireSpreadWorld.hpp GetBurnMap): an R32F atlas whose
// first rows are the world-space burn map (0 untouched to 1 burnt black) and
// whose rows after them hold the land's height grid under the same window
// (litBurnGround), read by the land, grass and object mains (each stays
// within 16 samplers; the sea's does not declare it) while litBurnRect.w is
// 1. Like the decal array it sits past the 16 fragment units, on a unit
// nothing else binds (21: the volumetric clouds took 17 and the flame draw
// binds 18 to 20 around its own draw); a black stand-in from init on, the
// atlas once the fire has burnt.
constexpr int kBurnMapUnit = 21;
// Experiment xp-particles: the opaque world's depth for the soft particles,
// read by the object program only when POSEIDON_XP_SOFT_PARTICLES=1 built
// it with the sampler. On 22, a unit nothing else binds (17 is the volumetric
// clouds', 18 to 20 the flame draw's, 21 the burn map's); within GL 3.3's 48
// combined units. With the switch on the object program declares one sampler
// past the 16 a fragment stage is guaranteed (fine on the target cards, which
// have 32; an experiment, not a shipped path); with it off (the default) the
// sampler is not declared and the program stays within 16.
constexpr int kXpSceneDepthUnit = 22;
// The translucent fog volume (EngineGL33_PreFog.cpp, TransFogGLSL): a 3D
// texture the fog before the translucent stage fills and every remastered
// program, the fire spread's flames and sparks and the rain read while
// litTransFog.w is 1. On 26, past the impostor's 23 to 25 and every other
// unit in use (within GL 3.3's 48 combined units); a 1x1x1 stand-in (no fog)
// from init on. It is the one sampler past the 16 a fragment stage is
// guaranteed in the object program (17; the target cards have 32): a context
// with fewer units builds the programs without it (TransFogSamplerAvailable),
// and then translucent draws take no fog of their own.
constexpr int kTransFogUnit = 26;
// The fragment texture units the busiest remastered program reads with the
// volume's sampler (InitPixelShaders builds the prelude without it below;
// the shader test counts them).
constexpr int kTransFogMinUnits = 17;
// Whether the remastered programs declare the translucent fog volume's
// sampler (set from GL_MAX_TEXTURE_IMAGE_UNITS before they are built;
// default on, as on every target card). RemasterFragmentCommon() follows it.
void SetTransFogSamplerAvailable(bool available);
bool TransFogSamplerAvailable();
// The shared fog of a translucent fragment (transFogAt, transFogLight): pasted
// after the LitConstants block by the remastered prelude, the flames, the
// sparks and the rain. Declares the sampler transFog unless
// TransFogSamplerAvailable() is off (then transFogAt returns no fog).
std::string TransFogGLSL();
// The volumetric fog's floor map (the lowest ground nearby) shares
// the ground field's unit: only the fog's injection pass samples it, binds it
// itself (no world program declares it) and unbinds it at its end; the world
// binds the ground field again at each frame's lighting upload
// (BindLightingTextures).
constexpr int kFogFloorUnit = kGroundFieldUnit;
// The surface's share of each pixel's light after the fog (FogState::veilTex),
// read by the post composite on the ground field's unit after the fog pass
// has handed it back; the composite unbinds it again, and the world binds the
// ground field again at the next lighting upload (BindLightingTextures).
constexpr int kFogVeilUnit = kGroundFieldUnit;
// The volumetric fog's horizon ring (EngineGL33_PostFog.cpp), read by its
// injection in the post pass on the light list's tile unit, which the world
// binds again at each frame's lighting upload (BindLightingTextures).
constexpr int kFogRingUnit = kLightTileUnit;
// The fog's night glow, read by the fog apply on the same unit (the apply
// reads no ring). It has no sampler object, so the glow keeps its own
// clamped filtering; the apply unbinds it at its end.
constexpr int kFogGlowUnit = kLightTileUnit;
// The far unit's mark (EngineGL33::FarSliceDepth: 1 where a unit of the far
// slice was drawn), read by the fog's and the air's apply on the decal batch's
// unit, which only a batched decal draw binds (with its own sampler); the
// apply binds it with no sampler object and unbinds it at its end.
constexpr int kFarMaskUnit = kDecalLayerUnit;

namespace detail
{
constexpr int kRemasterUnits[] = {kShadowMapUnit,    kTerrainHorizonUnit, kTerrainHeightUnit, kCloudNoiseUnit,
                                  kShadowRawUnit,    kSkyLutUnit,         kSkyDensityUnit,    kCanopyUnit,
                                  kSeaNextFrameUnit, kGroundFieldUnit,    kLightTileUnit,     kCombatMaskUnit,
                                  kCanopyVisUnit};
constexpr bool RemasterUnitsValid()
{
    constexpr int n = static_cast<int>(sizeof(kRemasterUnits) / sizeof(kRemasterUnits[0]));
    for (int i = 0; i < n; ++i)
    {
        const int unit = kRemasterUnits[i];
        if (unit < 2 || unit == 7 || unit > 15)
            return false;
        for (int j = 0; j < i; ++j)
            if (kRemasterUnits[j] == unit)
                return false;
    }
    return true;
}
} // namespace detail
static_assert(detail::RemasterUnitsValid(),
              "remastered texture units: 2 to 15, never the material units 0 and 1 or the upload unit 7, all distinct");

// Texture units the post stages bind their inputs to (EngineGL33_PostFX.cpp,
// EngineGL33_PostTemporal.cpp).
// The post pass sets their samplers to none before the first fullscreen stage
// and unbinds all of them at its end; a stage that binds any other unit
// restores that unit itself. Never unit 1 (its sampler object belongs to
// ApplyPipeline) or the upload unit 7.
constexpr int kPostUnits[] = {0, 2, 3, 4, 5};
namespace detail
{
constexpr bool PostUnitsValid()
{
    constexpr int n = static_cast<int>(sizeof(kPostUnits) / sizeof(kPostUnits[0]));
    for (int i = 0; i < n; ++i)
    {
        const int unit = kPostUnits[i];
        if (unit < 0 || unit == 1 || unit == 7 || unit > 15)
            return false;
        for (int j = 0; j < i; ++j)
            if (kPostUnits[j] == unit)
                return false;
    }
    return true;
}
} // namespace detail
static_assert(detail::PostUnitsValid(), "post texture units: 0 to 15, never unit 1 or the upload unit 7, all distinct");

// Sampler uniform -> texture unit for every lit program, classic and
// remastered; InitPixelShaders binds them from this table and skips a name the
// program lacks. A shader that adds a sampler adds its row here: a sampler
// left unbound reads unit 0, the material texture.
struct LitSampler
{
    const char* name;
    int unit;
};
constexpr LitSampler kLitSamplers[] = {
    {"shadowMap", kShadowMapUnit},           // the cascade array (comparison sampler in remastered)
    {"terrainHorizon", kTerrainHorizonUnit}, // horizon angles
    {"terrainHeight", kTerrainHeightUnit},   // height, sky visibility, ground tint
    {"cloudNoise", kCloudNoiseUnit},         // cloud-shadow noise
    {"shadowDepth", kShadowRawUnit},         // the cascade array as raw depth (soft shadows)
    {"skyLut", kSkyLutUnit},                 // sky-view table (the sky table)
    {"skyDensity", kSkyDensityUnit},         // the weather sky's cloud density (the clouds)
    {"seaNext", kSeaNextFrameUnit},          // next sea animation frame (the water program only)
    {"lightTiles", kLightTileUnit},          // per-tile light indices, unsigned integer (the light list)
    {"canopySun", kCanopyVisUnit},           // the canopy's sun-visibility map (long tree shadows)
    {"combatMask", kCombatMaskUnit},         // the combat shadow mask (combat light)
    {"canopyHeight", kCanopyUnit},           // the canopy heightfield (the sky it hides: surfaces)
    {"groundField", kGroundFieldUnit},       // the land's own colour (the wet weather's land classes)
    {"decalLayers", kDecalLayerUnit},        // the decal batch's texture array (W4-1)
    // The volumetric clouds (POSEIDON_XP_CLOUDS): the march's resolve during
    // the sky pass's dome and sun draws, the clouds' shadow map after them.
    {"xpClouds", kXpCloudsUnit},
    {"burnMap", kBurnMapUnit},   // the fire spread's scorched ground (land, grass and objects)
    {"transFog", kTransFogUnit}, // the translucent fog volume (every draw after the fog before the translucent stage)
};

// LitConstants vec4 slots; must match LitConstantsBlock() (the layout test
// checks it member by member).
namespace LitConst
{
enum : int
{
    SunDir = 0,
    Sun = 1,
    Zenith = 2,
    Horizon = 3,
    Ground = 4,
    MoonDir = 5,
    Moon = 6,
    CamPos = 7,
    MatDiffuse = 8,
    MatAmbient = 9,
    MatForced = 10,
    MatEmissive = 11,
    MatSpecular = 12,
    Terrain = 13,
    TerrainSel0 = 14,
    TerrainSel1 = 15,
    TerrainSun = 16,
    TerrainLift = 17,
    Cloud = 18,
    CloudOffset = 19,
    ShadowDelta = 20,
    Flags = 21,
    LightCount = 22,
    HorizonSun = 23,
    FogSun = 24,
    FogCap = 25,
    LightPos = 26,   // MaxLights vec4
    LightColor = 34, // MaxLights vec4
    LightAmb = 42,   // MaxLights vec4
    LightDir = 50,   // MaxLights vec4
    // Wet weather (Graphics/Remaster/SurfaceMaterials.hpp): per draw x the
    // surface class, y the object kind (SetLitSurface, only while the wet
    // gate is on); per frame z 1 while the lamp streaks run, w 1 while the
    // reflections' pass reflects the wet ground (UploadLitWeather).
    MatClass = 58,
    // Sun shadows (Graphics/Remaster/SunShadows.hpp): x per-frame turn of
    // the soft shadows' taps, y 1 in a TAA frame, z taps per frame there,
    // w tan(sun angular radius) (0 = the stock filter).
    Taa = 59,
    // x blocker search reach (m), y smallest filter radius (texels), z soft
    // filter strength, w leaf lift toward the sun (texels).
    Pcss = 60,
    // The sky pass (the sky table; clouds read the camera basis too).
    SkyRight = 61,     // xyz camera right * tan(fov x / 2), w Mie asymmetry g
    SkyUp = 62,        // xyz camera up * tan(fov y / 2)
    SkyFwd = 63,       // xyz camera forward, w sky mode of the draws that follow (RemasterSky; 0 = world)
    Atmo = 64,         // x dome blend, y overcast cloud floor, z aerial perspective blend, w cloud mask dead zone
    AtmoCloudSun = 65, // rgb sun light on the sky clouds (linear), w sky light on them (linear; the table's colour)
    AtmoGlow = 66,     // rgb classic dome sun glow (display, SunSkyColor), w sky saturation
    AtmoDome = 67,     // rgb classic dome light (display, SkyColor), w hue (0 the original hue relit, 1 physical)
    // The sky's own clouds (EngineGL33_SkyClouds.cpp, Graphics/Remaster/SkyDensity.hpp).
    Sky = 68,       // x lit-cloud strength, y sky-matched shadows on (1), z the dome's turn (u offset), w sky-through
    SkyShadow = 69, // xy shadow anchor - camera (m, east and north), z previous anchor's angle (rad), w its weight
    // The night (Graphics/Remaster/NightLights.hpp). SunDir and Sun carry
    // the key light, which under the moon key is the moon; the sky reads the
    // sun from SkySun: xyz toward the sun, w its elevation (degrees). Equal to
    // SunDir.xyz and Sun.w whenever the sun is the key.
    SkySun = 70,
    // x 1 while the physical lamps and low beams light the frame, y lamp
    // intensity per metre of start distance, z low-beam hot-spot intensity,
    // w the moon key's share (0: the sun is the key).
    Night = 71,
    // 72: allocated to the combat shadow mask (LitConstPlanned CombatShadow);
    // one padding member in the block until it lands.
    Planned = 72,
    // Wet weather (Graphics/Remaster/Wetness.hpp): x surface wetness, y
    // rain density, z puddle level, w time (s, wrapped); zero while the
    // wetWeather gate is off, which leaves every fragment as before.
    Weather = 73,
    // The sea (EngineGL33_Sea.cpp, Graphics/Remaster/SeaWaves.hpp).
    Water0 = 74, // x wave relief scale, y share of the next animation frame, z mean sky weight, w sky tint
    Water1 =
        75, // rgb sheen light (linear: the sun in the original sun's hue, times the sheen), w sheen's flat-normal share
    // Long tree shadows (Graphics/Remaster/Canopy.hpp): x strength (0 =
    // off), yz the sun-visibility map's origin (m), w 1 / its extent (1/m).
    Canopy = 76,
    Detail = 77, // terrain detail: x self-detail strength, y detail kept, z anti-tiling, w land draw
    // Aerial haze (Graphics/Remaster/AirMedium.hpp) or the volumetric fog
    // (Graphics/Remaster/VolumetricFog.hpp): x the classic fog factor's scale
    // minus 1 (0 = the classic fog: the zero the block starts with leaves every
    // fragment as before), yzw free.
    Haze = 78,
    // Surfaces and ambient light (the surfaces switch, SurfaceLight.hpp):
    // x on (the switch and its gate), y specular strength, z canopy occlusion
    // strength, w the spherical-harmonics sky light's weight.
    Surface = 79,
    // The canopy heightfield on unit 10 as the world programs read it: x its
    // height base (m), y its height range (m), z 1 / its extent (1/m), w 1 when
    // a canopy is uploaded.
    SurfaceCanopy = 80,
    Surface2 = 81,  // surfaces: x relief strength, y debug view (1 sky light, 2 canopy sky, 3 specular), z sky tint
    SurfaceSh = 82, // kSkyShCoeffs vec4: the sky light's irradiance coefficients (rgb), the sun frame
    Surface3 = 88,  // surfaces: x cavity strength
    // The photoreal camera (photoLight; Graphics/Remaster/ PhotoCamera.hpp): x
    // 1 = the world's passes write scene light for the camera (camEncode), y
    // the additive pre-lit draws' code scale, z the clear sky's scale
    // (LightRig::skyScale), w the frame's pre-exposure.
    Camera = 89,
    // The camera's look of the world (photoLight; zero while it is off): x the
    // weather's veil (0 clear .. 1 a grey sky over broken cloud), y a street
    // lamp's classic ambient kept (kCameraLampAmbient), z a street lamp's
    // intensity gain (kCameraLampGain), w how far a low sun turns the upper
    // sky toward the zenith's blue.
    CameraLook = 90,
    // Shore water (the Graphics page's option, first the experiment
    // POSEIDON_XP_WATER; EngineGL33_Sea.cpp UploadLitSeaShore): x the shore
    // parts on (a bit mask: 1 shallow water, 2 surf foam, 4 wet
    // sand, 8 wave masking; 0 = off, which leaves every fragment as before),
    // y time (s, wrapped), z the sea's surface (m, with the wave), w the swash
    // line (m).
    Water2 = 91,
    // Lamp shadows (the Graphics page's option, first the experiment lane
    // xp-nightlight; zero while it is off, which leaves every fragment as
    // before): x 0 (the lane's window glow, not brought over), y the light
    // bounce's gain, z 1 while the combat shadow mask traces street lamps, w 0.
    XpNight = 92,
    // Volumetric clouds (the experiment POSEIDON_XP_CLOUDS, EngineGL33_XpClouds.cpp;
    // zero while it is off, which leaves every fragment as before): x 1 while
    // the dome and the sun disk take the volumetric clouds from xpClouds
    // (unit 17 during the sky pass) in place of the painted thick cloud, y and z
    // the density map's range where the painted cloud gives way, w the layer's
    // height over the camera per haze distance. Outside those draws x is 0, y
    // 1 / the shadow map's size while the clouds' shadow map is drawn (0 keeps
    // today's shadows), z the cloud base it lies on (m), w 0.
    XpClouds = 93,
    // The fire spread's slots follow the volumetric clouds' (fire-spread was
    // merged after the clouds and moved up by one).
    // The fire spread's scorched ground (POSEIDON_XP_FIRESPREAD; zero while
    // it is off or nothing has burnt, which leaves every fragment as before):
    // xy the burn map's south-west corner (m), z 1 / its extent (1/m), w 1
    // while the map is bound on kBurnMapUnit.
    BurnRect = 94,
    // The same atlas's layout (zero with BurnRect): x the burn rows' share of
    // its height, y the height grid's size in texels (0 = none; its rows
    // start where the burn rows end), z 1 / its width, w 1 / its height.
    BurnGround = 95,
    // The firelight's heat grids in the same atlas (zero with BurnRect;
    // EngineGL33_Lighting.cpp BuildFireHeat): x their size in texels (0 =
    // none; the ember grid in its first columns, the halo grid in the next as
    // many), y the v of their first row, z the fire's clock (s, wrapped), w 0.
    BurnHeat = 96,
    // The fire spread's plume shadow on the sun (FireSpreadWorld.hpp
    // GetPlumeShadow; zero while there is no plume, which leaves every
    // fragment as before): x the blobs in PlumeShadow (0 = none), y the gain
    // on their optical depth, zw 0.
    PlumeInfo = 97,
    // Two slots a blob (PlumeShadowSlots): xy its middle (world x, z), z its
    // height (world y), w its vertical optical depth; then x its sigma along
    // the wind, y across it (m), zw the wind's direction (x, z).
    PlumeShadow = 98,
    // The fire spread's own glow on its light's scale (zero with BurnRect):
    // x the rig's scale of a lux (CombatLights.hpp kWildfireRigPerLux times
    // CombatTuning::wildfire, the night's gain; the ember grid's scale), for
    // a glow drawn without the grids (a burning leaf's, plantEmberGlow), yzw 0.
    BurnLight = 114,
    // The fog in front of a translucent fragment (EngineGL33_PreFog.cpp,
    // TransFogGLSL): the opaque world is fogged before the translucent stage,
    // and every draw after it takes its own fog at its own depth from the
    // translucent fog volume on kTransFogUnit. x the volume's far end (m), y
    // its slice spacing k, z its slices, w 1 while the world's draws take it
    // (between the fog before the translucent stage and a vehicle interior, a
    // screen overlay or the end of the world; 0 leaves every fragment as
    // before).
    TransFog = 115,
    // x 1 / the frame target's width, y 1 / its height (gl_FragCoord to uv),
    // zw 0.
    TransFogScreen = 116,
    // The 3D viewport in the frame target's uv (x left, y bottom, z width, w
    // height): the volume's columns span it.
    TransFogRect = 117,
    Count = 118,
};
constexpr int PlumeShadowSlots = 16;
constexpr int MaxLights = 8;
constexpr int PlannedCount = Weather - Planned;
constexpr int SurfaceShCount = 6;
static_assert(LightPos == FogCap + 1, "LitConst slots out of order");
static_assert(LightColor == LightPos + MaxLights, "LitConst light ranges overlap");
static_assert(LightAmb == LightColor + MaxLights, "LitConst light ranges overlap");
static_assert(LightDir == LightAmb + MaxLights, "LitConst light ranges overlap");
static_assert(MatClass == LightDir + MaxLights, "LitConst material class follows the lights");
static_assert(Taa == MatClass + 1 && Pcss == Taa + 1, "LitConst sun shadow slots follow the material class");
static_assert(SkyRight == Pcss + 1, "LitConst sky slots follow the sun shadow ones");
static_assert(Sky == AtmoDome + 1 && SkyShadow == Sky + 1, "LitConst clouds slots follow the sky table's");
static_assert(SkySun == SkyShadow + 1 && Night == SkySun + 1, "LitConst night slots follow the clouds slots");
static_assert(Planned == Night + 1, "the planned padding follows the night slots");
static_assert(Weather == Planned + PlannedCount, "the weather follows the planned padding");
static_assert(Water0 == Weather + 1 && Water1 == Water0 + 1, "LitConst water slots follow the weather");
static_assert(Canopy == Water1 + 1, "the canopy follows the water slots");
static_assert(Detail == Canopy + 1, "the terrain detail follows the canopy");
static_assert(Haze == Detail + 1, "LitConst haze slot follows the terrain detail");
static_assert(Surface == Haze + 1, "the surface slots follow the haze");
static_assert(SurfaceCanopy == Surface + 1 && Surface2 == SurfaceCanopy + 1 && SurfaceSh == Surface2 + 1,
              "LitConst surface slots out of order");
static_assert(Surface3 == SurfaceSh + SurfaceShCount, "LitConst surface slots out of order");
static_assert(Camera == Surface3 + 1, "the camera slot follows the surface slots");
static_assert(CameraLook == Camera + 1, "the camera's look follows the camera slot");
static_assert(Water2 == CameraLook + 1, "the experimental water slot follows the camera's look");
static_assert(XpNight == Water2 + 1, "the xp-nightlight slot follows the experimental water slot");
static_assert(XpClouds == XpNight + 1, "the xp-clouds slot follows the xp-nightlight slot");
static_assert(BurnRect == XpClouds + 1, "the scorched ground's slot follows the xp-clouds slot");
static_assert(BurnGround == BurnRect + 1, "the scorched ground's atlas layout follows its rectangle");
static_assert(BurnHeat == BurnGround + 1, "the firelight's heat grids follow the atlas layout");
static_assert(PlumeInfo == BurnHeat + 1, "the plume shadow's slot follows the firelight's");
static_assert(PlumeShadow == PlumeInfo + 1, "the plume shadow's blobs follow its info slot");
static_assert(BurnLight == PlumeShadow + PlumeShadowSlots, "the fire's glow scale follows the plume shadow's blobs");
static_assert(TransFog == BurnLight + 1 && TransFogScreen == TransFog + 1 && TransFogRect == TransFogScreen + 1,
              "the translucent fog's slots follow the fire's glow scale");
static_assert(Count == TransFogRect + 1, "LitConst size out of sync");
} // namespace LitConst

// The slots allocated to features not yet in the block, so no two features
// take the same one. The per-draw slot comes first, next to the per-draw
// material and light slots. A feature that lands moves its rows into LitConst,
// declares them in LitConstantsBlock() (a slot below it that has not landed yet
// becomes a padding member there) and raises LitConst::Count, which the upload
// and the shaders follow. Landed so far: the material class at 58 and the
// weather at 73, the sky slots 61 to 67, the sun shadow slots 59 and 60, the
// clouds slots 68 and 69 (Sky, SkyShadow), the night slots 70 and 71 (SkySun,
// Night), the water slots 74 and 75, the canopy at 76 and the terrain detail
// at 77, so 72 is the padding member litPlanned; the haze at 78, the surface
// slots after it (79 to 88) and the photoreal camera at 89 and 90.
namespace LitConstPlanned
{
// 58: the wet weather's material class landed (LitConst::MatClass).
// 59, 60: the sun shadows landed (LitConst::Taa, LitConst::Pcss).
// 68, 69: the sky's clouds landed (LitConst::Sky, LitConst::SkyShadow).
// 70, 71: the night landed (LitConst::SkySun, LitConst::Night); 70 was
// free (the light list rides in litLightCount.yz, LitConst::LightCount).
constexpr int CombatShadow = 72; // combat: mask scale, strength, shadowed count
// 73: the wet weather landed (LitConst::Weather).
// 74, 75: the sea landed (LitConst::Water0, LitConst::Water1).
// 76: the canopy landed (LitConst::Canopy); 77: the terrain detail landed
// (LitConst::Detail); 78: the haze landed (LitConst::Haze).
constexpr int End = 79; // one past the last planned slot
static_assert(CombatShadow == LitConst::Planned && LitConst::PlannedCount == 1,
              "the planned slot between the night and the weather is the planned padding");
static_assert(End == LitConst::Haze + 1, "every planned slot above the padding has landed");
// std140 vec4 slots; GL 3.3 guarantees uniform blocks of 16384 bytes.
static_assert(End * 16 <= 16384 && LitConst::Count * 16 <= 16384,
              "LitConstants stays within the GL minimum uniform block size");
} // namespace LitConstPlanned

} // namespace Poseidon::gl33lighting

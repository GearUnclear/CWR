// Remastered lighting shaders: the sky piece of the fragment prelude
// (FragmentPiece::Sky, joined by RemasterFragmentCommon() in
// EngineGL33_LightingShaders.cpp): the sky light falling on a surface, the fog
// colour toward the sun, the sky table's lookups for the dome and the fog
// colour (aerial perspective) and the lit sky clouds. Sky lookups for
// reflections belong here too.

#include <PoseidonGL33/EngineGL33_Lighting.hpp>

namespace Poseidon::gl33lighting
{

const char kRemasterSkyGLSL[] = R"(
// The sun as the sky sees it. litSunDir and litSun carry the key light: the
// sun, or under the moon key (moonShadows; litNight.w its share, above 0)
// the moon, which the shadow map, the hills, the cloud shadows and the glossy
// highlight follow. The sky stays on the sun: the sky table and its aureole,
// the fog toward the sun, the warm side of the sky light on surfaces, the lit
// clouds and the sun disk read its direction and elevation from litSkySun,
// equal to the key slots' whenever the sun is the key. Its radiance is 0 under
// the moon key (the key needs the sun 3 degrees under the horizon, where the
// rig's sun is out).
vec3 skySunDir() { return litSkySun.xyz; }
float skySunElevation() { return litSkySun.w; }
vec3 skySunRadiance() { return litNight.w > 0.0 ? vec3(0.0) : litSun.rgb; }

// ---- Volumetric clouds (the experiment POSEIDON_XP_CLOUDS; EngineGL33_XpClouds.cpp) --
// While litXpClouds.x is 1 (the sky pass's dome and sun draws) the dome's
// clouds are the volumetric march's, on unit 17 at half the frame's width and
// height: rgb the light the clouds send toward the eye (linear, the dome's
// units), a the share of the clear sky behind them that still shows. Looked up
// by the view direction through the camera basis (unjittered), so the dome's
// TAA jitter does not move them.
#ifndef XP_CLOUDS_SAMPLER
#define XP_CLOUDS_SAMPLER
uniform sampler2D xpClouds; // unit 17 (kXpCloudsUnit)
#endif
vec4 xpCloudsToward(vec3 d) {
#ifdef CLOUD_AIR
    return g_airCloud; // the flying camera's pass (kCloudAirMain) has read them
#endif
    vec3 R = litSkyRight.xyz;
    vec3 U = litSkyUp.xyz;
    float fz = dot(d, litSkyFwd.xyz);
    if (fz <= 1e-4) return vec4(0.0, 0.0, 0.0, 1.0);
    vec2 n = vec2(dot(d, R) / max(dot(R, R), 1e-12), dot(d, U) / max(dot(U, U), 1e-12)) / fz;
    return texture(xpClouds, clamp(n * 0.5 + 0.5, vec2(0.0), vec2(1.0)));
}

// Irradiance from the sky hemisphere (and the ground below it) onto a surface
// with normal n. The horizon band is brighter, and takes the sky's colour,
// toward the sun; opposite the sun it keeps the cool zenith colour, so a low
// sun gives warm light and cool shade.
vec3 skyIrradiance(vec3 n) {
    float h = length(n.xz);
    vec3 sun = skySunDir();
    float sl = length(sun.xz);
    float toward = (h > 1e-3 && sl > 1e-3) ? 0.5 + 0.5 * dot(n.xz / h, sun.xz / sl) : 0.5;
    // The bounce takes the colour of the ground below: the rig's horizon holds
    // half the (neutral) ground bounce, so swap that half for the tinted one.
    vec3 ground = litGround.rgb * g_groundTint;
    vec3 horizon = mix(litHorizon.rgb, litHorizonSun.rgb, toward) + 0.5 * (ground - litGround.rgb);
    float t = clamp(n.y, -1.0, 1.0);
    return t >= 0.0 ? mix(horizon, litZenith.rgb, t) : mix(horizon, ground, -t);
}

// Fog toward the sun takes the sky dome's own sun glow (TLVertexTable::
// DoSkyLighting adds SunSkyColor * cos^6 to SkyColor, times the sky texture),
// so distant ground fades into the colour of the sky behind it instead of a
// flat band. Away from the sun this is exactly the classic fog colour.
vec3 fogColorToward(vec3 rel) {
    if (litFogSun.w < 0.5) return fogColor.rgb;
    float c = dot(rel * inversesqrt(max(dot(rel, rel), 1e-12)), skySunDir());
    float c2 = c * c;
    float glow = c > 0.0 ? c2 * c2 * c2 : 0.0;
    // At night with the cloud field the last of the dusk, far wider (skyNightField's
    // toward cubed, in display steps).
    if (litFogCap.w > 0.0) glow = mix(glow, (0.5 + 0.5 * c) * (0.5 + 0.5 * c), litFogCap.w);
    return min(fogColor.rgb + litFogSun.rgb * glow, max(litFogCap.rgb, fogColor.rgb));
}

// ---- The sky table (feature switch atmosphere) ------------------------------
// The sky-view table on unit 8 (Graphics/Remaster/Atmosphere.hpp; built on the
// GPU when the sun moves, EngineGL33_SkyTable.cpp), three regions side by side:
// Rayleigh plus multiple scattering with its phase, Mie single scattering
// without its phase (applied here per pixel, so the aureole around the sun
// stays sharp) and the azimuthal mean of each elevation row (rgb) with the
// row's mean of the original dome's sun-glow weight max(cos, 0)^6 (alpha).
// u = sqrt(azimuth from the sun / pi), v = 0.5 + 0.5 sign(l) sqrt(|l| / (pi / 2)).
// The radiance is per unit of solar irradiance: the dome and the fog scale it,
// row by row, to the original sky's brightness.
const float kSkyPi = 3.14159265;
// The cloud mask takes a sky texel brighter than its row's clearest texel as
// this white cloud over that clear sky.
const float kSkyCloudWhite = 0.92;

// The haze's phase (AtmosphereMiePhase): the broad lobe of asymmetry g
// (litSkyRight.w, atmo::kMieG) and the aureole's narrow peak round the sun
// (atmo::kMieAureoleG, kMieAureoleShare), so a low sun's glow gathers round
// the disc instead of spreading into a flat column down to the horizon.
const float kSkyAureoleG = 0.97;    // atmo::kMieAureoleG
const float kSkyAureoleShare = 0.3; // atmo::kMieAureoleShare
float skyMiePhase(float c) {
    float g = litSkyRight.w;
    float k = 3.0 / (8.0 * kSkyPi) * (1.0 - g * g) / (2.0 + g * g);
    float broad = k * (1.0 + c * c) / pow(max(1.0 + g * g - 2.0 * g * c, 1e-6), 1.5);
    float ga = kSkyAureoleG;
    float peak = (1.0 - ga * ga) / (4.0 * kSkyPi * pow(max(1.0 + ga * ga - 2.0 * ga * c, 1e-7), 1.5));
    return mix(broad, peak, kSkyAureoleShare);
}

// The table's v of an elevation (radians).
float skyRowV(float l) {
    return 0.5 + 0.5 * sign(l) * sqrt(abs(l) / (0.5 * kSkyPi));
}

// Unscaled sky radiance along the unit direction d with the haze's phase at the
// cosine c to the sun, and its elevation row's mean: rgb radiance, a the
// original dome's sun-glow weight.
vec3 skyRadianceAt(vec3 d, float c, out vec4 mean) {
    float l = asin(clamp(d.y, -1.0, 1.0));
    vec2 sh = skySunDir().xz;
    float sl = length(sh);
    float dl = length(d.xz);
    float cphi = (sl > 1e-4 && dl > 1e-4) ? dot(d.xz / dl, sh / sl) : 1.0;
    float phi = acos(clamp(cphi, -1.0, 1.0));
    const float n = 64.0; // texels per region (kSkyViewSize)
    float u = clamp(sqrt(phi / kSkyPi), 0.5 / n, 1.0 - 0.5 / n);
    float v = skyRowV(l);
    vec3 r = texture(skyLut, vec2(u / 3.0, v)).rgb;
    vec3 m = texture(skyLut, vec2((1.0 + u) / 3.0, v)).rgb;
    mean = texture(skyLut, vec2(2.5 / 3.0, v));
    return r + m * skyMiePhase(c);
}

vec3 skyRadiance(vec3 d, out vec4 mean) {
    return skyRadianceAt(d, dot(d, skySunDir()), mean);
}

// The clear sky along d at the original sky's brightness. The original sky of
// that elevation is baseDisp plus its sun glow glowDisp times the glow weight,
// capped at capDisp (display, as the dome's vertex colour and the fog colour
// toward the sun add it), so on average over a row the result keeps the
// original row's brightness. The table supplies how a direction differs from
// the mean of its row (the glow and the aureole toward the sun, the darker side
// away from it). litAtmoDome.w picks the hue: 0 keeps the original hue, relit
// by that brightness ratio alone; 1 takes the table's own hue. Both have the
// same brightness, so the blend moves the hue only (a channel-by-channel relight
// turned the pink horizon opposite a setting sun olive).
vec3 skyClear(vec3 d, vec3 baseDisp, vec3 glowDisp, vec3 capDisp) {
    vec4 mean;
    vec3 a = skyRadiance(d, mean);
    // Under the photoreal camera the table's own radiance at the rig's scale
    // (litCamera.z, LightRig::skyScale): the physical zenith-to-horizon and
    // sky-to-ground ratios, the table's hue.
    if (litCamera.x > 0.5) return a * litCamera.z;
    vec3 classicLin = toLinear(min(baseDisp + glowDisp * mean.a, capDisp));
    float rowLum = max(dot(mean.rgb, kLuma), 1e-8);
    vec3 relit = classicLin * (dot(a, kLuma) / rowLum);
    vec3 phys = a * (dot(classicLin, kLuma) / rowLum);
    return mix(relit, phys, litAtmoDome.w);
}

// Under the photoreal camera the sky's light, at the frame's pre-exposure
// (litCamera.w), rolls off softly from kCamSkyKnee toward kCamSkyCap (the
// curve's input; the cap shows at about 0.85 of white), hue kept
// (PhotoCamera.hpp kSkyRolloffKnee, kSkyRolloffCap): only the sun's disc
// clips, and the glow round a low sun is a smooth golden gradient instead of
// a ragged white plateau where the sky's clouds and the aureole crossed white.
// Toward the sun (the unit direction d) the cap rises to kCamSkySunCap, past
// white, as 1 / (1 + 2 (1 - cos) / kCamSkyGlowRad^2) (PhotoCamera.hpp
// kSkySunCap, kSkySunGlowRad, SkyRolloffToward): the sky round the sun burns
// white and its glare falls off smoothly; one cap everywhere drew a flat cream
// plateau out to about 2 degrees round a pale disc.
const float kCamSkyKnee = 1.2;      // kSkyRolloffKnee
const float kCamSkyCap = 2.4;       // kSkyRolloffCap
const float kCamSkySunCap = 10.0;   // kSkySunCap
const float kCamSkyGlowRad = 0.021; // kSkySunGlowRad
vec3 camSkyRolloff(vec3 lin, vec3 d) {
    if (litCamera.x < 0.5) return lin;
    float m = max(lin.r, max(lin.g, lin.b)) * max(litCamera.w, 1e-6);
    if (m <= kCamSkyKnee) return lin;
    float glow = 1.0 / (1.0 + 2.0 * (1.0 - clamp(dot(d, skySunDir()), -1.0, 1.0)) / (kCamSkyGlowRad * kCamSkyGlowRad));
    float r = kCamSkyCap + (kCamSkySunCap - kCamSkyCap) * glow - kCamSkyKnee;
    return lin * ((kCamSkyKnee + r * (1.0 - exp(-(m - kCamSkyKnee) / r))) / m);
}

// The camera's look of the clear sky (litCameraLook; identity while the camera
// is off) along the unit direction d, on its linear light:
//   - by day the haze's bright band: within about 6 degrees of the horizon the
//     sky goes paler and brighter than the zenith, as a real clear sky does
//     (the table's thin haze left a desert horizon nearly as saturated as its
//     zenith);
//   - a low sun (litCameraLook.w) turns the upper sky toward the zenith's
//     blue (the table's own zenith hue), which the haze otherwise greyed at
//     sunset, and at twilight the band along the horizon is brighter and
//     warmer toward the sun's bearing, dimmer away from it;
//   - by day, above that band, the clear blue a camera renders (camSkyDeepen);
//   - the weather's veil (litCameraLook.x): a pale grey layer over the blue,
//     the broken cloud of an overcast day rather than a clear one.
// The clear day's blue (PhotoCamera.hpp kCameraDaySkyDeep, DaySkyDeepen): the
// clear sky's chroma about its luminance, in linear light (same luminance, same
// dominant hue), times 1 + kCamSkyDeep * w, no channel under kCamSkyDeepFloor
// of the luminance. The table's sky has the real sky's chromaticity, which the
// hue-keeping curve keeps exactly; a camera's per-channel film curve deepens
// it, and without that the noon zenith over a bright plain read as slate.
const float kCamSkyDeep = 0.65;      // kCameraDaySkyDeep
const float kCamSkyDeepFloor = 0.25; // kCameraDaySkyFloor
vec3 camSkyDeepen(vec3 a, float w) {
    float l = dot(a, kLuma);
    float lo = min(a.r, min(a.g, a.b));
    if (w <= 0.0 || l <= 1e-8 || lo >= l) return a;
    float s = max(1.0, min(1.0 + kCamSkyDeep * clamp(w, 0.0, 1.0), (1.0 - kCamSkyDeepFloor) * l / (l - lo)));
    return vec3(l) + (a - vec3(l)) * s;
}
// The cosine of the angle from the sun with the height above the sun counted
// kCamGlowFlat times (PhotoCamera.hpp kLowSunGlowFlat, LowSunGlowCos): the
// low sun's warm glow lies along the horizon.
const float kCamGlowFlat = 3.0; // kLowSunGlowFlat
float camLowSunGlowCos(vec3 d) {
    vec3 s = skySunDir();
    float es = asin(clamp(s.y, -1.0, 1.0));
    float ed = asin(clamp(d.y, -1.0, 1.0));
    float e = min(es + max(ed - es, 0.0) * kCamGlowFlat, 1.5707963);
    vec2 sh = s.xz, dh = d.xz;
    float cAz = (dot(sh, sh) > 1e-8 && dot(dh, dh) > 1e-8) ? dot(normalize(dh), normalize(sh)) : 1.0;
    return sin(es) * sin(e) + cos(es) * cos(e) * cAz;
}
vec3 camSkyLook(vec3 a, vec3 d) {
    if (litCamera.x < 0.5) return a;
    float e = max(d.y, 0.0);
    float lum = dot(a, kLuma);
    float sunEl = skySunElevation();
    float day = smoothstep(8.0, 25.0, sunEl);
    float band = exp(-e / 0.16) * day;
    a = mix(a, vec3(lum), 0.6 * band) * (1.0 + 0.45 * band);
    // DaySkyDeepWeight: by day, above the horizon band, out of the sun's glow,
    // not under the weather's veil.
    a = camSkyDeepen(a, day * smoothstep(0.03, 0.4, e) * (1.0 - clamp(litCameraLook.x, 0.0, 1.0)) *
                            (1.0 - smoothstep(0.86, 0.985, dot(d, skySunDir()))));
    float low = litCameraLook.w;
    if (low > 0.0) {
        vec4 mz;
        vec3 zen = skyRadiance(vec3(0.0, 1.0, 0.0), mz);
        vec3 zc = zen / max(dot(zen, kLuma), 1e-8);
        float l = dot(a, kLuma);
        // Away from the sun's glow (none within about 10 degrees of it, all
        // from 30, so the golden aureole stays golden). The height above the
        // sun counts kCamGlowFlat times (PhotoCamera.hpp LowSunGlowCos): the
        // warm glow is a band along the horizon round the sun's bearing, not
        // a disc round the sun (at a sunrise over a ridge a golden
        // disc reached more than half the sky's height).
        float away = 1.0 - smoothstep(0.86, 0.985, camLowSunGlowCos(d));
        // Over the lowest 30 degrees, so the warm horizon band fades into the
        // blue above it without an upper edge (a 3 to 27 degree ramp read as
        // a painted stripe at the blue hour).
        a = mix(a, zc * l, low * away * smoothstep(0.0, 0.5, e));
        // The twilight belt: with the sun from 5 degrees up to 10 under the
        // horizon, within about 5 degrees of the horizon.
        vec2 sh = skySunDir().xz, dh = d.xz;
        float cAz = (dot(sh, sh) > 1e-8 && dot(dh, dh) > 1e-8) ? dot(normalize(dh), normalize(sh)) : 0.0;
        float tw = smoothstep(-10.0, -6.0, sunEl) * (1.0 - smoothstep(0.0, 5.0, sunEl));
        // Falling off over about 10 degrees (it read as a stripe at 5).
        float belt = exp(-e / 0.18) * tw;
        float az = pow(max(cAz, 0.0), 6.0);
        a *= 1.0 + belt * (1.1 * az - 0.45);
        // The afterglow spreads upward: the warm horizon light of this
        // azimuth carried up over about 12 degrees, so the table's thin
        // orange band grades into the lilac instead of ending in an edge. The
        // haze's phase is this pixel's own angle to the sun: the horizon's
        // would carry the aureole of a sun on the horizon up too, a bright
        // column over the sun to the top of the frame (Atmosphere.hpp
        // SkyAfterglow).
        if (tw > 0.0 && e > 0.0) {
            vec4 mh;
            vec3 hc = skyRadianceAt(normalize(vec3(d.x, 0.012, d.z)), dot(d, skySunDir()), mh);
            a += hc * (0.4 * tw * exp(-e / 0.2) * smoothstep(0.0, 0.04, e) * (0.5 + 0.5 * az));
        }
        a = mix(a, a * vec3(1.15, 0.95, 0.8), belt * az * 0.5);
    }
    a = max(a, vec3(0.0));
    float veil = litCameraLook.x;
    if (veil > 0.0) a = mix(a, vec3(dot(a, kLuma) * 1.35) * vec3(0.97, 1.0, 1.04), 0.75 * veil);
    return a;
}

// Linear sky radiance to the display, with the sky's own saturation
// (litAtmoGlow.w; the dome and the fog colour only).
vec3 skyDisplay(vec3 lin) {
    // Under the photoreal camera the sky is scene light too (the camera's
    // curve rolls off the glow around the sun).
    vec3 disp = litCamera.x > 0.5 ? toDisplay(max(lin, vec3(0.0))) : toDisplay(tonemapNeutral(lin));
    return max(mix(vec3(dot(disp, kLuma)), disp, litAtmoGlow.w), vec3(0.0));
}

// Aerial perspective: distant geometry fades into the clear sky just above the
// horizon in its own azimuth, at the brightness of the original fog colour with
// its glow toward the sun (fogColorToward's terms). Under an overcast deck
// (litAtmo.y) it keeps the classic fog colour.
vec3 atmoFogColor(vec3 rel, vec3 classicFog) {
    vec3 d = rel * inversesqrt(max(dot(rel, rel), 1e-12));
    vec3 h = vec3(d.x, clamp(d.y, 0.0, 0.25) * 0.5 + 0.015, d.z);
    h *= inversesqrt(max(dot(h, h), 1e-12));
    vec3 glow = litFogSun.w > 0.5 ? litFogSun.rgb : vec3(0.0);
    vec3 disp = skyDisplay(camSkyRolloff(camSkyLook(skyClear(h, fogColor.rgb, glow, max(litFogCap.rgb, fogColor.rgb)), h), h));
    disp = mix(disp, classicFog, litAtmo.y);
    return mix(classicFog, disp, litAtmo.z);
}

// ---- Lit sky clouds (feature switch litClouds; SkyDensity.hpp) --------------
// The sky's painted clouds read as a density field (the cloud-density map on
// unit 9, skyCloudDensity). A short march from a sky pixel toward the sun gives
// the cloud the sunlight crosses before it reaches the pixel; the difference to
// the pixel's own density is relief, mean-free over a field (the sky keeps its
// brightness): sun-facing edges lit and warm, the far side shaded. Thin rims
// facing a nearby sun get a forward-scattered silver lining, thick cloud in
// front of the sun goes dark, and under an overcast deck the dark lumps deepen
// into bellies. Relief and lining are on luminance, tinted only by the sun's
// colour. Every term is the low sun's: all of them fade out together between
// kLitCloudFadeStartDeg and kLitCloudFadeEndDeg, so from there up the terms are
// identity (SkyDensity.hpp LitCloudTerms). At midday the relief embossed the
// painted sky with colour fringes, and the darkening against the sun left on
// its own made the sky only darker.
const float kLitCloudRelief = 1.8;        // kLitCloudRelief
const float kLitCloudSilver = 1.0;        // kLitCloudSilver
const float kLitCloudStepDeg = 1.2;       // kLitCloudStepDeg
const float kLitCloudFadeStartDeg = 25.0; // kLitCloudFadeStartDeg
const float kLitCloudFadeEndDeg = 45.0;   // kLitCloudFadeEndDeg
const float kLitCloudSilverLight = 1.2;   // the lining's light, in the cloud's own luminance

// The sun's light on a sky cloud seen along the unit direction v: x the
// luminance gain, y how far its colour goes toward the sun's, z the silver
// lining (in the cloud's own luminance), w where it applies (the map has cloud
// there, times litSky.x). `d` is the density here, `tau` the mean density
// toward the sun, `feature`, `dark` and `deck` the pixel's broken cloud,
// darkness and deck weight.
vec4 litCloudTerms(vec3 v, float d, float tau, float feature, float dark, float deck) {
    vec3 l = skySunDir();
    float cosT = dot(v, l);
    // Overcast flattens the direct part: the light inside a deck is diffuse.
    float direct = smoothstep(-0.06, 0.04, l.y) * mix(0.45, 1.0, clamp(litSky.w, 0.0, 1.0));
    float relief = clamp((d - tau) * kLitCloudRelief, -0.35, 0.8);
    float gain = 1.0 + relief * direct;
    gain *= 1.0 + (0.55 - dark) * 0.7 * deck;
    gain *= 1.0 - 0.35 * pow(max(cosT, 0.0), 6.0) * smoothstep(0.35, 0.9, feature) * direct;
    float warm = clamp(relief, 0.0, 1.0) * direct;
    // The rim is where the density falls off toward the sun; Henyey-Greenstein
    // (g 0.8) relative to its peak toward the sun.
    float rim = clamp((d - tau) * 3.0, 0.0, 1.0) * (1.0 - 0.5 * d);
    float hg = 0.008 / pow(max(1.64 - 1.6 * cosT, 1e-4), 1.5); // 1 toward the sun
    float silver = hg * rim * kLitCloudSilver * direct;
    // All of it fades with the low sun, the darkening against the sun and the
    // bellies included: identity from kLitCloudFadeEndDeg up.
    float lowSun = 1.0 - smoothstep(kLitCloudFadeStartDeg, kLitCloudFadeEndDeg, skySunElevation());
    return vec4(mix(1.0, gain, lowSun), warm * lowSun, silver * lowSun, litSky.x * smoothstep(0.02, 0.25, d));
}

// A cloud's light (linear) under those terms.
vec3 litCloudLight(vec3 lin, vec4 t) {
    if (t.w <= 0.0) return lin;
    vec3 sun = skySunRadiance();
    float sl = dot(sun, kLuma);
    vec3 sunC = sl > 1e-5 ? sun / sl : vec3(1.0); // unit luminance
    vec3 lit = lin * (t.x * mix(vec3(1.0), sunC, 0.85 * t.y));
    lit += sunC * (max(dot(lin, kLuma), 0.02) * t.z * kLitCloudSilverLight);
    return mix(lin, lit, t.w);
}

// The same over a pre-lit colour (display), where the sky table does not shade
// it: a colour pushed past white goes toward white rather than clipping
// channel by channel (clipped channels made colour fringes).
vec3 litCloudsOverClassic(vec3 disp, vec4 t) {
    if (t.w <= 0.0) return disp;
    vec3 c = toDisplay(litCloudLight(toLinear(disp), t));
    float peak = max(c.r, max(c.g, c.b));
    if (peak > 1.0) c = mix(c / peak, vec3(1.0), clamp((peak - 1.0) * 0.5, 0.0, 1.0));
    return c;
}

// The terms for a dome pixel at its (turned) texture coordinate. The march
// steps the view ray toward the sun and maps each step through the dome's own
// mapping, relative to the pixel's mesh coordinate, so it is continuous across
// the dome's coarse triangles (screen-space derivatives jump at their edges).
vec4 litCloudTermsDome(vec2 uv) {
    // Off, or a sun so high the terms are identity: no march.
    if (litSky.x <= 0.0 || skySunElevation() >= kLitCloudFadeEndDeg) return vec4(1.0, 0.0, 0.0, 0.0);
    vec4 m = textureLod(skyDensity, uv, 0.0);
    float d = skyCloudDensity(m);
    if (d <= 0.02) return vec4(1.0, 0.0, 0.0, 0.0);
    vec3 v = vWorldRel * inversesqrt(max(dot(vWorldRel, vWorldRel), 1e-12));
    vec3 l = skySunDir();
    vec3 t = l - v * dot(v, l);
    float tl = length(t);
    t = tl > 1e-4 ? t / tl : vec3(0.0, 1.0, 0.0);
    vec2 uvA = skyDomeUv(v);
    float tau = 0.0;
    float wsum = 0.0;
    for (int k = 1; k <= 6; ++k) {
        float fk = float(k);
        float a = radians(kLitCloudStepDeg) * fk * (0.5 + 0.5 * fk);
        vec2 duv = skyDomeUv(v * cos(a) + t * sin(a)) - uvA;
        duv.x -= floor(duv.x + 0.5);
        float wk = 1.0 / fk;
        tau += wk * skyCloudDensity(textureLod(skyDensity, uv + duv, 0.0));
        wsum += wk;
    }
    float deck = m.g * (1.0 - smoothstep(0.35, 0.75, litSky.w));
    return litCloudTerms(v, d, tau / wsum, m.r * (0.75 + 0.25 * m.b), m.b, deck);
}

// The terms for a sky cloud sheet (DrawClouds' billboards), whose own texture
// alpha is its density: the march runs in its texture toward the sun, whose
// direction there comes from a small step of the view ray toward the sun on
// the screen through the texture's screen-space derivatives (the sheets are
// flat, so these are smooth).
vec4 litCloudTermsSheet(float alpha) {
    vec2 dUVdx = dFdx(vUV0);
    vec2 dUVdy = dFdy(vUV0);
    if (litSky.x <= 0.0 || skySunElevation() >= kLitCloudFadeEndDeg || alpha <= 0.02) return vec4(1.0, 0.0, 0.0, 0.0);
    vec3 v = vWorldRel * inversesqrt(max(dot(vWorldRel, vWorldRel), 1e-12));
    vec3 l = skySunDir();
    vec3 t = l - v * dot(v, l);
    float tl = length(t);
    vec2 dir = vec2(0.0);
    if (tl > 1e-4) {
        vec3 v2 = normalize(v + t * (0.01 / tl));
        vec3 R = litSkyRight.xyz;
        vec3 U = litSkyUp.xyz;
        vec3 F = litSkyFwd.xyz;
        vec2 n1 = vec2(dot(v, R) / max(dot(R, R), 1e-12), dot(v, U) / max(dot(U, U), 1e-12)) / max(dot(v, F), 1e-4);
        vec2 n2 = vec2(dot(v2, R) / max(dot(R, R), 1e-12), dot(v2, U) / max(dot(U, U), 1e-12)) / max(dot(v2, F), 1e-4);
        // Pixels per NDC unit go as tan(fov / 2) on each axis (square pixels).
        vec2 dPix = (n2 - n1) * vec2(length(R), length(U));
        vec2 duv = dUVdx * dPix.x + dUVdy * dPix.y;
        float len = length(duv);
        dir = len > 1e-9 ? duv / len : vec2(0.0);
    }
    float tau = 0.0;
    float wsum = 0.0;
    for (int k = 1; k <= 6; ++k) {
        float fk = float(k);
        float wk = 1.0 / fk;
        tau += wk * textureGrad(tex0, vUV0 + dir * (0.025 * fk * (0.5 + 0.5 * fk)), dUVdx, dUVdy).a;
        wsum += wk;
    }
    return litCloudTerms(v, alpha, tau / wsum, alpha, 0.0, 0.0);
}

// The sky dome under the original sky texture's clouds. The clear part of the
// texture (a painted gradient) becomes the table's sky at the brightness of the
// texture's clearest texel in the same row under the original dome light and
// its sun glow; its clouds stay as a mask (brighter than that texel by more
// than the dead zone litAtmo.w, or the overcast deck) and are lit by the sun
// seen from the cloud deck plus the sky above, with forward scattering toward
// the sun, and with lit clouds on (litSky.x) their relief and lining on top.
// `classic` is the original dome colour, which the night fade (litAtmo.x)
// returns to.
// Under the photoreal camera the painted clouds' texel is a cubic B-spline of
// the texture: the bilinear filter's kinks gave their edges stair steps,
// hidden in the original's pale wash, plain against the camera's deep blue.
vec4 camCloudTexel(vec4 t0) {
    if (litCamera.x < 0.5) return t0;
    // A cubic B-spline over the texel grid (four bilinear taps): smooth to
    // the second derivative, where the bilinear filter's kinks at every texel
    // edge turned the cloud mask's threshold into stair steps when the dome
    // magnifies the texture.
    vec2 size = vec2(textureSize(tex0, 0));
    vec2 p = vUV0 * size - 0.5;
    vec2 f = fract(p);
    vec2 base = p - f;
    vec2 f2 = f * f, f3 = f2 * f;
    vec2 w0 = (1.0 - 3.0 * f + 3.0 * f2 - f3) / 6.0;
    vec2 w1 = (4.0 - 6.0 * f2 + 3.0 * f3) / 6.0;
    vec2 w2 = (1.0 + 3.0 * f + 3.0 * f2 - 3.0 * f3) / 6.0;
    vec2 w3 = f3 / 6.0;
    vec2 g0 = w0 + w1, g1 = w2 + w3;
    vec2 h0 = (base - 0.5 + w1 / g0) / size;
    vec2 h1 = (base + 1.5 + w3 / g1) / size;
    vec4 a = texture(tex0, vec2(h0.x, h0.y)) * g0.x + texture(tex0, vec2(h1.x, h0.y)) * g1.x;
    vec4 b = texture(tex0, vec2(h0.x, h1.y)) * g0.x + texture(tex0, vec2(h1.x, h1.y)) * g1.x;
    return a * g0.y + b * g1.y;
}

// The grey deck's cloud base under the camera (PhotoCamera.hpp kDeckRelief,
// kDeckDark, kDeckFromSin, kDeckFullSin, kDeckRainDark).
const float kCamDeckRelief = 2.4;
const float kCamDeckDark = 0.5;
const float kCamDeckFromSin = 0.12;
const float kCamDeckFullSin = 0.3;
const float kCamDeckRainDark = 0.4;

// The night sky behind the cloud field's clouds (the sky table is off then):
// classic, the original dome's brightness without its painted clouds, in a night blue
// that deepens toward the zenith, and the field's clouds over it.
const float kNightAir = 0.6; // EngineGL33_CloudField.cpp: the night sky's own light over the original's
const float kNightDusk = 9.0; // the dusk's last band over the night sky's own light
vec3 skyNightField(vec3 d, vec3 classic) {
    vec3 c = toLinear(clamp(classic, 0.0, 1.0));
    if (litCamera.x > 0.5)
        c = max(dot(c, kLuma), kNightAir * dot(litZenith.rgb, kLuma)) * mix(vec3(0.80, 0.98, 1.45), vec3(0.45, 0.68, 1.35), sqrt(clamp(d.y, 0.0, 1.0)));
    // The last of the dusk: a band along the sun's horizon, teal over amber,
    // gone when the sun is 15 degrees down.
    if (litCamera.x > 0.5) {
        vec2 h = d.xz * inversesqrt(max(dot(d.xz, d.xz), 1e-6)), s = skySunDir().xz;
        float toward = 0.5 + 0.5 * dot(h, s * inversesqrt(max(dot(s, s), 1e-6)));
        float y = max(d.y, 0.0);
        vec3 band = vec3(0.35, 0.95, 1.50) * (exp(-y / 0.28) - 0.75 * exp(-y / 0.10)) + vec3(4.6, 1.7, 0.10) * exp(-y / 0.12);
        c += band * (kNightDusk * dot(litZenith.rgb, kLuma) * smoothstep(-15.0, -8.0, skySunElevation()) * (0.12 + 0.88 * toward * toward * toward));
    }
    vec4 v = xpCloudsToward(d);
    return toDisplay(c * v.a + v.rgb);
}

vec3 shadeSkyDome(vec4 t0, vec3 classic) {
    bool field = litXpClouds.x > 1.5; // the cloud field draws every cloud: the painted ones go
    // What is left of the painted sky is its one mean colour (the fog's), the
    // haze behind the field's clouds; so nothing of it is read.
    t0 = field ? vec4(litFogCap.rgb, 1.0) : camCloudTexel(t0);
    vec3 d = vWorldRel * inversesqrt(max(dot(vWorldRel, vWorldRel), 1e-12));
    float lumT = dot(t0.rgb, kLuma);
    float bg = lumT;
    vec3 bgC = t0.rgb;
    float rowSum = lumT;
    for (int k = 1; k < 12 && !field; ++k) {
        vec3 s = texture(tex0, vec2(vUV0.x + float(k) / 12.0, vUV0.y)).rgb;
        float ls = dot(s, kLuma);
        rowSum += ls;
        if (ls < bg) {
            bg = ls;
            bgC = s;
        }
    }
    if (field) rowSum = 12.0 * lumT;
    float local = field ? 0.0 : clamp((lumT - bg - litAtmo.w) / max(kSkyCloudWhite - bg, 0.08), 0.0, 1.0);
    // The volumetric clouds take the painted thick broken cloud's place (where
    // the density map's broken cloud, the deck left out, reaches litXpClouds.y
    // to .z, as the march's cover does, squared: thin cover gives the march
    // only small puffs), as far as the march's clouds do not fade into the
    // haze at that elevation (litXpClouds.w: the layer's height over the
    // camera per haze distance), so the far painted cloud stays toward the
    // horizon; the painted thin cloud, the cirrus and an overcast deck stay.
    // The march's clouds go over it below.
    bool xpVol = litXpClouds.x > 0.5;
    float cloud = max(local, litAtmo.y);
    if (xpVol && !field) {
        vec4 xm = textureLod(skyDensity, vUV0, 0.0);
        float cb = xm.r * (0.75 + 0.25 * xm.b) * (1.0 - xm.g * (1.0 - smoothstep(0.35, 0.75, litSky.w)));
        float sw = smoothstep(litXpClouds.y, litXpClouds.z, cb);
        float near = exp(-litXpClouds.w / max(d.y, 0.01));
        cloud = max(local * (1.0 - sw * sw * near), litAtmo.y);
    }
    vec3 a = skyClear(d, bgC * litAtmoDome.rgb, bgC * litAtmoGlow.rgb, bgC);
    float c = dot(d, skySunDir());
    const float g = 0.6; // forward scattering of a thin cloud deck
    float hg = (1.0 - g * g) / (4.0 * kSkyPi * pow(max(1.0 + g * g - 2.0 * g * c, 1e-4), 1.5));
    float dirTerm = mix((0.3 + 2.0 * hg) / 0.46, 1.0, 0.8 * litAtmo.y);
    // The sky light on the clouds takes the colour of the sky above them (the
    // table's row mean 35 degrees up).
    vec3 above = texture(skyLut, vec2(2.5 / 3.0, skyRowV(0.61))).rgb;
    vec3 skyTint = above / max(dot(above, kLuma), 1e-8);
    // The original dome light of this row with its sun glow at the row's mean
    // weight: the clouds keep the original brightness on average, as the clear
    // sky does (litAtmoCloudSun is scaled to the dome light without the glow).
    float rowGlow = texture(skyLut, vec2(2.5 / 3.0, skyRowV(asin(clamp(d.y, -1.0, 1.0))))).a;
    vec3 rowLight = toLinear(min(litAtmoDome.rgb + litAtmoGlow.rgb * rowGlow, vec3(1.0)));
    float rowLum = max(dot(rowLight, kLuma), 1e-5);
    // (Under the photoreal camera the clouds' light is the rig's, litAtmoCloudSun,
    // with no row brightness of the original.)
    float gain = litCamera.x > 0.5 ? 1.0 : rowLum / max(dot(toLinear(litAtmoDome.rgb), kLuma), 1e-5);
    vec3 light = (litAtmoCloudSun.rgb * dirTerm + litAtmoCloudSun.w * skyTint) * gain;
    vec3 texLin = toLinear(t0.rgb);
    // A cloud's own colour: the texel taken out of the clear sky behind it by
    // the mask's alpha, so a faint cirrus is a white cloud at a low cover (the
    // texel is mostly the sky behind it) and a thick cloud keeps the texture's
    // shading; the overcast deck keeps the texture's grey.
    float alpha = (lumT - bg) / max(kSkyCloudWhite - bg, 0.08);
    vec3 cloudDisp = clamp(bgC + (t0.rgb - bgC) / max(alpha, 0.05), 0.0, 1.0);
    vec3 cloudTex = mix(toLinear(cloudDisp), texLin, litAtmo.y);
    float shade = dot(cloudTex, kLuma);
    float whiteLin = pow(kSkyCloudWhite, 2.2);
    vec3 cPhys = mix(vec3(shade * 0.8 / whiteLin), vec3(shade * 1.25), litAtmo.y) * light;
    vec3 cRelit = cloudTex * rowLight * (dot(light, kLuma) / rowLum);
    vec3 cloudLin = mix(cRelit, cPhys, litAtmoDome.w);
    // Lit clouds: the relief and lining of the density map's clouds, on the
    // cloud and on the sky behind it alike (the map also finds the faint bluish
    // streaks the mask leaves as sky).
    if (litSky.x > 0.0) {
        // (Under the field there is no painted cloud to light.)
        vec4 lc = field ? vec4(1.0, 0.0, 0.0, 0.0) : litCloudTermsDome(vUV0);
        a = litCloudLight(a, lc);
        cloudLin = litCloudLight(cloudLin, lc);
    }
    // The camera's look of the clear sky; under the weather's veil the clouds
    // go a softer, greyer white too (less contrast against the paled sky).
    if (litCamera.x > 0.5) {
        a = camSkyLook(a, d);
        float cl = dot(cloudLin, kLuma);
        cloudLin = mix(cloudLin, vec3(cl * 0.92), 0.5 * litCameraLook.x);
        // A full grey deck shows its cloud base: the painted deck's light
        // relative to its row's mean deepens (darker lumps, brighter thin
        // parts) and the deck darkens, above the horizon's band only (a
        // near-white sheet made a rain day read as dry mist). By day only (a
        // night deck keeps the earlier look).
        float deck = litAtmo.y * litCameraLook.x * smoothstep(kCamDeckFromSin, kCamDeckFullSin, d.y) *
                     smoothstep(-6.0, 2.0, skySunElevation());
        if (deck > 0.0) {
            float rel = clamp(shade / max(pow(rowSum / 12.0, 2.2), 1e-4), 0.25, 3.0);
            // Under rain the deck is a heavier, darker nimbostratus (litWeather.y,
            // the rain's density while the wet weather runs).
            float rainDeck = 1.0 - kCamDeckRainDark * clamp(litWeather.y, 0.0, 1.0);
            cloudLin *= pow(rel, kCamDeckRelief * deck) * mix(1.0, kCamDeckDark * rainDeck, deck);
        }
    }
    // The volumetric clouds over the clear sky, in linear light.
    if (xpVol) {
        vec4 v = xpCloudsToward(d);
        a = a * v.a + v.rgb;
        cloudLin = cloudLin * v.a + v.rgb;
    }
    // Cover over clear sky in display space, where the mask measured it: a
    // faint cloud keeps about the texture's own contrast (mixed in linear light
    // the texture's faint blotches read 40 % stronger than in the original).
    vec3 disp = mix(skyDisplay(camSkyRolloff(a, d)), skyDisplay(camSkyRolloff(cloudLin, d)), cloud);
    // Under the photoreal camera the night the table fades into is the
    // original dome's brightness in a night blue (its dusk red under the
    // physical twilight turned the blue hour's zenith mauve).
    if (field) classic = litAtmo.x < 1.0 ? skyNightField(d, classic) : classic;
    else if (litCamera.x > 0.5) classic = toDisplay(dot(toLinear(classic), kLuma) * vec3(0.62, 0.86, 1.6));
    return mix(classic, disp, litAtmo.x);
}

// The clear sky a mirror-like surface reflects along the unit direction r
// (above the horizon), display. It is the sky the player sees: without the sky
// table the fog colour with its sun glow (fogColorToward, the original sky
// behind the horizon); with it, the table's sky in that direction at that
// brightness, as the dome draws it, and the classic colour again under an
// overcast deck (litAtmo.y) and as the table fades out at night (litAtmo.x).
vec3 skyReflection(vec3 r) {
    vec3 classic = fogColorToward(r);
    if (litAtmo.x <= 0.0) return classic;
    vec3 glow = litFogSun.w > 0.5 ? litFogSun.rgb : vec3(0.0);
    vec3 disp = skyDisplay(camSkyRolloff(camSkyLook(skyClear(r, fogColor.rgb, glow, max(litFogCap.rgb, fogColor.rgb)), r), r));
    disp = mix(disp, classic, litAtmo.y);
    return mix(classic, disp, litAtmo.x);
}
)";

} // namespace Poseidon::gl33lighting

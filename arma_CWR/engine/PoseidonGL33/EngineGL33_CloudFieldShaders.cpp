// The cloud field's shaders (EngineGL33_CloudField.cpp runs them and says what
// they do). No GL code, so the unit tests compile the sources the engine builds.

#include <PoseidonGL33/EngineGL33_Lighting.hpp>

#include <string>

namespace Poseidon::gl33lighting
{

namespace
{

// ---- Inputs of the march and the shadow pass ----------------------------------
const char kCloudFieldHead[] = R"(#version 330 core
in vec2 vUV;
uniform sampler3D cfShape;  // r billows, g soft lumps, tileable
uniform sampler3D cfDetail; // small round bumps, tileable
uniform sampler2D cfField;  // CloudField.hpp: r cells, g patches, b tallness, a high fibres
uniform sampler2D cfCells;  // its r and b alone, and its g: what every step reads (a card filters
uniform sampler2D cfPatch;  // four channels of 16 bits at half the speed)
uniform sampler2D skyLut;   // unit 8: the sky table (the world's binding)
uniform vec4 cfRight;       // xyz camera right * tan(fov x / 2), w 2 / the full width
uniform vec4 cfUp;          // xyz camera up * tan(fov y / 2), w 2 / the full height
uniform vec4 cfFwd;         // xyz camera forward
uniform vec4 cfGrid;        // xy the pixel of each block marched this frame, z the block's side, w the frame's turn
uniform vec4 cfLayer;       // x cloud base (m ASL), y slab thickness (m), z extinction (1/m), w haze distance (m)
uniform vec4 cfWeather;     // x the field's threshold, y cover, z deck, w storm
uniform vec4 cfForm;        // x tallest cloud (share of the slab), y billows, z detail, w high thin cloud
uniform vec4 cfDrift;       // xy the first tile's drift, zw the second's (m, wrapped)
uniform vec4 cfBoil;        // x the noise's slow rise (m, wrapped), y a marched pixel's angle (rad), z how fast a long walk's strides grow (a step each)
uniform vec4 cfSunLow;      // rgb the sun at the cloud base (linear, a white surface's light), w its gain
uniform vec4 cfSunHigh;     // rgb the sun at the cloud tops, w the sky light's gain
uniform vec4 cfKey;         // xyz toward the light of the hour (the sun, at night the moon), w the share of the twilight's glow
uniform vec4 cfNight;       // rgb the night sky's light on the clouds, w its share against the day's
uniform vec4 cfCost;        // the quality's: x the march's most steps, y its sun samples, z the footprint where the fine bumps end (m), w the lowest ray marched (d.y)
uniform vec4 cfShadow;      // the shadow pass only: x the map's size (m, it wraps), y its steps, z its texel (m), w this frame's share in the map
layout(location = 0) out vec4 fragColor; // rgb the clouds' light toward the eye (linear), a the sky's transmittance
#ifndef CLOUD_ONE
layout(location = 1) out vec4 fragFar;   // the march's: x how far off the cloud is (m) times its cover, y its cover (the thin high cloud counts where it shows), zw where its ray met the first cloud and left the last (m)
#endif
)";

// ---- The density ---------------------------------------------------------------
const char kCloudFieldDensity[] = R"(
const float kPi = 3.14159265;
const float kTile1 = 40960.0;     // kCloudFieldTile
const float kTile2 = 15360.0;     // kCloudFieldTile2
const float kShare2 = 0.3;        // kCloudFieldShare2
const float kShapeTile = 2560.0;  // m, a whole share of kTile1 (the drift wraps there)
const float kMidTile = 853.3333;  // m, likewise
const float kDetailTile = 320.0;  // m, likewise
const float kFineTile = 106.6667; // m, likewise
const float kRise = 2.4;          // from a cloud's outline to its heart, per share of the field
const float kSlope = 700.0;       // m, about how far in from the outline that heart lies
const float kThrough = 0.22;      // kCloudFieldThrough
const float kVeilHeight = 8000.0; // m, the thin high cloud
const float kCurve = 7.85e-8;     // 1 / (2 earth radii): how far cloud sinks under the horizon

// One column of the field from its two tiles: x how far inside a cloud (0 its outline, 1 its
// heart, negative outside), y how high a cloud grows here (share of the slab; a small cloud
// stays low), w the second tile's value (the light steps use it again).
vec4 cfColumnOf(vec2 a, float b) {
    float c = mix(a.r, b, kShare2) - cfWeather.x;
    float deep = c * kRise;
    float top = cfForm.x * mix(0.5, 1.0, a.g) * mix(0.45, 1.0, smoothstep(0.0, 0.5, deep));
    return vec4(deep, mix(top, 0.62, cfWeather.z), a.r, b);
}
vec4 cfColumn(vec2 w, float lod) {
    vec2 a = textureLod(cfCells, (w + cfDrift.xy) / kTile1, lod).rg;
    float b = textureLod(cfPatch, (w + cfDrift.zw) / kTile2, lod + 1.0).r;
    return cfColumnOf(a, b);
}
vec4 cfColumnNear(vec2 w, float lod, float b) {
    vec2 a = textureLod(cfCells, (w + cfDrift.xy) / kTile1, lod).rg;
    return cfColumnOf(a, b);
}

// How deep the point lies in its cloud (negative outside; 1 is about kSlope
// metres): a dome over the column's place in the field, its sides pushed out
// and in by two sizes of billows. The push stays gentler than the dome's own
// slope, or the billows would break off as loose blobs and punch holes. hf is
// the height in the slab (0..1), fp the footprint the noise is read at.
float cfTurn = 0.5; // this ray's share of the way between two mip levels: it reads one, not both
float cfWhole = 1.0;    // the last density's: 0 thin vapour .. 1 the body of a cloud
float cfHold = 1.0;     // how well the last point hangs together with its cloud: 0 a scrap flung off it, 1 the cloud
vec2 cfLump = vec2(0.5); // the billows there
float cfClear = 0.0;     // outside: no cloud under the base nearer than this share of the slab, upward
float cfDepth(vec3 w, float hf, vec4 col, float fp, bool mid) {
    cfHold = 1.0;
    cfClear = 0.0;
    if (col.x <= -0.3 || hf <= 0.0) return min(col.x, -0.02);
    vec3 np = vec3(w.x + cfDrift.x, w.y + cfBoil.x, w.z + cfDrift.y);
    float lod = floor(log2(max(fp / (kShapeTile / 128.0), 1.0)) + cfTurn);
    float lodMid = floor(log2(max(fp / (kMidTile / 128.0), 1.0)) + cfTurn);
    vec2 n = textureLod(cfShape, np / kShapeTile, lod).rg;
    float y = hf / max(col.y, 0.05);
    float side = smoothstep(0.0, 0.3, y);
    y += (n.g - 0.5) * 0.4 * side;
    // The sides lean and swell: the place in the field is read a little off.
    float dx = textureLod(cfCells, (w.xz + cfDrift.xy + (n - 0.5) * 500.0 * side) / kTile1, 0.0).r - col.z;
    float s = min(col.x + dx * (1.0 - kShare2) * kRise, 1.0);
    float f = s - mix(y * y * mix(1.0, y, 0.3), 0.7 * y * y, cfWeather.z) * step(0.0, y);
    cfHold = smoothstep(-0.15, 0.2, f);
    cfLump = n;
    f += (n.r - 0.5) * cfForm.y * mix(0.35, 1.0, side);
    float m = 0.5;
    if (mid && f > -0.3) {
        m = textureLod(cfShape, np.zxy / kMidTile, lodMid).r;
        f += (m - 0.5) * cfForm.y * 0.6 * mix(0.5, 1.0, side);
    }
    // The base: flat under a cumulus, sagging under a closed layer.
    float base = 0.01 + 0.05 * (1.0 - n.r) + 0.07 * (1.0 - m) + cfWeather.z * (0.30 * (1.0 - n.g) + 0.22 * (1.0 - n.r)) * (1.0 - 0.4 * s);
    // (And to nothing at the outline's reach, where the column's own test cuts.)
    cfClear = base - hf;
    return min(min(f, (hf - base) * 4.0), (col.x + 0.3) * 3.0);
}

// Density (0..1) at that depth. `detail` cuts the fine bumps into the edge:
// round heads above, torn wisps toward the base. The heads have a hard face,
// the base and the small scraps a soft one.
// Past the footprint cfCost.z the bumps are their own mean; the smaller of the
// two sizes is gone a third of the way there.
const float kFineMean = 0.63; // the detail noise's mean (test_cloud_field.cpp checks it)
float cfFine(vec3 w, float y, float fp) {
    float far = fp / cfCost.z;
    if (far >= 1.0) return mix(kFineMean, 1.0 - kFineMean, y);
    vec3 np = vec3(w.x + cfDrift.x, w.y + cfBoil.x * 2.0, w.z + cfDrift.y);
    float lod = floor(log2(max(fp / (kDetailTile / 64.0), 1.0)) + cfTurn);
    float lodFine = floor(log2(max(fp / (kFineTile / 64.0), 1.0)) + cfTurn);
    float m = textureLod(cfDetail, np / kDetailTile, lod).r;
    float small = 0.35 * (1.0 - smoothstep(0.2, 0.35, far));
    m = 0.65 * m + 0.35 * kFineMean;
    if (small > 0.0) m += small * (textureLod(cfDetail, np.yzx / kFineTile, lodFine).r - kFineMean);
    m = mix(m, kFineMean, smoothstep(0.6, 1.0, far));
    return mix(m, 1.0 - m, y);
}
float cfCut = 0.0; // how deep the fine bumps cut at the last point read (0..1)
float cfDensity(vec3 w, float hf, vec4 col, float fp, float f, bool detail) {
    if (f <= 0.0) return 0.0;
    float y = smoothstep(0.05, 0.45, hf / col.y);
    if (detail && f < 0.4) {
        cfCut = cfFine(w, y, fp);
        f -= cfCut * cfForm.z * mix(1.6, 1.0, y) * (1.0 - f / 0.4);
        if (f <= 0.0) return 0.0;
    }
    float whole = smoothstep(-0.12, 0.4, col.x);
    cfWhole = whole * cfHold;
    // A scrap the billows flung off its cloud is thin vapour, not a pebble.
    return clamp(f * mix(5.0, 16.0, y * whole * cfHold * (1.0 - 0.65 * cfWeather.z)), 0.0, 1.0) * mix(0.08, 1.0, whole) * cfHold * cfHold;
}
)";

// ---- The thin high cloud ---------------------------------------------------------
const char kCloudFieldHighGLSL[] = R"(
// How much ice cloud hangs at this place of the 8 km layer (0..1). q is the
// place in shares of kTile1 and fp the pixel's footprint there (m). Combed
// fibres and fallstreaks in one region, fields of small ripples in the next, a
// plain milky sheet here and there. (Every lookup turns and scales q by whole
// numbers, which keeps the drift's wrap.)
float cfHigh(vec2 q, float fp) {
    vec4 wide = textureLod(cfField, q, 3.0);
    vec4 slow = textureLod(cfField, vec2(q.y, -q.x), 4.0);
    // (Long, lazy curves: bent over a shorter way the fibres curl up into hooks.)
    // (Read a little off, another way each frame: the card blends two texels in
    // 256 steps, and over texels this wide each step was a line across the
    // fibres through a scope.)
    vec2 off = (vec2(cfTurn, fract(cfTurn * 7.0 + 0.3)) - 0.5) / 3000.0;
    vec4 lazy = textureLod(cfField, q + off, 5.5);
    vec2 bend = (vec2(lazy.a, textureLod(cfField, vec2(q.y, -q.x) + off.yx, 5.5).g) - 0.5) * 0.09 + (vec2(slow.b, wide.b) - 0.5) * 0.004;
    float lod = log2(max(fp / 18.0, 1.0)); // the finest texel read below is about 18 m across the fibres
    // Fibres: long along the wind's way, short across it, two sizes; the fine
    // ones show only on the thick of the wide ones.
    vec2 r = q + bend;
    float along = 2.0 * r.x + r.y, across = 2.0 * r.y - r.x;
    float a = textureLod(cfShape, vec3(along, 5.0 * across, 0.31 + slow.b * 0.3), lod).g;
    float b = textureLod(cfShape, vec3(3.0 * along + across, 17.0 * across, 0.77), lod + 0.6).g;
    float c = textureLod(cfShape, vec3(5.0 * along, 40.0 * across + 3.0 * along, 0.12), lod + 1.6).g;
    float body = smoothstep(0.42, 0.85, a + 0.25 * (wide.g - 0.5));
    float comb = body * (0.2 + 0.8 * smoothstep(0.3, 0.75, b)) * (0.35 + 0.65 * smoothstep(0.25, 0.7, c));
    // Ripples: small round puffs in rows.
    vec2 s = q + 0.6 * bend;
    float puff = textureLod(cfDetail, vec3(37.0 * s.x + 12.0 * s.y, 37.0 * s.y - 12.0 * s.x, 0.4), lod - 0.5).r;
    float row = textureLod(cfShape, vec3(3.0 * along, 23.0 * across, 0.55), lod + 0.6).g;
    float puff2 = textureLod(cfDetail, vec3(61.0 * s.x - 23.0 * s.y, 61.0 * s.y + 23.0 * s.x, 0.8), lod).r;
    float rows = smoothstep(0.35, 1.1, puff * 0.3 + puff2 * 0.3 + row * 0.35 + 0.35 * c) * smoothstep(0.35, 0.7, slow.r + 0.3 * (a - 0.5));
    float kind = smoothstep(0.5, 0.72, slow.a);
    float patches = smoothstep(0.25, 0.75, wide.b);
    return clamp(mix(comb, 0.65 * rows, kind) * mix(0.25, 1.0, patches) + 0.16 * body * patches, 0.0, 1.0);
}
)";

// ---- The march (one pixel of each block) ---------------------------------------------
const char kCloudFieldMarchMain[] = R"(
uniform sampler2D cfLast;   // the last frame's march
uniform sampler2D cfSpread; // how far its blocks spread (kCloudFieldStatsGLSL)
uniform sampler2D cfLastFar; // its fragFar
uniform vec4 cfPrevRight; // the last march's camera
uniform vec4 cfPrevUp;
uniform vec4 cfPrevFwd;
uniform vec4 cfMove;      // as the resolve's
uniform vec4 cfAgain;     // x the share of the flat blocks that get a ray this frame (1: all do), y the frame's turn, z how flat, w the share of the tiles that look for new clouds all the way

// Where the last march's camera saw this direction (0..1 over its picture;
// outside it, or behind: below 0). The clouds moved against the camera since
// (cfMove), by the distance that march found there, or by their layer's.
vec2 cfWas(vec3 d) {
    float dist = min(max(abs(cfMove.w), 300.0) / max(abs(d.y), 0.02), 60000.0);
    vec2 was = vec2(-1.0);
    for (int i = 0; i < 2; ++i) {
        vec3 q = d * dist + cfMove.xyz;
        float fz = dot(q, cfPrevFwd.xyz);
        if (fz < 0.05 * dist) return vec2(-1.0);
        was = vec2(dot(q, cfPrevRight.xyz) / dot(cfPrevRight.xyz, cfPrevRight.xyz),
                   dot(q, cfPrevUp.xyz) / dot(cfPrevUp.xyz, cfPrevUp.xyz)) / fz * 0.5 + 0.5;
        if (dot(cfMove.xyz, cfMove.xyz) < 0.25) break; // (on foot one answer does)
        vec2 far = textureLod(cfLastFar, was, 0.0).xy;
        if (far.y < 0.05) break;
        dist = far.x / far.y;
    }
    return was;
}

// Where the last frame was flat (clear sky, a cloud's smooth heart) most blocks
// take over its ray; every edge and fold gets a new one. Whole 8 x 8 tiles of
// blocks go together, as the card works on that many at once.
bool cfTakeOver(vec2 was, vec3 d) {
    vec2 tile = floor(gl_FragCoord.xy / 8.0);
    if (fract(52.9829189 * fract(dot(tile, vec2(0.06711056, 0.00583715))) + cfAgain.y) < cfAgain.x) return false;
    if (min(was.x, was.y) < 0.005 || max(was.x, was.y) > 0.995 || d.y < cfCost.w + 0.03) return false;
    vec4 dev = textureLod(cfSpread, was, 0.0) - 0.002;
    vec4 last = textureLod(cfLast, was, 0.0);
    const vec3 lum = vec3(0.2126, 0.7152, 0.0722);
    float white = dot(cfSunHigh.rgb, lum) * cfSunLow.w + dot(cfNight.rgb, lum);
    if (max(dev.a, dot(dev.rgb, lum) / (dot(last.rgb, lum) + 0.2 * white + 1e-6)) > cfAgain.z) return false;
    fragColor = last;
    fragFar = texelFetch(cfLastFar, ivec2(was * vec2(textureSize(cfLastFar, 0))), 0);
    return true;
}

// What the last frame knows of the empty air on this ray: where the first cloud
// of the block and its neighbours began and where their last one ended, with
// room for what moved since. Most rays need not feel their way there again.
vec2 cfKnown(vec2 was, vec3 d) {
    const vec2 nothing = vec2(0.0, 1.0e6);
    vec2 tile = floor(gl_FragCoord.xy / 8.0);
    if (fract(52.9829189 * fract(dot(tile, vec2(0.00583715, 0.06711056))) + cfAgain.y) < cfAgain.w) return nothing;
    ivec2 size = textureSize(cfLastFar, 0);
    ivec2 at = ivec2(floor(was * vec2(size)));
    if (any(lessThan(at, ivec2(1))) || any(greaterThan(at, size - 2)) || d.y < cfCost.w + 0.03) return nothing;
    vec2 span = vec2(1.0e6, 0.0);
    for (int j = -1; j <= 1; ++j) {
        for (int i = -1; i <= 1; ++i) {
            vec2 s = texelFetch(cfLastFar, at + ivec2(i, j), 0).zw;
            span = vec2(min(span.x, s.x), max(span.y, s.y));
        }
    }
    return vec2(span.x * 0.97 - 60.0, span.y * 1.03 + 200.0);
}

// Henyey-Greenstein times 4 pi (its mean over the sphere is 1).
float cfHG(float c, float g) {
    float g2 = g * g;
    return (1.0 - g2) / pow(max(1.0 + g2 - 2.0 * g * c, 1e-4), 1.5);
}

// Interleaved gradient noise (Jimenez 2014) over the marched pixels, so any
// 3x3 of them (what the resolve looks at) spreads its samples evenly; each
// frame it steps on by the golden ratio.
float cfNoise(vec2 p) {
    // (Turned for every second pixel of a block, or its stripes would line up.)
    vec2 way = mod(cfGrid.x + cfGrid.y, 2.0) < 0.5 ? vec2(0.06711056, 0.00583715) : vec2(-0.00583715, 0.06711056);
    return fract(52.9829189 * fract(dot(p, way)) + cfGrid.w);
}

// Where the ray meets the height h over the curved sea, from below.
float cfReach(float h, float dy) {
    return 2.0 * h / max(dy + sqrt(max(dy * dy + 4.0 * kCurve * h, 0.0)), 1e-6);
}

// The optical depth toward the sun: cfCost.y growing steps, as many far off as
// near (fewer of them read another light, and where the two met stood grain). A step takes the share of it that lies in
// cloud, from the depth at its middle, so a long step draws no hard contour and
// needs no noise to hide one. The steps far off change little from one point of
// the ray to the next: `held` keeps their sum for the points between (fresh).
float cfTauSun(vec3 w, vec3 l, vec4 col, float fp, int n, bool fresh, inout float held) {
    float tau = 0.0;
    float ds = n > 4 ? 18.0 : (n > 3 ? 20.0 : 36.0);
    float grow = n > 4 ? 2.5 : (n > 3 ? 3.3 : 4.6);
    float at = 0.0;
    float far = 0.0;
    for (int j = 0; j < n; ++j) {
        bool wide = ds > 250.0;
        if (wide && !fresh) return (tau + held) * cfLayer.z;
        float mid = at + 0.5 * ds;
        vec3 q = w + l * mid;
        float hf = (q.y - cfLayer.x) / cfLayer.y;
        if (hf >= 1.0 || hf <= 0.0) break;
        // (Nearer than a texel of the field the column is the point's own.)
        vec4 c = mid < 30.0 ? col : cfColumnNear(q.xz, 0.0, col.w);
        float f = cfDepth(q, hf, c, max(fp, 0.35 * ds), ds < 150.0);
        float part = clamp(0.35 + f * 0.6 * kSlope / ds, 0.0, 1.0) * ds;
        tau += part;
        if (wide) far += part;
        at += ds;
        ds *= grow;
    }
    held = far;
    return tau * cfLayer.z;
}

// The depth at t along the ray, with the point, its height in the slab, the
// pixel's footprint there and its column.
float cfAt(vec3 d, float t, out vec3 w, out float hf, out float fp, out vec4 col) {
    w = d * t + litCamPos.xyz;
    w.y += t * t * kCurve;
    hf = (w.y - cfLayer.x) / cfLayer.y;
    fp = t * cfBoil.y;
    col = cfColumn(w.xz, floor(log2(max(fp / 60.0, 1.0)) + cfTurn));
    return cfDepth(w, hf, col, fp, true);
}

// The first step inside a cloud (m); they grow from there.
float cfStep(float t) { return max(14.0, t * 0.003); }

// How far on to look from a point outside the clouds: longer the farther off the
// next one can be, and longer on a long walk, but never past a whole cloud (they
// came out as torn stripes, the far ones under a flying camera above all).
float cfStride(int i, float fine, float f, float t, float up) {
    return max((1.8 + min(cfBoil.z * float(max(i - 12, 0)), 3.0)) * fine,
               min(max(-f * 0.4 * kSlope, 0.6 * cfClear * up), max(400.0, 0.04 * t)));
}

#ifdef CLOUD_AIR
// Where the ray comes down to h metres under the camera over the curved sea
// (below 0: it never does), and where it has risen back to that height.
float cfFall(float h, float dy) {
    float q = dy * dy - 4.0 * kCurve * h;
    return dy < 0.0 && q >= 0.0 ? 2.0 * h / (-dy + sqrt(q)) : -1.0;
}
float cfRise(float h, float dy) { return (-dy + sqrt(max(dy * dy - 4.0 * kCurve * h, 0.0))) / (2.0 * kCurve); }
#endif

void main() {
    fragFar = vec4(0.0, 0.0, 60000.0, 0.0);
    vec2 pixel = floor(gl_FragCoord.xy) * cfGrid.z + cfGrid.xy; // of the full-size picture
    vec2 ndc = (pixel + 0.5) * vec2(cfRight.w, cfUp.w) - 1.0;
    vec3 d = normalize(cfFwd.xyz + cfRight.xyz * ndc.x + cfUp.xyz * ndc.y);
    // Under the dome's cut nothing of the sky is drawn.
    if (d.y < cfCost.w) {
        fragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }
    vec2 was = cfAgain.w < 1.0 ? cfWas(d) : vec2(-1.0);
    if (cfAgain.x < 1.0 && cfTakeOver(was, d)) return;
    float camY = litCamPos.y;
    float hb = cfLayer.x;
    float th = cfLayer.y;
    vec3 l = cfKey.xyz;
    float cosT = dot(d, l);
    // A low sun reaches less deep into the clouds: gold edges round hearts in
    // the blue of the sky. The wide glow of dusk reaches in again.
    float lowSun = 1.0 - smoothstep(0.1, 0.6, l.y);
    float dusk = cfKey.w * (1.0 - smoothstep(-0.02, 0.06, l.y));
    float deep = mix(mix(1.0, 0.6, lowSun), 0.8, dusk);
    float deepTau = mix(mix(0.12, 0.2, lowSun), 0.13, dusk);
    // The sky above, half diffused: half its hue.
    vec3 above = textureLod(skyLut, vec2(2.5 / 3.0, 0.5 + 0.5 * sqrt(0.61 / (0.5 * kPi))), 0.0).rgb;
    vec3 tint = mix(above / max(dot(above, vec3(0.2126, 0.7152, 0.0722)), 1e-8), vec3(1.0), mix(0.45, 0.15, lowSun) + 0.5 * cfWeather.z);
    // Under the photoreal camera a white cloud in full sun is held near the
    // curve's white (about 1.9 times the light of a lit face after exposure), sun and sky alike, so the
    // clouds keep their shading and do not make the camera darken the ground.
    float fit = 1.0;
    if (litCamera.x > 0.5) {
        float peak = max(cfSunHigh.r, max(cfSunHigh.g, cfSunHigh.b)) * cfSunLow.w * litCamera.w;
        fit = min(1.0, 1.9 / max(peak, 1e-4));
    }
    // Under a closed layer and in a storm less sun gets through to the gaps.
    float sunK = cfSunLow.w * fit * mix(1.0, 1.5, lowSun) * mix(1.0, 0.6, cfWeather.z) * mix(1.0, 0.45, cfWeather.w);
    vec3 skyL = mix(litAtmoCloudSun.w * tint, cfNight.rgb, cfNight.w) * (cfSunHigh.w * fit);
    skyL *= mix(vec3(1.0), vec3(0.9, 1.0, 1.14), max(0.5 * cfWeather.z, cfWeather.w) * (1.0 - cfNight.w)); // the slate of bad weather
    float rim = 0.6 * cfHG(cosT, 0.86) + 0.4 * cfHG(cosT, 0.45);
    float soft = mix(cfHG(cosT, 0.5), 1.0, 0.5);
    // Into a low sun even a thick scrap shines: light bent a little many times.
    // (At night too: a cloud before the moon glows where the moon stands.)
    float glare = (0.16 * lowSun * mix(0.3, 1.0, max(smoothstep(0.04, 0.22, l.y), dusk)) + 0.1 * cfNight.w) * cfHG(cosT, 0.72);
    float glareTau = mix(0.14, 0.06, cfNight.w);
    // At dawn and dusk the glow along the sun's horizon lights the clouds too:
    // their sunward sides stay red for a while after the sun has set.
    float low = cfKey.w * (1.0 - smoothstep(-0.02, 0.14, l.y));
    vec3 glow = vec3(0.0);
    if (low > 0.0) {
        float v = 0.5 + 0.5 * sqrt(0.07 / (0.5 * kPi));
        glow = textureLod(skyLut, vec2(0.01, v), 0.0).rgb + textureLod(skyLut, vec2(0.01 + 1.0 / 3.0, v), 0.0).rgb;
        // (The red of it: what lights a cloud from there came the long way.)
        float g = dot(glow, vec3(0.2126, 0.7152, 0.0722));
        glow = max(mix(vec3(g), glow, 1.5), vec3(0.0)) * vec3(1.2, 0.62, 0.6) * (10.0 * low * cfSunHigh.w);
    }
    // From up there the horizon lies a little lower: the last light comes from
    // under the clouds and reddens their bases.
    l = normalize(vec3(l.x, max(l.y, -0.07 * cfKey.w + 0.05 * (1.0 - cfKey.w)), l.z));
    vec3 light = vec3(0.0);
    float trans = 1.0;
    float tSum = 0.0, wSum = 0.0;
    float t0 = 0.0, t1 = -1.0;
    if (camY < hb) {
        t0 = cfReach(hb - camY, d.y);
        t1 = cfReach(hb + th - camY, d.y);
    } else if (camY < hb + th) {
        t1 = d.y > 0.0 ? cfReach(hb + th - camY, d.y) : (camY - hb) / max(-d.y, 1e-4);
    } else if (d.y < -1e-3) {
        t0 = (camY - hb - th) / -d.y;
        t1 = (camY - hb) / -d.y;
    }
#ifdef CLOUD_AIR
    if (camY >= hb) {
        float top = hb + th, down = cfFall(camY - hb, d.y); // under the layer, or never
        if (camY < top) {
            t1 = down >= 0.0 ? down : cfReach(top - camY, d.y);
        } else {
            t0 = cfFall(camY - top, d.y);
            t1 = t0 < 0.0 ? -1.0 : (down >= 0.0 ? down : cfRise(camY - top, d.y));
            t0 = max(t0, 0.0);
        }
    }
#endif
    t1 = min(t1, 70000.0);
    if (cfAgain.w < 1.0) {
        vec2 known = cfKnown(was, d);
        t0 = max(t0, known.x);
        t1 = min(t1, known.y);
    }
    float turn = cfNoise(floor(gl_FragCoord.xy));
    cfTurn = fract(turn + 0.5);
    if (t0 < t1) {
        float fine = cfStep(t0);
        float t = t0 + fine * turn;
        float tAir = t0; // the last point seen outside the clouds
        float held = 0.0; // the far sun steps' sum
        int most = int(cfCost.x), suns = int(cfCost.y);
        vec4 col;
        vec3 w;
        float hf, fp;
        // Walk to the next cloud, find its face, light the way through it, and
        // on: each in a loop of its own, so the rays the card works on together
        // light together. (One loop for all made the whole group wait for
        // every lit point of each of them.)
        int i = 0;
        float f = -1.0;
        while (i < most && t < t1) {
            for (; i < most && t < t1; ++i) {
                f = cfAt(d, t, w, hf, fp, col);
                fine = cfStep(t);
                if (f > 0.0) break;
                // Outside: longer steps the farther off the next cloud can be.
                tAir = t;
                t += cfStride(i, fine, f, t, th / max(abs(d.y), 0.02));
            }
            if (i >= most || t >= t1) break;
            // Just in: halve back to the cloud's face and step on from there,
            // so long steps do not show as bands on it.
            float tIn = t;
            for (int j = 0; j < 3; ++j) {
                float tm = 0.5 * (tAir + tIn);
                if (cfAt(d, tm, w, hf, fp, col) > 0.0) tIn = tm;
                else tAir = tm;
            }
            fragFar.z = min(fragFar.z, tIn);
            t = tIn + fine * turn;
            f = cfAt(d, t, w, hf, fp, col);
            if (f <= 0.0) {
                tAir = t;
                t += fine * 0.5;
                ++i;
                continue;
            }
            int within = 0; // points read inside this cloud
            for (;;) {
                fragFar.w = min(t, 60000.0);
                float dens = cfDensity(w, hf, col, fp, f, true);
                if (dens > 0.003) {
                    // The folds of the underside: the bellies that hang lower are darker.
                    float fold = 1.0 + (1.4 * (0.5 - cfLump.x) + 0.8 * (0.45 - cfCut) * step(f, 0.4)) * (1.0 - smoothstep(0.1, 0.6, hf / col.y));
                    float sigma = dens * cfLayer.z;
                    // (The near steps at every point: read at every second one, the light of
                    // the last point draws bright scars where one billow stands before another.)
                    vec2 lump = cfLump;
                    float tau = cfTauSun(w, l, col, fp, suns, (within & 1) == 0, held);
                    ++within;
                    cfLump = lump;
                    // The fine bumps' own light and shade: brighter where the
                    // way to the sun leaves the cloud sooner than here.
                    float relief = 0.0;
                    if (f < 0.4 && fp < cfCost.z) {
                        float q = cfFine(w + l * 22.0, smoothstep(0.05, 0.45, hf / col.y), fp);
                        relief = (q - cfCut) * (1.0 - f / 0.4);
                    }
                    float up = clamp(hf / col.y, 0.0, 1.0);
                    vec3 sunL = mix(cfSunLow.rgb, cfSunHigh.rgb, smoothstep(0.0, 1.0, hf)) * sunK;
                    // Light scattered once, in a sharp lobe round the sun (the
                    // burning rim); light scattered a few times, softer and deeper
                    // in; and the light diffused through the whole cloud.
                    float lit = mix(0.14, 0.2, lowSun) * rim * exp(-tau) + 0.34 * soft * exp(-0.35 * tau) +
                                glare * exp(-glareTau * tau) +
                                deep * (0.4 * exp(-deepTau * tau) + 0.2 / (1.0 + 0.9 * deepTau * tau));
                    // Less has gathered near the surface: the creases between the
                    // billows stay darker, least where the sun shines through.
                    float gather = 1.0 - exp(-3.0 * dens - 0.7);
                    lit *= clamp(1.0 + 3.5 * relief, 0.4, 1.6);
                    lit *= mix(1.0, mix(gather, 1.0, 0.5 + 0.5 * max(cosT, 0.0)), cfWhole);
                    // The sky through the cloud above, the ground's light from below.
                    float over = min(col.x, 1.0) * max(col.y - hf, 0.0) * th * cfLayer.z;
                    vec3 amb = skyL * (mix(1.0 - 0.65 * cfWhole, 1.0, up) * mix(1.0, 0.45, cfWeather.w) / (1.0 + mix(0.09, 0.2, cfWeather.z) * over));
                    // A closed layer is not one sheet: heavy dark masses and
                    // paler seams between them, the stronger the worse the weather.
                    float heavy = smoothstep(0.25, 0.8, 0.5 * col.z + 0.5 * col.w);
                    amb *= mix(1.0, mix(2.3, 0.42, heavy), cfWeather.z * (0.75 + 0.25 * cfWeather.w));
                    amb += cfSunLow.rgb * sunK * (0.05 * max(l.y, 0.0) * (1.0 - up));
                    amb *= mix(1.0, max(fold, 0.3), cfWhole);
                    float st = exp(-sigma * fine);
                    float k = trans * (1.0 - st);
                    light += k * ((sunL + glow) * lit + amb);
                    tSum += k * t;
                    wSum += k;
                    trans *= st;
                    // (What stands behind it, no ray has seen.)
                    if (trans < 0.012) { trans = 0.0; fragFar.w = 60000.0; i = most; break; }
                }
                t += fine;
                fine *= 1.22;
                if (++i >= most || t >= t1) break;
                f = cfAt(d, t, w, hf, fp, col);
                if (f <= 0.0) {
                    tAir = t;
                    t += cfStride(i, fine, f, t, th / max(abs(d.y), 0.02));
                    ++i;
                    break;
                }
            }
        }
    }
    // Far clouds sink into the sky behind them.
    float tc = wSum > 1e-5 ? tSum / wSum : 0.0;
    float f = exp(-tc / cfLayer.w);
    vec3 rgb = light * f;
    float a = 1.0 - (1.0 - trans) * f;
    fragFar.xy = vec2(min(tc, 60000.0) * (1.0 - trans), 1.0 - trans);
    // Under a closed layer the far haze is lit by that layer, not by the clear
    // sky above it: a pale grey, and in a storm a dull one.
    vec3 grey = (skyL * 0.95 + cfSunHigh.rgb * sunK * 0.3) * mix(1.0, 1.15, cfWeather.w);
    if (camY < hb) {
        float shut = cfWeather.z * (1.0 - f) * (1.0 - trans);
        rgb += grey * shut;
        a -= shut;
        // (The last degrees over the horizon look through more air than the march goes.)
        shut = cfWeather.z * (1.0 - smoothstep(0.015, 0.07, d.y)) * a;
        rgb += grey * shut;
        a -= shut;
    }
    // Curtains of rain under the storm's heavy masses: four sheets across the
    // ray, each a fallen copy of the cloud over it, trailing behind the wind.
    if (cfWeather.w > 0.0 && camY < hb && d.y < 0.4) {
        float s = 4200.0;
        for (int i = 0; i < 4; ++i) {
            vec3 q = d * s + litCamPos.xyz;
            float fall = (hb - q.y) / hb;
            if (fall > 0.0) {
                vec2 at = q.xz - vec2(0.83, 0.557) * (900.0 * fall * fall);
                vec4 c = cfColumn(at, 2.0);
                float heavy = smoothstep(0.6, 0.8, 0.6 * c.z + 0.4 * c.w);
                float strand = textureLod(cfShape, vec3(at.x / 2560.0, 0.04 * fall + 0.17 * float(i), at.y / 2560.0), 0.5).g;
                float sheet = heavy * (0.15 + 1.3 * smoothstep(0.35, 0.7, strand)) * smoothstep(-0.05, 0.5, fall);
                float wet = 1.0 - exp(-1.3 * cfWeather.w * sheet);
                float far = exp(-s / 16000.0);
                rgb = mix(rgb, mix(grey * (1.0 - a), grey * 0.22, far), wet * 0.85);
                a *= 1.0 - wet * 0.85;
            }
            s *= 1.45;
        }
    }
    // Behind them a thin veil of ice cloud at 8 km, combed into fibres and torn
    // into patches. (The whole-number turns of the field keep its wrap.)
    float th0 = cfForm.w * (1.0 - cfWeather.z) * smoothstep(0.05, 0.22, d.y);
    if (th0 > 0.0 && trans > 0.02) {
        float tv = cfReach(kVeilHeight - camY, d.y);
        vec2 p = (d.xz * tv + litCamPos.xz + cfDrift.xy) / kTile1;
        float veil = th0 * cfHigh(p, tv * cfBoil.y * 0.6 / sqrt(max(d.y, 0.05)));
        vec3 sunV = cfSunHigh.rgb * sunK + 2.0 * glow;
        vec3 ice = 1.25 * sunV * (0.6 + 0.1 * cfHG(cosT, 0.75)) + 0.35 * skyL;
        rgb += trans * veil * ice;
        a -= trans * veil;
        // (What shows there, the resolve carries over at its own distance.)
        if (trans > 0.7) fragFar.xy = vec2(min(tv, 60000.0), 1.0);
    }
    // The rest over that rolls off; near the sun it may burn brighter.
    if (litCamera.x > 0.5 && a < 1.0) {
        float cover = 1.0 - a;
        float m = max(rgb.r, max(rgb.g, rgb.b)) / cover * litCamera.w;
        float cap = 1.5 + 3.0 * exp((cosT - 1.0) * 60.0);
        const float knee = 1.0;
        if (m > knee) rgb *= (knee + (cap - knee) * (1.0 - exp(-(m - knee) / (cap - knee)))) / m;
    }
    // The glare round a low sun, in the thick air near the ground.
    if (lowSun > 0.0 && cfKey.w > 0.0) {
        float ang = acos(clamp(cosT, -1.0, 1.0));
        // (Paler than the sky it lies on, as the disc it spreads from.)
        rgb += a * mix(cfSunHigh.rgb, vec3(1.0, 0.95, 0.85) * max(cfSunHigh.r, cfSunHigh.g), 0.7) * (sunK * lowSun * cfKey.w * (1.0 - cfWeather.z) * smoothstep(-0.03, 0.01, l.y) *
                (14.0 * exp(-ang / 0.011) + 1.2 * exp(-ang / 0.045)));
    }
    fragColor = vec4(rgb, a);
}
)";

// ---- The cloud shadows (a world-space map around the camera) ---------------------
// As the first volumetric clouds' map (EngineGL33_XpCloudsShaders.cpp): each
// texel the sun's share that comes through the clouds along the sun from a
// point on the cloud base, in world xz, wrapping every cfShadow.x metres.
const char kCloudFieldShadowMain[] = R"(
void main() {
    vec3 l = normalize(litSunDir.xyz);
    float up = max(l.y, 0.06);
    float hb = cfLayer.x;
    float th = cfLayer.y;
    float size = cfShadow.x;
    vec2 centre = litCamPos.xz + l.xz * (max(hb - litCamPos.y, 0.0) / up);
    vec2 at = size * (floor(centre / size - vUV + 0.5) + vUV);
    vec3 b = vec3(at.x, hb, at.y);
    int n = int(cfShadow.y);
    float ds = min(th / up, 8000.0) / float(n);
    float tau = 0.0;
    for (int i = 0; i < n; ++i) {
        vec3 w = b + l * ((float(i) + 0.5) * ds);
        float hf = (w.y - hb) / th;
        if (hf >= 1.0) break;
        vec4 col = cfColumn(w.xz, 0.0);
        float f = cfDepth(w, hf, col, cfShadow.z, true);
        tau += cfDensity(w, hf, col, cfShadow.z, f, true) * cfLayer.z * ds;
    }
    // A cumulus lets some light through to its shadow; a closed layer carries
    // its own grey light (LightRig).
    // (Blended over the last frame's map: a shade that forms overhead comes in
    // over a second, not in one frame.)
    fragColor = vec4(mix(exp(-tau), 1.0, kThrough * (1.0 - cfWeather.z)), 0.0, 0.0, cfShadow.w);
}
)";

// ---- Each marched block with its neighbours, once for all the pixels of the block ----
const char kCloudFieldStatsGLSL[] = R"(#version 330 core
uniform sampler2D cfCur; // unit 0: this frame's march, one pixel of each block
layout(location = 0) out vec4 fragSoft;
layout(location = 1) out vec4 fragMean;
layout(location = 2) out vec4 fragDev;
void main() {
    ivec2 ip = ivec2(gl_FragCoord.xy);
    ivec2 lim = textureSize(cfCur, 0) - 1;
    vec4 sum = vec4(0.0), sq = vec4(0.0), soft = vec4(0.0);
    for (int j = -1; j <= 1; ++j) {
        for (int i = -1; i <= 1; ++i) {
            vec4 s = texelFetch(cfCur, clamp(ip + ivec2(i, j), ivec2(0), lim), 0);
            sum += s;
            sq += s * s;
            soft += s * float((2 - abs(i)) * (2 - abs(j)));
        }
    }
    fragSoft = soft / 16.0;
    fragMean = sum / 9.0;
    fragDev = sqrt(max(sq / 9.0 - fragMean * fragMean, vec4(0.0))) * 1.5 + 0.002;
}
)";

// ---- The resolve (full resolution) -------------------------------------------------
const char kCloudFieldResolveGLSL[] = R"(#version 330 core
in vec2 vUV;
uniform sampler2D cfCur;  // unit 0: this frame's march, one pixel of each block
uniform sampler2D cfHist; // unit 11: the last frame's result
uniform vec4 cfRight;     // the camera basis, as the march's
uniform vec4 cfUp;
uniform vec4 cfFwd;
uniform vec4 cfPrevRight; // the last frame's basis; cfPrevFwd.w 1 = a history
uniform vec4 cfPrevUp;
uniform vec4 cfPrevFwd;
uniform vec4 cfMove;      // xyz how far the clouds moved against the camera since (m), w the layer's middle over the camera
uniform vec4 cfGrid;      // xy the pixel of each block marched this frame, z the block's side
uniform vec4 cfResolve;   // x the marched pixel's share, y the other pixels'
uniform vec4 cfOld[6];    // the camera one round of the block's pixels ago (right, up, forward; w of the last 1 = it was), and two rounds ago
uniform sampler2D cfSoft; // the march's blocks, each with its eight neighbours (kCloudFieldStatsGLSL): their tent,
uniform sampler2D cfMean; // their mean
uniform sampler2D cfDev;  // and how far they spread
uniform sampler2D cfLastFar; // unit 30 (kLastFarUnit): the march's fragFar
out vec4 fragColor;

// A cubic (Catmull-Rom) read of the history in five taps (Jimenez 2016): a
// slow pan would blur it away with a plain one.
vec4 cfHistory(vec2 uv) {
    vec2 size = vec2(textureSize(cfHist, 0));
    vec2 p = uv * size;
    vec2 c = floor(p - 0.5) + 0.5;
    vec2 f = p - c;
    vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    vec2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    vec2 w3 = f * f * (-0.5 + 0.5 * f);
    vec2 w12 = w1 + w2;
    vec2 t0 = (c - 1.0) / size, t3 = (c + 2.0) / size, t12 = (c + w2 / w12) / size;
    vec4 s = textureLod(cfHist, t12, 0.0) * (w12.x * w12.y);
    s += textureLod(cfHist, vec2(t12.x, t0.y), 0.0) * (w12.x * w0.y);
    s += textureLod(cfHist, vec2(t0.x, t12.y), 0.0) * (w0.x * w12.y);
    s += textureLod(cfHist, vec2(t3.x, t12.y), 0.0) * (w3.x * w12.y);
    s += textureLod(cfHist, vec2(t12.x, t3.y), 0.0) * (w12.x * w3.y);
    float w = w12.x * w12.y + w12.x * w0.y + w0.x * w12.y + w3.x * w12.y + w12.x * w3.y;
    return s / w;
}

// Whether that camera (cfOld from i on) had the direction in its picture.
bool cfHad(int i, vec3 d) {
    vec3 R = cfOld[i].xyz, U = cfOld[i + 1].xyz;
    float fz = dot(d, cfOld[i + 2].xyz);
    return cfOld[i + 2].w > 0.5 && fz > 1e-3 && abs(dot(d, R)) < fz * dot(R, R) && abs(dot(d, U)) < fz * dot(U, U);
}

void main() {
    ivec2 fp = ivec2(gl_FragCoord.xy);
    int side = int(cfGrid.z);
    ivec2 ip = min(fp / side, textureSize(cfCur, 0) - 1);
    // This frame's marched pixel counts most; its neighbours take the march
    // between its samples, a little.
    bool own = all(equal(fp - (fp / side) * side, ivec2(cfGrid.xy)));
    vec2 at = ((vec2(fp) - cfGrid.xy) / cfGrid.z + 0.5) / vec2(textureSize(cfCur, 0));
    vec4 mean = texelFetch(cfMean, ip, 0);
    vec4 dev = texelFetch(cfDev, ip, 0);
    vec4 now = own ? texelFetch(cfCur, ip, 0) : textureLod(cfCur, at, 0.0);
    // Inside a cloud, away from its outline and from the edge of
    // a nearer one, the neighbours help out: it keeps a pan free
    // of grain.
    const vec3 kLum = vec3(0.2126, 0.7152, 0.0722);
    float edge = dot(dev.rgb, kLum) / max(dot(mean.rgb, kLum), 1e-4);
    now = mix(textureLod(cfSoft, at, 0.0), now, clamp(0.1 + dev.a * 4.0 + (edge - 0.05) * 6.0, 0.0, 1.0));
    vec4 res = now;
    if (cfPrevFwd.w > 0.5) {
        vec2 ndc = vUV * 2.0 - 1.0;
        vec3 d = normalize(cfFwd.xyz + cfRight.xyz * ndc.x + cfUp.xyz * ndc.y);
        // The cloud on this ray, where it was last frame: at the distance its
        // march found (a near cloud, a far one and the thin high one each go
        // their own way across the picture), or on the layer where there is none.
        vec2 far = texelFetch(cfLastFar, ip, 0).xy;
        float dist = far.y > 0.05 ? far.x / far.y : min(max(abs(cfMove.w), 300.0) / max(abs(d.y), 0.02), 60000.0);
        vec3 q = d * dist + cfMove.xyz;
        float fz = dot(q, cfPrevFwd.xyz);
        if (fz > 1e-3) {
            vec3 R = cfPrevRight.xyz;
            vec3 U = cfPrevUp.xyz;
            vec2 uv = vec2(dot(q, R) / dot(R, R), dot(q, U) / dot(U, U)) / fz * 0.5 + 0.5;
            if (all(greaterThanEqual(uv, vec2(0.0))) && all(lessThanEqual(uv, vec2(1.0)))) {
                // (A narrower gate cut the history another way with each turn of
                // the marched pixel: the outlines trembled.)
                vec4 h = clamp(cfHistory(uv), mean - 1.5 * dev, mean + 1.5 * dev);
                // What the turn of the camera has just brought in is sharp after
                // one round of the block's pixels, not after many.
                vec2 share = cfHad(0, d) ? (cfHad(3, d) ? cfResolve.xy : max(cfResolve.xy, vec2(0.5, 0.05))) : vec2(0.85, 0.12);
                res = mix(h, now, own ? share.x : share.y);
            }
        }
    }
    fragColor = vec4(max(res.rgb, vec3(0.0)), clamp(res.a, 0.0, 1.0));
}
)";

// ---- From the air: the clouds over the land, and the sky under the horizon -----------
// For a flying camera only (CloudsOverWorld), over the finished opaque world
// and before smoke and glass. The sky dome ends at the camera's height: below
// it, where no land is drawn or the view's end has taken it, stood a flat wall
// of fog. There goes the sky from just over the horizon of the same heading,
// with the clouds before it; and the clouds go over the land under them.
const char kCloudAirHead[] = R"(
#define CLOUD_AIR
#define XP_CLOUDS_SAMPLER
uniform sampler2D xpClouds; // unit 17: the clouds, put together
uniform sampler2D cfFar;    // unit 27 (kDetailUnit): the march's fragFar
uniform vec4 airCtl;        // x how far this is on, y the view's end (m), z 1 = the clouds reach under the horizon, w the craft below
uniform vec4 airCraft[32];  // aircraft and vehicles: xyz from the camera (m), w radius (m)
uniform vec4 airCraftHide;      // x the most of a cloud that lies over one of them
vec4 g_airCloud = vec4(0.0, 0.0, 0.0, 1.0);
)";
const char kCloudAirMain[] = R"(
vec3 airDecode(vec3 c) { return litCamera.x > 0.5 ? camDecode(c) : toLinear(c); }
vec3 airEncode(vec3 c) { return litCamera.x > 0.5 ? camFold(c) : toDisplay(c); }

void main() {
    ivec2 ip = ivec2(gl_FragCoord.xy);
    vec2 at = (gl_FragCoord.xy / vec2(textureSize(colorTex, 0)) - worldRect.xy) / worldRect.zw;
    if (any(lessThan(at, vec2(0.0))) || any(greaterThan(at, vec2(1.0)))) discard;
    vec3 ray = vec3((at * 2.0 - 1.0) * projInfo.zw, 1.0); // per metre of view depth
    float len = length(ray);
    vec3 way = viewToWorld * ray;
    vec3 d = way / len;
    float z = texelFetch(depthTex, ip, 0).r;
    bool empty = z >= 0.999999;
    float depth = empty ? 1.0e6 : projInfo.y / ((z * depthMap.x + depthMap.y) - projInfo.x);
    float dist = depth * len;
    vec4 cloud = d.y > -0.015 || airCtl.z > 0.5 ? textureLod(xpClouds, at, 0.0) : vec4(0.0, 0.0, 0.0, 1.0);
    float pre = litCamera.x > 0.5 ? litCamera.w : 1.0;

    // The sky in place of the wall, up to a little over the horizon, where the
    // dome's last degrees sink into the fog; there the sun and the moon stay. Land fades into it toward the view's end.
    float wall = airCtl.x * (1.0 - smoothstep(0.02, 0.12, d.y)) * (empty ? 1.0 : smoothstep(0.6, 1.0, dist / airCtl.y));
    // Over the land and the things on it. Nothing near the camera is covered
    // (its own aircraft), and what flies or drives only lightly.
    float over = 0.0;
    if (!empty && airCtl.z > 0.5 && cloud.a < 0.997) {
        // (The march's own points: their distance needs no smoothing over time.)
        vec2 far = textureLod(cfFar, at, 0.0).xy;
        float there = far.y > 1e-3 ? far.x / far.y : 60000.0;
        over = smoothstep(-150.0, 150.0, dist - there) * smoothstep(400.0, 700.0, dist) * airCtl.x;
    }
    if (!empty && max(over, wall) > 0.0) {
        vec3 p = way * depth;
        for (int i = 0; i < int(airCtl.w); ++i) {
            vec3 q = p - airCraft[i].xyz;
            if (dot(q, q) < airCraft[i].w * airCraft[i].w) {
                over = min(over, airCraftHide.x);
                wall = 0.0;
                break;
            }
        }
    }
    if (wall <= 0.0 && over <= 0.0) discard;

    vec4 src = texelFetch(colorTex, ip, 0);
    vec3 col = airDecode(src.rgb);
    if (wall > 0.0) {
        g_airCloud = empty ? cloud : vec4(0.0, 0.0, 0.0, 1.0);
        // A closed layer's far end sinks into the haze over the last degrees
        // (else a ruled line stood between the dark layer and the pale haze).
        float sink = d.y > 0.0 ? smoothstep(0.0, 0.1, d.y) : smoothstep(0.02, 0.05, -d.y);
        g_airCloud = mix(g_airCloud, vec4(0.0, 0.0, 0.0, 1.0), litAtmo.y * (1.0 - sink));
        vWorldRel = vec3(d.xz, max(d.y, 0.05)).xzy;
        vec3 sky = toLinear(shadeSkyDome(vec4(0.0), litFogCap.rgb * litAtmoDome.rgb)) * pre;
        // (Only what outshines the sky by far is kept: the fog there is brighter too.)
        const vec3 lum = vec3(0.2126, 0.7152, 0.0722);
        float shines = d.y > 0.0 ? smoothstep(4.0, 8.0, dot(col, lum) / (dot(sky, lum) + 1e-5)) : 0.0;
        col = mix(col, mix(sky, col, shines), wall);
    }
    if (over > 0.0) {
        float cover = 1.0 - cloud.a;
        vec3 c = toLinear(skyDisplay(camSkyRolloff(cloud.rgb / cover, d))) * pre;
        col = mix(col, c, cover * over);
    }
    fragColor = vec4(airEncode(col), src.a);
}
)";

} // namespace

// The cloud field's fragment sources (the unit tests compile them): 0 the
// march, 1 the resolve, 2 the cloud shadows, 3 the blocks' neighbourhoods, 4 the
// march from the air (it writes how far off the clouds are too), 5 the air's
// own pass; null past the end.
// The goggles' picture of the same clouds (DrawGogglesClouds), laid over their
// sky, stars and moon: the light as grey steps of the goggles' own sky level.
const char kCloudGogglesGLSL[] = R"(#version 330 core
uniform sampler2D cfCur;  // the clouds, put together
uniform vec4 cfRight, cfUp, cfFwd; // the camera; w of the first the view's width, of the second its height (pixels)
uniform vec4 cfPrevRight, cfPrevUp, cfPrevFwd; // the camera the picture was made by
uniform vec4 cfKey;       // xy the view's corner (pixels)
uniform vec4 cfNight;     // rgb the goggles' sky (display)
out vec4 fragColor;
void main() {
    vec2 at = (gl_FragCoord.xy - cfKey.xy) / vec2(cfRight.w, cfUp.w);
    vec2 n = at * 2.0 - 1.0;
    vec3 d = normalize(cfFwd.xyz + n.x * cfRight.xyz + n.y * cfUp.xyz);
    float fz = max(dot(d, cfPrevFwd.xyz), 1e-4);
    vec2 was = vec2(dot(d, cfPrevRight.xyz) / dot(cfPrevRight.xyz, cfPrevRight.xyz),
                    dot(d, cfPrevUp.xyz) / dot(cfPrevUp.xyz, cfPrevUp.xyz)) / fz;
    vec4 cloud = textureLod(cfCur, clamp(was * 0.5 + 0.5, vec2(0.0), vec2(1.0)), 0.0);
    float cover = 1.0 - cloud.a;
    if (cover < 0.004 || d.y <= 0.0) discard;
    float lit = dot(cloud.rgb, vec3(0.3, 0.59, 0.11)) / cover;
    fragColor = vec4(min(cfNight.rgb * pow(lit, 1.0 / 2.2), vec3(1.0)), cover * smoothstep(0.0, 0.1, d.y));
}
)";

const char* CloudFieldShaderSource(int which)
{
    static const std::string march = std::string(kCloudFieldHead) + kLitConstantsBlockGLSL + kCloudFieldDensity +
                                     kCloudFieldHighGLSL + kCloudFieldMarchMain;
    static const std::string resolve = kCloudFieldResolveGLSL;
    const auto with = [](std::string s, const char* define)
    {
        s.insert(s.find('\n') + 1, define);
        return s;
    };
    static const std::string shadow =
        with(std::string(kCloudFieldHead) + kLitConstantsBlockGLSL + kCloudFieldDensity + kCloudFieldShadowMain,
             "#define CLOUD_ONE\n");
    static const std::string air = with(march, "#define CLOUD_AIR\n");
    static const std::string over = std::string(kPostAirApplyInputsGLSL) + kCloudAirHead + kLitConstantsBlockGLSL +
                                    kCameraCodecGLSL + kRemasterSkyGLSL + kCloudAirMain;
    switch (which)
    {
        case 0:
            return march.c_str();
        case 1:
            return resolve.c_str();
        case 2:
            return shadow.c_str();
        case 3:
            return kCloudFieldStatsGLSL;
        case 4:
            return air.c_str();
        case 5:
            return over.c_str();
        case 6:
            return kCloudGogglesGLSL;
        default:
            return nullptr;
    }
}

} // namespace Poseidon::gl33lighting

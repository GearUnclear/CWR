#pragma once

// Pure math for the giant-creature support (Game/Kaiju). No engine types, so
// the unit tests can pin every curve without a world.

#include <cmath>

namespace Poseidon::Kaiju
{

inline float Clamp01(float t)
{
    return t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
}

inline float Smooth01(float t)
{
    t = Clamp01(t);
    return t * t * (3.0f - 2.0f * t);
}

// ---------------------------------------------------------------- far draw

// Part of the window depth range left to the far pass. The main scene keeps
// [0, kFarDepthSplit], a far-drawn object gets [kFarDepthSplit, 1], so it is
// always behind everything the main scene writes and keeps full precision
// inside its own slice.
constexpr float kFarDepthSplit = 0.95f;

// Lowest fog visibility (1 = unfogged, 0 = fog colour) a far-drawn object is
// allowed to reach at a distance. Inside the fog range the stock fog is
// usually above the floor and nothing changes; past it the floor is what is
// left of the object: a silhouette that thins toward farDist and is gone
// there, so nothing pops at the limit.
inline float FarFogFloor(float dist, float fogEnd, float farDist, float contrast)
{
    if (farDist <= 0.0f || contrast <= 0.0f || dist >= farDist)
    {
        return 0.0f;
    }
    contrast = Clamp01(contrast);
    // aerial perspective: the silhouette loses a little over half its
    // contrast between the fog end and the far limit
    float span = farDist - fogEnd;
    float t = span > 1.0f ? Clamp01((dist - fogEnd) / span) : 1.0f;
    float haze = 1.0f - 0.55f * t;
    // fade out over the last 15 percent
    float fade = 1.0f - Smooth01((dist - 0.85f * farDist) / (0.15f * farDist));
    return contrast * haze * fade;
}

// The fog floor at night. By day a far-drawn unit is a silhouette against a
// bright sky and loses contrast with distance; at night its own light is what
// carries (a fire shows from further off than a hill does), so the floor is
// raised toward nightFloor in step with the night (night: 0 day .. 1 night).
// The fade over the last 15 percent of the far limit is kept, so nothing pops.
inline float FarNightFloor(float dayFloor, float dist, float farDist, float nightFloor, float night)
{
    if (nightFloor <= 0.0f || farDist <= 0.0f || dist >= farDist)
    {
        return dayFloor;
    }
    night = Clamp01(night);
    float fade = 1.0f - Smooth01((dist - 0.85f * farDist) / (0.15f * farDist));
    float lit = Clamp01(nightFloor) * fade;
    return lit > dayFloor ? dayFloor + (lit - dayFloor) * night : dayFloor;
}

// True when the object reaches the camera's far plane and has to go through
// the far pass (own projection) instead of the normal object pass.
inline bool FarNeedsOwnPass(float planarZ, float radius, float clipFar)
{
    return planarZ + radius > clipFar * 0.98f;
}

struct ClipBracket
{
    float zNear;
    float zFar;
};

// Near and far planes that just hold the object, for the far pass.
inline ClipBracket FarClipBracket(float planarZ, float radius)
{
    ClipBracket b;
    float pad = radius * 1.5f + 5.0f;
    b.zNear = planarZ - pad;
    if (b.zNear < 5.0f)
    {
        b.zNear = 5.0f;
    }
    b.zFar = planarZ + pad;
    if (b.zFar < b.zNear + 10.0f)
    {
        b.zFar = b.zNear + 10.0f;
    }
    return b;
}

struct HazeBand
{
    float z;    // planar distance of the band from the camera
    float midY; // height of the top of the solid part, relative to the camera
    float topY; // height where the band has thinned to nothing
};

// Ground haze in front of a unit drawn by the far pass. Past the view distance
// the terrain under it is not drawn, so without this it would stand in the
// air above the horizon. The band is the horizon band again, nearer and
// lower: solid to his shins, thinning to nothing a little over half the body,
// so the unit rises out of the haze. It grows from nothing at the far plane
// to full size a tenth of a view distance further out: the land under him
// stops being drawn at the far plane, so the band has to be there almost at
// once or his feet hang above the last drawn ridge (seen by day from 2.3 km
// at a view distance of 2 km, when the band grew over a third of a view
// distance). Nothing pops where the far pass takes over: the band starts at
// nothing. feetRelY is the height of the feet relative to the camera.
inline HazeBand FarHazeBand(float planarZ, float radius, float feetRelY, float height, float dist, float clipFar)
{
    HazeBand b;
    b.z = planarZ - radius;
    if (b.z < 10.0f)
    {
        b.z = 10.0f;
    }
    const float scale = planarZ > 1.0f ? b.z / planarZ : 1.0f;
    const float rise = clipFar > 1.0f ? Smooth01((dist - clipFar) / (0.10f * clipFar)) : 1.0f;
    b.midY = (feetRelY + height * (0.17f * rise - 0.05f)) * scale;
    b.topY = (feetRelY + height * 0.55f * rise) * scale;
    return b;
}

// ------------------------------------------------------------------- glow

// The glow trait (0..2) split into the emissive scale of the shining faces
// (0 dark .. 1 the painted colour) and the white-hot share added on top of the
// texture above 1 (0..1).
inline void GlowSplit(float glow, float& scale, float& heat)
{
    if (glow < 0.0f)
    {
        glow = 0.0f;
    }
    scale = glow < 1.0f ? glow : 1.0f;
    heat = Clamp01(glow - 1.0f);
}

// ------------------------------------------------------------ glow bands

// Default colour of a glow band: pale blue-white (Garagon's fins).
constexpr float kGlowBandR = 0.70f, kGlowBandG = 0.85f, kGlowBandB = 1.0f;
// Ramps a band keeps waiting at most.
constexpr int kGlowRampQueue = 16;

struct GlowKey
{
    float start = 0;  // game time the ramp starts
    float dur = 0;    // seconds it takes
    float target = 0; // strength it ends at (0..2)
    float rgb[3] = {kGlowBandR, kGlowBandG, kGlowBandB};
};

// The strength and colour of one band over time: one running ramp, eased in
// and out, plus ramps queued to start later. Each ramp starts from whatever
// the band shows at its start time, so a queued wave never jumps.
struct GlowRamp
{
    float from = 0, to = 0, t0 = 0, t1 = 0;
    float cFrom[3] = {kGlowBandR, kGlowBandG, kGlowBandB};
    float cTo[3] = {kGlowBandR, kGlowBandG, kGlowBandB};
    GlowKey queue[kGlowRampQueue];
    int nQueued = 0; // sorted by start, earliest first

    float Phase(float t) const
    {
        if (t1 <= t0 || t >= t1)
        {
            return 1.0f;
        }
        return t <= t0 ? 0.0f : Smooth01((t - t0) / (t1 - t0));
    }
    // Strength of the running ramp at time t (call Advance first).
    float ValueAt(float t) const { return from + (to - from) * Phase(t); }
    void ColorAt(float t, float out[3]) const
    {
        const float p = Phase(t);
        for (int i = 0; i < 3; i++)
        {
            out[i] = cFrom[i] + (cTo[i] - cFrom[i]) * p;
        }
    }
    // Starts every queued ramp that is due by `now`, in order.
    void Advance(float now)
    {
        while (nQueued > 0 && queue[0].start <= now)
        {
            const GlowKey k = queue[0];
            for (int i = 1; i < nQueued; i++)
            {
                queue[i - 1] = queue[i];
            }
            nQueued--;
            Begin(k);
        }
    }
    // Drops the queue and ramps from the present value to `k` (k.start = now).
    void SetNow(const GlowKey& k)
    {
        Advance(k.start);
        nQueued = 0;
        Begin(k);
    }
    // Queues a ramp; when the queue is full the earliest waiting one is dropped.
    void Queue(const GlowKey& k)
    {
        if (nQueued >= kGlowRampQueue)
        {
            for (int i = 1; i < nQueued; i++)
            {
                queue[i - 1] = queue[i];
            }
            nQueued--;
        }
        int at = nQueued;
        while (at > 0 && queue[at - 1].start > k.start)
        {
            queue[at] = queue[at - 1];
            at--;
        }
        queue[at] = k;
        nQueued++;
    }
    // True while the band can still change.
    bool Busy(float now) const { return nQueued > 0 || now < t1; }

  private:
    void Begin(const GlowKey& k)
    {
        float c[3];
        ColorAt(k.start, c);
        from = ValueAt(k.start);
        for (int i = 0; i < 3; i++)
        {
            cFrom[i] = c[i];
            cTo[i] = Clamp01(k.rgb[i]);
        }
        to = k.target < 0.0f ? 0.0f : (k.target > 2.0f ? 2.0f : k.target);
        t0 = k.start;
        t1 = k.start + (k.dur > 0.0f ? k.dur : 0.0f);
    }
};

// How a band of strength s (0..2) is drawn, night 0 (day) .. 1 (night).
struct GlowBandLook
{
    float emit = 0;    // share of the way the lit colour is drawn to the band colour (self-lit, 0..1)
    float sheen = 0;   // share of the band colour added on top of the texture, so it reads in sunlight
    float heat = 0;    // white added on top of the texture above strength 1 (0..1)
    float fogLift = 0; // share of the fog taken off the band (light carries through haze)
};

inline GlowBandLook GlowBandLookAt(float strength, float night)
{
    GlowBandLook l;
    const float s = strength < 0.0f ? 0.0f : (strength > 2.0f ? 2.0f : strength);
    l.emit = s < 1.0f ? s : 1.0f;
    l.heat = Clamp01(s - 1.0f);
    l.sheen = 0.5f * l.emit;
    l.fogLift = l.emit * (0.45f + 0.4f * Clamp01(night));
    return l;
}

// The colour (0..1 a channel) added on top of the texture for one channel of
// the band colour: the sheen in the band colour, then white for the heat.
inline float GlowBandTop(float channel, const GlowBandLook& l)
{
    const float hot = channel + (1.0f - channel) * 0.6f;
    return Clamp01(channel * l.sheen + hot * 0.8f * l.heat);
}

// Fog visibility (1 = clear) of a band vertex once the band's light is let
// through: never lower than the stock visibility.
inline float GlowLiftVisibility(float visibility, float lift)
{
    visibility = Clamp01(visibility);
    return visibility + (1.0f - visibility) * Clamp01(lift);
}

// ---- look 3 (trait glowLook 1, kjVersion 4): shaded icy blue, below white.
// Look 2 (above) draws a band at strength 1 self-lit and unshaded and adds
// white above 1, so a pale fin turns into a flat white cut-out. Look 3 keeps
// the facets: every band vertex gets a facet term from the main light against
// its normal (half Lambert, so faces turned away still differ), the colour is
// pushed toward a more saturated icy blue as the strength rises, and what is
// added on top of the texture is scaled once per band so that the brightest
// facet of a pale texture stays under kGlow3Ceiling: no channel reaches 255
// over a whole fin, and the darker facets keep their share.

// Brightest texture colour the cap assumes, per channel (0..1): a pale warm stone fin
// (Garagon's fin sheets peak near 0.70 0.65 0.53). A paler or bluer fin texture can clip
// on its brightest facet at the top strengths.
constexpr float kGlow3TexMax[3] = {0.72f, 0.68f, 0.60f};
// Highest output a channel is allowed to reach on that texture (0..1).
constexpr float kGlow3Ceiling = 0.95f;
// Default share of the facet shading kept on a lit band (trait glowShade).
constexpr float kGlow3Shade = 0.55f;

// The band colour pushed away from its own grey toward a saturated hue as the
// strength rises, renormalised so its strongest channel is 1.
inline void GlowIcyTint(const float c[3], float strength, float out[3])
{
    const float s = strength < 0.0f ? 0.0f : (strength > 2.0f ? 2.0f : strength);
    const float e = s < 1.0f ? s : 1.0f;
    const float h = Clamp01(s - 1.0f);
    const float k = 1.0f + 0.3f * e + 0.5f * h;
    const float lum = 0.3f * c[0] + 0.59f * c[1] + 0.11f * c[2];
    float top = 0.0f;
    for (int i = 0; i < 3; i++)
    {
        float v = lum + (c[i] - lum) * k;
        v = v < 0.0f ? 0.0f : (v > 2.0f ? 2.0f : v);
        out[i] = v;
        top = v > top ? v : top;
    }
    for (int i = 0; i < 3; i++)
    {
        out[i] = top > 1e-4f ? out[i] / top : 0.0f;
    }
}

// Facet term (0..1) of a vertex: cosFi is its normal against the main light
// (the engine's own sign: > 0 lit), half Lambert.
inline float GlowFacet(float cosFi)
{
    return Clamp01(cosFi * 0.5f + 0.5f);
}

struct GlowLook3
{
    float tint[3] = {1, 1, 1}; // the saturated band colour
    float mix = 0;             // share of the way the lit colour goes to the glow colour
    float floor = 0;           // facet term of the darkest face (1 - shade, rising a little with heat)
    float top = 0;             // how much of the glow colour is added on top of the texture (after the cap)
    float fogLift = 0;         // as GlowBandLook::fogLift
};

// The look of a band of strength s (0..2) and colour c. litMax: the brightest
// the main light can make a face this frame (0..1, ambient plus full diffuse),
// so the cap holds for the face that faces the sun. shade: glowShade (0..1).
inline GlowLook3 GlowLook3At(float strength, const float c[3], float litMax, float shade, float night)
{
    GlowLook3 l;
    const float s = strength < 0.0f ? 0.0f : (strength > 2.0f ? 2.0f : strength);
    const float e = s < 1.0f ? s : 1.0f;
    const float h = Clamp01(s - 1.0f);
    shade = Clamp01(shade);
    litMax = Clamp01(litMax);
    GlowIcyTint(c, s, l.tint);
    l.floor = (1.0f - shade) + shade * 0.3f * h;
    l.mix = 0.8f * e;
    const float top = 0.32f * e + 0.30f * h;
    // the cap: the brightest facet (term 1) of the palest texture on the face that faces the light
    float f = 1.0f;
    for (int i = 0; i < 3; i++)
    {
        const float col = litMax * (1.0f - l.mix) + l.mix * l.tint[i];
        const float room = kGlow3Ceiling - kGlow3TexMax[i] * col;
        const float add = l.tint[i] * top;
        if (add > 1e-6f)
        {
            const float g = (room > 0.0f ? room : 0.0f) / add;
            f = g < f ? g : f;
        }
    }
    l.top = top * f;
    l.fogLift = e * (0.45f + 0.4f * Clamp01(night));
    return l;
}

// One band vertex: lit (0..1 a channel, the engine's lit colour) and the
// vertex's facet term (GlowFacet) to the colour that multiplies the texture
// and the colour added on top of it (both 0..1 a channel). weight: the
// selection weight (0..1).
inline void GlowLook3Vertex(const GlowLook3& l, const float lit[3], float facet, float weight, float col[3],
                            float add[3])
{
    const float fac = l.floor + (1.0f - l.floor) * Clamp01(facet);
    const float m = l.mix * Clamp01(weight);
    for (int i = 0; i < 3; i++)
    {
        col[i] = lit[i] * (1.0f - m) + m * l.tint[i] * (0.55f + 0.45f * fac);
        add[i] = l.tint[i] * fac * l.top * Clamp01(weight);
    }
}

// ---- look 5 (trait glowLook 2, kjVersion 5): a saturated emissive glow.
// Look 3 stays near the stone's own lit colour, so a pale fin against a pale
// dusk sky reads as pale ice. Look 5 is a light source: the band's colour is
// a saturated colour trait times the strength (0..1), not lit by the sun, and
// from strength 1 to 2 it moves toward a hot colour trait (the leading edge of
// a wave). The stone's own lit colour fades out faster than the glow comes in\n// ((1 - s) squared), so a dim band is a
// darker blue, not a grey mix of tan\n// and blue (seen at 0.3 on the real model, run garlook5real-1). The fin texture
// only shades it: per channel the texel is divided by the texture's average, so a pale or a dark, a warm or a cold fin
// sheet gives the same colour, and only its light and dark facets show.

// Default trait values of look 5.
constexpr float kGlow5Col[3] = {0.20f, 0.50f, 1.00f}; // saturated fin blue (glowColR/G/B)
constexpr float kGlow5Hot[3] = {0.60f, 0.85f, 1.00f}; // white-blue hot edge (glowHotR/G/B)
constexpr float kGlow5Tex = 0.45f;                    // share of the colour the texture shades (glowTex)
constexpr float kGlow5Facet = 0.25f;                  // darkening of faces seen side-on (glowFacet)
constexpr float kGlow5Gain = 1.0f;                    // emissive scale (glowGain)
// Texture average assumed when a band's texture tells none.
constexpr float kGlow5TexAvgFallback = 0.6f;

struct GlowLook5
{
    float mix = 0;      // weight of the glow (= strength up to 1)
    float stone = 1;    // weight of the stone's lit colour ((1 - strength) squared, 0 from 1 up)
    float glow[3] = {}; // the emissive colour (0..2 a channel before the output clamp)
    float fogLift = 0;  // as GlowBandLook::fogLift
};

// The look of a band of strength s (0..2): col and hot are the colour traits,
// gain the emissive scale.
inline GlowLook5 GlowLook5At(float strength, const float col[3], const float hot[3], float gain, float night)
{
    GlowLook5 l;
    const float s = strength < 0.0f ? 0.0f : (strength > 2.0f ? 2.0f : strength);
    const float e = s < 1.0f ? s : 1.0f;
    const float h = Clamp01(s - 1.0f);
    gain = gain < 0.0f ? 0.0f : (gain > 2.0f ? 2.0f : gain);
    l.mix = e;
    l.stone = (1.0f - e) * (1.0f - e);
    for (int i = 0; i < 3; i++)
    {
        l.glow[i] = gain * (Clamp01(col[i]) * (1.0f - h) + Clamp01(hot[i]) * h);
    }
    // a hot edge carries further through the haze than the body
    l.fogLift = e * (0.55f + 0.35f * Clamp01(night)) + 0.1f * h;
    l.fogLift = Clamp01(l.fogLift);
    return l;
}

// Facet term of look 5 (0..1): 1 for a face seen square on, 1 - facetShare
// for one seen edge on. cosView: the face normal against the direction to the
// camera (either sign: a fin is seen from both sides).
inline float Glow5Facet(float cosView, float facetShare)
{
    const float a = cosView < 0.0f ? -cosView : cosView;
    return 1.0f - Clamp01(facetShare) * (1.0f - Clamp01(a));
}

// One band vertex in look 5. lit / litSpec: the engine's lit colour (the one
// that multiplies the texture) and the colour it adds on top (0..1 a channel).
// texAvg: the band texture's average colour (0..1 a channel). texShare: glowTex.
// facet: Glow5Facet. weight: the selection weight (0..1). Out: the colour that
// multiplies the texture and the colour added on top, so that on average the
// pixel is lit * stone * texture + m * glow * facet, with the texture's
// relative light and dark only.
inline void GlowLook5Vertex(const GlowLook5& l, const float lit[3], const float litSpec[3], const float texAvg[3],
                            float texShare, float facet, float weight, float col[3], float add[3])
{
    const float m = l.mix * Clamp01(weight);
    const float st = 1.0f - Clamp01(weight) * (1.0f - l.stone);
    const float w = Clamp01(texShare);
    const float f = Clamp01(facet);
    for (int i = 0; i < 3; i++)
    {
        const float g = l.glow[i] * f;
        const float avg = texAvg[i] > 0.05f ? texAvg[i] : 0.05f;
        // the textured share: texel / average * g * w, as a colour that multiplies the texel
        float mul = g * w / avg;
        float spill = 0.0f;
        if (mul > 1.0f)
        {
            // the vertex colour cannot pass 1: the rest is added flat, at the texture's average
            spill = (mul - 1.0f) * avg;
            mul = 1.0f;
        }
        col[i] = Clamp01(lit[i] * st + mul * m);
        add[i] = Clamp01(litSpec[i] * st + (g * (1.0f - w) + spill) * m);
    }
}

// ---------------------------------------------------------------- rim light
// A warm rim from a sun behind the unit (traits rimLight, rimWidth;
// kjVersion 5). Directions are in one space; normal is the engine's vertex
// normal (its sign: normal * lightDir > 0 on a lit face), lightDir the main
// light's Direction() (the way the light travels), toCam the unit vector from
// the vertex to the camera. Returns the rim strength (0..strength).
// Share of the rim added on top of the texture (the rest lights the texture).
constexpr float kRimTop = 0.3f;

inline float RimTerm(float strength, float width, float normalDotLight, float normalDotCam, float lightDotCam)
{
    if (strength <= 0.0f)
    {
        return 0.0f;
    }
    // the sun behind him: the light travels toward the camera
    const float back = Clamp01(lightDotCam);
    if (back <= 0.0f)
    {
        return 0.0f;
    }
    // seen edge on (either sign of the normal)
    const float a = normalDotCam < 0.0f ? -normalDotCam : normalDotCam;
    const float edge = 1.0f - Clamp01(a);
    // width 0 a thin line (power 8) .. 1 a broad band (power 1.5)
    const float p = 8.0f - 6.5f * Clamp01(width);
    const float e = std::pow(edge, p);
    // the edge on the sun's side (lit or nearly): a face turned away from the sun gets less
    const float side = Smooth01(normalDotLight * 1.5f + 0.6f);
    return strength * back * e * side;
}

// ------------------------------------------- glow on the hardware path
// The remastered renderer lights a unit per pixel, so a vertex's glow reaches it as an affine map of the
// engine's lit colour (display space, 0..1 a channel, as the software path has it): the colour that
// multiplies the texture is lit * mul + emit, `top` is added on top of the texture, and the fog visibility
// is lifted by fogLift (GlowLiftVisibility). Every band look is affine in the lit colour before its output
// clamp, so the maps below are the software path's own formulas (the unit tests compare them). A look
// change goes into the software path's functions (GlowBandLookAt, GlowLook3At, GlowLook3Vertex,
// GlowLook5At, GlowLook5Vertex, RimTerm); looks 3 and 5 are read back through them here, so they carry
// over as long as they stay affine in the lit colour.
struct GlowAffine
{
    float mul[3] = {1, 1, 1};
    float emit[3] = {0, 0, 0};
    float top[3] = {0, 0, 0};
    float fogLift = 0;
};

// Look 2 (glowLook 0): the lit colour drawn toward the band colour by emit * weight, the sheen and the
// heat on top (KaijuGlow.cpp LightBandRun).
inline GlowAffine GlowAffineLook2(const GlowBandLook& look, const float color[3], float weight)
{
    GlowAffine a;
    const float w = Clamp01(weight);
    const float e = Clamp01(look.emit * w);
    GlowBandLook l = look;
    l.sheen *= w;
    l.heat *= w;
    for (int i = 0; i < 3; i++)
    {
        a.mul[i] = 1.0f - e;
        a.emit[i] = Clamp01(color[i]) * e;
        a.top[i] = GlowBandTop(color[i], l);
    }
    a.fogLift = Clamp01(look.fogLift * w);
    return a;
}

// Look 3 (glowLook 1): GlowLook3Vertex read at a lit colour of 0 and of 1.
inline GlowAffine GlowAffineLook3(const GlowLook3& l, float facet, float weight)
{
    GlowAffine a;
    const float zero[3] = {0, 0, 0}, one[3] = {1, 1, 1};
    float c0[3], c1[3], add[3];
    GlowLook3Vertex(l, one, facet, weight, c1, add);
    GlowLook3Vertex(l, zero, facet, weight, c0, add);
    for (int i = 0; i < 3; i++)
    {
        a.mul[i] = c1[i] - c0[i];
        a.emit[i] = c0[i];
        a.top[i] = add[i];
    }
    a.fogLift = Clamp01(l.fogLift * weight);
    return a;
}

// Look 5 (glowLook 2): GlowLook5Vertex read at a lit colour of 0 and of a small probe (its output clamp
// at 1 is out of the probe's reach). The stock specular's share (the same `stone` factor) is not carried:
// the hardware path scales its gloss with mul.
inline GlowAffine GlowAffineLook5(const GlowLook5& l, const float texAvg[3], float texShare, float facet,
                                  float weight)
{
    GlowAffine a;
    constexpr float kProbe = 1.0f / 64.0f;
    const float zero[3] = {0, 0, 0}, probe[3] = {kProbe, kProbe, kProbe};
    float c0[3], a0[3], cp[3], ap[3];
    GlowLook5Vertex(l, zero, zero, texAvg, texShare, facet, weight, c0, a0);
    GlowLook5Vertex(l, probe, zero, texAvg, texShare, facet, weight, cp, ap);
    for (int i = 0; i < 3; i++)
    {
        a.mul[i] = Clamp01((cp[i] - c0[i]) / kProbe);
        a.emit[i] = c0[i];
        a.top[i] = a0[i];
    }
    a.fogLift = Clamp01(l.fogLift * weight);
    return a;
}

// [garagon round 3, GLOW] ---- look 6 (trait glowLook 3): glowing rock.
// Look 5 lays one flat emissive colour over the whole fin and fades the lit stone evenly, so a lit fin is a
// flat blue cut-out and a fading one is an even tan and blue mix (grey lavender against a dusk sky). Look 6
// gives every band vertex a CORE weight c (0 on the fin's thin outer edge, 1 in its thick middle), computed
// once per shape at load (GlowCoreOfComponent below, per connected piece of the band), and then:
//  - coverage: a vertex starts to glow at strength (1 - c) * glowCore and is fully lit 1 - glowCore later, so
//    as the strength falls the glow retreats into the core and the edges are rock again first (cooling rock);
//  - profile: at full coverage the edge is lit at glowEdge of the core's brightness (soft edge falloff);
//  - hot core: the core is pushed toward the hot colour by glowHotCore * c cubed (all of it hot at strength 2);
//  - fading: the lit stone comes back as (1 - coverage) squared, so a dying glow passes through darker rock;
//  - rock: under the glow glowStone of the stone's lit brightness stays, tinted to the glow's hue, and the
//    glow goes through the texel (glowTex), so the rock's facets and texture show through.
// A GPU shader computes the same per pixel from one extra per-vertex value (c) and the band's strength.
constexpr float kGlow6Core = 0.6f;    // glowCore: share of the strength range the glow retreats over
constexpr float kGlow6Edge = 0.35f;   // glowEdge: brightness of the thin edge against the core, fully lit
constexpr float kGlow6HotCore = 0.45f; // glowHotCore: share of the way the core goes to the hot colour at 1
constexpr float kGlow6Stone = 0.35f;  // glowStone: share of the lit stone kept under a full glow (hue tinted)
constexpr float kGlow6Ramp = 0.25f;   // longest stretch of the strength over which one vertex goes from rock to lit
// [garagon glow 7, 2026-12-07] glowLight (0..4, 0 = round 3's look exactly): the fins as a light source. Round 3's
// glow is capped at the texel's own colour (a blue that can never be brighter than the rock is), so the fins
// read as blue paint. With glowLight > 0 the textured glow is held at kGlow6BodyCap and never spilled flat onto
// the top (a mid blue in which the rock's texture and facets stay), and a core light is laid on top of the
// texture: glowLight * coverage * c cubed * sqrt(strength) * (1 + strength over 1), in the glow
// colour itself (the owner, 2026-12-07: "blue blue blue", no white core), so the thick middle of a fin is an
// intense saturated blue above display white (it blooms blue) and its thin edges stay blue rock.
constexpr float kGlow6BodyCap = 0.6f; // the textured glow's ceiling: a mid blue the core light stands out of

struct GlowLook6
{
    float s = 0;        // strength 0..2
    float e = 0;        // min(s, 1)
    float h = 0;        // s - 1, 0..1
    float spread = kGlow6Core;
    float edge = kGlow6Edge;
    float hotCore = kGlow6HotCore;
    float stone = kGlow6Stone;
    float col[3] = {};  // the colour trait times the gain
    float hot[3] = {};  // the hot colour trait times the gain
    float tint[3] = {1, 1, 1}; // the colour trait with its strongest channel at 1 (the hue of the kept stone)
    float fogLift = 0;
    float light = 0; // [garagon glow 7] glowLight 0..4: light above white (0 = round 3's look)
};

inline GlowLook6 GlowLook6At(float strength, const float col[3], const float hot[3], float gain, float night,
                             float spread, float edge, float hotCore, float stone, float light = 0.0f)
{
    GlowLook6 l;
    l.light = light < 0.0f ? 0.0f : (light > 4.0f ? 4.0f : light);
    l.s = strength < 0.0f ? 0.0f : (strength > 2.0f ? 2.0f : strength);
    l.e = l.s < 1.0f ? l.s : 1.0f;
    l.h = Clamp01(l.s - 1.0f);
    gain = gain < 0.0f ? 0.0f : (gain > 2.0f ? 2.0f : gain);
    l.spread = Clamp01(spread);
    l.edge = Clamp01(edge);
    l.hotCore = Clamp01(hotCore);
    l.stone = Clamp01(stone);
    float top = 0.0f;
    for (int i = 0; i < 3; i++)
    {
        l.col[i] = gain * Clamp01(col[i]);
        l.hot[i] = gain * Clamp01(hot[i]);
        top = Clamp01(col[i]) > top ? Clamp01(col[i]) : top;
    }
    for (int i = 0; i < 3; i++)
    {
        l.tint[i] = top > 1e-4f ? Clamp01(col[i]) / top : 1.0f;
    }
    l.fogLift = Clamp01(l.e * (0.55f + 0.35f * Clamp01(night)) + 0.1f * l.h);
    return l;
}

// How lit one vertex of core weight c is (0..1): its coverage times its share of the profile, before the
// strength's own level. Exposed for the tests and the fin light.
inline float Glow6Coverage(const GlowLook6& l, float core)
{
    const float c = Clamp01(core);
    const float t0 = (1.0f - c) * l.spread;
    // each vertex flips over a short stretch of the strength (at most kGlow6Ramp), so at any moment a fin is
    // mostly either lit or rock, not one even mix of the two
    float ramp = 1.0f - l.spread;
    ramp = ramp < 0.05f ? 0.05f : (ramp > kGlow6Ramp ? kGlow6Ramp : ramp);
    return Smooth01((l.e - t0) / ramp);
}

// [garagon glow 7] The core's light of one vertex, in the glow colour (added on top of the texture; 0 when glowLight is
// 0). a: the vertex's coverage times its weight; facet: as look 5.
inline void Glow6CoreLight(const GlowLook6& l, float core, float a, float facet, float out[3])
{
    const float c = Clamp01(core);
    const float k = l.light * a * c * c * c * std::sqrt(l.e) * (1.0f + l.h) * Clamp01(facet);
    for (int i = 0; i < 3; i++)
    {
        out[i] = k * l.col[i];
    }
}

// One band vertex in look 6. lit / litSpec: the engine's lit colour and its added colour (0..1 a channel).
// texAvg, texShare, facet, weight: as look 5. core: the vertex's core weight. Out: the colour that multiplies
// the texel and the colour added on top. Strength 0 gives back lit and litSpec exactly (plain lit stone).
inline void GlowLook6Vertex(const GlowLook6& l, const float lit[3], const float litSpec[3], const float texAvg[3],
                            float texShare, float facet, float core, float weight, float col[3], float add[3])
{
    const float c = Clamp01(core);
    const float a = Glow6Coverage(l, c) * Clamp01(weight);
    const float prof = l.edge + (1.0f - l.edge) * c;
    const float level = std::sqrt(l.e);
    const float b = a * prof * level * Clamp01(facet);
    const float hm = Clamp01(l.h + l.hotCore * c * c * c * l.e * (1.0f - l.h));
    // the rock's own lit colour comes back late as the glow dies ((1 - a) squared): the fading fin passes through
    // a darker cooling rock, never an even mix of tan and blue as bright as the dusk sky (the "ghost")
    const float back = (1.0f - a) * (1.0f - a);
    const float w = Clamp01(texShare);
    const float lum = 0.3f * lit[0] + 0.59f * lit[1] + 0.11f * lit[2];
    // [garagon glow 7] glowLight: a core light on top (clamped here at 1, as the software path holds every
    // colour; the hardware path carries it above white, GlowAffineLook6)
    float coreLight[3] = {0, 0, 0};
    if (l.light > 0.0f)
    {
        Glow6CoreLight(l, c, a, facet, coreLight);
    }
    for (int i = 0; i < 3; i++)
    {
        const float g = b * (l.col[i] * (1.0f - hm) + l.hot[i] * hm);
        const float avg = texAvg[i] > 0.05f ? texAvg[i] : 0.05f;
        float mul = g * w / avg;
        float spill = 0.0f;
        if (mul > 1.0f)
        {
            spill = (mul - 1.0f) * avg;
            mul = 1.0f;
        }
        const float stoneCol = lit[i] * back + a * l.stone * lum * l.tint[i];
        col[i] = Clamp01(stoneCol + mul);
        add[i] = Clamp01(litSpec[i] * back + g * (1.0f - w) + spill + coreLight[i]);
    }
}

// The smallest axis of a 3x3 symmetric matrix (xx, xy, xz, yy, yz, zz): the normal of the plane a thin
// piece lies in. False when the matrix has no clear smallest axis (a point or a ball).
inline bool SmallestAxis(const float m[6], float out[3])
{
    const double xx = m[0], xy = m[1], xz = m[2], yy = m[3], yz = m[4], zz = m[5];
    const double p1 = xy * xy + xz * xz + yz * yz;
    const double q = (xx + yy + zz) / 3.0;
    const double p2 = (xx - q) * (xx - q) + (yy - q) * (yy - q) + (zz - q) * (zz - q) + 2.0 * p1;
    const double p = std::sqrt(p2 / 6.0);
    if (p < 1e-9)
    {
        return false;
    }
    const double bxx = (xx - q) / p, byy = (yy - q) / p, bzz = (zz - q) / p, bxy = xy / p, bxz = xz / p,
                 byz = yz / p;
    double r = (bxx * (byy * bzz - byz * byz) - bxy * (bxy * bzz - byz * bxz) + bxz * (bxy * byz - byy * bxz)) / 2.0;
    r = r < -1.0 ? -1.0 : (r > 1.0 ? 1.0 : r);
    const double phi = std::acos(r) / 3.0;
    const double lo = q + 2.0 * p * std::cos(phi + 2.0943951023931953);
    // rows of (m - lo I); the eigenvector is the longest cross product of two of them
    const double a[3][3] = {{xx - lo, xy, xz}, {xy, yy - lo, yz}, {xz, yz, zz - lo}};
    double best[3] = {0, 0, 0}, bestLen = 0;
    for (int i = 0; i < 3; i++)
    {
        const double* u = a[i];
        const double* v = a[(i + 1) % 3];
        const double c[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
        const double len = c[0] * c[0] + c[1] * c[1] + c[2] * c[2];
        if (len > bestLen)
        {
            bestLen = len;
            best[0] = c[0];
            best[1] = c[1];
            best[2] = c[2];
        }
    }
    if (bestLen < 1e-18)
    {
        return false;
    }
    const double inv = 1.0 / std::sqrt(bestLen);
    for (int i = 0; i < 3; i++)
    {
        out[i] = (float)(best[i] * inv);
    }
    return true;
}

// The core weight of every vertex of one connected piece of a band (a fin): pos holds n points (x, y, z).
// A fin is a thin slab: its outline lies in its middle plane and its faces stand off it, thickest at the
// base. c = the distance from the piece's best-fit middle plane over the largest such distance in the piece:
// 0 on the thin outer edge, 1 at the thickest part of the faces. A piece with no clear plane gets 1.
inline void GlowCoreOfComponent(const float* pos, int n, float* out)
{
    if (n <= 0)
    {
        return;
    }
    double mean[3] = {0, 0, 0};
    for (int k = 0; k < n; k++)
    {
        for (int i = 0; i < 3; i++)
        {
            mean[i] += pos[3 * k + i];
        }
    }
    for (int i = 0; i < 3; i++)
    {
        mean[i] /= n;
    }
    float cov[6] = {0, 0, 0, 0, 0, 0};
    for (int k = 0; k < n; k++)
    {
        const float d[3] = {(float)(pos[3 * k] - mean[0]), (float)(pos[3 * k + 1] - mean[1]),
                            (float)(pos[3 * k + 2] - mean[2])};
        cov[0] += d[0] * d[0];
        cov[1] += d[0] * d[1];
        cov[2] += d[0] * d[2];
        cov[3] += d[1] * d[1];
        cov[4] += d[1] * d[2];
        cov[5] += d[2] * d[2];
    }
    float axis[3];
    if (n < 4 || !SmallestAxis(cov, axis))
    {
        for (int k = 0; k < n; k++)
        {
            out[k] = 1.0f;
        }
        return;
    }
    float dmax = 0.0f;
    for (int k = 0; k < n; k++)
    {
        float d = (float)((pos[3 * k] - mean[0]) * axis[0] + (pos[3 * k + 1] - mean[1]) * axis[1] +
                          (pos[3 * k + 2] - mean[2]) * axis[2]);
        d = d < 0.0f ? -d : d;
        out[k] = d;
        dmax = d > dmax ? d : dmax;
    }
    for (int k = 0; k < n; k++)
    {
        out[k] = dmax > 1e-4f ? Clamp01(out[k] / dmax) : 1.0f;
    }
}

// ---- fin light (trait finLight, finReach): the lit fins cast their colour on the hide round them. Every
// vertex that is in no band gets, once per shape at load, its distance to the nearest band vertex and that
// band; each frame it takes finLight * the band's level * (1 - d / reach) squared * a facing term
// (kFinBack .. 1 as its normal turns toward that band vertex) of the band's colour.
constexpr float kFinReach = 7.0f; // finReach default (m)
constexpr float kFinTop = 0.3f;   // share of the fin light added on top of the texture (the rest lights it)
constexpr float kFinBack = 0.15f; // share a face turned away from the fin still gets (the facing term is kFinBack .. 1)

inline float FinLightTerm(float strength, float reach, float dist, float normalDotToFin)
{
    if (strength <= 0.0f || reach <= 0.0f || dist >= reach)
    {
        return 0.0f;
    }
    const float f = 1.0f - (dist > 0.0f ? dist : 0.0f) / reach;
    return strength * f * f * (kFinBack + (1.0f - kFinBack) * Clamp01(normalDotToFin));
}
// [garagon round 3, GLOW] end

// [glow-gpu] Look 6 (glowLook 3) on the hardware path: GlowLook6Vertex read at a lit colour of 0 and of a
// small grey probe, as look 5. Look 6 keeps glowStone of the stone's lit LUMA, tinted to the glow's hue, a
// term that mixes the channels; the affine map holds one weight per channel, so it is exact for a grey lit
// colour (the probe) and for a coloured light it tints the light's own colour instead of its luma. The
// stock specular's share ((1 - coverage) squared) is not carried: the hardware path scales its gloss with mul.
inline GlowAffine GlowAffineLook6(const GlowLook6& l, const float texAvg[3], float texShare, float facet, float core,
                                  float weight)
{
    GlowAffine a;
    if (l.light > 0.0f)
    {
        // [garagon glow 7] glowLight: the same look written out: the lit stone's share before the software
        // path's cap at 1 (exact under a grey light), the textured glow up to kGlow6BodyCap with no flat spill
        // onto the top, the untextured share and the core light on top, above white.
        const float c = Clamp01(core);
        const float cov = Glow6Coverage(l, c) * Clamp01(weight);
        const float prof = l.edge + (1.0f - l.edge) * c;
        const float b = cov * prof * std::sqrt(l.e) * Clamp01(facet);
        const float hm = Clamp01(l.h + l.hotCore * c * c * c * l.e * (1.0f - l.h));
        const float back = (1.0f - cov) * (1.0f - cov);
        const float w = Clamp01(texShare);
        float coreLight[3];
        Glow6CoreLight(l, c, cov, facet, coreLight);
        for (int i = 0; i < 3; i++)
        {
            const float g = b * (l.col[i] * (1.0f - hm) + l.hot[i] * hm);
            const float avg = texAvg[i] > 0.05f ? texAvg[i] : 0.05f;
            const float m = back + cov * l.stone * l.tint[i];
            a.mul[i] = Clamp01(m);
            const float e = g * w / avg;
            a.emit[i] = e < kGlow6BodyCap ? e : kGlow6BodyCap;
            a.top[i] = g * (1.0f - w) + coreLight[i];
        }
        a.fogLift = Clamp01(l.fogLift * Clamp01(weight) * Glow6Coverage(l, core));
        return a;
    }
    constexpr float kProbe = 1.0f / 64.0f;
    const float zero[3] = {0, 0, 0}, probe[3] = {kProbe, kProbe, kProbe};
    float c0[3], a0[3], cp[3], ap[3];
    GlowLook6Vertex(l, zero, zero, texAvg, texShare, facet, core, weight, c0, a0);
    GlowLook6Vertex(l, probe, zero, texAvg, texShare, facet, core, weight, cp, ap);
    for (int i = 0; i < 3; i++)
    {
        a.mul[i] = Clamp01((cp[i] - c0[i]) / kProbe);
        a.emit[i] = c0[i];
        a.top[i] = a0[i];
    }
    a.fogLift = Clamp01(l.fogLift * Clamp01(weight) * Glow6Coverage(l, core));
    return a;
}

// ------------------------------------------------------------ aim layer

// Yaw and pitch of a unit's aim layer over time (kjAim): one eased ramp from
// the value shown when it was set, in game time. Degrees.
struct AimRamp
{
    float from[2] = {0, 0};
    float to[2] = {0, 0};
    float t0 = 0, t1 = 0;

    float Phase(float t) const
    {
        if (t1 <= t0 || t >= t1)
        {
            return 1.0f;
        }
        return t <= t0 ? 0.0f : Smooth01((t - t0) / (t1 - t0));
    }
    void ValueAt(float t, float out[2]) const
    {
        const float p = Phase(t);
        out[0] = from[0] + (to[0] - from[0]) * p;
        out[1] = from[1] + (to[1] - from[1]) * p;
    }
    // Ramps from the value shown at `now` to (yaw, pitch) over `seconds`.
    void Set(float now, float yaw, float pitch, float seconds)
    {
        float cur[2];
        ValueAt(now, cur);
        from[0] = cur[0];
        from[1] = cur[1];
        to[0] = yaw;
        to[1] = pitch;
        t0 = now;
        t1 = now + (seconds > 0.0f ? seconds : 0.0f);
    }
    float SecondsLeft(float now) const { return now < t1 ? t1 - now : 0.0f; }
};

// Largest turn the aim layer takes, degrees (yaw either way, pitch either way).
constexpr float kAimMaxYaw = 90.0f;
constexpr float kAimMaxPitch = 60.0f;

inline float ClampAim(float v, float limit)
{
    return v < -limit ? -limit : (v > limit ? limit : v);
}

// ------------------------------------------------------------ planted blend

// Share of a walk's step the body takes in one frame while the walk blends in
// from a stand, when the standing foot is to stay planted. The pose is
// (1 - f) * stand + f * walk(t), and in the walk clip the planted foot recedes
// from the body in step with t, so the foot stays where it is only when the
// body has advanced by step * t * f. The stock rule advances it by
// step * (t1 - t0) * f0 a frame, which leaves the foot dragged back by
// step * integral(t df). t0, t1: clip phase before and after the frame;
// f0, f1: blend factor before and after.
inline float PlantedBlendShare(float t0, float t1, float f0, float f1)
{
    return t1 * f1 - t0 * f0;
}

// ------------------------------------------------------------ camera shake

// How hard one tremor is felt: strength at the source out to fullRadius,
// falling to nothing at zeroRadius, with a very short attack and a decay that
// is gone when the duration is over.
inline float TremorGain(float strength, float dist, float fullRadius, float zeroRadius, float age, float duration)
{
    if (strength <= 0.0f || duration <= 0.0f || age < 0.0f || age >= duration)
    {
        return 0.0f;
    }
    float space = 1.0f;
    if (dist > fullRadius)
    {
        if (zeroRadius <= fullRadius || dist >= zeroRadius)
        {
            return 0.0f;
        }
        float t = (dist - fullRadius) / (zeroRadius - fullRadius);
        space = (1.0f - t) * (1.0f - t);
    }
    const float attack = 0.03f;
    float rise = age < attack ? age / attack : 1.0f;
    float t = age / duration;
    float decay = (1.0f - t) * (1.0f - t);
    return strength * space * rise * decay;
}

struct ShakeOffset
{
    float right = 0, up = 0, forward = 0; // metres, camera space
    float pitch = 0, yaw = 0, roll = 0;   // radians
};

// The largest total gain the camera takes; several tremors add up to this.
constexpr float kShakeMaxGain = 3.0f;

// Camera offset for a total gain at time t (seconds). A sum of sines at
// unrelated rates, so it never visibly repeats and needs no state.
inline ShakeOffset ShakeAt(float t, float gain, float freq = 7.0f)
{
    ShakeOffset o;
    if (gain <= 0.0f)
    {
        return o;
    }
    if (gain > kShakeMaxGain)
    {
        gain = kShakeMaxGain;
    }
    const float w = 6.2831853f * freq * t;
    auto wave = [w](float a, float b, float pa, float pb)
    { return 0.62f * std::sin(w * a + pa) + 0.38f * std::sin(w * b + pb); };
    o.up = 0.035f * gain * wave(1.00f, 2.37f, 0.0f, 1.3f);
    o.right = 0.020f * gain * wave(0.83f, 1.91f, 2.1f, 0.4f);
    o.forward = 0.010f * gain * wave(1.21f, 2.83f, 4.0f, 2.2f);
    o.pitch = 0.0110f * gain * wave(0.91f, 2.11f, 0.7f, 3.1f);
    o.roll = 0.0085f * gain * wave(1.13f, 1.79f, 5.2f, 1.9f);
    o.yaw = 0.0045f * gain * wave(0.77f, 2.53f, 3.3f, 0.2f);
    return o;
}

// ------------------------------------------------------------------ steer

// Signed turn (radians, -pi..pi) from a heading to a wanted heading, both
// measured clockwise from north as atan2(x, z).
inline float HeadingError(float heading, float wanted)
{
    const float pi = 3.14159265f;
    float d = std::fmod(wanted - heading, 2.0f * pi);
    if (d > pi)
    {
        d -= 2.0f * pi;
    }
    if (d < -pi)
    {
        d += 2.0f * pi;
    }
    return d;
}

// ---------------------------------------------------------------- damage

// Total damage after a hit when a ceiling is set (ceiling < 0 = none).
inline float ClampDamage(float total, float ceiling)
{
    if (ceiling < 0.0f)
    {
        return total;
    }
    return total > ceiling ? ceiling : total;
}

// ---------------------------------------------------------------- the beam's fire

// What one ignition point of a kaiju's beam (kj\beam\fns.sqf KJ_beam_fnIgnite,
// kjBeamFire) asks of the native fire lane (World/Simulation/FireSpreadWorld.hpp)
// while it is on. Why it burns:
//   Trail  the line the beam burns into the ground, where it meets the ground;
//   Razed  the ground under a building or tree it has brought down;
//   Heat   its heat on a building it is about to bring down (before the fall:
//          the lane never lights a building that is already destroyed);
//   Wreck  a vehicle it wrecked, which asks nothing: the lane lights a wreck
//          from its own fuel (firespread::NotifyWreck).
// The lane then decides everything else by its own rules: which cells carry
// fuel, how the fire spreads and burns out, whether a building catches.
enum class BeamFireWhy : int
{
    Trail = 0,
    Wreck = 1,
    Razed = 2,
    Heat = 3,
};

// The fuel cells within cellRadiusM (firespread::NotifyIgniteArea) and the
// buildings within buildingRadiusM (a fireball's pass, firespread::
// NotifyBuildingHeat); 0 asks nothing.
struct BeamFirePlan
{
    float cellRadiusM = 0.0f;
    float buildingRadiusM = 0.0f;
};

// The ground a touch lights: 2 m plus 6 m at full strength, the footprint the
// beam's scripted after-fire has always used.
constexpr float kBeamCellBaseM = 2.0f;
constexpr float kBeamCellPerStrengthM = 6.0f;

inline BeamFirePlan PlanBeamFire(BeamFireWhy why, float strength, float burnRadiusM)
{
    BeamFirePlan p;
    const float s = Clamp01(strength);
    switch (why)
    {
        case BeamFireWhy::Trail:
        case BeamFireWhy::Razed:
            p.cellRadiusM = kBeamCellBaseM + kBeamCellPerStrengthM * s;
            break;
        case BeamFireWhy::Heat:
            p.buildingRadiusM = burnRadiusM > 0.0f ? burnRadiusM : 0.0f;
            break;
        case BeamFireWhy::Wreck:
            break;
    }
    return p;
}

// "trail", "wreck", "razed" or "heat" (the script's words); false otherwise.
inline bool ParseBeamFireWhy(const char* word, BeamFireWhy& why)
{
    if (!word)
    {
        return false;
    }
    struct Name
    {
        const char* name;
        BeamFireWhy why;
    };
    static const Name kNames[] = {{"trail", BeamFireWhy::Trail},
                                  {"wreck", BeamFireWhy::Wreck},
                                  {"razed", BeamFireWhy::Razed},
                                  {"heat", BeamFireWhy::Heat}};
    for (const Name& n : kNames)
    {
        const char* a = n.name;
        const char* b = word;
        while (*a && *a == *b)
        {
            ++a;
            ++b;
        }
        if (*a == 0 && *b == 0)
        {
            why = n.why;
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------- AI engagement (trait aiEngage)

// The stock AI values a weapon against a target by what one hit does to it
// (EntityAI::WhatShootResult, Target.cpp) and refuses the weapon outright when
//   hit / armor < kEngageRelGate, or
//   hit^2 / armor * (0.27 / radius)^2 < kEngageChangeGate.
// A kaiju's armor (700) and geometry radius (about 21 m) fail every rifle,
// machine gun, grenade and light cannon at these gates, so hostile riflemen,
// MG teams and AA guns never shoot at him; only tank guns and launchers pass.
// With the aiEngage trait on (0..1) such a weapon stays usable: a burst of at
// most kEngageMaxHits hits is credited aiEngage * kEngageChangeGate in all,
// scaled down by how far the weapon is under the first gate. A weapon that
// passes the stock gates is valued exactly as before, and its single hit is
// worth at least kEngageChangeGate, as much as a whole credited burst: a tank
// still uses its gun and an AT soldier his launcher.
constexpr float kEngageRelGate = 0.1f;
constexpr float kEngageChangeGate = 0.004f;
// under this hit / armor a round is not credited at all (flares, smoke, practice rounds)
constexpr float kEngageMinRel = 0.005f;
constexpr int kEngageMaxHits = 15;

// Damage one hit changes in the stock estimate.
inline float EngageStockChange(float hit, float invArmor, float tgtRadius)
{
    const float r = 0.27f / tgtRadius;
    return hit * hit * invArmor * r * r;
}

// True when the stock gates accept the weapon.
inline bool EngageStockPasses(float hit, float invArmor, float tgtRadius)
{
    return hit * invArmor >= kEngageRelGate && EngageStockChange(hit, invArmor, tgtRadius) >= kEngageChangeGate;
}

// Damage one hit is credited with when the stock gates refuse the weapon and
// the target carries aiEngage; 0 = still refused (trait off, or a round too
// weak to count). The caller counts at most kEngageMaxHits such hits.
inline float EngageCreditedChange(float hit, float invArmor, float aiEngage)
{
    if (aiEngage <= 0.0f || hit <= 0.0f)
    {
        return 0.0f;
    }
    const float rel = hit * invArmor;
    if (rel < kEngageMinRel)
    {
        return 0.0f;
    }
    const float share = rel >= kEngageRelGate ? 1.0f : rel / kEngageRelGate;
    return Clamp01(aiEngage) * kEngageChangeGate * share / (float)kEngageMaxHits;
}

// ---------------------------------------------------------------- steer (kjSteer)

// Smallest arrive radius kjSteer honours. Below it a walking man could step
// past the point between two pilot ticks. It used to be 1 m, whatever the script
// asked for: a point within 1 m counted as reached before he took a step, and
// a man sent 1.5 m stopped 0.67 m short (issue #251).
constexpr float kSteerMinArrive = 0.25f;
// Arrive radius when the script gives none (or 0): a quarter of the unit's
// radius, never under this (sized for the kaiju).
constexpr float kSteerDefaultArrive = 3.0f;

// The arrive radius of a kjSteer to a point: the script's radius, at least
// kSteerMinArrive; or, when it gave none (asked <= 0), the default.
inline float SteerArriveRadius(float asked, float unitRadius)
{
    if (asked > 0.0f)
    {
        return asked < kSteerMinArrive ? kSteerMinArrive : asked;
    }
    const float r = unitRadius * 0.25f;
    return r > kSteerDefaultArrive ? r : kSteerDefaultArrive;
}

} // namespace Poseidon::Kaiju

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include <Poseidon/Game/Kaiju/KaijuMath.hpp>
#include <Poseidon/Game/Kaiju/Kaiju.hpp>
#include <Poseidon/Game/Kaiju/KaijuAim.hpp>
#include <Poseidon/World/Simulation/FireSpreadWorld.hpp>
#include <cmath>

using namespace Poseidon::Kaiju;

TEST_CASE("Kaiju traits default to stock behaviour", "[kaiju]")
{
    Traits t;
    REQUIRE(t.farDraw == 0);
    REQUIRE(t.wadeDepth == 0);
    REQUIRE_FALSE(t.obstacleBlind);
    REQUIRE_FALSE(t.noSpeedDamage);
    REQUIRE(t.damageCeiling < 0);
    REQUIRE_FALSE(t.hitReport);
    REQUIRE(t.stepShake == 0);
    REQUIRE(t.gridRadius == 0);
}

TEST_CASE("Kaiju far fog floor is a silhouette that thins and ends at the limit", "[kaiju][fardraw]")
{
    const float fogEnd = 900, limit = 6000, contrast = 0.5f;
    // off: no limit, no contrast, past the limit
    REQUIRE(FarFogFloor(2000, fogEnd, 0, contrast) == 0);
    REQUIRE(FarFogFloor(2000, fogEnd, limit, 0) == 0);
    REQUIRE(FarFogFloor(limit, fogEnd, limit, contrast) == 0);
    REQUIRE(FarFogFloor(limit + 1, fogEnd, limit, contrast) == 0);
    // at the fog end the floor is the contrast asked for
    REQUIRE(FarFogFloor(fogEnd, fogEnd, limit, contrast) == Catch::Approx(contrast));
    // and never above it, closer in
    REQUIRE(FarFogFloor(100, fogEnd, limit, contrast) == Catch::Approx(contrast));
    // it only falls with distance, and reaches zero without a step
    float prev = contrast;
    for (float d = fogEnd; d <= limit; d += 50)
    {
        float f = FarFogFloor(d, fogEnd, limit, contrast);
        REQUIRE(f <= prev + 1e-5f);
        REQUIRE(f >= 0);
        prev = f;
    }
    REQUIRE(FarFogFloor(limit - 1, fogEnd, limit, contrast) < 0.01f);
    // still a readable shape half way out
    REQUIRE(FarFogFloor(3000, fogEnd, limit, contrast) > 0.3f);
    // contrast is clamped to a visibility
    REQUIRE(FarFogFloor(fogEnd, fogEnd, limit, 5) == Catch::Approx(1.0f));
}

TEST_CASE("Kaiju far pass takes over where the far plane would cut the unit", "[kaiju][fardraw]")
{
    REQUIRE_FALSE(FarNeedsOwnPass(700, 25, 900));
    REQUIRE(FarNeedsOwnPass(870, 25, 900));
    REQUIRE(FarNeedsOwnPass(3000, 25, 900));

    ClipBracket b = FarClipBracket(3000, 25);
    REQUIRE(b.zNear < 3000 - 25);
    REQUIRE(b.zFar > 3000 + 25);
    REQUIRE(b.zNear > 0);
    // a unit the camera stands inside of still gets a valid bracket
    ClipBracket c = FarClipBracket(10, 25);
    REQUIRE(c.zNear >= 5);
    REQUIRE(c.zFar > c.zNear);
    // the depth split leaves both parts a real range
    REQUIRE(kFarDepthSplit > 0.5f);
    REQUIRE(kFarDepthSplit < 1.0f);
}

TEST_CASE("Kaiju far ground haze grows from nothing and stops at half the body", "[kaiju][fardraw]")
{
    const float clipFar = 900, radius = 40, height = 40, feetRelY = 14;
    // where the far pass takes over the band covers nothing: its top is at the feet
    HazeBand start = FarHazeBand(clipFar, radius, feetRelY, height, clipFar, clipFar);
    const float scale0 = (clipFar - radius) / clipFar;
    REQUIRE(start.topY == Catch::Approx(feetRelY * scale0));
    REQUIRE(start.midY < start.topY);
    // far out it is solid to his shins and gone a little over half the body
    HazeBand full = FarHazeBand(3000, radius, feetRelY, height, 3000, clipFar);
    const float scale = (3000.0f - radius) / 3000.0f;
    REQUIRE(full.z == Catch::Approx(3000.0f - radius));
    REQUIRE(full.midY == Catch::Approx((feetRelY + 0.12f * height) * scale));
    REQUIRE(full.topY == Catch::Approx((feetRelY + 0.55f * height) * scale));
    // and it is all there a tenth of a view distance past the far plane
    HazeBand soon = FarHazeBand(1.1f * clipFar, radius, feetRelY, height, 1.1f * clipFar, clipFar);
    REQUIRE(soon.topY == Catch::Approx((feetRelY + 0.55f * height) * (1.1f * clipFar - radius) / (1.1f * clipFar)));
    // it only rises with distance
    float prevTop = -1e9f;
    for (float d = clipFar; d < 2000; d += 25)
    {
        HazeBand b = FarHazeBand(d, radius, feetRelY, height, d, clipFar);
        REQUIRE(b.topY >= prevTop - 1e-3f);
        REQUIRE(b.topY > b.midY);
        prevTop = b.topY;
    }
    // a unit almost on the camera still gets a band in front of the near plane
    REQUIRE(FarHazeBand(20, radius, feetRelY, height, 1000, clipFar).z >= 10);
}

TEST_CASE("Kaiju tremor gain falls with distance and dies with time", "[kaiju][shake]")
{
    // full strength inside the full radius, just after the attack
    REQUIRE(TremorGain(2, 10, 50, 300, 0.03f, 3) == Catch::Approx(2 * 0.99f * 0.99f));
    // nothing before it starts, after it ends, or past the zero radius
    REQUIRE(TremorGain(2, 10, 50, 300, -0.1f, 3) == 0);
    REQUIRE(TremorGain(2, 10, 50, 300, 3, 3) == 0);
    REQUIRE(TremorGain(2, 300, 50, 300, 0.5f, 3) == 0);
    REQUIRE(TremorGain(2, 1000, 50, 300, 0.5f, 3) == 0);
    REQUIRE(TremorGain(0, 10, 50, 300, 0.5f, 3) == 0);
    // monotone in distance and, after the attack, in time
    float prev = 1e9f;
    for (float d = 0; d <= 320; d += 10)
    {
        float g = TremorGain(2, d, 50, 300, 0.5f, 3);
        REQUIRE(g <= prev);
        prev = g;
    }
    prev = 1e9f;
    for (float age = 0.05f; age < 3; age += 0.05f)
    {
        float g = TremorGain(2, 10, 50, 300, age, 3);
        REQUIRE(g <= prev);
        prev = g;
    }
    // a zero radius not past the full radius is a hard edge, not a divide by zero
    REQUIRE(TremorGain(1, 60, 50, 50, 0.5f, 3) == 0);
}

TEST_CASE("Kaiju shake offset is bounded and scales with gain", "[kaiju][shake]")
{
    ShakeOffset none = ShakeAt(12.3f, 0);
    REQUIRE(none.up == 0);
    REQUIRE(none.pitch == 0);
    float maxUp1 = 0, maxUp3 = 0, maxPitch = 0;
    for (int i = 0; i < 2000; i++)
    {
        float t = i * 0.0137f;
        ShakeOffset a = ShakeAt(t, 1);
        ShakeOffset b = ShakeAt(t, 3);
        ShakeOffset huge = ShakeAt(t, 100);
        maxUp1 = std::fmax(maxUp1, std::fabs(a.up));
        maxUp3 = std::fmax(maxUp3, std::fabs(b.up));
        maxPitch = std::fmax(maxPitch, std::fabs(huge.pitch));
        // the gain is capped: a runaway sum of tremors cannot spin the camera
        REQUIRE(std::fabs(huge.up) <= 0.035f * kShakeMaxGain + 1e-5f);
        REQUIRE(std::fabs(huge.roll) <= 0.0085f * kShakeMaxGain + 1e-5f);
    }
    REQUIRE(maxUp1 > 0.02f);
    REQUIRE(maxUp1 <= 0.035f + 1e-5f);
    REQUIRE(maxUp3 > 2.5f * maxUp1);
    REQUIRE(maxPitch < 0.04f); // about two degrees at the very most
}

TEST_CASE("Kaiju steer heading error takes the short way round", "[kaiju][steer]")
{
    const float pi = 3.14159265f;
    REQUIRE(HeadingError(0, 0.5f) == Catch::Approx(0.5f));
    REQUIRE(HeadingError(0.5f, 0) == Catch::Approx(-0.5f));
    REQUIRE(HeadingError(pi - 0.1f, -pi + 0.1f) == Catch::Approx(0.2f).margin(1e-4));
    REQUIRE(HeadingError(-pi + 0.1f, pi - 0.1f) == Catch::Approx(-0.2f).margin(1e-4));
    REQUIRE(std::fabs(HeadingError(0, 7 * pi)) <= pi + 1e-4f);
}

TEST_CASE("Kaiju damage ceiling clamps only when set", "[kaiju][damage]")
{
    REQUIRE(ClampDamage(0.9f, -1) == Catch::Approx(0.9f));
    REQUIRE(ClampDamage(0.9f, 0.4f) == Catch::Approx(0.4f));
    REQUIRE(ClampDamage(0.2f, 0.4f) == Catch::Approx(0.2f));
    REQUIRE(ClampDamage(5.0f, 0) == 0);
}

TEST_CASE("Kaiju finishing traits default to stock behaviour", "[kaiju]")
{
    Traits t;
    REQUIRE(t.glow < 0);
    REQUIRE(t.farGlow == 0);
    REQUIRE_FALSE(t.plantBlend);
    REQUIRE(t.pace == 1.0f);
    REQUIRE(t.bodySink == 0);
    REQUIRE_FALSE(t.lodPin);
    REQUIRE(IsShiningMaterial(200));
    REQUIRE(IsShiningMaterial(220));
    REQUIRE_FALSE(IsShiningMaterial(0));
    REQUIRE_FALSE(IsShiningMaterial(201));
    REQUIRE_FALSE(IsShiningMaterial(70));
}

TEST_CASE("Kaiju glow splits into a dimmer and a white-hot share", "[kaiju][glow]")
{
    float scale = -1, heat = -1;
    GlowSplit(0, scale, heat);
    REQUIRE(scale == 0);
    REQUIRE(heat == 0);
    GlowSplit(0.4f, scale, heat);
    REQUIRE(scale == Catch::Approx(0.4f));
    REQUIRE(heat == 0);
    GlowSplit(1, scale, heat);
    REQUIRE(scale == 1);
    REQUIRE(heat == 0);
    GlowSplit(1.5f, scale, heat);
    REQUIRE(scale == 1);
    REQUIRE(heat == Catch::Approx(0.5f));
    GlowSplit(7, scale, heat);
    REQUIRE(scale == 1);
    REQUIRE(heat == 1);
    GlowSplit(-3, scale, heat);
    REQUIRE(scale == 0);
    REQUIRE(heat == 0);
}

TEST_CASE("Kaiju far fog floor rises at night for a unit that carries its own light", "[kaiju][fardraw]")
{
    const float limit = 6000;
    // off by day, off without the trait, off past the limit
    REQUIRE(FarNightFloor(0.45f, 2300, limit, 0.9f, 0) == Catch::Approx(0.45f));
    REQUIRE(FarNightFloor(0.45f, 2300, limit, 0, 1) == Catch::Approx(0.45f));
    REQUIRE(FarNightFloor(0, limit + 1, limit, 0.9f, 1) == 0);
    // full night: the night floor, inside the fade
    REQUIRE(FarNightFloor(0.45f, 2300, limit, 0.9f, 1) == Catch::Approx(0.9f));
    // dusk: in between, never under the day floor
    const float dusk = FarNightFloor(0.45f, 2300, limit, 0.9f, 0.5f);
    REQUIRE(dusk > 0.45f);
    REQUIRE(dusk < 0.9f);
    // a night floor under the day floor changes nothing
    REQUIRE(FarNightFloor(0.45f, 2300, limit, 0.2f, 1) == Catch::Approx(0.45f));
    // it falls to nothing at the limit without a step
    float prev = 1;
    for (float d = 0.8f * limit; d <= limit; d += 25)
    {
        const float f = FarNightFloor(FarFogFloor(d, 900, limit, 0.5f), d, limit, 0.9f, 1);
        REQUIRE(f <= prev + 1e-5f);
        prev = f;
    }
    REQUIRE(prev < 0.01f);
}

TEST_CASE("Kaiju planted blend keeps the standing foot where it is", "[kaiju][anim]")
{
    // A walk of step S per cycle blends in from a stand over the first
    // quarter of the cycle. The planted foot sits at -S * t in the clip, so
    // in the blended pose it is at body - f * S * t. Summed over the frames
    // the body must have advanced f * S * t for the foot to stay at zero.
    const float S = 14.0f;
    const int frames = 60;
    float body = 0, bodyStock = 0, t = 0, f = 0;
    float worstFoot = 0, worstFootStock = 0;
    for (int i = 0; i < frames; i++)
    {
        const float t1 = t + 0.25f / frames;
        const float f1 = f + 1.0f / frames;
        body += S * PlantedBlendShare(t, t1, f, f1);
        bodyStock += S * (t1 - t) * f;
        t = t1;
        f = f1;
        worstFoot = std::fmax(worstFoot, std::fabs(body - f * S * t));
        worstFootStock = std::fmax(worstFootStock, std::fabs(bodyStock - f * S * t));
    }
    REQUIRE(worstFoot < 1e-3f);
    // the stock share leaves the foot dragged back by about half the step taken
    REQUIRE(worstFootStock > 1.5f);
    // once the blend is over the share is the stock one
    REQUIRE(PlantedBlendShare(0.5f, 0.6f, 1, 1) == Catch::Approx(0.1f));
}

TEST_CASE("Kaiju glow band ramps ease to their target and start from where the band is", "[kaiju][glow]")
{
    GlowRamp r;
    // unlit at rest, default colour
    REQUIRE(r.ValueAt(0) == 0);
    REQUIRE_FALSE(r.Busy(0));
    float c[3];
    r.ColorAt(0, c);
    REQUIRE(c[0] == Catch::Approx(kGlowBandR));
    REQUIRE(c[2] == Catch::Approx(kGlowBandB));

    // ramp to 1 over 2 s: eased, half way at the middle, monotonic, exact at the end
    GlowKey k;
    k.start = 10;
    k.dur = 2;
    k.target = 1;
    r.SetNow(k);
    REQUIRE(r.Busy(10.5f));
    REQUIRE(r.ValueAt(10) == Catch::Approx(0));
    REQUIRE(r.ValueAt(11) == Catch::Approx(0.5f));
    REQUIRE(r.ValueAt(10.2f) < 0.2f * 0.6f); // eased in: slower than linear at the start
    float prev = -1;
    for (float t = 10; t <= 12.001f; t += 0.05f)
    {
        float v = r.ValueAt(t);
        REQUIRE(v >= prev - 1e-6f);
        prev = v;
    }
    REQUIRE(r.ValueAt(12) == Catch::Approx(1));
    REQUIRE(r.ValueAt(50) == Catch::Approx(1));
    REQUIRE_FALSE(r.Busy(12.5f));

    // a new ramp half way starts from the value then, not from the old start
    GlowKey down;
    down.start = 11;
    down.dur = 1;
    down.target = 0;
    GlowRamp r2 = r;
    r2.from = 0;
    r2.to = 1;
    r2.t0 = 10;
    r2.t1 = 12;
    r2.SetNow(down);
    REQUIRE(r2.ValueAt(11) == Catch::Approx(0.5f));
    REQUIRE(r2.ValueAt(12) == Catch::Approx(0));

    // strength and colour are held in range
    GlowKey hot;
    hot.start = 0;
    hot.target = 7;
    hot.rgb[0] = 3;
    hot.rgb[1] = -1;
    GlowRamp r3;
    r3.SetNow(hot);
    REQUIRE(r3.ValueAt(0) == Catch::Approx(2));
    r3.ColorAt(0, c);
    REQUIRE(c[0] == Catch::Approx(1));
    REQUIRE(c[1] == Catch::Approx(0));
}

TEST_CASE("Kaiju glow band queue plays a wave in time order with no jump", "[kaiju][glow]")
{
    GlowRamp r;
    GlowKey rise, fall;
    rise.start = 5;
    rise.dur = 1;
    rise.target = 1.5f;
    fall.start = 7;
    fall.dur = 2;
    fall.target = 0.2f;
    // queued out of order: the queue sorts them
    r.Queue(fall);
    r.Queue(rise);
    REQUIRE(r.nQueued == 2);
    r.Advance(4);
    REQUIRE(r.nQueued == 2);
    REQUIRE(r.ValueAt(4) == 0);
    REQUIRE(r.Busy(4));
    r.Advance(5.5f);
    REQUIRE(r.nQueued == 1);
    REQUIRE(r.ValueAt(5.5f) == Catch::Approx(0.75f));
    r.Advance(6.5f);
    REQUIRE(r.ValueAt(6.5f) == Catch::Approx(1.5f));
    // the fall starts from the held peak
    r.Advance(8);
    REQUIRE(r.nQueued == 0);
    REQUIRE(r.ValueAt(7) == Catch::Approx(1.5f));
    REQUIRE(r.ValueAt(8) == Catch::Approx(0.85f));
    REQUIRE(r.ValueAt(9) == Catch::Approx(0.2f));

    // a frame that skips past both keys still ends where the last one ends
    GlowRamp late;
    late.Queue(rise);
    late.Queue(fall);
    late.Advance(20);
    REQUIRE(late.ValueAt(20) == Catch::Approx(0.2f));

    // SetNow drops the queue
    GlowRamp drop;
    drop.Queue(rise);
    drop.Queue(fall);
    GlowKey now;
    now.start = 1;
    now.target = 0.4f;
    drop.SetNow(now);
    REQUIRE(drop.nQueued == 0);
    drop.Advance(30);
    REQUIRE(drop.ValueAt(30) == Catch::Approx(0.4f));

    // a full queue drops its earliest key
    GlowRamp full;
    for (int i = 0; i < kGlowRampQueue + 3; i++)
    {
        GlowKey q;
        q.start = 100.0f + i;
        q.target = (float)i / 10;
        full.Queue(q);
    }
    REQUIRE(full.nQueued == kGlowRampQueue);
    REQUIRE(full.queue[0].start == Catch::Approx(103));
}

TEST_CASE("Kaiju glow band look: stone at 0, lit at 1, white hot at 2", "[kaiju][glow]")
{
    GlowBandLook off = GlowBandLookAt(0, 1);
    REQUIRE(off.emit == 0);
    REQUIRE(off.sheen == 0);
    REQUIRE(off.heat == 0);
    REQUIRE(off.fogLift == 0);
    REQUIRE(GlowBandTop(kGlowBandB, off) == 0);

    GlowBandLook day = GlowBandLookAt(1, 0), night = GlowBandLookAt(1, 1);
    REQUIRE(day.emit == Catch::Approx(1));
    REQUIRE(day.heat == 0);
    REQUIRE(day.sheen > 0.2f);
    // light carries further through the night air than through the day haze
    REQUIRE(night.fogLift > day.fogLift);
    REQUIRE(day.fogLift > 0);
    // the band colour shows on top of the texture at 1 (blue over red)
    REQUIRE(GlowBandTop(kGlowBandB, day) > GlowBandTop(kGlowBandR, day));

    GlowBandLook hot = GlowBandLookAt(2, 0);
    REQUIRE(hot.heat == Catch::Approx(1));
    // at 2 every channel is near white whatever the colour
    REQUIRE(GlowBandTop(kGlowBandR, hot) > 0.85f);
    REQUIRE(GlowBandTop(0.0f, hot) > 0.4f);
    REQUIRE(GlowBandLookAt(9, 0).heat == Catch::Approx(1));
    REQUIRE(GlowBandLookAt(-1, 0).emit == 0);

    // fog lift never darkens and reaches clear at a full lift
    REQUIRE(GlowLiftVisibility(0.4f, 0) == Catch::Approx(0.4f));
    REQUIRE(GlowLiftVisibility(0.4f, 1) == Catch::Approx(1));
    REQUIRE(GlowLiftVisibility(0.0f, 0.5f) == Catch::Approx(0.5f));
}

namespace
{
// What a band vertex comes out as on the screen: texture times colour, plus the add (0..1 a channel).
void Shown(const float tex[3], const float col[3], const float add[3], float out[3])
{
    for (int i = 0; i < 3; i++)
    {
        out[i] = tex[i] * col[i] + add[i];
    }
}
} // namespace

TEST_CASE("Kaiju glow band look 3 keeps facets and icy blue below white", "[kaiju][glow]")
{
    const float c[3] = {kGlowBandR, kGlowBandG, kGlowBandB};
    const float pale[3] = {kGlow3TexMax[0], kGlow3TexMax[1], kGlow3TexMax[2]};
    // off: nothing changes
    {
        const GlowLook3 l = GlowLook3At(0, c, 0.95f, kGlow3Shade, 0);
        const float lit[3] = {0.6f, 0.5f, 0.4f};
        float col[3], add[3];
        GlowLook3Vertex(l, lit, 1, 1, col, add);
        for (int i = 0; i < 3; i++)
        {
            REQUIRE(col[i] == Catch::Approx(lit[i]));
            REQUIRE(add[i] == 0);
        }
    }
    const float strengths[] = {0.5f, 0.95f, 1.3f, 1.6f, 2.0f};
    const float lights[] = {0.95f, 0.45f, 0.05f}; // day, dusk, night
    float lastRedShare = 2;
    for (float s : strengths)
    {
        float redShare = 0;
        for (float light : lights)
        {
            const GlowLook3 l = GlowLook3At(s, c, light, kGlow3Shade, light < 0.1f ? 1.0f : 0.0f);
            float bright[3], dark[3];
            {
                const float lit[3] = {light, light, light};
                float col[3], add[3];
                GlowLook3Vertex(l, lit, 1, 1, col, add);
                Shown(pale, col, add, bright);
            }
            {
                const float lit[3] = {light * 0.45f, light * 0.45f, light * 0.45f};
                float col[3], add[3];
                GlowLook3Vertex(l, lit, 0, 1, col, add);
                Shown(pale, col, add, dark);
            }
            for (int i = 0; i < 3; i++)
            {
                // the brightest facet of the palest fin stays under white
                REQUIRE(bright[i] <= kGlow3Ceiling + 1e-3f);
                // the face turned from the light stays clearly darker: the facets read
                REQUIRE(dark[i] < 0.85f * bright[i]);
            }
            // icy blue: blue over red on every face
            REQUIRE(bright[2] > bright[0] + (s >= 0.9f ? 0.05f : 0.0f));
            REQUIRE(dark[2] > dark[0]);
            redShare = bright[0] / bright[2];
        }
        // the colour saturates as the strength rises (less red against blue)
        REQUIRE(redShare <= lastRedShare + 1e-4f);
        lastRedShare = redShare;
    }
    float tint1[3], tint2[3];
    GlowIcyTint(c, 1, tint1);
    GlowIcyTint(c, 2, tint2);
    REQUIRE(tint1[2] == Catch::Approx(1));
    REQUIRE(tint2[2] == Catch::Approx(1));
    REQUIRE(tint2[0] < tint1[0]);
    REQUIRE(tint1[0] < kGlowBandR);
    // at night the lit band reads (well above the unlit stone)
    {
        const GlowLook3 l = GlowLook3At(1, c, 0.05f, kGlow3Shade, 1);
        const float lit[3] = {0.05f, 0.05f, 0.05f};
        float col[3], add[3], shown[3];
        GlowLook3Vertex(l, lit, 1, 1, col, add);
        Shown(pale, col, add, shown);
        REQUIRE(shown[2] > 0.6f);
    }
    // the facet term: half Lambert
    REQUIRE(GlowFacet(1) == Catch::Approx(1));
    REQUIRE(GlowFacet(-1) == Catch::Approx(0));
    REQUIRE(GlowFacet(0) == Catch::Approx(0.5f));
    // look 3 is off by default, so look 2 stays what kj_glow and gar_glow measured
    Traits t;
    REQUIRE(t.glowLook == 0);
    REQUIRE(t.glowShade == Catch::Approx(kGlow3Shade));
}

TEST_CASE("Kaiju aim ramp eases from where it is to the new angle", "[kaiju][aim]")
{
    AimRamp r;
    float v[2];
    r.ValueAt(0, v);
    REQUIRE(v[0] == 0);
    REQUIRE(v[1] == 0);
    r.Set(10, 20, -10, 2);
    r.ValueAt(10, v);
    REQUIRE(v[0] == Catch::Approx(0));
    r.ValueAt(11, v);
    REQUIRE(v[0] == Catch::Approx(10));
    REQUIRE(v[1] == Catch::Approx(-5));
    REQUIRE(r.SecondsLeft(11) == Catch::Approx(1));
    r.ValueAt(12.5f, v);
    REQUIRE(v[0] == Catch::Approx(20));
    REQUIRE(v[1] == Catch::Approx(-10));
    REQUIRE(r.SecondsLeft(13) == 0);
    // a new aim halfway through starts from the value shown, no jump
    r.Set(20, -20, 0, 2);
    r.Set(21, 40, 0, 2);
    r.ValueAt(21, v);
    REQUIRE(v[0] == Catch::Approx(0).margin(1e-4));
    // eased: slow at both ends
    r.Set(30, 0, 0, 0);
    r.Set(30, 100, 0, 10);
    r.ValueAt(31, v);
    REQUIRE(v[0] < 10);
    r.ValueAt(39, v);
    REQUIRE(v[0] > 90);
    REQUIRE(ClampAim(200, kAimMaxYaw) == kAimMaxYaw);
    REQUIRE(ClampAim(-200, kAimMaxPitch) == -kAimMaxPitch);
}

TEST_CASE("Kaiju aim bone move turns about its joint and carries the bones below", "[kaiju][aim]")
{
    const float deg = 3.14159265f / 180.0f;
    const Vector3 neck(0, 30, 1), head(0, 34, 6);
    // the joint stays where it is
    const Matrix4 m = AimBoneMove(neck, 20 * deg, 10 * deg);
    const Vector3 p = m.FastTransform(neck);
    REQUIRE(p.X() == Catch::Approx(neck.X()).margin(1e-4));
    REQUIRE(p.Y() == Catch::Approx(neck.Y()).margin(1e-4));
    REQUIRE(p.Z() == Catch::Approx(neck.Z()).margin(1e-4));
    // + yaw turns a point ahead of the joint to his right (+x), + pitch lifts it
    const Matrix4 yaw = AimBoneMove(VZero, 30 * deg, 0);
    const Vector3 ahead = yaw.FastTransform(Vector3(0, 0, 10));
    REQUIRE(ahead.X() == Catch::Approx(5).margin(1e-3));
    REQUIRE(ahead.Z() == Catch::Approx(8.660f).margin(1e-3));
    const Matrix4 pitch = AimBoneMove(VZero, 0, 30 * deg);
    const Vector3 up = pitch.FastTransform(Vector3(0, 0, 10));
    REQUIRE(up.Y() == Catch::Approx(5).margin(1e-3));
    // a chain: the head's joint rides with the neck's turn, so the head stays on the neck
    const Matrix4 neckMove = AimBoneMove(neck, 15 * deg, 0);
    const Matrix4 headMove = neckMove * AimBoneMove(head, 15 * deg, 0);
    const Vector3 a = neckMove.FastTransform(head), b = headMove.FastTransform(head);
    REQUIRE(a.X() == Catch::Approx(b.X()).margin(1e-4));
    REQUIRE(a.Z() == Catch::Approx(b.Z()).margin(1e-4));
    // the mouth ahead of the head turns by the sum of the two shares (30 degrees)
    const Vector3 mouth(0, 33, 14);
    const Vector3 turned = headMove.FastTransform(mouth);
    const Vector3 before = mouth - head, after = turned - headMove.FastTransform(head);
    const float angle = std::atan2(after.X(), after.Z()) - std::atan2(before.X(), before.Z());
    REQUIRE(std::fabs(angle) == Catch::Approx(30 * deg).margin(1e-3));
}

TEST_CASE("Kaiju aim skeleton table: every bone hangs from the root", "[kaiju][aim]")
{
    REQUIRE(AimNameIs(AimDefaultParent("hlava"), "krk"));
    REQUIRE(AimNameIs(AimDefaultParent("HLAVA"), "krk"));
    REQUIRE(AimNameIs(AimDefaultParent("ded_jaw"), "hlava"));
    REQUIRE(AimDefaultParent("bricho") == nullptr);
    REQUIRE(AimDefaultParent("no_such_bone") == nullptr);
    const char* bones[] = {"lruka",     "pruka",     "zbran",     "lprsty", "pprsty",
                           "ded_tail3", "ded_hang2", "ded_rib_l", "roura"};
    for (const char* b : bones)
    {
        const char* name = b;
        int depth = 0;
        while (AimDefaultParent(name) && depth < 20)
        {
            name = AimDefaultParent(name);
            depth++;
        }
        REQUIRE(AimNameIs(name, "bricho"));
    }
    // the arms ride on the chest, so a turned chest carries them
    REQUIRE(AimNameIs(AimDefaultParent("lrameno"), "hrudnik"));
    float sum = 0;
    for (const AimShare& s : kAimDefaultBones)
    {
        sum += s.share;
    }
    REQUIRE(sum == Catch::Approx(1));
}

TEST_CASE("Kaiju version 5 traits default to off", "[kaiju][glow]")
{
    Traits t;
    REQUIRE(t.glowLook == 0);
    REQUIRE(t.rimLight == 0);
    REQUIRE(t.lightDay == 0);
    REQUIRE(t.lightAmb == 1);
    REQUIRE(t.glowCol[0] == Catch::Approx(kGlow5Col[0]));
    REQUIRE(t.glowCol[1] == Catch::Approx(kGlow5Col[1]));
    REQUIRE(t.glowCol[2] == Catch::Approx(kGlow5Col[2]));
    REQUIRE(t.glowHot[2] == Catch::Approx(kGlow5Hot[2]));
    REQUIRE(t.glowTex == Catch::Approx(kGlow5Tex));
    REQUIRE(t.glowFacet == Catch::Approx(kGlow5Facet));
    REQUIRE(t.glowGain == Catch::Approx(kGlow5Gain));
}

namespace
{
// The pixel look 5 draws for one texel: texel * col + add (0..1 a channel, before the screen clamp).
void Look5Pixel(float strength, const float lit[3], const float texel[3], const float texAvg[3], float texShare,
                float facet, float out[3])
{
    const float spec[3] = {0, 0, 0};
    const GlowLook5 l = GlowLook5At(strength, kGlow5Col, kGlow5Hot, 1.0f, 0.0f);
    float col[3], add[3];
    GlowLook5Vertex(l, lit, spec, texAvg, texShare, facet, 1.0f, col, add);
    for (int i = 0; i < 3; i++)
    {
        out[i] = texel[i] * col[i] + add[i];
    }
}
float Sat(const float c[3])
{
    const float hi = std::fmax(c[0], std::fmax(c[1], c[2]));
    const float lo = std::fmin(c[0], std::fmin(c[1], c[2]));
    return hi > 1e-4f ? (hi - lo) / hi : 0.0f;
}
} // namespace

TEST_CASE("Kaiju glow look 5: stone at 0, saturated colour at 1, hot colour at 2", "[kaiju][glow]")
{
    const float lit[3] = {0.55f, 0.5f, 0.45f};
    const float tex[3] = {0.7f, 0.65f, 0.55f}; // a pale warm fin texel at its own average
    float px[3];

    // 0: the engine's lit stone, untouched
    Look5Pixel(0.0f, lit, tex, tex, kGlow5Tex, 1.0f, px);
    for (int i = 0; i < 3; i++)
    {
        REQUIRE(px[i] == Catch::Approx(tex[i] * lit[i]).margin(1e-5));
    }
    // 1: the colour trait itself, whatever the texture's paleness or hue (texel at its average)
    Look5Pixel(1.0f, lit, tex, tex, kGlow5Tex, 1.0f, px);
    for (int i = 0; i < 3; i++)
    {
        REQUIRE(px[i] == Catch::Approx(kGlow5Col[i]).margin(0.01));
    }
    REQUIRE(Sat(px) > 0.75f);
    // a dark cold fin sheet gives the same colour
    const float dark[3] = {0.2f, 0.25f, 0.3f};
    float px2[3];
    Look5Pixel(1.0f, lit, dark, dark, kGlow5Tex, 1.0f, px2);
    for (int i = 0; i < 3; i++)
    {
        REQUIRE(px2[i] == Catch::Approx(px[i]).margin(0.01));
    }
    // 2: the hot colour
    Look5Pixel(2.0f, lit, tex, tex, kGlow5Tex, 1.0f, px);
    for (int i = 0; i < 3; i++)
    {
        REQUIRE(px[i] == Catch::Approx(kGlow5Hot[i]).margin(0.02));
    }
    // half way: a quarter of the stone ((1 - 0.5) squared) and half the colour
    Look5Pixel(0.5f, lit, tex, tex, kGlow5Tex, 1.0f, px);
    for (int i = 0; i < 3; i++)
    {
        REQUIRE(px[i] == Catch::Approx(0.25f * tex[i] * lit[i] + 0.5f * kGlow5Col[i]).margin(0.01));
    }
    // 1 to 2 gets brighter on every channel and less saturated (toward the hot white-blue)
    float a[3], b[3];
    Look5Pixel(1.2f, lit, tex, tex, kGlow5Tex, 1.0f, a);
    Look5Pixel(1.8f, lit, tex, tex, kGlow5Tex, 1.0f, b);
    REQUIRE(b[0] > a[0]);
    REQUIRE(b[1] > a[1]);
    REQUIRE(b[2] >= a[2] - 1e-4f);
    REQUIRE(Sat(b) < Sat(a));
}

TEST_CASE("Kaiju glow look 5: the texture only shades, and the angle darkens side-on faces", "[kaiju][glow]")
{
    const float lit[3] = {0.5f, 0.5f, 0.5f};
    const float avg[3] = {0.6f, 0.55f, 0.5f};
    const float lightTexel[3] = {0.78f, 0.715f, 0.65f}; // 1.3 x the average
    const float darkTexel[3] = {0.42f, 0.385f, 0.35f};  // 0.7 x the average
    float hi[3], lo[3];
    Look5Pixel(1.0f, lit, lightTexel, avg, 0.5f, 1.0f, hi);
    Look5Pixel(1.0f, lit, darkTexel, avg, 0.5f, 1.0f, lo);
    for (int i = 0; i < 3; i++)
    {
        // texShare 0.5: a texel 30 percent over the average is 15 percent brighter
        REQUIRE(hi[i] == Catch::Approx(kGlow5Col[i] * 1.15f).margin(0.01));
        REQUIRE(lo[i] == Catch::Approx(kGlow5Col[i] * 0.85f).margin(0.01));
    }
    // texShare 0: flat colour
    Look5Pixel(1.0f, lit, lightTexel, avg, 0.0f, 1.0f, hi);
    Look5Pixel(1.0f, lit, darkTexel, avg, 0.0f, 1.0f, lo);
    for (int i = 0; i < 3; i++)
    {
        REQUIRE(hi[i] == Catch::Approx(lo[i]).margin(1e-5));
    }
    // a vertex colour over 1 spills into the added colour, so the average stays right
    float sp[3];
    const float low[3] = {0.2f, 0.2f, 0.2f};
    Look5Pixel(1.0f, lit, low, low, 1.0f, 1.0f, sp);
    for (int i = 0; i < 3; i++)
    {
        REQUIRE(sp[i] == Catch::Approx(kGlow5Col[i]).margin(0.01));
    }
    // facets: square on full, edge on 1 - facetShare, either side
    REQUIRE(Glow5Facet(1.0f, 0.25f) == Catch::Approx(1.0f));
    REQUIRE(Glow5Facet(-1.0f, 0.25f) == Catch::Approx(1.0f));
    REQUIRE(Glow5Facet(0.0f, 0.25f) == Catch::Approx(0.75f));
    REQUIRE(Glow5Facet(0.0f, 0.0f) == Catch::Approx(1.0f));
    // gain and fog lift
    const GlowLook5 g0 = GlowLook5At(1.0f, kGlow5Col, kGlow5Hot, 0.5f, 0.0f);
    REQUIRE(g0.glow[2] == Catch::Approx(0.5f * kGlow5Col[2]));
    REQUIRE(GlowLook5At(0.0f, kGlow5Col, kGlow5Hot, 1.0f, 1.0f).fogLift == 0.0f);
    REQUIRE(GlowLook5At(1.0f, kGlow5Col, kGlow5Hot, 1.0f, 1.0f).fogLift >
            GlowLook5At(1.0f, kGlow5Col, kGlow5Hot, 1.0f, 0.0f).fogLift);
}

TEST_CASE("Kaiju rim light: only with the sun behind, on the edges, toward the sun", "[kaiju][rim]")
{
    // off
    REQUIRE(RimTerm(0.0f, 0.5f, 0.0f, 0.0f, 1.0f) == 0.0f);
    // sun in front of him (light travels away from the camera): no rim
    REQUIRE(RimTerm(1.0f, 0.5f, 0.2f, 0.0f, -0.8f) == 0.0f);
    // sun behind: an edge seen side-on lights, a face seen square on does not
    const float edge = RimTerm(1.0f, 0.5f, 0.1f, 0.0f, 0.9f);
    const float face = RimTerm(1.0f, 0.5f, 0.1f, 0.95f, 0.9f);
    REQUIRE(edge > 0.5f);
    REQUIRE(face < 0.01f);
    REQUIRE(RimTerm(1.0f, 0.5f, 0.1f, -0.95f, 0.9f) == Catch::Approx(face));
    // the edge turned away from the sun gets none
    REQUIRE(RimTerm(1.0f, 0.5f, -0.6f, 0.0f, 0.9f) == 0.0f);
    // a wider rim reaches further onto the body
    REQUIRE(RimTerm(1.0f, 1.0f, 0.1f, 0.5f, 0.9f) > RimTerm(1.0f, 0.0f, 0.1f, 0.5f, 0.9f));
    // scales with the strength
    REQUIRE(RimTerm(2.0f, 0.5f, 0.1f, 0.0f, 0.9f) == Catch::Approx(2.0f * edge));
}
// ---- The beam's fire through the native fire lane (kjBeamFire, kjVersion 6) ----

TEST_CASE("Kaiju beam fire plan asks the fire lane for cells, a building pass or nothing", "[kaiju][beamfire]")
{
    // the trail and a razed spot light the ground round the point, by strength,
    // with the footprint the scripted after-fire used (2 m plus 6 m at full)
    BeamFirePlan p = PlanBeamFire(BeamFireWhy::Trail, 0.4f, 10.0f);
    REQUIRE(p.cellRadiusM == Catch::Approx(2.0f + 6.0f * 0.4f));
    REQUIRE(p.buildingRadiusM == 0.0f);
    p = PlanBeamFire(BeamFireWhy::Razed, 1.0f, 17.0f);
    REQUIRE(p.cellRadiusM == Catch::Approx(8.0f));
    REQUIRE(p.buildingRadiusM == 0.0f);
    // strength is clamped, so a bad value never asks for a huge area
    REQUIRE(PlanBeamFire(BeamFireWhy::Trail, 7.0f, 10.0f).cellRadiusM == Catch::Approx(8.0f));
    REQUIRE(PlanBeamFire(BeamFireWhy::Trail, -3.0f, 10.0f).cellRadiusM == Catch::Approx(2.0f));
    // the heat on a building before it falls: a fireball's pass over the beam's
    // own burn radius, no ground cells (the lane never lights a destroyed one)
    p = PlanBeamFire(BeamFireWhy::Heat, 0.6f, 17.0f);
    REQUIRE(p.cellRadiusM == 0.0f);
    REQUIRE(p.buildingRadiusM == Catch::Approx(17.0f));
    REQUIRE(PlanBeamFire(BeamFireWhy::Heat, 1.0f, -5.0f).buildingRadiusM == 0.0f);
    // a wreck asks nothing: the lane lights it from its own fuel (NotifyWreck)
    p = PlanBeamFire(BeamFireWhy::Wreck, 0.7f, 10.0f);
    REQUIRE(p.cellRadiusM == 0.0f);
    REQUIRE(p.buildingRadiusM == 0.0f);
}

TEST_CASE("Kaiju beam fire words are the script's, and nothing else parses", "[kaiju][beamfire]")
{
    BeamFireWhy w = BeamFireWhy::Wreck;
    REQUIRE(ParseBeamFireWhy("trail", w));
    REQUIRE(w == BeamFireWhy::Trail);
    REQUIRE(ParseBeamFireWhy("razed", w));
    REQUIRE(w == BeamFireWhy::Razed);
    REQUIRE(ParseBeamFireWhy("heat", w));
    REQUIRE(w == BeamFireWhy::Heat);
    REQUIRE(ParseBeamFireWhy("wreck", w));
    REQUIRE(w == BeamFireWhy::Wreck);
    REQUIRE_FALSE(ParseBeamFireWhy("Trail", w));
    REQUIRE_FALSE(ParseBeamFireWhy("trai", w));
    REQUIRE_FALSE(ParseBeamFireWhy("trails", w));
    REQUIRE_FALSE(ParseBeamFireWhy("", w));
    REQUIRE_FALSE(ParseBeamFireWhy(nullptr, w));
}

TEST_CASE("The fire lane's outside ignition does nothing while the lane is off", "[kaiju][beamfire][firespread]")
{
    // The unit suites run without POSEIDON_XP_FIRESPREAD: the lane is off, so
    // the beam's call lights nothing and the script keeps its own fire.
    if (Poseidon::firespread::Enabled())
    {
        SKIP("POSEIDON_XP_FIRESPREAD is set for this run");
    }
    REQUIRE(Poseidon::firespread::NotifyIgniteArea(Vector3(100.0f, 0.0f, 100.0f), 8.0f) == 0);
    REQUIRE(Poseidon::firespread::NotifyIgniteArea(Vector3(100.0f, 0.0f, 100.0f), 0.0f) == 0);
}

// ---- [glow-gpu] the glow on the hardware path: the software path's looks as an affine map of the lit colour

namespace
{
// A small deterministic generator (no <random> state between runs).
struct Lcg
{
    unsigned s = 12345u;
    float Next()
    {
        s = s * 1664525u + 1013904223u;
        return (s >> 8) * (1.0f / 16777216.0f);
    }
};

float Applied(const GlowAffine& a, float lit, int i)
{
    return Clamp01(lit * a.mul[i] + a.emit[i]);
}
} // namespace

TEST_CASE("Kaiju glow on the hardware path: look 2 is the software path's pull toward the band colour",
          "[kaiju][glow][glow-gpu]")
{
    Lcg r;
    for (int k = 0; k < 2000; k++)
    {
        const float strength = 2.0f * r.Next(), night = r.Next(), weight = r.Next();
        const float c[3] = {r.Next(), r.Next(), r.Next()};
        const float lit[3] = {r.Next(), r.Next(), r.Next()};
        const GlowBandLook look = GlowBandLookAt(strength, night);
        const GlowAffine a = GlowAffineLook2(look, c, weight);
        GlowBandLook l = look;
        l.sheen *= weight;
        l.heat *= weight;
        for (int i = 0; i < 3; i++)
        {
            // KaijuGlow.cpp LightBandRun, in floats: c + (band - c) * e, then the top
            const float e = Clamp01(look.emit * weight);
            const float want = lit[i] + (c[i] - lit[i]) * e;
            REQUIRE(Applied(a, lit[i], i) == Catch::Approx(want).margin(1e-5));
            REQUIRE(a.top[i] == Catch::Approx(GlowBandTop(c[i], l)).margin(1e-6));
        }
        REQUIRE(a.fogLift == Catch::Approx(Clamp01(look.fogLift * weight)).margin(1e-6));
    }
    // an unlit band is the plain lit colour
    const float c[3] = {0.7f, 0.85f, 1.0f};
    const GlowAffine off = GlowAffineLook2(GlowBandLookAt(0, 0), c, 1.0f);
    for (int i = 0; i < 3; i++)
    {
        REQUIRE(off.mul[i] == 1.0f);
        REQUIRE(off.emit[i] == 0.0f);
        REQUIRE(off.top[i] == 0.0f);
    }
    REQUIRE(off.fogLift == 0.0f);
}

TEST_CASE("Kaiju glow on the hardware path: look 3 is GlowLook3Vertex", "[kaiju][glow][glow-gpu]")
{
    Lcg r;
    for (int k = 0; k < 2000; k++)
    {
        const float strength = 2.0f * r.Next(), night = r.Next(), weight = r.Next(), facet = r.Next();
        const float c[3] = {r.Next(), r.Next(), r.Next()};
        const float lit[3] = {r.Next(), r.Next(), r.Next()};
        const GlowLook3 l = GlowLook3At(strength, c, r.Next(), r.Next(), night);
        const GlowAffine a = GlowAffineLook3(l, facet, weight);
        float col[3], add[3];
        GlowLook3Vertex(l, lit, facet, weight, col, add);
        for (int i = 0; i < 3; i++)
        {
            REQUIRE(Applied(a, lit[i], i) == Catch::Approx(Clamp01(col[i])).margin(1e-5));
            REQUIRE(a.top[i] == Catch::Approx(add[i]).margin(1e-6));
        }
        REQUIRE(a.fogLift == Catch::Approx(Clamp01(l.fogLift * weight)).margin(1e-6));
    }
}

TEST_CASE("Kaiju glow on the hardware path: look 5 is GlowLook5Vertex", "[kaiju][glow][glow-gpu]")
{
    Lcg r;
    const float zero[3] = {0, 0, 0};
    for (int k = 0; k < 2000; k++)
    {
        const float strength = 2.0f * r.Next(), night = r.Next(), weight = r.Next(), facet = r.Next();
        const float lit[3] = {r.Next(), r.Next(), r.Next()};
        const float texAvg[3] = {0.05f + 0.9f * r.Next(), 0.05f + 0.9f * r.Next(), 0.05f + 0.9f * r.Next()};
        const float texShare = r.Next();
        const GlowLook5 l = GlowLook5At(strength, kGlow5Col, kGlow5Hot, kGlow5Gain, night);
        const GlowAffine a = GlowAffineLook5(l, texAvg, texShare, facet, weight);
        float col[3], add[3];
        GlowLook5Vertex(l, lit, zero, texAvg, texShare, facet, weight, col, add);
        for (int i = 0; i < 3; i++)
        {
            // the software path's colour (it clamps at 1, as the affine map does here)
            REQUIRE(Applied(a, lit[i], i) == Catch::Approx(col[i]).margin(1e-4));
            REQUIRE(a.top[i] == Catch::Approx(add[i]).margin(1e-6));
        }
    }
}

// [glow-gpu] look 6 (Garagon round 3). Its kept stone is the lit LUMA tinted to the glow's hue, which mixes
// the channels, so the affine map is compared at a grey lit colour (exact there; see GlowAffineLook6).
TEST_CASE("Kaiju glow on the hardware path: look 6 is GlowLook6Vertex under a grey light", "[kaiju][glow][glow-gpu]")
{
    Lcg r;
    const float zero[3] = {0, 0, 0};
    for (int k = 0; k < 2000; k++)
    {
        const float strength = 2.0f * r.Next(), night = r.Next(), weight = r.Next(), facet = r.Next();
        const float core = r.Next();
        const float g = r.Next();
        const float lit[3] = {g, g, g};
        const float texAvg[3] = {0.05f + 0.9f * r.Next(), 0.05f + 0.9f * r.Next(), 0.05f + 0.9f * r.Next()};
        const float texShare = r.Next();
        const GlowLook6 l = GlowLook6At(strength, kGlow5Col, kGlow5Hot, kGlow5Gain, night, r.Next(), r.Next(),
                                        r.Next(), r.Next());
        const GlowAffine a = GlowAffineLook6(l, texAvg, texShare, facet, core, weight);
        float col[3], add[3];
        GlowLook6Vertex(l, lit, zero, texAvg, texShare, facet, core, weight, col, add);
        for (int i = 0; i < 3; i++)
        {
            REQUIRE(Applied(a, lit[i], i) == Catch::Approx(col[i]).margin(1e-4));
            REQUIRE(a.top[i] == Catch::Approx(add[i]).margin(1e-6));
        }
        REQUIRE(a.fogLift == Catch::Approx(Clamp01(l.fogLift * weight * Glow6Coverage(l, core))).margin(1e-6));
    }
    // strength 0 is the plain lit stone, under any light
    const GlowLook6 off = GlowLook6At(0.0f, kGlow5Col, kGlow5Hot, kGlow5Gain, 0.5f, kGlow6Core, kGlow6Edge,
                                      kGlow6HotCore, kGlow6Stone);
    const float tex[3] = {0.5f, 0.4f, 0.3f};
    const GlowAffine a0 = GlowAffineLook6(off, tex, 0.9f, 1.0f, 0.7f, 1.0f);
    for (int i = 0; i < 3; i++)
    {
        REQUIRE(a0.mul[i] == Catch::Approx(1.0f).margin(1e-5));
        REQUIRE(a0.emit[i] == Catch::Approx(0.0f).margin(1e-6));
        REQUIRE(a0.top[i] == Catch::Approx(0.0f).margin(1e-6));
    }
    REQUIRE(a0.fogLift == 0.0f);
}

// [garagon glow 7] glowLight: the fins as a light. 0 is round 3's look exactly (the case above); above 0 the
// hardware path holds the textured glow at a mid blue and lays a core light on top, both growing with glowLight;
// the core is the glow colour itself (blue, never white) and brightest in a fin's thick middle; the software
// path stays in 0..1.
TEST_CASE("Kaiju glow look 6: glowLight makes the fins a light", "[kaiju][glow][glow-gpu]")
{
    const float tex[3] = {0.5f, 0.42f, 0.34f};
    const float col[3] = {0.2f, 0.5f, 1.0f}, hot[3] = {0.6f, 0.85f, 1.0f};
    const GlowLook6 l0 = GlowLook6At(1.0f, col, hot, 1.2f, 0.3f, kGlow6Core, kGlow6Edge, 0.7f, kGlow6Stone, 0.0f);
    const GlowLook6 l2 = GlowLook6At(1.0f, col, hot, 1.2f, 0.3f, kGlow6Core, kGlow6Edge, 0.7f, kGlow6Stone, 2.0f);
    const GlowLook6 l4 = GlowLook6At(1.0f, col, hot, 1.2f, 0.3f, kGlow6Core, kGlow6Edge, 0.7f, kGlow6Stone, 9.0f);
    REQUIRE(l0.light == 0.0f);
    REQUIRE(l4.light == 4.0f); // clamped to 0..4
    const GlowAffine a0 = GlowAffineLook6(l0, tex, 0.9f, 1.0f, 1.0f, 1.0f);
    const GlowAffine a2 = GlowAffineLook6(l2, tex, 0.9f, 1.0f, 1.0f, 1.0f);
    const GlowAffine a4 = GlowAffineLook6(l4, tex, 0.9f, 1.0f, 1.0f, 1.0f);
    // the textured glow held at its ceiling (no flat spill), light above white on top
    REQUIRE(a2.emit[2] == Catch::Approx(kGlow6BodyCap));
    REQUIRE(a4.top[2] > a2.top[2]);
    REQUIRE(a2.top[0] + a2.top[1] + a2.top[2] > 3.0f);
    // the core is the glow colour (saturated blue), not white
    float core[3];
    Glow6CoreLight(l2, 1.0f, 1.0f, 1.0f, core);
    REQUIRE(core[0] / core[2] == Catch::Approx(col[0] / col[2]).margin(1e-4));
    REQUIRE(core[1] / core[2] == Catch::Approx(col[1] / col[2]).margin(1e-4));
    // hottest in the thick middle, nothing on a thin edge
    float mid[3], edge[3];
    Glow6CoreLight(l2, 0.5f, 1.0f, 1.0f, mid);
    Glow6CoreLight(l2, 0.0f, 1.0f, 1.0f, edge);
    REQUIRE(core[2] > mid[2]);
    REQUIRE(edge[2] == 0.0f);
    // the lit stone keeps glowStone of its light in the glow's hue (round 3's share before its cap at 1)
    for (int i = 0; i < 3; i++)
    {
        REQUIRE(a2.mul[i] == Catch::Approx(kGlow6Stone * col[i]).margin(1e-4));
    }
    // strength 0 stays the plain lit stone with glowLight on
    const GlowLook6 off = GlowLook6At(0.0f, col, hot, 1.2f, 0.3f, kGlow6Core, kGlow6Edge, 0.7f, kGlow6Stone, 2.0f);
    const GlowAffine aOff = GlowAffineLook6(off, tex, 0.9f, 1.0f, 1.0f, 1.0f);
    for (int i = 0; i < 3; i++)
    {
        REQUIRE(aOff.mul[i] == Catch::Approx(1.0f).margin(1e-5));
        REQUIRE(aOff.emit[i] == Catch::Approx(0.0f).margin(1e-6));
        REQUIRE(aOff.top[i] == Catch::Approx(0.0f).margin(1e-6));
    }
    // the software path keeps every colour in 0..1
    const float lit[3] = {0.4f, 0.4f, 0.4f}, zero[3] = {0, 0, 0};
    float c[3], add[3];
    GlowLook6Vertex(l4, lit, zero, tex, 0.9f, 1.0f, 1.0f, 1.0f, c, add);
    for (int i = 0; i < 3; i++)
    {
        REQUIRE(c[i] <= 1.0f);
        REQUIRE(add[i] <= 1.0f);
    }
}

// [garagon round 3, MOTION] cleanSwitch (item M6), part 1. A move class with preload = 1 loads its clip before the
// clip's looped flag is set, so the loader's loop-frame removal drops the last key of a NON-looped clip
// too; the clip then holds its second last key over its last key interval. Kaiju::KeepLastKey (the trait
// cleanSwitch) re-reads the file's keys. Built on a five-key clip written to the temp folder.
#include <Poseidon/World/Simulation/Animation/RtAnimation.hpp>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace
{
std::string WriteFiveKeyClip()
{
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "ud_kaiju_lastkey_test.rtm";
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    f.write("RTM_0101", 8);
    const float step[3] = {0.0f, 0.0f, -4.0f};
    f.write(reinterpret_cast<const char*>(step), sizeof(step));
    const int nAnim = 5, nSel = 1;
    f.write(reinterpret_cast<const char*>(&nAnim), sizeof(int));
    f.write(reinterpret_cast<const char*>(&nSel), sizeof(int));
    char bone[32] = {};
    std::strcpy(bone, "kost");
    f.write(bone, 32);
    for (int k = 0; k < nAnim; k++)
    {
        const float time = k / 4.0f;
        f.write(reinterpret_cast<const char*>(&time), sizeof(float));
        f.write(bone, 32);
        // the bone moves 1 m forward a key: key k sits at z = k
        Matrix4 m(MIdentity);
        m.SetPosition(Vector3(0.0f, 0.0f, (float)k));
        f.write(reinterpret_cast<const char*>(&m), sizeof(m));
    }
    return path.string();
}

float BoneZ(const Poseidon::AnimationRT& anim, float time)
{
    Poseidon::AnimationRTWeight one;
    one.Add(Poseidon::AnimationRTPair(0, 1.0f));
    Matrix4 m(MIdentity);
    anim.Matrix(m, time, one);
    return m.Position().Z();
}
} // namespace

TEST_CASE("Kaiju cleanSwitch: a preloaded non-looped clip gets its last key back", "[kaiju][motion]")
{
    using namespace Poseidon;
    const std::string file = WriteFiveKeyClip();
    Ref<Skeleton> skeleton = new Skeleton(RStringB("ud_kaiju_lastkey"));
    AnimationRTName name;
    name.name = RStringB(file.c_str());
    name.skeleton = skeleton;
    Ref<AnimationRT> anim = new AnimationRT(name, false);
    REQUIRE(anim->GetKeyframeCount() == 5);
    REQUIRE(anim->GetLoadedKeyCount() == 0); // five keys: loaded lazily

    // what MoveInfo does for preload = 1, then what MovesType does after it (SetLooped from the config)
    anim->AddPreloadCount();
    anim->SetLooped(false);
    // the stock fault: the key at time 1.0 is gone, the clip holds key 3 from 0.75 to its end
    REQUIRE(anim->GetLoadedKeyCount() == 4);
    REQUIRE(BoneZ(*anim, 0.875f) == Catch::Approx(3.0f));
    REQUIRE(BoneZ(*anim, 1.0f) == Catch::Approx(3.0f));

    // the trait's fix: every key of the file again, so the end runs on to the last key
    REQUIRE(KeepLastKey(anim));
    REQUIRE(anim->GetLoadedKeyCount() == 5);
    REQUIRE(BoneZ(*anim, 0.875f) == Catch::Approx(3.5f));
    REQUIRE(BoneZ(*anim, 1.0f) == Catch::Approx(4.0f));
    REQUIRE(BoneZ(*anim, 0.5f) == Catch::Approx(2.0f)); // the rest of the clip unchanged
    // whole now: nothing more to do; a looped clip is never touched (its loop frame stays dropped)
    REQUIRE_FALSE(KeepLastKey(anim));
    anim->SetLooped(true);
    REQUIRE(anim->GetLoadedKeyCount() == 4);
    REQUIRE_FALSE(KeepLastKey(anim));
    REQUIRE_FALSE(KeepLastKey(nullptr));

    anim->ReleasePreloadCount();
    anim.Free();
    std::error_code ec;
    std::filesystem::remove(file, ec);
}
// [garagon round 3, MOTION] end

// [garagon round 3, MOTION] cleanSwitch (item M6), part 2: the pose code draws the primary clip above a
// factor of 0.01 and the secondary below 0.99 (Man::AnimatePointUnleaned, AnimateMatrix, Animate). The
// weights it uses must sum to 1, or the whole body is scaled toward its origin for that frame.
namespace
{
float DrawnWeight(float f)
{
    return (f > 0.01f ? f : 0.0f) + (f < 0.99f ? 1.0f - f : 0.0f);
}
} // namespace

TEST_CASE("Kaiju cleanSwitch: a blend is never drawn at less than full weight", "[kaiju][motion]")
{
    // the stock bands: the frame at 0.993 draws 0.993 of the pose (the gait run's 1% shrink)
    REQUIRE(DrawnWeight(0.993f) == Catch::Approx(0.993f));
    REQUIRE(DrawnWeight(0.005f) == Catch::Approx(0.995f));
    // moved out of them, every factor from 0 to 1 is drawn whole
    for (int i = 0; i <= 10000; i++)
    {
        const float f = i / 10000.0f;
        REQUIRE(DrawnWeight(WholeBlend(f)) == Catch::Approx(1.0f).margin(1e-6));
        // and the blend never goes back, nor jumps by more than 0.01
        REQUIRE(WholeBlend(f) >= f);
        REQUIRE(WholeBlend(f) - f <= 0.0101f);
    }
    REQUIRE(WholeBlend(0.0f) == 0.0f); // the switch frame: the old clip alone, at full weight
    REQUIRE(WholeBlend(1.0f) == 1.0f);
    REQUIRE(WholeBlend(0.5f) == 0.5f);
    Traits t;
    REQUIRE_FALSE(t.cleanSwitch); // off by default
}
// [garagon round 3, MOTION] end

// [garagon round 3, GLOW] look 6 (glowLook 3): glowing rock; the core weights; the fin light.
#include <vector>

namespace
{
// The pixel look 6 draws for one texel at core weight c (texel * col + add).
void Look6Pixel(float strength, float core, const float lit[3], const float texel[3], const float texAvg[3],
                float texShare, float out[3])
{
    const float spec[3] = {0, 0, 0};
    const GlowLook6 l = GlowLook6At(strength, kGlow5Col, kGlow5Hot, 1.0f, 0.0f, kGlow6Core, kGlow6Edge,
                                    kGlow6HotCore, kGlow6Stone);
    float col[3], add[3];
    GlowLook6Vertex(l, lit, spec, texAvg, texShare, 1.0f, core, 1.0f, col, add);
    for (int i = 0; i < 3; i++)
    {
        out[i] = texel[i] * col[i] + add[i];
    }
}
float Luma(const float c[3])
{
    return 0.3f * c[0] + 0.59f * c[1] + 0.11f * c[2];
}
} // namespace

TEST_CASE("Kaiju glow look 6: stone at 0, a hot core, a darker edge, the rock through it", "[kaiju][glow]")
{
    const float lit[3] = {0.55f, 0.5f, 0.45f};
    const float tex[3] = {0.7f, 0.65f, 0.55f};
    float px[3];
    // 0: plain lit stone at every core weight (between pulses the fins are rock)
    for (float c : {0.0f, 0.5f, 1.0f})
    {
        Look6Pixel(0.0f, c, lit, tex, tex, 0.9f, px);
        for (int i = 0; i < 3; i++)
        {
            REQUIRE(px[i] == Catch::Approx(tex[i] * lit[i]).margin(1e-5));
        }
    }
    // full: the core is brighter than the edge and paler (toward the hot colour); both are blue
    float core[3], edge[3];
    Look6Pixel(1.0f, 1.0f, lit, tex, tex, 0.9f, core);
    Look6Pixel(1.0f, 0.0f, lit, tex, tex, 0.9f, edge);
    REQUIRE(Luma(core) > 1.5f * Luma(edge));
    REQUIRE(core[2] > core[0]);
    REQUIRE(edge[2] > edge[0]);
    REQUIRE(Sat(core) < Sat(edge) + 0.05f);
    // dimming: the glow retreats into the core; at 0.3 the thin edge is stone again, the core still glows
    Look6Pixel(0.3f, 0.0f, lit, tex, tex, 0.9f, px);
    for (int i = 0; i < 3; i++)
    {
        REQUIRE(px[i] == Catch::Approx(tex[i] * lit[i]).margin(1e-4));
    }
    Look6Pixel(0.3f, 1.0f, lit, tex, tex, 0.9f, px);
    REQUIRE(px[2] > tex[2] * lit[2] + 0.2f);
    REQUIRE(px[2] > px[0] + 0.15f); // a blue ember, not a grey lavender mix
    // the texture shows through: a texel 30 percent over the average is clearly brighter
    const float avg[3] = {0.6f, 0.55f, 0.5f};
    const float hiT[3] = {0.78f, 0.715f, 0.65f}, loT[3] = {0.42f, 0.385f, 0.35f};
    float hi[3], lo[3];
    Look6Pixel(1.0f, 0.8f, lit, hiT, avg, 0.9f, hi);
    Look6Pixel(1.0f, 0.8f, lit, loT, avg, 0.9f, lo);
    REQUIRE(Luma(hi) > 1.4f * Luma(lo));
    // 2: hot all over
    Look6Pixel(2.0f, 0.0f, lit, tex, tex, 0.9f, px);
    REQUIRE(Sat(px) < Sat(edge));
    // coverage climbs with the strength and is earlier in the core
    const GlowLook6 l = GlowLook6At(0.45f, kGlow5Col, kGlow5Hot, 1.0f, 0.0f, kGlow6Core, kGlow6Edge, kGlow6HotCore,
                                    kGlow6Stone);
    REQUIRE(Glow6Coverage(l, 1.0f) > Glow6Coverage(l, 0.5f));
    REQUIRE(Glow6Coverage(l, 0.5f) > Glow6Coverage(l, 0.0f));
    REQUIRE(Glow6Coverage(l, 0.0f) == 0.0f);
    // defaults: off unless a script asks
    Traits t;
    REQUIRE(t.glowLook == 0);
    REQUIRE(t.finLight == 0);
    REQUIRE(t.lightFlare == 1);
    REQUIRE(t.glowCore == Catch::Approx(kGlow6Core));
    REQUIRE(t.glowEdge == Catch::Approx(kGlow6Edge));
    REQUIRE(t.glowHotCore == Catch::Approx(kGlow6HotCore));
    REQUIRE(t.glowStone == Catch::Approx(kGlow6Stone));
    REQUIRE(t.finReach == Catch::Approx(kFinReach));
}

TEST_CASE("Kaiju glow look 6 core weights: 0 on a slab's thin edge, 1 in its thick middle", "[kaiju][glow]")
{
    // a fin slab as garagon_parts.slab builds it, tilted: an outline ring in its middle plane, an inner ring
    // and a centre on each side, the faces standing 0.4 m off the plane
    const int ring = 12;
    std::vector<float> pos;
    auto put = [&pos](float u, float v, float w) {
        // tilt the slab's frame so the plane is not an axis plane
        const float x = 0.8f * u + 0.6f * w, y = v, z = -0.6f * u + 0.8f * w;
        pos.push_back(x + 3.0f);
        pos.push_back(y - 1.0f);
        pos.push_back(z + 7.0f);
    };
    for (int k = 0; k < ring; k++)
    {
        const float a = 6.2831853f * k / ring;
        put(3.0f * std::cos(a), 2.0f * std::sin(a), 0.0f);
    }
    for (float side : {1.0f, -1.0f})
    {
        for (int k = 0; k < ring; k++)
        {
            const float a = 6.2831853f * k / ring;
            put(0.78f * 3.0f * std::cos(a), 0.78f * 2.0f * std::sin(a), side * 0.4f);
        }
        put(0.0f, 0.0f, side * 0.43f);
    }
    const int n = (int)pos.size() / 3;
    std::vector<float> c(n);
    GlowCoreOfComponent(pos.data(), n, c.data());
    for (int k = 0; k < ring; k++)
    {
        REQUIRE(c[k] == Catch::Approx(0.0f).margin(1e-3));
    }
    REQUIRE(c[ring + ring] == Catch::Approx(1.0f).margin(1e-3));                // a centre
    REQUIRE(c[ring + 1] == Catch::Approx(0.4f / 0.43f).margin(1e-3));           // the inner ring
    // a point or a ball has no plane: all core
    const float one[3] = {1, 2, 3};
    float c1 = 0;
    GlowCoreOfComponent(one, 1, &c1);
    REQUIRE(c1 == 1.0f);
    // the smallest axis of a flat spread is its normal
    const float flat[6] = {4, 0, 0, 1, 0, 0.01f};
    float ax[3];
    REQUIRE(SmallestAxis(flat, ax));
    REQUIRE(std::fabs(ax[2]) == Catch::Approx(1.0f).margin(1e-4));
}

TEST_CASE("Kaiju fin light falls off with distance and faces the fin", "[kaiju][glow]")
{
    REQUIRE(FinLightTerm(0.0f, 7.0f, 1.0f, 1.0f) == 0.0f);
    REQUIRE(FinLightTerm(1.0f, 7.0f, 7.0f, 1.0f) == 0.0f);
    REQUIRE(FinLightTerm(1.0f, 7.0f, 0.0f, 1.0f) == Catch::Approx(1.0f));
    REQUIRE(FinLightTerm(1.0f, 7.0f, 3.5f, 1.0f) == Catch::Approx(0.25f));
    REQUIRE(FinLightTerm(1.0f, 7.0f, 1.0f, -1.0f) == Catch::Approx(kFinBack * FinLightTerm(1.0f, 7.0f, 1.0f, 1.0f)));
    REQUIRE(FinLightTerm(2.0f, 7.0f, 1.0f, 1.0f) == Catch::Approx(2.0f * FinLightTerm(1.0f, 7.0f, 1.0f, 1.0f)));
}
// [garagon round 3, GLOW] end

// [garagon round 3, DEATH] the dead body's traits (item D1, GitHub #218) are off by default: a stock dead Man (and a
// kaiju without them) keeps the stock ground contact, free fall and object push-out of Man::Simulate.
TEST_CASE("Kaiju dead body traits default to stock behaviour", "[kaiju]")
{
    Traits t;
    REQUIRE(t.bodyRest == 0);
    REQUIRE(t.bodyTrace == 0);
}
// [garagon round 3, DEATH] end

// [ai engage] hostile AI shoots at a kaiju with every weapon (trait aiEngage)
TEST_CASE("Kaiju aiEngage defaults to stock and credits only refused weapons", "[kaiju][engage]")
{
    Traits t;
    REQUIRE(t.aiEngage == 0);

    // Garagon: armor 700, geometry radius 21.32 m
    const float inv = 1.0f / 700.0f, radius = 21.32f;
    // tank gun and AT launcher pass the stock gates; rifle, MG and 23 mm cannon do not
    REQUIRE(EngageStockPasses(600, inv, radius));
    REQUIRE(EngageStockPasses(300, inv, radius));
    REQUIRE_FALSE(EngageStockPasses(8, inv, radius));
    REQUIRE_FALSE(EngageStockPasses(12, inv, radius));
    REQUIRE_FALSE(EngageStockPasses(30, inv, radius));
    // a man (armor 3, radius 1) is a fair rifle target in the stock rules
    REQUIRE(EngageStockPasses(8, 1.0f / 3.0f, 1.0f));

    // trait off: nothing is credited
    REQUIRE(EngageCreditedChange(8, inv, 0) == 0);
    // flares, smoke and zero-hit rounds are never credited
    REQUIRE(EngageCreditedChange(0, inv, 1) == 0);
    REQUIRE(EngageCreditedChange(1, inv, 1) == 0);

    // trait on: every real round is credited, more for a heavier round
    const float rifle = EngageCreditedChange(8, inv, 1);
    const float mg = EngageCreditedChange(12, inv, 1);
    const float aa = EngageCreditedChange(30, inv, 1);
    const float rocket = EngageCreditedChange(100, inv, 1); // past the first gate, short of the second
    REQUIRE(rifle > 0);
    REQUIRE(mg > rifle);
    REQUIRE(aa > mg);
    REQUIRE(rocket > aa);
    REQUIRE(rocket == Catch::Approx(kEngageChangeGate / kEngageMaxHits));
    // a half trait halves the credit
    REQUIRE(EngageCreditedChange(12, inv, 0.5f) == Catch::Approx(mg * 0.5f));
    // values past 1 are held at 1
    REQUIRE(EngageCreditedChange(12, inv, 5) == Catch::Approx(mg));
}

TEST_CASE("Kaiju aiEngage: a whole credited burst never outweighs one real hit", "[kaiju][engage]")
{
    const float inv = 1.0f / 700.0f, radius = 21.32f;
    // the weakest weapon the stock gates still accept is worth kEngageChangeGate per hit
    for (float hit = 1; hit < 2000; hit *= 1.1f)
    {
        const float burst = EngageCreditedChange(hit, inv, 1) * kEngageMaxHits;
        REQUIRE(burst <= kEngageChangeGate + 1e-7f);
        if (EngageStockPasses(hit, inv, radius))
        {
            REQUIRE(EngageStockChange(hit, inv, radius) >= kEngageChangeGate);
        }
    }
}
// [ai engage] end

TEST_CASE("kjSteer honours a short arrive radius the script asks for", "[kaiju][steer]")
{
    // issue #251: an asked radius was floored at 1 m, so a point within 1 m
    // counted as reached at once and a slightly longer walk stopped well short
    CHECK(SteerArriveRadius(0.3f, 1.5f) == Catch::Approx(0.3f));
    CHECK(SteerArriveRadius(0.45f, 1.5f) == Catch::Approx(0.45f));
    CHECK(SteerArriveRadius(0.3f, 1.5f) < 1.0f);
    // never under the floor a walking man cannot step past
    CHECK(SteerArriveRadius(0.01f, 1.5f) == Catch::Approx(kSteerMinArrive));
    // larger asked radii are kept as they are
    CHECK(SteerArriveRadius(8.0f, 40.0f) == Catch::Approx(8.0f));
}

TEST_CASE("kjSteer without an arrive radius keeps the kaiju default", "[kaiju][steer]")
{
    CHECK(SteerArriveRadius(0.0f, 1.5f) == Catch::Approx(kSteerDefaultArrive));
    CHECK(SteerArriveRadius(-1.0f, 1.5f) == Catch::Approx(kSteerDefaultArrive));
    CHECK(SteerArriveRadius(std::nanf(""), 1.5f) == Catch::Approx(kSteerDefaultArrive));
    CHECK(SteerArriveRadius(0.0f, 40.0f) == Catch::Approx(10.0f));
}

// (voices) People's voices near the fire (FireVoices.hpp): the clip names,
// who speaks which clip, the no-repeat pick and the rate gate that keeps a
// crowd from becoming a wall of noise.
#include <Poseidon/World/Simulation/FireVoices.hpp>

#include <catch2/catch_test_macros.hpp>

#include <set>

using namespace Poseidon::firespread;

TEST_CASE("Voices: a clip's name is its meaning", "[firespread][voices]")
{
    VoiceWho w;
    VoiceKind k;
    VoiceLang l;
    REQUIRE(ParseVoiceName("civf_panic_cs_12.ogg", w, k, l));
    CHECK(w == VoiceWho::CivWoman);
    CHECK(k == VoiceKind::Panic);
    CHECK(l == VoiceLang::Cs);
    REQUIRE(ParseVoiceName("sol_alarm_ru_1.ogg", w, k, l));
    CHECK(w == VoiceWho::Soldier);
    CHECK(k == VoiceKind::Alarm);
    CHECK(l == VoiceLang::Ru);
    REQUIRE(ParseVoiceName("civm_cough_xx_3.ogg", w, k, l));
    CHECK(l == VoiceLang::Any);
    CHECK_FALSE(ParseVoiceName("civm_cough_xx_3.wav", w, k, l));
    CHECK_FALSE(ParseVoiceName("civm_cough_xx.ogg", w, k, l));
    CHECK_FALSE(ParseVoiceName("kid_cough_xx_1.ogg", w, k, l));
    CHECK_FALSE(ParseVoiceName("civm_sing_xx_1.ogg", w, k, l));
    CHECK_FALSE(ParseVoiceName("civm_pain_de_1.ogg", w, k, l));
    CHECK_FALSE(ParseVoiceName("civm_pain_xx_a.ogg", w, k, l));
    CHECK_FALSE(ParseVoiceName("fire_pop_1.ogg", w, k, l));
}

TEST_CASE("Voices: who speaks and in which language", "[firespread][voices]")
{
    CHECK(WhoOf(true, false) == VoiceWho::CivMan);
    CHECK(WhoOf(true, true) == VoiceWho::CivWoman);
    CHECK(WhoOf(false, false) == VoiceWho::Soldier);
    CHECK(WhoOf(false, true) == VoiceWho::CivWoman); // the soldiers' clips are men
    CHECK(LangOfSide(0) == VoiceLang::Ru);           // TEast
    CHECK(LangOfSide(1) == VoiceLang::En);           // TWest
    CHECK(LangOfSide(2) == VoiceLang::Cs);           // TGuerrila
    CHECK(LangOfSide(3) == VoiceLang::Cs);           // TCivilian
    CHECK(LangOfSide(7) == VoiceLang::Any);
}

TEST_CASE("Voices: a pick is in his language or wordless, and not one just heard", "[firespread][voices]")
{
    VoiceBank b;
    b.Add(VoiceWho::Soldier, VoiceKind::Alarm, VoiceLang::En, 10);
    b.Add(VoiceWho::Soldier, VoiceKind::Alarm, VoiceLang::En, 11);
    b.Add(VoiceWho::Soldier, VoiceKind::Alarm, VoiceLang::Ru, 20);
    b.Add(VoiceWho::Soldier, VoiceKind::Alarm, VoiceLang::Any, 30);
    b.Add(VoiceWho::Soldier, VoiceKind::Alarm, VoiceLang::Any, 31);
    CHECK(b.Count(VoiceWho::Soldier, VoiceKind::Alarm) == 5);
    CHECK(b.Count(VoiceWho::CivWoman, VoiceKind::Alarm) == 0);
    // an English speaker never says the Russian line
    for (int i = 0; i < 200; ++i)
        CHECK(b.Pick(VoiceWho::Soldier, VoiceKind::Alarm, VoiceLang::En, static_cast<float>(i % 97) / 97.0f) != 20);
    // a Russian speaker: the Russian line or a wordless one
    for (int i = 0; i < 50; ++i)
    {
        const int c = b.Pick(VoiceWho::Soldier, VoiceKind::Alarm, VoiceLang::Ru, static_cast<float>(i % 13) / 13.0f);
        CHECK((c == 20 || c == 30 || c == 31));
    }
    // even the same roll does not repeat a clip while others are eligible:
    // four picks of the four English-or-wordless clips are all different
    VoiceBank c4;
    for (int id : {1, 2, 3, 4})
        c4.Add(VoiceWho::CivMan, VoiceKind::Panic, id <= 2 ? VoiceLang::Cs : VoiceLang::Any, id);
    std::set<int> seen;
    for (int i = 0; i < 4; ++i)
        seen.insert(c4.Pick(VoiceWho::CivMan, VoiceKind::Panic, VoiceLang::Cs, 0.0f));
    CHECK(seen.size() == 4);
    // the last kVoiceNoRepeat are kept out: the next pick is the oldest
    CHECK(c4.Pick(VoiceWho::CivMan, VoiceKind::Panic, VoiceLang::Cs, 0.0f) == *seen.begin());
    // no clip of his kind: -1; none in his language: any of his
    CHECK(c4.Pick(VoiceWho::CivMan, VoiceKind::Pain, VoiceLang::Cs, 0.5f) == -1);
    VoiceBank ru;
    ru.Add(VoiceWho::CivWoman, VoiceKind::Pain, VoiceLang::Ru, 7);
    CHECK(ru.Pick(VoiceWho::CivWoman, VoiceKind::Pain, VoiceLang::En, 0.3f) == 7);
}

TEST_CASE("Voices: a man is heard at most once in his gaps", "[firespread][voices]")
{
    VoiceGate g;
    CHECK(g.Ask(1, VoiceKind::Alarm, 0.0f, 0.0f, 10.0, 0, 50.0f));
    // any kind within kVoiceManGapSec: no
    CHECK_FALSE(g.Ask(1, VoiceKind::Pain, 0.0f, 0.0f, 10.0 + kVoiceManGapSec * 0.5, 0, 50.0f));
    // another kind after the man's gap: yes
    CHECK(g.Ask(1, VoiceKind::Pain, 0.0f, 0.0f, 10.0 + kVoiceManGapSec + 0.1, 0, 50.0f));
    // the same kind again inside its own gap: no; after it: yes
    const double t = 10.0 + kVoiceKindGapSec[static_cast<int>(VoiceKind::Alarm)];
    CHECK_FALSE(g.Ask(1, VoiceKind::Alarm, 0.0f, 0.0f, t - 1.0, 0, 50.0f));
    CHECK(g.Ask(1, VoiceKind::Alarm, 0.0f, 0.0f, t + 0.1, 0, 50.0f));
    CHECK(g.refusedMan == 1);
    CHECK(g.refusedKind == 1);
}

TEST_CASE("Voices: a crowd starts at most kVoiceAreaMax voices an area in kVoiceAreaSec", "[firespread][voices]")
{
    VoiceGate g;
    int heard = 0;
    // twenty men in one area all shouting at once
    for (std::uint64_t m = 0; m < 20; ++m)
        heard += g.Ask(m, VoiceKind::Alarm, 5.0f + static_cast<float>(m) * 0.5f, 5.0f, 100.0, 0, 40.0f) ? 1 : 0;
    CHECK(heard == kVoiceAreaMax);
    CHECK(g.refusedArea == 20 - kVoiceAreaMax);
    // a man in the next area is heard once the scene's own rate allows
    CHECK_FALSE(g.Ask(99, VoiceKind::Alarm, 5.0f + kVoiceAreaM, 5.0f, 100.0, 0, 40.0f));
    CHECK(g.refusedAll == 1);
    CHECK(g.Ask(99, VoiceKind::Alarm, 5.0f + kVoiceAreaM, 5.0f, 100.0 + kVoiceAllSec + 0.01, 0, 40.0f));
    // after kVoiceAreaSec the first area may start again
    CHECK(g.Ask(50, VoiceKind::Alarm, 6.0f, 5.0f, 100.0 + kVoiceAreaSec + 0.01, 0, 40.0f));
    // over a minute of a crowd yelling once a second each, an area is never
    // more than its rate
    VoiceGate c;
    int n = 0;
    for (int s = 0; s < 60; ++s)
        for (std::uint64_t m = 0; m < 30; ++m)
            n += c.Ask(m, VoiceKind::Panic, static_cast<float>(m % 10), 3.0f, 200.0 + s, 0, 40.0f) ? 1 : 0;
    CHECK(n <= static_cast<int>((60.0f / kVoiceAreaSec + 1.0f) * kVoiceAreaMax));
    CHECK(n > 0);
}

TEST_CASE("Voices: the whole scene starts at most kVoiceAllMax voices in kVoiceAllSec", "[firespread][voices]")
{
    // men far apart, each in his own area, all noticing the fire on one frame
    VoiceGate g;
    int heard = 0;
    for (std::uint64_t m = 0; m < 10; ++m)
        heard += g.Ask(m, VoiceKind::Alarm, static_cast<float>(m) * 100.0f, 0.0f, 50.0, 0, 40.0f) ? 1 : 0;
    CHECK(heard == kVoiceAllMax);
    // the rest are heard later, a few at a time, as they try again
    int later = 0;
    for (int s = 1; s <= 19; ++s)
        for (std::uint64_t m = 0; m < 10; ++m)
            later += g.Ask(m, VoiceKind::Alarm, static_cast<float>(m) * 100.0f, 0.0f, 50.0 + s, 0, 40.0f) ? 1 : 0;
    CHECK(later == 10 - kVoiceAllMax); // each man's alarm once (its 20 s gap), none twice
}

TEST_CASE("Voices: none past the live cap or out of reach; old men forgotten", "[firespread][voices]")
{
    VoiceGate g;
    CHECK_FALSE(g.Ask(1, VoiceKind::Pain, 0.0f, 0.0f, 1.0, kVoiceLive, 10.0f));
    CHECK_FALSE(g.Ask(2, VoiceKind::Pain, 0.0f, 0.0f, 1.0, 0, kVoiceReachM + 1.0f));
    CHECK(g.refusedLive == 1);
    CHECK(g.refusedFar == 1);
    CHECK(g.Men() == 0); // a refused far or full start remembers nobody
    CHECK(g.Ask(3, VoiceKind::Pain, 0.0f, 0.0f, 1.0, kVoiceLive - 1, kVoiceReachM - 1.0f));
    CHECK(g.Men() == 1);
    g.Prune(1.0 + kVoiceForgetSec - 1.0);
    CHECK(g.Men() == 1);
    g.Prune(1.0 + kVoiceForgetSec + 1.0);
    CHECK(g.Men() == 0);
}

TEST_CASE("Voices: a burn cries out at a sharp hurt or once enough has built", "[firespread][voices]")
{
    VoicePain p;
    CHECK_FALSE(p.Hurt(kVoicePainDamage * 0.4f, false));
    CHECK_FALSE(p.Hurt(kVoicePainDamage * 0.4f, false));
    CHECK(p.Hurt(kVoicePainDamage * 0.4f, false));
    p.Cried();
    CHECK_FALSE(p.Hurt(0.0f, false));
    CHECK(p.Hurt(0.0f, true));
    // a refused cry keeps the build: the next step asks again
    CHECK(p.Hurt(kVoicePainDamage, false));
    CHECK(p.Hurt(0.0f, false));
    p.Cried();
    CHECK_FALSE(p.Hurt(-1.0f, false)); // never negative
}

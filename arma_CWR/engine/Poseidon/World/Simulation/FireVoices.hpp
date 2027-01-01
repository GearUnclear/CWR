#pragma once

// (voices) People's voices near the fire (POSEIDON_XP_FIRESPREAD_VOICES):
// the choice and rate logic, pure, no engine state. FireSpreadWorld.cpp
// (FireVoices) asks it whether a man may be heard now and which clip he
// says, then plays it at the man.
//
// The clips are generated speech (squad-1122\voices: OpenRouter's
// openai/gpt-audio models, cleaned and normalized), one-shot .ogg files in
// fx/voices beside the executable, never committed. A file's name is its
// meaning: <who>_<kind>_<lang>_<n>.ogg, who civm (civilian man), civf
// (civilian woman), sol (soldier); kind alarm (a man first sees the fire
// or a cook-off and runs: "Fire!", "Get back!"), panic (a frightened
// civilian yelling as he runs), cough (thick smoke at him), pain (a burn);
// lang en, cs, ru, or xx (wordless, heard in every army).
//
// The rate limits keep a crowd from becoming a wall of noise: a man is
// heard at most once in kVoiceManGapSec, and the same kind from him at most
// once in its own gap (kVoiceKindGapSec); an area kVoiceAreaM square starts
// at most kVoiceAreaMax voices in kVoiceAreaSec, and the whole scene at most
// kVoiceAllMax in kVoiceAllSec (a crowd seeing the fire at once is not six
// shouts on one frame); at most kVoiceLive play at once; none starts farther
// than kVoiceReachM from the camera.

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace Poseidon::firespread
{

enum class VoiceKind : std::uint8_t
{
    Alarm,
    Panic,
    Cough,
    Pain,
};
constexpr int kVoiceKinds = 4;

enum class VoiceWho : std::uint8_t
{
    CivMan,
    CivWoman,
    Soldier,
};
constexpr int kVoiceWhos = 3;

// The language a voice speaks: a clip in another language is not said by
// him; a wordless clip (Any) by everyone.
enum class VoiceLang : std::uint8_t
{
    Any, // xx: wordless
    En,
    Cs,
    Ru,
};

// ---- Tunables ----
constexpr float kVoiceManGapSec = 1.5f;                                    // a man's next voice of any kind no sooner
constexpr float kVoiceKindGapSec[kVoiceKinds] = {20.0f, 7.0f, 4.0f, 2.5f}; // the same kind from him no sooner
constexpr float kVoiceAreaM = 30.0f;                                       // the area square's side (m)
constexpr int kVoiceAreaMax = 2;                                           // voices an area starts ...
constexpr float kVoiceAreaSec = 4.0f;                                      // ... in this many seconds at most
constexpr int kVoiceAllMax = 2;                                            // the scene starts ...
constexpr float kVoiceAllSec = 1.5f;                                       // ... in this many seconds at most
constexpr int kVoiceLive = 6;                                              // voices playing at once at most
constexpr float kVoiceReachM = 350.0f;                                     // none starts farther from the camera
constexpr float kVoiceForgetSec = 120.0f;                                  // a man quiet this long is forgotten
// When: a frightened civilian running (faster than kVoicePanicMps) with
// flame within kVoicePanicNearM yells with this chance a second (farther
// off he only runs); thick smoke at a man (the smoke field's
// density from kVoiceCoughSmoke, or hot gas at his head from
// kVoiceCoughGasC) makes him cough with kVoiceCoughChance a second; a burn
// cries out when it starts (its first pain, his clothing catching) or once
// kVoicePainDamage of damage has built since his last cry.
constexpr float kVoicePanicMps = 1.8f, kVoicePanicChance = 0.25f, kVoicePanicNearM = 80.0f;
constexpr float kVoiceCoughSmoke = 0.8f, kVoiceCoughGasC = 55.0f, kVoiceCoughChance = 0.3f;
constexpr float kVoicePainDamage = 0.04f;
// The engine's 3D volume (acoustic power: full level within sqrt(volume) x
// 30 m) by kind (a shout carries over a grass fire's roar near it: the first
// game take at 2.5 was buried under the fire), and the pitch spread (1 +- kVoicePitchSpread).
constexpr float kVoiceVolume[kVoiceKinds] = {10.0f, 7.0f, 2.5f, 8.0f};
constexpr float kVoicePitchSpread = 0.05f;

const char* VoiceKindName(VoiceKind k);
const char* VoiceWhoName(VoiceWho w);

// Reads a clip's file name (no directory): true and its meaning for
// <who>_<kind>_<lang>_<n>.ogg (case as written), false for anything else.
bool ParseVoiceName(const std::string& name, VoiceWho& who, VoiceKind& kind, VoiceLang& lang);

// Who a man sounds like: a civilian man or woman, else a soldier (a woman
// in an army speaks as a civilian woman: the soldiers' clips are men).
VoiceWho WhoOf(bool civilian, bool woman);
// The language of a side (TargetSide): 0 east (ru), 1 west (en), 2
// resistance (cs), 3 civilian (cs), anything else Any (only wordless clips).
VoiceLang LangOfSide(int side);

// The clips loaded, by who and kind; Pick chooses one for a man.
class VoiceBank
{
  public:
    struct Clip
    {
        VoiceLang lang = VoiceLang::Any;
        int id = 0; // the caller's index of its bytes
    };
    void Add(VoiceWho who, VoiceKind kind, VoiceLang lang, int id);
    int Count(VoiceWho who, VoiceKind kind) const;
    // A clip for who/kind in lang or wordless (when there are none in lang,
    // any of his; a woman never gets a man's clip), not one of the last
    // kVoiceNoRepeat picked for that who/kind while others are eligible;
    // -1 when there is none. r is a uniform number in [0, 1).
    static constexpr int kVoiceNoRepeat = 3;
    int Pick(VoiceWho who, VoiceKind kind, VoiceLang lang, float r);

  private:
    std::vector<Clip> _clips[kVoiceWhos][kVoiceKinds];
    std::vector<int> _recent[kVoiceWhos][kVoiceKinds]; // indices into _clips, newest last
};

// The rate gate: Ask says whether a man (key) may start a voice of kind at
// (x, z) at time now (s) with live voices playing and the camera d m away,
// and when yes records it.
class VoiceGate
{
  public:
    bool Ask(std::uint64_t man, VoiceKind kind, float x, float z, double now, int live, float camDistM);
    // Forgets men quiet for kVoiceForgetSec and old area starts.
    void Prune(double now);
    int Men() const { return static_cast<int>(_men.size()); }
    // For tests and the log: refused so far, by reason.
    long long refusedMan = 0, refusedKind = 0, refusedArea = 0, refusedAll = 0, refusedLive = 0, refusedFar = 0;

  private:
    struct Man
    {
        double last = -1e9;
        double kindLast[kVoiceKinds] = {-1e9, -1e9, -1e9, -1e9};
    };
    std::unordered_map<std::uint64_t, Man> _men;
    std::unordered_map<std::int64_t, std::vector<double>> _areas; // start times, by area square
    std::vector<double> _all;                                     // start times, the whole scene
};

// A man's burn since his last cry: Hurt adds a step's damage and says
// whether he cries now (a first pain or caught clothing always asks; else
// once kVoicePainDamage has built). Cried resets the build after a cry.
struct VoicePain
{
    float built = 0.0f;
    bool Hurt(float delta, bool sharp)
    {
        built += delta > 0.0f ? delta : 0.0f;
        return sharp || built >= kVoicePainDamage;
    }
    void Cried() { built = 0.0f; }
};

} // namespace Poseidon::firespread

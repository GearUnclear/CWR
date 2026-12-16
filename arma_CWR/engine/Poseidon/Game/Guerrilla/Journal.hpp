#pragma once

// Guerrilla Mode field journal - the persistent campaign record behind the
// map screen's Notes / Plan pages.  Three small tables, all script-fed
// through the gmJournal* commands and all serialized with the campaign:
//
//   * diary entries   - a capped running log of campaign events
//                       ("Day 3 14:20  Outpost liberated"), newest last;
//   * objectives      - keyed rows with ACTIVE / DONE / FAILED / HIDDEN
//                       state, rendered on the Plan page next to the
//                       engine-computed standing goal and next steps;
//   * status lines    - keyed text rows published for facts the native
//                       state does not hold (companions, gear unlocks).
//                       Every row is stored, saved and queryable through
//                       gmJournalStatusText, but only the gear keys
//                       "Standard issue" (or its older name "Unlocked
//                       gear") and "Next pattern" are rendered, in the
//                       Arms block that closes the roster.  Any other key,
//                       "Companions" included, never reaches a page.
//
// The journal is pure data: no world access, no UI.  The page renderer
// lives in UI/Guerrilla/GuerrillaJournalPages.cpp and reads this plus the
// live native state (ZoneRegistry / AlertMachine / UndercoverSystem).  A
// revision counter lets the open map notice a change and repaint.
//
// Not gated on the ZoneRegistry being active (like StashRegistry): an empty
// journal costs nothing and is skipped by the save; the renderer is what
// keys off CfgGuerrillaZones.

#include <Poseidon/Foundation/Containers/Array.hpp>
#include <Poseidon/Foundation/Strings/RString.hpp>
#include <Poseidon/IO/Serialization/SerializeClass.hpp>

class ParamArchive;

namespace Poseidon
{
namespace Guerrilla
{

// objective states; the names mirror the stock objStatus vocabulary
enum JournalObjectiveState
{
    JOActive = 0,
    JODone = 1,
    JOFailed = 2,
    JOHidden = 3
};

// diary entry kinds: colour the zone column on the page
enum JournalEntryKind
{
    JKPlain = 0,
    JKGood = 1,  // captured, risen, promoted, unlocked
    JKWarn = 2,  // ready to rise, war level edge, suspected
    JKDanger = 3 // RED, QRF, cover blown, losses
};

struct JournalEntry
{
    RString stamp; // "Day 3 14:20" (or "" when logged without a clock)
    RString text;
    RString zone;       // zone the line is about ("" when none)
    int kind = JKPlain; // JournalEntryKind
    RString charId;     // LegendRow::id the line is about ("" when none)

    LSError Serialize(ParamArchive& ar);
};

struct JournalObjective
{
    RString id;   // script key, case-insensitive, unique
    RString text; // player-facing line
    int state = JOActive;

    LSError Serialize(ParamArchive& ar);
};

struct JournalStatusLine
{
    RString key;  // upsert key, case-insensitive; not a page label (see the top)
    RString text; // value text; an empty write removes the row

    LSError Serialize(ParamArchive& ar);
};

class Journal : public SerializeClass
{
  public:
    Journal() = default;

    // engine-wide instance (used by the World hooks, the map page renderer
    // and the script commands)
    static Journal& Instance();

    // hard ceiling on the diary; the oldest entry is dropped past it
    static constexpr int MaxEntries = 200;

    // lifecycle -----------------------------------------------------------
    void Clear();
    void InitMission(); // Clear; no config of its own

    // diary -----------------------------------------------------------------
    // appends (stamp may be empty); no-op on empty text.  charId attributes the
    // line to a Legend registry row so a character's record can be filtered by
    // id alone, never by matching a name inside the text.
    void AddEntry(RString stamp, RString text, RString zone = RString(), int kind = JKPlain,
                  RString charId = RString());
    static int EntryKindFromName(const char* name); // "plain|good|warn|danger", -1 unknown
    int EntryCount() const { return _entries.Size(); }
    const JournalEntry& Entry(int i) const { return _entries[i]; } // 0 = oldest

    // objectives ------------------------------------------------------------
    // upsert by id; an empty text keeps the existing text (state-only update)
    void SetObjective(RString id, RString text, int state);
    int ObjectiveCount() const { return _objectives.Size(); }
    const JournalObjective& Objective(int i) const { return _objectives[i]; }
    int FindObjective(const char* id) const;             // -1 when unknown
    static int ObjectiveStateFromName(const char* name); // -1 when unknown
    static const char* ObjectiveStateName(int state);

    // status lines ----------------------------------------------------------
    // upsert by key; an empty text removes the row.  Storing a row does not
    // put it on a page: only the gear keys named at the top are rendered
    void SetStatus(RString key, RString text);
    int StatusCount() const { return _status.Size(); }
    const JournalStatusLine& Status(int i) const { return _status[i]; }
    int FindStatus(const char* key) const; // -1 when unknown

    // queries ---------------------------------------------------------------
    bool IsEmpty() const { return _entries.Size() == 0 && _objectives.Size() == 0 && _status.Size() == 0; }
    // bumped on every mutation and on load; the map compares it to repaint
    unsigned Revision() const { return _revision; }
    // revision-only bump: nothing in the journal changed, but something the
    // dossier renders did (an earned name, a new deed, a death), so the open map
    // has to repaint once.  The LegendRegistry is the only caller - the journal
    // itself never needs it, because every one of its own mutations bumps the
    // revision on the way past.
    void Touch() { _revision++; }

    // save/load (plain values, single pass)
    LSError Serialize(ParamArchive& ar) override;

  private:
    AutoArray<JournalEntry> _entries;
    AutoArray<JournalObjective> _objectives;
    AutoArray<JournalStatusLine> _status;
    unsigned _revision = 0;
};

// "Day N HH:MM" from the world clock and the script-owned campaign day
// counter (gmDayCount; day 1 when undefined).  Empty when no world is up,
// so the pure core and its unit tests never touch the clock.
RString JournalStampNow();
// the same clock as numbers: campaign day (1-based) and minute of day;
// false (outputs untouched) when no world is up
bool JournalClockNow(int& day, int& minuteOfDay);

// The island's player-facing name: CfgWorlds >> <world> >> description
// ("Malden"), falling back to the world class name; empty with no world
// header.  Defined in JournalCommands.cpp (backs the gmIslandName nular).
RString IslandDisplayName();

} // namespace Guerrilla
} // namespace Poseidon

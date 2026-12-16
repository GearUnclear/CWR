// ============================================================================
//  Pseudo-gangs, SPAWN (issue #2, pseudogang.sqs over the native gmPseudoSite).
//  Boots the SHIPPED Guerrilla.Abel template on the full Remaster:
//    s1  below war level 4 nothing happens: no warning, no team;
//    s2  at war level 4 HQ warns first; with the body budget spent, then the
//        group budget spent, the owed team is refused and stays owed;
//    s3  with the player watching the whole ring from above it is refused as
//        SEEN, again and again, and still owed;
//    s4  with room and cover exactly ONE team appears: resistance classes on
//        the occupier's side (Gate-Zero), 400 to 800 m out, holding fire;
//    s5  the player in cover may walk up to it; once his cover is gone they
//        open up and turn renegade.
// ============================================================================

triSimUntil { GM_LIB_READY }
triSimUntil { not (isNil "GM_PG_READY") }

GM_COMP_ALIVE = [false]
GM_QRF_TICK = 999999
gmEsc_slowEvery = 1000000
GM_PG_CHANCE = -1
GM_PG_INTRO_T = 4
GM_PG_RETRY = 4
{deleteVehicle _x} forEach ((units group player) - [player])
psT0 = time
triSimUntil { time > psT0 + 6 }
{deleteVehicle _x} forEach ((units group player) - [player])
player allowDammage false

// ---- s1: the war-level gate --------------------------------------------------
gmWarLevel = 3
psT0 = time
triSimUntil { time > psT0 + 10 }
triAssertEq [(format ["%1", GM_PG_INTRO_DONE]), "false"]
triAssertEq [GM_PG_LASTSITE, ""]
triAssertEq [(count GM_PSEUDO_GROUPS), 0]

// ---- s2: the warning, then the shared budgets --------------------------------
// the script reads the size it asks for, so an impossible size is a full budget
GM_PG_SIZE = 500
gmWarLevel = 4
triSimUntil { GM_PG_INTRO_DONE }
triSimUntil { GM_PG_LASTSITE == "BODIES" }
triAssertEq [(format ["%1", GM_PG_DUE]), "true"]
triAssertEq [GM_PG_FIELDED, 0]
triAssertEq [(count GM_PSEUDO_GROUPS), 0]
// no road traffic or garrison is needed for the group budget either: fill it
psSide = gmOccupierSide call GM_fnSideFromString
psFill = []
psI = 0
while {psI < 40} do {psG = createGroup psSide; psFill = psFill + [psG]; psI = psI + 1}
GM_PG_SIZE = 5
GM_PG_LASTSITE = ""
triSimUntil { GM_PG_LASTSITE != "" }
triAssertEq [GM_PG_LASTSITE, "GROUPS"]
triAssertEq [GM_PG_FIELDED, 0]

// ---- s3: a watched ring ------------------------------------------------------
// the whole ring is inside the draw distance, and the camera looks down on it
triSetViewDistance 2000
psCam = "camera" camCreate [(getPos player) select 0, (getPos player) select 1, 700]
psCam cameraEffect ["internal", "back"]
{deleteGroup _x} forEach psFill
GM_PG_LASTSITE = ""
triSimUntil { GM_PG_LASTSITE != "" }
triAssertEq [GM_PG_LASTSITE, "SEEN"]
GM_PG_LASTSITE = ""
triSimUntil { GM_PG_LASTSITE != "" }
triAssertEq [GM_PG_LASTSITE, "SEEN"]
triAssertEq [(format ["%1", GM_PG_DUE]), "true"]
triAssertEq [GM_PG_FIELDED, 0]

// ---- s4: one team, theirs, in our clothes ------------------------------------
psCam cameraEffect ["terminate", "back"]
camDestroy psCam
triSetViewDistance 900
triSimUntil { GM_PG_FIELDED > 0 }
psG = GM_PSEUDO_GROUPS select 0
psM = units psG
triAssertEq [(count psM), 5]
triAssertEq [(format ["%1", side (psM select 0)]), gmOccupierSide]
psTier = gmFactionSquad [gmResistanceSide, 4, 5]
triAssertEq [(format ["%1", (typeOf (psM select 0)) in (psTier + [gmFactionTierClass [gmResistanceSide, 4]])]), "true"]
psD = (psM select 0) distance player
triAssertGe [psD, 380]
triAssertGe [830, psD]
triAssertEq [(format ["%1", GM_PG_LOUD select 0]), "false"]
triAssertEq [(format ["%1", GM_PG_DUE]), "false"]
// not doubled: the chance is off, so the paid debt stays paid
psT0 = time
triSimUntil { time > psT0 + 15 }
triAssertEq [GM_PG_FIELDED, 1]
triAssertEq [(count GM_PSEUDO_GROUPS), 1]

// ---- s5: proximity, with and without cover -----------------------------------
removeAllWeapons player
player setPos [((getPos (psM select 0)) select 0) + 30, (getPos (psM select 0)) select 1, 0]
psT0 = time
triSimUntil { time > psT0 + 6 }
triAssertEq [gmUndercoverStatus, 0]
triAssertEq [(format ["%1", GM_PG_LOUD select 0]), "false"]
gmUndercover = false
player setCaptive false
triSimUntil { GM_PG_LOUD select 0 }
triAssertGe [-1000, (rating (psM select 0))]

triEndTest

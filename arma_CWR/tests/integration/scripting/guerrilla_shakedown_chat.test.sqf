// ============================================================================
//  Guerrilla Mode shakedown dialogue reaches the player (issue #123).
//    The scene's speakers are never in the player's group, so groupChat lines
//    were dropped by the radio audibility check while the simulate-mode
//    "[groupChat]" log still printed them. This reads the real chat list
//    (triGetChatLines = GChatList, what the HUD draws), never the log.
//      1. a forced scene that ends in a release: all three beats and the
//         "Move along." outcome are in the chat list;
//      2. the witness gate: a line from a speaker outside GM_SHK_RANGE of
//         the player does not enter the chat list, one inside it does.
//    Forced scenes without GM_SHK_FORCEKILL always release, so nothing here
//    depends on a random roll.
// ============================================================================

triSimUntil { GM_LIB_READY }
triSimUntil { not (isNil "GM_CIV_READY") }
// shakedown.sqs seeds the force hooks after its READY sentinel
triSimUntil { not (isNil "GM_SHK_FORCE") }

// -- populate the Village: player at the centre, wait for civ groups ----------
gcPos = (gmZone (gmZoneIndex "Village")) select 8
player setPos [gcPos select 0, gcPos select 1, 0]
triSimUntil { (count GM_CIV_GROUPS) > 0 }
// nobody opens fire on the player, so combat cannot cut the scene short
player setCaptive true

triAssertExcludes [triGetChatLines, "Papers."]

// -- forced scene, release outcome ---------------------------------------------
GM_SHK_FORCE = true
triSimUntil { GM_SHK_ACTIVE }
// the pair really is outside the player's group
triAssertEq [(format ["%1", (group player) == GM_SHK_GRP]), "false"]
// collapse the walk phase: the arrival gate reads the distance on the next
// director tick, so keep the pair on the victim until that tick has run
triSimUntil { if (gmShkPhase == 1) then {{_x setPos (getPos GM_SHK_VICTIM)} forEach (units GM_SHK_GRP)}; gmShkPhase == 2 }
// all four beats ran: a scene cut short (victim or pair dead) times out here
// instead of failing the chat asserts below for the wrong reason
triSimUntil { gmShkBeat >= 4 }
triSimUntil { not GM_SHK_ACTIVE }

triAssertIncludes [triGetChatLines, "Papers."]
triAssertIncludes [triGetChatLines, "You. Turn around. Hands where I can see them."]
triAssertIncludes [triGetChatLines, "Please - I have done nothing."]
triAssertIncludes [triGetChatLines, "Move along."]

// -- witness gate ----------------------------------------------------------------
GM_SHK_RANGE = -1
[player, "gate-closed"] call GM_SHK_fnSay
triAssertExcludes [triGetChatLines, "gate-closed"]
GM_SHK_RANGE = 500
[player, "gate-open"] call GM_SHK_fnSay
triAssertIncludes [triGetChatLines, "gate-open"]

triEndTest

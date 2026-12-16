// ============================================================================
//  Market.Abel: the first headquarters, set up while standing at a dealer
//  (issue #161). The buy menu is already mounted without a delivery row (no HQ
//  to deliver to). Establishing the HQ on the spot must remount it with the
//  row, with no walk away from the dealer, and the row must work.
// ============================================================================

triSimUntil { not (isNil "MKT_BOOTED") }
triSimUntil { not (isNil "GM_MKT_READY") }
triSimUntil { gmDealerCount >= 2 }
GM_tstArms = {GM_tstN = objNull; GM_tstI = gmDealerNearest ["WEAPON", getPos aP]; if (GM_tstI >= 0) then {GM_tstN = (gmDealer GM_tstI) select 3}; GM_tstN}
triSimUntil { not (isNull (call GM_tstArms)) }

// -- at the dealer, no HQ: buy rows, no delivery row ----------------------------
[] exec "act_tp_arms.sqs"
triSimUntil { gmMktBuyActive }
triAssert [not gmHqEstablished]
triAssertGt [(count gmMktBuyActs), 0]
triAssertLt [gmMktDelivAct, 0]
mkDealer = gmMktDealer

// -- establish the HQ right here ------------------------------------------------
triSimUntil { gmMktHqActive }
[aP, aP, gmMktHqAct] exec "\gmcore\scripts\market_action.sqs"
triSimUntil { gmHqEstablished }

// -- same dealer, menu remounted with the delivery row ---------------------------
triSimUntil { gmMktBuyActive and (gmMktDelivAct >= 0) }
triAssertEq [gmMktDealer, mkDealer]
triAssertGt [(count gmMktBuyActs), 0]
triAssert [not gmMktDelivHq]
[aP, aP, gmMktDelivAct] exec "\gmcore\scripts\market_action.sqs"
triSimUntil { gmMktDelivHq and gmMktBuyActive and (not gmMktBuyDirty) }
triAssertGe [gmMktDelivAct, 0]

triEndTest

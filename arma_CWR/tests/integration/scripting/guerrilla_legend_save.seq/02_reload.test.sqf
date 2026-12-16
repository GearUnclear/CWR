// Legends across a save: part two, load it back into a DIFFERENT campaign.
//
// This instance boots its own fresh campaign first, which draws its own seed,
// generates its own history and pre-rolls its own three enemy Legends. The
// load then has to replace all of it: anything that fails to match the captured
// values was either not read or regenerated on load. Both are the same bug class.
//
// Two campaigns are told apart by their SEED and by the award latch, never by
// their prose or their names: those are picked from small pools, so two
// different seeds can honestly draw the same opening page (issue #189).

triSimUntil { GM_LIB_READY }
triSimUntil { gmLegendCount >= 3 }
triSimUntil { not (isNull (GM_COMP_OBJ select 0)) }
triSimUntil { (gmLegendId 0) != "" }

// the fresh campaign: no award has fired, and nothing from the save is here yet
gmLegFreshSeed = (gmLegendHistory) select 1
triAssertNe [gmLegFreshSeed, 0]
triAssertEq [((gmLegendInfo 0) select 7), 0]
triAssert [not ((gmLegendInfo 0) select 6)]
triAssert [(isNil "gmLegSaveName")]

triAssertEq [(triLoadGame "legend_names"), "OK"]
triSimFrames 3
triAssert [not (isNil "gmLegSaveName")]

// precondition, not a check on the load: the save and this instance's own boot
// are two different campaigns. If this line fails the run drew the same seed
// twice and proves nothing either way; run it again.
triAssertNe [gmLegSaveSeed, gmLegFreshSeed]

// every captured value, identical
triAssertEq [(gmLegendName 0), gmLegSaveName]
triAssertEq [(gmLegendFace 0), gmLegSaveFace]
triAssertEq [(gmLegendId 0), gmLegSaveId]
triAssertEq [gmLegendCount, gmLegSaveCount]
triAssertEq [((gmLegendHistory) select 1), gmLegSaveSeed]
triAssertEq [((gmLegendHistory) select 2), gmLegSaveHist]
triAssertEq [((gmLegendHistory) select 3), gmLegSaveHist2]
triAssertEq [((gmLegendHistoryEvent 1) select 1), gmLegSaveEvent]
// the award latch rode the save: both bits, still a Legend. The fresh campaign
// read 0 and false above, so this is also the saved row and not the fresh one
triAssertEq [((gmLegendInfo 0) select 7), 3]
triAssert [((gmLegendInfo 0) select 6)]

// the three enemy Legends came back in the same rows, in the same order
gmLegI = 0
gmLegB = 0
gmLegChecks = ""
while {gmLegI < gmLegendCount} do {gmLegRow = gmLegendInfo gmLegI; if ((gmLegRow select 2) == 1) then {gmLegCheck = triAssertEq [(gmLegRow select 1), (gmLegSaveBosses select gmLegB)]; if (gmLegCheck != "OK") then {gmLegChecks = gmLegChecks + gmLegCheck + " "}; gmLegB = gmLegB + 1}; gmLegI = gmLegI + 1}
triAssertEq [gmLegChecks, ""]
triAssertEq [gmLegB, 3]

// no duplicate rows, and no further award over three hundred frames of poll
triSimFrames 300
triAssertEq [gmLegendCount, gmLegSaveCount]
triAssertEq [(gmLegendName 0), gmLegSaveName]
triAssertEq [(gmLegendFace 0), gmLegSaveFace]
triAssertEq [(gmLegendId 0), gmLegSaveId]
triAssertEq [((gmLegendInfo 0) select 7), 3]

// the rebuilt body wears the registry name again: the load path rerolls the
// pool identity onto a recreated body, and the registry re-asserts its own
triSimUntil { not (isNull (GM_COMP_OBJ select 0)) }
triSimUntil { (name (GM_COMP_OBJ select 0)) == gmLegSaveName }
triAssertEq [(name (GM_COMP_OBJ select 0)), gmLegSaveName]

// Every saved appearance, including fallen rows, was ready at the load gate.
triAssertEq [(triOpenMap), "OK"]
triSendKey 16
triSimFrames 10
gmPhotoI = 0
gmLegChecks = ""
while {gmPhotoI < gmLegendCount} do {gmPhotoRow = triPortraitRow gmPhotoI; gmPhotoSaved = gmSavedPhotoRows select gmPhotoI; gmLegCheck = triAssertEq [gmPhotoRow select 0, gmPhotoSaved select 0]; if (gmLegCheck != "OK") then {gmLegChecks = gmLegChecks + gmLegCheck + " "}; gmLegCheck = triAssertEq [gmPhotoRow select 1, gmPhotoSaved select 1]; if (gmLegCheck != "OK") then {gmLegChecks = gmLegChecks + gmLegCheck + " "}; gmLegCheck = triAssertEq [gmPhotoRow select 2, gmPhotoSaved select 2]; if (gmLegCheck != "OK") then {gmLegChecks = gmLegChecks + gmLegCheck + " "}; gmLegCheck = triAssertEq [gmPhotoRow select 3, 2]; if (gmLegCheck != "OK") then {gmLegChecks = gmLegChecks + gmLegCheck + " "}; gmPhotoAnchor = "GM_WHO_" + ((gmLegendInfo gmPhotoI) select 0); gmLegCheck = triAssertEq [(triBriefingSwitch gmPhotoAnchor), gmPhotoAnchor]; if (gmLegCheck != "OK") then {gmLegChecks = gmLegChecks + gmLegCheck + " "}; gmLegCheck = triAssertIncludes [(triBriefingImages), "portrait:" + (gmPhotoRow select 2)]; if (gmLegCheck != "OK") then {gmLegChecks = gmLegChecks + gmLegCheck + " "}; gmLegCheck = triAssert [triBriefingFits]; if (gmLegCheck != "OK") then {gmLegChecks = gmLegChecks + gmLegCheck + " "}; gmPhotoI = gmPhotoI + 1}
triAssertEq [gmLegChecks, ""]
triEndTest

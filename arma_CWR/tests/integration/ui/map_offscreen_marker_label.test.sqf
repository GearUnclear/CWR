// A marker whose icon is outside the map is not drawn, and its label is not
// drawn with it, so it must not take label space from a marker on screen
// (issue #194). triMapHiddenLabels counts the labels hidden this frame.

omPos = getPos player
omX = omPos select 0
omY = omPos select 1

// "om_first" is created first, so its label wins any overlap. The label is
// more than one map width long.
createMarker ["om_first", [omX - 20, omY]]
"om_first" setMarkerType "Flag"
"om_first" setMarkerText "FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST FIRST"
createMarker ["om_second", [omX, omY]]
"om_second" setMarkerType "Flag"
"om_second" setMarkerText "SECOND"

triAssertEq [triOpenMap, "OK"]
triShowMap 1
triSimFrames 10
// one screen width is now 0.1 of the 12800 m island, 1280 m; the player is in view
triMapSetScale 0.1
triSimFrames 10

// both icons on screen: the second label is hidden
triAssertEq [triMapHiddenLabels, 1]
triScreenshot "01_both_on_screen"

// first icon 1.1 screen widths left of the second: off the map wherever the
// second sits on it, though its label would still reach the second marker
"om_first" setMarkerPos [omX - 1408, omY]
triSimFrames 10
triAssertEq [triMapHiddenLabels, 0]
triScreenshot "02_first_off_screen"

// back on screen it takes the space again
"om_first" setMarkerPos [omX - 20, omY]
triSimFrames 10
triAssertEq [triMapHiddenLabels, 1]

triEndTest

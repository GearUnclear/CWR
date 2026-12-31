// Roadblock verify, stock island: the same staging path as the c54 roadblock (gen_promo.py coast-highway lines)
// on a straight Abel road, with stock units and a stock prop as the bar (RBV_BAR, arm RBV_ARM, set by the test).
// No sandbags or M113 (no stock equivalents needed to show the bar). After a staging patch, mirror it here.
rbRH = [1004.5, 12150, 0] call psRoadHeading; rbR = [(rbRH select 1) select 0, (rbRH select 1) select 1, 0]; rbH = rbRH select 0; rbA = rbH + 180; RB_LIFT = false; RB_ARM = RBV_ARM; rbP = [rbR, rbH, 0, RB_ARM] call psOff;
rBar = [RBV_BAR, rbR, rbH] call psProp; logInfo format ["PROMO stock roadblock %1 at %2 heading %3 bar dir %4 arm %5", typeOf rBar, rbR, rbH, getDir rBar, RB_ARM];
rSq = [west, ["SoldierWB", "SoldierWB", "SoldierWB"], rbR, rbA, 0.7] call psInf; rU = units rSq; [rU select 0, [rbR, rbA, 1.2, 1.5] call psOff, rbA, "UP"] call psPost; [rU select 1, [rbR, rbA, 1.2, -1.8] call psOff, rbA + 8, "UP"] call psPost; [rU select 2, [rbR, rbA, -0.5, -8.2] call psOff, rbA - 10, "MIDDLE"] call psPost; rSq setBehaviour "SAFE"; RB_STEP1 = [rbR, rbA, 0, 9.5] call psOff; RB_STEP2 = [rbR, rbA, -2, -10.5] call psOff;

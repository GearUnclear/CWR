// <GameDir>\bin\ud-turret-limits.hpp - UD's vehicle machine-gun arcs.
//
// Pulled in by <GameDir>\bin\config-extra.cpp (installed beside it by
// guerrilla-mode/install-missions.ps1).
//
// WHY A TABLE AND NOT A CfgVehicles OVERLAY: the stock CONFIG.BIN marks
// CfgVehicles >> All with access = 3, and every vehicle inherits that lock, so
// ParamClass::Update refuses any later rewrite of JeepMG >> Turret >> minElev
// (silently: the refusal goes to RptF). The engine instead reads this table
// when it loads a vehicle type (TurretType::ApplyLimitOverride,
// engine/Poseidon/World/Entities/Vehicles/Ground/TankTurret.cpp) and lets a
// row replace that vehicle's main-turret minElev / maxElev, in degrees.
//
// RULES
//   * Rows match the CfgVehicles class name exactly. No inheritance: a class
//     derived from JeepMG keeps its stock arc unless it has its own row.
//   * One value covers every bearing: the engine has no per-azimuth limit, so
//     a row is the depression the mount can use without the barrel running
//     into its own vehicle on the worst bearing (forward over a cab or
//     windscreen). Rows were checked in game on 2026-12-09 by AI gunners
//     firing at prone men 4 to 9 m away, with stills; the comment above each
//     group says which classes that probe could and could not confirm.
//   * Only machine-gun mounts. In this engine every weapon of a vehicle shares
//     its one gunner turret, so a coaxial MG (tanks, BMP, BMP-2, Bradley, BTR-60
//     KPVT/PKT, YPR, Ratel, Scorpion, PT-76, OT-62) and a tank's "commander"
//     .50 (LoBo M60, Merkava, M1, T-55, T-72: listed as the gunner's weapon)
//     move with the main gun, and changing them would change the cannon. They
//     are left alone. A tank commander's own turret (ComTurret) has no weapon.
//   * minElev must be <= 0 <= maxElev; the engine ignores a row that is not.
//
// Survey, sources and reasons: the 2026-12-09 MG depression survey (owner
// request "they should be able to aim down"). A stock JeepMG bottoms out at
// -5 deg; its muzzle is about 1.6 m up, so a prone man closer than about 14 m
// is below its arc and it fires over his head (measured: 245 of 252 rounds
// over a prone man at 8 m, tests/integration/scripting/vehicle_mg_depression).

class CfgUDTurretLimits
{
	// --- Pedestal / ring MG on a jeep or HMMWV: stock -5. --------------------
	// A pedestal or roof ring lets the gunner point well down; with the
	// muzzle about 1.6 m up, -20 reaches a prone man at about 3.5 m. Seen
	// firing at -18 to -20 without clipping: LoBo_JeepMG_Hizballah (front),
	// both HMMWV M2/M240 (front, sides, rear), JeepMG (sides, rear to -15).
	// The Mk19 HMMWV never fired at men that close; it shares the M240
	// HMMWV's roof ring.
	class JeepMG { minElev = -20; };
	class JAM_JeepMG { minElev = -20; };
	class JAM_JeepMGHD { minElev = -20; };
	class MAP_MGJeep { minElev = -20; };
	class LoBo_JeepMG_Hizballah { minElev = -20; };
	class LoBoHMWV_Egy_M2 { minElev = -20; };
	class LoBoHMWV_Mag_M240 { minElev = -20; };
	class LoBo_HMWVUP_IDF_M240 { minElev = -20; };
	class LoBo_HMWVUP_IDF_MK19 { minElev = -20; };

	// --- DShK in a pickup bed (technicals): stock -5. -----------------------
	// Firing forward the barrel crosses the cab roof. At -17 it runs into the
	// cab, at -10 the muzzle grazes the back edge of the roof (both seen in
	// game), so -8 keeps it above the cab. Over the sides and tail the mount
	// could go much lower; that needs a per-bearing limit the engine lacks.
	class LoBo_EToymg { minElev = -8; };
	class LoBo_Ter_ToyMG_E { minElev = -8; };
	class LoBo_Ter_ToyMG_R { minElev = -8; };
	class LoBo_Ter_ToyMG_W { minElev = -8; };

	// --- MG behind the raised windscreen of a Land Rover 110: stock -5. -----
	// Seen firing forward at -9 with the barrel just over the windscreen
	// frame; -10 is about the most it can take on that bearing.
	class LoBO_110_MG { minElev = -10; };

	// --- M113-family commander's cupola .50 / M240 / Mk19: stock -12. ------
	// The real M113 cupola M2 is usually quoted at about -21 deg. The muzzle
	// sits about 2.5 m up: stock -12 loses a prone man inside about 10 m,
	// -20 reaches him at about 6 m. Seen firing at -20 over the side with no
	// clipping: M113 and LoBo_M113_EGY. The Jordanian M113s, Zelda, Bardelass
	// and Nagmachon gunners never engaged men that close in the probe (the
	// hull hides a prone man that near), so their rows rest on the shared
	// M113 cupola layout.
	class M113 { minElev = -20; };
	class JAM_M113 { minElev = -20; };
	class JAM_M113HD { minElev = -20; };
	class MAP_M113 { minElev = -20; };
	class LoBo_M113_EGY { minElev = -20; };
	class LoBo_M113_EGYG { minElev = -20; };
	class LoBo_m113_jor { minElev = -20; };
	class LoBo_m113_jor2 { minElev = -20; };
	class LoBo_m113_jor3 { minElev = -20; };
	class LoBo_m113_jor_ambu { minElev = -20; };
	class LoBo_Zelda { minElev = -20; };
	class LoBo_Zelda2 { minElev = -20; };
	class LoBo_Zelda3 { minElev = -20; };
	class LoBo_Bardelass { minElev = -20; };
	class LoBo_Bardelass2 { minElev = -20; };
	class LoBo_Bardelass3 { minElev = -20; };
	class LoBo_Bardelass5 { minElev = -20; };
	class LoBo_Bardelass6 { minElev = -20; };
	class LoBo_Bardelassambu { minElev = -20; };
	class LoBo_nagman { minElev = -20; };

	// --- Roof / pintle MG on other APCs: stock -4 to -12. -------------------
	// Single MG on a roof pintle or cupola, no cannon on the same turret. Seen
	// firing forward at -19 to -20 without clipping (Puma also over the side).
	class LoBoPuma { minElev = -20; };
	class LoBo_Achzarit { minElev = -20; };
	class LoBo_BTR50_Egy { minElev = -20; };
	class LoBo_OT62Com_Egy { minElev = -20; };

	// --- Boat MG (PBR tub, river boat, Zodiac, LCM): stock -5. --------------
	// A boat sits low, so its gunner rarely needs much; -10 covers men on a
	// bank or in the water close aboard. Seen firing at -10 without the barrel
	// meeting the hull: BoatW, loBo_Snunit, LoBo_IDF_Zodiac (boats probed
	// beached). BoatE, the LCM and the smuggler boat never fired in the probe.
	class BoatW { minElev = -10; };
	class BoatE { minElev = -10; };
	class JAM_BoatW { minElev = -10; };
	class JAM_BoatWHD { minElev = -10; };
	class JAM_BoatE { minElev = -10; };
	class JAM_BoatEHD { minElev = -10; };
	class loBo_Snunit { minElev = -10; };
	class LoBo_IDF_Zodiac { minElev = -10; };
	class LoBo_LCM_Egy { minElev = -10; };
	class MAP_SmugglerBoat { minElev = -10; };
};

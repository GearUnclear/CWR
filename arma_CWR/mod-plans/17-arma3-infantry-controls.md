# 17: Arma 3 infantry controls

Tracks issue #96: the original Arma 3 (Classic, not Apex) on-foot layout, adapted to what the OFP/CWA animation set can do. This page says what each key does today and what is still open. Aircraft keys are plan 16.

## How the stance keys work

`UAMoveUp` and `UAMoveDown` ("Move up" / "Move down" in the binding screen) ask the current action map for its `up` / `down` move. Read from the Remaster's `BIN/CONFIG.BIN` and `AddOns/O.pbo` (the pistol maps), those maps already hold the Arma 3 toggles:

| Soldier is | Move up (X) | Move down (Z) |
| --- | --- | --- |
| Standing, rifle or pistol ready | crouch | prone |
| Crouched, rifle or pistol | stand | prone |
| Prone, rifle or pistol | crouch | stand |
| Crawling forward with a rifle | up into a run | stand |
| Rifle on the back | raise the rifle, standing | raise the rifle, standing |
| Launcher on the shoulder | stand, launcher away | prone, launcher away |
| Unarmed, standing | prone | prone |
| Unarmed, prone | stand | stand |

So no new user action was needed, only the keys and one change of input handling: a stance key now acts once per press (`StanceKeyState.hpp`). Before, holding it flipped the stance again after every finished transition. A press made while the soldier cannot change stance yet still waits for its turn, and a key held across a menu, a focus loss or a change of context must be released first.

There is no unarmed crouch animation in the game data, which is why X sends an unarmed soldier prone.

## Who gets the layout

`ContextControlsConfig::ApplyInfantryStanceDefaults` writes it for fresh profiles, the "Arma 3 controls" preset and the On foot reset. Loading a saved profile never moves these keys. Page Up / Page Down stay as alternates. Turning the body by keyboard stays on Delete / End. Bare X and Z are taken from every other on-foot action; bare C is only taken from turning. Chords such as Ctrl+X, controller inputs and the vehicle contexts are left alone.

## State of each family

| Family | State |
| --- | --- |
| W/S/A/D, mouse turn | Works. A/D are `UATurnLeft/Right`, which strafe on foot. |
| X crouch/stand, Z prone/stand | Works, with the differences in the table above. |
| Sprint, hold Shift | Works (`UATurbo`). |
| Lean, hold Q/E | Works, owned by #68. No double-tap toggle. |
| Freelook, hold Alt | Works. Double-tap Alt to toggle is not bound (the toggle is on Numpad *). |
| Walk/run, W+S chord | Open. Walk is a toggle on F. The input layer has no chord between two movement keys. |
| Combat pace, C | Open, C is unbound. On foot the engine has walk, run and sprint moves and no fourth pace, so C could only share the walk toggle. |
| Fine stance adjustment, Ctrl+W/S/A/D | Not available: no in-between poses in the data. |
| Prone roll, Q/E while prone | Not available. Q/E do nothing while prone. |
| Step over, V | Not available. V toggles the sights. |
| Weapon low, sit, salute shortcuts | Open. The data has sit and salute moves, but only with the rifle on the back. |

Also open from the issue: a backup of the profile before the preset replaces keys, and a full hands-on pass in the game.

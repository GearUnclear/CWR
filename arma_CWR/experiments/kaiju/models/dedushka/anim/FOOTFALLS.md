# Dedushka clips: footfalls and events

Written by `gen_ded_anim.py` from `dedushka_rest.json`. Rerun the generator, do not edit.

Times are seconds from the start of the clip at full rate. Key is the keyframe number (the clip has
that many keys per cycle; fractions fall between two keys). Positions are metres from the unit's
position with the unit facing forward: right, forward, up.

| Move | Seconds | Loop | Metres per cycle | Event | Time s | Phase | Key | Right | Forward | Up |
|---|---|---|---|---|---|---|---|---|---|---|
| DedIdle | 12.0 | yes |  | breath_in | 1.50 | 0.125 | 6.0 of 48 | -0.3 | 5.2 | 27.6 |
| | | | | breath_in | 7.50 | 0.625 | 30.0 of 48 | 0.5 | 5.2 | 27.6 |
| DedWalk | 7.0 | yes | 16.4108 | foot_r_down | 1.26 | 0.180 | 9.0 of 50 | 6.2 | 7.6 | 0.0 |
| | | | | foot_l_up | 2.24 | 0.320 | 16.0 of 50 | -6.7 | -5.1 | 0.8 |
| | | | | foot_l_down | 4.76 | 0.680 | 34.0 of 50 | -6.7 | 5.5 | 0.0 |
| | | | | foot_r_up | 5.74 | 0.820 | 41.0 of 50 | 6.2 | -3.0 | 0.8 |
| DedTurnL | 6.0 | yes |  | foot_r_down | 1.08 | 0.180 | 9.0 of 50 | 4.8 | 4.5 | 0.0 |
| | | | | foot_l_down | 4.08 | 0.680 | 34.0 of 50 | -6.3 | -2.2 | 0.0 |
| DedTurnR | 6.0 | yes |  | foot_l_down | 1.08 | 0.180 | 9.0 of 50 | -6.0 | 2.8 | 0.0 |
| | | | | foot_r_down | 4.08 | 0.680 | 34.0 of 50 | 6.6 | -0.1 | 0.0 |
| DedRoar | 9.0 | no |  | head_down | 2.40 | 0.267 | 24.0 of 90 | -1.2 | 11.8 | 25.6 |
| | | | | roar_start | 3.40 | 0.378 | 34.0 of 90 | -1.2 | 14.3 | 32.3 |
| | | | | roar_full | 4.50 | 0.500 | 45.0 of 90 | -1.8 | 13.7 | 40.5 |
| | | | | roar_end | 7.10 | 0.789 | 71.0 of 90 | -1.6 | 14.2 | 38.1 |
| DedBeamRise | 6.5 | no |  | ribs_start | 4.30 | 0.661 | 34.4 of 52 | 0.0 | 4.4 | 29.1 |
| | | | | ribs_open | 6.50 | 1.000 | 52.0 of 52 | 0.0 | 4.4 | 29.1 |
| DedBeamHold | 2.4 | yes |  | furnace | 0.00 | 0.000 | 0.0 of 36 | 0.0 | 4.4 | 29.1 |
| DedBeamLower | 7.5 | no |  | ribs_closed | 2.20 | 0.293 | 15.2 of 52 | 0.0 | 4.7 | 28.5 |
| | | | | lowest | 4.50 | 0.600 | 31.2 of 52 | -2.4 | 14.3 | 35.1 |
| DedStomp | 8.0 | no |  | foot_r_up | 2.00 | 0.250 | 28.0 of 112 | 6.2 | 2.4 | 0.0 |
| | | | | foot_top | 4.50 | 0.562 | 63.0 of 112 | 6.2 | 3.9 | 7.3 |
| | | | | impact | 5.50 | 0.688 | 77.0 of 112 | 6.2 | 9.3 | 0.0 |
| | | | | foot_r_home | 7.80 | 0.975 | 109.2 of 112 | 6.2 | 2.4 | 0.0 |
| DedSwat | 9.0 | no |  | arm_raised | 2.70 | 0.300 | 24.0 of 80 | 28.1 | -6.7 | 45.6 |
| | | | | sweep_00 | 2.90 | 0.322 | 25.8 of 80 | 28.1 | -6.7 | 45.6 |
| | | | | sweep_01 | 3.27 | 0.364 | 29.1 of 80 | 28.6 | -4.8 | 45.9 |
| | | | | sweep_02 | 3.65 | 0.406 | 32.4 of 80 | 29.2 | 0.7 | 46.4 |
| | | | | sweep_03 | 4.03 | 0.447 | 35.8 of 80 | 27.6 | 9.4 | 46.4 |
| | | | | sweep_04 | 4.40 | 0.489 | 39.1 of 80 | 22.1 | 18.6 | 45.7 |
| | | | | sweep_05 | 4.78 | 0.531 | 42.4 of 80 | 13.4 | 24.8 | 44.5 |
| | | | | sweep_06 | 5.15 | 0.572 | 45.8 of 80 | 4.8 | 26.9 | 43.4 |
| | | | | sweep_07 | 5.53 | 0.614 | 49.1 of 80 | -1.1 | 26.4 | 42.7 |
| | | | | sweep_08 | 5.90 | 0.656 | 52.4 of 80 | -3.3 | 25.8 | 42.5 |
| | | | | arm_down | 8.80 | 0.978 | 78.2 of 80 | 13.5 | 9.2 | 9.8 |
| DedFlinch | 2.6 | no |  | deepest | 0.40 | 0.154 | 7.4 of 48 | -2.6 | 11.5 | 40.1 |
| DedDormant | 16.0 | yes |  | | | | | | | |
| DedDying | 5.0 | no |  | | | | | | | |

Walk: 16.41 m per cycle, 2.34 m/s at full rate, 1.41 m/s at its slowest (the AI slows him near the end of a path).
While he walks the phase is distance walked divided by metres per cycle, so a footfall comes every 8.21 m.

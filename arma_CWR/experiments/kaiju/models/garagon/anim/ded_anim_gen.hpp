// Written by gen_gar_anim.py (garagon\anim) from the model's joint file. Do not edit: rerun the generator.
// Seconds per cycle as the engine wants them (negative speed).
#define DED_SPD_IDLE     -10.5
#define DED_SPD_WALK     -4.8
#define DED_SPD_TURN     -5.6
#define DED_SPD_ROAR     -8.5
#define DED_SPD_RISE     -6.6
#define DED_SPD_HOLD     -2.4
#define DED_SPD_LOWER    -6.5
#define DED_SPD_STOMP    -7.5
#define DED_SPD_SWAT     -7.5
#define DED_SPD_FLINCH   -3.8
#define DED_SPD_DORMANT  -16
#define DED_SPD_DIE      -6.5
// Turn rate caps, rad/s: stepping round on the spot (the turn clips are built for
// exactly this rate), walking, and standing.
#define DED_TURN_SPOT    0.093
#define DED_TURN_WALK    0.040
#define DED_TURN_IDLE    0.025
// The walk: 15.09 m per cycle, 3.14 m/s at full rate.
#define DED_WALK_SLOWEST 0.60
// Blend into the walk and the turns: 1 / seconds.
#define DED_BLEND_LOOP   1.000
// Footfalls of the walk as phases, for the engine's own step sound edges.
#define DED_WALK_EDGE1   0.483
#define DED_WALK_EDGE2   0.983
// Garagon's extra moves: seconds (negative speed).
#define GAR_SPD_TAILSWEEP -7.5
#define GAR_SPD_BEAT -4

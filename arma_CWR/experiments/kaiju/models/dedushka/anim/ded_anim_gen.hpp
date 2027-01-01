// Written by gen_ded_anim.py from the model's joint file. Do not edit: rerun the generator.
// Seconds per cycle as the engine wants them (negative speed).
#define DED_SPD_IDLE     -12
#define DED_SPD_WALK     -7
#define DED_SPD_TURN     -6
#define DED_SPD_ROAR     -9
#define DED_SPD_RISE     -6.5
#define DED_SPD_HOLD     -2.4
#define DED_SPD_LOWER    -7.5
#define DED_SPD_STOMP    -8
#define DED_SPD_SWAT     -9
#define DED_SPD_FLINCH   -2.6
#define DED_SPD_DORMANT  -16
#define DED_SPD_DIE      -5
// Turn rate caps, rad/s: stepping round on the spot (the turn clips are built for
// exactly this rate), walking, and standing.
#define DED_TURN_SPOT    0.200
#define DED_TURN_WALK    0.050
#define DED_TURN_IDLE    0.030
// The walk: 16.41 m per cycle, 2.34 m/s at full rate.
#define DED_WALK_SLOWEST 0.60
// Blend into the walk and the turns: 1 / seconds.
#define DED_BLEND_LOOP   1.000
// Footfalls of the walk as phases, for the engine's own step sound edges.
#define DED_WALK_EDGE1   0.680
#define DED_WALK_EDGE2   0.180

// Garagon's extra moves, written by gen_gar_anim.py (garagon\anim). Do not edit: rerun the generator.
// gen_config.py puts these states into CfgMovesGaragon >> States before the beam states and adds each
// to DedDying's interpolateFrom[] (he can die out of any of them).
// Clip paths: the shared placeholder prefix, rewritten by the build like every other clip path.
#define GAR_RTM_TAILSWEEP "\uddedushka\anim\gar_tailsweep.rtm"
#define GAR_SPD_TAILSWEEP -7.5
#define GAR_RTM_BEAT "\uddedushka\anim\gar_beat.rtm"
#define GAR_SPD_BEAT -4
#define GAR_RTM_HOLDL "\uddedushka\anim\gar_beamhold_l.rtm"
#define GAR_RTM_HOLDR "\uddedushka\anim\gar_beamhold_r.rtm"
#define GAR_BLEND_AIM 0.5
#define GAR_RTM_WSTART "\uddedushka\anim\gar_walkstart.rtm"
#define GAR_SPD_WSTART -2.6
#define GAR_RTM_WSTOP "\uddedushka\anim\gar_walkstop.rtm"
#define GAR_SPD_WSTOP -4.8
#define GAR_RTM_TURNSL "\uddedushka\anim\gar_turnl.rtm"
#define GAR_SPD_TURNSL -4.4
#define GAR_RTM_TURNSR "\uddedushka\anim\gar_turnr.rtm"
#define GAR_SPD_TURNSR -4.4
// gar_acts.py: the victory roar and the closing hold; GarBeat and GarRoarEnd blend in over 1 / GAR_BLEND_ACTS s
#define GAR_BLEND_ACTS 2.0
#define GAR_RTM_ROAREND "\uddedushka\anim\gar_roarend.rtm"
#define GAR_SPD_ROAREND -5.8
#define GAR_RTM_ENDHOLD "\uddedushka\anim\gar_endhold.rtm"
#define GAR_SPD_ENDHOLD -5
#define GAR_BLEND_ENDHOLD 1.0
        // the tail sweep: an act (in from any loop, out to the idle)
        class GarTailSweep : DedAct
        {
            file = GAR_RTM_TAILSWEEP;
            speed = GAR_SPD_TAILSWEEP;
        };
        // the short roar beat (gar_acts.py): an act that may run straight on into DedBeamRise (it ends on
        // the normal carriage, where the rise starts), or back to the idle. A 0.5 s blend in, so the roar
        // lands at its timing-table seconds
        class GarBeat : DedAct
        {
            file = GAR_RTM_BEAT;
            speed = GAR_SPD_BEAT;
            interpolationSpeed = GAR_BLEND_ACTS;
            interpolateTo[] = {"DedBeamRise", DED_COST, "DedIdle", DED_COST};
        };
        // the victory roar (gar_acts.py): its own clip, face visible, arms out wide and low. It starts
        // straight out of the beam hold and the aim holds (its first pose is the fire pose) or from the
        // loops, and ends on GarEndHold's first pose: queue GarEndHold behind it for the closing hold
        class GarRoarEnd : DedAct
        {
            file = GAR_RTM_ROAREND;
            speed = GAR_SPD_ROAREND;
            interpolationSpeed = GAR_BLEND_ACTS;
            interpolateFrom[] = {"DedIdle", DED_COST_ACT, "DedWalk", DED_COST_ACT, "DedStride", DED_COST_ACT, "DedTurnL", DED_COST_ACT, "DedTurnR", DED_COST_ACT, "DedBeamHold", DED_COST, "GarBeamHoldL", DED_COST, "GarBeamHoldC", DED_COST, "GarBeamHoldR", DED_COST};
            interpolateTo[] = {"GarEndHold", DED_COST, "DedIdle", DED_COST};
        };
        // the aim holds: the breath held turned left / centre / right, loops of DedBeamHold's length. They
        // blend into one another over 1 / GAR_BLEND_AIM seconds. A script keeps one going by queuing its
        // cycles (playMove, like the walk); left alone after a cycle he falls back to DedBeamHold (centre).
        class GarBeamHoldL : DedBase
        {
            actions = "DedBeamActions";
            file = GAR_RTM_HOLDL;
            speed = DED_SPD_HOLD;
            interpolationSpeed = GAR_BLEND_AIM;
            interpolateFrom[] = {"DedBeamHold", DED_COST, "DedBeamRise", DED_COST};
            interpolateTo[] = {"GarBeamHoldC", DED_COST, "GarBeamHoldR", DED_COST, "DedBeamHold", DED_COST, "DedBeamLower", DED_COST};
        };
        class GarBeamHoldC : DedBase
        {
            actions = "DedBeamActions";
            file = DED_RTM_HOLD;
            speed = DED_SPD_HOLD;
            interpolationSpeed = GAR_BLEND_AIM;
            interpolateFrom[] = {"DedBeamHold", DED_COST, "DedBeamRise", DED_COST};
            interpolateTo[] = {"GarBeamHoldL", DED_COST, "GarBeamHoldR", DED_COST, "DedBeamHold", DED_COST, "DedBeamLower", DED_COST};
        };
        class GarBeamHoldR : DedBase
        {
            actions = "DedBeamActions";
            file = GAR_RTM_HOLDR;
            speed = DED_SPD_HOLD;
            interpolationSpeed = GAR_BLEND_AIM;
            interpolateFrom[] = {"DedBeamHold", DED_COST, "DedBeamRise", DED_COST};
            interpolateTo[] = {"GarBeamHoldL", DED_COST, "GarBeamHoldC", DED_COST, "DedBeamHold", DED_COST, "DedBeamLower", DED_COST};
        };
        // [fix round 2] the idle stance into the walk: the left foot stays planted, the right takes the
        // first step. In from the idle by a blend (the plantBlend trait keeps the planted feet put), out
        // to the walk by a connectTo edge (no blend: its last frame is the walk's first). It moves the body.
        class GarWalkStart : DedAct
        {
            file = GAR_RTM_WSTART;
            speed = GAR_SPD_WSTART;
            interpolateFrom[] = {"DedIdle", DED_COST_ACT};
            connectTo[] = {"DedStride", DED_COST, "DedWalk", DED_COST};
            interpolateTo[] = {"DedIdle", DED_COST};
            soundEdge1 = 2;
            soundEdge2 = 0.968;
        };
        // [fix round 2] the LAST walk cycle, coming to rest on the idle stance. Queue it in place of the last
        // DedStride. It is as long as a walk cycle and comes in by a short blend WITHOUT a restart, so it
        // takes over at the walk's own phase (its first part is the walk); out by connectTo (no blend).
        class GarWalkStop : DedAct
        {
            file = GAR_RTM_WSTOP;
            speed = GAR_SPD_WSTOP;
            interpolationRestart = 0;
            interpolationSpeed = 30;
            interpolateFrom[] = {"DedStride", DED_COST, "DedWalk", DED_COST};
            // out by connectTo edges too (no blend, after its last frame): into the idle, or straight on
            // into the beat (BRAIN REQUESTS 19:50). Its last frame is their first (the idle's arms differ
            // 0.16 m). A blend out let the planted feet run 0.08 m ahead and back (gate runs 21:33 to 21:45)
            interpolateTo[] = {};
            connectTo[] = {"DedIdle", DED_COST, "GarBeat", DED_COST};
            soundEdge1 = 0.483;
            soundEdge2 = 0.800;
        };
        // [fix round 2] a small turn on the spot, one cycle, from and back to the idle stance (the body
        // turns by setDir only in its window: KJ_animGarTurn)
        class GarTurnL : DedAct
        {
            file = GAR_RTM_TURNSL;
            speed = GAR_SPD_TURNSL;
            interpolateFrom[] = {"DedIdle", DED_COST, "DedTurnL", DED_COST, "DedTurnR", DED_COST};
            interpolateTo[] = {"DedIdle", DED_COST, "DedTurnL", DED_COST, "DedTurnR", DED_COST};
            soundEdge1 = 0.560;
            soundEdge2 = 0.860;
        };
        class GarTurnR : GarTurnL
        {
            file = GAR_RTM_TURNSR;
            speed = GAR_SPD_TURNSR;
            soundEdge1 = 0.860;
            soundEdge2 = 0.560;
        };
        // the closing hold (gar_acts.py): a loop of heavy breathing after the victory roar. A script
        // keeps it by queuing its cycles (playMove, one per cycle, like the aim holds); left alone after
        // a cycle he blends back to DedIdle
        class GarEndHold : DedBase
        {
            file = GAR_RTM_ENDHOLD;
            speed = GAR_SPD_ENDHOLD;
            interpolationSpeed = GAR_BLEND_ENDHOLD;
            interpolateFrom[] = {"GarRoarEnd", DED_COST, "DedIdle", DED_COST_ACT};
            interpolateTo[] = {"DedIdle", DED_COST};
        };

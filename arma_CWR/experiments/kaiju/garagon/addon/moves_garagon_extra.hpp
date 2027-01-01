// [garagon] The extra states of Garagon's moves class (CfgMovesGaragon). gen_config.py puts them
// into the shared moves_dedushka.hpp body before the beam states, and adds each one to DedDying's
// interpolateFrom[] (he can die out of it). Clip paths are written \uddedushka\anim\<file>.rtm like
// the shared ones; the build turns them into \udgaragon\anim_g\<file>.rtm.
//
// The clip generator's ded_anim_gen.hpp may define GAR_SPD_TAILSWEEP (seconds, negative) and so
// override the default below. A clip folder with its own gar_moves_extra.hpp replaces this file.
// The stand-in build (no tail clip) copies ded_stomp.rtm as gar_tailsweep.rtm (creatures.json,
// "standinClips"), so the move exists and the scripts can be tried.
#define GAR_SPD_TAILSWEEP DED_SPD_STOMP
#define GAR_RTM_TAILSWEEP "\uddedushka\anim\gar_tailsweep.rtm"

        // ---- [garagon] the tail sweep: the body twists and the short thick tail swings round
        // ---- low across one side and behind (kj\crush\tail.sqs hits what it passes)
        class GarTailSweep : DedAct
        {
            file = GAR_RTM_TAILSWEEP;
            speed = GAR_SPD_TAILSWEEP;
        };

"""Writes the roadblock-verify tri tests (verification repro for the c54 "roadblock moves with the soldier" fault).

    py -3.13 gen_rbv.py --island l80|abel [--bar FenceWood] [--arm 4.6] [--w 1920 --h 1080]

Not a shoot generator: it restages the c54 roadblock (rbstage.sqf in the mission folder, a copy of the
gen_promo.py lines) and films two 1x takes of the bar swing with the soldiers walking off, plus stills:
  rbv_side  the c54 view (behind the roadblock, 29 m out, long lens), camera held still
  rbv_top   straight down from 14 m over the roadblock (screen up = along the road), camera held still
  hinge_*   stills of the bar turned by setDir only (about the object's own origin) and by rbswing's maths
rbprobe.sqs logs the bar, the soldiers and the camera every 0.25 s during both takes (RBP| lines).
"""
import argparse
import os

HERE = os.path.dirname(os.path.abspath(__file__))

ISLANDS = {
    'l80': dict(mission='RbVerify.Lebanon80', player='[10300, 8700, 0]', center='[10400, 8307, 0]',
                mods=['--mods-dir', '.', '--mod', '@LoBo'], prestage='', extra_props=[]),
    'abel': dict(mission='RbVerify.Abel', player='[1300, 12150, 0]', center='[1004, 12150, 0]', mods=[],
                 prestage='call { createCenter west; west setFriend [east, 1]; east setFriend [west, 1]; '
                          'west setFriend [resistance, 1]; resistance setFriend [west, 1] }',
                 extra_props=['Fence', 'WireFence', 'Wire']),
}


def settle():
    return ('call { prPz = triPauseGame; prSet = triSettleScene [300, 30, 2]; prSS = triSceneStats; '
            'prPz = triUnpauseGame; logInfo format ["PROMO settle %1 %2", prSet, prSS] }')


def still(name, what):
    return ['triSimFrames 4',
            'call { logInfo format ["RBV still %1 bar %2 pos %3 asl %4 dir %5 rbP %6 arm %7", "' + name + '", '
            'typeOf rBar, getPos rBar, getPosASL rBar, getDir rBar, rbP, RB_ARM] }',
            'triScreenshot "' + name + '"']


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--island', choices=sorted(ISLANDS), required=True)
    ap.add_argument('--bar', default='FenceWood', help='abel only: the stock prop swung as the bar')
    ap.add_argument('--arm', type=float, default=4.6, help='RB_ARM (l80: 4.6 = the pre-patch shoot; abel: the stock bar)')
    ap.add_argument('--lift', choices=['true', 'false'], default='false', help='l80: RB_LIFT (true = the patch default)')
    ap.add_argument('--taa', choices=['', '0', '1'], default='', help='diagnostic: triSetLighting "taa=N" after the lighting')
    ap.add_argument('--variant', default='', help='suffix for the test file name, so queued runs do not share one')
    ap.add_argument('--w', type=int, default=1920)
    ap.add_argument('--h', type=int, default=1080)
    a = ap.parse_args()
    isl = ISLANDS[a.island]
    name = 'rbv_' + a.island + ('_' + a.variant if a.variant else '')
    L = []
    add = L.append
    add('// Roadblock verify repro (%s). Written by gen_rbv.py; edit that. --nosound.' % a.island)
    add('triSimUntil { GM_LIB_READY }')
    add('triSimUntil { alive player }')
    add('triCaptureAtPresent true')
    add('call { prLit = triSetLighting "remastered"; logInfo format ["PROMO lit %1", prLit] }')
    if a.taa:
        add('call { prTaa = triSetLighting "taa=%s"; logInfo format ["RBV taa=%s %%1", prTaa] }' % (a.taa, a.taa))
    add('call { prPin = triPinObjectDetail 1; logInfo format ["PROMO pin %1", prPin] }')
    add('call { logInfo format ["PROMO window %1", triGetWindowSize] }')
    add('player allowDammage false')
    add('player setCaptive true')
    add('enableRadio false')
    add('showCinemaBorder false')
    add('call compile preprocessFile "promo_lib.sqf"')
    add('call { player setPos %s }' % isl['player'])
    add('call { setDate [1985, 6, 21, 16, 5] }')
    add('call { 0 setOvercast 0.2; 0 setFog 0; 0 setRain 0 }')
    add('call { setViewDistance 3000 }')
    add('PC_CAM = "camera" camCreate (getPos player)')
    add('PC_CAM cameraEffect ["internal", "back"]')
    add('[] exec "promo_cam.sqs"')
    add('[] exec "civclear.sqs"')
    add('call { prStep = triSetFixedStep 0.0333333; setAccTime 1; logInfo format ["PROMO step %1", prStep] }')
    add('triSimFrames 30')
    add('call { gmTrafficTune ["maxCiv", 0]; gmTrafficTune ["maxPatrols", 0]; gmTrafficTune ["maxConvoys", 0]; '
        'gmTrafficTune ["maxParked", 0] }')
    add('call { { if ((side _x) == civilian) then { if ((vehicle _x) != _x) then { deleteVehicle (vehicle _x) }; '
        'deleteVehicle _x } } forEach (nearestObjects [%s, ["Man"], 1200]) }' % isl['center'])
    if isl['prestage']:
        add(isl['prestage'])
    if a.island == 'abel':
        add('call { RBV_BAR = "%s"; RBV_ARM = %s }' % (a.bar, a.arm))
    else:
        add('call { RBV_LIFT = %s; RBV_ARM = %s }' % (a.lift, a.arm))
    add('call compile preprocessFile "rbstage.sqf"')
    add('call { logInfo format ["RBV stage bar %1 at %2 asl %3 dir %4 rbR %5 rbP %6 arm %7 u1 %8 u0 %9", typeOf rBar, '
        'getPos rBar, getPosASL rBar, getDir rBar, rbR, rbP, RB_ARM, getPos (rU select 1), getPos (rU select 0)] }')
    add('triSimFrames 30')
    # TAKE A: the c54 view, held still
    add('call { PC_KIND = "lerp"; PC_EASE = 1; PC_ASL = false; PC_FOV0 = 0.26; PC_FOV1 = 0.26; '
        'PC_E0 = [rbR, rbA, -29, -4, 1.9] call psOffZ; PC_E1 = [rbR, rbA, -29, -4, 1.9] call psOffZ; '
        'PC_G0 = [rbR, rbA, 0, -3, 1.0] call psOffZ; PC_G1 = [rbR, rbA, 0, -3, 1.0] call psOffZ; PC_COBJ = objNull; '
        'PC_SUBJ = objNull; PC_SUBJP = []; PC_SUBJ2 = objNull; PC_SUBJP2 = []; PC_AIM = false; [] call pcHold }')
    add(settle())
    add('call { RB_DELAY = 4 + PC_HEAD; [] exec "rbopen.sqs"; ["side", 10.5] exec "rbprobe.sqs"; "rbv_side" call pcLogOn; '
        '10 call pcGo; prRec = triRecord ["rbv_side.raw", 315, 0]; logInfo format ["RBV rec side %1 at %2 cam %3 asl %4", '
        'prRec, time, getPos PC_CAM, getPosASL PC_CAM] }')
    add('triRecordState')
    add('call { PC_LOG = false }')
    add('call { logInfo format ["RBV done side %1", triRecordState] }')
    add('PC_RUN = false')
    # reset the bar and the two soldiers to their closed-roadblock places
    add('call { { kjSteerStop _x } forEach [rU select 0, rU select 1] }')
    add('triSimFrames 5')
    add('call { rBar animate ["barrieranim", 0] }')
    add('triSimFrames 90')
    add('call { rBar setDir rbH; rBar setPos rbR; [rU select 0, [rbR, rbA, 1.2, 1.5] call psOff, rbA, "UP"] call psPost; '
        '[rU select 1, [rbR, rbA, -1.4, -1.8] call psOff, rbA + 8, "UP"] call psPost }')
    # two calibration barrels off every walking line: 8 m along the road toward the camera side and 6 m to the
    # north, and 3 m the other way and 8 m to the south
    add('call { rbvB1 = ["Barrel1", [rbR, rbA, -8, 6] call psOff, 0] call psProp; rbvB2 = ["Barrel1", [rbR, rbA, 3, -8] '
        'call psOff, 0] call psProp; logInfo format ["RBV barrels %1 %2 %3 %4", typeOf rbvB1, getPos rbvB1, typeOf rbvB2, '
        'getPos rbvB2] }')
    # TAKE B: straight down from 14 m, screen up = the road heading (toward the c54 camera)
    add('call { PC_RUN = false; rbvTop = [rbR, rbA, -3, -0.5] call psOff; PC_CAM camSetPos [rbvTop select 0, '
        'rbvTop select 1, 14]; PC_CAM camSetDir rbH; PC_CAM camSetDive -89; PC_CAM camSetFov 0.7; PC_CAM camCommit 0 }')
    add('triSimFrames 10')
    add(settle())
    add('call { logInfo format ["RBV top cam %1 asl %2 dir %3 dive -89 fov 0.7", getPos PC_CAM, getPosASL PC_CAM, rbH] }')
    add('triScreenshot "top_rest"')
    add('call { RB_DELAY = 4 + PC_HEAD; [] exec "rbopen.sqs"; ["top", 10.5] exec "rbprobe.sqs"; '
        'prRec = triRecord ["rbv_top.raw", 315, 0]; logInfo format ["RBV rec top %1 at %2", prRec, time] }')
    add('triRecordState')
    add('call { logInfo format ["RBV done top %1", triRecordState] }')
    add('call { logInfo format ["RBV after top phase %1 pos %2 dir %3", rBar animationPhase "barrieranim", getPos rBar, getDir rBar] }')
    add('triScreenshot "top_open_end"')
    add('call { rBar animate ["barrieranim", 0] }')
    add('triSimFrames 90')
    L.extend(still('anim_phase0', ''))
    add('call { rBar animate ["barrieranim", 1] }')
    add('triSimFrames 90')
    L.extend(still('anim_phase1', ''))
    add('call { logInfo format ["RBV phase after animate 1: %1", rBar animationPhase "barrieranim"] }')
    add('call { rBar animate ["barrieranim", 0] }')
    add('triSimFrames 90')
    # stills: setDir alone turns the prop about its own origin (getPos); rbswing's maths turns it about rbP
    add('call { { kjSteerStop _x } forEach [rU select 0, rU select 1] }')
    add('call { rBar setDir rbH; rBar setPos rbR }')
    L.extend(still('hinge_a090_rest', ''))
    add('call { rBar setDir (rbH + 40) }')
    L.extend(still('hinge_b130_setdir_only', ''))
    add('call { rBar setDir (rbH + 80) }')
    L.extend(still('hinge_c170_setdir_only', ''))
    add('call { rBar setDir (rbH + 40); rBar setPos [(rbP select 0) - RB_ARM * (cos (rbH + 40)), (rbP select 1) + RB_ARM * '
        '(sin (rbH + 40)), 0] }')
    L.extend(still('hinge_d130_rbswing', ''))
    add('call { rBar setDir (rbH + 80); rBar setPos [(rbP select 0) - RB_ARM * (cos (rbH + 80)), (rbP select 1) + RB_ARM * '
        '(sin (rbH + 80)), 0] }')
    L.extend(still('hinge_e170_rbswing', ''))
    for cls in isl['extra_props']:
        add('call { rBar setPos [0, 0, 0]; rbvX = ["%s", rbR, rbH] call psProp }' % cls)
        add('triSimFrames 4')
        add('call { logInfo format ["RBV still %1 pos %2 dir %3", typeOf rbvX, getPos rbvX, getDir rbvX] }')
        add('triScreenshot "prop_%s_090"' % cls)
        add('call { rbvX setDir (rbH + 80) }')
        add('triSimFrames 4')
        add('call { logInfo format ["RBV still %1 pos %2 dir %3", typeOf rbvX, getPos rbvX, getDir rbvX] }')
        add('triScreenshot "prop_%s_170_setdir_only"' % cls)
        add('call { deleteVehicle rbvX }')
    add('PC_QUIT = true')
    add('call { prStep = triSetFixedStep 0 }')
    add('call { logInfo format ["RBV END"] }')
    add('triEndTest')
    with open(os.path.join(HERE, name + '.test.sqf'), 'w', newline='\n') as f:
        f.write('\n'.join(L) + '\n')
    args = ['--nosound', '--no-strict', '--width', str(a.w), '--height', str(a.h)] + isl['mods']
    toml = ['# Roadblock verify repro (%s), written by gen_rbv.py. Run through run-rbverify.ps1.' % a.island,
            'tags = ["experiment", "video", "roadblock-verify"]',
            'binary = "PoseidonGame"',
            'mission = "experiments/roadblock-verify/%s"' % isl['mission'],
            'timeout = 1800',
            'assert_timeout = 600',
            'extra_args = [%s]' % ', '.join('"%s"' % x for x in args)]
    with open(os.path.join(HERE, name + '.test.toml'), 'w', newline='\n') as f:
        f.write('\n'.join(toml) + '\n')
    print(os.path.join(HERE, name + '.test.sqf'))


if __name__ == '__main__':
    main()

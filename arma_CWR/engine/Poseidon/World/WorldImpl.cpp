#include <Poseidon/Game/Guerrilla/PortraitService.hpp>
#include <Poseidon/Game/Guerrilla/AssailantSystem.hpp>
#include <Poseidon/Core/Global.hpp>
#include <Poseidon/Input/CheatCode.hpp>
#include <Poseidon/Input/ControllerUiLayout.hpp>
#include <SDL3/SDL_scancode.h>

#include <Poseidon/Core/Application.hpp>
#include <Poseidon/Core/Config/EngineConfig.hpp>
#include <Poseidon/Core/Config/UserConfig.hpp>
#include <Poseidon/Foundation/Platform/AppConfig.hpp>
#include <Poseidon/Game/Guerrilla/GarrisonCache.hpp>
#include <Poseidon/Game/Guerrilla/GuerrillaBase.hpp>
#include <Poseidon/Game/Guerrilla/CampaignEnd.hpp>
#include <Poseidon/Game/Guerrilla/CounterAttack.hpp>
#include <Poseidon/Game/Guerrilla/LegendRegistry.hpp>
#include <Poseidon/Game/Guerrilla/Market.hpp>
#include <Poseidon/Game/Guerrilla/OccupierForces.hpp>
#include <Poseidon/Game/Guerrilla/StashRegistry.hpp>
#include <Poseidon/Game/Guerrilla/Journal.hpp>
#include <Poseidon/Game/Guerrilla/TownFlags.hpp>
#include <Poseidon/Game/Guerrilla/BaseProps.hpp>
#include <Poseidon/Game/Guerrilla/Traffic.hpp>
#include <Poseidon/Game/Guerrilla/ZoneRegistry.hpp>
#include <Poseidon/World/Simulation/FireSpreadWorld.hpp>
#include <Poseidon/IO/ParamFileExt.hpp>
#include <Poseidon/UI/UIActiveDisplay.hpp>
#include <Poseidon/UI/OptionsUICommon.hpp>
#include <Poseidon/World/World.hpp>
#include <Poseidon/World/Scene/Scene.hpp>
#include <Poseidon/Graphics/Core/Engine.hpp>
#include <Poseidon/Input/InputSubsystem.hpp>
#include <Poseidon/Graphics/Rendering/Lighting/Lights.hpp>
#include <Poseidon/Audio/Speaker.hpp>
#include <stdio.h>
#include <string.h>
#include <cmath>
#include <Poseidon/Foundation/Common/FltOpts.hpp>
#include <Poseidon/Foundation/Containers/Array.hpp>
#include <Poseidon/Foundation/Containers/RStringArray.hpp>
#include <Poseidon/Foundation/Enums/EnumNames.hpp>
#include <Poseidon/Foundation/Framework/AppFrame.hpp>
#include <Poseidon/Foundation/Framework/DebugLog.hpp>
#include <Poseidon/Foundation/Framework/Log.hpp>
#include <Poseidon/Foundation/Math/Math3D.hpp>
#include <Poseidon/Foundation/Math/Math3DP.hpp>
#include <Poseidon/Foundation/Math/MathOpt.hpp>
#include <Poseidon/Foundation/Memory/CheckMem.hpp>
#include <Poseidon/Foundation/Strings/RString.hpp>
#include <Poseidon/Foundation/Time/Time.hpp>
#include <Poseidon/Foundation/Types/LLinks.hpp>
#include <Poseidon/Foundation/Types/Memtype.h>
#include <Poseidon/Foundation/Types/Pointers.hpp>
#include <Poseidon/Foundation/platform.hpp>
#ifdef _WIN32
#include <windows.h>
#endif
#include <Poseidon/Graphics/Rendering/Primitives/ClipVert.hpp>

namespace
{
Poseidon::DisplayArcadeMap* FindEditorOwner(ControlsContainer* display)
{
    for (ControlsContainer* cur = display; cur; cur = cur->Parent())
    {
        if (auto* editor = dynamic_cast<Poseidon::DisplayArcadeMap*>(cur))
            return editor;
    }
    return nullptr;
}

Poseidon::DisplayMission* FindMissionOwner(ControlsContainer* display)
{
    for (ControlsContainer* cur = display; cur; cur = cur->Parent())
    {
        if (auto* mission = dynamic_cast<Poseidon::DisplayMission*>(cur))
            return mission;
    }
    return nullptr;
}

bool DoEditorChildControllerUiAction(ControlsContainer* display, Poseidon::ControllerUiAction action)
{
    Poseidon::ControllerEditorUiLayout layout;
    const Poseidon::ControllerUiDispatch dispatch = layout.Map(action);
    if (dispatch.kind == Poseidon::ControllerUiDispatchKind::KeyTap)
    {
        display->OnKeyDown(dispatch.key, 1, 0);
        display->OnKeyUp(dispatch.key, 1, 0);
        return true;
    }
    return false;
}
} // namespace

#include <Poseidon/World/Terrain/Landscape.hpp>
#include <Poseidon/World/Terrain/Visibility.hpp>
#include <Random/randomGen.hpp>
#include <Poseidon/World/Scene/Camera/CamEffects.hpp>
#include <Poseidon/Game/TitEffects.hpp>
#include <Poseidon/Game/Scripting/Scripts.hpp>
#include <Poseidon/UI/GameModule.hpp>
#include <Poseidon/Dev/Debug/DebugTrap.hpp>

#include <Poseidon/Dev/Diag/DiagModes.hpp>

void MemoryCleanUp();
extern bool showCinemaBorder;
extern SoundPars EnvSoundPars[];
extern SoundPars EnvSoundParsNight[];
extern char LoadFile[];
extern RString GMapOnSingleClick;
ControlsContainer* CreateWarningMessageBox(RString text);
void SetVisibility(float distance);
LSError SerializeMapInfo(ParamArchive& ar, RString name, int minVersion);

extern bool AutoTest;

namespace Poseidon
{
using namespace Dev;
} // namespace Poseidon

#include <Poseidon/Core/Progress.hpp>

#include <Poseidon/World/Entities/Vehicles/SeaGull.hpp>
#include <Poseidon/World/Scene/Camera/Camera.hpp>

#include <Poseidon/Game/Commands/GameStateExt.hpp>

#include <Poseidon/World/Entities/Weapons/Shots.hpp>
#include <Poseidon/AI/AI.hpp>
#include <Poseidon/Input/KeyLights.hpp>

#include <Poseidon/IO/Serialization/ThreadSync.hpp>

#include <Poseidon/Game/Chat.hpp>

#include <Poseidon/Network/Network.hpp>

#include <Poseidon/AI/ArcadeTemplate.hpp>
#include <Poseidon/UI/Controls/UIControls.hpp>
#include <Poseidon/UI/Map/UIMap.hpp>

#include <Poseidon/IO/Streams/QBStream.hpp>
#include <Poseidon/IO/Serialization/ParamArchive.hpp>
#include <Poseidon/World/Scene/ObjectClasses.hpp>

#include <Poseidon/World/Detection/Detector.hpp>

#include <Poseidon/UI/Locale/StringtableExt.hpp>

#include <Poseidon/Core/resincl.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace Poseidon
{
bool StartAutoTest(RString* failReason);
bool ProcessFullName(RString);
} // namespace Poseidon

namespace Poseidon
{
void SetBaseSubdirectory(RString);
void SetCampaign(RString);
void StartRandomCutscene(RString);
} // namespace Poseidon

namespace Poseidon
{

#define LOG_ADD_REMOVE_VEHICLE 0
#define PERF_SIM 0

static const int NEnvSoundPars = 6;
struct SoundPars;
} // namespace Poseidon
namespace Poseidon
{

const float PreferredGridSizeMP = 25;

bool World::IsDisplayEnabled() const
{
    if (ENGINE_CONFIG.landEditor)
    {
        return true;
    }
    if (_noDisplay)
    {
        return false;
    }
    if (_showMap && _map && !_map->IsDisplayEnabled())
    {
        return false;
    }
    if (GetGProgress().Active())
    {
        return false;
    }
    // No menu attached → display is always on (viewer / dedicated /
    // editor paths skip CreateMainOptions, so `_options == nullptr`
    // is the natural signal for "no menu in this mode").
    if (!_options)
    {
        return true;
    }
    return _options->IsDisplayEnabled();
}

bool World::IsSimulationEnabled() const
{
    if (ENGINE_CONFIG.landEditor)
    {
        return true;
    }
    if (_mode == GModeNetware)
    {
        return GetNetworkManager().GetGameState() >= NGSPlay;
    }
    else
    {
        if (_warningMessage)
        {
            return false;
        }
        if (!_enableSimulation)
        {
            return false;
        }
        if (!_simulationFocus)
        {
            return false;
        }
        // No menu (viewer / dedicated / editor) → simulation runs
        // without a pause overlay gating it.  Lets ObjectViewer's
        // animation phase keep advancing in viewer mode without
        // a special-case IsViewerMode() check here.
        if (!_options)
        {
            return true;
        }
        return _options->IsSimulationEnabled();
    }
}

bool World::HasOptions() const
{
    if (!_options)
    {
        return false;
    }
    return !_options->IsSimulationEnabled();
}

bool World::IsUIEnabled() const
{
    if (!IsSimulationEnabled())
    {
        return false;
    }
    if (!_options)
    {
        return false;
    }
    return _options->IsUIEnabled();
}

bool World::HasCompass() const
{
    return _showCompass && !_showMap;
}

bool World::HasWatch() const
{
    return _showWatch && !_showMap;
}

void World::OnChannelChanged()
{
    _channelChanged = Glob.uiTime;
}

void World::CreateMainOptions()
{
    if (!_options)
    {
        _options = CreateMainOptionsUI();
        if (GEngine)
        {
            GEngine->ReinitCounters();
        }
    }
}

void World::CreateEndOptions(int mode)
{
    if (!_options)
    {
        _options = CreateEndOptionsUI(mode);
    }
}
void World::CreateChat()
{
    if (!_chat)
    {
        InputSubsystem::Instance().ChangeGameFocus(+1);
        _chat = CreateChatUI();
    }
}
void World::CreateVoiceChat(bool pushToTalk)
{
    if (!_voiceChat)
    {
        _voiceChat = CreateVoiceChatUI(pushToTalk);
    }
}
void World::CreateMainMap()
{
    if (!_map)
    {
        _map = CreateMainMapUI();
    }
}

void World::CreateWarningMessage(RString text)
{
    if (!_warningMessage)
    {
        _warningMessage = CreateWarningMessageBox(text);
    }
}

void World::DestroyOptions(int exitCode)
{
    if (!_options)
    {
        return;
    }
    _options.Free();
    /*
        switch( exitCode )
        {
            case IDC_CANCEL:
            case IDC_MAIN_GAME:
            break;
            case IDC_MAIN_QUIT:
                Glob.exit=true;
            break;
            case IDC_OK:
                CreateMainOptions();
            break;
        }
    */
    if (exitCode == IDC_MAIN_QUIT)
    {
        Glob.exit = true;
    }

    GEngine->ReinitCounters();
}

void World::DestroyMap(int exitCode)
{
    _map.Free();
}

void World::DestroyChat(int exitCode)
{
    if (_chat)
    {
        _chat.Free();
        InputSubsystem::Instance().ChangeGameFocus(-1);
    }
}

void World::DestroyVoiceChat(int exitCode)
{
    _voiceChat.Free();
}

Transport* World::FindFreeVehicle(Person* driver) const
{
    const float maxDist = 20;
    float minDist2 = Square(maxDist);
    Transport* free = nullptr;
    int xMin, xMax, zMin, zMax;
    Vector3Val pos = driver->Position();
    ObjRadiusRectangle(xMin, xMax, zMin, zMax, pos, pos, maxDist);
    for (int x = xMin; x <= xMax; x++)
    {
        for (int z = zMin; z <= zMax; z++)
        {
            const ObjectList& list = _scene.GetLandscape()->GetObjects(z, x);
            for (int i = 0; i < list.Size(); i++)
            {
                Object* obj = list[i];
                Transport* vehicle = dyn_cast<Transport>(obj);
                if (!vehicle)
                {
                    continue;
                }
                float dist2 = vehicle->Position().Distance2(driver->Position());
                if (minDist2 > dist2)
                {
                    if (vehicle->QCanIGetInAny(driver))
                    {
                        Vector3Val relPos = driver->PositionWorldToModel(vehicle->Position());
                        //					if( relPos.Z()>0 && fabs(relPos.X())<relPos.Z() )
                        if (relPos.Z() > 0)
                        {
                            minDist2 = dist2;
                            free = vehicle;
                        }
                    }
                }
            }
        }
    }
    return free;
}

#if _ENABLE_CHEATS
bool disableAI = false;
bool disableUnitAI = false;
bool disableSimpleSim = false;
#endif

void World::PerformAI(float deltaT, float noAccDeltaT)
{
    auto& input = InputSubsystem::Instance();
#if _ENABLE_CHEATS
    if (input.GetCheat2ToDo(SDL_SCANCODE_T))
    {
        disableAI = !disableAI;
        GlobalShowMessage(500, "Group AI %s", disableAI ? "Off" : "On");
    }
    if (input.GetCheat2ToDo(SDL_SCANCODE_U))
    {
        disableUnitAI = !disableUnitAI;
        GlobalShowMessage(500, "Unit AI %s", disableUnitAI ? "Off" : "On");
    }
    if (input.GetCheat2ToDo(SDL_SCANCODE_I))
    {
        disableSimpleSim = !disableSimpleSim;
        GlobalShowMessage(500, "Simple sim %s", disableSimpleSim ? "Off" : "On");
    }
#endif
    if (deltaT > 0
#if _ENABLE_CHEATS
        && !disableAI
#endif
    )
    {
        GetRadio().Simulate(deltaT);
        if (_eastCenter)
        {
            _eastCenter->GetRadio().Simulate(deltaT);
            _eastCenter->Think();
            int i;
            for (i = 0; i < _eastCenter->NGroups(); i++)
            {
                AIGroup* grp = _eastCenter->GetGroup(i);
                if (grp)
                {
                    grp->GetRadio().Simulate(deltaT);
                }
            }
        }
        if (_westCenter)
        {
            _westCenter->GetRadio().Simulate(deltaT);
            _westCenter->Think();
            int i;
            for (i = 0; i < _westCenter->NGroups(); i++)
            {
                AIGroup* grp = _westCenter->GetGroup(i);
                if (grp)
                {
                    grp->GetRadio().Simulate(deltaT);
                }
            }
        }
        if (_guerrilaCenter)
        {
            _guerrilaCenter->GetRadio().Simulate(deltaT);
            _guerrilaCenter->Think();
            int i;
            for (i = 0; i < _guerrilaCenter->NGroups(); i++)
            {
                AIGroup* grp = _guerrilaCenter->GetGroup(i);
                if (grp)
                {
                    grp->GetRadio().Simulate(deltaT);
                }
            }
        }
        if (_civilianCenter)
        {
            _civilianCenter->GetRadio().Simulate(deltaT);
            _civilianCenter->Think();
            int i;
            for (i = 0; i < _civilianCenter->NGroups(); i++)
            {
                AIGroup* grp = _civilianCenter->GetGroup(i);
                if (grp)
                {
                    grp->GetRadio().Simulate(deltaT);
                }
            }
        }
        if (_logicCenter)
        {
            _logicCenter->Think();
        }

        if (_endMission == EMContinue)
        {
            if (input.CheatActivated() == CheatWinMission)
            {
                if (_mode != GModeNetware)
                    _endMission = EMEnd1;
                input.CheatServed();
            }
            else
#if _ENABLE_CHEATS
                if (input.GetCheat2ToDo(SDL_SCANCODE_1))
            {
                _endMission = EMEnd1;
            }
            else if (input.GetCheat2ToDo(SDL_SCANCODE_2))
            {
                _endMission = EMEnd2;
            }
            else if (input.GetCheat2ToDo(SDL_SCANCODE_3))
            {
                _endMission = EMEnd3;
            }
            else if (input.GetCheat2ToDo(SDL_SCANCODE_4))
            {
                _endMission = EMEnd4;
            }
            else if (input.GetCheat2ToDo(SDL_SCANCODE_5))
            {
                _endMission = EMEnd5;
            }
            else if (input.GetCheat2ToDo(SDL_SCANCODE_6))
            {
                _endMission = EMEnd6;
            }
            else if (input.GetCheat2ToDo(SDL_SCANCODE_0))
            {
                _endMission = EMLoser;
            }
            else
#endif
            {
                switch (_mode)
                {
                    case GModeArcade:
                    {
                        Person* veh = GetRealPlayer();
                        AIUnit* unit = veh ? veh->Brain() : nullptr;
                        if (!unit || unit->GetLifeState() == AIUnit::LSDead)
                        {
                            _endMission = EMKilled;
                            return;
                        }
                    }
                    case GModeIntro:
                    case GModeNetware:
                    {
                        int nEnd1 = 0, cEnd1 = 0;
                        int nEnd2 = 0, cEnd2 = 0;
                        int nEnd3 = 0, cEnd3 = 0;
                        int nEnd4 = 0, cEnd4 = 0;
                        int nEnd5 = 0, cEnd5 = 0;
                        int nEnd6 = 0, cEnd6 = 0;

                        for (int i = 0; i < sensorsMap.Size(); i++)
                        {
                            Entity* veh = sensorsMap[i];
                            if (!veh)
                            {
                                continue;
                            }
                            Detector* sensor = dyn_cast<Detector>(veh);
                            PoseidonAssert(sensor);
                            if (!sensor)
                            {
                                continue;
                            }
                            switch (sensor->GetAction())
                            {
                                case ASTLoose:
                                    if (sensor->IsActive())
                                    {
                                        _endMission = EMLoser;
                                        return;
                                    }
                                    break;
                                case ASTEnd1:
                                    nEnd1++;
                                    if (sensor->IsActive())
                                    {
                                        cEnd1++;
                                    }
                                    break;
                                case ASTEnd2:
                                    nEnd2++;
                                    if (sensor->IsActive())
                                    {
                                        cEnd2++;
                                    }
                                    break;
                                case ASTEnd3:
                                    nEnd3++;
                                    if (sensor->IsActive())
                                    {
                                        cEnd3++;
                                    }
                                    break;
                                case ASTEnd4:
                                    nEnd4++;
                                    if (sensor->IsActive())
                                    {
                                        cEnd4++;
                                    }
                                    break;
                                case ASTEnd5:
                                    nEnd5++;
                                    if (sensor->IsActive())
                                    {
                                        cEnd5++;
                                    }
                                    break;
                                case ASTEnd6:
                                    nEnd6++;
                                    if (sensor->IsActive())
                                    {
                                        cEnd6++;
                                    }
                                    break;
                            }
                        }
                        if (nEnd1 > 0 && cEnd1 == nEnd1)
                        {
                            _endMission = EMEnd1;
                        }
                        else if (nEnd2 > 0 && cEnd2 == nEnd2)
                        {
                            _endMission = EMEnd2;
                        }
                        else if (nEnd3 > 0 && cEnd3 == nEnd3)
                        {
                            _endMission = EMEnd3;
                        }
                        else if (nEnd4 > 0 && cEnd4 == nEnd4)
                        {
                            _endMission = EMEnd4;
                        }
                        else if (nEnd5 > 0 && cEnd5 == nEnd5)
                        {
                            _endMission = EMEnd5;
                        }
                        else if (nEnd6 > 0 && cEnd6 == nEnd6)
                        {
                            _endMission = EMEnd6;
                        }
                        else
                        {
                            _endMission = EMContinue;
                        }
                    }
                    break;
                    default:
                        Fail("Unknown mode");
                        _endMission = EMContinue;
                        break;
                }
            }
        }
    }
}

void World::SimulateVehicles(float deltaT, VehicleSimulation simul, Entity* insideVehcile)
{
    MoveOutAndDelete(_vehicles, deltaT, false);
    MoveOutAndDelete(_animals, deltaT, false);
    SimulateOnly(_vehicles, deltaT, simul, insideVehcile, SimulateVisibleNear);
    SimulateOnly(_animals, deltaT, simul, insideVehcile, SimulateVisibleNear);

    MoveOutAndDelete(_vehicles, deltaT, true);
    MoveOutAndDelete(_animals, deltaT, true);

#if PERF_SIM
#endif
}

void World::SimulateBuildings(float deltaT, VehicleSimulation simul)
{
    MoveOutAndDelete(_buildings, deltaT, false);
    SimulateOnly(_buildings, deltaT, simul, nullptr, SimulateVisibleNear);
#if PERF_SIM
#endif
    MoveOutAndDelete(_buildings, deltaT, true);
}

void World::SimulateFastVehicles(float deltaT, VehicleSimulation simul)
{
    MoveOutAndDelete(_fastVehicles, deltaT, false);
    SimulateOnly(_fastVehicles, deltaT, simul, nullptr, SimulateVisibleNear);
#if PERF_SIM
#endif
    MoveOutAndDelete(_fastVehicles, deltaT, true);
}

void World::SimulateCloudlets(float deltaT)
{
    SimulationImportance prec = SimulateVisibleFar;

    for (int i = 0; i < _cloudlets.Size();)
    {
        Entity* vehicle = _cloudlets[i];
        vehicle->Simulate(deltaT, prec);
        if (!vehicle->ToDelete())
        {
            i++;
        }
        else
        {
            _cloudlets.Delete(i);
        }
    }
}

void World::SimulateAllVehicles(float deltaT, float noAccDeltaT, Entity* cameraVehicle)
{
    float farValidFor = 1.5;
    if (Glob.time > _farImportanceDistributionTime + farValidFor)
    {
        DistributeFarImportances();
    }
    if (Glob.time > _nearImportanceDistributionTime + 1.0)
    {
        DistributeNearImportances();
    }
    SetActiveChannels();
#define MAX_SIM_STEP_VEHICLES (1.0 / 15)
#define MAX_SIM_STEP_FAST (0.001)

    for (int i = 0; i < _fastVehicles.Size(); i++)
    {
        Entity* vehicle = _fastVehicles[i];
        vehicle->StartFrame();
    }

    SimulateCloudlets(deltaT);
    float toSimVehicles = deltaT;
    float toSimFast = deltaT;
    while (toSimVehicles > MAX_SIM_STEP_VEHICLES)
    {
        SimulateVehicles(MAX_SIM_STEP_VEHICLES, &Entity::SimulateOptimized, cameraVehicle);
        toSimVehicles -= MAX_SIM_STEP_VEHICLES;
        while (toSimFast > toSimVehicles && toSimFast > MAX_SIM_STEP_FAST)
        {
            SimulateFastVehicles(MAX_SIM_STEP_FAST, &Entity::SimulateOptimized);
            toSimFast -= MAX_SIM_STEP_FAST;
        }
    }
    SimulateVehicles(toSimVehicles, &Entity::SimulateRest, cameraVehicle);
    while (toSimFast > MAX_SIM_STEP_FAST)
    {
        SimulateFastVehicles(MAX_SIM_STEP_FAST, &Entity::SimulateOptimized);
        toSimFast -= MAX_SIM_STEP_FAST;
    }
    SimulateFastVehicles(toSimFast, &Entity::SimulateRest);
    SimulateBuildings(deltaT, &Entity::SimulateOptimized);

    for (int i = 0; i < _attached.Size(); i++)
    {
        _attached[i]->UpdatePosition();
    }
}

float World::Visibility(AIUnit* from, Object* to) const
{
    EntityAI* ai = dyn_cast<EntityAI>(to);
    if (!ai)
    {
        return 1;
    }
    Person* me = from->GetPerson();
    AIUnit* aiUnit = ai->CommanderUnit();
    if (aiUnit || ai->GetType()->IsKindOf(GLOB_WORLD->Preloaded(VTypeStrategic)) ||
        ai->GetType()->IsKindOf(GLOB_WORLD->Preloaded(VTypeAllVehicles)))
    {
        if (!ai->IsInLandscape())
        {
            LOG_DEBUG(World, "Patch: vanished vehicle visibility queried ({} to {})", (const char*)me->GetDebugName(),
                      (const char*)ai->GetDebugName());
            return 1;
        }
        if (aiUnit)
        {
            AIGroup* grp = from->GetGroup();
            if (aiUnit && aiUnit->GetGroup() == grp && aiUnit->GetLifeState() == AIUnit::LSAlive)
            {
                return 1;
            }
        }

        return _sensorList->GetVisibility(me, ai);
    }
    return 1;
}

Foundation::Time World::VisibilityTime(AIUnit* from, Object* to) const
{
    EntityAI* ai = dyn_cast<EntityAI>(to);
    if (!ai)
    {
        return Glob.time;
    }
    Person* me = from->GetPerson();
    AIUnit* aiUnit = ai->CommanderUnit();
    if (aiUnit || ai->GetType()->IsKindOf(GLOB_WORLD->Preloaded(VTypeStrategic)) ||
        ai->GetType()->IsKindOf(GLOB_WORLD->Preloaded(VTypeAllVehicles)))
    {
        if (!ai->IsInLandscape())
        {
            return Glob.time;
        }
        if (aiUnit)
        {
            AIGroup* grp = from->GetGroup();
            if (aiUnit && aiUnit->GetGroup() == grp && aiUnit->GetLifeState() == AIUnit::LSAlive)
            {
                return Glob.time;
            }
        }

        return _sensorList->GetVisibilityTime(me, ai);
    }
    return Glob.time;
}

static const char* MapWaveSound(bool night, int index, float& v)
{
    if (index < 0)
    {
        return nullptr;
    }
    if (index > NEnvSoundPars - 1)
    {
        return nullptr;
    }
    if (v <= 0)
    {
        return nullptr;
    }
    // note: return string must be lowercase
    const SoundPars& pars = night ? EnvSoundParsNight[index] : EnvSoundPars[index];
    v *= pars.vol;
    return pars.name;
}

void World::PerformSound(VehicleList& list, Entity* inside, float deltaT)
{
    if (inside)
    {
        for (int i = 0; i < list.Size(); i++)
        {
            Entity* vehicle = list[i];
            vehicle->Sound(inside == vehicle, deltaT);
        }
    }
    else
    {
        for (int i = 0; i < list.Size(); i++)
        {
            Entity* vehicle = list[i];
            vehicle->Sound(false, deltaT);
        }
    }
}

void World::PerformSound(VehiclesDistributed& list, Entity* inside, float deltaT)
{
    PerformSound(list._visibleNear, inside, deltaT);
    PerformSound(list._visibleFar, inside, deltaT);
    PerformSound(list._invisibleNear, inside, deltaT);
    PerformSound(list._invisibleFar, inside, deltaT);
}

void World::PerformSound(Entity* inside, float deltaT)
{
    int i;
    if (!GSoundsys)
    {
        return;
    }
    const Camera& cam = *_scene.GetCamera();
    Vector3Val pos = cam.Position();
    int x = toIntFloor(pos.X() * InvLandGrid);
    int z = toIntFloor(pos.Z() * InvLandGrid);
    GeographyInfo geogr = GLandscape->GetGeography(x, z);
    float sy = GLandscape->SurfaceYAboveWater(pos.X(), pos.Z());
#define SHOW_ENV 0
    if (geogr.u.forestInner || geogr.u.forestOuter)
    {
        SoundEnvironment env;
        env.type = SEForest;
        env.size = 38;
        env.density = 0.5;
        GSoundsys->SetEnvironment(env);
#if SHOW_ENV
        GlobalShowMessage(100, "Forest %.1f %.1f", env.size, env.density);
#endif
    }
    else if (geogr.u.howManyHardObjects > 0)
    {
        SoundEnvironment env;
        env.type = SECity;
        env.size = (4 - geogr.u.howManyHardObjects) * 15;
        env.density = geogr.u.howManyHardObjects * (1.0f / 3);
        GSoundsys->SetEnvironment(env);
#if SHOW_ENV
        GlobalShowMessage(100, "City %.1f %.1f", env.size, env.density);
#endif
    }
    else if (sy > 170)
    {
        SoundEnvironment env;
        env.type = SEMountains;
        env.size = sy - 120;
        saturate(env.size, 50, 100);
        env.density = 0.5;
        GSoundsys->SetEnvironment(env);
#if SHOW_ENV
        GlobalShowMessage(100, "Mountains %.1f %.1f", env.size, env.density);
#endif
    }
    else
    {
        SoundEnvironment env;
        env.type = SEPlain;
        env.size = 75 - geogr.u.howManyObjects * 15;
        env.density = 0.5;
        GSoundsys->SetEnvironment(env);
#if SHOW_ENV
        GlobalShowMessage(100, "Plain %.1f %.1f", env.size, env.density);
#endif
    }

    GSoundsys->SetListener(cam.Position(), cam.Speed(), cam.Direction(), cam.DirectionUp());
    PerformSound(_vehicles, inside, deltaT);
    PerformSound(_animals, inside, deltaT);
    PerformSound(_buildings, inside, deltaT);
    PerformSound(_fastVehicles, inside, deltaT);
#if 1
    int s[5];
    float v[5];
    const Vector3& camPos = cam.Position();
    float camHeight = camPos[1] - _scene.GetLandscape()->SurfaceY(camPos[0], camPos[2]);
    float canHear = 1 - camHeight * 1.0 / 200;
    saturate(canHear, 0, 1);
    float vCoef = 0.5 * canHear;

    if (stricmp(EnvSoundPars[5].name, "SOUND\\$DEFAULT$.WSS") != 0)
    {
        s[0] = 5;
        v[0] = 2.0 * vCoef;
        s[1] = -1;
        v[1] = 0;
        s[2] = -1;
        v[2] = 0;
        s[3] = -1;
        v[3] = 0;
    }
    else
    {
        float xGrid = camPos.X() * InvLandGrid - 0.5;
        float zGrid = camPos.Z() * InvLandGrid - 0.5;
        int x = toIntFloor(xGrid);
        int z = toIntFloor(zGrid);
        float xFrac = xGrid - x;
        float zFrac = zGrid - z;
        s[0] = GLOB_LAND->GetSound(x, z);
        s[1] = GLOB_LAND->GetSound(x + 1, z);
        s[2] = GLOB_LAND->GetSound(x, z + 1);
        s[3] = GLOB_LAND->GetSound(x + 1, z + 1);
        // volume: bilinear by xFrac,zFrac
        v[0] = (1 - xFrac + 1 - zFrac) * vCoef;
        v[1] = (xFrac + 1 - zFrac) * vCoef;
        v[2] = (1 - xFrac + zFrac) * vCoef;
        v[3] = (xFrac + zFrac) * vCoef;
    }
    s[4] = -1;
    v[4] = 0;
    const float thold = 0.1;
    float rain = _scene.GetLandscape()->GetRainDensity() - thold;
    if (rain >= 0)
    {
        float coef = rain * (1 / (1 - thold));
        v[0] *= 1 - coef;
        v[1] *= 1 - coef;
        v[2] *= 1 - coef;
        v[3] *= 1 - coef;
        s[4] = 4, v[4] = coef;
    }
    // sum of all v[x] is 1
    // merge idenl sXX
    {
        for (int i = 0; i < 5; i++)
        {
            for (int j = 0; j < i; j++)
            {
                if (s[j] == s[i])
                {
                    s[j] = -1;
                    v[i] += v[j];
                }
            }
        }
    }
    const char* ss[5];
    bool night = _scene.MainLight()->NightEffect() > 0.5;
    for (i = 0; i < 5; i++)
    {
        ss[i] = MapWaveSound(night, s[i], v[i]);
    }
    GSoundScene->SetEnvSound(ss[0], v[0]);
    GSoundScene->SetEnvSound(ss[1], v[1]);
    GSoundScene->SetEnvSound(ss[2], v[2]);
    GSoundScene->SetEnvSound(ss[3], v[3]);
    GSoundScene->SetEnvSound(ss[4], v[4]);
    GSoundScene->AdvanceEnvSounds();
#endif
}

void World::UnloadSounds(VehicleList& list)
{
    for (int i = 0; i < list.Size(); i++)
    {
        list[i]->UnloadSound();
    }
}

void World::UnloadSounds(VehiclesDistributed& list)
{
    UnloadSounds(list._visibleNear);
    UnloadSounds(list._visibleFar);
    UnloadSounds(list._invisibleNear);
    UnloadSounds(list._invisibleFar);
}

void World::UnloadSounds()
{
    UnloadSounds(_vehicles);
    UnloadSounds(_buildings);
    UnloadSounds(_animals);
    UnloadSounds(_fastVehicles);
    if (GSoundScene)
        GSoundScene->Reset();
}

void World::AdjustSubdivisionGrid(float gridSize)
{
    const float invLog2 = 1 / log(2);
    float coefLog = log(LandGrid / gridSize) * invLog2;
    int coefLogInt = toInt(coefLog);
    saturate(coefLogInt, 0, 8);
    LOG_DEBUG(World, "Terrain subdivision wanted: {} ({:.3f})", coefLogInt, coefLog);
    int currentLog = TerrainRangeLog - LandRangeLog;
    int terrainChange = coefLogInt - currentLog;

    if (terrainChange > 0)
    {
        if (!GLandscape->LoadSubdivCache(coefLogInt))
        {
            GLandscape->SubdivideTerrain(terrainChange);
            GLandscape->SaveSubdivCache(coefLogInt);
        }
    }
    else if (terrainChange < 0)
    {
        GLandscape->ResampleTerrain(-terrainChange);
    }
}

void World::AdjustSubdivision(GameMode mode)
{
    DWORD tSub = GetTickCount();
    float gridSize = GScene->GetPreferredTerrainGrid();
    float viewDist = GScene->GetPreferredViewDistance();
    // MP requires all clients use the same grid size.
    if (mode == GModeNetware)
    {
        gridSize = PreferredGridSizeMP;
        viewDist = 900;
    }
    AdjustSubdivisionGrid(gridSize);
    SetVisibility(viewDist);
    LOG_DEBUG(Core, "LOAD: AdjustSubdivision {}ms (grid={} vd={})", GetTickCount() - tSub, gridSize, viewDist);
}

void World::ActivateAddons(const FindArrayRStringCI& addons)
{
    _activeAddons.Clear();
    const ParamEntry& def = Pars >> "CfgAddons" >> "PreloadAddons";
    for (int c = 0; c < def.GetEntryCount(); c++)
    {
        const ParamEntry& cc = def.GetEntry(c);
        if (!cc.IsClass())
        {
            continue;
        }
        if (!cc.FindEntry("list"))
        {
            continue;
        }
        const ParamEntry& cl = cc >> "list";
        for (int i = 0; i < cl.GetSize(); i++)
        {
            RString addon = cl[i];
            _activeAddons.Add(addon);
        }
    }
    const int fromPreload = _activeAddons.GetSize();
    for (int i = 0; i < addons.Size(); i++)
    {
        RString addon = addons[i];
        LOG_DEBUG(World, "Activating addon {}", (const char*)addon);
        _activeAddons.Add(addon);
    }
    // The single most useful line when a runtime spawn dies on "Access denied: ...
    // owner addon is not activated": it says whether the CfgAddons/PreloadAddons
    // classes a mod ships were seen at all, without needing a debug-level run.
    LOG_INFO(World, "ActivateAddons: {} active ({} from {} CfgAddons/PreloadAddons class(es), {} from the mission)",
             _activeAddons.GetSize(), fromPreload, def.GetEntryCount(), addons.Size());
    for (int i = 0; i < _activeAddons.GetSize(); i++)
    {
        LOG_DEBUG(World, "  active addon: {}", (const char*)_activeAddons.Get(i));
    }
}

void World::ActivateAddon(RString addon)
{
    // Additive counterpart of ActivateAddons (which Clear()s first): the mission
    // header has already been applied by the time content chosen in a menu needs
    // its owner activated, so re-running the whole-list form would drop the
    // mission's own addOns[]. An empty name is the base-game owner, which
    // ParamOwnerList already treats as always visible, so it carries no
    // information and is skipped rather than stored as an empty entry.
    if (addon.GetLength() == 0)
    {
        return;
    }
    LOG_DEBUG(World, "Activating addon {} (additive)", (const char*)addon);
    _activeAddons.Add(addon); // Add() lowercases and de-duplicates
}

bool World::IsAddonActive(RString addon) const
{
    // Read-only query over the same list CheckAddon consults. The empty name is
    // the base-game owner and is always visible (ParamOwnerList::operator()), so
    // it answers true without a lookup. The compare is case-insensitive so callers
    // need not pre-lowercase the way ParamOwnerList::Add does internally.
    if (addon.GetLength() == 0)
    {
        return true;
    }
    for (int i = 0; i < _activeAddons.GetSize(); i++)
    {
        if (stricmp(_activeAddons.Get(i), addon) == 0)
        {
            return true;
        }
    }
    return false;
}

bool World::CheckAddon(const ParamEntry& entry)
{
    bool visible = entry.CheckVisible(_activeAddons);
    if (visible)
    {
        return true;
    }
    RString addon = entry.GetOwner();
    if (_options && _options->DoUnregisteredAddonUsed(addon))
    {
        _activeAddons.Add(addon);
        return true;
    }
    // The per-entry visibility rejection is DEBUG-only (ParamOwnerList,
    // ParamFileCtx.cpp) - this is the point where a denial actually blocks
    // class resolution, which otherwise surfaces as a bare "could not boot"
    // under --autotest. WARN on purpose: must not trip --strict (only
    // err-level messages latch the strict abort, see ErrorCountingSink).
    LOG_WARN(World, "Access denied: {} - owner addon '{}' is not activated (missing from the mission's addOns[]?)",
             (const char*)entry.GetContext(), (const char*)addon);
    return false;
}

void World::SwitchLandscape(const char* name)
{
    DWORD t0 = GetTickCount();
    GSoundScene->Reset();
    GDebugger.NextAliveExpected(15 * 60 * 1000);
    VehicleTypes.LockAllTypes();
    GEngine->TextBank()->LockAllTextures();
    CleanUp();
    Landscape* land = _scene.GetLandscape();
    if (!land)
    {
        Fail("No landscape");
        return;
    }

    const char* lName = land->GetName();
    if (!lName || strcmpi(name, lName))
    {
        char islandName[256];
        const char* fname = strrchr(name, '\\');
        if (!fname)
        {
            fname = name;
        }
        else
        {
            fname++;
        }
        snprintf(islandName, sizeof(islandName), "%s", (const char*)fname);
        char* ext = strchr(islandName, '.');
        if (ext)
        {
            *ext = 0;
        }
        strcpy(Glob.header.worldname, islandName);

        const ParamEntry& cls = Pars >> "CfgWorlds" >> Glob.header.worldname;
        float grid = cls >> "LandGrid";
        DWORD tLoad = GetTickCount();
        land->LoadData(name, grid);
        LOG_DEBUG(Core, "LOAD: LoadData {}ms", GetTickCount() - tLoad);

        DWORD tCfg = GetTickCount();
        ParseCfgWorld();
        LOG_DEBUG(Core, "LOAD: ParseCfgWorld {}ms", GetTickCount() - tCfg);

        DWORD tInit = GetTickCount();
        InitLandscape(land);
        land->RebuildIDCache();
        LOG_DEBUG(Core, "LOAD: InitLandscape+RebuildIDCache {}ms", GetTickCount() - tInit);
    }
    else
    {
        land->ResetState();
        Reset();
        land->FlushCache();
        if (!_map)
        {
            _showMap = false;
        }
    }

    ENGINE_CONFIG.tacticalZ = 900;
    ENGINE_CONFIG.horizontZ = 900;
    ENGINE_CONFIG.objectsZ = 600;
    ENGINE_CONFIG.shadowsZ = 250;

    InputSubsystem::Instance().ResetLookAroundToggle();

    GLandscape->Simulate(0);
    GScene->ResetFog();

    DWORD tFlush = GetTickCount();
    _engine->TextBank()->FlushTextures();
    GetNetworkManager().CleanUpMemory();
    MemoryCleanUp();
    LOG_DEBUG(Core, "LOAD: SwitchLandscape total {}ms (flush {}ms)", GetTickCount() - t0, GetTickCount() - tFlush);
}

void World::AddVehicle(Entity* vehicle)
{
#if LOG_ADD_REMOVE_VEHICLE
    LOG_DEBUG(World, "World::AddVehicle {}", (const char*)vehicle->GetDebugName());
#endif
    DoAssert(vehicle->RefCounter() == 0 || _vehicles.Find(vehicle) < 0);
    _vehicles.Add(vehicle);
}
void World::RemoveVehicle(Entity* vehicle)
{
#if LOG_ADD_REMOVE_VEHICLE
    LOG_DEBUG(World, "World::RemoveVehicle {}", (const char*)vehicle->GetDebugName());
#endif
    DoAssert(_vehicles.Find(vehicle) >= 0);
    _vehicles.Remove(vehicle);
}
void World::InsertVehicle(Entity* vehicle)
{
#if LOG_ADD_REMOVE_VEHICLE
    LOG_DEBUG(World, "World::InsertVehicle {}", (const char*)vehicle->GetDebugName());
#endif
    DoAssert(vehicle->RefCounter() == 0 || _vehicles.Find(vehicle) < 0);
    _vehicles.Insert(vehicle);
}
void World::DeleteVehicle(Entity* vehicle)
{
#if LOG_ADD_REMOVE_VEHICLE
    LOG_DEBUG(World, "World::DeleteVehicle {}", (const char*)vehicle->GetDebugName());
#endif
    DoAssert(_vehicles.Find(vehicle) >= 0);
    _vehicles.Delete(vehicle);
}

void World::AddOutVehicle(Entity* vehicle)
{
#if LOG_ADD_REMOVE_VEHICLE
    LOG_DEBUG(World, "World::AddOutVehicle {}", (const char*)vehicle->GetDebugName());
#endif
    DoAssert(vehicle->RefCounter() == 0 || _outVehicles.Find(vehicle) < 0);
    _outVehicles.Add(vehicle);
}

void World::RemoveOutVehicle(Entity* vehicle)
{
#if LOG_ADD_REMOVE_VEHICLE
    LOG_DEBUG(World, "World::RemoveOutVehicle {}", (const char*)vehicle->GetDebugName());
#endif
    DoAssert(_outVehicles.Find(vehicle) >= 0);
    _outVehicles.Delete(vehicle);
}

bool World::ValidateOutVehicle(Entity* veh, bool complex) const
{
    bool ok = true;
    for (int i = 0; i < NVehicles(); i++)
    {
        Entity* v = GetVehicle(i);
        if (v == veh)
        {
            ok = false;
            RptF("Out Vehicle %s in normal list", (const char*)veh->GetDebugName());
        }
    }

    for (int zz = 0; zz < LandRange; zz++)
    {
        for (int xx = 0; xx < LandRange; xx++)
        {
            const ObjectList& list = GLandscape->GetObjects(zz, xx);
            for (int i = 0; i < list.Size(); i++)
            {
                if (list[i] == veh)
                {
                    RptF("Out Vehicle %s in landscape (%d,%d)", (const char*)veh->GetDebugName(), xx, zz);
                }
            }
        }
    }

    return ok;
}

bool World::ValidateOutVehicles(bool complex) const
{
    bool ok = true;
    for (int i = 0; i < NOutVehicles(); i++)
    {
        Entity* veh = GetOutVehicle(i);
        if (!ValidateOutVehicle(veh, complex))
        {
            ok = false;
        }
    }
    return ok;
}

bool World::CheckVehicleStructure() const
{
    bool ok = true;
    for (int i = 0; i < NVehicles(); i++)
    {
        Entity* vehicle = GetVehicle(i);
        EntityAI* veh = dyn_cast<EntityAI>(vehicle);
        AIUnit* unit = veh->CommanderUnit();
        if (unit)
        {
            if (!unit->AssertValid())
            {
                ok = false;
            }
        }
        unit = veh->PilotUnit();
        if (unit)
        {
            if (!unit->AssertValid())
            {
                ok = false;
            }
        }
        unit = veh->GunnerUnit();
        if (unit)
        {
            if (!unit->AssertValid())
            {
                ok = false;
            }
        }
    }
    for (int i = 0; i < NOutVehicles(); i++)
    {
        Entity* vehicle = GetOutVehicle(i);
        EntityAI* veh = dyn_cast<EntityAI>(vehicle);
        AIUnit* unit = veh->CommanderUnit();
        if (unit)
        {
            if (!unit->AssertValid())
            {
                ok = false;
            }
        }
        unit = veh->PilotUnit();
        if (unit)
        {
            if (!unit->AssertValid())
            {
                ok = false;
            }
        }
        unit = veh->GunnerUnit();
        if (unit)
        {
            if (!unit->AssertValid())
            {
                ok = false;
            }
        }
    }
    return ok;
}

inline bool IsPrimary(Object* vehicle)
{
    return (vehicle->GetType() == Primary || vehicle->GetType() == Network);
}

void World::ResetIDs() const
{
    Log("World::ResetIDs");
    _scene.GetLandscape()->ResetObjectIDs();
    int i;
    for (i = 0; i < NVehicles(); i++)
    {
        Entity* vehicle = GetVehicle(i);
        if (IsPrimary(vehicle))
        {
            PoseidonAssert(vehicle->ID() >= 0);
            continue;
        }
        int id = _scene.GetLandscape()->NewObjectID();
        vehicle->SetID(id);
    }
    for (i = 0; i < NAnimals(); i++)
    {
        Entity* vehicle = GetAnimal(i);
        if (IsPrimary(vehicle))
        {
            PoseidonAssert(vehicle->ID() >= 0);
            continue;
        }
        int id = _scene.GetLandscape()->NewObjectID();
        vehicle->SetID(id);
    }
    for (i = 0; i < NBuildings(); i++)
    {
        Entity* vehicle = GetBuilding(i);
        if (IsPrimary(vehicle))
        {
            PoseidonAssert(vehicle->ID() >= 0);
            continue;
        }
        int id = _scene.GetLandscape()->NewObjectID();
        vehicle->SetID(id);
    }
    for (i = 0; i < NFastVehicles(); i++)
    {
        Entity* vehicle = GetFastVehicle(i);
        if (IsPrimary(vehicle))
        {
            Fail("Fast primary vehicle");
            PoseidonAssert(vehicle->ID() >= 0);
            continue;
        }
        int id = _scene.GetLandscape()->NewObjectID();
        vehicle->SetID(id);
    }
    for (i = 0; i < NOutVehicles(); i++)
    {
        Entity* vehicle = GetOutVehicle(i);
        if (IsPrimary(vehicle))
        {
            Fail("Out primary vehicle");
            PoseidonAssert(vehicle->ID() >= 0);
            continue;
        }
        int id = _scene.GetLandscape()->NewObjectID();
        vehicle->SetID(id);
    }
}
void World::RemoveIDs() const
{
    Fail("Obsolete - do not use");
    Log("World::RemoveIDs");
    _scene.GetLandscape()->ResetObjectIDs();
    int i;
    for (i = 0; i < NVehicles(); i++)
    {
        Entity* vehicle = GetVehicle(i);
        if (IsPrimary(vehicle))
        {
            continue;
        }
        vehicle->SetID(-1);
    }
    for (i = 0; i < NAnimals(); i++)
    {
        Entity* vehicle = GetAnimal(i);
        if (IsPrimary(vehicle))
        {
            continue;
        }
        vehicle->SetID(-1);
    }
    for (i = 0; i < NBuildings(); i++)
    {
        Entity* vehicle = GetBuilding(i);
        if (IsPrimary(vehicle))
        {
            continue;
        }
        vehicle->SetID(-1);
    }
    for (i = 0; i < NOutVehicles(); i++)
    {
        Entity* vehicle = GetOutVehicle(i);
        if (IsPrimary(vehicle))
        {
            continue;
        }
        vehicle->SetID(-1);
    }
}

} // namespace Poseidon
#include <Poseidon/Core/SaveVersion.hpp>
#include <Poseidon/UI/Settings/AspectRatio.hpp>

namespace Poseidon
{
RString GetBaseDirectory();
RString GetBaseSubdirectory();
RString GetCampaignSaveDirectory(RString campaign);
bool ParseMission(bool);
void StartCampaign(RString, Display*);
void OpenEditor();
} // namespace Poseidon

LSError SerializeWorldSimulationTime(ParamArchive& ar)
{
    using namespace Poseidon;
    int simulationTimeMs = Glob.time.toInt();
    PARAM_CHECK(ar.Serialize("SimulationTimeMs", simulationTimeMs, 13, 0))
    Glob.time = Foundation::Time(simulationTimeMs);
    return LSOK;
}
namespace Poseidon
{

LSError World::Load(const char* name, int message)
{
    Fail("Text load obsolete");
    GDebugger.NextAliveExpected(15 * 60 * 1000);
    ParamArchiveLoad ar(name);
    ar.FirstPass();
    LSError err = Serialize(ar, message);
    if (err == LSOK)
    {
        ar.SecondPass();
        err = Serialize(ar, message);
    }
    if (err == LSOK)
    {
    }
    else
    {
        ErrorMessage("Cannot load '%s'. Error '%s' at '%s'.", name, ar.GetErrorName(err),
                     (const char*)ar.GetErrorContext());
    }
    return err;
}

LSError World::Save(const char* name, int message) const
{
    Fail("Text save obsolete");
    GDebugger.NextAliveExpected(15 * 60 * 1000);
    ParamArchiveSave ar(WorldSerializeVersion);
    World* w = const_cast<World*>(this);
    PARAM_CHECK(w->Serialize(ar, message))
    return ar.Save(name);
}

bool World::LoadBin(const char* name, int message)
{
    LOG_DEBUG(World, "LoadBin: Start - Total allocated: {} MB", Foundation::MemoryUsed() / (1024 * 1024));
    LSError err;
    {
        GDebugger.NextAliveExpected(15 * 60 * 1000);
        ParamArchiveLoad ar;
        bool result = ar.LoadBin(name);
        if (!result)
        {
            return false;
        }

        LOG_DEBUG(World, "Load: Total allocated after ar.LoadBin: {} MB", Foundation::MemoryUsed() / (1024 * 1024));
        ar.FirstPass();
        err = Serialize(ar, message);
        if (err == LSOK)
        {
            ar.SecondPass();
            err = Serialize(ar, message);
        }
        if (err == LSOK)
        {
        }
        else
        {
            ErrorMessage("Cannot load '%s'. Error '%s' at '%s'.", name, ar.GetErrorName(err),
                         (const char*)ar.GetErrorContext());
        }
        LOG_DEBUG(World, "Load: Total allocated after World::Serialize: {} MB",
                  Foundation::MemoryUsed() / (1024 * 1024));
    }
    LOG_DEBUG(World, "Total allocated after ~ParamArchive: {} MB", Foundation::MemoryUsed() / (1024 * 1024));
    MemoryCleanUp();
    LOG_DEBUG(World, "Total allocated after MemoryCleanUp: {} MB", Foundation::MemoryUsed() / (1024 * 1024));
    if (err == LSOK)
        AspectRatio::SetGameplayActive(true);
    return err == LSOK;
}

bool World::SaveBin(const char* name, int message) const
{
    bool ret;
    {
        GDebugger.NextAliveExpected(15 * 60 * 1000);
        ParamArchiveSave ar(WorldSerializeVersion);
        World* w = const_cast<World*>(this);
        LOG_DEBUG(World, "SaveBin: Start - Total allocated: {} MB", Foundation::MemoryUsed() / (1024 * 1024));
        if (w->Serialize(ar, message) != LSOK)
        {
            return false;
        }

        LOG_DEBUG(World, "Total allocated after World::Serialize: {} MB", Foundation::MemoryUsed() / (1024 * 1024));
        ret = ar.SaveBin(name);
        LOG_DEBUG(World, "Total allocated after ar.SaveBin: {} MB", Foundation::MemoryUsed() / (1024 * 1024));
    }

    LOG_DEBUG(World, "Total allocated after ~ParamArchive: {} MB", Foundation::MemoryUsed() / (1024 * 1024));
    MemoryCleanUp();
    LOG_DEBUG(World, "Total allocated after MemoryCleanUp: {} MB", Foundation::MemoryUsed() / (1024 * 1024));
    return ret;
}

LSError World::SerializeVehicles(ParamArchive& ar)
{
    // Note: PARAM_CHECK(ar.Serialize("Cloudlets", _cloudlets, 1))
    PARAM_CHECK(ar.Serialize("FastVehicles", _fastVehicles, 1))
    PARAM_CHECK(ar.Serialize("Vehicles", _vehicles, 1))
    PARAM_CHECK(ar.Serialize("Animals", _animals, 1))
    PARAM_CHECK(ar.Serialize("Buildings", _buildings, 1))
    PARAM_CHECK(ar.Serialize("OutVehicles", _outVehicles, 1))
    if (ar.IsLoading())
    {
        for (int i = 0; i < _outVehicles.Size(); i++)
        {
            Entity* veh = _outVehicles[i];
            if (!veh)
            {
                // a class the loaded package does not carry (see
                // VehicleList::Serialize); the hole stays until the second
                // pass has re-read the list by index
                continue;
            }
            veh->SetMoveOutFlag();
        }
        if (ar.GetPass() == ParamArchive::PassSecond)
        {
            int dropped = 0;
            for (int i = _outVehicles.Size() - 1; i >= 0; i--)
            {
                if (!_outVehicles[i])
                {
                    _outVehicles.Delete(i);
                    dropped++;
                }
            }
            if (dropped > 0)
            {
                LOG_WARN(World,
                         "Savegame: {} moved-out vehicle(s) name a class the loaded data package does not carry (a "
                         "mod no longer mounted?) - dropped from the restored world",
                         dropped);
            }
        }
    }
    PARAM_CHECK(ar.Serialize("NearImportance", _nearImportanceDistributionTime, 1))
    PARAM_CHECK(ar.Serialize("FarImportance", _farImportanceDistributionTime, 1))
    return LSOK;
}

template <>
const ::Poseidon::Foundation::EnumName* ::Poseidon::Foundation::GetEnumNames(GameMode dummy)
{
    static const ::Poseidon::Foundation::EnumName GameModeNames[] = {
        ::Poseidon::Foundation::EnumName(GModeNetware, "NETWARE"),
        ::Poseidon::Foundation::EnumName(GModeArcade, "ARCADE"),
        ::Poseidon::Foundation::EnumName(GModeIntro, "INTRO"),
        ::Poseidon::Foundation::EnumName(GModeArcade, "NORMAL"),
        ::Poseidon::Foundation::EnumName(GModeArcade, "TRAINING"),
        ::Poseidon::Foundation::EnumName()};
    return GameModeNames;
}

bool ProcessTemplateName(RString name);
bool ProcessFullName(RString name);
void StartIntro();
void StartMission();
} // namespace Poseidon
namespace Poseidon
{
// Rebuild the player's body on the AIUnit the save restored for it, when the
// body itself did not come back (issue #48 / #56 task 5: a mod-owned class
// saved with the mod mounted, loaded without it - VehicleList::Serialize
// dropped the null slot with a WARN). The unit keeps its id, group, leader
// status and waypoints; only the body is new. The substitute is the template's
// AUTHORED player class, the same answer ResolvePlayerBodyClass gives a pick
// the package cannot field (the picked class stays in the GGameState bank, so
// re-mounting the mod brings the body back on the next new game). Gated by the
// plan-15 Spawnable probe, because a class whose config is present but whose
// .p3d the package never ships crashes in Man::Init. Returns null, with the
// reason logged, when nothing can be built.
static Person* RebuildPlayerBodyAfterLoad(World* world, AIUnit* unit, Vector3Par savedPos, const RString& savedType)
{
    AIGroup* grp = unit->GetGroup();
    AICenter* center = grp ? grp->GetCenter() : nullptr;
    if (!center)
    {
        LOG_WARN(World, "Savegame: the player's unit (body '{}') came back with no group - the player cannot be rebuilt",
                 (const char*)savedType);
        return nullptr;
    }
    ArcadeUnitInfo* authored = CurrentTemplate.FindPlayer();
    RString cls = authored ? authored->vehicle : RString();
    Guerrilla::ParsClassProbe probe;
    if (cls.GetLength() == 0 || !probe.Spawnable(cls))
    {
        LOG_WARN(World,
                 "Savegame: player body '{}' is not in the loaded data package and the template's authored player "
                 "class '{}' cannot be fielded either - the player cannot be rebuilt",
                 (const char*)savedType, (const char*)cls);
        return nullptr;
    }
    Ref<EntityAI> veh = NewVehicle(cls);
    Person* person = dyn_cast<Person>(veh.GetRef());
    if (!person)
    {
        LOG_WARN(World, "Savegame: authored player class '{}' is not a person - the player cannot be rebuilt",
                 (const char*)cls);
        return nullptr;
    }
    // the same placement CreateUnit (createUnit) uses
    Vector3 normal, pos = savedPos;
    if (AIUnit::FindFreePosition(pos, normal, true, veh))
    {
        float dx, dz;
        pos[1] = GLOB_LAND->RoadSurfaceYAboveWater(pos[0], pos[2], &dx, &dz);
    }
    Matrix3 dir;
    Matrix4 transform;
    transform.SetPosition(pos);
    dir.SetUpAndDirection(VUp, VForward);
    transform.SetOrientation(dir);
    veh->PlaceOnSurface(transform);
    veh->SetTransform(transform);
    veh->Init(transform);
    veh->SetTargetSide(center->GetSide());
    world->AddVehicle(veh);
    // free soldier needs its own sensor
    world->AddSensor(person);
    // Rebind: the body's own fresh brain (Soldier's ctor made one) is
    // released, the restored unit takes the body - the idiom
    // AIUnit::TransferMsg uses when a remote unit's person changes.
    person->SetBrain(unit);
    unit->SetPerson(person);
    unit->SetVehicleIn(nullptr);
    // the identity lived on the person, which is gone: draw a fresh one
    unit->Load(center->NextSoldierIdentity(person->IsWoman()));
    LOG_WARN(World,
             "Savegame: player body '{}' is not in the loaded data package (a mod no longer mounted?) - rebuilt as "
             "the template's authored player class '{}' at [{:.0f}, {:.0f}] with that class's default kit",
             (const char*)savedType, (const char*)cls, pos.X(), pos.Z());
    return person;
}

// The script globals that hold the player body (their names, ';'-joined),
// written into the save beside playerOnUnit: a load that rebuilds the body
// (RebuildPlayerBodyAfterLoad) repoints exactly these to the new one.
static RString PlayerHandleVarNames(Object* body)
{
    RString names;
    if (!body)
    {
        return names;
    }
    const GameValue probe = GameValueExt(body);
    GGameState.GetVariables().ForEachF([&](const GameVariable& var, const VarBankType*) {
        const GameData* data = var._value.GetData();
        if (var._name.GetLength() > 0 && data && data->GetType() == GameObject && data->IsEqualTo(probe.GetData()))
        {
            names = names.GetLength() > 0 ? names + ";" + var._name : var._name;
        }
        return false;
    });
    return names;
}

// After a rebuild, the script globals that held the old body read objNull
// (its ref did not resolve). Saved scripts resume their saved text, so a
// campaign.sqs older than its own rebind (5c7a771) would keep the dead handle:
// the engine repoints them here. The names come from the save (savedNames);
// a save older than that key falls back to the campaign's two handles, aP and
// gmPlayer. Only a global that still reads objNull is touched.
static void RepointPlayerHandlesAfterLoad(const RString& savedNames, Person* body)
{
    AutoArray<RString> names;
    const char* fromSave = savedNames;
    while (fromSave && *fromSave)
    {
        const char* end = strchr(fromSave, ';');
        const int len = end ? (int)(end - fromSave) : (int)strlen(fromSave);
        if (len > 0)
        {
            names.Add(RString(fromSave, len));
        }
        fromSave = end ? end + 1 : nullptr;
    }
    if (names.Size() == 0)
    {
        names.Add("aP");
        names.Add("gmPlayer");
    }
    const GameValue nullProbe = GameValueExt((Object*)nullptr);
    const GameValue bodyValue = GameValueExt((Object*)body);
    RString done;
    for (int i = 0; i < names.Size(); i++)
    {
        GameVariable& var = GGameState.GetVariables().Set(names[i]);
        if (VarBankType::IsNull(var) || var._readOnly)
        {
            continue;
        }
        const GameData* data = var._value.GetData();
        if (!data || data->GetType() != GameObject || !data->IsEqualTo(nullProbe.GetData()))
        {
            continue;
        }
        var._value = bodyValue;
        done = done.GetLength() > 0 ? done + ", " + names[i] : names[i];
    }
    if (done.GetLength() > 0)
    {
        LOG_INFO(World, "Savegame: script handle(s) {} repointed from the dropped player body to the rebuilt one{}",
                 (const char*)done, savedNames.GetLength() > 0 ? "" : " (a save older than playerOnVars: aP, gmPlayer)");
    }
}

// After the second load pass, once every ref has resolved: the AI side's
// leftovers of vehicles VehicleList::Serialize dropped (their class is unknown
// to the loaded package) are repaired so the first AI think never dereferences
// a null person or a null target type. Every AIUnit whose person did not
// deserialise is either given a new body (the player) or removed from its
// group with a WARN; every group target record whose type did not resolve is
// dropped (the centers' own AITargetLists are compacted in AICenter::Serialize,
// which has to rebuild the strategic map from them right there). Removal
// follows the DeleteVehicle (deleteVehicle) idiom, ordered so the
// leader-selection UnitRemoved triggers only ever walks units that still have
// a body: plain members first, subgroup leaders next, the group leader last.
static void RepairUnitsWithoutBodyAfterLoad(World* world, AIUnit* playerUnit, Vector3Par playerPos,
                                            const RString& playerType, const RString& playerVars)
{
    if (!world->PlayerOn() && playerUnit && !playerUnit->GetPerson())
    {
        Person* person = RebuildPlayerBodyAfterLoad(world, playerUnit, playerPos, playerType);
        if (person)
        {
            world->SwitchCameraTo(person, CamInternal);
            world->SetPlayerManual(true);
            world->SwitchPlayerTo(person);
            world->SetRealPlayer(person);
            RepointPlayerHandlesAfterLoad(playerVars, person);
        }
    }

    static const TargetSide sides[] = {TWest, TEast, TGuerrila, TCivilian, TLogic};
    for (TargetSide side : sides)
    {
        AICenter* center = world->GetCenter(side);
        if (!center)
        {
            continue;
        }
        for (int g = 0; g < center->NGroups(); g++)
        {
            AIGroup* grp = center->GetGroup(g);
            if (!grp)
            {
                continue;
            }
            grp->DropTargetsWithoutType();
            // collect first: removal mutates the subgroup arrays
            RefArray<AIUnit> members, subLeaders, groupLeader;
            for (int s = 0; s < grp->NSubgroups(); s++)
            {
                AISubgroup* subgrp = grp->GetSubgroup(s);
                if (!subgrp)
                {
                    continue;
                }
                for (int u = 0; u < subgrp->NUnits(); u++)
                {
                    AIUnit* unit = subgrp->GetUnit(u);
                    if (!unit || unit->GetPerson())
                    {
                        continue;
                    }
                    if (unit == grp->Leader())
                    {
                        groupLeader.Add(unit);
                    }
                    else if (unit == subgrp->Leader())
                    {
                        subLeaders.Add(unit);
                    }
                    else
                    {
                        members.Add(unit);
                    }
                }
            }
            const RefArray<AIUnit>* ordered[] = {&members, &subLeaders, &groupLeader};
            for (const RefArray<AIUnit>* list : ordered)
            {
                for (int i = 0; i < list->Size(); i++)
                {
                    AIUnit* unit = (*list)[i];
                    Ref<AISubgroup> subgrp = unit->GetSubgroup();
                    LOG_WARN(World,
                             "Savegame: unit {} (id {}) of group {} has no body - its class is not in the loaded "
                             "data package (a mod no longer mounted?) - removed from the restored world",
                             (const char*)unit->GetDebugName(), unit->ID(), (const char*)grp->GetDebugName());
                    // UnitRemoved re-selects the group and subgroup leaders itself
                    unit->ForceRemoveFromGroup();
                    if (subgrp && subgrp->NUnits() == 0 && subgrp != grp->MainSubgroup())
                    {
                        subgrp->RemoveFromGroup();
                    }
                }
            }
        }
    }
}

namespace
{
// (UD fire lane, physics step 15) The fire's image in a save: its length and
// its bytes as 32-bit words (an int array keeps every byte exactly), read at
// the first pass and handed to the fire at the second.
std::vector<unsigned char> GFireLoadImage;
class FireSpreadArchive : public SerializeClass
{
  public:
    LSError Serialize(ParamArchive& ar) override
    {
        if (ar.IsSaving())
        {
            std::vector<unsigned char> img;
            firespread::SaveState(img);
            int bytes = static_cast<int>(img.size());
            AutoArray<int> words;
            words.Resize((bytes + 3) / 4);
            for (int i = 0; i < words.Size(); ++i)
            {
                std::uint32_t w = 0;
                std::memcpy(&w, img.data() + 4 * i, std::min<std::size_t>(4, img.size() - 4 * i));
                words[i] = static_cast<int>(w);
            }
            PARAM_CHECK(ar.Serialize("bytes", bytes, 1))
            PARAM_CHECK(ar.SerializeArray("data", words, 1))
            return LSOK;
        }
        if (ar.GetPass() == ParamArchive::PassFirst)
        {
            int bytes = 0;
            AutoArray<int> words;
            PARAM_CHECK(ar.Serialize("bytes", bytes, 1))
            PARAM_CHECK(ar.SerializeArray("data", words, 1))
            GFireLoadImage.clear();
            if (bytes > 0 && words.Size() * 4 >= bytes)
            {
                GFireLoadImage.resize(static_cast<std::size_t>(bytes));
                for (int i = 0; i < words.Size(); ++i)
                {
                    const std::uint32_t w = static_cast<std::uint32_t>(words[i]);
                    std::memcpy(GFireLoadImage.data() + 4 * i, &w,
                                std::min<std::size_t>(4, GFireLoadImage.size() - 4 * i));
                }
            }
            return LSOK;
        }
        if (!GFireLoadImage.empty())
            firespread::LoadState(GFireLoadImage.data(), GFireLoadImage.size());
        GFireLoadImage.clear();
        GFireLoadImage.shrink_to_fit();
        return LSOK;
    }
};
} // namespace

LSError World::Serialize(ParamArchive& ar, int message)
{
    // The addon list read back on the first load pass, kept alive for the
    // ParseMission call much further down - see the re-activation there for why
    // restoring it once is not enough.
    FindArrayRStringCI savedAddons;

    if (ar.IsSaving())
    {
        ProgressReset();
        ProgressClear(false);
        ProgressStart(LocalizeString(message));
        PARAM_CHECK(ar.Serialize("CurrentCampaign", CurrentCampaign, 1, ""))
    }
    else if (ar.GetPass() == ParamArchive::PassFirst)
    {
        RString campaign;
        PARAM_CHECK(ar.Serialize("CurrentCampaign", campaign, 1, ""))
        SetCampaign(campaign);
    }

    PARAM_CHECK(ar.Serialize("CurrentBattle", CurrentBattle, 1, ""))
    PARAM_CHECK(ar.Serialize("CurrentMission", CurrentMission, 1, ""))

    PARAM_CHECK(ar.SerializeEnum("mode", _mode, 1))
    PARAM_CHECK(ar.SerializeEnum("endMission", _endMission, 1, (EndMode)EMContinue))

    PARAM_CHECK(ar.Serialize("cadetMode", USER_CONFIG.easyMode, 1, false))

    PARAM_CHECK(ar.Serialize("nextMagazineID", _nextMagazineID, 1, 0))

    PARAM_CHECK(ar.Serialize("enableRadio", _enableRadio, 1, true))
    PARAM_CHECK(ar.Serialize("Radio", *_radio, 1))
    //	PARAM_CHECK(ar.Serialize("Map", *_map, 11))
    PARAM_CHECK(SerializeMapInfo(ar, "Map", 11))

    Landscape* land = _scene.GetLandscape();
    if (ar.IsSaving())
    {
        ResetIDs();
        land->RebuildIDCache();

        RString worldName = land->GetName();
        PARAM_CHECK(ar.Serialize("worldName", worldName, 1))

        AutoArray<RString> addons;
        for (int i = 0; i < _activeAddons.GetSize(); i++)
        {
            addons.Add(_activeAddons.Get(i));
        }
        PARAM_CHECK(ar.SerializeArray("addons", addons, 1))
    }
    else if (ar.GetPass() == ParamArchive::PassFirst)
    {
        VehicleTypes.LockAllTypes();
        GEngine->TextBank()->LockAllTextures();

        Clear();
        CurrentTemplate.Clear();

        RString worldName;
        PARAM_CHECK(ar.Serialize("worldName", worldName, 1))
        SwitchLandscape(worldName);
        AdjustSubdivision(GModeArcade);

        ProgressReset();
        ProgressStart(LocalizeString(message));
        PARAM_CHECK(ar.SerializeArray("addons", savedAddons, 1))
        ActivateAddons(savedAddons);
    }
    DWORD tLand = GetTickCount();
    PARAM_CHECK(ar.Serialize("Landscape", *land, 1))
    LOG_DEBUG(Core, "LOAD: Serialize Landscape {}ms", GetTickCount() - tLand);

    DWORD tVeh = GetTickCount();
    PARAM_CHECK(SerializeVehicles(ar))
    LOG_DEBUG(Core, "LOAD: SerializeVehicles {}ms", GetTickCount() - tVeh);
    PARAM_CHECK(ar.Serialize("SensorList", _sensorList, 1))
    // A save written without a SensorList subclass deserializes the SRef as null
    // (ParamArchive::Serialize sets value = nullptr when the named entry is absent). The
    // world invariant is "always has a (possibly empty) sensor list" — World::Simulate
    // dereferences GetSensorList() unconditionally, so a null here is a latent crash
    // (SensorList::CheckPos, this = null). Restore an empty list on the final load pass:
    // doing it earlier would leave _sensorList non-null while the entry is still absent,
    // which trips the second-pass serialize's OpenSubclass into LSNoEntry.
    if (!ar.IsSaving() && ar.GetPass() == ParamArchive::PassSecond && !_sensorList)
    {
        _sensorList = new SensorList;
    }
    PARAM_CHECK(ar.Serialize("Clock", Glob.clock, 1))
    PARAM_CHECK(SerializeWorldSimulationTime(ar))
    PARAM_CHECK(ar.Serialize("GameState", GGameState, 1))

    // (UD fire lane, physics step 15) The spreading fire's state, as one
    // binary image (World/Simulation/FireSave.hpp) packed into an int array.
    // Written only with the lane on and a fire to keep, so every other save
    // is byte for byte as before; a save without the block loads with no
    // fire (LoadBegin). Read at the second pass, when the vehicles' ids of
    // this save resolve.
    if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassFirst)
    {
        firespread::LoadBegin();
    }
    if (ar.IsSaving() ? firespread::SaveWanted() : ar.IsSubclass("FireSpread"))
    {
        FireSpreadArchive fire;
        PARAM_CHECK(ar.Serialize("FireSpread", fire, 14))
    }

    // Guerrilla zone registry: dynamic zone state, matched to the mission
    // config by zone name during load.  The entry is absent both in saves
    // written before the registry existed (same WorldSerializeVersion) and
    // in non-guerrilla missions, so a missing subclass must not fail the
    // load - hence the IsSubclass gate instead of a bare Serialize.
    if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassFirst)
    {
        Guerrilla::ZoneRegistry::Instance().Clear();
    }
    if (ar.IsSaving() ? Guerrilla::ZoneRegistry::Instance().IsActive() : ar.IsSubclass("GuerrillaZones"))
    {
        PARAM_CHECK(ar.Serialize("GuerrillaZones", Guerrilla::ZoneRegistry::Instance(), 14))
    }

    if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassFirst)
    {
        Guerrilla::AssailantSystem::Instance().Clear();
    }
    if (ar.IsSaving() ? Guerrilla::AssailantSystem::Instance().IsActive() : ar.IsSubclass("GuerrillaAssailants"))
    {
        PARAM_CHECK(ar.Serialize("GuerrillaAssailants", Guerrilla::AssailantSystem::Instance(), 14))
    }

    // Guerrilla garrison cache: spawned-zone bookkeeping (group refs by
    // name-matched zone).  Same missing-subclass tolerance as above; the
    // garrison units themselves ride the world's vehicle serializer.
    if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassFirst)
    {
        Guerrilla::GarrisonCache::Instance().Clear();
    }
    if (ar.IsSaving() ? Guerrilla::GarrisonCache::Instance().IsActive() : ar.IsSubclass("GuerrillaGarrisons"))
    {
        PARAM_CHECK(ar.Serialize("GuerrillaGarrisons", Guerrilla::GarrisonCache::Instance(), 14))
    }

    // Guerrilla town flags: flagpole placement + pole refs (by name-matched
    // zone).  Same missing-subclass tolerance as above; the FlagCarrier
    // objects themselves ride the world's building serializer.
    if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassFirst)
    {
        Guerrilla::TownFlags::Instance().Clear();
    }
    if (ar.IsSaving() ? Guerrilla::TownFlags::Instance().IsActive() : ar.IsSubclass("GuerrillaFlags"))
    {
        PARAM_CHECK(ar.Serialize("GuerrillaFlags", Guerrilla::TownFlags::Instance(), 14))
    }

    // Generated-base props (OCCUPIER-FORCES.md 5.7 step 2): the planned
    // layout rows and their prop refs.  Same missing-subclass tolerance; the
    // props themselves ride the world's building serializer, so a load
    // re-binds them and never creates a second set.
    if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassFirst)
    {
        Guerrilla::BaseProps::Instance().Clear();
    }
    if (ar.IsSaving() ? Guerrilla::BaseProps::Instance().IsActive() : ar.IsSubclass("GuerrillaBaseProps"))
    {
        PARAM_CHECK(ar.Serialize("GuerrillaBaseProps", Guerrilla::BaseProps::Instance(), 14))
    }

    // Guerrilla ambient road traffic: live rows (hull/group refs + zone
    // names), released hulls, fleeing drivers, handlers.  Same
    // missing-subclass tolerance as above; the hulls and crews ride the
    // world's vehicle serializer.
    if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassFirst)
    {
        Guerrilla::Traffic::Instance().Clear();
    }
    if (ar.IsSaving() ? Guerrilla::Traffic::Instance().IsActive() : ar.IsSubclass("GuerrillaTraffic"))
    {
        PARAM_CHECK(ar.Serialize("GuerrillaTraffic", Guerrilla::Traffic::Instance(), 14))
    }

    // Guerrilla arms stashes: keep-when-empty holder tracking.  Same
    // missing-subclass tolerance as above; the WeaponHolder objects (and
    // their keepWhenEmpty flag) ride the world's building serializer.
    // Save-gated on the registry being NON-EMPTY, not on the ZoneRegistry
    // being active: stashes are usable from ordinary missions too.
    if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassFirst)
    {
        Guerrilla::StashRegistry::Instance().Clear();
    }
    if (ar.IsSaving() ? Guerrilla::StashRegistry::Instance().Count() > 0 : ar.IsSubclass("GuerrillaStashes"))
    {
        PARAM_CHECK(ar.Serialize("GuerrillaStashes", Guerrilla::StashRegistry::Instance(), 14))
    }

    // Guerrilla field journal: diary entries, objectives and status lines
    // behind the map's Notes / Plan pages.  Plain values; same
    // missing-subclass tolerance as above (saves written before the journal
    // existed load clean).  Save-gated on NON-EMPTY like the stashes.
    if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassFirst)
    {
        Guerrilla::Journal::Instance().Clear();
    }
    if (ar.IsSaving() ? !Guerrilla::Journal::Instance().IsEmpty() : ar.IsSubclass("GuerrillaJournal"))
    {
        PARAM_CHECK(ar.Serialize("GuerrillaJournal", Guerrilla::Journal::Instance(), 14))
    }

    // Guerrilla headquarters: election state (zone, spots, building/cache
    // refs) + garage rows.  Same missing-subclass tolerance as above; the
    // cache holder and the garaged hulls ride the world's building/vehicle
    // serializers.  Save-gated like the registry (the block also carries
    // the one-shot start-town election flag, so an unestablished campaign
    // must not re-elect after a load).
    if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassFirst)
    {
        Guerrilla::GuerrillaBase::Instance().Clear();
    }
    if (ar.IsSaving() ? Guerrilla::GuerrillaBase::Instance().IsActive() : ar.IsSubclass("GuerrillaBase"))
    {
        PARAM_CHECK(ar.Serialize("GuerrillaBase", Guerrilla::GuerrillaBase::Instance(), 14))
    }

    // Guerrilla dealer market: the seeded city assignment (rows by zone
    // name + NPC refs, the draw seed).  Same tolerance; the dealer NPCs ride
    // the world's vehicle serializer.  Save-gated on the class being
    // configured (the block carries the draw seed: an unassigned market
    // re-draws on its first tick, an assigned one keeps its towns).
    if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassFirst)
    {
        Guerrilla::Market::Instance().Clear();
    }
    if (ar.IsSaving() ? Guerrilla::Market::Instance().IsConfigured() : ar.IsSubclass("GuerrillaMarket"))
    {
        PARAM_CHECK(ar.Serialize("GuerrillaMarket", Guerrilla::Market::Instance(), 14))
    }

    // Guerrilla campaign Legends: stable character ids, earned five-slot names,
    // appearances, generated history and (Change 3) the three enemy commanders.
    // UNLIKE GuerrillaJournal / GuerrillaStashes above, this block's ABSENCE is
    // the old-save discriminator, so it must never be gated on row emptiness: an
    // empty AutoArray writes no subclass and a seeded campaign that has not met
    // a companion yet would then be mistaken for a pre-Legend save.  The gate is
    // HasState() (the serialized _seeded flag), NOT IsSeeded(): a campaign
    // derived from a pre-Legend save has no seed but still holds rows and deeds
    // worth saving, and gating on the seed would re-derive it on every load.
    // GGameState is serialized earlier in this same pass, so on PassSecond
    // GM_COMP_NAMES/XP/RANK/ALIVE are fully restored and GM_COMP_OBJ's handles
    // are already resolved - which is what makes DeriveFromExistingSave possible.
    if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassFirst)
    {
        Guerrilla::LegendRegistry::Instance().Clear();
    }
    if (ar.IsSaving() ? Guerrilla::LegendRegistry::Instance().HasState() : ar.IsSubclass("GuerrillaLegends"))
    {
        PARAM_CHECK(ar.Serialize("GuerrillaLegends", Guerrilla::LegendRegistry::Instance(), 14))
    }
    else if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassSecond)
    {
        Guerrilla::LegendRegistry::Instance().DeriveFromExistingSave();
    }

    // Guerrilla campaign end (issue #79 B3): the roster of enemy military
    // zones fixed at campaign start, the win latch and a pending end clock.
    // Save-gated on the roster being taken; a save without the block (written
    // before the service existed, or before the first active tick) loads
    // clean and the roster is taken from the authored zone owners on the
    // next tick.
    if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassFirst)
    {
        Guerrilla::CampaignEnd::Instance().Clear();
    }
    if (ar.IsSaving() ? Guerrilla::CampaignEnd::Instance().HasState() : ar.IsSubclass("GuerrillaCampaignEnd"))
    {
        PARAM_CHECK(ar.Serialize("GuerrillaCampaignEnd", Guerrilla::CampaignEnd::Instance(), 14))
    }
    else if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassSecond)
    {
        // no block: only the tuning is missing, read it from the mission
        // config the first pass reparsed
        Guerrilla::CampaignEnd::Instance().InitMission();
    }

    // Guerrilla occupier counter-attacks (issue #79): pending and running
    // retake forces (target and source by zone name, phase, clocks, the
    // roll seed, a live squad's group ref).  Save-gated on a record
    // existing; the live squad's bodies ride the world's vehicle
    // serializer and its group ref resolves on the second pass.  Without
    // the block only the tuning is read back from the mission config.
    if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassFirst)
    {
        Guerrilla::CounterAttack::Instance().Clear();
    }
    if (ar.IsSaving() ? Guerrilla::CounterAttack::Instance().HasState() : ar.IsSubclass("GuerrillaCounterAttack"))
    {
        PARAM_CHECK(ar.Serialize("GuerrillaCounterAttack", Guerrilla::CounterAttack::Instance(), 14))
    }
    else if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassSecond)
    {
        Guerrilla::CounterAttack::Instance().InitMission();
    }

    // Guerrilla occupier forces pool (OCCUPIER-FORCES.md section 11): the
    // pool, its sizing (roster, K towns, R, G), the band, control, wave
    // state and the director's saved clocks.  Save-gated on HasState() (the
    // service was sized, or a block was loaded).  A save without the block
    // loaded with occupierForces = 1 is a campaign started before the
    // service (D20): the pool is derived from the zone state, which the
    // GuerrillaZones block above restored on this same second pass.
    if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassFirst)
    {
        Guerrilla::OccupierForces::Instance().Clear();
    }
    if (ar.IsSaving() ? Guerrilla::OccupierForces::Instance().HasState() : ar.IsSubclass("GuerrillaOccupierForces"))
    {
        PARAM_CHECK(ar.Serialize("GuerrillaOccupierForces", Guerrilla::OccupierForces::Instance(), 14))
    }
    else if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassSecond)
    {
        Guerrilla::OccupierForces::Instance().InitMission();
        Guerrilla::OccupierForces::Instance().DeriveFromExistingSave(Guerrilla::ZoneRegistry::Instance());
    }

    PARAM_CHECK(ar.Serialize("actualOvercast", _actualOvercast, 1))
    PARAM_CHECK(ar.Serialize("wantedOvercast", _wantedOvercast, 1))
    PARAM_CHECK(ar.Serialize("actualFog", _actualFog, 1))
    PARAM_CHECK(ar.Serialize("wantedFog", _wantedFog, 1))
    PARAM_CHECK(ar.Serialize("speedOvercast", _speedOvercast, 1))
    PARAM_CHECK(ar.Serialize("weatherTime", _weatherTime, 1))
    PARAM_CHECK(ar.Serialize("nextWeatherChange", _nextWeatherChange, 1))
    PARAM_CHECK(land->SerializeCloudField(ar))

    PARAM_CHECK(ar.Serialize("horizontZ", ENGINE_CONFIG.horizontZ, 1, 900))
    PARAM_CHECK(ar.Serialize("tacticalZ", ENGINE_CONFIG.tacticalZ, 1, 900))
    PARAM_CHECK(ar.Serialize("objectsZ", ENGINE_CONFIG.objectsZ, 1, 600))
    PARAM_CHECK(ar.Serialize("shadowsZ", ENGINE_CONFIG.shadowsZ, 1, 250))

    PARAM_CHECK(ar.SerializeRef("playerOn", _playerOn, 1))
    // Where the player WAS, in terms that survive the body itself failing to
    // deserialise (issue #48 / #56 task 5): the AIUnit ref resolves through
    // side/group/id and never through the entity, the position and class name
    // are plain values. A save written with a mod-owned player body and loaded
    // without the mod has playerOn == null after the second pass; the final
    // pass then rebuilds a body the loaded package can field on that unit
    // (RepairUnitsWithoutBodyAfterLoad). Saves that predate these keys load
    // them as null/zero/empty and get the old behaviour.
    // playerOnVars: the script globals holding the body (';'-joined), so a
    // rebuild can repoint them (RepointPlayerHandlesAfterLoad)
    OLink<AIUnit> playerOnUnit;
    Vector3 playerOnPos = VZero;
    RString playerOnType;
    RString playerOnVars;
    if (ar.IsSaving() && _playerOn)
    {
        playerOnUnit = _playerOn->Brain();
        playerOnPos = _playerOn->Position();
        playerOnType = _playerOn->GetType()->GetName();
        playerOnVars = PlayerHandleVarNames(_playerOn);
    }
    PARAM_CHECK(ar.SerializeRef("playerOnUnit", playerOnUnit, 1))
    PARAM_CHECK(ar.Serialize("playerOnPos", playerOnPos, 1, VZero))
    PARAM_CHECK(ar.Serialize("playerOnType", playerOnType, 1, RString()))
    PARAM_CHECK(ar.Serialize("playerOnVars", playerOnVars, 1, RString()))
    if (ar.IsLoading() && ar.GetPass() == ParamArchive::PassSecond)
    {
        // plain values are read on the first pass only and the locals die
        // with it: re-read them on the final pass, where they are consumed
        // (the AIUnit::Serialize "Info" idiom). The toggle must stay inside
        // the second pass: flipping the mode during the first pass leaves the
        // rest of that pass reading as a second pass, and nothing gets built.
        ar.FirstPass();
        PARAM_CHECK(ar.Serialize("playerOnPos", playerOnPos, 1, VZero))
        PARAM_CHECK(ar.Serialize("playerOnType", playerOnType, 1, RString()))
        PARAM_CHECK(ar.Serialize("playerOnVars", playerOnVars, 1, RString()))
        ar.SecondPass();
    }
    PARAM_CHECK(ar.SerializeRef("cameraOn", _cameraOn, 1))
    PARAM_CHECK(ar.SerializeRef("realPlayer", _realPlayer, 1))
    PARAM_CHECK(ar.Serialize("playerManual", _playerManual, 1, true))
    PARAM_CHECK(ar.Serialize("playerSuspended", _playerSuspended, 1, false))

    PARAM_CHECK(ar.Serialize("EastCenter", _eastCenter, 1))
    PARAM_CHECK(ar.Serialize("WestCenter", _westCenter, 1))
    PARAM_CHECK(ar.Serialize("GuerrilaCenter", _guerrilaCenter, 1))
    PARAM_CHECK(ar.Serialize("CivilianCenter", _civilianCenter, 1))
    PARAM_CHECK(ar.Serialize("LogicCenter", _logicCenter, 1))
    PARAM_CHECK(AIGlobalSerialize(ar))

    PARAM_CHECK(ar.Serialize("Scripts", _scripts, 3))

    PARAM_CHECK(ar.Serialize("OnMapSingleClick", GMapOnSingleClick, 1, RString()))

    PARAM_CHECK(ar.Serialize("CameraEffect", _cameraEffect, 1))

    if (ar.IsSaving())
    {
        RString dir = GetBaseDirectory();
        PARAM_CHECK(ar.Serialize("directory", dir, 1, ""))
        dir = GetBaseSubdirectory();
        PARAM_CHECK(ar.Serialize("subdirectory", dir, 1, ""))
        RString mission = Glob.header.filename;
        PARAM_CHECK(ar.Serialize("mission", mission, 1, ""))
        PARAM_CHECK(ar.Serialize("filenameReal", Glob.header.filenameReal, 1, ""))
        ProgressFinish();
    }
    else if (ar.GetPass() == ParamArchive::PassFirst)
    {
        char wname[256];
        snprintf(wname, sizeof(wname), "%s", (const char*)land->GetName());
        char* ext = strrchr(wname, '.');
        if (ext)
        {
            *ext = 0;
        }
        char* world = strrchr(wname, '\\');
        if (world)
        {
            world++;
        }
        else
        {
            world = wname;
        }

        RString dir;
        PARAM_CHECK(ar.Serialize("directory", dir, 1, ""))
        SetBaseDirectory(dir == GetUserMissionsBase(), dir);
        RString mission;
        PARAM_CHECK(ar.Serialize("mission", mission, 1, ""))
        // Restore the saved subdirectory BEFORE SetMission: SetMission reparses
        // the mission's description.ext (ExtParsMission) and stringtable via
        // GetMissionDirectory() = directory + subdirectory + mission.world, so
        // the 2-arg overload's default "missions/" subdirectory broke every
        // save whose mission lives elsewhere (mpmissions/, user-dir missions,
        // --test-mission staging): ExtParsMission silently loaded EMPTY - any
        // config-activated mission system (class CfgGuerrillaZones, ...) lost
        // its static tables on load. Empty-key saves keep the old fallback.
        RString subdir;
        PARAM_CHECK(ar.Serialize("subdirectory", subdir, 1, ""))
        if (subdir.GetLength() > 0)
        {
            SetMission(world, mission, subdir);
        }
        else
        {
            SetMission(world, mission);
        }
        SetBaseSubdirectory(subdir);
        PARAM_CHECK(ar.Serialize("filenameReal", Glob.header.filenameReal, 1, ""))

        ParseMission(false);

        // ParseMission -> ArcadeTemplate::Serialize -> CheckPatch re-runs
        // ActivateAddons(t.addOns), and ActivateAddons is a whole-list RESET.
        // So the list restored from the save at the top of this same first-pass
        // branch is thrown away here and replaced by the template manifest plus
        // the CfgAddons preloads - and long after SerializeVehicles has already
        // used it, which is why the entities come back correct and only the
        // list is wrong.
        //
        // For an ordinary mission that is a no-op, because _activeAddons only
        // ever held the manifest. It stopped being a no-op with issue #45's
        // runtime grant: a CHARACTER body picked out of the package-wide roster
        // has its owner addons activated ADDITIVELY at the substitution seam
        // and deliberately never written into t.addOns (doing so would turn a
        // stock template into a hard mod dependency). Those owners are in the
        // save - World::Serialize writes the whole live list - and they were
        // being dropped on every load, so a reloaded campaign kept the body but
        // lost the visibility grant its weapons, magazines and any later spawn
        // of the same classes depend on.
        //
        // Re-apply additively, so the template manifest CheckPatch just
        // installed is preserved and only the extra runtime grants come back.
        // ActivateAddon de-duplicates, so the overlap costs nothing.
        //
        // Only owners the loaded package actually carries (a CfgPatches
        // class of that name): a save written with a mod mounted and loaded
        // without it (issue #48 / #56 task 5) lists that mod's addons, and
        // marking them active would fake a grant for content that is not
        // there - the isAddonActive probes would answer true for a mod the
        // process has never heard of. Skipped with one WARN naming them.
        const ParamEntry* patches = Pars.FindEntry("CfgPatches");
        RString absent;
        for (int i = 0; i < savedAddons.Size(); i++)
        {
            if (patches && patches->FindEntry(savedAddons[i]))
            {
                ActivateAddon(savedAddons[i]);
            }
            else
            {
                absent = absent + (absent.GetLength() > 0 ? ", " : "") + savedAddons[i];
            }
        }
        if (absent.GetLength() > 0)
        {
            LOG_WARN(World,
                     "Savegame: addon(s) {} in the save are not in the loaded data package (a mod no longer "
                     "mounted?) - not re-activated",
                     (const char*)absent);
        }
    }
    else
    {
        DWORD tFinal = GetTickCount();
        _camType = _camTypeMain = CamInternal;
        InitCameraPars();

        _scene.MainLight()->Recalculate(this);
        _scene.MainLightChanged();

        RepairUnitsWithoutBodyAfterLoad(this, playerOnUnit, playerOnPos, playerOnType, playerOnVars);
        Guerrilla::AssailantSystem::Instance().AfterLoad();

        AIUnit* player = _playerOn ? _playerOn->Brain() : nullptr;
        AIGroup* grp = player ? player->GetGroup() : nullptr;
        AICenter* center = grp ? grp->GetCenter() : nullptr;
        Glob.header.playerSide = center ? center->GetSide() : TSideUnknown;

        VehicleTypes.UnlockAllTypes();
        GEngine->TextBank()->UnlockAllTextures();
        DWORD tPreload = GetTickCount();
        GEngine->TextBank()->Preload();
        LOG_DEBUG(Core, "LOAD: TextBank Preload {}ms", GetTickCount() - tPreload);

        DWORD tOpt = GetTickCount();
        Shapes.OptimizeAll();
        LOG_DEBUG(Core, "LOAD: Shapes.OptimizeAll {}ms", GetTickCount() - tOpt);

        Guerrilla::PortraitService::Instance().Teardown();
        if (!Guerrilla::PrepareCampaignPortraits())
        {
            ProgressFinish();
            return LSUnknownError;
        }
        DisplayMap* map = dynamic_cast<DisplayMap*>((AbstractOptionsUI*)_map);
        if (map)
        {
            map->UpdatePlan();
            // Guerrilla journal pages are rebuilt from the loaded tables (a
            // no-op outside Guerrilla Mode); covers the in-place load with
            // the map display still alive
            map->RefreshGuerrillaJournal();
        }

        LOG_DEBUG(Core, "LOAD: Final pass total {}ms", GetTickCount() - tFinal);
        ProgressFinish();
    }

    return LSOK;
}

void World::DoKeyDown(unsigned wParam, unsigned nRepCnt, unsigned nFlags)
{
    if (!IsUserInputEnabled())
    {
        return;
    }

    if (_warningMessage)
    {
        _warningMessage->OnKeyDown(wParam, nRepCnt, nFlags);
        if (_warningMessage->GetExitCode() >= 0)
        {
            _warningMessage = nullptr;
        }
        return;
    }
    if (_voiceChat)
    {
        if (_voiceChat->DoKeyDown(wParam, nRepCnt, nFlags))
        {
            return;
        }
    }
    if (_chat)
    {
        if (_chat->DoKeyDown(wParam, nRepCnt, nFlags))
        {
            return;
        }
    }
    if (!HasOptions())
    {
        if (_userDlg)
        {
            if (_userDlg->DoKeyDown(wParam, nRepCnt, nFlags))
            {
                return;
            }
        }
        else if (_map && _showMap)
        {
            if (_map->DoKeyDown(wParam, nRepCnt, nFlags))
            {
                return;
            }
        }
    }
    if (_options)
    {
        if (_options->DoKeyDown(wParam, nRepCnt, nFlags))
        {
            return;
        }
    }
}

bool World::DoControllerUiAction(ControllerUiAction action)
{
    if (!IsUserInputEnabled())
        return false;

    ControlsContainer* topmost = UIActiveDisplay::FindTopmost(this);
    DisplayArcadeMap* editor = dynamic_cast<DisplayArcadeMap*>(topmost);
    if (editor)
        return editor->DoControllerUiAction(action);
    DisplayMission* mission = dynamic_cast<DisplayMission*>(topmost);
    if (mission)
        return mission->DoControllerUiAction(action);
    if (topmost && FindMissionOwner(topmost))
    {
        if (auto* display = dynamic_cast<Display*>(topmost))
            return display->DoControllerUiAction(action);
    }
    if (topmost && FindEditorOwner(topmost))
        return DoEditorChildControllerUiAction(topmost, action);
    if (auto* display = dynamic_cast<Display*>(topmost))
        return display->DoControllerUiAction(action);
    return false;
}

ControllerUiScene World::GetControllerUiScene() const
{
    ControlsContainer* topmost = UIActiveDisplay::FindTopmost(const_cast<World*>(this));
    DisplayArcadeMap* editor = dynamic_cast<DisplayArcadeMap*>(topmost);
    if (editor)
        return editor->GetControllerUiScene();

    DisplayMission* mission = dynamic_cast<DisplayMission*>(topmost);
    if (mission)
        return mission->GetControllerUiScene();

    if (topmost && FindMissionOwner(topmost))
    {
        if (auto* display = dynamic_cast<Display*>(topmost))
            return display->GetControllerUiScene();
    }

    if (topmost && FindEditorOwner(topmost))
        return EditorDialogControllerScene();

    if (auto* display = dynamic_cast<Display*>(topmost))
        return display->GetControllerUiScene();

    return GameplayControllerScene();
}

bool World::IsEditorControllerUiActive()
{
    const ControllerUiScene scene = GetControllerUiScene();
    return scene.kind == ControllerSceneKind::EditorMap || scene.kind == ControllerSceneKind::EditorDialog;
}

void World::DoKeyUp(unsigned wParam, unsigned nRepCnt, unsigned nFlags)
{
    if (!IsUserInputEnabled())
    {
        return;
    }

    if (_warningMessage)
    {
        _warningMessage->OnKeyUp(wParam, nRepCnt, nFlags);
        if (_warningMessage->GetExitCode() >= 0)
        {
            _warningMessage = nullptr;
        }
        return;
    }
    if (_voiceChat)
    {
        if (_voiceChat->DoKeyUp(wParam, nRepCnt, nFlags))
        {
            return;
        }
    }
    if (_chat)
    {
        if (_chat->DoKeyUp(wParam, nRepCnt, nFlags))
        {
            return;
        }
    }
    if (!HasOptions())
    {
        if (_userDlg)
        {
            if (_userDlg->DoKeyUp(wParam, nRepCnt, nFlags))
            {
                return;
            }
        }
        else if (_map && _showMap)
        {
            if (_map->DoKeyUp(wParam, nRepCnt, nFlags))
            {
                return;
            }
        }
    }
    if (_options)
    {
        if (_options->DoKeyUp(wParam, nRepCnt, nFlags))
        {
            return;
        }
    }
}

void World::DoChar(unsigned nChar, unsigned nRepCnt, unsigned nFlags)
{
    if (!IsUserInputEnabled())
    {
        return;
    }

    if (_warningMessage)
    {
        _warningMessage->OnChar(nChar, nRepCnt, nFlags);
        if (_warningMessage->GetExitCode() >= 0)
        {
            _warningMessage = nullptr;
        }
        return;
    }
    if (_voiceChat)
    {
        if (_voiceChat->DoChar(nChar, nRepCnt, nFlags))
        {
            return;
        }
    }
    if (_chat)
    {
        if (_chat->DoChar(nChar, nRepCnt, nFlags))
        {
            return;
        }
    }
    if (!HasOptions())
    {
        if (_userDlg)
        {
            if (_userDlg->DoChar(nChar, nRepCnt, nFlags))
            {
                return;
            }
        }
        else if (_map && _showMap)
        {
            if (_map->DoChar(nChar, nRepCnt, nFlags))
            {
                return;
            }
        }
    }
    if (_options)
    {
        if (_options->DoChar(nChar, nRepCnt, nFlags))
        {
            return;
        }
    }
}

void World::DoIMEChar(unsigned nChar, unsigned nRepCnt, unsigned nFlags)
{
    if (!IsUserInputEnabled())
    {
        return;
    }

    if (_warningMessage)
    {
        _warningMessage->OnIMEChar(nChar, nRepCnt, nFlags);
        if (_warningMessage->GetExitCode() >= 0)
        {
            _warningMessage = nullptr;
        }
        return;
    }
    if (_voiceChat)
    {
        if (_voiceChat->DoIMEChar(nChar, nRepCnt, nFlags))
        {
            return;
        }
    }
    if (_chat)
    {
        if (_chat->DoIMEChar(nChar, nRepCnt, nFlags))
        {
            return;
        }
    }
    if (!HasOptions())
    {
        if (_userDlg)
        {
            if (_userDlg->DoIMEChar(nChar, nRepCnt, nFlags))
            {
                return;
            }
        }
        else if (_map && _showMap)
        {
            if (_map->DoIMEChar(nChar, nRepCnt, nFlags))
            {
                return;
            }
        }
    }
    if (_options)
    {
        if (_options->DoIMEChar(nChar, nRepCnt, nFlags))
        {
            return;
        }
    }
}

void World::DoIMEComposition(unsigned nChar, unsigned nFlags)
{
    if (!IsUserInputEnabled())
    {
        return;
    }

    if (_warningMessage)
    {
        _warningMessage->OnIMEComposition(nChar, nFlags);
        if (_warningMessage->GetExitCode() >= 0)
        {
            _warningMessage = nullptr;
        }
        return;
    }
    if (_voiceChat)
    {
        if (_voiceChat->DoIMEComposition(nChar, nFlags))
        {
            return;
        }
    }
    if (_chat)
    {
        if (_chat->DoIMEComposition(nChar, nFlags))
        {
            return;
        }
    }
    if (!HasOptions())
    {
        if (_userDlg)
        {
            if (_userDlg->DoIMEComposition(nChar, nFlags))
            {
                return;
            }
        }
        else if (_map && _showMap)
        {
            if (_map->DoIMEComposition(nChar, nFlags))
            {
                return;
            }
        }
    }
    if (_options)
    {
        if (_options->DoIMEComposition(nChar, nFlags))
        {
            return;
        }
    }
}

void World::SaveCrash() const
{
    SaveBin("$_crash_$.fps", IDS_SAVE_GAME);
}

void SaveCrash()
{
    GWorld->SaveCrash();
}

CameraEffect::CameraEffect(Object* object) : _object(object) {}
CameraEffect::~CameraEffect() = default;

void CameraEffect::Draw() const
{
    if (showCinemaBorder)
    {
        Object cinema(GScene->Preloaded(CinemaBorder), -1);
        cinema.Draw2D(0);
        // The CinemaBorder model is 4:3-designed; on wider viewports
        // its bars don't reach the screen edges.  See Object::
        // DrawWidescreenPillarbox for the why.
        Object::DrawWidescreenPillarbox();
    }
}

void World::StartIntro()
{
    CurrentBattle = "";
    CurrentMission = "";

    const char* ext = strrchr(LoadFile, '.');
    if (ext && QIFStreamB::FileExist(LoadFile))
    {
        if (!strcmpi(ext, ".fps"))
        {
            LoadBin(LoadFile, IDS_LOAD_GAME);
            StartMission();
        }
        else if (!strcmpi(ext, ".sqg"))
        {
            Load(LoadFile, IDS_LOAD_GAME);
            StartMission();
        }
        else if (GameModuleRegistry::IsRegistered(GameModuleId::Editor) && !strcmpi(ext, ".sqm"))
        {
            if (ProcessFullName(LoadFile))
            {
                if (AutoTest)
                {
                    RString failReason;
                    SetAutoTestBootFailure(RString());
                    if (!StartAutoTest(&failReason))
                    {
                        if (failReason.GetLength() == 0)
                        {
                            failReason = "unknown";
                        }
                        // triMissionPlayerReady reports this to Trident, which
                        // then stops instead of waiting out assert_timeout.
                        SetAutoTestBootFailure(failReason);
                        LOG_ERROR(Core, "StartAutoTest could not boot '{}': {}", LoadFile, (const char*)failReason);
                        if (AppConfig::Instance().IsMissionSmokeCheck())
                        {
                            LOG_ERROR(Core, "Mission smoke check failed: StartAutoTest could not boot '{}': {}",
                                      LoadFile, (const char*)failReason);
                            GApp->m_exitCode = 1;
                            GApp->m_closeRequest = true;
                        }
                    }
                }
                else
                {
                    OpenEditor();
                }
            }
        }
    }
    else
    {
        RString campaign = Pars >> "CfgIntro" >> "firstCampaign";
        if (campaign.GetLength() > 0 &&
            QIFStream::FileExists(GetCampaignSaveDirectory(campaign) + RString("continue.fps")))
        {
            StartCampaign(campaign, nullptr);
        }
        else
        {
            RString world = GetMenuInitWorld();
            StartRandomCutscene(world);
        }
    }
}

void World::StopIntro() {}

void World::StartLogo() {}

void World::StopLogo() {}
} // namespace Poseidon

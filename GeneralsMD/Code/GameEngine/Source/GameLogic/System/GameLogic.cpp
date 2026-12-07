/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// FILE: GameLogic.cpp ////////////////////////////////////////////////////////////////////////////
// GameLogic class implementation
// Author: Michael S. Booth, October 2000
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/AudioAffect.h"
#include "Common/AudioHandleSpecialValues.h"
#include "Common/BuildAssistant.h"
#include "Common/CRCDebug.h"
#include "Common/FramePacer.h"
#include "Common/GameAudio.h"
#include "Common/MiscAudio.h"
#include "Common/GameEngine.h"
#include "Common/GameLOD.h"
#include "Common/GameState.h"
#include "Common/GameUtility.h"
#include "Common/INI.h"
#include "Common/LatchRestore.h"
#include "Common/MapObject.h"
#include <cmath>
#include <cstdio>
#include <map>
#include "Common/MultiplayerSettings.h"
#include "Common/OSDisplay.h"
#include "Common/PerfTimer.h"
#include "Common/Player.h"
#include "Common/Upgrade.h"
#include "Common/ActionManager.h"
#include "Common/Energy.h"
#include "Common/PlayerList.h"
#include "Common/PlayerTemplate.h"
#include "Common/Radar.h"
#include "Common/RandomValue.h"
#include "Common/Recorder.h"
#include "Common/StatsCollector.h"
#include "Common/ThingFactory.h"
#include "Common/Team.h"
#include "Common/ThingTemplate.h"
#include "GameClient/Water.h"
#include "GameClient/Snow.h"
#include "Common/WellKnownKeys.h"
#include "Common/Xfer.h"
#include "Common/XferCRC.h"
#include "Common/XferDeepCRC.h"
#include "Common/GameSpyMiscPreferences.h"

#include "GameClient/ControlBar.h"
#include "GameClient/Drawable.h"
#include "GameClient/GameClient.h"
#include "GameClient/GameText.h"
#include "GameClient/GUICallbacks.h"
#include "GameClient/InGameUI.h"
#include "GameClient/LoadScreen.h"
#include "GameClient/MapUtil.h"
#include "Common/SalvageBattlefield.h"
#include "GameClient/Mouse.h"
#include "GameClient/ParticleSys.h"
#include "GameClient/TerrainVisual.h"
#include "GameClient/View.h"
#include "GameClient/CampaignManager.h"
#include "GameClient/GameWindowTransitions.h"

#include "GameLogic/AI.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/CaveSystem.h"
#include "GameLogic/CrateSystem.h"
#include "GameLogic/FPUControl.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Locomotor.h"
#include "GameLogic/Object.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/PhysicsUpdate.h"
#include "GameLogic/Module/DozerAIUpdate.h"
#include "GameLogic/Module/SupplyTruckAIUpdate.h"
#include "GameLogic/Module/StealthUpdate.h"
#include "GameLogic/Module/BodyModule.h"
#include "GameLogic/Module/SupplyWarehouseDockUpdate.h"
#include "GameLogic/Module/ProductionUpdate.h"
#include "GameLogic/Module/SpecialPowerModule.h"
#include "GameLogic/Module/SpecialAbilityUpdate.h"
#include "GameLogic/Module/CreateModule.h"
#include "GameLogic/Module/DestroyModule.h"
#include "GameLogic/Module/OpenContain.h"
#include "GameLogic/PartitionManager.h"
#include "GameLogic/PolygonTrigger.h"
#include "GameLogic/ScriptActions.h"
#include "GameLogic/ScriptConditions.h"
#include "GameLogic/ScriptEngine.h"
#include "GameLogic/SidesList.h"
#include "GameLogic/VictoryConditions.h"
#include "GameLogic/Weapon.h"
#include "GameLogic/GhostObject.h"

#include "Common/DataChunk.h"
#include "GameLogic/Scripts.h"

#include "GameNetwork/GameSpy/BuddyThread.h"
#include "GameNetwork/GameSpy/PeerDefs.h"
#include "GameNetwork/GameSpy/ThreadUtils.h"
#include "GameNetwork/LANAPICallbacks.h"
#include "GameNetwork/NetworkInterface.h"
#include "GameNetwork/GameSpy/PersistentStorageThread.h"

#include <rts/profile.h>

struct QuitGameException {};

DECLARE_PERF_TIMER(SleepyMaintenance)

#include "Common/UnitTimings.h" //Contains the DO_UNIT_TIMINGS define jba.
// If defined, the game times various units.
#ifdef DO_UNIT_TIMINGS
#pragma MESSAGE("*** WARNING *** DOING DO_UNIT_TIMINGS!!!!")
Bool g_UT_gotUnit = false;
const ThingTemplate *g_UT_curThing = nullptr;
Bool g_UT_startTiming = false;
FILE *g_UT_timingLog=nullptr;
FILE *g_UT_commaLog=nullptr;
// Note - this is only for gathering timing data!  DO NOT DO THIS IN REGULAR CODE!!!  JBA
#define BRUTAL_TIMING_HACK
#include "../../GameEngineDevice/Include/W3DDevice/GameClient/Module/W3DModelDraw.h"
extern void externalAddTree(Coord3D location, Real scale, Real angle, AsciiString name);
#endif






// I'm making this larger now that we know how big our maps are going to be.
enum { OBJ_HASH_SIZE	= 8192 };

/// The GameLogic singleton instance
GameLogic *TheGameLogic = nullptr;

static void findAndSelectCommandCenter(Object *obj, void* alreadyFound);


// ------------------------------------------------------------------------------------------------
/** This enum is for loading screen bar progress */
// ------------------------------------------------------------------------------------------------
enum
{
	LOAD_PROGRESS_START =0,
	LOAD_PROGRESS_POST_PARTICLE_INI_LOAD = LOAD_PROGRESS_START + 1,
	LOAD_PROGRESS_POST_LOAD_MAP = LOAD_PROGRESS_POST_PARTICLE_INI_LOAD + 1,
	LOAD_PROGRESS_SIDE_POPULATION = LOAD_PROGRESS_POST_LOAD_MAP + 1,  // Increment the next one by at least MAX_SLOTS
	LOAD_PROGRESS_POST_SIDE_LIST_INIT = LOAD_PROGRESS_SIDE_POPULATION + 1 + MAX_SLOTS,
	LOAD_PROGRESS_POST_PLAYER_LIST_RESET = LOAD_PROGRESS_POST_SIDE_LIST_INIT + 1,
	LOAD_PROGRESS_POST_SCRIPT_ENGINE_NEW_MAP = LOAD_PROGRESS_POST_PLAYER_LIST_RESET + 1,
	LOAD_PROGRESS_POST_VICTORY_CONDITION_SETUP = LOAD_PROGRESS_POST_SCRIPT_ENGINE_NEW_MAP + 2,
	LOAD_PROGRESS_POST_VICTORY_CONDITION_SET_VICTORY_CONDITION = LOAD_PROGRESS_POST_VICTORY_CONDITION_SETUP + 1,
	LOAD_PROGRESS_POST_GHOST_OBJECT_MANAGER_RESET = LOAD_PROGRESS_POST_VICTORY_CONDITION_SET_VICTORY_CONDITION + 1,
	LOAD_PROGRESS_POST_TERRAIN_LOGIC_NEW_MAP = LOAD_PROGRESS_POST_GHOST_OBJECT_MANAGER_RESET + 1,
	LOAD_PROGRESS_POST_BRIDGE_LOAD = LOAD_PROGRESS_POST_TERRAIN_LOGIC_NEW_MAP + 1,
	LOAD_PROGRESS_POST_PATHFINDER_NEW_MAP = LOAD_PROGRESS_POST_BRIDGE_LOAD + 1,

	LOAD_PROGRESS_LOOP_ALL_THE_FREAKN_OBJECTS = LOAD_PROGRESS_POST_BRIDGE_LOAD + 1,
	LOAD_PROGRESS_MAX_ALL_THE_FREAKN_OBJECTS = 80,// THE END OF THE BIG ASS PROGRESS PAUSE

	LOAD_PROGRESS_LOOP_INITIAL_NETWORK_BUILDINGS = LOAD_PROGRESS_MAX_ALL_THE_FREAKN_OBJECTS + 1,  // Increment the next one by at least MAX_SLOTS
	LOAD_PROGRESS_POST_INITIAL_NETWORK_BUILDINGS = LOAD_PROGRESS_LOOP_INITIAL_NETWORK_BUILDINGS + MAX_SLOTS + 1,

	LOAD_PROGRESS_POST_PRELOAD_ASSETS = LOAD_PROGRESS_POST_INITIAL_NETWORK_BUILDINGS + 1,
	LOAD_PROGRESS_POST_STARTING_CAMERA = LOAD_PROGRESS_POST_PRELOAD_ASSETS + 1,
	LOAD_PROGRESS_POST_STARTING_CAMERA_2 = LOAD_PROGRESS_POST_STARTING_CAMERA + 1,
	LOAD_PROGRESS_END = 100,
};

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
static Waypoint * findNamedWaypoint(AsciiString name)
{
	for (Waypoint *way = TheTerrainLogic->getFirstWaypoint(); way; way = way->getNext())
	{
		if (way->getName() == name)
		{
			return way;
		}
	}
	return nullptr;
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void setFPMode()
{
  // Set floating point round mode to CHOP, which only comes
  // into play when precision is exceeded.  This is necessary
  // for the fast float to int routines used elsewhere in the
  // system.
	//
	// Also set floating point precision to low.  It could be
	// anything as long as it is consistent, really, but this
	// is in the (vain?) hope of any slight speed boost.
	//
	_fpreset();

	UnsignedInt curVal = _statusfp();
	UnsignedInt newVal = curVal;
	newVal = (newVal & ~_MCW_RC) | (_RC_NEAR & _MCW_RC);
	//newVal = (newVal & ~_MCW_RC) | (_RC_CHOP & _MCW_RC);
	newVal = (newVal & ~_MCW_PC) | (_PC_24   & _MCW_PC);

	_controlfp(newVal, _MCW_PC | _MCW_RC);
}

// ------------------------------------------------------------------------------------------------
/** GameLogic class constructor */
// ------------------------------------------------------------------------------------------------
GameLogic::GameLogic()
{
	m_background = nullptr;
	m_CRC = 0;
	m_isInUpdate = FALSE;

	m_rankPointsToAddAtGameStart = 0;

	for(Int i = 0; i < MAX_SLOTS; i++)
	{
		m_progressComplete[i] = FALSE;
		m_progressCompleteTimeout[i] = 0;
	}

	m_shouldValidateCRCs = FALSE;

	m_startNewGame = FALSE;

	m_frame = 0;
	m_hasUpdated = FALSE;
	m_frameObjectsChangedTriggerAreas = 0;
	m_width = 0;
	m_height = 0;
	m_objList = nullptr;
	m_curUpdateModule = nullptr;
	m_nextObjID = INVALID_ID;
	m_startNewGame = FALSE;
	m_gameMode = GAME_NONE;
	m_rankLevelLimit = 1000;
	m_pauseFrame = 0;
	m_gamePaused = FALSE;
	m_pauseSound = FALSE;
	m_pauseMusic = FALSE;
	m_pauseInput = FALSE;
	m_inputEnabledMemory = TRUE;
	m_mouseVisibleMemory = TRUE;
	m_logicTimeScaleEnabledMemory = FALSE;
	m_loadScreen = nullptr;
	m_forceGameStartByTimeOut = FALSE;
#ifdef DUMP_PERF_STATS
	m_overallFailedPathfinds = 0;
#endif

	m_loadingMap = FALSE;
	m_loadingSave = FALSE;
	m_clearingGameData = FALSE;
	m_quitToDesktopAfterMatch = FALSE;

#if RTS_GENERALS && defined(_MSC_VER) && _MSC_VER < 1300
	m_onUnitProducedZeroInit = false;
#endif
}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
Bool GameLogic::isInSinglePlayerGame() const
{
	if (rts::isSinglePlayerGame(m_gameMode))
		return true;

	if (TheRecorder && TheRecorder->isPlaybackMode() && rts::isSinglePlayerGame(TheRecorder->getGameMode()))
		return true;

	return false;
}

//-------------------------------------------------------------------------------------------------
/** Destroy all objects immediately */
//-------------------------------------------------------------------------------------------------
void GameLogic::destroyAllObjectsImmediate()
{
	Object *obj;
	Object *nextObj;

	// TheSuperHackers @bugfix xezon 22/05/2025 Set all remaining objects effectively dead to avoid triggering their
	// death modules that eventually would spawn new objects, such as debris, which could then crash the game.
	// See https://github.com/TheSuperHackers/GeneralsGameCode/issues/896
	for( obj = m_objList; obj; obj = obj->getNextObject() )
	{
		obj->setEffectivelyDead(true);
	}

	// destroy all remaining objects
	for( obj = m_objList; obj; obj = nextObj )
	{
		nextObj = obj->getNextObject();
		destroyObject( obj );
	}

	// process the destroy list immediately
	processDestroyList();
	DEBUG_ASSERTCRASH( m_objList == nullptr, ("destroyAllObjectsImmediate: Object list not cleared") );

}

//-------------------------------------------------------------------------------------------------
/**GameLogic class destructor, the destruction order should mirror the
 * initialization order */
// ------------------------------------------------------------------------------------------------
GameLogic::~GameLogic()
{

	// clear any object TOC we might have
	m_objectTOC.clear();

	if (m_background)
	{
		m_background->destroyWindows();
		deleteInstance(m_background);
		m_background = nullptr;
	}

	// destroy all remaining objects
	destroyAllObjectsImmediate();

	// delete the logical terrain
	delete TheTerrainLogic;
	TheTerrainLogic = nullptr;

	delete TheGhostObjectManager;
	TheGhostObjectManager=nullptr;

	// delete the partition manager
	delete ThePartitionManager;
	ThePartitionManager = nullptr;

	delete TheScriptActions;
	TheScriptActions = nullptr;

	delete TheScriptConditions;
	TheScriptConditions = nullptr;

	// delete the Script Engine
	delete TheScriptEngine;
	TheScriptEngine = nullptr;

	// Null out TheGameLogic
	TheGameLogic = nullptr;
}

// ------------------------------------------------------------------------------------------------
/** (re)initialize the instance. */
// ------------------------------------------------------------------------------------------------
void GameLogic::init()
{

	setFPMode();

	// create the partition manager
	ThePartitionManager = NEW PartitionManager;
	ThePartitionManager->init();
	ThePartitionManager->setName("ThePartitionManager");


	// Create system for holding deleted objects that are
	// still in the partition manager because player has a fogged
	// view of them.
	TheGhostObjectManager = createGhostObjectManager(TheGlobalData->m_headless);

	// create the terrain logic
	TheTerrainLogic = createTerrainLogic();
	TheTerrainLogic->init();
	TheTerrainLogic->setName("TheTerrainLogic");

	// Create script engine system.
	TheScriptActions = NEW ScriptActions;		 // Basically, a subsystem of TheScriptEngine.
	TheScriptConditions = NEW ScriptConditions;	 // Basically, a subsystem of TheScriptEngine.
	TheScriptEngine = NEW ScriptEngine;
	TheScriptEngine->init();
	TheScriptEngine->setName("TheScriptEngine");

	// create a team for the player
	//DEBUG_ASSERTCRASH(ThePlayerList, ("null ThePlayerList"));
	//ThePlayerList->setLocalPlayer(0);
	reset();
	m_isInUpdate = FALSE;
}

//-------------------------------------------------------------------------------------------------
/** Reset the game logic systems */
//-------------------------------------------------------------------------------------------------
void GameLogic::reset()
{
	m_thingTemplateBuildableOverrides.clear();
	m_controlBarOverrides.clear();

	// set the hash to be rather large. We need to optimize this value later.
//	m_objHash.clear();
//	m_objHash.resize(OBJ_HASH_SIZE);
	m_objVector.clear();
	m_objVector.resize(OBJ_HASH_SIZE, nullptr);

	m_pauseFrame = 0;
	m_pauseSound = FALSE;
	m_pauseMusic = FALSE;
	m_inputEnabledMemory = TRUE;
	m_mouseVisibleMemory = TRUE;
	m_logicTimeScaleEnabledMemory = FALSE;
	pauseGameLogic(FALSE);
	pauseGameInput(FALSE);

	setFPMode();

	// destroy all objects
	destroyAllObjectsImmediate();

	m_nextObjID = (ObjectID)1;

	m_frameObjectsChangedTriggerAreas = 0;

	TheGhostObjectManager->reset();
	ThePartitionManager->reset();
	TheTerrainLogic->reset();
	TheAI->reset();
	TheScriptEngine->reset();

	m_CRC = 0;
	for(Int i = 0; i < MAX_SLOTS; ++i)
	{
		m_progressComplete[i] = FALSE;
		m_progressCompleteTimeout[i] = 0;
	}
	m_forceGameStartByTimeOut = FALSE;

	delete TheStatsCollector;
	TheStatsCollector = nullptr;

	// clear any table of contents we have
	m_objectTOC.clear();

	m_frame = 0;
	m_hasUpdated = FALSE;
	m_width = DEFAULT_WORLD_WIDTH;
	m_height = DEFAULT_WORLD_HEIGHT;
	m_objList = nullptr;
#ifdef ALLOW_NONSLEEPY_UPDATES
	m_normalUpdates.clear();
#endif
	for (std::vector<UpdateModulePtr>::iterator it = m_sleepyUpdates.begin(); it != m_sleepyUpdates.end(); ++it)
	{
		(*it)->friend_setIndexInLogic(-1);
	}
	m_sleepyUpdates.clear();
	m_curUpdateModule = nullptr;

	m_isScoringEnabled = TRUE;
	m_showBehindBuildingMarkers = TRUE;
	m_drawIconUI = TRUE;
	m_showDynamicLOD = TRUE;
	m_scriptHulkMaxLifetimeOverride = -1;

	// Clean up any water transparency overrides that were generated for this map.
	WaterTransparencySetting *wt = (WaterTransparencySetting*) TheWaterTransparency.getNonOverloadedPointer();
	TheWaterTransparency = (WaterTransparencySetting*) wt->deleteOverrides();

	// Clean up any weather overrides that were generated for this map.
	WeatherSetting *ws = (WeatherSetting*) TheWeatherSetting.getNonOverloadedPointer();
	TheWeatherSetting = (WeatherSetting*) ws->deleteOverrides();

	m_rankPointsToAddAtGameStart = 0;
}

static Object * placeObjectAtPosition(Int slotNum, AsciiString objectTemplateName, Coord3D& pos, Player *pPlayer,
																	const PlayerTemplate *pTemplate, const Real *placementAngle=nullptr)
{
	const ThingTemplate* btt = TheThingFactory->findTemplate(objectTemplateName);

	DEBUG_ASSERTCRASH(btt, ("TheThingFactory didn't find a template in placeObjectAtPosition()") );

	Object *obj = TheThingFactory->newObject( btt, pPlayer->getDefaultTeam() );
	DEBUG_ASSERTCRASH(obj, ("TheThingFactory didn't give me a valid Object for player %d's (%ls) starting building",
		slotNum, pTemplate->getDisplayName().str()));
	if (obj)
	{
		obj->setOrientation(placementAngle?*placementAngle:obj->getTemplate()->getPlacementViewAngle());
		obj->setPosition( &pos );

		//DEBUG_LOG(("Placed a starting building for %s at waypoint %s", playerName.str(), waypointName.str()));
		CRCDEBUG_LOG(("Placed an object for %ls at pos (%g,%g,%g)", pPlayer->getPlayerDisplayName().str(),
			pos.x, pos.y, pos.z));
		DUMPCOORD3D(&pos);

		Team *team = pPlayer->getDefaultTeam();
		// Now onCreates were called at the constructor.  This magically created
		// thing needs to be considered as Built for Game specific stuff.
		for (BehaviorModule** m = obj->getBehaviorModules(); *m; ++m)
		{
			CreateModuleInterface* create = (*m)->getCreate();
			if (!create)
				continue;
			create->onBuildComplete();
		}

		// Since the team now has members, activate it.
		// srj sez: team should not be null, but could be for ill-formed user maps. so don't crash.
		if (team)
			team->setActive();
		TheAI->pathfinder()->addObjectToPathfindMap(obj);
		if (obj->getAIUpdateInterface() && !obj->isKindOf(KINDOF_IMMOBILE)) {
			CRCDEBUG_LOG(("Not immobile - adjusting dest"));
			if (TheAI->pathfinder()->adjustDestination(obj, obj->getAIUpdateInterface()->getLocomotorSet(), &pos)) {
				DUMPCOORD3D(&pos);
				TheAI->pathfinder()->updateGoal(obj, &pos, LAYER_GROUND);	// Units always start on the ground for now.  jba.
				obj->setPosition( &pos );
			}
		}
	}

	return obj;
}

// Runtime-only scenario layout. No original map asset is copied or modified.
// For this isolated solo preview, positions are authored independently of the
// campaign's waypoints and resolved to open terrain using native placement rules.
extern bool operationSalvageCampaignPreview();

// USA05 has no original mission-end scripts in the co-op terrain. Once
// the native victory checker marks the human alliance as victorious,
// execute the same end-of-game flow as a normal multiplayer victory.
void operationSalvageTriggerVictory()
{
    if(!operationSalvageOpeningEnabled() || !operationSalvageCampaignPreview() ||
       !TheGameLogic->isInLanGame() || TheGameLogic->getFrame()<=10 ||
       TheScriptEngine->isGameEnding())return;
    for(Int i=0;i<ThePlayerList->getPlayerCount();++i)
    {
        Player *player=ThePlayerList->getNthPlayer(i);
        if(operationSalvageParticipant(player) && TheVictoryConditions->hasAchievedVictory(player))
        {
            ScriptAction *victory=newInstance(ScriptAction)(ScriptAction::VICTORY);
            TheScriptActions->executeAction(victory);
            deleteInstance(victory);
            return;
        }
    }
}
thread_local unsigned privateTransformTraceSource=0, privateTransformTraceModule=0;
struct SalvagePreviewPoint { AsciiString name; Coord3D pos; };
static std::vector<SalvagePreviewPoint> salvagePreviewPoints;

static void salvagePreviewRemember(const char *name, const Coord3D &pos)
{
	salvagePreviewPoints.push_back({AsciiString(name),pos});
}

static bool operationSalvagePoint(AsciiString name, Coord3D &pos)
{
	if (operationSalvageCampaignPreview())
	{
		for (const auto &point : salvagePreviewPoints)
			if (point.name.compareNoCase(name) == 0)
			{
				pos=point.pos;
				return true;
			}
		return false;
	}
	if (Waypoint *waypoint = TheTerrainLogic->getWaypointByName(name))
	{
		pos=*waypoint->getLocation();
		return true;
	}
	return false;
}

static Real salvageRoadAlignedAngle(const Coord3D &p,Real fallback)
{
    Real best=450.0f*450.0f,angle=fallback;
    for(MapObject *m=MapObject::getFirstMapObject();m;m=m->getNext())
    {
        MapObject *n=m->getNext();
        if(!m->getFlag(FLAG_ROAD_POINT1)||!n||!n->getFlag(FLAG_ROAD_POINT2))continue;
        const Coord3D &a=*m->getLocation(),&b=*n->getLocation();
        const Real dx=b.x-a.x,dy=b.y-a.y,len=dx*dx+dy*dy;
        if(len<400.0f)continue;
        const Real f=(std::max)(0.0f,(std::min)(1.0f,((p.x-a.x)*dx+(p.y-a.y)*dy)/len));
        const Real ex=p.x-a.x-f*dx,ey=p.y-a.y-f*dy,d=ex*ex+ey*ey;
        if(d<best){best=d;angle=(Real)WWMath::Atan2(dy,dx);}
    }
    // Rectangular structures share a grid, including diagonal roads.
    const Real step=0.7853981634f;
    Int q=(Int)std::floor(angle/step+0.5f);
    q=((q%4)+4)%4;
    return q*step;
}
static Coord3D salvageAlignedOffset(const Coord3D &p,Real x,Real y,Real angle)
{
    const Real c=(Real)Cos(angle),sn=(Real)Sin(angle);
    Coord3D out=p;out.x+=c*x-sn*y;out.y+=sn*x+c*y;return out;
}

static bool salvagePreviewFindSpot(const Coord3D &desired, const ThingTemplate *templ, Player *owner, Coord3D &result, Object *anchor = nullptr,const Real *placementAngle=nullptr)
{
	Region3D extent;
	TheTerrainLogic->getExtent(&extent);
	const Real margin = templ ? templ->getTemplateGeometryInfo().getBoundingCircleRadius()+30.0f : 35.0f;
	// Walk outward in a fixed square spiral. Native terrain and footprint
	// checks reject cliffs, water and occupied positions; do not modify terrain.
	for (Int ring=0; ring<=(anchor ? 40 : 20); ++ring)
		for (Int x=-ring; x<=ring; ++x)
			for (Int y=-ring; y<=ring; ++y)
			{
				if (ring && x!=-ring && x!=ring && y!=-ring && y!=ring)
					continue;
				Coord3D pos=desired;
				pos.x+=x*40.0f; pos.y+=y*40.0f;
				if (pos.x<extent.lo.x+margin || pos.x>extent.hi.x-margin ||
					pos.y<extent.lo.y+margin || pos.y>extent.hi.y-margin ||
					TheTerrainLogic->isUnderwater(pos.x,pos.y))
					continue;
				pos.z=TheTerrainLogic->getGroundHeight(pos.x,pos.y);
				if (templ)
				{
					const LegalBuildCode legal=TheBuildAssistant->isLocationLegalToBuild(&pos,templ,
						placementAngle?*placementAngle:templ->getPlacementViewAngle(),BuildAssistant::TERRAIN_RESTRICTIONS |
						BuildAssistant::NO_OBJECT_OVERLAP,nullptr,owner);
					if (TheTerrainVisual) TheTerrainVisual->removeAllBibs();
					if (legal!=LBC_OK) continue;
				}
				else if (TheTerrainLogic->isUnderwater(pos.x-20,pos.y) ||
					TheTerrainLogic->isUnderwater(pos.x+20,pos.y) ||
					TheTerrainLogic->isUnderwater(pos.x,pos.y-20) ||
					TheTerrainLogic->isUnderwater(pos.x,pos.y+20))
					continue;
				// Being dry is not enough: a beach, island or cliff top can be
				// cut off from the commander. Use the engine's terrain/bridge
				// connectivity check with a real infantry locomotor.
				if (anchor && anchor->getAI() &&
					!TheAI->pathfinder()->clientSafeQuickDoesPathExist(
						anchor->getAI()->getLocomotorSet(),anchor->getPosition(),&pos))
					continue;
				result=pos;
				return true;
			}
	return false;
}

// The enemy faction comes from the synchronized player template, never a
// local preference. Keep the same scenario roles and use native faction units.
struct SalvageEnemyArmy
{
    const char *hq,*builder,*supply,*power,*barracks,*factory,*defense,*tech,*airfield,*income;
    const char *collector,*infantry,*rocket,*guard,*tank,*light,*hacker;
    Int collectorsPerSupply;
};
static const SalvageEnemyArmy &salvageEnemyArmy(const Player *owner)
{
    static const SalvageEnemyArmy usa={
        "AmericaCommandCenter","AmericaVehicleDozer","AmericaSupplyCenter","AmericaPowerPlant",
        "AmericaBarracks","AmericaWarFactory","AmericaPatriotBattery","AmericaStrategyCenter",
        "AmericaAirfield","AmericaSupplyDropZone","AmericaVehicleChinook","AmericaInfantryRanger",
        "AmericaInfantryMissileDefender","AmericaInfantryPathfinder","AmericaTankCrusader","AmericaVehicleHumvee",nullptr,2};
    static const SalvageEnemyArmy china={
        "ChinaCommandCenter","ChinaVehicleDozer","ChinaSupplyCenter","ChinaPowerPlant",
        "ChinaBarracks","ChinaWarFactory","ChinaGattlingCannon","ChinaPropagandaCenter",
        "ChinaAirfield",nullptr,"ChinaVehicleSupplyTruck","ChinaInfantryRedguard",
        "ChinaInfantryTankHunter","ChinaInfantryTankHunter","ChinaTankBattleMaster","ChinaTankGattling","ChinaInfantryHacker",2};
    static const SalvageEnemyArmy gla={
        "GLACommandCenter","GLAInfantryWorker","GLASupplyStash",nullptr,
        "GLABarracks","GLAArmsDealer","GLAStingerSite","GLAPalace",
        nullptr,"GLABlackMarket","GLAInfantryWorker","GLAInfantryRebel",
        "GLAInfantryTunnelDefender","GLAInfantryTunnelDefender","GLATankScorpion","GLAVehicleTechnical",nullptr,4};
    if(owner && owner->getPlayerTemplate())
    {
        const AsciiString &faction=owner->getPlayerTemplate()->getName();
        if(faction.compareNoCase("FactionChina")==0)return china;
        if(faction.compareNoCase("FactionGLA")==0)return gla;
    }
    return usa;
}
static bool salvageArmyMatches(const AsciiString &type,const char *role)
{
    return role && type.compareNoCase(role)==0;
}
// Native build variations (e.g. all three GLA Technical chassis) are the
// same production role and must count toward the army and reinforcement mix.
static bool salvageArmyUnitMatches(const Object *unit,const char *role)
{
    if(!unit || !role)return false;
    const ThingTemplate *actual=unit->getTemplate();
    if(salvageArmyMatches(actual->getName(),role))return true;
    return actual->isEquivalentTo(TheThingFactory->findTemplate(role));
}
// GLA workers serve two roles. Workers produced by the HQ (and the initial
// construction/scout workers) build; stash workers remain supply gatherers.
static bool salvageArmyBuilder(const Object *unit,const Player *owner)
{
    if(!unit || !owner)return false;
    const auto &army=salvageEnemyArmy(owner);
    if(!salvageArmyMatches(unit->getTemplate()->getName(),army.builder))return false;
    if(army.power)return true;
    const AsciiString &name=unit->getName();
    if(name.startsWithNoCase("salvage_enemy_dozer") || name.startsWithNoCase("salvage_scout_dozer_"))return true;
    Object *producer=TheGameLogic->findObjectByID(unit->getProducerID());
    return producer && producer->getControllingPlayer()==owner &&
        salvageArmyMatches(producer->getTemplate()->getName(),army.hq);
}

static Object *salvagePreviewSpawn(const char *type, const char *name, Player *owner, const Coord3D &desired, Object *anchor = nullptr,const Real *placementAngle=nullptr)
{
	Coord3D pos;
	const ThingTemplate *templ=TheThingFactory->findTemplate(AsciiString(type));
	if (!owner || !templ || !salvagePreviewFindSpot(desired,templ,owner,pos,anchor,placementAngle))
		return nullptr;
	Object *obj=placeObjectAtPosition(0,AsciiString(type),pos,owner,owner->getPlayerTemplate(),placementAngle);
	if (obj)
		obj->setName(AsciiString(name));
	return obj;
}

static bool operationSalvageHardPreview()
{
	return operationSalvageCampaignPreview() &&
		(TheGameLogic->isInLanGame() || findSalvageBattlefield(TheGlobalData->m_mapName));
}

// Only the isolated terrain preview uses this route state. It is rebuilt
// from the scenario's authored road/path markers at every new game.
struct SalvageRoadNode {Coord3D pos;AsciiString type;std::vector<Int> edges;};
struct SalvageRoadAgent {
	ObjectID id;Int route,next,direction;
	Coord3D lastPos;UnsignedInt lastProgress;bool ordered;
};
static std::vector<std::vector<Coord3D>> salvageRoadRoutes;
static std::vector<SalvageRoadAgent> salvageRoadAgents;
static bool salvageRoadAgentAssigned(ObjectID id)
{
	for (const auto &agent : salvageRoadAgents)
		if (agent.id == id)
			return true;
	return false;
}
static UnsignedInt salvageBuildRetryFrame[13]={};
struct SalvageExpansionSite
{
    Coord3D center, target;
    ObjectID builder, foundation;
    Int stage; // 0 supply, 1 power, 2 infantry, 3 defense, 4 armor; 5 established; -1 abandoned
    UnsignedInt deadline;
    Bool targetChosen;
    ObjectID dock;
    Real angle;
    Coord3D plots[5];
};
static std::vector<SalvageExpansionSite> salvageExpansionSites;
static UnsignedInt salvageExpansionNextAttempt=0;

// Deterministic, resumable placement searches. These are part of the LAN
// snapshot/CRC: a checkpoint must continue at exactly the same candidate.
struct SalvageExpansionSearch
{
    ObjectID builder;
    Coord3D origin;
    std::vector<ObjectID> docks;
    Int dockCursor, supplyCursor, stage, plotCursor;
    Coord3D plots[5];
};
static std::vector<SalvageExpansionSearch> salvageExpansionSearches;

// Persistent native economy construction job. Decisions use simulation state.
struct SalvageEconomyJob
{
    ObjectID builder;
    Int kind; // 0 idle, 1 power, 2 supply drop zone
    Int cursor;
    Bool targetChosen;
    Coord3D origin,target;
    Real angle;
    UnsignedInt deadline,retry;
};
static SalvageEconomyJob salvageEconomyJob={};
static Int salvageEconomyReserve=0;

// Movement recovery belongs to the authoritative simulation, not a local timer.
// A detour temporarily owns the unit's orders; its normal role resumes after it.
struct SalvageTravelState
{
    Coord3D lastPos,bestPos,detour;
    UnsignedInt lastProgress,detourUntil;
    Int attempts;
};
static std::map<ObjectID,SalvageTravelState> salvageTravelStates;
static bool salvageRecoveryActive(const Object *unit)
{
    const auto it=salvageTravelStates.find(unit->getID());
    return it!=salvageTravelStates.end() && it->second.detourUntil!=0;
}
static Int salvageRecoveryAttempts(const Object *unit)
{
    const auto it=salvageTravelStates.find(unit->getID());
    return it==salvageTravelStates.end()?0:it->second.attempts;
}
static void salvageClearRecovery(const Object *unit)
{
    if(unit)salvageTravelStates.erase(unit->getID());
}
static void salvageTravelTrace(const Object *unit,const char *action,const Coord3D &goal,Int attempt)
{
    AsciiString path=TheGlobalData->getPath_UserData();path.concat("salvage-stuck-trace.tsv");
    if(FILE *out=fopen(path.str(),"a"))
    {
        fseek(out,0,SEEK_END);
        if(!ftell(out))fprintf(out,"frame\taction\tid\ttype\tx\ty\tgoal_x\tgoal_y\tattempt\n");
        fprintf(out,"%u\t%s\t%u\t%s\t%.1f\t%.1f\t%.1f\t%.1f\t%d\n",
            TheGameLogic->getFrame(),action,(unsigned)unit->getID(),unit->getTemplate()->getName().str(),
            (double)unit->getPosition()->x,(double)unit->getPosition()->y,(double)goal.x,(double)goal.y,attempt);
        fclose(out);
    }
}

// A patrol's route, direction and stall timer influence the simulation.
// Carry all of them (and generated AI construction sites) in the authority snapshot.
// All ammunition modes and burns are simulation state, transferred with LAN saves.
extern Int operationSalvageSkillRole(const Player *);
extern ScienceType operationSalvageSkillId(Int);
extern bool operationSalvageHeroDowned(const Object *);
struct SalvageExtraction { ObjectID aircraft=INVALID_ID,target=INVALID_ID,base=INVALID_ID; UnsignedInt ready=0,deadline=0; Int phase=0; Coord3D pickup={}; };
static SalvageExtraction salvageExtraction[3];
static Object *salvageExtractionBase(const Player *p, bool anyEligibleBase = false)
{
    Object *best=nullptr;
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
        if(o->isKindOf(KINDOF_COMMANDCENTER) && !o->isEffectivelyDead() && !o->isDestroyed() &&
           !o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) && !o->testStatus(OBJECT_STATUS_SOLD) &&
           (o->getControllingPlayer()==p || p->getRelationship(o->getTeam())==ALLIES))
        {
            if (anyEligibleBase)
                return o;
            if (!best || o->getID() < best->getID())
                best = o;
        }
    return best;
}
bool operationSalvageExtractionHasBase(const Player *p)
{ return p && TheGameLogic && operationSalvageSkillRole(p)>=0 && salvageExtractionBase(p, true)!=nullptr; }
static bool salvageExtractionReserved(const Object *o)
{
    for(const auto &m:salvageExtraction)if(m.aircraft!=INVALID_ID && m.target==o->getID())return true;
    return false;
}
static Object *salvageExtractionTarget(const Player *p,const Object *base)
{
    Object *best=nullptr;Real distance=0;
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
    {
        if(!operationSalvageHeroDowned(o) || o->isDestroyed() || o->isEffectivelyDead() || o->isContained() ||
           salvageExtractionReserved(o) || (o->getControllingPlayer()!=p && p->getRelationship(o->getTeam())!=ALLIES))continue;
        const Real dx=o->getPosition()->x-base->getPosition()->x,dy=o->getPosition()->y-base->getPosition()->y;
        const Real d=dx*dx+dy*dy;
        if(!best || d<distance || (d==distance && o->getID()<best->getID())){best=o;distance=d;}
    }
    return best;
}
Int operationSalvageExtractionSeconds(const Player *p)
{
    const Int r=operationSalvageSkillRole(p);
    if(r<0 || r>=3 || !p->hasScience(operationSalvageSkillId(17)))return -1;
    const auto &m=salvageExtraction[r];const UnsignedInt now=TheGameLogic->getFrame();
    if(m.aircraft!=INVALID_ID)return -2;
    if(m.ready>now)return Int((m.ready-now+LOGICFRAMES_PER_SECOND-1)/LOGICFRAMES_PER_SECOND);
    Object *base=salvageExtractionBase(p);
    return base && salvageExtractionTarget(p,base)?0:-3;
}
Int operationSalvageExtractionPercent(const Player *p)
{
    const Int r=operationSalvageSkillRole(p);
    if(r<0 || r>=3)return -1;
    const auto &m=salvageExtraction[r];const UnsignedInt now=TheGameLogic->getFrame(),duration=180*LOGICFRAMES_PER_SECOND;
    return m.ready<=now?100:Int(100-(std::min)(duration,m.ready-now)*100/duration);
}
bool operationSalvageActivateExtraction(Player *p)
{
    if(operationSalvageExtractionSeconds(p)!=0)return false;
    const Int r=operationSalvageSkillRole(p);
    Object *base=salvageExtractionBase(p),*target=salvageExtractionTarget(p,base);
    const ThingTemplate *templ=TheThingFactory->findTemplate(AsciiString("AirF_AmericaVehicleChinook"));
    if(!templ || !base || !target)return false;
    Object *air=TheThingFactory->newObject(templ,p->getDefaultTeam());
    if(!air)return false;
    Coord3D pos=*base->getPosition();pos.z=TheTerrainLogic->getGroundHeight(pos.x,pos.y)+80.0f;
    air->setPosition(&pos);
    AsciiString name;name.format("salvage_rescue_%u",(unsigned)air->getID());air->setName(name);
    BodyModuleInterface *body=air->getBodyModule();body->setMaxHealth(body->getMaxHealth()*2.0f,FULLY_HEAL);
    AIUpdateInterface *ai=air->getAI();
    if(!ai){TheGameLogic->destroyObject(air);return false;}
    auto &m=salvageExtraction[r];m.aircraft=air->getID();m.target=target->getID();m.base=base->getID();
    const UnsignedInt now=TheGameLogic->getFrame();m.ready=now+180*LOGICFRAMES_PER_SECOND;m.deadline=now+90*LOGICFRAMES_PER_SECOND;m.phase=0;m.pickup=*target->getPosition();
    target->clearDisabled(DISABLED_PARALYZED);
    ai->aiMoveToPosition(target->getPosition(),CMD_FROM_SCRIPT);
    return true;
}

static UnsignedInt salvageAmmoReady[3]={};
static UnsignedInt salvageAmmoActive[3]={};
struct SalvageBurn { ObjectID victim, source; UnsignedInt next; Int remaining; Real damage; };
static std::vector<SalvageBurn> salvageBurns;
Int operationSalvageAmmoSeconds(const Player *p,Int skill)
{
    const Int role=operationSalvageSkillRole(p);
    if(role<=0 || skill!=13+role || !p->hasScience(operationSalvageSkillId(skill)))return -1;
    const UnsignedInt now=TheGameLogic->getFrame();
    if(salvageAmmoActive[role]>now)return -2-Int((salvageAmmoActive[role]-now+LOGICFRAMES_PER_SECOND-1)/LOGICFRAMES_PER_SECOND);
    return salvageAmmoReady[role]>now?Int((salvageAmmoReady[role]-now+LOGICFRAMES_PER_SECOND-1)/LOGICFRAMES_PER_SECOND):0;
}
// Native button clock expects elapsed recharge percentage, not seconds.
Int operationSalvageAmmoPercentReady(const Player *p,Int skill)
{
    const Int role=operationSalvageSkillRole(p);
    if(role<=0 || role>=3 || skill!=13+role || !p->hasScience(operationSalvageSkillId(skill)))return -1;
    const UnsignedInt now=TheGameLogic->getFrame();
    const UnsignedInt ready=salvageAmmoReady[role];
    if(ready<=now)return 100;
    const UnsignedInt duration=120*LOGICFRAMES_PER_SECOND;
    const UnsignedInt remaining=ready-now;
    return remaining>=duration ? 0 : Int((duration-remaining)*100/duration);
}
bool operationSalvageAmmoActive(const Object *hero,Int skill)
{
    if(!hero || !hero->getName().startsWithNoCase("salvage_hero_"))return false;
    return operationSalvageAmmoSeconds(hero->getControllingPlayer(),skill)<-1;
}
bool operationSalvageActivateAmmo(const Player *p,Int skill)
{
    if(operationSalvageAmmoSeconds(p,skill)!=0)return false;
    const Int role=skill-13;
    const UnsignedInt now=TheGameLogic->getFrame();
    salvageAmmoActive[role]=now+20*LOGICFRAMES_PER_SECOND;
    salvageAmmoReady[role]=now+120*LOGICFRAMES_PER_SECOND;
    return true;
}
void operationSalvageBurn(Object *victim,const Object *source,Real damage)
{
    if(!victim || !source || victim->isEffectivelyDead() || damage<=0)return;
    for(auto &b:salvageBurns)
        if(b.victim==victim->getID()) {b.remaining=3;b.damage=damage;b.source=source->getID();return;}
    salvageBurns.push_back({victim->getID(),source->getID(),TheGameLogic->getFrame()+LOGICFRAMES_PER_SECOND,3,damage});
}
static void operationSalvageBurnTick()
{
    const UnsignedInt now=TheGameLogic->getFrame();
    for(size_t i=0;i<salvageBurns.size();)
    {
        auto &b=salvageBurns[i];
        Object *victim=TheGameLogic->findObjectByID(b.victim);
        if(!victim || victim->isEffectivelyDead() || b.remaining<=0)
        {salvageBurns.erase(salvageBurns.begin()+i);continue;}
        if(now>=b.next)
        {
            DamageInfo hit;
            hit.in.m_sourceID=b.source;hit.in.m_damageType=DAMAGE_UNRESISTABLE;
            hit.in.m_deathType=DEATH_BURNED;hit.in.m_damageFXOverride=DAMAGE_FLAME;hit.in.m_amount=b.damage;
            if(Object *source=TheGameLogic->findObjectByID(b.source))
                if(source->getControllingPlayer())hit.in.m_sourcePlayerMask=source->getControllingPlayer()->getPlayerMask();
            victim->attemptDamage(&hit);
            --b.remaining;b.next+=LOGICFRAMES_PER_SECOND;
        }
        ++i;
    }
}
static void xferSalvageScenarioState(Xfer *xfer, bool rebuildTimers=true, bool expansionState=true,bool dockState=true,bool searchState=true,bool economyState=true,bool travelState=true,bool ammoState=true,bool extractionState=true)
{
	const bool load=xfer->getXferMode()==XFER_LOAD;
    if(rebuildTimers)
        for(auto &retry:salvageBuildRetryFrame)xfer->xferUnsignedInt(&retry);
    else if(load)
        for(auto &retry:salvageBuildRetryFrame)retry=0;
	UnsignedInt count=(UnsignedInt)salvagePreviewPoints.size();
	xfer->xferUnsignedInt(&count);if(count>4096)throw SC_INVALID_DATA;
	if(load)salvagePreviewPoints.resize(count);
	for(auto &point:salvagePreviewPoints)
	{ xfer->xferAsciiString(&point.name);xfer->xferCoord3D(&point.pos); }
	count=(UnsignedInt)salvageRoadRoutes.size();
	xfer->xferUnsignedInt(&count);if(count>4096)throw SC_INVALID_DATA;
	if(load)salvageRoadRoutes.resize(count);
	for(auto &route:salvageRoadRoutes)
	{
		UnsignedInt size=(UnsignedInt)route.size();
		xfer->xferUnsignedInt(&size);if(size<2 || size>4096)throw SC_INVALID_DATA;
		if(load)route.resize(size);
		for(auto &point:route)xfer->xferCoord3D(&point);
	}
	count=(UnsignedInt)salvageRoadAgents.size();
	xfer->xferUnsignedInt(&count);if(count>100000)throw SC_INVALID_DATA;
	if(load)salvageRoadAgents.resize(count);
	for(auto &agent:salvageRoadAgents)
	{
		xfer->xferObjectID(&agent.id);xfer->xferInt(&agent.route);
		xfer->xferInt(&agent.next);xfer->xferInt(&agent.direction);
		xfer->xferCoord3D(&agent.lastPos);xfer->xferUnsignedInt(&agent.lastProgress);
		Bool ordered=agent.ordered;xfer->xferBool(&ordered);if(load)agent.ordered=ordered;
		if(agent.route<0 || (size_t)agent.route>=salvageRoadRoutes.size() ||
			(agent.direction!=1 && agent.direction!=-1))throw SC_INVALID_DATA;
	}
    if (expansionState)
    {
        xfer->xferUnsignedInt(&salvageExpansionNextAttempt);
        count=(UnsignedInt)salvageExpansionSites.size();
        xfer->xferUnsignedInt(&count);if(count>4096)throw SC_INVALID_DATA;
        if(load)salvageExpansionSites.resize(count);
        for(auto &site:salvageExpansionSites)
        {
            xfer->xferCoord3D(&site.center);xfer->xferCoord3D(&site.target);
            xfer->xferObjectID(&site.builder);xfer->xferObjectID(&site.foundation);
            xfer->xferInt(&site.stage);xfer->xferUnsignedInt(&site.deadline);
            xfer->xferBool(&site.targetChosen);
            if(dockState)
            {
                xfer->xferObjectID(&site.dock);xfer->xferReal(&site.angle);
                for(auto &plot:site.plots)xfer->xferCoord3D(&plot);
            }
            else if(load){site.dock=INVALID_ID;site.angle=0;for(auto &plot:site.plots)plot=site.center;}
            if(site.stage < -1 || site.stage > 5)throw SC_INVALID_DATA;
        }
    }
    else if(load){salvageExpansionSites.clear();salvageExpansionNextAttempt=0;}
    if(searchState)
    {
        count=(UnsignedInt)salvageExpansionSearches.size();
        xfer->xferUnsignedInt(&count);if(count>4096)throw SC_INVALID_DATA;
        if(load)salvageExpansionSearches.resize(count);
        for(auto &search:salvageExpansionSearches)
        {
            xfer->xferObjectID(&search.builder);
            xfer->xferCoord3D(&search.origin);
            UnsignedInt docks=(UnsignedInt)search.docks.size();
            xfer->xferUnsignedInt(&docks);if(docks>4096)throw SC_INVALID_DATA;
            if(load)search.docks.resize(docks);
            for(auto &dock:search.docks)xfer->xferObjectID(&dock);
            xfer->xferInt(&search.dockCursor);xfer->xferInt(&search.supplyCursor);
            xfer->xferInt(&search.stage);xfer->xferInt(&search.plotCursor);
            for(auto &plot:search.plots)xfer->xferCoord3D(&plot);
            if(search.dockCursor<0 || (size_t)search.dockCursor>search.docks.size() ||
                search.supplyCursor<0 || search.stage<0 || search.stage>5 ||
                search.plotCursor<0 || search.plotCursor>81)throw SC_INVALID_DATA;
        }
    }
    else if(load)salvageExpansionSearches.clear();
    if(economyState)
    {
        auto &job=salvageEconomyJob;
        xfer->xferObjectID(&job.builder);xfer->xferInt(&job.kind);
        xfer->xferInt(&job.cursor);xfer->xferBool(&job.targetChosen);
        xfer->xferCoord3D(&job.origin);xfer->xferCoord3D(&job.target);
        xfer->xferReal(&job.angle);xfer->xferUnsignedInt(&job.deadline);
        xfer->xferUnsignedInt(&job.retry);xfer->xferInt(&salvageEconomyReserve);
        if(job.kind<0 || job.kind>2 || job.cursor<0 || job.cursor>1089 ||
            salvageEconomyReserve<0)throw SC_INVALID_DATA;
    }
    else if(load){salvageEconomyJob={};salvageEconomyReserve=0;}
    if(travelState)
    {
        count=(UnsignedInt)salvageTravelStates.size();
        xfer->xferUnsignedInt(&count);if(count>100000)throw SC_INVALID_DATA;
        auto transfer=[&](SalvageTravelState &state)
        {
            xfer->xferCoord3D(&state.lastPos);xfer->xferCoord3D(&state.bestPos);xfer->xferCoord3D(&state.detour);
            xfer->xferUnsignedInt(&state.lastProgress);xfer->xferUnsignedInt(&state.detourUntil);
            xfer->xferInt(&state.attempts);
            if(state.attempts<0 || state.attempts>100000)throw SC_INVALID_DATA;
        };
        if(load)
        {
            salvageTravelStates.clear();
            for(UnsignedInt i=0;i<count;++i)
            {
                ObjectID id=INVALID_ID;xfer->xferObjectID(&id);
                if(id==INVALID_ID || salvageTravelStates.count(id))throw SC_INVALID_DATA;
                transfer(salvageTravelStates[id]);
            }
        }
        else for(auto &entry:salvageTravelStates)
        {
            ObjectID id=entry.first;xfer->xferObjectID(&id);transfer(entry.second);
        }
    }
    else if(load)salvageTravelStates.clear();
    if(ammoState)
    {
        for(Int i=0;i<3;++i){xfer->xferUnsignedInt(&salvageAmmoReady[i]);xfer->xferUnsignedInt(&salvageAmmoActive[i]);}
        UnsignedInt n=(UnsignedInt)salvageBurns.size();xfer->xferUnsignedInt(&n);
        if(n>100000)throw SC_INVALID_DATA;
        if(load)salvageBurns.resize(n);
        for(auto &b:salvageBurns)
        {xfer->xferObjectID(&b.victim);xfer->xferObjectID(&b.source);xfer->xferUnsignedInt(&b.next);xfer->xferInt(&b.remaining);xfer->xferReal(&b.damage);}
    }
    else if(load){for(Int i=0;i<3;++i)salvageAmmoReady[i]=salvageAmmoActive[i]=0;salvageBurns.clear();}
    if(extractionState){for(auto &m:salvageExtraction){xfer->xferObjectID(&m.aircraft);xfer->xferObjectID(&m.target);xfer->xferObjectID(&m.base);xfer->xferUnsignedInt(&m.ready);xfer->xferUnsignedInt(&m.deadline);xfer->xferInt(&m.phase);xfer->xferCoord3D(&m.pickup);if(m.phase<0 || m.phase>2)throw SC_INVALID_DATA;}}
    else if(load){for(auto &m:salvageExtraction)m=SalvageExtraction{};}
}
static Real salvageRoadDistance(const Coord3D &a,const Coord3D &b)
{
	const Real dx=a.x-b.x,dy=a.y-b.y;return dx*dx+dy*dy;
}
// Only check short, legal local detours. No teleporting, extra speed,
// terrain edits, or asynchronous pathfinding. The ID and attempt number
// spread blocked units over different escape directions.
static bool salvageDetourPoint(Object *unit,Int attempt,Coord3D &result)
{
    auto *path=TheAI->pathfinder();
    const auto &loco=unit->getAI()->getLocomotorSet();
    const Coord3D from=*unit->getPosition();
    const Real radius=unit->getGeometryInfo().getBoundingCircleRadius();
    const Real distance=(std::max)(55.0f,radius*3.0f+25.0f);
    Region3D extent;TheTerrainLogic->getExtent(&extent);
    static const Real dirs[8][2]={{1,0},{0.7071f,0.7071f},{0,1},{-0.7071f,0.7071f},
        {-1,0},{-0.7071f,-0.7071f},{0,-1},{0.7071f,-0.7071f}};
    const Int start=((UnsignedInt)unit->getID()+3*(UnsignedInt)attempt)%8;
    bool haveFallback=false;Coord3D fallback={};
    for(Int i=0;i<8;++i)
    {
        const Int index=(start+i)%8;
        Coord3D p={from.x+dirs[index][0]*distance,from.y+dirs[index][1]*distance,0};
        if(p.x<extent.lo.x+radius+10 || p.y<extent.lo.y+radius+10 ||
           p.x>extent.hi.x-radius-10 || p.y>extent.hi.y-radius-10 ||
           TheTerrainLogic->isUnderwater(p.x,p.y))continue;
        p.z=TheTerrainLogic->getGroundHeight(p.x,p.y);
        if(!path->clientSafeQuickDoesPathExist(loco,&from,&p))continue;
        const bool direct=path->isGroundPathPassable(false,from,unit->getLayer(),p,1);
        PartitionFilterOnMap onMap;
        PartitionFilter *filters[]={&onMap,nullptr};
        SimpleObjectIterator *iter=ThePartitionManager->iterateObjectsInRange(
            &p,radius+12.0f,FROM_BOUNDINGSPHERE_2D,filters,ITER_FASTEST);
        MemoryPoolObjectHolder hold(iter);
        bool blocked=false;
        for(Object *other=iter->first();other;other=iter->next())
        {
            if(other==unit || other->isEffectivelyDead() || other->isDestroyed() || other->isContained() ||
               other->isAirborneTarget() || !(other->isKindOf(KINDOF_STRUCTURE) ||
               other->isKindOf(KINDOF_VEHICLE) || other->isKindOf(KINDOF_INFANTRY)))continue;
            const Real clear=radius+other->getGeometryInfo().getBoundingCircleRadius()+8.0f;
            if(salvageRoadDistance(p,*other->getPosition())<clear*clear){blocked=true;break;}
        }
        if(!blocked)
        {
            if(direct){result=p;return true;}
            if(!haveFallback){fallback=p;haveFallback=true;}
        }
    }
    if(haveFallback){result=fallback;return true;}
    return false;
}
static bool salvageRecoverTravel(Object *unit,const Coord3D *goal=nullptr)
{
    auto *ai=unit->getAI();
    const UnsignedInt frame=TheGameLogic->getFrame();
    const Coord3D pos=*unit->getPosition();
    auto insertion=salvageTravelStates.emplace(unit->getID(),SalvageTravelState{pos,pos,{},frame,0,0});
    auto &state=insertion.first->second;
    if(state.detourUntil)
    {
        if(frame<state.detourUntil && salvageRoadDistance(pos,state.detour)>18.0f*18.0f)return true;
        // Resume patrol, construction or combat via its ordinary controller.
        salvageTravelTrace(unit,"resume",state.detour,state.attempts);
        state.detourUntil=0;state.lastPos=pos;state.lastProgress=frame;
        ai->aiIdle(CMD_FROM_AI);
        return false;
    }
    // Tolerate turns, stopping to let other vehicles pass and modest movement.
    // Meaningful movement resets the retry counter, not tiny rocking/jitter.
    if(salvageRoadDistance(pos,state.lastPos)>25.0f*25.0f)
    {
        state.lastPos=pos;state.lastProgress=frame;
        // A dozer that moves away and then drives back into the same
        // obstruction has not made net progress toward the actual plot.
        if((!goal && salvageRoadDistance(pos,state.bestPos)>100.0f*100.0f) ||
           (goal && Sqrt(salvageRoadDistance(state.bestPos,*goal))-
           Sqrt(salvageRoadDistance(pos,*goal))>25.0f))
        {state.bestPos=pos;state.attempts=0;}
    }
    if(frame-state.lastProgress<8*LOGICFRAMES_PER_SECOND)return false;
    state.lastProgress=frame;state.lastPos=pos;
    ++state.attempts;
    Coord3D detour;
    if(salvageDetourPoint(unit,state.attempts,detour))
    {
        state.detour=detour;state.detourUntil=frame+6*LOGICFRAMES_PER_SECOND;
        ai->aiMoveToPosition(&state.detour,CMD_FROM_AI);
        salvageTravelTrace(unit,"detour",state.detour,state.attempts);
        return true;
    }
    // Even in a boxed-in position, release a stale path so the normal native
    // controller can try again when its neighbours move.
    ai->aiIdle(CMD_FROM_AI);
    salvageTravelTrace(unit,"retry",pos,state.attempts);
    return false;
}
static Int salvageRoadPatrolCapacity(const std::vector<Coord3D> &points)
{
	Real length = 0;
	for (size_t i = 0; i < points.size(); ++i)
	{
		if (TheTerrainLogic->getLayerForDestination(&points[i]) != LAYER_GROUND)
			return 1; // Keep bridge decks clear of opposing patrol traffic.
		if (i > 0) length += Sqrt(salvageRoadDistance(points[i - 1], points[i]));
	}
	const Real spacing = 145.0f;
	return (std::min)(10, 1 + (Int)(length / spacing));
}

static void salvagePreviewRoadPatrols(Object *anchor, Player *enemy)
{
    const auto &army=salvageEnemyArmy(enemy);
	salvageRoadRoutes.clear();salvageRoadAgents.clear();
	std::vector<SalvageRoadNode> nodes;
	const bool chinaFive = TheGlobalData->m_mapName.endsWithNoCase("Maps\\MD_CHI05\\MD_CHI05.map");
	auto isDirtRoad = [](const AsciiString &type) {
		return type.compareNoCase("GravelRoad") == 0 || type.startsWithNoCase("Dirt");
	};
	Pathfinder *path=TheAI->pathfinder();
	const auto &loco=anchor->getAI()->getLocomotorSet();
	Region3D extent;TheTerrainLogic->getExtent(&extent);
	auto nodeFor=[&](const Coord3D &p,AsciiString type)->Int {
		for(Int i=0;i<(Int)nodes.size();++i)
			if(salvageRoadDistance(nodes[i].pos,p)<8.0f*8.0f)return i;
		nodes.push_back({p,type,{}});return (Int)nodes.size()-1;
	};
	auto link=[&](Int i,Int j) {
		if(i==j || i<0 || j<0)return;
		for(Int other:nodes[i].edges)if(other==j)return;
		if(!path->isGroundPathPassable(false,nodes[i].pos,LAYER_GROUND,nodes[j].pos,1))return;
		nodes[i].edges.push_back(j);nodes[j].edges.push_back(i);
	};
	for(MapObject *m=MapObject::getFirstMapObject();m;m=m->getNext())
	{
		MapObject *next=m->getNext();
		if(!m->getFlag(FLAG_ROAD_POINT1)||!next||!next->getFlag(FLAG_ROAD_POINT2))continue;
		if (chinaFive && m->getName().compareNoCase("TrainTrack") == 0) continue;
		const Coord3D &a=*m->getLocation(),&b=*next->getLocation();
		const Real length=(Real)Sqrt(salvageRoadDistance(a,b));
		if(length<20)continue;
		const Int steps=(Int)(length/75.0f)+1;
		Int previous=-1;
		for(Int j=0;j<=steps;++j)
		{
			const Real f=(Real)j/steps;
			Coord3D p={a.x+(b.x-a.x)*f,a.y+(b.y-a.y)*f,0};
			if(p.x<extent.lo.x+30||p.y<extent.lo.y+30||p.x>extent.hi.x-30||p.y>extent.hi.y-30||
				salvageRoadDistance(p,*anchor->getPosition())<240.0f*240.0f||TheTerrainLogic->isUnderwater(p.x,p.y))
				{previous=-1;continue;}
			p.z=TheTerrainLogic->getGroundHeight(p.x,p.y);
			if(!path->clientSafeQuickDoesPathExist(loco,anchor->getPosition(),&p))
				{previous=-1;continue;}
			const Int index=nodeFor(p,m->getName());
			link(previous,index);previous=index;
		}
	}
	// Iron Gorge: user-marked painted tracks, sampled from the 4000-unit terrain export.
	if (chinaFive)
	{
		const std::vector<Coord3D> markedTracks[] = {
			{{1155,3505,0},{1165,3505,0},{1175,3505,0},{1175,3495,0},{1185,3495,0},{1195,3495,0},{1195,3485,0},{1205,3485,0},{1205,3475,0},{1215,3475,0},{1225,3475,0},{1235,3475,0},{1235,3465,0},{1245,3465,0},{1255,3465,0},{1265,3465,0},{1275,3455,0},{1285,3455,0},{1295,3455,0},{1305,3455,0},{1315,3445,0},{1325,3445,0},{1325,3435,0},{1335,3435,0},{1345,3435,0},{1355,3435,0},{1365,3435,0},{1365,3425,0},{1375,3425,0},{1385,3425,0},{1385,3415,0},{1395,3415,0},{1405,3405,0},{1415,3405,0},{1425,3405,0},{1435,3405,0},{1445,3405,0}},
			{{2325,3495,0},{2315,3495,0},{2305,3495,0},{2305,3505,0},{2295,3505,0},{2295,3515,0},{2285,3515,0},{2275,3515,0},{2275,3525,0},{2265,3525,0},{2255,3525,0},{2245,3525,0},{2235,3535,0},{2225,3535,0},{2215,3535,0},{2215,3545,0},{2205,3545,0},{2195,3555,0},{2185,3555,0},{2175,3555,0},{2175,3545,0},{2165,3545,0},{2155,3545,0},{2145,3545,0},{2135,3545,0},{2125,3545,0},{2115,3545,0},{2105,3545,0},{2095,3545,0},{2095,3555,0},{2085,3555,0},{2085,3565,0},{2085,3575,0},{2075,3575,0},{2075,3585,0},{2075,3595,0},{2065,3595,0},{2065,3605,0},{2055,3605,0},{2045,3605,0},{2045,3615,0},{2035,3615,0},{2025,3615,0},{2015,3615,0},{2005,3615,0},{1995,3615,0},{1995,3605,0},{1985,3605,0},{1975,3595,0},{1965,3595,0},{1955,3585,0},{1945,3575,0},{1935,3575,0},{1925,3565,0},{1915,3555,0},{1905,3555,0},{1905,3545,0},{1895,3545,0},{1885,3535,0},{1875,3525,0},{1865,3525,0},{1855,3515,0},{1845,3515,0},{1835,3515,0},{1825,3515,0},{1815,3515,0},{1805,3515,0},{1795,3515,0},{1785,3515,0},{1775,3515,0},{1765,3505,0},{1755,3505,0},{1745,3505,0},{1735,3505,0},{1725,3505,0},{1715,3505,0},{1705,3505,0},{1695,3505,0},{1685,3505,0},{1675,3505,0},{1665,3505,0},{1655,3505,0},{1645,3505,0},{1635,3505,0},{1635,3515,0},{1625,3515,0},{1615,3515,0},{1605,3515,0},{1595,3515,0},{1585,3515,0},{1575,3505,0},{1565,3505,0},{1555,3495,0},{1545,3495,0},{1535,3485,0},{1525,3485,0},{1515,3475,0},{1505,3465,0},{1495,3465,0},{1495,3455,0},{1485,3455,0},{1475,3445,0},{1465,3435,0},{1465,3425,0},{1455,3425,0},{1455,3415,0},{1455,3405,0},{1445,3405,0}},
			{{2325,3495,0},{2335,3495,0},{2345,3495,0},{2355,3495,0},{2365,3495,0},{2375,3485,0},{2385,3485,0},{2395,3485,0},{2405,3485,0},{2415,3475,0},{2415,3465,0},{2425,3465,0},{2425,3455,0},{2435,3455,0},{2435,3445,0},{2435,3435,0},{2435,3425,0},{2445,3425,0},{2445,3415,0},{2445,3405,0},{2445,3395,0},{2445,3385,0},{2445,3375,0},{2445,3365,0},{2445,3355,0},{2455,3345,0},{2455,3335,0},{2455,3325,0},{2465,3315,0},{2475,3315,0},{2475,3325,0},{2485,3325,0},{2485,3335,0},{2495,3335,0},{2505,3335,0},{2505,3345,0},{2515,3345,0},{2525,3345,0},{2525,3355,0},{2535,3355,0},{2545,3355,0},{2555,3355,0},{2555,3365,0},{2565,3365,0},{2575,3365,0},{2585,3365,0},{2595,3365,0},{2595,3355,0},{2605,3355,0},{2605,3345,0},{2605,3335,0},{2615,3335,0},{2615,3325,0},{2615,3315,0},{2625,3315,0},{2625,3305,0},{2625,3295,0},{2635,3295,0},{2635,3285,0},{2635,3275,0},{2645,3275,0},{2645,3265,0},{2645,3255,0},{2655,3255,0},{2655,3245,0},{2665,3235,0},{2675,3225,0},{2685,3225,0},{2685,3215,0},{2695,3215,0},{2705,3205,0},{2715,3205,0},{2715,3195,0},{2725,3195,0},{2735,3195,0},{2735,3185,0},{2745,3185,0},{2755,3185,0},{2765,3185,0},{2765,3175,0},{2775,3175,0},{2785,3165,0},{2795,3155,0},{2805,3155,0},{2805,3145,0},{2815,3145,0},{2825,3145,0},{2825,3135,0},{2835,3135,0},{2845,3135,0},{2855,3135,0},{2865,3135,0},{2865,3125,0},{2875,3125,0},{2885,3125,0},{2895,3125,0},{2905,3125,0},{2915,3125,0},{2925,3125,0},{2935,3125,0},{2945,3125,0},{2955,3125,0}},
			{{2325,3495,0},{2325,3485,0},{2325,3475,0},{2325,3465,0},{2325,3455,0},{2325,3445,0},{2325,3435,0},{2325,3425,0},{2325,3415,0},{2325,3405,0},{2325,3395,0},{2325,3385,0},{2315,3375,0},{2315,3365,0},{2305,3365,0},{2295,3365,0},{2285,3365,0},{2275,3365,0}},
			{{2735,3485,0},{2745,3485,0},{2755,3485,0},{2755,3475,0},{2765,3475,0},{2775,3475,0},{2785,3475,0},{2795,3465,0},{2805,3465,0},{2815,3465,0},{2825,3465,0},{2825,3455,0},{2835,3455,0},{2845,3455,0},{2855,3455,0},{2855,3445,0},{2865,3445,0},{2875,3445,0},{2875,3435,0},{2875,3425,0},{2875,3415,0},{2875,3405,0},{2875,3395,0},{2875,3385,0},{2875,3375,0},{2875,3365,0},{2875,3355,0},{2865,3345,0},{2865,3335,0},{2865,3325,0},{2865,3315,0},{2865,3305,0},{2865,3295,0},{2875,3295,0},{2875,3285,0},{2875,3275,0},{2885,3275,0},{2885,3265,0},{2895,3265,0},{2895,3255,0},{2905,3255,0},{2915,3245,0},{2925,3245,0},{2935,3245,0},{2945,3245,0},{2955,3245,0},{2965,3245,0},{2965,3235,0},{2965,3225,0},{2975,3225,0},{2985,3215,0}},
			{{1445,3405,0},{1445,3395,0},{1445,3385,0},{1445,3375,0},{1455,3365,0},{1455,3355,0},{1455,3345,0},{1465,3335,0},{1465,3325,0},{1465,3315,0},{1465,3305,0},{1465,3295,0},{1465,3285,0},{1465,3275,0},{1465,3265,0},{1465,3255,0},{1465,3245,0},{1465,3235,0},{1465,3225,0},{1465,3215,0},{1465,3205,0},{1455,3195,0},{1455,3185,0},{1455,3175,0},{1445,3165,0},{1445,3155,0},{1445,3145,0},{1435,3135,0},{1435,3125,0},{1425,3115,0},{1425,3105,0},{1415,3095,0},{1415,3085,0},{1415,3075,0},{1405,3075,0},{1405,3065,0},{1405,3055,0},{1405,3045,0}},
			{{2275,3365,0},{2275,3375,0},{2265,3375,0},{2255,3375,0},{2245,3375,0},{2235,3375,0},{2225,3375,0},{2215,3375,0},{2215,3365,0},{2215,3355,0}},
			{{2275,3365,0},{2275,3355,0},{2265,3355,0},{2255,3355,0},{2245,3355,0},{2235,3355,0},{2225,3355,0},{2215,3355,0}},
			{{2215,3355,0},{2205,3355,0},{2205,3345,0},{2195,3345,0},{2185,3345,0}},
			{{3375,3325,0},{3365,3325,0},{3355,3325,0},{3345,3325,0},{3335,3325,0},{3325,3325,0},{3325,3335,0},{3315,3335,0},{3305,3345,0},{3305,3355,0},{3295,3355,0},{3285,3365,0},{3275,3365,0},{3265,3365,0},{3265,3375,0},{3255,3375,0},{3245,3375,0},{3235,3375,0},{3225,3375,0},{3215,3375,0},{3215,3365,0},{3205,3365,0},{3195,3365,0},{3195,3355,0},{3185,3355,0},{3175,3345,0},{3165,3345,0},{3165,3335,0},{3155,3335,0},{3155,3325,0},{3145,3325,0},{3135,3315,0},{3125,3315,0},{3125,3305,0},{3115,3305,0},{3105,3305,0},{3105,3295,0},{3095,3295,0},{3085,3295,0},{3085,3285,0},{3075,3285,0},{3065,3285,0},{3065,3275,0},{3055,3275,0},{3055,3265,0},{3045,3265,0},{3045,3255,0},{3035,3255,0},{3035,3245,0},{3035,3235,0},{3025,3235,0},{3025,3225,0},{3015,3225,0},{3005,3225,0},{2995,3215,0},{2985,3215,0}},
			{{2985,3215,0},{2975,3205,0},{2975,3195,0},{2975,3185,0},{2975,3175,0},{2975,3165,0},{2975,3155,0},{2965,3145,0},{2965,3135,0},{2965,3125,0},{2955,3125,0}},
			{{2955,3125,0},{2955,3115,0},{2955,3105,0},{2955,3095,0},{2955,3085,0},{2945,3085,0},{2945,3075,0},{2945,3065,0},{2935,3065,0},{2935,3055,0},{2925,3045,0},{2925,3035,0},{2915,3035,0},{2915,3025,0},{2905,3025,0},{2905,3015,0},{2895,3015,0},{2895,3005,0},{2885,2995,0},{2885,2985,0},{2875,2985,0},{2875,2975,0},{2875,2965,0},{2875,2955,0},{2875,2945,0},{2865,2945,0},{2865,2935,0},{2865,2925,0},{2855,2915,0},{2855,2905,0},{2855,2895,0}},
			{{1795,3055,0},{1805,3055,0},{1815,3055,0},{1825,3055,0},{1835,3055,0},{1845,3055,0},{1855,3055,0},{1865,3055,0},{1875,3045,0},{1885,3045,0},{1895,3045,0},{1905,3045,0}},
			{{2305,3055,0},{2295,3055,0},{2285,3055,0},{2275,3055,0},{2265,3055,0},{2255,3055,0},{2245,3055,0},{2235,3055,0},{2225,3055,0},{2225,3045,0},{2215,3045,0},{2205,3045,0},{2195,3045,0},{2185,3045,0},{2175,3045,0},{2165,3045,0},{2155,3045,0},{2145,3055,0},{2135,3055,0},{2125,3055,0},{2115,3055,0},{2105,3055,0},{2095,3055,0},{2085,3055,0},{2075,3055,0},{2065,3055,0},{2055,3055,0},{2045,3055,0},{2035,3055,0},{2035,3045,0},{2025,3045,0},{2015,3045,0},{2005,3045,0},{1995,3045,0},{1985,3045,0},{1975,3045,0},{1965,3045,0},{1955,3055,0},{1945,3055,0},{1935,3055,0},{1925,3055,0},{1915,3045,0},{1905,3045,0}},
			{{1405,3045,0},{1395,3045,0},{1385,3045,0},{1385,3035,0},{1375,3035,0},{1375,3025,0},{1365,3015,0},{1355,3005,0},{1345,2995,0},{1345,2985,0},{1335,2985,0},{1335,2975,0},{1325,2975,0},{1315,2975,0},{1305,2965,0},{1295,2965,0},{1285,2965,0},{1275,2965,0},{1265,2965,0},{1255,2965,0},{1245,2965,0},{1245,2975,0},{1235,2975,0},{1225,2975,0},{1215,2975,0},{1215,2985,0},{1205,2985,0},{1195,2985,0},{1185,2995,0},{1175,2995,0},{1165,2995,0},{1155,2995,0},{1155,3005,0},{1145,3005,0},{1135,3005,0},{1125,3005,0},{1125,3015,0},{1115,3015,0},{1105,3015,0},{1095,3015,0},{1085,3015,0},{1075,3015,0},{1065,3015,0}},
			{{1405,3045,0},{1415,3035,0},{1425,3025,0},{1425,3015,0},{1435,3015,0},{1435,3005,0},{1435,2995,0},{1445,2995,0},{1445,2985,0},{1455,2985,0},{1455,2975,0},{1465,2975,0},{1465,2965,0},{1475,2965,0},{1475,2955,0},{1485,2955,0},{1495,2955,0},{1495,2945,0},{1505,2945,0},{1505,2935,0},{1515,2935,0},{1525,2935,0},{1525,2925,0},{1535,2925,0},{1545,2925,0},{1545,2915,0},{1545,2905,0},{1545,2895,0}},
			{{1905,3045,0},{1905,3035,0},{1905,3025,0},{1915,3015,0},{1915,3005,0},{1915,2995,0},{1925,2995,0},{1925,2985,0},{1925,2975,0},{1925,2965,0},{1925,2955,0},{1925,2945,0},{1925,2935,0},{1925,2925,0},{1925,2915,0},{1925,2905,0},{1925,2895,0}},
			{{2445,2975,0},{2455,2965,0},{2465,2955,0},{2465,2945,0},{2475,2945,0},{2485,2945,0},{2485,2935,0},{2495,2935,0},{2495,2925,0},{2495,2915,0},{2495,2905,0},{2495,2895,0},{2505,2885,0}},
			{{1545,2895,0},{1555,2895,0},{1565,2895,0},{1575,2895,0},{1585,2885,0},{1595,2885,0},{1605,2885,0},{1615,2885,0},{1625,2885,0},{1625,2875,0},{1635,2875,0},{1645,2875,0},{1655,2875,0},{1665,2875,0},{1675,2875,0},{1685,2875,0},{1695,2865,0},{1705,2865,0},{1705,2855,0},{1715,2855,0},{1725,2855,0},{1735,2855,0},{1745,2855,0},{1755,2855,0},{1765,2855,0},{1765,2865,0},{1775,2865,0},{1785,2865,0},{1785,2875,0},{1795,2875,0},{1805,2885,0},{1815,2885,0},{1825,2885,0},{1825,2895,0},{1835,2895,0},{1845,2895,0},{1855,2895,0},{1865,2895,0},{1875,2895,0},{1885,2895,0},{1895,2895,0},{1905,2895,0},{1915,2895,0},{1925,2895,0}},
			{{1545,2895,0},{1545,2885,0},{1545,2875,0},{1535,2875,0},{1525,2865,0},{1515,2865,0},{1505,2855,0},{1495,2845,0},{1485,2835,0},{1475,2825,0},{1465,2815,0},{1455,2805,0},{1455,2795,0},{1445,2785,0},{1435,2775,0},{1435,2765,0},{1425,2755,0},{1425,2745,0},{1425,2735,0},{1415,2725,0},{1415,2715,0},{1415,2705,0},{1405,2705,0},{1405,2695,0},{1405,2685,0},{1395,2675,0},{1395,2665,0},{1395,2655,0},{1385,2645,0},{1385,2635,0},{1385,2625,0},{1375,2615,0},{1375,2605,0},{1375,2595,0},{1375,2585,0},{1375,2575,0},{1375,2565,0},{1375,2555,0},{1375,2545,0},{1375,2535,0},{1375,2525,0},{1385,2515,0},{1385,2505,0},{1385,2495,0},{1395,2495,0},{1395,2485,0},{1405,2485,0},{1405,2475,0},{1415,2475,0},{1425,2475,0},{1435,2465,0},{1445,2465,0},{1455,2455,0},{1465,2455,0},{1465,2445,0},{1475,2445,0},{1475,2435,0},{1475,2425,0},{1485,2425,0},{1485,2415,0},{1495,2415,0},{1495,2405,0},{1505,2405,0},{1505,2395,0},{1515,2395,0},{1515,2385,0},{1525,2375,0},{1535,2375,0},{1535,2365,0},{1545,2365,0},{1545,2355,0},{1555,2355,0},{1555,2345,0},{1565,2345,0},{1565,2335,0},{1575,2335,0},{1575,2325,0},{1585,2325,0},{1585,2315,0},{1595,2315,0},{1595,2305,0},{1605,2305,0},{1605,2295,0},{1615,2285,0},{1615,2275,0},{1615,2265,0},{1625,2265,0},{1625,2255,0},{1625,2245,0},{1635,2245,0},{1635,2235,0},{1645,2235,0},{1655,2235,0},{1655,2225,0},{1655,2215,0},{1655,2205,0}},
			{{1925,2895,0},{1925,2885,0},{1935,2875,0},{1935,2865,0},{1935,2855,0},{1945,2845,0},{1955,2835,0},{1965,2835,0},{1965,2825,0},{1975,2825,0},{1985,2815,0},{1995,2815,0},{1995,2805,0},{1995,2795,0}},
			{{2855,2895,0},{2845,2895,0},{2835,2885,0},{2825,2885,0},{2815,2885,0},{2805,2875,0},{2795,2875,0},{2785,2875,0},{2775,2875,0},{2765,2875,0},{2765,2885,0},{2755,2885,0},{2745,2885,0},{2735,2885,0},{2735,2895,0},{2725,2895,0},{2715,2895,0},{2715,2905,0},{2705,2905,0},{2705,2915,0},{2695,2915,0},{2685,2925,0},{2685,2935,0},{2675,2935,0},{2665,2935,0},{2655,2935,0},{2645,2935,0},{2635,2935,0},{2625,2935,0},{2615,2935,0},{2615,2925,0},{2605,2925,0},{2595,2925,0},{2585,2925,0},{2585,2915,0},{2575,2915,0},{2575,2905,0},{2565,2905,0},{2555,2895,0},{2545,2895,0},{2535,2895,0},{2525,2895,0},{2515,2895,0},{2505,2885,0}},
			{{2855,2895,0},{2855,2885,0},{2855,2875,0},{2855,2865,0},{2865,2855,0},{2865,2845,0},{2865,2835,0},{2865,2825,0},{2865,2815,0},{2865,2805,0},{2875,2795,0},{2875,2785,0},{2875,2775,0},{2875,2765,0},{2875,2755,0},{2875,2745,0},{2885,2745,0},{2885,2735,0},{2885,2725,0},{2885,2715,0},{2895,2715,0},{2895,2705,0},{2895,2695,0},{2895,2685,0},{2905,2685,0},{2905,2675,0},{2905,2665,0},{2915,2665,0},{2915,2655,0},{2925,2655,0},{2925,2645,0},{2935,2645,0},{2935,2635,0},{2945,2635,0},{2945,2625,0},{2955,2615,0},{2965,2615,0},{2965,2605,0},{2975,2605,0},{2985,2605,0}},
			{{2505,2885,0},{2505,2875,0}},
			{{2505,2875,0},{2495,2875,0},{2485,2875,0},{2475,2875,0},{2465,2875,0},{2455,2875,0},{2445,2875,0},{2435,2875,0},{2435,2865,0},{2425,2865,0},{2415,2855,0},{2405,2845,0},{2395,2835,0},{2385,2835,0},{2385,2825,0}},
			{{2505,2875,0},{2505,2865,0},{2505,2855,0},{2505,2845,0},{2505,2835,0},{2505,2825,0},{2505,2815,0},{2505,2805,0},{2505,2795,0},{2505,2785,0},{2505,2775,0},{2505,2765,0},{2505,2755,0},{2505,2745,0},{2505,2735,0},{2505,2725,0},{2505,2715,0},{2505,2705,0},{2505,2695,0},{2505,2685,0},{2505,2675,0},{2505,2665,0},{2505,2655,0},{2505,2645,0},{2505,2635,0},{2505,2625,0},{2505,2615,0},{2505,2605,0},{2505,2595,0},{2515,2585,0},{2515,2575,0},{2515,2565,0},{2515,2555,0},{2515,2545,0},{2525,2545,0},{2525,2535,0},{2525,2525,0},{2525,2515,0},{2525,2505,0},{2515,2495,0},{2515,2485,0},{2505,2475,0},{2505,2465,0},{2505,2455,0},{2495,2455,0},{2495,2445,0},{2495,2435,0},{2485,2425,0},{2475,2415,0},{2475,2405,0},{2465,2395,0},{2465,2385,0},{2455,2375,0},{2445,2365,0},{2445,2355,0},{2435,2355,0},{2435,2345,0},{2425,2335,0},{2415,2325,0},{2405,2315,0},{2395,2305,0},{2395,2295,0},{2385,2295,0}},
			{{2385,2825,0},{2375,2825,0},{2365,2825,0},{2355,2825,0},{2345,2825,0},{2345,2815,0},{2335,2815,0},{2325,2815,0},{2315,2815,0},{2305,2815,0},{2295,2815,0},{2285,2815,0},{2275,2815,0},{2265,2815,0},{2255,2815,0},{2245,2815,0},{2235,2815,0},{2225,2815,0},{2215,2815,0},{2205,2815,0},{2195,2815,0}},
			{{2385,2825,0},{2385,2815,0},{2385,2805,0},{2385,2795,0},{2385,2785,0},{2395,2775,0},{2395,2765,0},{2405,2765,0},{2405,2755,0},{2405,2745,0},{2405,2735,0},{2405,2725,0}},
			{{2195,2815,0},{2185,2815,0},{2175,2815,0},{2165,2815,0},{2155,2805,0},{2145,2805,0},{2135,2805,0},{2125,2805,0},{2115,2805,0},{2105,2805,0},{2095,2805,0},{2085,2805,0},{2075,2805,0},{2065,2805,0},{2055,2805,0},{2045,2805,0},{2045,2795,0},{2035,2795,0},{2025,2795,0},{2015,2795,0},{2005,2795,0},{1995,2795,0}},
			{{2195,2815,0},{2195,2805,0},{2195,2795,0},{2195,2785,0},{2205,2775,0},{2215,2775,0},{2215,2765,0},{2225,2765,0},{2225,2755,0},{2235,2755,0},{2235,2745,0},{2235,2735,0},{2235,2725,0},{2235,2715,0},{2235,2705,0},{2235,2695,0},{2235,2685,0},{2225,2675,0},{2215,2675,0},{2205,2675,0},{2195,2675,0},{2185,2675,0},{2175,2675,0},{2165,2675,0}},
			{{1995,2795,0},{1995,2785,0},{1995,2775,0},{1995,2765,0},{1985,2765,0},{1975,2755,0},{1965,2745,0},{1955,2735,0},{1955,2725,0},{1955,2715,0},{1955,2705,0},{1945,2705,0},{1945,2695,0},{1935,2685,0},{1935,2675,0},{1935,2665,0},{1935,2655,0}},
			{{1935,2655,0},{1925,2655,0},{1915,2645,0},{1905,2635,0},{1905,2625,0},{1905,2615,0},{1905,2605,0}},
			{{1935,2655,0},{1945,2655,0},{1955,2655,0},{1965,2655,0},{1975,2655,0},{1985,2655,0},{1995,2655,0},{2005,2655,0},{2015,2655,0},{2025,2655,0},{2035,2655,0},{2045,2655,0},{2055,2655,0},{2065,2655,0},{2075,2655,0},{2085,2655,0},{2095,2645,0},{2105,2645,0},{2115,2645,0}},
			{{2175,2345,0},{2185,2345,0},{2195,2345,0},{2205,2345,0},{2215,2345,0},{2225,2345,0},{2235,2345,0},{2245,2335,0},{2255,2335,0},{2265,2335,0},{2275,2325,0},{2275,2315,0},{2285,2315,0},{2285,2305,0},{2295,2305,0},{2295,2295,0},{2305,2295,0},{2305,2285,0},{2315,2285,0},{2325,2285,0},{2335,2285,0},{2345,2285,0},{2345,2295,0},{2355,2295,0},{2365,2295,0},{2375,2295,0},{2385,2295,0}},
			{{2385,2295,0},{2385,2285,0},{2395,2275,0},{2395,2265,0},{2395,2255,0},{2395,2245,0},{2395,2235,0},{2385,2235,0},{2385,2225,0},{2385,2215,0},{2375,2215,0},{2375,2205,0},{2365,2205,0},{2365,2195,0},{2365,2185,0},{2355,2185,0},{2355,2175,0},{2355,2165,0},{2345,2165,0},{2345,2155,0},{2345,2145,0},{2345,2135,0},{2335,2125,0},{2335,2115,0},{2335,2105,0},{2325,2105,0},{2325,2095,0},{2325,2085,0},{2325,2075,0},{2325,2065,0}},
			{{1655,2205,0},{1665,2205,0},{1675,2205,0},{1685,2205,0},{1695,2205,0},{1705,2195,0},{1705,2185,0},{1715,2185,0},{1715,2175,0},{1725,2175,0},{1725,2165,0},{1735,2165,0},{1735,2155,0},{1745,2155,0},{1745,2145,0},{1755,2145,0},{1755,2135,0},{1765,2135,0},{1765,2125,0},{1775,2125,0},{1775,2115,0},{1785,2115,0},{1785,2105,0},{1795,2105,0},{1805,2105,0},{1805,2095,0},{1815,2095,0},{1825,2085,0},{1825,2075,0}},
			{{1655,2205,0},{1655,2195,0},{1645,2195,0},{1645,2185,0},{1635,2185,0},{1625,2175,0},{1615,2165,0},{1605,2155,0},{1595,2145,0},{1595,2135,0},{1585,2125,0},{1585,2115,0},{1585,2105,0},{1575,2095,0},{1575,2085,0},{1575,2075,0},{1565,2065,0},{1565,2055,0},{1555,2045,0},{1545,2045,0},{1545,2035,0},{1535,2035,0},{1535,2025,0},{1525,2025,0},{1515,2025,0},{1505,2025,0},{1495,2025,0},{1485,2025,0},{1475,2025,0},{1465,2025,0},{1455,2025,0},{1455,2035,0},{1445,2035,0},{1435,2035,0},{1435,2045,0},{1425,2045,0},{1415,2045,0}},
			{{1825,2075,0},{1835,2075,0},{1845,2075,0},{1855,2075,0},{1865,2075,0},{1875,2065,0},{1885,2065,0},{1895,2065,0},{1905,2065,0},{1905,2055,0},{1915,2055,0},{1925,2055,0},{1935,2055,0},{1935,2045,0},{1945,2045,0},{1955,2045,0},{1965,2035,0},{1975,2035,0},{1985,2035,0},{1985,2025,0},{1995,2025,0},{2005,2025,0},{2015,2025,0},{2025,2025,0},{2035,2025,0},{2045,2025,0},{2055,2025,0},{2065,2025,0},{2075,2025,0},{2085,2025,0},{2095,2025,0},{2105,2025,0},{2115,2025,0},{2125,2025,0},{2135,2025,0},{2145,2025,0},{2155,2025,0},{2165,2025,0},{2175,2025,0},{2185,2025,0},{2195,2035,0},{2205,2035,0},{2215,2035,0},{2225,2035,0},{2235,2045,0},{2245,2045,0},{2255,2045,0},{2255,2055,0},{2265,2055,0},{2275,2055,0},{2285,2065,0},{2295,2065,0},{2305,2065,0},{2315,2065,0},{2325,2065,0}},
			{{1825,2075,0},{1825,2065,0},{1825,2055,0},{1815,2055,0},{1815,2045,0},{1805,2045,0},{1805,2035,0},{1805,2025,0},{1795,2015,0},{1785,2005,0},{1775,1995,0},{1775,1985,0},{1775,1975,0},{1775,1965,0},{1775,1955,0},{1775,1945,0},{1775,1935,0},{1775,1925,0},{1775,1915,0},{1775,1905,0},{1765,1895,0},{1765,1885,0},{1755,1875,0},{1745,1865,0},{1735,1855,0},{1725,1855,0},{1715,1845,0},{1705,1845,0},{1695,1845,0},{1685,1845,0},{1675,1835,0},{1665,1835,0},{1655,1825,0},{1655,1815,0},{1645,1805,0}},
			{{2325,2065,0},{2335,2065,0},{2335,2055,0},{2335,2045,0},{2335,2035,0},{2345,2025,0},{2345,2015,0},{2345,2005,0},{2345,1995,0},{2355,1995,0},{2355,1985,0},{2355,1975,0},{2365,1975,0},{2365,1965,0},{2365,1955,0},{2365,1945,0},{2375,1945,0},{2375,1935,0},{2375,1925,0},{2375,1915,0},{2385,1915,0},{2385,1905,0},{2385,1895,0},{2395,1895,0},{2395,1885,0},{2395,1875,0},{2405,1875,0},{2405,1865,0},{2405,1855,0},{2415,1855,0},{2415,1845,0},{2415,1835,0},{2415,1825,0},{2425,1825,0},{2425,1815,0},{2425,1805,0},{2425,1795,0},{2425,1785,0},{2425,1775,0},{2425,1765,0},{2425,1755,0},{2425,1745,0},{2425,1735,0},{2425,1725,0},{2425,1715,0},{2415,1705,0},{2415,1695,0},{2415,1685,0},{2415,1675,0},{2405,1675,0},{2405,1665,0},{2395,1655,0},{2385,1655,0},{2375,1655,0},{2375,1645,0},{2365,1645,0},{2365,1635,0},{2355,1635,0},{2345,1625,0},{2335,1625,0},{2325,1625,0},{2315,1615,0},{2305,1615,0},{2295,1615,0},{2285,1615,0},{2275,1615,0},{2265,1615,0},{2255,1615,0},{2245,1615,0},{2245,1625,0},{2235,1625,0},{2225,1625,0},{2215,1625,0},{2205,1625,0},{2195,1625,0},{2185,1635,0},{2175,1635,0},{2165,1635,0},{2155,1635,0},{2145,1645,0}},
		};
		for (const auto &track : markedTracks)
		{
			Int previous = -1;
			for (size_t i = 0; i < track.size(); ++i)
			{
				Coord3D p = track[i];
				if (p.x < extent.lo.x+30 || p.y < extent.lo.y+30 ||
					p.x > extent.hi.x-30 || p.y > extent.hi.y-30 ||
					salvageRoadDistance(p,*anchor->getPosition()) < 240.0f*240.0f ||
					TheTerrainLogic->isUnderwater(p.x,p.y))
				{ previous = -1; continue; }
				p.z = TheTerrainLogic->getGroundHeight(p.x,p.y);
				if (!path->clientSafeQuickDoesPathExist(loco,anchor->getPosition(),&p))
				{ previous = -1; continue; }
				const Int index = nodeFor(p,AsciiString("DirtMarkedFarmTrack"));
				link(previous,index);
				previous = index;
			}
		}
	}
	// Only authored road edges and genuinely coincident nodes are linked. No proximity shortcuts.
	std::vector<bool> used(nodes.size(),false);
	std::vector<Int> chosen;
	std::vector<bool> triedDirt(nodes.size(), false);
	FILE *trace=nullptr;
	if(std::getenv("GENERALS_SALVAGE_OBSERVE_AI"))
	{
		AsciiString filename=TheGlobalData->getPath_UserData();filename.concat("salvage-road-routes.tsv");
		trace=fopen(filename.str(),"w");
		if(trace)fprintf(trace,"route\tpoint\tx\ty\troad_type\n");
	}
	auto addRoute = [&](const std::vector<Coord3D> &points, bool bridgeRoute) {
		const Int route = (Int)salvageRoadRoutes.size();
        salvageRoadRoutes.push_back(points);
		const Int membersPerRoute = salvageRoadPatrolCapacity(points);
		for(Int member=0;member<membersPerRoute;++member)
		{
			const char *type=bridgeRoute ? army.infantry : member==0 && route%4==0?army.light:
				member==0 && route%4==1?army.tank:
				member==1?army.rocket:army.infantry;
			const Int spawnIndex=member*((Int)points.size()-1)/(std::max)(1, membersPerRoute-1);
			AsciiString name;name.format("salvage_scout_road%d_%d",route,member+1);
			Object *unit=salvagePreviewSpawn(type,name.str(),enemy,points[spawnIndex],anchor);
			if(unit)
			{
				unit->setVisionRange((std::max)(unit->getVisionRange(),280.0f));
                unit->setShroudClearingRange((std::max)(unit->getShroudClearingRange(),300.0f));
                const Int dir=spawnIndex+1<(Int)points.size()?1:-1;
				salvageRoadAgents.push_back({unit->getID(),route,spawnIndex+dir,dir,*unit->getPosition(),0,false});
				if(std::getenv("GENERALS_SALVAGE_OBSERVE_AI"))
					salvageTravelTrace(unit,"road_route_assign",*unit->getPosition(),route);
			}
		}
	};
	// Iron Gorge: one continuous walk over the largest passable marked component.
	if (chinaFive)
	{
		std::vector<bool> visited(nodes.size(),false);
		std::vector<Int> largest;
		auto marked = [&](Int i) { return nodes[i].type.compareNoCase("DirtMarkedFarmTrack")==0; };
		for (Int seed=0;seed<(Int)nodes.size();++seed)
		{
			if (visited[seed] || !marked(seed)) continue;
			std::vector<Int> component{seed}; visited[seed]=true;
			for (size_t q=0;q<component.size();++q)
				for (Int j:nodes[component[q]].edges)
					if (!visited[j] && marked(j)) { visited[j]=true; component.push_back(j); }
			if (component.size()>largest.size()) largest.swap(component);
		}
		if (largest.size()>1)
		{
			std::vector<bool> walked(nodes.size(),false);
			std::vector<std::pair<Int,size_t>> stack;
			std::vector<Coord3D> points;
			Int seed=largest.front(); walked[seed]=true;
			stack.push_back({seed,0}); points.push_back(nodes[seed].pos);
			while (!stack.empty())
			{
				Int i=stack.back().first;
				if (stack.back().second>=nodes[i].edges.size())
				{
					stack.pop_back();
					if (!stack.empty()) points.push_back(nodes[stack.back().first].pos);
					continue;
				}
				Int j=nodes[i].edges[stack.back().second++];
				if (!marked(j) || walked[j]) continue;
				walked[j]=true; stack.push_back({j,0}); points.push_back(nodes[j].pos);
			}
			const Int route=(Int)salvageRoadRoutes.size();
			for (size_t i=0;i<points.size();++i)
				if (trace) fprintf(trace,"%d\t%u\t%.1f\t%.1f\tDirtMarkedFarmTrack\n",route,(unsigned)i,(double)points[i].x,(double)points[i].y);
			addRoute(points,false);
		}
		for (Int i=0;i<(Int)nodes.size();++i) if (marked(i)) used[i]=true;
	}
	// Give each usable crossing its own route and reserve the road approaches.
	for (Bridge *bridge = TheTerrainLogic->getFirstBridge(); bridge; bridge = bridge->getNext())
	{
		const BridgeInfo &info = *bridge->peekBridgeInfo();
		const Real length = Sqrt(salvageRoadDistance(info.from, info.to));
		if (length < 20.0f || info.bridgeWidth <= 0 || info.curDamageState == BODY_RUBBLE ||
			bridge->getLayer() == LAYER_GROUND)
			continue;
		const Real dx = (info.to.x - info.from.x) / length;
		const Real dy = (info.to.y - info.from.y) / length;
		Coord3D middle = {(info.from.x + info.to.x) * 0.5f, (info.from.y + info.to.y) * 0.5f, 0};
		middle.z = bridge->getBridgeHeight(&middle, nullptr);
		Coord3D banks[2] = {info.from, info.to};
		bool usable = true;
		for (Int side = 0; side < 2; ++side)
		{
			const Real offset = side == 0 ? -45.0f : 45.0f;
			auto &bank = banks[side];
			bank.x += offset * dx;
			bank.y += offset * dy;
			bank.z = TheTerrainLogic->getGroundHeight(bank.x, bank.y);
			usable = usable && bank.x > extent.lo.x + 30 && bank.x < extent.hi.x - 30 &&
				bank.y > extent.lo.y + 30 && bank.y < extent.hi.y - 30 &&
				salvageRoadDistance(bank, *anchor->getPosition()) >= 240.0f * 240.0f &&
				!TheTerrainLogic->isUnderwater(bank.x, bank.y) &&
				path->clientSafeQuickDoesPathExist(loco, &middle, &bank) &&
				path->clientSafeQuickDoesPathExist(loco, &bank, &middle);
		}
		if (!usable || TheTerrainLogic->getLayerForDestination(&middle) != bridge->getLayer())
			continue;

		const Int route = (Int)salvageRoadRoutes.size();
		std::vector<Coord3D> points = {banks[0], middle, banks[1]};
		for (Int side = 0; side < 2; ++side)
		{
			const Coord3D &bank = banks[side];
			Int nearest = -1;
			Real best = 145.0f * 145.0f;
			for (Int j = 0; j < (Int)nodes.size(); ++j)
			{
				const Coord3D &pos = nodes[j].pos;
				const Real outward = ((pos.x - bank.x) * dx + (pos.y - bank.y) * dy) * (side ? 1 : -1);
				const Real distance = salvageRoadDistance(pos, bank);
				if (used[j] || nodes[j].edges.empty() || outward < -10.0f || distance < 15.0f * 15.0f ||
					distance >= best || !path->isGroundPathPassable(false, bank, LAYER_GROUND, pos, 1))
					continue;
				nearest = j;
				best = distance;
			}
			if (nearest < 0) continue;
			Int current = nearest;
			for (Int step = 0; step < 3; ++step)
			{
				const Coord3D &pos = nodes[current].pos;
				if (side == 0) points.insert(points.begin(), pos);
				else points.push_back(pos);
				used[current] = true;
				Int further = -1;
				Real farthest = salvageRoadDistance(pos, bank);
				for (Int j : nodes[current].edges)
				{
					const Real distance = salvageRoadDistance(nodes[j].pos, bank);
					if (!used[j] && distance > farthest)
					{
						further = j;
						farthest = distance;
					}
				}
				if (further < 0) break;
				current = further;
			}
		}
		for (Int point = 0; point < (Int)points.size(); ++point)
		{
			const auto &pos = points[point];
			if (trace) fprintf(trace, "%d\t%u\t%.1f\t%.1f\t%s\n", route, (unsigned)point,
				(double)pos.x, (double)pos.y, TheTerrainLogic->getLayerForDestination(&pos) == bridge->getLayer() ? "bridge_deck" : "bridge_approach");
			for (Int j = 0; j < (Int)nodes.size(); ++j)
				if (salvageRoadDistance(pos, nodes[j].pos) < 90.0f * 90.0f)
					used[j] = true;
		}
		addRoute(points, true);
	}
	// TheSuperHackers @bugfix Nate 07/12/2026 Use map-authored roads instead of guessed field waypoints.
	const auto *battlefield = findSalvageBattlefield(TheGlobalData->m_mapName);
	const auto routeLimit = battlefield ? battlefield->patrolRouteLimit : 16;
	// Reserve the first half of China 5's route budget for dirt corridors when available.
	bool dirtOnly = chinaFive;
	while(chosen.size()<static_cast<size_t>(routeLimit))
	{
		if (chosen.size() >= static_cast<size_t>(routeLimit / 2)) dirtOnly = false;
		Int seed=-1;Real bestScore=-1;
		for(Int i=0;i<(Int)nodes.size();++i)
		{
			if(used[i]||nodes[i].edges.empty() || (dirtOnly && (triedDirt[i] || !isDirtRoad(nodes[i].type))))continue;
			const Real fromStart=salvageRoadDistance(nodes[i].pos,*anchor->getPosition());
			if(fromStart<300.0f*300.0f)continue;
			Real score=chosen.empty()?1.0e20f-fromStart:fromStart;
			if(chosen.empty())score=1.0e9f-fromStart;
			else for(Int other:chosen)
			{
				const Real d=salvageRoadDistance(nodes[i].pos,nodes[other].pos);
				if(d<score)score=d;
			}
			if(score>bestScore){seed=i;bestScore=score;}
		}
		if (seed < 0)
		{
			if (!dirtOnly) break;
			dirtOnly = false;
			continue;
		}
		std::vector<Int> parent(nodes.size(),-1),depth(nodes.size(),-1),queue;
		queue.push_back(seed);depth[seed]=0;
		Int end=seed;Real farthest=0;
		for(size_t q=0;q<queue.size();++q)
		{
			const Int index=queue[q];
			const Real d=salvageRoadDistance(nodes[index].pos,nodes[seed].pos);
			if(depth[index]>=(dirtOnly ? 3 : 5) && d>farthest && d>=(dirtOnly ? 160.0f*160.0f : 300.0f*300.0f)){end=index;farthest=d;}
			// Search the entire connected passable road component; visited depth prevents cycles.
			for(Int j:nodes[index].edges)if(depth[j]<0 && !used[j] && (!dirtOnly || isDirtRoad(nodes[j].type)))
			{depth[j]=depth[index]+1;parent[j]=index;queue.push_back(j);}
		}
		if (end == seed)
		{
			if (dirtOnly) triedDirt[seed] = true;
			else used[seed] = true;
			continue;
		}
		std::vector<Int> chain;
		for(Int i=end;i>=0;i=parent[i])chain.push_back(i);
		std::vector<Coord3D> points;
		const Int route=(Int)salvageRoadRoutes.size();
		for(Int i=(Int)chain.size()-1;i>=0;--i)
		{
			const auto &node=nodes[chain[i]];
			if(trace)fprintf(trace,"%d\t%u\t%.1f\t%.1f\t%s\n",route,(unsigned)points.size(),(double)node.pos.x,(double)node.pos.y,node.type.str());
			points.push_back(node.pos);
		}
		        // Reserve this entire corridor and nearby nodes, not just its seed.
        for(Int i:chain)
            for(Int j=0;j<(Int)nodes.size();++j)
                if(salvageRoadDistance(nodes[i].pos,nodes[j].pos)<45.0f*45.0f)used[j]=true;
        addRoute(points, false);
        chosen.push_back(seed);
	}
	if(trace)fclose(trace);
}

static bool salvageRoadPatrolTick(Object *scout, AIUpdateInterface *ai)
{
	for(auto &agent:salvageRoadAgents)
	{
		if(agent.id!=scout->getID())continue;
		if(scout->isDisabled() || (ai->isAttacking() && ai->getCurrentVictim()))return true;
		if(agent.route<0 || (size_t)agent.route>=salvageRoadRoutes.size() ||
			salvageRoadRoutes[agent.route].size()<2)
		{
			if(std::getenv("GENERALS_SALVAGE_OBSERVE_AI"))
				salvageTravelTrace(scout,"road_route_invalid",*scout->getPosition(),agent.route);
			return true;
		}
        // Recover on the assigned corridor rather than crowding another patrol.
        if(salvageRecoveryAttempts(scout)>=3 && !salvageRecoveryActive(scout) && ai->isIdle())
        {
            agent.direction=-agent.direction;
            agent.ordered=false;
            salvageClearRecovery(scout);
        }
        const auto &points=salvageRoadRoutes[agent.route];
		const UnsignedInt frame=TheGameLogic->getFrame();
		const Coord3D pos=*scout->getPosition();
		if(!agent.lastProgress || salvageRoadDistance(pos,agent.lastPos)>4.0f)
		{agent.lastProgress=frame;agent.lastPos=pos;}
		const bool following=ai->getCurrentStateID()==AI_FOLLOW_PATH;
		const bool stalled=following && agent.ordered && frame-agent.lastProgress>=6*LOGICFRAMES_PER_SECOND;
		// The engine follows the entire queued path with native lookahead,
		// acceleration and turns. Do not reset locomotors at each road node.
		if(following && !stalled)return true;
		if(!following && !ai->isIdle())return true; // Allow investigation/combat to finish.
		Int closest=0;Real distance=1.0e20f;
		for(Int i=0;i<(Int)points.size();++i)
		{
			const Real d=salvageRoadDistance(pos,points[i]);if(d<distance){closest=i;distance=d;}
		}
		if(stalled)agent.direction=-agent.direction;
		Int cursor=closest,dir=agent.direction;
		std::vector<Coord3D> order;
		// Reinforcements join the road before moving along the patrol.
		if(distance>100.0f*100.0f)order.push_back(points[closest]);
		// Program both directions so there is no one-second stop at the end.
		// Ground passability does not mean a shortcut follows the painted road.
		for(Int i=0;i<2*((Int)points.size()-1);++i)
		{
			if(cursor+dir<0 || cursor+dir>=(Int)points.size())dir=-dir;
			cursor+=dir;const Coord3D &p=points[cursor];
			order.push_back(p);
		}
		if(!order.empty())
		{
			if(std::getenv("GENERALS_SALVAGE_OBSERVE_AI"))
				salvageTravelTrace(scout,"road_follow_path",order.back(),agent.route);
			ai->aiFollowPath(&order,nullptr,CMD_FROM_SCRIPT);
			agent.direction=dir;agent.ordered=true;agent.lastProgress=frame;agent.lastPos=pos;
		}
		return true;
	}
	return false;
}

// Radar objectives need a usable surrounding clearing, not merely a
// legal building footprint. Prefer the northwest of the installed terrain
// (the minimap inverts world Y). Search deterministically and retain native
// collision, water, terrain and infantry-connectivity checks.
static bool salvagePreviewRadarSite(const Region3D &extent, Object *anchor,
    Player *neutral, Player *enemy, const Coord3D &enemyBase, Coord3D &site,Real &angle, bool usaLayout)
{
    const auto &army=salvageEnemyArmy(enemy);
    const ThingTemplate *tower=TheThingFactory->findTemplate("SovietRadioBuilding");
    const ThingTemplate *guard=TheThingFactory->findTemplate(army.infantry);
    if(!tower || !guard || !anchor || !anchor->getAI())return false;
    const Real w=extent.hi.x-extent.lo.x,h=extent.hi.y-extent.lo.y;
    // The front fenced clearing spans x+y=3630 (entrance fence) to
    // x+y=3939 (the far fence end and the opposed stadium lights).
    // Its side fences lie at y-x=1210 and approximately 1634.
    // The previous station sat on the far light line, not the centre.
    const Real midSum=(3630.0f+3939.0f)*0.5f;
    const Real midDiff=(1210.0f+1634.0f)*0.5f;
    const Coord3D desired = usaLayout ? Coord3D{(midSum-midDiff)*0.5f,(midSum+midDiff)*0.5f,0} : site;
    const Real fenceAngle = usaLayout ? 0.7853981634f : angle;
    auto legal=[&](Coord3D &p,const ThingTemplate *t,Player *owner)
    {
        if(TheTerrainLogic->isUnderwater(p.x,p.y))return false;
        p.z=TheTerrainLogic->getGroundHeight(p.x,p.y);
        const LegalBuildCode result=TheBuildAssistant->isLocationLegalToBuild(&p,t,
            t==tower?fenceAngle:t->getPlacementViewAngle(),BuildAssistant::TERRAIN_RESTRICTIONS |
            BuildAssistant::NO_OBJECT_OVERLAP,nullptr,owner);
        if(TheTerrainVisual)TheTerrainVisual->removeAllBibs();
        return result==LBC_OK;
    };
    // Eight points guarantee the four perimeter posts and room to approach
    // on the diagonals. The second pass tolerates moderately sloped terrain.
    static const Real offsets[][2]={{80,80},{-80,-80},{-80,80},{80,-80},
                                    {110,0},{-110,0},{0,110},{0,-110}};
    for(Int pass=0;pass<2;++pass)
    {
        const Real separation=pass?350.0f:500.0f;
        const Real elevation=pass?24.0f:12.0f;
        for(Int ring=0;ring<=22;++ring)
            for(Int x=-ring;x<=ring;++x)
                for(Int y=-ring;y<=ring;++y)
                {
                    if(ring && x!=-ring && x!=ring && y!=-ring && y!=ring)continue;
                    Coord3D p={desired.x+12.0f*x,desired.y+12.0f*y,0};
                    if(p.x<extent.lo.x+205 || p.x>(usaLayout ? extent.lo.x+w*0.42f : extent.hi.x-205) ||
                       p.y<(usaLayout ? extent.lo.y+h*0.58f : extent.lo.y+205) || p.y>extent.hi.y-205 ||
                       salvageRoadDistance(p,*anchor->getPosition())<separation*separation ||
                       salvageRoadDistance(p,enemyBase)<420.0f*420.0f || !legal(p,tower,neutral))continue;
                    if(!TheAI->pathfinder()->clientSafeQuickDoesPathExist(anchor->getAI()->getLocomotorSet(),anchor->getPosition(),&p))continue;
                    bool open=true;
                    for(const auto &offset:offsets)
                    {
                        Coord3D post={p.x+offset[0],p.y+offset[1],0};
                        if(!legal(post,guard,enemy) || std::fabs(post.z-p.z)>elevation ||
                           !TheAI->pathfinder()->clientSafeQuickDoesPathExist(anchor->getAI()->getLocomotorSet(),anchor->getPosition(),&post))
                        {open=false;break;}
                    }
                    if(open){site=p;angle=fenceAngle;return true;}
                }
    }
    return false;
}

// Place a defense at a checked point without the unrestricted spawn spiral
// that can move a turret to the wrong side of the objective.
static bool salvageDefenseSite(Coord3D &pos,const ThingTemplate *templ,Player *owner,
    Object *anchor,Real angle)
{
    Region3D extent;TheTerrainLogic->getExtent(&extent);
    const Real radius=templ->getTemplateGeometryInfo().getBoundingCircleRadius();
    if(pos.x<extent.lo.x+radius || pos.x>extent.hi.x-radius ||
       pos.y<extent.lo.y+radius || pos.y>extent.hi.y-radius ||
       TheTerrainLogic->isUnderwater(pos.x,pos.y))return false;
    pos.z=TheTerrainLogic->getGroundHeight(pos.x,pos.y);
    const LegalBuildCode legal=TheBuildAssistant->isLocationLegalToBuild(&pos,templ,angle,
        BuildAssistant::TERRAIN_RESTRICTIONS | BuildAssistant::NO_OBJECT_OVERLAP,nullptr,owner);
    if(TheTerrainVisual)TheTerrainVisual->removeAllBibs();
    return legal==LBC_OK && (!anchor || !anchor->getAI() ||
        TheAI->pathfinder()->clientSafeQuickDoesPathExist(anchor->getAI()->getLocomotorSet(),anchor->getPosition(),&pos));
}

static void salvageRadarFrontDefenses(Object *station,Player *enemy,Object *anchor,const char *type)
{
    const ThingTemplate *templ=TheThingFactory->findTemplate(type);
    if(!templ)return;
    const Real angle=station->getOrientation();
    const Coord3D centre=*station->getPosition();
    const Real radius=templ->getTemplateGeometryInfo().getBoundingCircleRadius();
    // Front is local -Y, toward the visible entrance, not the old -X side.
    // Search as a symmetric pair; never relocate either turret behind the station.
    for(Int depth=0;depth<9;++depth)
        for(Int spread=0;spread<8;++spread)
        {
            const Real front=100.0f+depth*15.0f;
            const Real lateral=(std::max)(65.0f,radius+20.0f)+spread*12.0f;
            Coord3D left=salvageAlignedOffset(centre,-lateral,-front,angle);
            Coord3D right=salvageAlignedOffset(centre,lateral,-front,angle);
            if(!salvageDefenseSite(left,templ,enemy,anchor,angle) ||
               !salvageDefenseSite(right,templ,enemy,anchor,angle))continue;
            Coord3D posts[]={left,right};
            for(Int i=0;i<2;++i)
            {
                Object *turret=placeObjectAtPosition(0,AsciiString(type),posts[i],enemy,enemy->getPlayerTemplate(),&angle);
                if(!turret)continue;
                AsciiString name;
                if(turret->isKindOf(KINDOF_POWERED))
                {
                    // Initial creation registered the normal energy consumption.
                    // Remove it before marking this permanent self-powered defense.
                    enemy->getEnergy()->objectLeavingInfluence(turret);
                    name.format("salvage_guard_radar_turret_selfpowered_%d",i);
                    turret->setName(name);
                    turret->clearDisabled(DISABLED_UNDERPOWERED);
                }
                else {name.format("salvage_guard_radar_turret_%d",i);turret->setName(name);}
            }
            return;
        }
}

static void salvageGLABridgeDefenses(Player *enemy,Object *anchor,const Coord3D &enemyBase)
{
    const char *type="Chem_GLATunnelNetwork";
    const ThingTemplate *templ=TheThingFactory->findTemplate(type);
    if(!templ)return;
    const Real radius=templ->getTemplateGeometryInfo().getBoundingCircleRadius();
    Int bridgeIndex=0;
    for(Bridge *bridge=TheTerrainLogic->getFirstBridge();bridge;bridge=bridge->getNext())
    {
        const BridgeInfo *info=bridge->peekBridgeInfo();
        const bool fromEnemy=salvageRoadDistance(info->from,enemyBase)<salvageRoadDistance(info->to,enemyBase);
        const Coord3D bank=fromEnemy?info->from:info->to;
        const Coord3D other=fromEnemy?info->to:info->from;
        const Real dx=bank.x-other.x,dy=bank.y-other.y;
        const Real length=(Real)Sqrt(dx*dx+dy*dy);
        if(length<50.0f || info->bridgeWidth<=0.0f)continue;
        const Real ux=dx/length,uy=dy/length;
        const Real angle=(Real)WWMath::Atan2(dy,dx);
        // Both posts sit beyond the enemy end, outside the bridge/road width.
        for(Int side=-1;side<=1;side+=2)
        {
            bool placed=false;
            for(Int depth=0;depth<10 && !placed;++depth)
                for(Int spread=0;spread<8 && !placed;++spread)
                {
                    const Real forward=radius+20.0f+depth*16.0f;
                    const Real lateral=info->bridgeWidth*0.5f+radius+12.0f+spread*14.0f;
                    Coord3D post={bank.x+ux*forward-uy*side*lateral,
                                  bank.y+uy*forward+ux*side*lateral,0};
                    if(!salvageDefenseSite(post,templ,enemy,anchor,angle))continue;
                    Object *tunnel=placeObjectAtPosition(0,AsciiString(type),post,enemy,enemy->getPlayerTemplate(),&angle);
                    if(tunnel)
                    {
                        AsciiString name;name.format("salvage_guard_bridge_toxin_%d_%d",bridgeIndex,side<0?0:1);
                        tunnel->setName(name);placed=true;
                    }
                }
        }
        ++bridgeIndex;
    }
}

// The opening vehicle is scripted and temporary. Its name, cargo and orders
// are stored by the normal object snapshot; the route points use Salvage's
// existing checkpoint data.
static void salvageStartHeroInsertion(const Coord3D &drop, Object *const heroes[3], Object *anchor, bool pier)
{
    Player *owner = anchor->getControllingPlayer();
    const char *type = pier ? "AmphibiousTransport" : "GLAVehicleBattleBus";
    const ThingTemplate *busTemplate = TheThingFactory->findTemplate(type);
    if (!busTemplate)
        return;

    const Coord3D approach = {drop.x, drop.y - 260.0f, 0};
    Coord3D desired = approach;
    Real bestDistance = 250.0f * 250.0f;
    for (MapObject *road = MapObject::getFirstMapObject(); road; road = road->getNext())
    {
        MapObject *end = road->getNext();
        if (!road->getFlag(FLAG_ROAD_POINT1) || !end || !end->getFlag(FLAG_ROAD_POINT2))
            continue;
        const Coord3D &a = *road->getLocation(), &b = *end->getLocation();
        const Real dx = b.x - a.x, dy = b.y - a.y;
        const Real length = dx * dx + dy * dy;
        if (length < 1.0f)
            continue;
        const Real fraction = std::clamp(((approach.x - a.x) * dx + (approach.y - a.y) * dy) / length, 0.0f, 1.0f);
        const Coord3D candidate = {a.x + fraction * dx, a.y + fraction * dy, 0};
        const Real x = candidate.x - drop.x, y = candidate.y - drop.y;
        const Real fromDrop = x * x + y * y;
        const Real score = (x * x + (y + 260.0f) * (y + 260.0f));
        if (fromDrop >= 150.0f * 150.0f && score < bestDistance)
        {
            bestDistance = score;
            desired = candidate;
        }
    }

    Coord3D start, stop;
    if (pier)
    {
        // Approach the refinery pier from the west and beach just south of it.
        start = {drop.x - 355.0f, drop.y - 64.0f, 0};
        if (!TheTerrainLogic->isUnderwater(start.x, start.y))
            return;
        start.z = TheTerrainLogic->getGroundHeight(start.x, start.y);
        stop = {drop.x - 95.0f, drop.y - 64.0f, 0};
        stop.z = TheTerrainLogic->getGroundHeight(stop.x, stop.y);
    }
    else if (!salvagePreviewFindSpot(desired, busTemplate, owner, start, anchor) ||
        !salvagePreviewFindSpot(drop, busTemplate, owner, stop, anchor))
        return;
    const Real angle = (Real)WWMath::Atan2(stop.y - start.y, stop.x - start.x);
    Object *bus = placeObjectAtPosition(0, AsciiString(type), start, owner, owner->getPlayerTemplate(), &angle);
    if (!bus)
        return;
    auto *ai = bus->getAI();
    auto *contain = bus->getContain();
    if (!ai || !contain || (!pier && !TheAI->pathfinder()->clientSafeQuickDoesPathExist(
        ai->getLocomotorSet(), &start, &stop)))
    {
        TheGameLogic->destroyObject(bus);
        return;
    }

    Int passengerCount = 0;
    for (Int index = 0; index < 3; ++index)
    {
        Object *hero = heroes[index];
        if (hero && contain->isValidContainerFor(hero, TRUE))
        {
            const Coord3D landing = *hero->getPosition();
            contain->addToContain(hero);
            if (hero->getContainedBy() == bus)
            {
                ++passengerCount;
                if (pier)
                {
                    AsciiString name;
                    name.format("salvage_pier_landing_%d", index);
                    salvagePreviewRemember(name.str(), landing);
                }
            }
        }
    }
    if (passengerCount == 0)
    {
        TheGameLogic->destroyObject(bus);
        return;
    }

    // Boarding frees the infantry footprints at the planned drop-off.
    Coord3D closerStop;
    if (!pier && salvagePreviewFindSpot(drop, busTemplate, owner, closerStop, nullptr) &&
        TheAI->pathfinder()->clientSafeQuickDoesPathExist(ai->getLocomotorSet(), &start, &closerStop))
        stop = closerStop;

    bus->setName(AsciiString(pier ? "salvage_insertion_hovercraft_arriving" : "salvage_insertion_bus_arriving"));
    bus->setStatus(MAKE_OBJECT_STATUS_MASK(OBJECT_STATUS_UNSELECTABLE));
    bus->getBodyModule()->setIndestructible(TRUE);
    salvagePreviewRemember("salvage_insertion_stop", stop);
    salvagePreviewRemember("salvage_insertion_departure", start);
    ai->aiMoveToPosition(&stop, CMD_FROM_SCRIPT);
    if (std::getenv("GENERALS_SALVAGE_OBSERVE_AI"))
    {
        AsciiString path = TheGlobalData->getPath_UserData();
        path.concat("salvage-insertion.tsv");
        if (FILE *trace = fopen(path.str(), "w"))
        {
            fprintf(trace, "boarded\t%d\tstart\t%.1f\t%.1f\tplanned_stop\t%.1f\t%.1f\n",
                passengerCount, (double)start.x, (double)start.y, (double)stop.x, (double)stop.y);
            fclose(trace);
        }
    }
}

// Stock hero templates lack CAN_RAPPEL. Enable it only for the scripted opening.
bool operationSalvageInsertionCanRappel(const Object *hero)
{
    if (!hero || !TheGameLogic || TheGameLogic->getFrame() > 24 * LOGICFRAMES_PER_SECOND ||
        !hero->isKindOf(KINDOF_HERO) || !hero->getName().startsWithNoCase("salvage_hero_"))
        return false;

    Coord3D landing;
    if (!operationSalvagePoint(AsciiString("salvage_chinook_drop"), landing))
        return false;
    if (const Object *transport = hero->getContainedBy())
        return transport->getName().compareNoCase("salvage_insertion_chinook") == 0;
    // Native combat drop detaches the passenger before entering its rappel state.
    const Coord3D &pos = *hero->getPosition();
    return pos.z > landing.z + 4.0f && salvageRoadDistance(pos, landing) < 200.0f * 200.0f;
}

static void salvageStartChinookInsertion(Coord3D drop, Object *const heroes[3], Object *anchor)
{
    Player *owner = anchor->getControllingPlayer();
    const auto *type = TheThingFactory->findTemplate(AsciiString("AirF_AmericaVehicleChinook"));
    if (!type)
        return;
    Object *chinook = TheThingFactory->newObject(type, owner->getDefaultTeam());
    if (!chinook)
        return;
    auto *ai = chinook->getAI();
    auto *contain = chinook->getContain();
    if (!ai || !contain)
    {
        TheGameLogic->destroyObject(chinook);
        return;
    }
    Coord3D approach = {drop.x + 510.0f, drop.y - 120.0f, 0};
    approach.z = TheTerrainLogic->getGroundHeight(approach.x, approach.y) + 110.0f;
    chinook->setPosition(&approach);
    chinook->setOrientation((Real)WWMath::Atan2(drop.y - approach.y, drop.x - approach.x));
    chinook->setName(AsciiString("salvage_insertion_chinook_approach"));
    chinook->setStatus(MAKE_OBJECT_STATUS_MASK(OBJECT_STATUS_UNSELECTABLE));
    chinook->getBodyModule()->setIndestructible(TRUE);

    for (Object *hero : {heroes[0], heroes[1], heroes[2]})
        if (hero && contain->isValidContainerFor(hero, TRUE))
            contain->addToContain(hero);
    if (!contain->getContainCount())
    {
        TheGameLogic->destroyObject(chinook);
        return;
    }

    salvagePreviewRemember("salvage_chinook_drop", drop);
    salvagePreviewRemember("salvage_insertion_stop", drop);
    salvagePreviewRemember("salvage_insertion_departure", approach);
    ai->aiMoveToPosition(&drop, CMD_FROM_SCRIPT);
}

static void salvageChinookInsertionTick(Object *chinook, const Coord3D &drop, const Coord3D &departure,
    UnsignedInt frame, bool departing)
{
    if (departing)
    {
        if (salvageRoadDistance(*chinook->getPosition(), departure) < 45.0f * 45.0f ||
            frame >= 36 * LOGICFRAMES_PER_SECOND)
            TheGameLogic->destroyObject(chinook);
        return;
    }

    auto *contain = chinook->getContain();
    if (chinook->getName().compareNoCase("salvage_insertion_chinook_approach") == 0 &&
        salvageRoadDistance(*chinook->getPosition(), drop) < 30.0f * 30.0f)
    {
        chinook->setName(AsciiString("salvage_insertion_chinook"));
        chinook->getAI()->aiCombatDrop(nullptr, drop, CMD_FROM_SCRIPT);
        return;
    }
    if (frame >= 24 * LOGICFRAMES_PER_SECOND && contain->getContainCount())
    {
        // If the scripted flight fails, return any riders to legal ground.
        const ContainedItemsList *items = contain->getContainedItemsList();
        const std::vector<Object *> riders(items->begin(), items->end());
        contain->removeAllContained(FALSE);
        for (Object *hero : riders)
        {
            Coord3D landing;
            if (salvagePreviewFindSpot(drop, hero->getTemplate(), hero->getControllingPlayer(), landing))
                hero->setPosition(&landing);
        }
    }
    if (contain->getContainCount() || chinook->isDisabledByType(DISABLED_HELD))
        return;

    chinook->setName(AsciiString("salvage_insertion_chinook_departing"));
    chinook->getAI()->aiMoveToPosition(&departure, CMD_FROM_SCRIPT);
}

static void salvageHeroInsertionTick()
{
    const UnsignedInt frame = TheGameLogic->getFrame();
    if (frame > 36 * LOGICFRAMES_PER_SECOND || !operationSalvageCampaignPreview())
        return;
    Coord3D stop, departure;
    if (!operationSalvagePoint(AsciiString("salvage_insertion_stop"), stop) ||
        !operationSalvagePoint(AsciiString("salvage_insertion_departure"), departure))
        return;

    for (Object *bus = TheGameLogic->getFirstObject(); bus; bus = bus->getNextObject())
    {
        const AsciiString &name = bus->getName();
        if (name.startsWithNoCase("salvage_insertion_chinook"))
        {
            salvageChinookInsertionTick(bus, stop, departure, frame,
                name.compareNoCase("salvage_insertion_chinook_departing") == 0);
            return;
        }
        const bool pier = name.startsWithNoCase("salvage_insertion_hovercraft_");
        const bool arriving = name.compareNoCase("salvage_insertion_bus_arriving") == 0 ||
            name.compareNoCase("salvage_insertion_hovercraft_arriving") == 0;
        if (!arriving && name.compareNoCase("salvage_insertion_bus_departing") != 0 &&
            name.compareNoCase("salvage_insertion_hovercraft_departing") != 0)
            continue;
        auto *ai = bus->getAI();
        auto *contain = bus->getContain();
        const auto distanceSquared = [&](const Coord3D &point)
        {
            const Real x = bus->getPosition()->x - point.x, y = bus->getPosition()->y - point.y;
            return x*x + y*y;
        };
        if (arriving && (distanceSquared(stop) <= 25.0f * 25.0f || frame >= 9 * LOGICFRAMES_PER_SECOND))
        {
            Object *passengers[3] = {};
            if (pier)
            {
                for (Object *hero = TheGameLogic->getFirstObject(); hero; hero = hero->getNextObject())
                {
                    if (hero->getContainedBy() != bus)
                        continue;
                    const AsciiString &heroName = hero->getName();
                    if (heroName.compareNoCase("salvage_hero_burton") == 0) passengers[0] = hero;
                    if (heroName.compareNoCase("salvage_hero_lotus") == 0) passengers[1] = hero;
                    if (heroName.compareNoCase("salvage_hero_kell") == 0) passengers[2] = hero;
                }
            }
            ai->aiEvacuateInstantly(FALSE, CMD_FROM_SCRIPT);
            if (contain->getContainCount() != 0)
                contain->removeAllContained(FALSE);
            // The water-side ramp must never leave heroes in the surf.
            if (pier)
            {
                for (Int index = 0; index < 3; ++index)
                {
                    Object *hero = passengers[index];
                    if (!hero)
                        continue;
                    AsciiString name;
                    name.format("salvage_pier_landing_%d", index);
                    Coord3D landing;
                    if (operationSalvagePoint(name, landing) &&
                        salvagePreviewFindSpot(landing, hero->getTemplate(), hero->getControllingPlayer(), landing, hero))
                        hero->setPosition(&landing);
                    else if (operationSalvagePoint(name, landing))
                        hero->setPosition(&landing);
                }
            }
            if (std::getenv("GENERALS_SALVAGE_OBSERVE_AI"))
            {
                AsciiString path = TheGlobalData->getPath_UserData();
                path.concat("salvage-insertion.tsv");
                if (FILE *trace = fopen(path.str(), "a"))
                {
                    fprintf(trace, "unloaded\t%u\t%.1f\t%.1f\tremaining\t%d\n", frame,
                        (double)bus->getPosition()->x, (double)bus->getPosition()->y, contain->getContainCount());
                    fclose(trace);
                }
            }
            bus->setName(AsciiString(pier ? "salvage_insertion_hovercraft_departing" : "salvage_insertion_bus_departing"));
            ai->aiMoveToPosition(&departure, CMD_FROM_SCRIPT);
        }
        else if (!arriving && (distanceSquared(departure) <= 35.0f * 35.0f ||
            frame >= 16 * LOGICFRAMES_PER_SECOND))
            TheGameLogic->destroyObject(bus);
        return;
    }
}

static void operationSalvagePopulateCampaignPreview()
{
	salvagePreviewPoints.clear();
	Player *commander=ThePlayerList->findPlayerWithNameKey(NAMEKEY("SalvageCommander"));
	Player *enemy=ThePlayerList->findPlayerWithNameKey(NAMEKEY("SalvageEnemy"));
	Player *heroOwners[3]={commander,commander,commander};
	if(TheGameLogic->isInLanGame())
	{
		heroOwners[0]=heroOwners[1]=heroOwners[2]=nullptr;
		Player *fallbackHuman=nullptr;
		for(Int slot=0;slot<MAX_SLOTS;++slot)
		{
			Player *player=ThePlayerList->getPlayerFromSlotIndex(slot);
			if(!player || !player->isPlayableSide())continue;
			if(player->getPlayerType()==PLAYER_COMPUTER){enemy=player;continue;}
			if(player->getPlayerType()!=PLAYER_HUMAN || !player->getPlayerTemplate())continue;
			if(!fallbackHuman)fallbackHuman=player;
			const AsciiString &faction=player->getPlayerTemplate()->getName();
			Int hero=faction.compareNoCase("FactionAmerica")==0?0:
				faction.compareNoCase("FactionChina")==0?1:
				faction.compareNoCase("FactionGLA")==0?2:-1;
			if(hero>=0 && !heroOwners[hero])heroOwners[hero]=player;
		}
		const bool testAllHeroes=std::getenv("GENERALS_RESYNC_TEST_USERDATA") &&
			(std::getenv("GENERALS_SALVAGE_TEST") || std::getenv("GENERALS_SALVAGE_MAP_TEST") ||
				std::getenv("GENERALS_SALVAGE_USA05_LAN_TEST"));
		if(testAllHeroes)
		{
			// TheSuperHackers @bugfix Copilot 07/12/2026 Keep all heroes in low-player Salvage test lobbies.
			for(Int hero=0;hero<3;++hero)
				if(!heroOwners[hero])heroOwners[hero]=fallbackHuman;
		}
	}
	Player *neutral=ThePlayerList->getNeutralPlayer();
	if ((!heroOwners[0] && !heroOwners[1] && !heroOwners[2]) || !enemy || !neutral)
		return;

    const auto &army=salvageEnemyArmy(enemy);
	Region3D extent;
	TheTerrainLogic->getExtent(&extent);
	const Real w=extent.hi.x-extent.lo.x, h=extent.hi.y-extent.lo.y;
	// Each installed terrain gets its own independently authored starting
	// corridor. The units and objectives are identical across variants.
	const AsciiString map=TheGlobalData->m_mapName;
	const bool coastal=map.endsWithNoCase("MD_GLA03.map");
	const bool urban=map.endsWithNoCase("MD_GLA05.map");
	const bool hard=operationSalvageHardPreview();
	const Real startX=hard ? 0.12f : coastal ? 0.32f : urban ? 0.30f : 0.48f;
	const Real enemyX=hard ? 0.78f : coastal ? 0.68f : urban ? 0.72f : 0.55f;
	Coord3D start={extent.lo.x+w*startX,extent.lo.y+h*(hard?0.12f:0.22f),0};
	Coord3D end={extent.lo.x+w*enemyX,extent.lo.y+h*(hard?0.80f:0.76f),0};

    // USA05 west-coast jetty: native DockCommercial at (417.7,1341.8)
    // and TechOilRefinery at (586.8,1342.6). Start on the landward
    // apron between them, not on the dock or inside the refinery.
    // Keep the original corridor origin for existing patrol/base layout.
    const auto *battlefield = findSalvageBattlefield(map);
    const bool pierStart = battlefield && battlefield->usaPier;
    Coord3D heroStart = start;
    if (battlefield)
    {
        heroStart = {battlefield->heroX, battlefield->heroY, 0};
        if (!pierStart)
            end = {battlefield->hqX, battlefield->hqY, 0};
    }

	// Keep the three heroes close enough to cooperate immediately.
	static const char *heroTypes[]={"AmericaInfantryColonelBurton","ChinaInfantryBlackLotus","Demo_GLAInfantryJarmenKell"};
	static const char *heroNames[]={"salvage_hero_burton","salvage_hero_lotus","salvage_hero_kell"};
	Object *burton=nullptr; // first actual hero is the native terrain connectivity anchor.
	Object *insertionHeroes[3] = {};
	Coord3D pos=heroStart;
	for(Int hero=0;hero<3;++hero)
	{
		if(!heroOwners[hero])continue;
		pos=heroStart;
        // Spread along the shoreline to keep all heroes on the paved apron.
        // The existing legal-spot and connectivity checks handle obstructions.
        if(pierStart)
        {
            if(hero==1)pos.y+=25.0f;
            else if(hero==2)pos.y-=25.0f;
        }
		else if(burton){if(hero==1)pos.x+=hard?35:75;else if(hard)pos.y+=35;else pos.x-=75;}
		Object *unit=salvagePreviewSpawn(heroTypes[hero],heroNames[hero],heroOwners[hero],pos,burton);
		insertionHeroes[hero] = unit;
		if(unit && !burton){burton=unit;if(!pierStart)heroStart=start=*unit->getPosition();}
	}
	if(!burton)return;
	salvagePreviewRemember("InitialCameraPosition",*burton->getPosition());

	const Real baseAngle = battlefield ? battlefield->baseAngle : 0.0f;
	Real mainAngle=hard?salvageRoadAlignedAngle(end,baseAngle):0.0f;
    Object *hq = nullptr;
    // On new maps try the surveyed alternate before searching far from the HQ.
    if (battlefield && !pierStart)
    {
        const auto *hqTemplate = TheThingFactory->findTemplate(army.hq);
        if (hqTemplate && !salvageDefenseSite(end, hqTemplate, enemy, burton, mainAngle) &&
            battlefield->alternateHqX != 0)
        {
            Coord3D alternate = {battlefield->alternateHqX, battlefield->alternateHqY, 0};
            const Real angle = salvageRoadAlignedAngle(alternate, baseAngle);
            if (salvageDefenseSite(alternate, hqTemplate, enemy, burton, angle))
            {
                end = alternate;
                mainAngle = angle;
            }
        }
    }
    hq=salvagePreviewSpawn(army.hq,"salvage_enemy_hq",enemy,end,burton,hard?&mainAngle:nullptr);
	if (!hq && battlefield && battlefield->alternateHqX != 0)
	{
		end = {battlefield->alternateHqX, battlefield->alternateHqY, 0};
		mainAngle = salvageRoadAlignedAngle(end, baseAngle);
		hq = salvagePreviewSpawn(army.hq, "salvage_enemy_hq", enemy, end, burton, &mainAngle);
	}
	if (hq) end=*hq->getPosition();
	if (std::getenv("GENERALS_SALVAGE_OBSERVE_AI"))
	{
		AsciiString path = TheGlobalData->getPath_UserData();
		path.concat("salvage-deployment.tsv");
		if (FILE *trace = fopen(path.str(), "w"))
		{
			fprintf(trace, "map\trole\tx\ty\n");
			for (Object *object = TheGameLogic->getFirstObject(); object; object = object->getNextObject())
			{
				const AsciiString name = object->getName();
				if (name.startsWithNoCase("salvage_hero_") || object == hq)
					fprintf(trace, "%s\t%s\t%.1f\t%.1f\n", map.str(), name.str(),
						(double)object->getPosition()->x, (double)object->getPosition()->y);
			}
			fclose(trace);
		}
	}
	pos=end;pos.x-=100;pos.y-=80;
	salvagePreviewSpawn(army.builder,"salvage_enemy_dozer",enemy,pos,burton);
	struct BuildSite { const char *name; Real x,y; };
	static const BuildSite sites[]={{"salvage_enemy_power",-200,10},
		{"salvage_enemy_supply",230,0},{"salvage_enemy_barracks",-210,110},
		{"salvage_enemy_factory",0,-170},
		{"salvage_enemy_power2",-300,-130},{"salvage_enemy_barracks2",-300,210},
		{"salvage_enemy_factory2",160,-230},{"salvage_enemy_defense",0,-300},
		{"salvage_enemy_strategy",70,210},{"salvage_enemy_airfield",300,220}};
	for (const auto &site: sites)
	{
		pos=salvageAlignedOffset(end,site.x,site.y,mainAngle);
		pos.z=TheTerrainLogic->getGroundHeight(pos.x,pos.y);
		salvagePreviewRemember(site.name,pos);
	}
	pos=salvageAlignedOffset(end, battlefield ? battlefield->supplyForward : 460.0f,
		battlefield ? battlefield->supplyLateral : 70.0f, mainAngle);
    if (!battlefield || !battlefield->useConfiguredMainSupply)
        salvagePreviewSpawn("SupplyDock","salvage_enemy_supply_dock",neutral,pos,burton,hard?&mainAngle:nullptr);
    if (battlefield)
    {
        Int index = 0;
        for (const auto &supply : battlefield->extraSupplySites)
        {
            if (supply[0] == 0 && supply[1] == 0)
                continue;
            const Coord3D desired = {supply[0], supply[1], 0};
            const Real angle = salvageRoadAlignedAngle(desired, 0.0f);
            AsciiString name;
            name.format("salvage_supply_drop_%d", ++index);
            salvagePreviewSpawn("SupplyDock", name.str(), neutral, desired, burton, &angle);
        }
    }

	// Salvage is distributed along the corridor so the players earn their base.
	struct SalvagePlacement { const char *type,*name; Real fraction,offset; };
	static const SalvagePlacement salvage[]={
		{"AmericaVehicleDozer","west_dozer",0.11f,-180},
		{"ChinaVehicleDozer","east_dozer",0.11f,180},
		{"GLAInfantryWorker","central_worker",0.16f,0},
		{"AmericaVehicleHumvee","west_transport",0.24f,-150},
		{"ChinaTankBattleMaster","east_tank",0.24f,150},
		{"AmericaTankCrusader","depot_tank",0.49f,0}};
	// Hard USA 5 starts with no abandoned vehicles or builders. The
	// commanders must neutralize and capture actual enemy equipment.
	if(!hard) for (const auto &item: salvage)
	{
		pos.x=start.x+(end.x-start.x)*item.fraction+item.offset;
		pos.y=start.y+(end.y-start.y)*item.fraction;
		pos.z=0;
		AsciiString name;name.format("salvage_capture_%s",item.name);
		salvagePreviewSpawn(item.type,name.str(),neutral,pos,burton);
	}
    // A neutral communications station is contested by a dedicated enemy
    // detachment. The native placement search guarantees reachable ground.
    if(hard)
    {
        Coord3D radarPos={extent.lo.x+w*0.23f,extent.lo.y+h*0.82f,0};
        Real radarAngle=0.7853981634f;
        if (battlefield && !pierStart)
        {
            radarPos = {battlefield->radarX, battlefield->radarY, 0};
            radarAngle = salvageRoadAlignedAngle(radarPos, mainAngle) + battlefield->radarAngleOffset;
        }
        const bool openSite=salvagePreviewRadarSite(extent,burton,neutral,enemy,end,radarPos,radarAngle,
            !battlefield || pierStart);
        Object *station=nullptr;
        if(openSite)
        {
            station=placeObjectAtPosition(0,AsciiString("SovietRadioBuilding"),radarPos,neutral,neutral->getPlayerTemplate(),&radarAngle);
            if(station)station->setName(AsciiString("salvage_radar_station"));
        }
        else station=salvagePreviewSpawn("SovietRadioBuilding","salvage_radar_station",neutral,radarPos,burton);
        if(!station)
        {
            // Preserve the objective on unexpected altered terrain.
            radarPos={start.x+(end.x-start.x)*0.34f-160.0f,start.y+(end.y-start.y)*0.34f,0};
            station=salvagePreviewSpawn("SovietRadioBuilding","salvage_radar_station",neutral,radarPos,burton);
        }
#if defined(_WIN32)
        if(std::getenv("GENERALS_SALVAGE_RADAR_LAYOUT_QA") && station)
        {
            AsciiString path=TheGlobalData->getPath_UserData();path.concat("radar-layout.tsv");
            if(FILE *f=fopen(path.str(),"w"))
            {
                const Coord3D *p=station->getPosition();
                fprintf(f,"northwest=%d x=%.1f y=%.1f map_width=%.1f map_height=%.1f spawn_x=%.1f spawn_y=%.1f angle=%.4f\n",
                    openSite?1:0,(double)p->x,(double)p->y,(double)w,(double)h,(double)start.x,(double)start.y,(double)station->getOrientation());
                fclose(f);
            }
        }
#endif
        if(station)
        {
            radarPos=*station->getPosition();
            salvageRadarFrontDefenses(station,enemy,burton,
                battlefield && !pierStart ? "AmericaPatriotBattery" : army.defense);
            const char *types[]={army.infantry,army.infantry,army.rocket,army.guard};
            static const Real offsets[][2]={{-80,-80},{80,80},{-80,80},{80,-80}};
            for(Int i=0;i<4;++i)
            {
                Coord3D post=radarPos;post.x+=offsets[i][0];post.y+=offsets[i][1];
                AsciiString name;name.format("salvage_guard_radar_%d",i);
                Object *defender=salvagePreviewSpawn(types[i],name.str(),enemy,post,burton);
                if(defender)
                {
                    name.format("salvage_guard_home_radar_%d",i);
                    salvagePreviewRemember(name.str(),*defender->getPosition());
                }
            }
        }
    }

    // USA05 has two river crossings. Only the GLA enemy receives toxin
    // tunnels, with two flanking the enemy-side end of each crossing.
    if(hard && battlefield && !army.power)
        salvageGLABridgeDefenses(enemy,burton,end);

	// Scouts patrol three lanes; guards defend three caches and the enemy HQ.
	static const char *lanes[]={"west","east","road"};
	if (hard)
	{
		salvagePreviewRoadPatrols(burton,enemy);
		// Choose a connected road near the approach for the forward outpost.
		const Real forwardFraction = battlefield ? battlefield->forwardFraction : 0.58f;
		Coord3D forward={start.x+(end.x-start.x)*forwardFraction,start.y+(end.y-start.y)*forwardFraction,0};
		Int route=-1,node=0;Real best=1.0e20f;
		for(Int r=0;r<(Int)salvageRoadRoutes.size();++r)
			for(Int n=0;n<(Int)salvageRoadRoutes[r].size();++n)
			{
				const Real d=salvageRoadDistance(forward,salvageRoadRoutes[r][n]);
				if(d<best){best=d;route=r;node=n;}
			}
		if (route >= 0) forward = salvageRoadRoutes[route][node];
		// Forward construction is terrain-checked at actual build time.
		pos=forward;pos.x+=180;pos.y+=120;salvagePreviewRemember("salvage_enemy_forward_power",pos);
		pos=forward;pos.x+=260;pos.y+=220;salvagePreviewRemember("salvage_enemy_forward_barracks",pos);
		pos=forward;pos.x-=160;pos.y+=80;salvagePreviewRemember("salvage_enemy_forward_defense",pos);
	}
	else for (Int i=0;i<3;++i)
	{
		const Real offset=(i==0 ? -330.0f : i==1 ? 330.0f : 0.0f);
		Coord3D patrol[3];
		for (Int leg=0;leg<3;++leg)
		{
			const Real f=0.76f-0.22f*leg;
			pos.x=start.x+(end.x-start.x)*f+offset;
			pos.y=start.y+(end.y-start.y)*f;pos.z=0;
			if (!salvagePreviewFindSpot(pos,nullptr,enemy,patrol[leg],burton))
				patrol[leg]=leg ? patrol[leg-1] : start;
			AsciiString name;name.format("salvage_scout_%s_%d",lanes[i],leg);
			salvagePreviewRemember(name.str(),patrol[leg]);
		}
		AsciiString scout;scout.format("salvage_scout_%s_1",lanes[i]);
		salvagePreviewSpawn(i==2?army.light:army.infantry,scout.str(),enemy,patrol[0],burton);
		if (i!=2)
		{
			pos=patrol[0];pos.x+=45;
			scout.format("salvage_scout_%s_2",lanes[i]);
			salvagePreviewSpawn(army.infantry,scout.str(),enemy,pos,burton);
		}
	}
	if(hard)
	{
		// Dedicated home defenders: no road assignments, reinforcements or scout alerts.
		static const Real posts[][2]={{-380,-120},{-300,-290},{-90,-370},{250,-310},{390,-40},{-330,220}};
		for(Int i=0;i<6;++i)
		{
			pos=end;pos.x+=posts[i][0];pos.y+=posts[i][1];pos.z=0;
			AsciiString name;name.format("salvage_guard_sniper_%d",i);
			Object *guard=salvagePreviewSpawn(army.guard,name.str(),enemy,pos,burton);
			if(guard){name.format("salvage_guard_home_sniper_%d",i);salvagePreviewRemember(name.str(),*guard->getPosition());}
		}
	}
	for (Int i=0;i<(hard?12:8);++i)
	{
		const Real f=i<4?0.36f:i<6?0.53f:i<8?0.90f:0.70f+0.06f*(i-8);
		pos.x=start.x+(end.x-start.x)*f+(i%2?130.0f:-130.0f)+(i<4?(i/2?220.0f:-220.0f):0.0f);
		pos.y=start.y+(end.y-start.y)*f;pos.z=0;
		AsciiString name;name.format("salvage_guard_%d",i);
		const char *type=i==6 || (hard && i==9) ? army.light :
			i==7 || (hard && i==11) ? army.tank :
			hard && i%3==2 ? army.rocket : army.infantry;
		Object *guard=salvagePreviewSpawn(type,name.str(),enemy,pos,burton);
		if (guard)
		{
			name.format("salvage_guard_home_%d",i);
			salvagePreviewRemember(name.str(),*guard->getPosition());
		}
	}
	if (pierStart || map.endsWithNoCase("Maps\\MD_CHI04\\MD_CHI04.map"))
		salvageStartHeroInsertion(heroStart, insertionHeroes, burton, pierStart);
	else if (map.endsWithNoCase("Maps\\MD_CHI05\\MD_CHI05.map"))
		salvageStartChinookInsertion(*burton->getPosition(), insertionHeroes, burton);
}

static void placeNetworkBuildingsForPlayer(Int slotNum, const GameSlot *pSlot, Player *pPlayer, const PlayerTemplate *pTemplate)
{
	Int startPos = pSlot->getStartPos();
	AsciiString waypointName;
	waypointName.format("Player_%d_Start", startPos+1); // start pos waypoints are 1-based

	AsciiString rallyWaypointName;
	rallyWaypointName.format("Player_%d_Rally", startPos+1); // start pos waypoints are 1-based

	Waypoint *waypoint = findNamedWaypoint(waypointName);
	Waypoint *rallyWaypoint = findNamedWaypoint(rallyWaypointName);
	DEBUG_ASSERTCRASH(waypoint, ("Player %d has no starting waypoint (Player_%d_Start)", slotNum, startPos));
	if (!waypoint)
		return;

	Coord3D pos = *waypoint->getLocation();
	pos.z = TheTerrainLogic->getGroundHeight( pos.x, pos.y );

	// Dedicated cooperative scenario: each human slot starts with its own
	// hero, no standard command centre or construction unit.
	if (operationSalvageOpeningEnabled() && operationSalvageParticipant(pPlayer))
	{
		static const char *const heroes[] = {
			"AmericaInfantryColonelBurton", "ChinaInfantryBlackLotus", "Demo_GLAInfantryJarmenKell"
		};
		if (slotNum >= 0 && slotNum < 3)
		{
			Object *hero = placeObjectAtPosition(slotNum, AsciiString(heroes[slotNum]), pos, pPlayer, pTemplate);
			if (hero)
			{
				pPlayer->onUnitCreated(nullptr, hero);
#if defined(_WIN32)
				// Isolated opening test only: place one marked abandoned dozer
				// outside the capture radius of the first hero.
				if (slotNum == 0 && std::getenv("GENERALS_RESYNC_TEST_USERDATA") &&
					std::getenv("GENERALS_SALVAGE_TEST") && std::getenv("GENERALS_SALVAGE_OPENING_TEST") && !std::getenv("GENERALS_SALVAGE_MAP_TEST"))
				{
					Coord3D abandonedPos = *hero->getPosition();
					abandonedPos.x += 85.0f;
					abandonedPos.z = TheTerrainLogic->getGroundHeight(abandonedPos.x, abandonedPos.y);
					Object *abandoned = placeObjectAtPosition(slotNum, AsciiString("AmericaVehicleDozer"),
						abandonedPos, ThePlayerList->getNeutralPlayer(), pTemplate);
					if (abandoned)
						abandoned->setName(AsciiString("salvage_capture_proof"));
				}
#endif
			}
		}
		return;
	}

	AsciiString buildingTemplateName = pTemplate->getStartingBuilding();

	DEBUG_ASSERTCRASH(!buildingTemplateName.isEmpty(), ("no starting building type for player %d (playertemplate %ls)",
		slotNum, pTemplate->getDisplayName().str()));
	if (buildingTemplateName.isEmpty())
		return;

	DEBUG_LOG(("Placing starting building at waypoint %s", waypointName.str()));
	Object *conYard = placeObjectAtPosition(slotNum, buildingTemplateName, pos, pPlayer, pTemplate);

	if (!conYard)
		return;

	pPlayer->onStructureCreated(nullptr, conYard);
	pPlayer->onStructureConstructionComplete(nullptr, conYard, FALSE);

	//pos.x -= conYard->getGeometryInfo().getBoundingSphereRadius()/2;
	pos.y -= conYard->getGeometryInfo().getBoundingSphereRadius()/2;
	pos.z = TheTerrainLogic->getGroundHeight( pos.x, pos.y );

	if (rallyWaypoint)
	{
		pos = *rallyWaypoint->getLocation();
		pos.z = TheTerrainLogic->getGroundHeight( pos.x, pos.y );
	}

	for (Int i=0; i<MAX_MP_STARTING_UNITS; ++i)
	{
		AsciiString objName = pTemplate->getStartingUnit(i);
		if (objName.isNotEmpty())
		{
			Coord3D objPos = pos;
			FindPositionOptions options;
			options.minRadius = conYard->getGeometryInfo().getBoundingSphereRadius() * 0.7f;
			options.maxRadius = conYard->getGeometryInfo().getBoundingSphereRadius() * 1.3f;
			DEBUG_LOG(("Placing starting object %d (%s)", i, objName.str()));
			ThePartitionManager->update();
			Bool foundPos = ThePartitionManager->findPositionAround(&pos, &options, &objPos);
			if (foundPos)
			{
				Object *unit = placeObjectAtPosition(slotNum, objName, objPos, pPlayer, pTemplate);
				if (unit) {
					pPlayer->onUnitCreated(nullptr, unit);
				}
			}
			else
			{
				DEBUG_LOG(("Could not find position"));
			}
		}
	}
#if defined(_WIN32)
	// Guaranteed enemy for the real death/bounty fixture, independent of
	// the stock opposing army's selected faction or its AI build timing.
	if (slotNum == 3 && std::getenv("GENERALS_RESYNC_TEST_USERDATA") &&
		std::getenv("GENERALS_SALVAGE_TEST"))
	{
		Coord3D testPosition = *conYard->getPosition();
		testPosition.x += 75.0f;
		testPosition.z = TheTerrainLogic->getGroundHeight(testPosition.x, testPosition.y);
		Object *testEnemy=placeObjectAtPosition(slotNum, AsciiString("AmericaInfantryRanger"), testPosition, pPlayer, pTemplate);
		fprintf(stderr, "SALVAGE_SPAWN frame=%u player=%d active=%d observer=%d dead=%d any=%d owner=%d\n", TheGameLogic->getFrame(), pPlayer->getPlayerIndex(), pPlayer->isPlayerActive(), pPlayer->isPlayerObserver(), pPlayer->isPlayerDead(), pPlayer->hasAnyObjects(), testEnemy ? testEnemy->getControllingPlayer()->getPlayerIndex() : -1);


		if (testEnemy)
			testEnemy->setName(AsciiString("salvage_test_enemy"));
	}
#endif
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
LoadScreen *GameLogic::getLoadScreen( Bool loadingSaveGame )
{
	switch (m_gameMode)
	{
	case GAME_SHELL:
		return NEW ShellGameLoadScreen;
		break;
	case GAME_SINGLE_PLAYER:
	{
		Campaign* currentCampaign = TheCampaignManager->getCurrentCampaign();
		if( currentCampaign && loadingSaveGame == FALSE )
		{
			if ( currentCampaign->m_isChallengeCampaign)
			{
				return NEW ChallengeLoadScreen;
			}
			return NEW SinglePlayerLoadScreen;
		}
		else
			return NEW ShellGameLoadScreen;
		break;
	}
	case GAME_SKIRMISH:
		return NEW MultiPlayerLoadScreen;
		break;
	case GAME_LAN:
		return NEW MultiPlayerLoadScreen;
		break;
	case GAME_REPLAY:
		return NEW ShellGameLoadScreen;
		break;
	case GAME_INTERNET:
		return NEW GameSpyLoadScreen;
		break;
	case GAME_NONE:
	default:
		return nullptr;
	}

}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void handleNameChange( MapObject *mapObj )
{
	if( !mapObj->getName().compare( "AmericaTankLeopard" ) )
	{
		mapObj->setName( "AmericaTankCrusader" );
		const ThingTemplate *thingTemplate = TheThingFactory->findTemplate( mapObj->getName() );
		mapObj->setThingTemplate( thingTemplate );
	}
	if( !mapObj->getName().compare( "AmericaVehicleHumVee" ) )
	{
		mapObj->setName( "AmericaVehicleHumvee" );
		const ThingTemplate *thingTemplate = TheThingFactory->findTemplate( mapObj->getName() );
		mapObj->setThingTemplate( thingTemplate );
	}
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
static void checkForDuplicateColors( GameInfo *game )
{
	if(!game)
		return;
	Int i;

	// In QuickMatch, people can possibly set preferred color and house.
	// Here, we check for collisions in the color choice.  If there is a
	// collision, the first player will get the color, and the other(s)
	// will map to random.
	for (i=MAX_SLOTS-1; i>=0; --i)
	{
		GameSlot *slot = game->getSlot(i);

		if (!slot || !slot->isOccupied())
			continue;

		Int colorIdx = slot->getColor();
		if (colorIdx < 0 || colorIdx >= TheMultiplayerSettings->getNumColors())
			continue; // don't need to fix up random ones

		slot->setColor(-1);
		if (!game->isColorTaken(colorIdx))
		{
			// we were the only one using the color.  it is safe to keep using it.
			slot->setColor(colorIdx);
		}
		else if (colorIdx >= 0)
		{
			DEBUG_LOG(("Clearing color %d for player %d", colorIdx, i));
		}
	}
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
static void populateRandomSideAndColor( GameInfo *game )
{
	if(!game)
		return;
	Int i;

#define MORE_RANDOM
#ifdef MORE_RANDOM
	std::vector<Int> startSlots;
	for (i = 0; i < ThePlayerTemplateStore->getPlayerTemplateCount(); ++i)
	{
		const PlayerTemplate* ptTest = ThePlayerTemplateStore->getNthPlayerTemplate(i);
		if (!ptTest || ptTest->getStartingBuilding().isEmpty())
			continue;

		if ( game->oldFactionsOnly() && !ptTest->isOldFaction() )
		  continue;

		// Prevent from selecting the disabled Generals.
		// This is also enforced at GUI setup (GUIUtil.cpp).
		// @todo: unlock these when something rad happens

		// TheSuperHackers @logic-client-separation helmutbuhler 11/04/2025
		// TheChallengeGenerals belongs to client, we shouldn't depend on that here.
		Bool disallowLockedGenerals = TRUE;
		const GeneralPersona *general = TheChallengeGenerals->getGeneralByTemplateName(ptTest->getName());
		Bool startsLocked = general ? !general->isStartingEnabled() : FALSE;
		if (disallowLockedGenerals && startsLocked)
			continue;

		startSlots.push_back(i);
	}
#endif

	for (i=0; i<MAX_SLOTS; ++i)
	{
		GameSlot *slot = game->getSlot(i);

		if (!slot || !slot->isOccupied())
			continue;

		// clean up random factions
		Int playerTemplateIdx = slot->getPlayerTemplate();
		DEBUG_LOG(("Player %d has playerTemplate index %d", i, playerTemplateIdx));
		while (playerTemplateIdx != PLAYERTEMPLATE_OBSERVER && (playerTemplateIdx < 0 || playerTemplateIdx >= ThePlayerTemplateStore->getPlayerTemplateCount()))
		{
			DEBUG_ASSERTCRASH(playerTemplateIdx == PLAYERTEMPLATE_RANDOM, ("Non-random bad playerTemplate %d in slot %d", playerTemplateIdx, i));
#ifdef MORE_RANDOM
			// our RNG is basically shit -- horribly nonrandom at the start of the sequence.
			// get a few values at random to get rid of the dreck.
			// there's no mathematical basis for this, but empirically, it helps a lot.
			UnsignedInt silly = GetGameLogicRandomSeed() % 7;
			for (UnsignedInt poo = 0; poo < silly; ++poo)
			{
				GameLogicRandomValue(0, 1);	// ignore result
			}
			Int idxIdx = GameLogicRandomValue(0, 1000) % startSlots.size();
			playerTemplateIdx = startSlots[idxIdx];
#else
			playerTemplateIdx = GameLogicRandomValue(0, ThePlayerTemplateStore->getPlayerTemplateCount()-1);
#endif
			const PlayerTemplate* pt = ThePlayerTemplateStore->getNthPlayerTemplate(playerTemplateIdx);
			if (!pt || pt->getStartingBuilding().isEmpty())
			{
#ifdef MORE_RANDOM
				DEBUG_CRASH(("should not be possible"));
#endif
				playerTemplateIdx = -1; // only pick playable factions
			}
			else
			{
				DEBUG_LOG(("Setting playerTemplateIdx %d to %d", i, playerTemplateIdx));
				slot->setPlayerTemplate(playerTemplateIdx);
			}
		}

		Int colorIdx = slot->getColor();
		if (colorIdx < 0 || colorIdx >= TheMultiplayerSettings->getNumColors())
		{
			DEBUG_ASSERTCRASH(colorIdx == -1, ("Non-random bad color %d in slot %d", colorIdx, i));
			while (colorIdx == -1)
			{
				colorIdx = GameLogicRandomValue(0, TheMultiplayerSettings->getNumColors()-1);
				if (game->isColorTaken(colorIdx))
					colorIdx = -1;
			}
			DEBUG_LOG(("Setting color %d to %d", i, colorIdx));
			slot->setColor(colorIdx);
		}
	}
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
static const WaypointMap s_emptyWaypoints = WaypointMap();

static void populateRandomStartPosition( GameInfo *game )
{
	if(!game)
		return;

	Int i;
	Int numPlayers = MAX_SLOTS;
	const MapMetaData *md = TheMapCache->findMap( game->getMap() );
	if (md)
		numPlayers = md->m_numPlayers;
	else
		printf("Could not find map \"%s\"\n", game->getMap().str());
	DEBUG_ASSERTCRASH( md , ("Could not find map %s in the mapcache", game->getMap().str()));

	// generate a map of start spot distances
	Real startSpotDistance[MAX_SLOTS][MAX_SLOTS];
	for (i=0; i<MAX_SLOTS; ++i)
	{
		for (Int j=0; j<MAX_SLOTS; ++j)
		{
			if (i != j && (i<numPlayers && j<numPlayers))
			{
				const WaypointMap& waypoints = md ? md->m_waypoints : s_emptyWaypoints;
				AsciiString w1, w2;
				w1.format("Player_%d_Start", i+1);
				w2.format("Player_%d_Start", j+1);
				WaypointMap::const_iterator c1 = waypoints.find(w1);
				WaypointMap::const_iterator c2 = waypoints.find(w2);
				if (c1 == waypoints.end() || c2 == waypoints.end())
				{
					// couldn't find a waypoint.  must be kinda far away.
					startSpotDistance[i][j] = 1000000.0f;
				}
				else
				{
					Coord3D p1 = c1->second;
					Coord3D p2 = c2->second;
					startSpotDistance[i][j] = WWMath::Sqrt( sqr(p1.x-p2.x) + sqr(p1.y-p2.y) );
				}
			}
			else
			{
				startSpotDistance[i][j] = 0.0f; // not gonna need this
			}
		}
	}

	// see if a start spot has been chosen at all yet
	Bool hasStartSpotBeenPicked = FALSE;
	Bool taken[MAX_SLOTS];
	for (i=0; i<MAX_SLOTS; ++i)
	{
		taken[i] = (i<numPlayers)?FALSE:TRUE;
	}
	for (i=0; i<MAX_SLOTS; ++i)
	{
		GameSlot *slot = game->getSlot(i);

		if (!slot || !slot->isOccupied() || slot->getPlayerTemplate() == PLAYERTEMPLATE_OBSERVER)
			continue;

		Int posIdx = slot->getStartPos();
		if (posIdx >= 0 && posIdx < numPlayers && posIdx < MAX_SLOTS)
		{
			hasStartSpotBeenPicked = TRUE;
			taken[posIdx] = TRUE;
		}
	}

#if 0  //GS  The old way puts everyone as far apart as possible.
	// now pick non-observer spots
	for (i=0; i<MAX_SLOTS; ++i)
	{
		GameSlot *slot = game->getSlot(i);

		if (!slot || !slot->isOccupied() || slot->getPlayerTemplate() == PLAYERTEMPLATE_OBSERVER)
			continue;

		// clean up random start spots
		Int posIdx = slot->getStartPos();
		if (posIdx < 0 || posIdx >= numPlayers)
		{
			DEBUG_ASSERTCRASH(posIdx == -1, ("Non-random bad start position %d in slot %d", posIdx, i));
			if (hasStartSpotBeenPicked)
			{
				// pick the farthest spot away
				Real farthestDistance = 0.0f;
				Int farthestIndex = -1;
				for (posIdx = 0; posIdx < numPlayers; ++posIdx)
				{
					if (!taken[posIdx])
					{
						if (farthestIndex < 0)
						{
							farthestIndex = posIdx; // take this one as best if none else
							for (Int n=0; n<numPlayers; ++n)
							{
								if (taken[n] && n != posIdx)
									farthestDistance += startSpotDistance[posIdx][n];
							}
						}
						else
						{
							Real dist = 0.0f;
							for (Int n=0; n<numPlayers; ++n)
							{
								if (taken[n] && n != posIdx)
									dist += startSpotDistance[posIdx][n];
							}
							if (dist > farthestDistance)
							{
								farthestDistance = dist;
								farthestIndex = posIdx;
							}
						}
					}
				}
				DEBUG_ASSERTCRASH(farthestIndex >= 0, ("Couldn't find a farthest spot!"));
				slot->setStartPos(farthestIndex);
				taken[farthestIndex] = TRUE;
			}
			else
			{
				// We're the first real spot.  Pick randomly.
				// This while loop shouldn't be necessary, since we're first.  Why not, though?
				while (posIdx == -1)
				{
					posIdx = GameLogicRandomValue(0, numPlayers-1);
					if (game->isStartPositionTaken(posIdx))
						posIdx = -1;
				}
				DEBUG_LOG(("Setting start position %d to %d (random choice)", i, posIdx));
				slot->setStartPos(posIdx);
				taken[posIdx] = TRUE;
				hasStartSpotBeenPicked = TRUE;
			}
		}
	}
#else  //GS  The new way puts teammates next to each other.
	Int teamPosIdx[MAX_SLOTS];
	for (i=0; i<MAX_SLOTS; ++i)
		teamPosIdx[i] = -1;  //team has no starting position yet

	// now pick non-observer spots
	for (i=0; i<MAX_SLOTS; ++i)
	{
		GameSlot *slot = game->getSlot(i);

		if (!slot || !slot->isOccupied() || slot->getPlayerTemplate() == PLAYERTEMPLATE_OBSERVER)
			continue;  //slot not used

		Int posIdx = slot->getStartPos();
		if (posIdx >= 0  &&  posIdx < numPlayers)
			continue;  //position already assigned
		DEBUG_ASSERTCRASH(posIdx == -1, ("Non-random bad start position %d in slot %d", posIdx, i));

		//choose a starting position
		Int team = slot->getTeamNumber();
		if( !hasStartSpotBeenPicked )
		{
			// We're the first real spot.  Pick randomly.
			while (posIdx == -1)
			{
				// This while loop shouldn't be neccessary, since we're first.  Why not, though?
				posIdx = GameLogicRandomValue(0, numPlayers-1);
				if (game->isStartPositionTaken(posIdx))
					posIdx = -1;
			}
			DEBUG_LOG(("Setting start position %d to %d (random choice)", i, posIdx));
			hasStartSpotBeenPicked = TRUE;
			slot->setStartPos(posIdx);
			taken[posIdx] = TRUE;
			if( team > -1 )
				teamPosIdx[team] = posIdx;  //remember where this team is
		} else
		{
			//pick teams far apart, team members close together
			if( team < 0  ||  teamPosIdx[ team ] == -1 )  //if team None or team not yet placed
			{
				//pick position furthest from all other teams
				Real farthestDistance = 0.0f;
				Int farthestIndex = -1;
				for (posIdx = 0; posIdx < numPlayers; ++posIdx)
				{
					if (taken[posIdx])
						continue;  //skip occupied positions

					if (farthestIndex < 0)
					{
						//take this one as best if none else
						farthestIndex = posIdx;
						for (Int n=0; n<numPlayers; ++n)
						{
							if (taken[n] && n != posIdx)
								farthestDistance += startSpotDistance[posIdx][n];
						}
					}
					else
					{
						//find empty position furthest from all taken positions
						Real dist = 0.0f;
						for (Int n=0; n<numPlayers; ++n)
						{
							if (taken[n] && n != posIdx)
								dist += startSpotDistance[posIdx][n];
						}
						if (dist > farthestDistance)
						{
							farthestDistance = dist;
							farthestIndex = posIdx;
						}
					}
				}

				DEBUG_ASSERTCRASH(farthestIndex >= 0, ("Couldn't find a farthest spot!"));
				slot->setStartPos(farthestIndex);
				taken[farthestIndex] = TRUE;
				if( team > -1 )
					teamPosIdx[team] = farthestIndex;  //remember where this team is
			}
			else  //team already has a starting position
			{
				//pick position closest to team
				Real closestDist = FLT_MAX;
				Int  closestIdx = 0;
				for( Int n=0;  n < numPlayers;  ++n )
				{
					Real dist = startSpotDistance[ teamPosIdx[team] ][n];
					if( !taken[n]  &&  dist < closestDist )
					{
						//found a better match
						closestDist = dist;
						closestIdx = n;
					}
				}
				DEBUG_ASSERTCRASH( closestDist < FLT_MAX, ("Couldn't find a closest starting position!"));
				slot->setStartPos(closestIdx);
				taken[closestIdx] = TRUE;
			}
		}
	}
#endif // 0

	// now go back & assign observer spots
	Int numPlayersInGame = 0;
	for (i=0; i<MAX_SLOTS; ++i)
	{
		const GameSlot *slot = game->getConstSlot(i);
		if (slot->isOccupied() && slot->getPlayerTemplate() != PLAYERTEMPLATE_OBSERVER)
			++numPlayersInGame;
	}
	for (i=0; i<MAX_SLOTS; ++i)
	{
		GameSlot *slot = game->getSlot(i);

		if (!slot || !slot->isOccupied())
			continue;

		if (slot->getPlayerTemplate() != PLAYERTEMPLATE_OBSERVER)
			continue;

		// clean up random start spots
		Int posIdx = -1;
		if (numPlayersInGame == 0)
			posIdx = 0;
		while (posIdx == -1)
		{
			posIdx = GameLogicRandomValue(0, numPlayers-1);
			if (!game->isStartPositionTaken(posIdx))
				posIdx = -1;
		}
		DEBUG_LOG(("Setting observer start position %d to %d", i, posIdx));
		slot->setStartPos(posIdx);
	}
}

// ------------------------------------------------------------------------------------------------
/** Update the load screen progress */
// ------------------------------------------------------------------------------------------------
void GameLogic::updateLoadProgress( Int progress )
{

	if( m_loadScreen && !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE", nullptr, 0) )
		m_loadScreen->update( progress );

	if (TheGameEngine->getQuitting() || m_quitToDesktopAfterMatch)
	{
		throw QuitGameException();
	}
}

// ------------------------------------------------------------------------------------------------
/** Delete the load screen */
// ------------------------------------------------------------------------------------------------
void GameLogic::deleteLoadScreen()
{

	delete m_loadScreen;
	m_loadScreen = nullptr;

}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void GameLogic::updateDisplayBusyState()
{
	const Bool busySystem = isInInteractiveGame() && !isGamePaused();
	const Bool busyDisplay = busySystem && !TheGlobalData->m_headless;

	OSDisplaySetBusyState(busyDisplay, busySystem);
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void GameLogic::setGameMode( GameMode mode )
{
	GameMode prev = m_gameMode;
	m_gameMode = mode;

	TheMouse->onGameModeChanged(prev, mode);

	updateDisplayBusyState();
}

// ------------------------------------------------------------------------------------------------
/** Entry point for starting a new game, the engine is already in clean state at this
	* point and ready to load up with all the data */
// ------------------------------------------------------------------------------------------------
void GameLogic::startNewGame( Bool loadingSaveGame )
{
	try
	{
		tryStartNewGame(loadingSaveGame);
	}
	catch (QuitGameException&)
	{
		if (m_quitToDesktopAfterMatch && TheGameEngine)
		{
			TheGameEngine->setQuitting(TRUE);
		}
	}
}

void GameLogic::tryStartNewGame( Bool loadingSaveGame )
{

	#ifdef DUMP_PERF_STATS
	__int64 startTime64;
	__int64 endTime64,freq64;
	GetPrecisionTimerTicksPerSec(&freq64);
	GetPrecisionTimer(&startTime64);
	#endif

	// reset the frame counter
	m_frame = 0;
	m_hasUpdated = FALSE;

#ifdef DEBUG_CRC
	// TheSuperHackers @info helmutbuhler 04/09/2025
	// Let CRC Logger know that a new game was started.
	CRCDebugStartNewGame();
#endif

	setLoadingMap( TRUE );

	if( loadingSaveGame == FALSE )
	{

		// record pristine map name when we're loading from the map (not a save game)
		TheGameState->setPristineMapName( TheGlobalData->m_mapName );

		//
		// sanity, the pristine map should never start with "Save", otherwise that would be
		// a map from the save directory
		//
		if (TheGameState->isInSaveDirectory(TheGlobalData->m_mapName))
		{

			DEBUG_CRASH(( "FATAL SAVE/LOAD ERROR! - Setting a pristine map name that refers to a map in the save directory.  The pristine map should always refer to the ORIGINAL map in the Maps directory, if the pristine map string is corrupt then map.ini files will not load correctly." ));

		}

		if( m_startNewGame == FALSE )
		{
			/// @todo: Here is where we would look at the game mode & play an intro movie or something.
			// Failing that, we just set the flag so the actual game can start from a uniform
			// entry point (startNewGame() called from update()).
			if( m_gameMode == GAME_SINGLE_PLAYER )
			{

				if(m_background)
				{
					m_background->destroyWindows();
					deleteInstance(m_background);
					m_background = nullptr;
				}
				m_loadScreen = getLoadScreen( loadingSaveGame );
				if(m_loadScreen)
				{
					TheWritableGlobalData->m_loadScreenRender = TRUE;	///< mark it so only a few select things are rendered during load
					m_loadScreen->init(nullptr);
				}

			}

			m_startNewGame = TRUE;
			return;

		}

	}

	m_rankLevelLimit = 1000;	// this is reset every game.

	//
	// only reset the next object ID allocator counter when we're not loading a save game.
	// for save games, we read this value out of the save game file and it is important
	// that we preserve it as we load and execute the game
	//
	if( loadingSaveGame == FALSE )
		m_nextObjID = (ObjectID)1;

	TheWritableGlobalData->m_loadScreenRender = TRUE;	///< mark it so only a few select things are rendered during load
	TheWritableGlobalData->m_TiVOFastMode = FALSE;	//always disable the TIVO fast-forward mode at the start of a new game.

	Campaign* currentCampaign = TheCampaignManager->getCurrentCampaign();
	Bool isChallengeCampaign = m_gameMode == GAME_SINGLE_PLAYER && currentCampaign && currentCampaign->m_isChallengeCampaign;

	// Fill in the game color and Factions before we do the Load Screen
	TheGameInfo = nullptr;
	if (TheNetwork)
	{
		if (TheLAN)
		{
			DEBUG_LOG(("Starting network game"));
			TheGameInfo = TheLAN->GetMyGame();
		}
		else
		{
			DEBUG_LOG(("Starting gamespy game"));
			TheGameInfo = TheGameSpyGame;	/// @todo: MDC add back in after demo
		}
	}
	else
	{
		if (TheRecorder && TheRecorder->isPlaybackMode())
		{
			TheGameInfo = TheRecorder->getGameInfo();
		}
		else if(m_gameMode == GAME_SKIRMISH)
		{
		  TheGameInfo = TheSkirmishGameInfo;
		}
		else if(isChallengeCampaign)
		{
			TheGameInfo = TheChallengeGameInfo;
		}
	}

  // On a NEW game, we need to copy the superweapon restrictions from the game info to here
  // (because TheGameInfo is not always saved and doesn't carry over to replays). On a save
  // game, we save the superweapon restrictions in GameLogic::xfer()
  if ( !loadingSaveGame )
  {
    if ( TheGameInfo )
    {
      m_superweaponRestriction = TheGameInfo->getSuperweaponRestriction();
    }
    else
    {
      // ??? Apparently this is legit? Oh well, use defaults
      m_superweaponRestriction = 0;
    }
  }

	checkForDuplicateColors( TheGameInfo );

	Bool isSkirmishOrSkirmishReplay = FALSE;
	if (TheGameInfo)
	{
		for (Int i=0; i<MAX_SLOTS; ++i)
		{
			GameSlot *slot = TheGameInfo->getSlot(i);
			if (!loadingSaveGame) {
				if (slot->hasSavedOriginalSetup())
				{
					DEBUG_ASSERTCRASH(m_gameMode == GAME_SKIRMISH, ("Expected GAME_SKIRMISH but got %s", toString(m_gameMode)));

					// TheSuperHackers @fix Caball009 19/03/2026 Random color, position and faction are based on the logical seed. For improved determinism,
					// restarted games now set the original values so that the games start with the exact same logical seed values as the first time.
					slot->setColor(slot->getOriginalColor());
					slot->setStartPos(slot->getOriginalStartPos());
					slot->setPlayerTemplate(slot->getOriginalPlayerTemplate());
				}
				else
				{
					slot->saveOriginalSetup();
				}
			}
			if (slot->isAI())
			{
				isSkirmishOrSkirmishReplay = TRUE;
			}
		}
	} else {
		if (m_gameMode == GAME_SINGLE_PLAYER)	{
			delete TheSkirmishGameInfo;
			TheSkirmishGameInfo = nullptr;
		}
	}

	populateRandomSideAndColor( TheGameInfo );
	populateRandomStartPosition( TheGameInfo );

	//****************************//
	// Start the LoadScreen Now!	//
	//****************************//

	// Get the m_loadScreen for this kind of game
	if(!m_loadScreen && !(TheRecorder && TheRecorder->getMode() == RECORDERMODETYPE_SIMULATION_PLAYBACK))
	{
		m_loadScreen = getLoadScreen( loadingSaveGame );
		if(m_loadScreen)
		{
			TheMouse->setVisibility(FALSE);
			m_loadScreen->init(TheGameInfo);

			updateLoadProgress( LOAD_PROGRESS_START );
		}
	}
	if(m_background)
	{
		m_background->destroyWindows();
		deleteInstance(m_background);
		m_background = nullptr;
	}
	setFPMode();
	if(TheCampaignManager)
		TheCampaignManager->SetVictorious(FALSE);
	m_startNewGame = FALSE;

	// update the loadscreen
	if(m_loadScreen)
		updateLoadProgress(LOAD_PROGRESS_POST_PARTICLE_INI_LOAD);

	DEBUG_ASSERTCRASH(m_frame == 0, ("framecounter expected to be 0 here"));

	const bool salvageCampaign = operationSalvageCampaignPreview() && (!loadingSaveGame || isInLanGame());
	const bool salvageNetwork = salvageCampaign && TheGameInfo && isInLanGame();
	if(salvageCampaign)
	{
		salvagePreviewPoints.clear();salvageRoadRoutes.clear();salvageRoadAgents.clear();
        for(auto &retry:salvageBuildRetryFrame)retry=0;
        salvageExpansionSites.clear();salvageExpansionSearches.clear();salvageExpansionNextAttempt=0;
        salvageEconomyJob={};salvageEconomyReserve=0;
        salvageTravelStates.clear();
        for(Int i=0;i<3;++i)salvageAmmoReady[i]=salvageAmmoActive[i]=0;
        salvageBurns.clear();
        for(auto &m:salvageExtraction)m=SalvageExtraction{};
	}
	// Campaign mission INI overrides are not part of the Salvage rules.
	if (!salvageCampaign)
		loadMapINI( TheGlobalData->m_mapName );

	// Load the installed terrain; never write or duplicate its map file.
	TheTerrainLogic->loadMap( TheGlobalData->m_mapName, false );
	if (salvageCampaign)
	{
		TheSidesList->clear();
		static const char *const names[] = {"", "PlyrCivilian", "SalvageCommander", "SalvageEnemy"};
		const char *factions[] = {"", "FactionCivilian", "FactionAmerica", "FactionAmerica"};
        if (!salvageNetwork && std::getenv("GENERALS_SALVAGE_OBSERVE_AI"))
        {
            const AsciiString faction(std::getenv("GENERALS_SALVAGE_TEST_ENEMY_FACTION"));
            if (faction.compareNoCase("China") == 0)
                factions[3] = "FactionChina";
            else if (faction.compareNoCase("GLA") == 0)
                factions[3] = "FactionGLA";
        }
		for (Int i=0; i<(salvageNetwork?2:4); ++i)
		{
			Dict d;
			d.setAsciiString(TheKey_playerName, names[i]);
			d.setAsciiString(TheKey_playerFaction, factions[i]);
			d.setBool(TheKey_playerIsHuman, i==2);
			if (i==2 || i==3)
			{
				d.setAsciiString(TheKey_playerEnemies, names[i==2 ? 3 : 2]);
				d.setInt(TheKey_playerStartMoney, i==3 ? (operationSalvageHardPreview()?60000:8000) : 0);
				d.setUnicodeString(TheKey_playerDisplayName, i==2 ? L"Salvage Commander" : L"Enemy");
				d.setInt(TheKey_playerColor, TheMultiplayerSettings->getColor(i==2 ? 0 : 1)->getColor());
				d.setInt(TheKey_playerNightColor, TheMultiplayerSettings->getColor(i==2 ? 0 : 1)->getNightColor());
			}
			TheSidesList->addSide(&d);
			AsciiString teamName("team");
			teamName.concat(names[i]);
			d.clear();
			d.setAsciiString(TheKey_teamName, teamName);
			d.setAsciiString(TheKey_teamOwner, names[i]);
			d.setBool(TheKey_teamIsSingleton, TRUE);
			TheSidesList->addTeam(&d);
		}
	}
	// anytime the world's size changes, must reset the partition mgr
	//ThePartitionManager->init();

	// update the loadscreen
	updateLoadProgress(LOAD_PROGRESS_POST_LOAD_MAP);

	#ifdef DUMP_PERF_STATS
	GetPrecisionTimer(&endTime64);
	char Buf[256];
	sprintf(Buf,"After terrainlogic->loadmap=%f",((double)(endTime64-startTime64)/(double)(freq64)*1000.0));
		//DEBUG_LOG(("Placed a starting building for %s at waypoint %s", playerName.str(), waypointName.str()));
	DEBUG_LOG(("%s", Buf));
	#endif

	Int localSlot = 0;
	Int progressCount = LOAD_PROGRESS_SIDE_POPULATION;
	if (TheGameInfo)
	{

		if (TheGameEngine->isMultiplayerSession() || isSkirmishOrSkirmishReplay)
		{
			// Saves off any player, and resets the sides to 0 players so we can add the skirmish players.
			TheSidesList->prepareForMP_or_Skirmish();
		}

		//DEBUG_LOG(("Starting LAN game with %d players", game->getNumPlayers()));
		for (int i=0; i<MAX_SLOTS; ++i)
		{
			// Add a Side to TheSidesList
			GameSlot *slot = TheGameInfo->getSlot(i);

			if (!slot || !slot->isHuman())
			{
				m_progressComplete[i] = TRUE;
				lastHeardFrom(i);
			}

			if (!slot || !slot->isOccupied())
				continue;

			Dict d;
			d.clear();
			AsciiString playerName;
			playerName.format("player%d", i);
			d.setAsciiString(TheKey_playerName, playerName);
			d.setBool(TheKey_playerIsHuman, slot->isHuman());
			if(salvageNetwork && slot->isAI())d.setInt(TheKey_playerStartMoney,60000);
			d.setUnicodeString(TheKey_playerDisplayName, slot->getName());
			const PlayerTemplate* pt;
			if (slot->getPlayerTemplate() >= 0)
				pt = ThePlayerTemplateStore->getNthPlayerTemplate(slot->getPlayerTemplate());
			else
				pt = ThePlayerTemplateStore->findPlayerTemplate( TheNameKeyGenerator->nameToKey("FactionObserver") );
			if (pt)
			{
				d.setAsciiString(TheKey_playerFaction, KEYNAME(pt->getNameKey()));
			}

			if (TheGameInfo->isPlayerPreorder(i))
			{
				d.setBool(TheKey_playerIsPreorder, TRUE);
			}

			AsciiString enemiesString, alliesString;
			Int team = slot->getTeamNumber();
			DEBUG_LOG(("Looking for allies of player %d, team %d", i, team));
			for(int j=0; j < MAX_SLOTS; ++j)
			{
				GameSlot *teamSlot = TheGameInfo->getSlot(j);
				// for check to see if we're trying to add ourselves
				if(i == j || !teamSlot->isOccupied())
					continue;

				DEBUG_LOG(("Player %d is team %d", j, teamSlot->getTeamNumber()));

				AsciiString teamPlayerName;
				teamPlayerName.format("player%d", j);
				// if our team is None, or our team is not equal to their team,
				// then their our enemy
				Bool isEnemy = FALSE;
				if(team == -1 || teamSlot->getTeamNumber() != team ) isEnemy = TRUE;
				DEBUG_LOG(("Player %d is %s", j, (isEnemy)?"enemy":"ally"));

				if (isEnemy)
				{
					if(!enemiesString.isEmpty())
						enemiesString.concat(" ");
					enemiesString.concat(teamPlayerName);
				}
				else
				{
					// he's on our team, add him!
					if(!alliesString.isEmpty())
						alliesString.concat(" ");
					alliesString.concat(teamPlayerName);
				}
			}
			d.setAsciiString(TheKey_playerAllies, alliesString);
			d.setAsciiString(TheKey_playerEnemies, enemiesString);
			DEBUG_LOG(("Player %d's teams are: allies=%s, enemies=%s", i,alliesString.str(),enemiesString.str()));
/*

			Int colorIdx = slot->getColor();
			if (colorIdx < 0 || colorIdx >= TheMultiplayerSettings->getNumColors())
			{
				DEBUG_ASSERTCRASH(colorIdx == -1, ("Non-random bad color %d in slot %d", colorIdx, i));
				while (colorIdx == -1)
				{
					colorIdx = GameLogicRandomValue(0, TheMultiplayerSettings->getNumColors()-1);
					if (game->isColorTaken(colorIdx))
						colorIdx = -1;
				}
				DEBUG_LOG(("Setting color %d to %d", i, colorIdx));
				slot->setColor(colorIdx);
			}
			*/

			d.setInt(TheKey_playerColor, TheMultiplayerSettings->getColor(slot->getColor())->getColor());
			d.setInt(TheKey_playerNightColor, TheMultiplayerSettings->getColor(slot->getColor())->getNightColor());
			d.setInt(TheKey_multiplayerStartIndex, slot->getStartPos());
//			d.setBool(TheKey_multiplayerIsLocal, slot->isLocalPlayer());
//			d.setBool(TheKey_multiplayerIsLocal, slot->getIP() == game->getLocalIP());
			const Bool isLocalPlayer = slot->isHuman() && i == TheGameInfo->getLocalSlotNum();
			d.setBool(TheKey_multiplayerIsLocal, isLocalPlayer);

/*
			if (slot->getIP() == game->getLocalIP())
			{
				localSlot = i;
				DEBUG_LOG(("GameLogic::StartNewGame - local slot is %d", localSlot));
			}
*/

			// Salvage uses a scenario-scripted enemy rather than the stock skirmish AI.
			if (isSkirmishOrSkirmishReplay && !operationSalvageActive())
			{
				d.setBool(TheKey_playerIsSkirmish, true);
				switch (slot->getState()) {
					case SLOT_EASY_AI : d.setInt(TheKey_skirmishDifficulty, DIFFICULTY_EASY); break;
					case SLOT_MED_AI : d.setInt(TheKey_skirmishDifficulty, DIFFICULTY_NORMAL); break;
					case SLOT_BRUTAL_AI : d.setInt(TheKey_skirmishDifficulty, DIFFICULTY_HARD); break;
					default: break;	 // no setting.
				}
			}

			if (isLocalPlayer)
			{
				localSlot = i;
			}
			TheSidesList->addSide(&d);

			AsciiString playerTeamName;
			playerTeamName.set("team");
			playerTeamName.concat(playerName);

			d.clear();
			d.setAsciiString(TheKey_teamName, playerTeamName);
			d.setAsciiString(TheKey_teamOwner, playerName);
			d.setBool(TheKey_teamIsSingleton, true);
			TheSidesList->addTeam(&d);

			DEBUG_LOG(("Added side %d", i));
			updateLoadProgress(progressCount + i);
		}
	}
	//if(m_gameMode != GAME_REPLAY)
	//{

		// Always add in an observer Player
		Dict d;
		d.setAsciiString(TheKey_playerName, "ReplayObserver");
		d.setBool(TheKey_playerIsHuman, TRUE);
		d.setUnicodeString(TheKey_playerDisplayName, L"Observer");
		const PlayerTemplate* pt;
		pt = ThePlayerTemplateStore->findPlayerTemplate( TheNameKeyGenerator->nameToKey("FactionObserver") );
		if (pt)
		{
			d.setAsciiString(TheKey_playerFaction, KEYNAME(pt->getNameKey()));
		}
		d.setAsciiString(TheKey_playerAllies, AsciiString::TheEmptyString);
		d.setAsciiString(TheKey_playerEnemies, AsciiString::TheEmptyString);
		d.setInt(TheKey_playerColor, TheMultiplayerSettings->getColor(0)->getColor());
		d.setInt(TheKey_playerNightColor, TheMultiplayerSettings->getColor(0)->getNightColor());
		d.setInt(TheKey_multiplayerStartIndex, 0);
		d.setBool(TheKey_multiplayerIsLocal, FALSE);

		TheSidesList->addSide(&d);
		d.clear();
		d.setAsciiString(TheKey_teamName, "teamReplayObserver");
		d.setAsciiString(TheKey_teamOwner, "ReplayObserver");
		d.setBool(TheKey_teamIsSingleton, true);
		TheSidesList->addTeam(&d);
	//}
	TheSidesList->validateSides();

	// update the loadscreen
	updateLoadProgress(LOAD_PROGRESS_POST_SIDE_LIST_INIT);

	// update the player list to match the new map.
	TheTeamFactory->reset();
	if (salvageCampaign && operationSalvageHardPreview())
		TheScriptEngine->setGlobalDifficulty(DIFFICULTY_HARD);
	ThePlayerList->newGame();
	if (!loadingSaveGame)
		operationSalvageInitializeEconomy();

	// update the loadscreen
	updateLoadProgress(LOAD_PROGRESS_POST_PLAYER_LIST_RESET);

	// Tell the script engine that a newe set of scripts is loaded.
	TheScriptEngine->newMap();

	// update the loadscreen
	updateLoadProgress(LOAD_PROGRESS_POST_SCRIPT_ENGINE_NEW_MAP);

	if (TheGameEngine->isMultiplayerSession() || isSkirmishOrSkirmishReplay)
	{
		// if there are no other teams (happens for debugging) don't end the game immediately
		Int numTeams = 0; // this can be higher than expected, but is accurate for determining 0, 1, 2+
		Int lastTeam = -1;
		if (TheGameInfo)
		{
			for (int i=0; i<MAX_SLOTS; ++i)
			{
				const GameSlot *slot = TheGameInfo->getConstSlot(i);
				if (slot->isOccupied() && slot->getPlayerTemplate() != PLAYERTEMPLATE_OBSERVER)
				{
					if (slot->getTeamNumber() == -1 || slot->getTeamNumber() != lastTeam)
					{
						++numTeams;
						lastTeam = slot->getTeamNumber();
					}
				}
			}
		}

		if (numTeams > 1)
		{
			// add in the multiplayer victory/defeat scripts
			AsciiString path = "Data\\Scripts\\MultiplayerScripts.scb";
			CachedFileInputStream theInputStream;
			if (theInputStream.open(path))
			{
				ChunkInputStream *pStrm = &theInputStream;
				DataChunkInput file( pStrm );
				file.registerParser( "PlayerScriptsList", AsciiString::TheEmptyString, ScriptList::ParseScriptsDataChunk );
				if (!file.parse(nullptr)) {
					DEBUG_LOG(("ERROR - Unable to read in multiplayer scripts."));
					return;
				}
				ScriptList *scripts[MAX_PLAYER_COUNT];
				Int count = ScriptList::getReadScripts(scripts);
				if (count)
				{
					ScriptList *pSL = TheSidesList->getSideInfo(0)->getScriptList();
					if (pSL != nullptr)
					{
						Script *next = scripts[0]->getScript();
						while (next)
						{
							Script *dupe = next->duplicate();
							pSL->addScript(dupe, 0);
							next = next->getNext();
						}
					}
				}
				for (Int i=0; i<count; ++i)
				{
					deleteInstance(scripts[i]);
				}
			}
		}

		/*
		// add multiplayer single-player defeat script
		if (numTeams > 1)
		{
			AsciiString name;
			name.format("MultiplayerPlayerDefeat"); // name is for the ui in the editor
			Script *pNewScript = newInstance(Script);
			pNewScript->setName(name);

			Condition *pFalse1 = newInstance(Condition)(Condition::MULTIPLAYER_PLAYER_DEFEAT);
			OrCondition *pOr = newInstance(OrCondition);
			pOr->setFirstAndCondition(pFalse1);
			pNewScript->setOrCondition(pOr);

			ScriptAction *action = newInstance(ScriptAction)(ScriptAction::LOCALDEFEAT);
			pNewScript->setAction(action);

			ScriptList *pSL = TheSidesList->getSideInfo(0)->getScriptList();
			pSL->addScript(pNewScript, 0); // adds this as the player's first script (index 0)
		}

		// add multiplayer victory scripts
		if (numTeams > 1)
		{
			AsciiString name;
			name.format("MultiplayerVictory"); // name is for the ui in the editor
			Script *pNewScript = newInstance( Script );
			pNewScript->setName(name);

			Condition *pFalse1 = newInstance(Condition)(Condition::MULTIPLAYER_ALLIED_VICTORY);
			OrCondition *pOr = newInstance(OrCondition);
			pOr->setFirstAndCondition(pFalse1);
			pNewScript->setOrCondition(pOr);

			ScriptAction *action = newInstance(ScriptAction)(ScriptAction::VICTORY);
			pNewScript->setAction(action);

			ScriptList *pSL = TheSidesList->getSideInfo(0)->getScriptList();
			pSL->addScript(pNewScript, 0); // adds this as the player's first script (index 0)
		}

		// add multiplayer defeat scripts
		if (numTeams > 1)
		{
			AsciiString name;
			name.format("MultiplayerDefeat"); // name is for the ui in the editor
			Script *pNewScript = newInstance(Script);
			pNewScript->setName(name);

			Condition *pFalse1 = newInstance(Condition)(Condition::MULTIPLAYER_ALLIED_DEFEAT);
			OrCondition *pOr = newInstance(OrCondition);
			pOr->setFirstAndCondition(pFalse1);
			pNewScript->setOrCondition(pOr);

			ScriptAction *action = newInstance(ScriptAction)(ScriptAction::DEFEAT);
			pNewScript->setAction(action);

			ScriptList *pSL = TheSidesList->getSideInfo(0)->getScriptList();
			pSL->addScript(pNewScript, 0); // adds this as the player's first script (index 0)
		}
		*/
	}

	// update the loadscreen
	updateLoadProgress(LOAD_PROGRESS_POST_VICTORY_CONDITION_SETUP);

	Player *localPlayer = ThePlayerList->getLocalPlayer();

	// set the radar as on a new map
	TheRadar->newMap( TheTerrainLogic );

	// TheSuperHackers @tweak Force on radar for all observers.
	for (Int i = 0; i < MAX_PLAYER_COUNT; ++i)
	{
		Player *player = ThePlayerList->getNthPlayer(i);
		if (player->isPlayerObserver())
		{
			TheRadar->forceOn(i, TRUE);
		}
	}

	TheInGameUI->setClientQuiet( FALSE ); // okay to start beeping and stuff

	// Tell the multiplayer victory condition singleton that the players are created
	TheVictoryConditions->cachePlayerPtrs();
	TheVictoryConditions->setVictoryConditions(VICTORY_NOBUILDINGS);

	// update the loadscreen
	updateLoadProgress(LOAD_PROGRESS_POST_VICTORY_CONDITION_SET_VICTORY_CONDITION);

	// set the world extents to that of the map
	Region3D extent;
	TheTerrainLogic->getExtent( &extent );

	setWidth( extent.hi.x - extent.lo.x );
	setHeight( extent.hi.y - extent.lo.y );

	// anytime the world's size changes, must reset the partition mgr
	ThePartitionManager->init();
	ThePartitionManager->refreshShroudForLocalPlayer();// Can't do this until after init, and doesn't seem right to do in init

	TheGhostObjectManager->setLocalPlayerIndex(localPlayer->getPlayerIndex());
	TheGhostObjectManager->reset();

	// update the loadscreen
	updateLoadProgress(LOAD_PROGRESS_POST_GHOST_OBJECT_MANAGER_RESET);

	// update the terrain logic now that all is loaded
	TheTerrainLogic->newMap( loadingSaveGame );

	// update the loadscreen
	updateLoadProgress(LOAD_PROGRESS_POST_TERRAIN_LOGIC_NEW_MAP);

	#ifdef DUMP_PERF_STATS
	GetPrecisionTimer(&endTime64);
	sprintf(Buf,"After terrainlogic->newmap=%f",((double)(endTime64-startTime64)/(double)(freq64)*1000.0));
	DEBUG_LOG(("%s", Buf));
	#endif

		// Special case, load any bridge map objects.
	for (MapObject *pMapObj = MapObject::getFirstMapObject(); pMapObj; pMapObj = pMapObj->getNext())
	{

		if (pMapObj->getFlag(FLAG_BRIDGE_FLAGS) || pMapObj->getFlag(FLAG_ROAD_FLAGS))
			continue;	// these roads & bridges are special cased in the terrain side.

		// get thing template based from map object name
		const ThingTemplate *thingTemplate = pMapObj->getThingTemplate();
		if( thingTemplate == nullptr )
			continue;

		if (!thingTemplate->isBridgeLike())
			continue;

		Team *team = ThePlayerList->getNeutralPlayer()->getDefaultTeam();
		// create new object in the world
		Object *obj = TheThingFactory->newObject( thingTemplate, team ); //, OBJECT_STATUS_LOADING_FROM_MAP );
		if( obj )
		{
			Coord3D pos = *pMapObj->getLocation();
			pos.z += TheTerrainLogic->getGroundHeight( pos.x, pos.y );

			Real angle = normalizeAngle(pMapObj->getAngle());
			obj->setOrientation(angle);
			obj->setPosition( &pos );
			if (thingTemplate->isBridge()) {
				TheTerrainLogic->addLandmarkBridgeToLogic(obj);
			}
			if (thingTemplate->isKindOf(KINDOF_WALK_ON_TOP_OF_WALL)) {
				TheAI->pathfinder()->addWallPiece(obj);
			}

			// Do this after positioning the object, because we may place objects in response to keys
			// in the map object properties.
			// update this object instance with properties from the map object
			obj->updateObjValuesFromMapProperties( pMapObj->getProperties() );
		}

	}

	// update the loadscreen
	updateLoadProgress(LOAD_PROGRESS_POST_BRIDGE_LOAD);

	// refresh the radar to reflect loaded bridges
	TheRadar->refreshTerrain( TheTerrainLogic );

	// tell the AI about it
	// Note that it is important that the pathfinder be called before the map objects are loaded.
	TheAI->pathfinder()->newMap();

	// update the loadscreen
	updateLoadProgress(LOAD_PROGRESS_POST_PATHFINDER_NEW_MAP);

	// reveal the map for the permanent observer
	Player *observerPlayer = ThePlayerList->findPlayerWithNameKey(TheNameKeyGenerator->nameToKey("ReplayObserver"));
	ThePartitionManager->revealMapForPlayerPermanently( observerPlayer->getPlayerIndex() );
	DEBUG_LOG(("Reveal shroud for %ls whose index is %d", observerPlayer->getPlayerDisplayName().str(), observerPlayer->getPlayerIndex()));

	if (TheGameInfo)
	{
		for (int i=0; i<MAX_SLOTS; ++i)
		{
			GameSlot *slot = TheGameInfo->getSlot(i);

			if (!slot || !slot->isOccupied())
				continue;

			Player *player = ThePlayerList->getPlayerFromSlotIndex(i);

			if (slot->getPlayerTemplate() == PLAYERTEMPLATE_OBSERVER)
			{
				DEBUG_LOG(("Clearing shroud for observer in slot %d with player index %d", i, player->getPlayerIndex()));
				ThePartitionManager->revealMapForPlayerPermanently( player->getPlayerIndex() );
			}
			else
			{
				// remove shroud for the player in MP games
				if(salvageNetwork && operationSalvageParticipant(player) && !TheGameInfo->getSalvageFogOfWar())
					ThePartitionManager->revealMapForPlayerPermanently(player->getPlayerIndex());
				else if (!salvageNetwork && !TheMultiplayerSettings->isShroudInMultiplayer())
					ThePartitionManager->revealMapForPlayer( player->getPlayerIndex() );
			}
		}
	}

	#ifdef DUMP_PERF_STATS
	GetPrecisionTimer(&endTime64);
	sprintf(Buf,"Before loading objects=%f",((double)(endTime64-startTime64)/(double)(freq64)*1000.0));
	DEBUG_LOG(("%s", Buf));
	#endif

	Bool useTrees = TheGlobalData->m_useTrees;

	// If forceFluffToProp == true, removable objects get created on client only. [7/14/2003]
	// If static lod is HIGH, we don't do force fluff to client side only (create logic side props, more expensive. jba)
	Bool forceFluffToProp = TheGameLODManager->getStaticLODLevel() < STATIC_GAME_LOD_HIGH;
	if (TheGameLODManager->getStaticLODLevel() == STATIC_GAME_LOD_CUSTOM &&
			TheGlobalData->m_useShadowVolumes) {
		// Custom LOD, and volumetric shadows turned on - very high detail.  So use logic props too. jba. [7/14/2003]
		forceFluffToProp = false;
	}

	if (TheRecorder && TheRecorder->isMultiplayer()) {
		useTrees = TRUE; // Always use trees in multiplayer, cause we want it to sync properly. jba.
		forceFluffToProp = TRUE; // Always do client side fluff - faster, and syncs properly. jba.
	}

	if( loadingSaveGame ) {
		// Loading a loadingSaveGame, need to add the trees to the client. jba. [8/11/2003]
		for (MapObject *pMapObj = MapObject::getFirstMapObject(); pMapObj; pMapObj = pMapObj->getNext())
		{
			// get thing template based from map object name
			const ThingTemplate *thingTemplate = pMapObj->getThingTemplate();
			if( thingTemplate == nullptr )
				continue;
			// don't create trees and shrubs if this is one and we have that option off
			if( thingTemplate->isKindOf( KINDOF_SHRUBBERY ) && !useTrees )
				continue;

			Coord3D pos = *pMapObj->getLocation();
			pos.z += TheTerrainLogic->getGroundHeight( pos.x, pos.y );
			Real angle = normalizeAngle(pMapObj->getAngle());

			if (thingTemplate->isKindOf(KINDOF_OPTIMIZED_TREE)) {
				createOptimizedTree(thingTemplate, &pos, angle);
			}
		}
	}
	else
	{
		Int progressCount = LOAD_PROGRESS_LOOP_ALL_THE_FREAKN_OBJECTS;
		Int timer = timeGetTime();
		for (MapObject *pMapObj = MapObject::getFirstMapObject(); pMapObj; pMapObj = pMapObj->getNext())
		{

			if (pMapObj->getFlag(FLAG_BRIDGE_FLAGS) || pMapObj->getFlag(FLAG_ROAD_FLAGS)) {
				continue;	// roads & bridges are special cased in the terrain side.
			}
			//Kris: Added this function so that we can rename objects and preserve them. If the patch
			//      entry is missing for a particular unit, it doesn't get added to the world.
			handleNameChange( pMapObj );

			// get thing template based from map object name
			const ThingTemplate *thingTemplate = pMapObj->getThingTemplate();

			//
			// if no template continue, some map objects don't have thing templates like
			// lights (handled in the device).  Objects that are test objects have a
			// test string (designated with *** and the define TEST_STRING) and will
			// have temporary templates created 'on the fly' during a
			// ThingFactory->findTemplate() call when loading from the map file
			//
			if( thingTemplate == nullptr )
				continue;

			if (thingTemplate->isBridgeLike())
				continue; // bridges have to be added earlier.

			// don't create trees and shrubs if this is one and we have that option off
			if( thingTemplate->isKindOf( KINDOF_SHRUBBERY ) && !useTrees )
				continue;

			Coord3D pos = *pMapObj->getLocation();
			pos.z += TheTerrainLogic->getGroundHeight( pos.x, pos.y );
			Real angle = normalizeAngle(pMapObj->getAngle());

			if (thingTemplate->isKindOf(KINDOF_OPTIMIZED_TREE)) {
				createOptimizedTree(thingTemplate, &pos, angle);
				continue;
			}

#if 1
			Bool isProp = thingTemplate->isKindOf(KINDOF_PROP);
			Bool isFluff = false;
			if (thingTemplate->isKindOf(KINDOF_CLEARED_BY_BUILD)) {
				if (thingTemplate->getFenceWidth() == 0.0f) {
					// Objects that are cleared by building, but aren't fences, are fluff. jba. [7/14/2003]
					isFluff = true;
				}
			}
			if (isProp || (isFluff && forceFluffToProp)) {
				TheTerrainVisual->addProp(thingTemplate, &pos, angle);
				continue;
			}
#endif

			// Get the team information
			DEBUG_ASSERTCRASH(pMapObj->getProperties()->getType(TheKey_originalOwner) == Dict::DICT_ASCIISTRING, ("unit %s has no original owner specified (obsolete map file)",pMapObj->getName().str()));
			AsciiString originalOwner = pMapObj->getProperties()->getAsciiString(TheKey_originalOwner);
			// Retain civilian scenery and resources, not the original mission's
			// armies, military bases, or mobile cinematic actors.
			if (salvageCampaign)
			{
				if (thingTemplate->isKindOf(KINDOF_INFANTRY) ||
					thingTemplate->isKindOf(KINDOF_VEHICLE) ||
					thingTemplate->isKindOf(KINDOF_AIRCRAFT) ||
					thingTemplate->getName().startsWithNoCase("CINE_") ||
					(!thingTemplate->isKindOf(KINDOF_SUPPLY_SOURCE) &&
                     !originalOwner.isEmpty() && originalOwner.compareNoCase("team") != 0 &&
                     originalOwner.compareNoCase("teamPlyrCivilian") != 0))
					continue;
				originalOwner = "team";
			}
			Team *team = ThePlayerList->validateTeam(originalOwner);

			// create new object in the world
			Object *obj = TheThingFactory->newObject( thingTemplate, team ); //, OBJECT_STATUS_LOADING_FROM_MAP );
			if( obj )
			{
				if(pMapObj->getFlag(FLAG_DRAWS_IN_MIRROR) || obj->isKindOf(KINDOF_CAN_CAST_REFLECTIONS))
				{
					Drawable* draw = obj->getDrawable();
					if(draw)
						draw->setDrawableStatus( DRAWABLE_STATUS_DRAWS_IN_MIRROR );
				}
				obj->setOrientation(angle);
				obj->setPosition( &pos );

				// Do this after positioning the object, because we may place objects in response to keys
				// in the map object properties.
				// update this object instance with properties from the map object
				obj->updateObjValuesFromMapProperties( pMapObj->getProperties() );

				PathfindLayerEnum	layer = TheTerrainLogic->getLayerForDestination(&pos);
				obj->setLayer(layer);
				// Now onCreates were called at the constructor.  This magically created
				// thing needs to be considered as Built for Game specific stuff.
				for (BehaviorModule** m = obj->getBehaviorModules(); *m; ++m)
				{
					CreateModuleInterface* create = (*m)->getCreate();
					if (!create)
						continue;
					create->onBuildComplete();
				}

				// Since the team now has members, activate it.
				team->setActive();
				TheAI->pathfinder()->addObjectToPathfindMap( obj );

			}

			if(timeGetTime() > timer + 500)
			{
				if(progressCount < LOAD_PROGRESS_MAX_ALL_THE_FREAKN_OBJECTS)
					progressCount ++;
				updateLoadProgress(progressCount);
				timer = timeGetTime();
			}

		}

	}

	#ifdef DUMP_PERF_STATS
	GetPrecisionTimer(&endTime64);
	sprintf(Buf,"After loading objects=%f",((double)(endTime64-startTime64)/(double)(freq64)*1000.0));
	DEBUG_LOG(("%s", Buf));
	#endif

	if (salvageCampaign)
	{
		AsciiString map = TheGlobalData->m_mapName;
		if (TheGameState && TheGameState->isInSaveDirectory(map))
			map = TheGameState->getSaveGameInfo()->pristineMapName;
		const auto *battlefield = findSalvageBattlefield(map);
		if (battlefield && battlefield->terrainBoundary)
			TheTerrainLogic->setActiveBoundary(battlefield->terrainBoundary);
		if (!loadingSaveGame)
			operationSalvagePopulateCampaignPreview();
	}

	// The USA05 runtime layout has already supplied all units.
	// place initial network buildings/units for ordinary maps
	if (TheGameInfo && !loadingSaveGame && !salvageNetwork)
	{
		Int progressCount = LOAD_PROGRESS_LOOP_INITIAL_NETWORK_BUILDINGS;
		for (int i=0; i<MAX_SLOTS; ++i)
		{
			GameSlot *slot = TheGameInfo->getSlot(i);

			if (!slot || !slot->isOccupied())
				continue;

			Player *player = ThePlayerList->getPlayerFromSlotIndex(i);

			if (slot->getPlayerTemplate() == PLAYERTEMPLATE_OBSERVER)
			{
				slot->setPlayerTemplate(0);
				const PlayerTemplate *pt = ThePlayerTemplateStore->findPlayerTemplate( TheNameKeyGenerator->nameToKey("FactionObserver") );
				if (pt)
				{
					for (Int j=0; j<ThePlayerTemplateStore->getPlayerTemplateCount(); ++j)
					{
						if (pt == ThePlayerTemplateStore->getNthPlayerTemplate(j))
						{
							slot->setPlayerTemplate(j);
							break;
						}
					}
				}
				DEBUG_LOG(("Setting observer's playerTemplate to %d in slot %d", slot->getPlayerTemplate(), i));
			}
			else
			{
				const PlayerTemplate* pt = nullptr;
				pt = ThePlayerTemplateStore->getNthPlayerTemplate(slot->getPlayerTemplate());

				// Prevent from loading the disabled Generals, in case your game peer hacked their GUI.
				// The game will start, but the cheater will be instantly defeated because he has no troops.
				// This is also enforced at GUI setup (GUIUtil.cpp and UserPreferences.cpp).
				// @todo: unlock these when something rad happens

				// TheSuperHackers @logic-client-separation helmutbuhler 11/04/2025
				// TheChallengeGenerals belongs to client, we shouldn't depend on that here.
				Bool disallowLockedGenerals = TRUE;
				const GeneralPersona *general = TheChallengeGenerals->getGeneralByTemplateName(pt->getName());
				Bool startsLocked = general ? !general->isStartingEnabled() : FALSE;
				if (disallowLockedGenerals && startsLocked)
					continue;

				// prevent from loading disallowed templates, in case your peer hacked their GUI.


        // So that the global flag for restricting factions to "OLD" is applied only in the appropriate context!
        // Trouble was that skirmish games would get no command centers upon start, if this was set true in a GameSpyMenu
        if ( isInInternetGame() )
        {
				  if ( TheGameInfo->oldFactionsOnly() && !pt->isOldFaction() )
				    continue;
        }




				placeNetworkBuildingsForPlayer(i, slot, player, pt);
			}

			updateLoadProgress(progressCount++);

		}
	}
	// update the loadscreen
	updateLoadProgress(LOAD_PROGRESS_POST_INITIAL_NETWORK_BUILDINGS);

	//
	// tell the client to pre-load some assets that we will use such as faction things we
	// will build and various damage states for all the structures on the map so that we
	// don't have big pauses when building those objects or switching to those states
	//
	if( TheGlobalData->m_preloadAssets )
	{
		if (TheGlobalData->m_preloadEverything)
		{
			for (Int td = TIME_OF_DAY_FIRST; td < TIME_OF_DAY_COUNT; ++td)
				TheGameClient->preloadAssets((TimeOfDay)td);
		}
		else
		{
			TheGameClient->preloadAssets( TheGlobalData->m_timeOfDay );
		}
	}

	//put this here somewhat randomly.
	TheControlBar->hideCommunicator( FALSE );

	// update the loadscreen
	updateLoadProgress(LOAD_PROGRESS_POST_PRELOAD_ASSETS);

	TheTacticalView->setAngleToDefault();
	TheTacticalView->setPitchToDefault();
	TheTacticalView->setZoomToDefault();

	if( TheRecorder )
		TheRecorder->initControls();

	// Note - WorldBuilderDoc.cpp also uses initial camera position, so if changed, update both.  jba
	// Note - We construct the multiplayer start spot name manually here, so change this if you
	//        change TheKey_Player_1_Start etc.  mdc
	AsciiString startingCamName = TheNameKeyGenerator->keyToName(TheKey_InitialCameraPosition);
	if (TheGameInfo)
	{
		GameSlot *slot = TheGameInfo->getSlot(localSlot);
		DEBUG_ASSERTCRASH(slot, ("Starting a LAN game without ourselves!"));

		if (slot->isHuman())
		{
			Int startPos = slot->getStartPos();
			startingCamName.format("Player_%d_Start", startPos+1); // start pos waypoints are 1-based
			DEBUG_LOG(("Using %s as the multiplayer initial camera position", startingCamName.str()));
		}
	}

	// update the loadscreen
	updateLoadProgress(LOAD_PROGRESS_POST_STARTING_CAMERA);

	Waypoint *way = findNamedWaypoint(startingCamName);
	Coord3D salvageCamera;
	if (salvageCampaign && operationSalvagePoint(AsciiString("InitialCameraPosition"),salvageCamera))
		TheTacticalView->lookAt(&salvageCamera);
	else if (way)
	{
		Coord3D pos = *way->getLocation();
		TheTacticalView->lookAt( &pos );
	}
	else
	{
		// Just look somewhere.  lookAt does some terrain specific setup, so it is good
		// to call it.  jba
		Coord3D pos;
		pos.x = 50;
		pos.y = 50;
		pos.z = 0;
		TheTacticalView->lookAt( &pos );
		DEBUG_LOG(("Failed to find initial camera position waypoint %s", startingCamName.str()));
	}

	// Set up the camera height based on the map height & globalData.
	TheTacticalView->initHeightForMap();
	TheTacticalView->setAngleToDefault();
	TheTacticalView->setPitchToDefault();
	TheTacticalView->setZoomToDefault();

	// update the loadscreen
	updateLoadProgress(LOAD_PROGRESS_POST_STARTING_CAMERA_2);

	// update partition info - We need to do the initial update so that it can be queried
	// during the first frame.  jba.
	ThePartitionManager->update();

	#ifdef DUMP_PERF_STATS
	GetPrecisionTimer(&endTime64);
	sprintf(Buf,"After partition manager update=%f",((double)(endTime64-startTime64)/(double)(freq64)*1000.0));
	DEBUG_LOG(("%s", Buf));
	#endif


	// final step, run newMap for all players
	if( loadingSaveGame == FALSE )
		ThePlayerList->newMap();

	if ( isChallengeCampaign )
	{
		// Establish local player relationships with other teams as
		// they're set up for "ThePlayer" in challenge mode map.
		// Some designers have used "ThePlayer" as an empty player for Generals'
		// Challenge maps which they reference in script and by which they set
		// player relationships.  The skirmish local player will receive these
		// relationships.  If there is no "ThePlayer", we have to assume that
		// all players on the map are the local player's enemy, except neutral
		// and civilian players.
		DEBUG_ASSERTCRASH(localPlayer, ("Local player has not been established for Challenge map."));
		Player *placeholderThePlayer = ThePlayerList->findPlayerWithNameKey(NAMEKEY("ThePlayer"));
		DEBUG_ASSERTCRASH(placeholderThePlayer, ("Challenge maps without player \"ThePlayer\" assume that the local player is mutual enemies with all other players except the neutral and civilian players."));

		if (placeholderThePlayer)
		{
			PlayerMaskType thePlayerEnemysMask = ThePlayerList->getPlayersWithRelationship(placeholderThePlayer->getPlayerIndex(), ALLOW_ENEMIES);
			while( thePlayerEnemysMask )
			{
				// set local player enemy relationships based on "ThePlayer" enemy relationships
				Player *thePlayerEnemy = ThePlayerList->getEachPlayerFromMask(thePlayerEnemysMask);
				thePlayerEnemy->setPlayerRelationship(localPlayer, ENEMIES);
				localPlayer->setPlayerRelationship(thePlayerEnemy, ENEMIES);
			}
		}
		else
		{
			// This map has no "ThePlayer" by which to model the local player's
			// relationships, so make assumptions.
			for (Int i = 0; i < ThePlayerList->getPlayerCount(); i++)
			{
				Relationship rel = NEUTRAL;
				Player *thatPlayer = ThePlayerList->getNthPlayer(i);
				if (thatPlayer == localPlayer)
				{
					rel = ALLIES;
				}
				else if (thatPlayer != ThePlayerList->getNeutralPlayer() &&
					thatPlayer != ThePlayerList->findPlayerWithNameKey(NAMEKEY("PlyrCivilian")))
				{
					rel = ENEMIES;
				}
				thatPlayer->setPlayerRelationship(localPlayer, rel);
				localPlayer->setPlayerRelationship(thatPlayer, rel);
			}
		}
	}


	// reset all the skill points in a single player game
	if(loadingSaveGame == FALSE && isInSinglePlayerGame())
	{
		for (Int i=0; i<MAX_PLAYER_COUNT; ++i)
		{
			Player *pPlayer = ThePlayerList->getNthPlayer(i);
			if (pPlayer && pPlayer->getPlayerType() != PLAYER_HUMAN)
				pPlayer = nullptr;

			if (pPlayer)
			{
				pPlayer->addSkillPoints(m_rankPointsToAddAtGameStart);
				DEBUG_LOG(("GameLogic::startNewGame() - adding m_rankPointsToAddAtGameStart==%d to player %d(%ls)",
					m_rankPointsToAddAtGameStart, i, pPlayer->getPlayerDisplayName().str()));
			}
		}
	}

	updateLoadProgress(LOAD_PROGRESS_END);

	if(isInMultiplayerGame() && TheNetwork && !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE", nullptr, 0))
	{
		TheNetwork->loadProgressComplete();
		TheNetwork->liteupdate();
	}

	while(!isProgressComplete())
	{
		updateLoadProgress(101); // keep greater then 100
		testTimeOut();
		Sleep(100);
	}

	// if we're in a load game, don't fade yet
	if(loadingSaveGame == FALSE && TheTransitionHandler != nullptr && m_loadScreen)
	{
		TheFramePacer->reset();
		TheTransitionHandler->setGroup("FadeWholeScreen");
		while(!TheTransitionHandler->isFinished())
		{
			TheWindowManager->update();
			if(!TheTransitionHandler->isFinished())
			{
				TheDisplay->draw();
				setFPMode();
				TheFramePacer->update();
			}

		}
	}

	if(m_loadScreen)
	{
		TheMouse->setVisibility(TRUE);

/*
		//
		// delete load screen only when not loading a save game, for save games we still
		// have more work to do and the load screen will be deleted elsewhere after
		// we're all done with the load game progress
		//
		if( loadingSaveGame == FALSE )
*/
			deleteLoadScreen();

	}

	#ifdef DUMP_PERF_STATS
	GetPrecisionTimer(&endTime64);
	sprintf(Buf,"After delete load screen=%f",((double)(endTime64-startTime64)/(double)(freq64)*1000.0));
	DEBUG_LOG(("%s", Buf));
	#endif

	if(m_gameMode == GAME_SHELL)
	{
		if (!TheGlobalData->m_headless)
		{
			if(TheShell->getScreenCount() == 0)
				TheShell->push( "Menus/MainMenu.wnd" );
			else if (TheShell->top())
			{
				TheShell->top()->hide(FALSE);
				TheShell->top()->bringForward();
			}
			HideControlBar();
		}
	}
	else
	{

//		TheShell->hideShell();
		if(TheStatsCollector)
		{
			TheStatsCollector->reset();
		}
		else if( TheGlobalData->m_playStats > 0)
		{
			TheStatsCollector = NEW StatsCollector;
			TheStatsCollector->reset();
		}

///		ShowControlBar(FALSE);

		// explicitly set the Control bar to Observer Mode
		if(m_gameMode == GAME_REPLAY )
		{
			rts::changeLocalPlayer(observerPlayer);

			DEBUG_LOG(("Start of a replay game %ls, %d", localPlayer->getPlayerDisplayName().str(), localPlayer->getPlayerIndex()));
		}
		else
		{
			TheControlBar->setControlBarSchemeByPlayer(localPlayer);
			TheControlBar->initSpecialPowershortcutBar(localPlayer);
		}
//		ShowControlBar();

	}
	TheTacticalView->setOkToAdjustHeight(TRUE);

// If defined, the game times various units.
#ifdef DO_UNIT_TIMINGS
	g_UT_curThing = TheThingFactory->firstTemplate();
	g_UT_startTiming = true;
	g_UT_gotUnit = false;
	g_UT_timingLog = fopen("TimingLog.txt", "w");
	g_UT_commaLog = fopen("TimingCDL.txt", "w");
	fputs("Full,100*ms,NoPart-NoSpawn,,No Spawn,100*ms,Logic,100*ms,Thing,Model,Kind,Side,DrawCalls All,DrawCalls NoPart-NoSpawn,DrawCalls NoSpawn\n", g_UT_commaLog);

	// Turn off shadows
	TheWritableGlobalData->m_useShadowVolumes = false;
#ifdef DEBUG_CRASHING
	TheWritableGlobalData->m_debugIgnoreAsserts = TRUE;
#endif

	// Just look somewhere.  lookAt does some terrain specific setup, so it is good
	// to call it.  jba
	Coord3D thePos;
	thePos.x = 50;
	thePos.y = 50;
	thePos.z = 0;
		TheTacticalView->lookAt( &thePos );
#endif


	// @todo remove this hack
//	TheGlobalData->m_inGame = TRUE;

	// If we are now starting a multiplayer or skirmish game, let us set the local players selectionto be the command center
	// We'll ask the Recorder, so we survive replays
	if( TheRecorder->isMultiplayer() )
	{
		// Iterate through each player's objects, and ask if the object
		//is a command center, and if so, select it for that player
		for (Int i = 0; i < MAX_PLAYER_COUNT; ++i)
		{
			Player *player = ThePlayerList->getNthPlayer(i);
			if (player && player->isPlayerActive())
			{
				// we need to iterate their objects, and select the first Command Center we find
				Bool alreadyFound = FALSE;
				player->iterateObjects(findAndSelectCommandCenter, &alreadyFound);
			}
		}
	}

	if(m_gameMode == GAME_SHELL)
	{
		HideControlBar();
	}
	else
	{
		ShowControlBar(FALSE);
	}

#ifdef DO_UNIT_TIMINGS
	// Turn off the UI
	HideControlBar();
#endif
	TheWritableGlobalData->m_loadScreenRender = FALSE;	///< mark to resume rendering as normal

	// if we're in a gamespy game, mark us as playing
	if (TheGameSpyBuddyMessageQueue && TheGameSpyGame && isInInternetGame())
	{
		BuddyRequest req;
		req.buddyRequestType = BuddyRequest::BUDDYREQUEST_SETSTATUS;
		req.arg.status.status = GP_PLAYING;
		strcpy(req.arg.status.statusString, "Playing");
		strlcpy(req.arg.status.locationString, WideCharStringToMultiByte(TheGameSpyGame->getGameName().str()).c_str(),
			ARRAY_SIZE(req.arg.status.locationString));
		TheGameSpyBuddyMessageQueue->addRequest(req);
	}

  if( loadingSaveGame == FALSE )
  {
    // Drawables need to do some work on level start; give them a chance to do it
    Drawable * drawable = TheGameClient->getDrawableList();

    while ( drawable != nullptr )
    {
      drawable->onLevelStart();
      drawable = drawable->getNextDrawable();
    }
  }

	//ReAllows quit menu to work during loading scene
	//setGameLoading(FALSE);
	setLoadingMap( FALSE );

#ifdef DUMP_PERF_STATS
	GetPrecisionTimer(&endTime64);
	sprintf(Buf,"Total startnewgame=%f",((double)(endTime64-startTime64)/(double)(freq64)*1000.0));
	DEBUG_LOG(("%s", Buf));
#endif

	//Assume that getting this far means we've successfully entered an online game.
	//Add an additional disconnection to player stats in case he doesn't complete this game. -MW
	if (TheGameSpyInfo)
		TheGameSpyInfo->updateAdditionalGameSpyDisconnections(1);


  if ( isInReplayGame() && TheInGameUI && TheGameText )
  {
		TheInGameUI->messageNoFormat( TheGameText->FETCH_OR_SUBSTITUTE( "GUI:FastForwardInstructions", L"Press F to toggle Fast Forward" ) );
  }

#ifdef PROFILER_ENABLED
	AsciiString message;
	message.format("GameStart: %s", TheGlobalData->m_mapName.str());
	PROFILER_MSG(message.str(), message.getLength());
#endif
}

//-----------------------------------------------------------------------------------------
void GameLogic::createOptimizedTree(const ThingTemplate *thingTemplate, Coord3D *pos, Real angle)
{
	// Opt trees and props just get drawables to tell the client about it, then deleted. jba [6/5/2003]
	// This way there is no logic object to slow down partition manager and core logic stuff.
	// TheSuperHackers @info Destroying the drawable will register the tree in the tree buffer.
	Drawable *draw = TheThingFactory->newDrawable(thingTemplate);
	if (draw) {
		draw->setOrientation(angle);
		draw->setPosition(pos);
		TheGameClient->destroyDrawable(draw);
	}
}

//-----------------------------------------------------------------------------------------
static void findAndSelectCommandCenter(Object *obj, void* alreadyFound)
{
	if (!((*(Bool*)alreadyFound)) && obj->isKindOf(KINDOF_COMMANDCENTER) )
	{
		((*(Bool*)alreadyFound)) = TRUE;
		TheGameLogic->selectObject(obj, TRUE, obj->getControllingPlayer()->getPlayerMask(), obj->isLocallyControlled());

	}
}
//-----------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------





// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void GameLogic::loadMapINI( AsciiString mapName )
{

	if (!TheMapCache) {
		// Need the map cache to get the map and user map directories.
		return;
	}

	//
	// if map name begins with a "SAVE_DIRECTORY\", then the map refers to a map
	// that has been extracted from a save game file ... in that case we need to get
	// the pristine map name string in order to manipulate and load the right map.ini
	// for that map from it's original location
	//
	const char* pristineMapName = TheGameState->isInSaveDirectory(mapName.str())
		? TheGameState->getSaveGameInfo()->pristineMapName.str()
		: mapName.str();

	char filename[_MAX_PATH];
	strlcpy(filename, pristineMapName, ARRAY_SIZE(filename));

	// sanity
	int length = strlen(filename);
	if (length < 4) {
		return;
	}

	// back up over the ".map" extension and to the first directory separator
	char *extension = filename + length - 4;
	while ((extension > filename) && (*extension != '\\') && (*extension != '/')) {
		--extension;
	}
	*extension = 0;


	char fullFledgeFilename[_MAX_PATH];
	snprintf(fullFledgeFilename, ARRAY_SIZE(fullFledgeFilename), "%s\\map.ini", filename);
	if (TheFileSystem->doesFileExist(fullFledgeFilename)) {
		DEBUG_LOG(("Loading map.ini"));
		INI ini;
		ini.load( AsciiString(fullFledgeFilename), INI_LOAD_CREATE_OVERRIDES, nullptr );
	}

	// TheSuperHackers @todo Implement ini load directory for map folder.
	// Requires adjustments in map transfer.

	snprintf(fullFledgeFilename, ARRAY_SIZE(fullFledgeFilename), "%s\\solo.ini", filename);
	if (TheFileSystem->doesFileExist(fullFledgeFilename)) {
		DEBUG_LOG(("Loading solo.ini"));
		INI ini;
		ini.load( AsciiString(fullFledgeFilename), INI_LOAD_CREATE_OVERRIDES, nullptr );
	}

	// No error here. There could've just *not* been a map.ini file.

	// now look for a string file
	snprintf(fullFledgeFilename, ARRAY_SIZE(fullFledgeFilename), "%s\\map.str", filename);

	if (TheFileSystem->doesFileExist(fullFledgeFilename)) {
		TheGameText->initMapStringFile(fullFledgeFilename);
	}

	// we want to do this before doing the actual map load!
	if (TheDisplay)
	{
		const char* ASSET_USAGE_FILE_NAME = "AssetUsage.txt";
		snprintf(fullFledgeFilename, ARRAY_SIZE(fullFledgeFilename), "%s\\%s", filename, ASSET_USAGE_FILE_NAME);
		// note: call this EVEN IF THE FILE IN QUESTION DOES NOT EXIST.
		TheDisplay->doSmartAssetPurgeAndPreload(fullFledgeFilename);
	}

}

// ------------------------------------------------------------------------------------------------
/** Process the destroy list, destroying all pending objects.
 * The destroy list exists to ensure that all objects have a chance to
 * see each other at each simulation frame - the object list is the
 * same at the start of the update as it is at the end of the update. */
// ------------------------------------------------------------------------------------------------
//DECLARE_PERF_TIMER(processDestroyList)
void GameLogic::processDestroyList()
{
	//USE_PERF_TIMER(processDestroyList)

#if RTS_ZEROHOUR && RETAIL_COMPATIBLE_CRC
	// TheSuperHackers @info Set m_classifyFenceZeroInit to true for the first object. It's set to false when this function exits.
	// Pathfinder::classifyFence may be called indirectly from Object::~Object.
	TheAI->pathfinder()->m_classifyFenceZeroInit = !m_objectsToDestroy.empty();
#endif

	for( ObjectPointerListIterator iterator = m_objectsToDestroy.begin(); iterator != m_objectsToDestroy.end(); iterator++ )
	{
		Object* currentObject = (*iterator);

#ifdef ALLOW_NONSLEEPY_UPDATES
		for (std::list<UpdateModulePtr>::iterator it = m_normalUpdates.begin(); it != m_normalUpdates.end(); /* nothing */)
		{
			if ((*it)->friend_getObject() == currentObject)
			{
				it = m_normalUpdates.erase(it);
			}
			else
			{
				++it;
			}
		}
#endif

		/*
			this looks odd, but is necessary; since erasing a single entry can shuffle others in the list
			(in order to maintain its heap-ness), we must do two passes: one to find the updates for this
			object, another to actually erase 'em.

			(in case you're wondering: yes, this is still more efficient than just deleting them
			and rebalancing the entire heap afterwards, at least for real-world maps, since an individual
			rebalance is O(log N) and a full rebalance is O(N)... so unless you are deleting the majority
			of the objects in the world every frame, we come out well ahead this way.)
		*/

		const Int MAX_SUO = 256;
		UpdateModulePtr sleepyUpdatesForThisObject[MAX_SUO];
		Int numSUO = 0;

		for (std::vector<UpdateModulePtr>::iterator it2 = m_sleepyUpdates.begin(); it2 != m_sleepyUpdates.end(); ++it2)
		{
			UpdateModulePtr u = *it2;
			if (u->friend_getObject() == currentObject && numSUO < MAX_SUO)
			{
				sleepyUpdatesForThisObject[numSUO++] = u;
			}
		}

		for (--numSUO; numSUO >= 0; --numSUO)
		{
			// have to re-get idx each time since each call to erase might change others.
			Int idx = sleepyUpdatesForThisObject[numSUO]->friend_getIndexInLogic();
			DEBUG_ASSERTCRASH(m_sleepyUpdates[idx] == sleepyUpdatesForThisObject[numSUO], ("Hmm, expected update mismatch here"));
			eraseSleepyUpdate(idx);
			DEBUG_ASSERTCRASH(sleepyUpdatesForThisObject[numSUO]->friend_getIndexInLogic() == -1, ("Hmm, expected index to be -1 here"));
		}


		currentObject->removeFromList(&m_objList);//remove from object list

		// remove object from lookup table
		removeObjectFromLookupTable( currentObject );

		Object::friend_deleteInstance(currentObject);//actual delete

#if RTS_ZEROHOUR && RETAIL_COMPATIBLE_CRC
		TheAI->pathfinder()->m_classifyFenceZeroInit = false;
#endif
	}

	m_objectsToDestroy.clear();//list full of bad pointers now, clear it.  If anyone's deletion resulted
	//in the request for a new deletion (sub-object), the new object was added to the end of this list.
}

//-------------------------------------------------------------------------------------------------
/** Process the command list passed to the logic from the network */
//-------------------------------------------------------------------------------------------------
// Regression-only historical command capture. These records are created
// immediately before dispatch, not on receipt or local input. A full frame
// record (including empty frames) is necessary for deterministic replay.
// Encoding is explicitly word-based: no addresses, unions or padding bytes.
static UnsignedInt privateJournalReal(Real v)
{
    static_assert(sizeof(v)==sizeof(UnsignedInt),"journal real must be 32 bits");
    UnsignedInt bits=0;memcpy(&bits,&v,sizeof(bits));return bits;
}
static bool privateJournalArguments(std::vector<UnsignedInt> &out,const GameMessage *msg)
{
    const unsigned count=msg->getArgumentCount();
    out.push_back(count);
    for(unsigned i=0;i<count;++i){
        const auto type=msg->getArgumentDataType(i);
        const auto *arg=msg->getArgument(i);
        if(!arg)return false;
        out.push_back((UnsignedInt)type);
        switch(type){
        case ARGUMENTDATATYPE_INTEGER: out.push_back((UnsignedInt)arg->integer);break;
        case ARGUMENTDATATYPE_REAL: out.push_back(privateJournalReal(arg->real));break;
        case ARGUMENTDATATYPE_BOOLEAN: out.push_back(arg->boolean?1:0);break;
        case ARGUMENTDATATYPE_OBJECTID: out.push_back((UnsignedInt)arg->objectID);break;
        case ARGUMENTDATATYPE_DRAWABLEID: out.push_back((UnsignedInt)arg->drawableID);break;
        case ARGUMENTDATATYPE_TEAMID: out.push_back(arg->teamID);break;
        case ARGUMENTDATATYPE_LOCATION:
            out.push_back(privateJournalReal(arg->location.x));
            out.push_back(privateJournalReal(arg->location.y));
            out.push_back(privateJournalReal(arg->location.z));break;
        case ARGUMENTDATATYPE_PIXEL: out.push_back((UnsignedInt)arg->pixel.x);out.push_back((UnsignedInt)arg->pixel.y);break;
        case ARGUMENTDATATYPE_PIXELREGION:
            out.push_back((UnsignedInt)arg->pixelRegion.lo.x);out.push_back((UnsignedInt)arg->pixelRegion.lo.y);
            out.push_back((UnsignedInt)arg->pixelRegion.hi.x);out.push_back((UnsignedInt)arg->pixelRegion.hi.y);break;
        case ARGUMENTDATATYPE_TIMESTAMP: out.push_back(arg->timestamp);break;
        case ARGUMENTDATATYPE_WIDECHAR: out.push_back((UnsignedInt)arg->wChar);break;
        default:return false;
        }
        if(out.size()>16384)return false;
    }
    return true;
}
struct PrivateJournalCapture {
    bool finished=false,dynamic=false,memoryOnly=false;
    FILE *file=nullptr;
    std::vector<UnsignedInt> buffer;
    UnsignedInt start=0,end=0,next=0,total=0,commands=0;
};
static PrivateJournalCapture privateJournal;
static PrivateJournalCapture privatePeriodicJournals[2];
static const char *privatePeriodicJournalName(int slot)
{
    return slot==0?"private-command-journal-0.bin":"private-command-journal-1.bin";
}
static void privateCloseJournal(PrivateJournalCapture &j)
{
    if(j.file)fclose(j.file);
    j=PrivateJournalCapture();
}
void privateDiscardPeriodicJournal(int slot)
{
    if(slot>=0 && slot<2)privateCloseJournal(privatePeriodicJournals[slot]);
}
bool privateStartPeriodicJournal(int slot,UnsignedInt frame)
{
    if(slot<0 || slot>=2 || !frame || frame>0xffffffffu-10000)return false;
    auto &j=privatePeriodicJournals[slot];
    privateCloseJournal(j);
    // Bound the same on-disk journal format in memory during ordinary play.
    // It is written and verified only if recovery requests this candidate.
    try {
        const UnsignedInt header[4]={0x4a524e31,1,frame,0};
        j.buffer.reserve(32768);j.buffer.assign(header,header+4);
    }catch(...){privateCloseJournal(j);return false;}
    j.dynamic=true;j.memoryOnly=true;j.start=j.next=frame;j.end=frame+10000;
    return true;
}
static bool privateFinalizeJournal(PrivateJournalCapture &j,UnsignedInt target)
{
    if(!j.dynamic || j.finished || !j.file || j.next!=target || target<=j.start || target-j.start>10000)return false;
    bool ok=fseek(j.file,3*sizeof(UnsignedInt),SEEK_SET)==0 &&
            fwrite(&target,sizeof(target),1,j.file)==1;
    if(fclose(j.file)!=0)ok=false;
    j.file=nullptr;j.finished=true;j.end=target;
    fprintf(stderr,"PRIVATE_JOURNAL_%s first=%u through=%u frames=%u commands=%u words=%u\n",
            ok?"PASS":"FAILED",j.start,target-1,target-j.start,j.commands,j.total);
    return ok;
}
bool privateFinalizeLiveCommandJournal(UnsignedInt target){return privateFinalizeJournal(privateJournal,target);}
bool privateFinalizePeriodicJournal(int slot,UnsignedInt target)
{
    if(slot<0 || slot>=2)return false;
    auto &j=privatePeriodicJournals[slot];
    if(!j.memoryOnly)return privateFinalizeJournal(j,target);
    if(!j.dynamic || j.finished || j.buffer.size()<4 || j.next!=target || target<=j.start ||
       target-j.start>10000 || j.buffer.size()!=4+j.total)return false;
    j.buffer[3]=target;
    AsciiString path=TheGlobalData->getPath_UserData();path.concat(privatePeriodicJournalName(slot));
    FILE *file=fopen(path.str(),"wb");
    bool ok=file && fwrite(j.buffer.data(),sizeof(UnsignedInt),j.buffer.size(),file)==j.buffer.size();
    if(file && fclose(file)!=0)ok=false;
    if(!ok)DeleteFileA(path.str());
    j.finished=true;j.end=target;
    fprintf(stderr,"PRIVATE_JOURNAL_%s first=%u through=%u frames=%u commands=%u words=%u\n",
            ok?"PASS":"FAILED",j.start,target-1,target-j.start,j.commands,j.total);
    return ok;
}
static void privateCaptureJournalFrame(PrivateJournalCapture &j,CommandList *list,UnsignedInt frame,const char *name,bool regression)
{
    if(j.finished || !j.start)return;
    bool &finished=j.finished;
    FILE *&file=j.file;
    UnsignedInt &start=j.start,&end=j.end,&next=j.next,&total=j.total,&commands=j.commands;
    if(frame<start)return;
    bool ok=frame==next && frame<end;
    if(ok && !file && !j.memoryOnly){
        AsciiString path=TheGlobalData->getPath_UserData();path.concat(name);
        file=fopen(path.str(),"wb");
        const UnsignedInt header[4]={0x4a524e31,1,start,j.dynamic?0:end};
        ok=file && fwrite(header,sizeof(UnsignedInt),4,file)==4;
    }
    std::vector<UnsignedInt> words;
    UnsignedInt count=0;
    if(ok)for(const GameMessage *msg=list->getFirstMessage();msg;msg=msg->next()){
        const auto type=msg->getType();
        if(type<=GameMessage::MSG_BEGIN_NETWORK_MESSAGES || type>=GameMessage::MSG_END_NETWORK_MESSAGES ||
           type==GameMessage::MSG_LOGIC_CRC || type==GameMessage::MSG_SET_REPLAY_CAMERA)continue;
        words.push_back((UnsignedInt)type);words.push_back((UnsignedInt)msg->getPlayerIndex());
        if(words.size()>16384 || !privateJournalArguments(words,msg)){ok=false;break;}
        ++count;
    }
    if(ok){
        const UnsignedInt header[3]={frame,count,(UnsignedInt)words.size()};
        if(total+3+words.size()>1048576)ok=false;
        else if(j.memoryOnly){
            try {
                j.buffer.insert(j.buffer.end(),header,header+3);
                j.buffer.insert(j.buffer.end(),words.begin(),words.end());
            }catch(...){ok=false;}
        }else if(fwrite(header,sizeof(UnsignedInt),3,file)!=3 ||
                (!words.empty() && fwrite(words.data(),sizeof(UnsignedInt),words.size(),file)!=words.size()))ok=false;
        if(ok){total+=3+(UnsignedInt)words.size();commands+=count;++next;}
    }
    if(!ok || next==end){
        if(j.dynamic)ok=false; // live candidates exceeding the bounded history are ineligible
        if(file && fclose(file)!=0)ok=false;
        file=nullptr;finished=true;
        fprintf(stderr,"PRIVATE_JOURNAL_%s first=%u through=%u frames=%u commands=%u words=%u\n",
                ok?"PASS":"FAILED",start,end-1,next-start,commands,total);
        if(!ok && regression)TheGameEngine->setQuitting(TRUE);
    }
}

// Bounded diagnostic-only ring: recent synchronized game commands,
// independent of the rollback journals. No network authentication data.
namespace {
constexpr unsigned RECENT_COMMAND_FRAMES=128, RECENT_COMMAND_WORDS=2048;
struct RecentCommandFrame {
    UnsignedInt frame=0,count=0,complete=0;
    std::vector<UnsignedInt> words;
};
RecentCommandFrame recentCommands[RECENT_COMMAND_FRAMES];
unsigned recentCommandStart=0,recentCommandCount=0;
}
void privateResetRecentCommands()
{
    for(unsigned i=0;i<RECENT_COMMAND_FRAMES;++i)recentCommands[i].words.clear();
    recentCommandStart=recentCommandCount=0;
}
static void privateRememberRecentCommands(CommandList *list,UnsignedInt frame)
{
    extern bool privateLanTagCRC();
    if(!privateLanTagCRC()){
        if(recentCommandCount)privateResetRecentCommands();
        return;
    }
    if(recentCommandCount && recentCommands[(recentCommandStart+recentCommandCount-1)%RECENT_COMMAND_FRAMES].frame>=frame)
        privateResetRecentCommands();
    const unsigned index=(recentCommandStart+recentCommandCount)%RECENT_COMMAND_FRAMES;
    auto &entry=recentCommands[index];
    entry.frame=frame;entry.count=0;entry.complete=1;entry.words.clear();
    try{
        for(const GameMessage *msg=list->getFirstMessage();msg;msg=msg->next()){
            const auto type=msg->getType();
            if(type<=GameMessage::MSG_BEGIN_NETWORK_MESSAGES || type>=GameMessage::MSG_END_NETWORK_MESSAGES ||
               type==GameMessage::MSG_LOGIC_CRC || type==GameMessage::MSG_SET_REPLAY_CAMERA)continue;
            entry.words.push_back((UnsignedInt)type);entry.words.push_back((UnsignedInt)msg->getPlayerIndex());
            if(!privateJournalArguments(entry.words,msg) || entry.words.size()>RECENT_COMMAND_WORDS){
                entry.complete=0;entry.count=0;entry.words.clear();break;
            }
            ++entry.count;
        }
    }catch(...){entry.complete=0;entry.count=0;entry.words.clear();}
    if(recentCommandCount<RECENT_COMMAND_FRAMES)++recentCommandCount;
    else recentCommandStart=(recentCommandStart+1)%RECENT_COMMAND_FRAMES;
}
bool privateDumpRecentCommands(const char *path)
{
    FILE *file=fopen(path,"wb");if(!file)return false;
    const UnsignedInt header[3]={0x52434a31,1,recentCommandCount};
    bool ok=fwrite(header,sizeof(UnsignedInt),3,file)==3;
    for(unsigned i=0;i<recentCommandCount && ok;++i){
        const auto &e=recentCommands[(recentCommandStart+i)%RECENT_COMMAND_FRAMES];
        const UnsignedInt meta[4]={e.frame,e.count,(UnsignedInt)e.words.size(),e.complete};
        ok=fwrite(meta,sizeof(UnsignedInt),4,file)==4 &&
           (e.words.empty() || fwrite(e.words.data(),sizeof(UnsignedInt),e.words.size(),file)==e.words.size());
    }
    return fclose(file)==0 && ok;
}

static void privateCaptureCommandJournal(CommandList *list)
{
    extern bool privateHistoricalReplayActive();
    if(privateHistoricalReplayActive())return;
    if(!TheNetwork || !TheGameLogic->isInGame() || TheGameLogic->isInShellGame() || TheGameLogic->isInReplayGame()){
        if(recentCommandCount)privateResetRecentCommands();
        return;
    }
    const UnsignedInt frame=TheGameLogic->getFrame();
    privateRememberRecentCommands(list,frame);
    for(int slot=0;slot<2;++slot)
        privateCaptureJournalFrame(privatePeriodicJournals[slot],list,frame,privatePeriodicJournalName(slot),false);
    static const bool enabled=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_JOURNAL",nullptr,0)!=0 &&
        GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0)!=0 &&
        !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PERIODIC",nullptr,0);
    if(!enabled)return;
    auto &j=privateJournal;
    if(j.finished)return;
    if(!j.start){
        char capture[16]={},fault[16]={};
        GetEnvironmentVariableA("GENERALS_RESYNC_TEST_CHECKPOINT_CAPTURE_FRAME",capture,sizeof(capture));
        GetEnvironmentVariableA("GENERALS_RESYNC_TEST_FRAME",fault,sizeof(fault));
        j.start=(UnsignedInt)strtoul(capture,nullptr,10);j.end=(UnsignedInt)strtoul(fault,nullptr,10);j.next=j.start;
        j.dynamic=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LIVE_ROLLBACK",nullptr,0)!=0;
        if(j.dynamic)j.end=j.start+10000;
        if(j.start<20 || j.end<=j.start || j.end-j.start>10000){j.finished=true;TheGameEngine->setQuitting(TRUE);return;}
    }
    privateCaptureJournalFrame(j,list,frame,"private-command-journal.bin",true);
}
void GameLogic::processCommandList( CommandList *list )
{
    privateCaptureCommandJournal(list);
	m_cachedCRCs.clear();
	m_shouldValidateCRCs = FALSE;

	GameMessage* msg;

	for( msg = list->getFirstMessage(); msg; msg = msg->next() )
	{
#ifdef RTS_DEBUG
		DEBUG_ASSERTCRASH(msg != nullptr && msg != (GameMessage*)0xdeadbeef, ("bad msg"));
#endif
		logicMessageDispatcher( msg, nullptr );
	}

	if (m_shouldValidateCRCs && !TheNetwork->sawCRCMismatch())
	{
		Bool sawCRCMismatch = FALSE;
		Int numPlayers = 0;
		DEBUG_ASSERTCRASH(TheNetwork, ("No Network!"));
		if (TheNetwork)
		{
			for (Int i=0; i<MAX_SLOTS; ++i)
			{
				if (TheNetwork->isPlayerConnected(i))
					++numPlayers;
			}

			if (m_cachedCRCs.size() < numPlayers)
			{
				DEBUG_CRASH(("Not enough CRCs!"));
				sawCRCMismatch = TRUE;
			}
			else
			{
				Bool hasReferenceCRC = FALSE;
				UnsignedInt referenceCRC = 0;

				for (CachedCRCMap::const_iterator it = m_cachedCRCs.begin(); it != m_cachedCRCs.end(); ++it)
				{
					// TheSuperHackers @bugfix Caball009 14/06/2026 Check if player is still connected,
					// to avoid spurious mismatches at low CRC intervals, e.g. every frame.
					const Int slotIndex = ThePlayerList->getSlotIndex(it->first);
					if (slotIndex >= 0 && !TheNetwork->isPlayerConnected(slotIndex))
						continue;

					const UnsignedInt crc = it->second;

					if (!hasReferenceCRC)
					{
						hasReferenceCRC = TRUE;
						referenceCRC = crc;
						continue;
					}

					if (referenceCRC != crc)
					{
						DEBUG_CRASH(("CRC mismatch!"));
						sawCRCMismatch = TRUE;
					}
				}
			}
		}

		if (sawCRCMismatch)
		{
#ifdef DEBUG_LOGGING
			DEBUG_LOG(("CRC Mismatch - saw %d CRCs from %d players", m_cachedCRCs.size(), numPlayers));
			for (CachedCRCMap::const_iterator crcIt = m_cachedCRCs.begin(); crcIt != m_cachedCRCs.end(); ++crcIt)
			{
				Player *player = ThePlayerList->getNthPlayer(crcIt->first);
				DEBUG_LOG(("CRC from player %d (%ls) = %X", crcIt->first,
					player?player->getPlayerDisplayName().str():L"<NONE>", crcIt->second));
			}
#endif // DEBUG_LOGGING
			TheNetwork->setSawCRCMismatch();
		}
	}

}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
Bool GameLogic::isIntroMoviePlaying()
{
	/// @todo remove this hack
	return m_startNewGame && TheDisplay->isMoviePlaying();
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void GameLogic::selectObject(Object *obj, Bool createNewSelection, PlayerMaskType playerMask, Bool affectClient)
{
	if (!obj)
	{
		return;
	}

	if (!obj->isMassSelectable() && !createNewSelection)
	{
		DEBUG_LOG(("GameLogic::selectObject() - Object attempted to be added to selection, but isn't mass-selectable."));
		return;
	}

	while( playerMask )
	{
		Player *player = ThePlayerList->getEachPlayerFromMask(playerMask);
		if( !player )
		{
			return;
		}

		CRCGEN_LOG(( "Creating AIGroup in GameLogic::selectObject()" ));
		AIGroupPtr group = TheAI->createGroup();
		group->add(obj);

		// add all selected agents to the AI group
		if (createNewSelection)
		{
#if RETAIL_COMPATIBLE_AIGROUP
			player->setCurrentlySelectedAIGroup(group);
#else
			player->setCurrentlySelectedAIGroup(group.Peek());
#endif
		}
		else
		{
#if RETAIL_COMPATIBLE_AIGROUP
			player->addAIGroupToCurrentSelection(group);
#else
			player->addAIGroupToCurrentSelection(group.Peek());
#endif
		}

#if RETAIL_COMPATIBLE_AIGROUP
		TheAI->destroyGroup(group);
#else
		group->removeAll();
#endif

		if( affectClient )
		{
			Drawable *draw = obj->getDrawable();
			if( draw )
			{
				TheInGameUI->selectDrawable(draw);
			}
		}
	}
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void GameLogic::deselectObject(Object *obj, PlayerMaskType playerMask, Bool affectClient)
{
	if (!obj) {
		return;
	}

	while (playerMask) {
		Player *player = ThePlayerList->getEachPlayerFromMask(playerMask);
		if (!player) {
			return;
		}

		CRCGEN_LOG(( "Removing a unit from a selected group in GameLogic::deselectObject()" ));
		AIGroupPtr group = TheAI->createGroup();
#if RETAIL_COMPATIBLE_AIGROUP
		player->getCurrentSelectionAsAIGroup(group);
#else
		player->getCurrentSelectionAsAIGroup(group.Peek());
#endif

		if (group) {
			Bool emptied = group->remove(obj);

			// Set this to be the currently selected group.
			if (!emptied) {
#if RETAIL_COMPATIBLE_AIGROUP
				player->setCurrentlySelectedAIGroup(group);
				// Then, cleanup the group.
				TheAI->destroyGroup(group);
#else
				player->setCurrentlySelectedAIGroup(group.Peek());
				// Then, cleanup the group.
				group->removeAll();
#endif
			} else {
				// nullptr will clear the group.
				player->setCurrentlySelectedAIGroup(nullptr);
			}

			if (affectClient) {
				Drawable *draw = obj->getDrawable();
				if (draw) {
					TheInGameUI->deselectDrawable(draw);
				}
			}
		}
	}
}

// ------------------------------------------------------------------------------------------------
inline void GameLogic::validateSleepyUpdate() const
{
// pretty slow, so do only for DEBUG_CRASHING for now. turn on if you suspect wonkiness.
#ifdef DEBUG_CRASHING
	#define SLEEPY_DEBUG
#endif
#ifdef SLEEPY_DEBUG
	int sz = m_sleepyUpdates.size();
	if (sz == 0)
		return;

	int i;
	//DEBUG_LOG(("\n"));
	//for (i = 0; i < sz; ++i)
	//{
	//	DEBUG_LOG(("u %04d: %08lx %08lx",i,m_sleepyUpdates[i],m_sleepyUpdates[i]->friend_getNextCallFrame()));
	//}
	for (i = 0; i < sz; ++i)
	{
		DEBUG_ASSERTCRASH(m_sleepyUpdates[i]->friend_getIndexInLogic() == i, ("index mismatch: expected %d, got %d",i,m_sleepyUpdates[i]->friend_getIndexInLogic()));
		UnsignedInt pri = m_sleepyUpdates[i]->friend_getPriority();
		if (i > 0)
		{
			Int i0 = (i+1)/2-1;
			UnsignedInt pri0 = m_sleepyUpdates[i0]->friend_getPriority();
			DEBUG_ASSERTCRASH(pri >= pri0, ("sleepyUpdates are munged (0)"));
		}
		Int i1 = 2*(i+1)-1;
		Int i2 = 2*(i+1);
		if (i1 < sz)
		{
			UnsignedInt pri1 = m_sleepyUpdates[i1]->friend_getPriority();
			DEBUG_ASSERTCRASH(pri <= pri1, ("sleepyUpdates are munged (1)"));
		}
		if (i2 < sz)
		{
			UnsignedInt pri2 = m_sleepyUpdates[i2]->friend_getPriority();
			DEBUG_ASSERTCRASH(pri <= pri2, ("sleepyUpdates are munged (2)"));
		}
	}
#endif
}

// ------------------------------------------------------------------------------------------------
void GameLogic::eraseSleepyUpdate(Int i)
{
	USE_PERF_TIMER(SleepyMaintenance)

	DEBUG_ASSERTCRASH(i >= 0 && i < m_sleepyUpdates.size(), ("bad sleepy idx"));

	// swap with the final item, toss the final item, then rebalance
	m_sleepyUpdates[i]->friend_setIndexInLogic(-1);

	Int last = m_sleepyUpdates.size() - 1;
	if (i < last)
	{
		m_sleepyUpdates[i] = m_sleepyUpdates[last];
		m_sleepyUpdates[i]->friend_setIndexInLogic(i);
		m_sleepyUpdates.pop_back();
		rebalanceSleepyUpdate(i);
	}
	else
	{
		m_sleepyUpdates.pop_back();
	}
}

// ------------------------------------------------------------------------------------------------
inline Bool isLowerPriority(const UpdateModulePtr a, const UpdateModulePtr b)
{
	// return true iff a is lower pri than b.
	// remember: lower ordinal value means higher priority.
	// therefore, higher ordinal value means lower priority.
	DEBUG_ASSERTCRASH(a && b, ("these may no longer be null"));
	UnsignedInt f1 = a->friend_getPriority();
	UnsignedInt f2 = b->friend_getPriority();
	return f1 > f2;
}

// ------------------------------------------------------------------------------------------------
Int GameLogic::rebalanceParentSleepyUpdate(Int i)
{
	USE_PERF_TIMER(SleepyMaintenance)

	DEBUG_ASSERTCRASH(i >= 0 && i < m_sleepyUpdates.size(), ("bad sleepy idx"));

	Int parent = ((i+1)>>1)-1;
	while (parent >= 0 && isLowerPriority(m_sleepyUpdates[parent], m_sleepyUpdates[i]))
	{
		UpdateModulePtr a = m_sleepyUpdates[parent];
		UpdateModulePtr b = m_sleepyUpdates[i];

		m_sleepyUpdates[i] = a;
		m_sleepyUpdates[parent] = b;

		a->friend_setIndexInLogic(i);
		b->friend_setIndexInLogic(parent);

		i = parent;
		parent = ((parent+1)>>1)-1;
	}

	return i;
}

// ------------------------------------------------------------------------------------------------
Int GameLogic::rebalanceChildSleepyUpdate(Int i)
{
	USE_PERF_TIMER(SleepyMaintenance)

	DEBUG_ASSERTCRASH(i >= 0 && i < m_sleepyUpdates.size(), ("bad sleepy idx"));

// this function gets the brunt of the work (we frequently
// balance down, not up), so this one is hand-unrolled for
// max efficiency. I have left the pristine non-unrolled
// version present for clarity. (Yes, this is worth doing.) (srj)
#if 1
	UpdateModulePtr* pI = &m_sleepyUpdates[i];

	// our children are i*2 and i*2+1
  Int child = ((i)<<1)+1;
	UpdateModulePtr* pChild = &m_sleepyUpdates[0] + child;
	UpdateModulePtr* pSZ = &m_sleepyUpdates[0] + m_sleepyUpdates.size();	// yes, this is off the end.

  while (pChild < pSZ)
	{
		// choose the higher-priority of the two children; we must be higher-pri than that.
		if (pChild < pSZ-1 && isLowerPriority(*pChild, *(pChild+1)))
		{
      ++pChild;
			++child;
		}

		// if we're higher-pri than our children, we're done.
		if (!isLowerPriority(*pI, *pChild))
		{
			break;
		}

		// doh. swap with the highest-pri child we have.
		UpdateModulePtr a = *pChild;
		UpdateModulePtr b = *pI;

		*pI = a;
		*pChild = b;

		a->friend_setIndexInLogic(i);
		b->friend_setIndexInLogic(child);

		i = child;
		pI = pChild;

		child = ((i)<<1)+1;
		pChild = &m_sleepyUpdates[0] + child;
  }
#else
	// our children are i*2 and i*2+1
	Int sz = m_sleepyUpdates.size();
  Int child = ((i)<<1)+1;
  while (child < sz)
	{
		// choose the higher-priority of the two children; we must be higher-pri than that.
		if (child < sz-1 && isLowerPriority(m_sleepyUpdates[child], m_sleepyUpdates[child+1]))
      ++child;

		// if we're higher-pri than our children, we're done.
		if (!isLowerPriority(m_sleepyUpdates[i], m_sleepyUpdates[child]))
		{
			break;
		}

		// doh. swap with the highest-pri child we have.
		UpdateModulePtr a = m_sleepyUpdates[child];
		UpdateModulePtr b = m_sleepyUpdates[i];

		m_sleepyUpdates[i] = a;
		m_sleepyUpdates[child] = b;

		a->friend_setIndexInLogic(i);
		b->friend_setIndexInLogic(child);
		i = child;
		child = ((i)<<1)+1;
  }
#endif
	return i;
}

// ------------------------------------------------------------------------------------------------
void GameLogic::rebalanceSleepyUpdate(Int i)
{
	USE_PERF_TIMER(SleepyMaintenance)

	i = rebalanceParentSleepyUpdate(i);
	i = rebalanceChildSleepyUpdate(i);
}

// ------------------------------------------------------------------------------------------------
void GameLogic::remakeSleepyUpdate()
{
	USE_PERF_TIMER(SleepyMaintenance)

	Int parent = m_sleepyUpdates.size() / 2;
  while (true)
	{
    rebalanceChildSleepyUpdate(parent);
    if (parent == 0)
			break;
    --parent;
  }

	validateSleepyUpdate();
}

// ------------------------------------------------------------------------------------------------
void GameLogic::pushSleepyUpdate(UpdateModulePtr u)
{
	USE_PERF_TIMER(SleepyMaintenance)

	DEBUG_ASSERTCRASH(u != nullptr, ("You may not pass null for sleepy update info"));

	m_sleepyUpdates.push_back(u);
	u->friend_setIndexInLogic(m_sleepyUpdates.size() - 1);

	rebalanceParentSleepyUpdate(m_sleepyUpdates.size()-1);
}

// ------------------------------------------------------------------------------------------------
UpdateModulePtr GameLogic::peekSleepyUpdate() const
{
	USE_PERF_TIMER(SleepyMaintenance)

	UpdateModulePtr u = m_sleepyUpdates.front();
	DEBUG_ASSERTCRASH(u->friend_getIndexInLogic() == 0, ("index mismatch: expected %d, got %d",0,u->friend_getIndexInLogic()));
	return u;
}

// ------------------------------------------------------------------------------------------------
void GameLogic::popSleepyUpdate()
{
	USE_PERF_TIMER(SleepyMaintenance)

	Int sz = m_sleepyUpdates.size();
	if (sz == 0)
	{
		DEBUG_CRASH(("should not happen"));
		return;
	}

	m_sleepyUpdates[0]->friend_setIndexInLogic(-1);
	if (sz > 1)
	{
		m_sleepyUpdates[0] = m_sleepyUpdates[sz-1];
		m_sleepyUpdates[0]->friend_setIndexInLogic(0);
		m_sleepyUpdates.pop_back();
		rebalanceChildSleepyUpdate(0);
	}
	else
	{
		m_sleepyUpdates.pop_back();
	}
}

// ------------------------------------------------------------------------------------------------
// this should be called only by UpdateModule, thanks.
// ------------------------------------------------------------------------------------------------
//DECLARE_PERF_TIMER(friend_awakenUpdateModule)
void GameLogic::friend_awakenUpdateModule(Object* obj, UpdateModulePtr u, UnsignedInt whenToWakeUp)
{
	//USE_PERF_TIMER(friend_awakenUpdateModule)
	UnsignedInt now = getFrame();
	DEBUG_ASSERTCRASH(whenToWakeUp >= now, ("setWakeFrame frame is in the past... are you sure this is what you want?"));

	if (u == m_curUpdateModule)
	{
		DEBUG_CRASH(("You should not call setWakeFrame() from inside your update(), because it will be ignored, in favor of the return code from update."));
		return;
	}

	if (whenToWakeUp == u->friend_getNextCallFrame())
		return;	// my, that was easy

	if ((now > 0) && (u->friend_getNextCallFrame() == now) && (whenToWakeUp == now + 1))
	{
		// subtle but important case: if we already awake, and someone calls
		// setWakeFrame(self, UPDATE_SLEEP_NONE), we don't want to reset our wake frame,
		// since that would prevent us from getting called THIS frame. since UPDATE_SLEEP_NONE
		// really means "wake up as soon as possible", we don't want to change our status
		// if we are already awake. (srj)
		return;
	}

	Int idx = u->friend_getIndexInLogic();
	if (obj->isInList(&m_objList))
	{
		if (idx < 0 || idx >= m_sleepyUpdates.size())
		{
			RELEASE_CRASH("fatal error! sleepy update module illegal index.");
			return;
		}

		if (m_sleepyUpdates[idx] != u)
		{
			RELEASE_CRASH("fatal error! sleepy update module index mismatch.");
			return;
		}

		// update the value.
		u->friend_setNextCallFrame(whenToWakeUp);

		// rebalance.
		rebalanceSleepyUpdate(idx);

		// validate. (harmless except in debug mode)
		validateSleepyUpdate();

		return;
	}
	else
	{
		if (idx != -1)
		{
			RELEASE_CRASH("fatal error! sleepy update module index mismatch.");
			return;
		}

		// this can happen if stuff happens during object initialization. fortunately,
		// it's easy to deal with:
		u->friend_setNextCallFrame(whenToWakeUp);
		return;
	}
}







// ------------------------------------------------------------------------------------------------
#ifdef DO_UNIT_TIMINGS

void drawGraph( const char* style, Real scale, double value )
{
  for ( Int t = 0; t < value*scale; ++t)
  {
    DEBUG_LOG((style));
    if ( t%200 == 199 )
      DEBUG_LOG(("..."));
  }

  DEBUG_LOG_RAW(("\n"));

}


	enum {TIME_FRAMES=20};
	enum {SETTLE_FRAMES=10};
static void unitTimings()
{
	static Int settleFrames = 0;
	static Int timeFrames = 0;
	enum { INFANTRY, VEHICLE, STRUCTURE, OTHER, END};
	static Int unitTypes = INFANTRY;
	AsciiString sides[16];


	const Int UNIT_X = 10;
	const Int UNIT_Y = 10;
	const Int TOTAL_UNITS = UNIT_X*UNIT_Y;


	const Int UNIT_SPACING = 30;
	const Int UNIT_BORDER = 30;


	Int sideCount = 0;
  #define no_SINGLE_UNIT "AmericaInfantryRanger"

#define DO_FACTION
#ifdef DO_FACTION
	sides[sideCount++] = "America";
	sides[sideCount++] = "China";
	sides[sideCount++] = "GLA";

  //The MissionDisk new 'sides'
	sides[sideCount++] = "AmericaSuperWeaponGeneral";
	sides[sideCount++] = "AmericaLaserGeneral";
	sides[sideCount++] = "AmericaAirForceGeneral";
	sides[sideCount++] = "ChinaTankGeneral";
	sides[sideCount++] = "ChinaInfantryGeneral";
	sides[sideCount++] = "ChinaNukeGeneral";
	sides[sideCount++] = "GLAToxinGeneral";
	sides[sideCount++] = "GLADemolitionGeneral";
	sides[sideCount++] = "GLAStealthGeneral";

//  sides[sideCount++] = "*"; // wildcard for unspecified side


#endif

#define DO_CIVILIAN
#ifdef DO_CIVILIAN
	sides[sideCount++] = "Civilian";
#endif

#define DO_SINGLE_KIND
#ifdef DO_SINGLE_KIND
	static KindOfType goalKind = KINDOF_STRUCTURE;
	//static KindOfType goalKind = KINDOF_INFANTRY;
	//static KindOfType goalKind = KINDOF_VEHICLE;
#endif

	sides[sideCount] = "";
	static bool veryFirstTime = true;


	static Int side = 0;

	static __int64 startTime64;
	static __int64 endTime64,freq64;
	static int drawCallTotal;
	static enum { LOGIC, NO_PARTICLES, NO_SPAWN, ALL} mode;
	static double timeAll, timeAllNoAnim, timeNoPart, timeNoSpawn, timeLogic, timeLogicNoAnim;
	static float drawCallAll,drawCallNoPart,drawCallNoSpawn,drawCallLogic;

	if (settleFrames>0) {
		settleFrames--;
		if (settleFrames>0) return;

		QueryPerformanceCounter((LARGE_INTEGER *)&startTime64);
		QueryPerformanceFrequency((LARGE_INTEGER *)&freq64);
		timeFrames = TIME_FRAMES;

		// reset the draw counter
		drawCallTotal = 0;
		return;
	}
	if (timeFrames>0) {
		drawCallTotal += TheDisplay->getLastFrameDrawCalls();
		timeFrames--;
		if (timeFrames>0) return;

		QueryPerformanceCounter((LARGE_INTEGER *)&endTime64);
		double timeToUpdate = ((double)(endTime64-startTime64) / (double)(freq64));

//		Real timeToUpdateMicrosec = timeToUpdate*1E6/(TIME_FRAMES * TOTAL_UNITS);
		timeToUpdate *= 100.0f/TIME_FRAMES;


		if (mode == LOGIC) {
			timeLogic = timeToUpdate;
			drawCallLogic = (float)drawCallTotal / (float)(TIME_FRAMES * TOTAL_UNITS);  // 100 units for TIME_FRAMES

			mode = ALL;
			settleFrames = SETTLE_FRAMES;
			//g_timing_no_anim = true;
			Coord3D thePos;
			thePos.x = 50;
			thePos.y = 50;
			thePos.z = 0;
			TheTacticalView->lookAt( &thePos );
			return;
		}
		if (mode == ALL) {
			timeAll = timeToUpdate;
			drawCallAll = (float)drawCallTotal / (float)(TIME_FRAMES * TOTAL_UNITS);  // 100 units for TIME_FRAMES

			mode = NO_PARTICLES;
			settleFrames = SETTLE_FRAMES;
			if (TheParticleSystemManager->getParticleCount()>1) {
				TheParticleSystemManager->reset();
				DEBUG_LOG(("Starting noParticles - "));
			}
			return;
		}
		if (mode == NO_PARTICLES) {
			timeNoPart = timeToUpdate;
			drawCallNoPart = (float)drawCallTotal / (float)(TIME_FRAMES * TOTAL_UNITS);  // 100 units for TIME_FRAMES

			mode = NO_SPAWN;
			Object *obj = TheGameLogic->getFirstObject();
			Bool gotSpawn;
			while (obj) {
				if (obj->getTemplate() != g_UT_curThing) {
					TheGameLogic->destroyObject(obj);
					gotSpawn = true;
				}
				obj = obj->getNextObject();
			}
			if (gotSpawn) {
				DEBUG_LOG(("Starting noSpawn - "));
				settleFrames = SETTLE_FRAMES;
				return;
			}
		}
		if (mode==NO_SPAWN) {
			timeNoSpawn = timeToUpdate;
			drawCallNoSpawn = (float)drawCallTotal / (float)(TIME_FRAMES * TOTAL_UNITS);  // 100 units for TIME_FRAMES
		}
		if (g_UT_curThing==nullptr) return;


		char remark[2048];
    Real graphScale = 20.0f;
		AsciiString thingName = g_UT_curThing->getName();
		if (veryFirstTime) {
			thingName = "No Object";
		}

    sprintf(remark, "All %f: (%d ms) for %d %s's\n", timeAll, (Int)(timeAll*1000/TIME_FRAMES), TOTAL_UNITS, thingName.str() );
    DEBUG_LOG((remark));
    drawGraph( "@", graphScale, timeAll );

		sprintf(remark, "Without Particles %f\n", timeNoPart);
    DEBUG_LOG((remark));
    drawGraph( "@", graphScale, timeNoPart );

 		sprintf(remark, "Without Spawn %f  \n", timeNoSpawn );
    DEBUG_LOG((remark));
    drawGraph( "@", graphScale, timeNoSpawn );

 		sprintf(remark, "Logic %f \n", timeLogic);
    DEBUG_LOG((remark));
    drawGraph( "@", graphScale, timeLogic );


		sprintf(remark, "DrawCalls for %s \n", thingName.str() ) ;
		DEBUG_LOG((remark));

		sprintf(remark, "All %f\n", drawCallAll );
		DEBUG_LOG((remark));
    drawGraph( "#", graphScale, drawCallAll );

		sprintf(remark, "Without Particles %f\n", drawCallNoPart );
		DEBUG_LOG((remark));
    drawGraph( "#", graphScale, drawCallNoPart );

		sprintf(remark, "Without Spawn %f \n", drawCallNoSpawn );
		DEBUG_LOG((remark));
    drawGraph( "#", graphScale, drawCallNoSpawn );

		sprintf(remark, "Draw Call Logic %f \n", drawCallLogic );
		DEBUG_LOG((remark));
    drawGraph( "#", graphScale, drawCallLogic );


		if (g_UT_timingLog) {
			fputs(remark, g_UT_timingLog);
		}
		if (g_UT_commaLog) {
			AsciiString type;
			if (unitTypes == INFANTRY) {
				type="Infantry";
			}	else if (unitTypes == VEHICLE) {
				type="Vehicle";
			}	else if (unitTypes == STRUCTURE) {
				type="Structure";
			}	else {
				type="Other";
			}
			AsciiString modelName;
			ModelConditionFlags state;
			state.clear();
			const ModuleInfo& mi = g_UT_curThing->getDrawModuleInfo();
			if (mi.getCount() > 0)
			{
				const ModuleData* mdd = mi.getNthData(0);
				const W3DModelDrawModuleData* md = mdd ? mdd->getAsW3DModelDrawModuleData() : nullptr;
				if (md)
				{
					modelName = md->getBestModelNameForWB(state);
				}
			}
			if (veryFirstTime) {
				modelName = "**NO MODEL**";
				veryFirstTime = false;
			}
			sprintf(remark, "%f,%d,%f,%d,%f,%d,%f,%d,%s,%s,%s,%s,%f,%f,%f\n", timeAll,
			(Int)(timeAll*1000/TIME_FRAMES),timeNoPart,
			(Int)(timeNoPart*1000/TIME_FRAMES),timeNoSpawn,
			(Int)(timeNoSpawn*1000/TIME_FRAMES),timeLogic,
			(Int)(timeLogic*1000/TIME_FRAMES), thingName.str(), modelName.str(), type.str(),
			sides[side].str(),
			drawCallAll,drawCallNoPart,drawCallNoSpawn);
			fputs(remark, g_UT_commaLog);
		}
		TheParticleSystemManager->reset();
		g_UT_gotUnit = false;
	}

#ifdef SINGLE_UNIT
	if (g_UT_curThing && g_UT_startTiming) {
		if (g_UT_curThing->getName()==SINGLE_UNIT) {
			if (g_UT_timingLog) {
				fclose(g_UT_timingLog);
				g_UT_timingLog = nullptr;
			}
			if (g_UT_commaLog) {
				fclose(g_UT_commaLog);
				g_UT_commaLog = nullptr;
			}
			return;
		}
		while (g_UT_curThing->friend_getNextTemplate() &&
			g_UT_curThing->friend_getNextTemplate()->getName()!=SINGLE_UNIT)
			g_UT_curThing = g_UT_curThing->friend_getNextTemplate();

	}
#endif

	Object *obj = TheGameLogic->getFirstObject();
	while (obj) {
		TheGameLogic->destroyObject(obj);
		obj = obj->getNextObject();
	}

	if (g_UT_startTiming && g_UT_curThing && !g_UT_gotUnit) {
		TheWritableGlobalData->m_framesPerSecondLimit = 10000;
		TheWritableGlobalData->m_useFpsLimit = false;
		while (!g_UT_gotUnit) {
			if (veryFirstTime) {
				g_UT_gotUnit = true;
				break;
			}
			g_UT_curThing = g_UT_curThing->friend_getNextTemplate();

			if (g_UT_curThing == nullptr) {
				unitTypes++;
				if (unitTypes==END) {
					side++;
					unitTypes = INFANTRY;
					if (sides[side].isEmpty() ) // end of sides list
          {
						g_UT_startTiming = false;
						if (g_UT_timingLog)
            {
							fclose(g_UT_timingLog);
							g_UT_timingLog = nullptr;
						}
						if (g_UT_commaLog)
            {
							fclose(g_UT_commaLog);
							g_UT_commaLog = nullptr;
						}
						break;
					}
				}
				g_UT_curThing = TheThingFactory->firstTemplate();
			}

			const ThingTemplate* btt = g_UT_curThing;

#ifndef SINGLE_UNIT
      Bool unspecified = FALSE;
			if (btt->getDefaultOwningSide() != sides[side])
      {
        if (sides[side] == "*")
        {
          if ( btt->getDefaultOwningSide().isEmpty() )// wildcard for unspecified side
            unspecified = TRUE;
          else
            continue;
        }
        else
    		  continue;

			}

			if (unitTypes == INFANTRY) {
				if (!btt->isKindOf(KINDOF_INFANTRY)) continue;
			}	else if (unitTypes == VEHICLE) {
				if (!btt->isKindOf(KINDOF_VEHICLE)) continue;
			}	else if (unitTypes == STRUCTURE) {
				if (!btt->isKindOf(KINDOF_STRUCTURE)) continue;
			}	else {
				if (btt->isKindOf(KINDOF_INFANTRY)) continue;
				if (btt->isKindOf(KINDOF_VEHICLE)) continue;
				if (btt->isKindOf(KINDOF_STRUCTURE)) continue;
			}
#endif
#ifdef DO_SINGLE_KIND
			if (!btt->isKindOf(goalKind)) continue;
#endif


      static const char *const illegalTemplateNames[] =
      {
	      "EMPPulseBomb",
	      "GLAAngryMobRockProjectileObject",
	      "ClusterMinesBomb",
	      "BlackNapalmFirestormSmall",
	      "CabooseFullOfTerrorists",
	      "GLAAngryMobMolotovCocktailProjectileObject",
	      "Firestorm",
	      "Avalanche",
	      "InfernoTankShell",
	      "ChinaArtilleryBarrageShell",
	      "ChinaTankOverlordBattleBunker",
	      "ChinaTankOverlordPropagandaTower",
	      "ChinaTankOverlordGattlingCannon",
	      "CINE",
	      "GLAInfantryAngryMobNexus",
	      "AircraftCarrier",
        "GermanMuseum",
        "Cin_",
        "Amb_",
        "Ambient",
        "GC_",
		"SpecialEffectsTrainCrashObject",
	      nullptr
      };

      Bool skip = FALSE;

      for ( Int test = 0; test < sizeof( illegalTemplateNames ) ; ++test )
      {
        if ( illegalTemplateNames[test] == nullptr )
          break;

        if (btt->getName().startsWith(illegalTemplateNames[test]))
        {
          skip = TRUE;
          break;
        }
        if (btt->getName().endsWith(illegalTemplateNames[test]))
        {
          skip = TRUE;
          break;
        }
        if (btt->getName() == illegalTemplateNames[test] )
        {
          skip = TRUE;
          break;
        }
      }

      if ( skip )
        continue;

//			if (btt->getName() endsWith("EMPPulseBomb")) continue; // 100 overloads system.
//			if (btt->getName() endsWith("GLAAngryMobRockProjectileObject")) continue; // 100 overloads system.
//			if (btt->getName() endsWith("ClusterMinesBomb")) continue; // 100 overloads system.
//			if (btt->getName() endsWith("BlackNapalmFirestormSmall")) continue; // 100 overloads system.
//			if (btt->getName() endsWith("CabooseFullOfTerrorists")) continue; // 100 overloads system.
//			if (btt->getName() endsWith("GLAAngryMobMolotovCocktailProjectileObject")) continue; // 100 overloads system.
//			if (btt->getName().startsWith("Firestorm"))	continue;	// 100 crashes
//			if (btt->getName().startsWith("Avalanche"))	continue;	// 100 crashes
//			if (btt->getName().startsWith("InfernoTankShell"))	continue;	// 100 crashes
//
//			if (btt->getName() endsWith("ChinaArtilleryBarrageShell") continue; // 100 takes really, freaking long. Doesn't crash jba.
//			if (btt->getName() endsWith("ChinaTankOverlordBattleBunker") continue; // 100 seems to hang gth.
//			if (btt->getName() endsWith("ChinaTankOverlordPropagandaTower") continue; // 100 seems to hang gth.
//			if (btt->getName() endsWith("ChinaTankOverlordGattlingCannon") continue; // 100 seems to hang gth.
//			if (btt->getName().startsWith("CINE")) continue;
//			if (btt->getName() endsWith("GLAInfantryAngryMobNexus") continue;
//
//      //missiondisk perps
//
//      if (btt->getName() == "AmericaAircraftCarrier") continue;



#ifdef SINGLE_UNIT
			if (btt->getName()!=SINGLE_UNIT) {
				DEBUG_LOG(("Skipping %s", btt->getName().str()));
				continue;
			}
#endif
			DEBUG_LOG(("\n===Doing thing %s ===", btt->getName().str()));


#define dont_DO_ATTACK
#ifdef DO_ATTACK
			Coord3D attackedPos;
			attackedPos.x = UNIT_SPACING * 4.5 + UNIT_BORDER;
			attackedPos.y = UNIT_SPACING * 4.5 + UNIT_BORDER;
			attackedPos.z = TheTerrainLogic->getGroundHeight( attackedPos.x, attackedPos.y );

#endif

			Int i, j;
			for (i=0; i<10; i++) {
				for (j=0; j<10; j++) {
					Coord3D pos;
					pos.x = UNIT_SPACING*i+UNIT_BORDER;
					pos.y = UNIT_SPACING*j+UNIT_BORDER;
					pos.z = TheTerrainLogic->getGroundHeight( pos.x, pos.y );
					Team *team = ThePlayerList->getNthPlayer(1)->getDefaultTeam();
					Object *obj = TheThingFactory->newObject( btt, team );
					if (obj==nullptr) break;
#define dont_DO_TREE	1
#ifdef DO_TREE
					TheGameLogic->destroyObject(obj);
					externalAddTree(pos, 1.0f, 0.0f, "TreeOakFall1");
					g_UT_gotUnit = true;
#else
					if (obj)
					{
						g_UT_gotUnit = true;

						obj->setOrientation(0);
						obj->setPosition( &pos );

						// Now onCreates were called at the constructor.  This magically created
						// thing needs to be considered as Built for Game specific stuff.
						for (BehaviorModule** m = obj->getBehaviorModules(); *m; ++m)
						{
							CreateModuleInterface* create = (*m)->getCreate();
							if (!create)
								continue;
							create->onBuildComplete();
						}
						// Since the team now has members, activate it.
						team->setActive();
						TheAI->pathfinder()->addObjectToPathfindMap(obj);
#ifdef DO_ATTACK
						AIUpdateInterface *myAI = obj->getAI();
						if(myAI)
						{
							myAI->aiAttackPosition(&attackedPos, 9999, CMD_FROM_AI);
						}
#endif
					}
#endif
				}
			}
		}
		if (g_UT_gotUnit) {
			settleFrames = TIME_FRAMES/2;
			Coord3D thePos;
			thePos.x = 5000;
			thePos.y = 50;
			thePos.z = 0;
			TheTacticalView->lookAt( &thePos );
			mode = LOGIC;
			return;
		}
	}
}
#endif

DECLARE_PERF_TIMER(GameLogic_update)
DECLARE_PERF_TIMER(GameLogic_update_normal)
DECLARE_PERF_TIMER(GameLogic_update_sleepy)

#ifdef DUMP_PERF_STATS
extern __int64 Total_Get_Texture_Time;
extern __int64 Total_Get_HAnim_Time;
extern __int64 Total_Create_Render_Obj_Time;
extern __int64 Total_Load_3D_Assets;
#endif

// ------------------------------------------------------------------------------------------------
/** Update all objects in the world by invoking their update() methods. */
// ------------------------------------------------------------------------------------------------
bool operationSalvageCaptureTarget(const Object *target)
{
	if (!target || !operationSalvageOpeningEnabled() || !ThePlayerList ||
		target->getControllingPlayer() != ThePlayerList->getNeutralPlayer() ||
		target->isEffectivelyDead() || target->isDestroyed() || target->isContained())
		return false;
	if (target->isKindOf(KINDOF_STRUCTURE))
	{
		// Only neutral tech buildings that ordinary infantry can capture;
		// never scenery, occupied garrisons, or structures under construction.
		const ContainModuleInterface *contain = target->getContain();
        if(target->getName().compareNoCase("salvage_radar_station")==0)return false;
		return target->isKindOf(KINDOF_CAPTURABLE) &&
			!target->isKindOf(KINDOF_IMMUNE_TO_CAPTURE) &&
			!target->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) &&
			!target->testStatus(OBJECT_STATUS_SOLD) &&
			(!contain || contain->getContainCount() == 0);
	}
	return false; // Vehicles require an infantry crew, never a capture countdown.
}

// Stock pilots are used as permanent ground-vehicle crews in Salvage.
bool operationSalvagePilot(const Object *actor)
{
    return actor && operationSalvageParticipant(actor->getControllingPlayer()) &&
        actor->getTemplate() &&
        (actor->getTemplate()->getName().compareNoCase("AmericaInfantryPilot")==0 ||
         actor->getTemplate()->getName().compareNoCase("AirF_AmericaInfantryPilot")==0 ||
         actor->getTemplate()->getName().compareNoCase("Lazr_AmericaInfantryPilot")==0 ||
         actor->getTemplate()->getName().compareNoCase("SupW_AmericaInfantryPilot")==0);
}
bool operationSalvageCanBoardVehicle(const Object *actor,const Object *target)
{
    if(!actor || !target || !operationSalvageOpeningEnabled() ||
       !operationSalvageParticipant(actor->getControllingPlayer()) ||
       !actor->isKindOf(KINDOF_INFANTRY) || actor->isDisabled() ||
       actor->isEffectivelyDead() || actor->isDestroyed() || actor->isContained() ||
       !target->isKindOf(KINDOF_VEHICLE) || target->isKindOf(KINDOF_AIRCRAFT) ||
       target->isEffectivelyDead() || target->isDestroyed() || target->isContained() ||
       !target->getContain() || !target->getAI())return false;
    const Player *owner=actor->getControllingPlayer();
    const ContainModuleInterface *contain=target->getContain();
    const bool vacant=target->isDisabledByType(DISABLED_UNMANNED) ||
        target->getControllingPlayer()==ThePlayerList->getNeutralPlayer();
    const bool friendly=owner->getRelationship(target->getTeam())==ALLIES;
    if(operationSalvagePilot(actor))
        return (vacant && contain->getContainCount()==0) || (friendly && target->isCaptured());
    if(vacant && contain->getContainCount()==0)
        return actor->getTransportSlotCount()>0 && actor->getTransportSlotCount()<=contain->getContainMax();
    return friendly && contain->isValidContainerFor(actor,TRUE);
}

bool operationSalvageBoardVehicle(Object *actor,Object *target)
{
    if(!operationSalvageCanBoardVehicle(actor,target))return false;
    ContainModuleInterface *contain=target->getContain();
    if(operationSalvagePilot(actor))
    {
        Player *owner=actor->getControllingPlayer();
        if(!operationSalvageParticipant(target->getControllingPlayer()))
            target->setTeam(owner->getDefaultTeam());
        target->clearDisabled(DISABLED_UNMANNED);
        // In Salvage, CAPTURED is the temporary passenger-operated flag.
        // Removing it models an implicit permanent driver, just like stock vehicles.
        target->setCaptured(false);
        owner->getDefaultTeam()->setActive();
        TheGameLogic->destroyObject(actor);
        return true;
    }
    if(target->isDisabledByType(DISABLED_UNMANNED) ||
       target->getControllingPlayer()==ThePlayerList->getNeutralPlayer())
    {
        if(contain->getContainCount()!=0)return false;
        if(!operationSalvageParticipant(target->getControllingPlayer()))
            target->setTeam(actor->getControllingPlayer()->getDefaultTeam());
        target->clearDisabled(DISABLED_UNMANNED);
        target->setCaptured(true);
        actor->getControllingPlayer()->getDefaultTeam()->setActive();
    }
    if(!contain->isValidContainerFor(actor,TRUE))return false;
    contain->addToContain(actor);
    return actor->getContainedBy()==target;
}

Real operationSalvageCaptureRadius(const Object *target)
{
	return target && target->isKindOf(KINDOF_STRUCTURE) ?
		(std::max)(40.0f,target->getGeometryInfo().getBoundingCircleRadius()+10.0f) : 40.0f;
}

bool operationSalvageTranquilized(const Object *target)
{
    return target && target->isKindOf(KINDOF_INFANTRY) && !target->isKindOf(KINDOF_HERO) &&
        target->isDisabledByType(DISABLED_EMP) && target->isDisabledByType(DISABLED_SCRIPT_DISABLED) &&
        operationSalvageOpeningEnabled() && ThePlayerList &&
        target->getControllingPlayer()==ThePlayerList->getNeutralPlayer() &&
        !target->isEffectivelyDead() && !target->isDestroyed() && !target->isContained();
}
bool operationSalvageCanRecruit(const Object *actor,const Object *target)
{
    return actor && operationSalvageTranquilized(target) &&
        actor->getName().startsWithNoCase("salvage_hero_lotus") &&
        operationSalvageParticipant(actor->getControllingPlayer()) &&
        actor->getControllingPlayer()->isPlayerActive() &&
        !actor->isEffectivelyDead() && !actor->isDestroyed() && !actor->isDisabled() && !actor->isContained();
}
// Issue one ordinary enter order on recruitment. Player commands can
// override it; do not continually pull infantry back into buildings.
static void salvageRecruitSeekGarrison(Object *soldier,bool conversion=false)
{
    AIUpdateInterface *ai=soldier->getAI();
    if(!ai || !soldier->isKindOf(KINDOF_INFANTRY))return;
    Object *best=nullptr;
    Real bestDist=0.0f;
    unsigned originalVehicle=0;
    if(conversion)std::sscanf(soldier->getName().str(),"salvage_hack_driver_%u",&originalVehicle);
    bool bestOriginal=false;
    const Coord3D origin=*soldier->getPosition();
    Region3D extent;TheTerrainLogic->getExtent(&extent);
    // Reserve targets already approached by friendly infantry so a burst of
    // converted soldiers spreads across empty salvage rather than piling up.
    std::vector<ObjectID> reserved;
    if(conversion)
        for(Object *other=TheGameLogic->getFirstObject();other;other=other->getNextObject())
        {
            if(other==soldier || !other->isKindOf(KINDOF_INFANTRY) || other->isDestroyed() || other->isEffectivelyDead() || other->isContained() || other->isDisabled() || soldier->getRelationship(other)!=ALLIES)continue;
            AIUpdateInterface *moving=other->getAI();
            if(moving && moving->getCurrentStateID()==AI_ENTER && moving->getGoalObject())reserved.push_back(moving->getGoalObject()->getID());
        }
    for(Object *building=TheGameLogic->getFirstObject();building;building=building->getNextObject())
    {
        const bool vehicle=conversion && building->isKindOf(KINDOF_VEHICLE) && !building->isKindOf(KINDOF_AIRCRAFT);
        if((!vehicle && !building->isKindOf(KINDOF_STRUCTURE)) || building->isDestroyed() || building->isEffectivelyDead() || building->isContained())continue;
        const ContainModuleInterface *contain=building->getContain();
        if(!contain)continue;
        if(conversion && (contain->getContainCount()!=0 || std::find(reserved.begin(),reserved.end(),building->getID())!=reserved.end()))continue;
        if(!vehicle && soldier->getRelationship(building)!=ALLIES &&
           (building->getControllingPlayer()!=ThePlayerList->getNeutralPlayer() || contain->getContainCount()!=0))continue;
        if(vehicle)
        {
            if(!operationSalvageCanBoardVehicle(soldier,building))continue;
            if(!building->isDisabledByType(DISABLED_UNMANNED) && building->getControllingPlayer()!=ThePlayerList->getNeutralPlayer())continue;
        }
        else if(!contain->isGarrisonable() || !contain->isValidContainerFor(soldier,TRUE))continue;
        if(!vehicle && !TheActionManager->canEnterObject(soldier,building,CMD_FROM_PLAYER,CHECK_CAPACITY))continue;
        const Real dist=ThePartitionManager->getDistanceSquared(soldier,building,FROM_BOUNDINGSPHERE_2D);
        const bool original=vehicle && originalVehicle!=0 && (unsigned)building->getID()==originalVehicle;
        if(best && (bestOriginal>original || (bestOriginal==original && (dist>bestDist || (dist==bestDist && building->getID()>=best->getID())))))continue;
        const Coord3D centre=*building->getPosition();
        const Real radius=building->getGeometryInfo().getBoundingCircleRadius()+12.0f;
        const Real dx=origin.x-centre.x,dy=origin.y-centre.y,len=(Real)Sqrt(dx*dx+dy*dy);
        const Real ux=len>0.1f?dx/len:1.0f,uy=len>0.1f?dy/len:0.0f;
        const Real directions[5][2]={{ux,uy},{1,0},{-1,0},{0,1},{0,-1}};
        bool reachable=vehicle && dx*dx+dy*dy<=40.0f*40.0f;
        for(Int i=0;i<5 && !reachable;++i)
        {
            Coord3D approach={centre.x+radius*directions[i][0],centre.y+radius*directions[i][1],0};
            if(approach.x<extent.lo.x || approach.x>extent.hi.x ||
               approach.y<extent.lo.y || approach.y>extent.hi.y)continue;
            approach.z=TheTerrainLogic->getGroundHeight(approach.x,approach.y);
            reachable=TheAI->pathfinder()->clientSafeQuickDoesPathExist(ai->getLocomotorSet(),&origin,&approach);
        }
        if(reachable){best=building;bestDist=dist;bestOriginal=original;}
    }
    if(best)
    {
        const Real dx=origin.x-best->getPosition()->x,dy=origin.y-best->getPosition()->y;
        if(conversion && best->isKindOf(KINDOF_VEHICLE) && dx*dx+dy*dy<40.0f*40.0f && operationSalvageBoardVehicle(soldier,best))return;
        ai->aiEnter(best,CMD_FROM_SCRIPT);
    }
}

// Conversion ammunition skips neutral incapacitation and contact recruitment.
void operationSalvageConvertShot(Object *lotus,Object *soldier)
{
    Player *owner=lotus->getControllingPlayer();
    soldier->getAI()->aiIdle(CMD_FROM_SCRIPT);
    soldier->setTeam(owner->getDefaultTeam());
    soldier->getAI()->aiIdle(CMD_FROM_SCRIPT);
    salvageRecruitSeekGarrison(soldier,true);
    owner->addSkillPoints(25);
}

static void operationSalvageRecruitTick()
{
    if(!operationSalvageOpeningEnabled())return;
    const UnsignedInt frame=TheGameLogic->getFrame();
    // Local scratch only: rebuilt from synchronized objects every tick, including
    // after checkpoint restore. Never scan the world separately for each body.
    std::vector<Object *> recruiters;
    for(Object *actor=TheGameLogic->getFirstObject();actor;actor=actor->getNextObject())
    {
        if(!actor->getName().startsWithNoCase("salvage_hero_lotus") ||
           frame<actor->getSalvageRecruitReadyFrame())continue;
        AIUpdateInterface *ai=actor->getAI();
        if(!ai || ai->isMoving() || ai->getCurrentStateID()!=AI_ENTER)continue;
        if(operationSalvageCanRecruit(actor,ai->getGoalObject()))
            recruiters.push_back(actor);
    }
    for(Object *target=TheGameLogic->getFirstObject();target;target=target->getNextObject())
    {
        if(!operationSalvageTranquilized(target))continue;
        const UnsignedInt deadline=target->getDisabledUntil(DISABLED_PARALYZED);
        if(recruiters.empty() && !deadline)continue;
        Object *lotus=nullptr;
        for(Object *actor:recruiters)
        {
            AIUpdateInterface *ai=actor->getAI();
            if(!ai || ai->isMoving() || ai->getCurrentStateID()!=AI_ENTER ||
               ai->getGoalObject()!=target || frame<actor->getSalvageRecruitReadyFrame() ||
               !operationSalvageCanRecruit(actor,target))continue;
            const Real dx=actor->getPosition()->x-target->getPosition()->x;
            const Real dy=actor->getPosition()->y-target->getPosition()->y;
            if(dx*dx+dy*dy<12.0f*12.0f && (!lotus || actor->getID()<lotus->getID()))
                lotus=actor;
        }
        if(!lotus)
        {
            if(deadline)target->clearDisabled(DISABLED_PARALYZED);
            continue;
        }
        if(StealthUpdate *stealth=lotus->getStealth())stealth->markAsDetected(2*LOGICFRAMES_PER_SECOND);
        if(!deadline)
        {
            // Never extend the incapacitation window.
            if(target->getDisabledUntil(DISABLED_EMP)>frame+2*LOGICFRAMES_PER_SECOND)
                target->setDisabledUntil(DISABLED_PARALYZED,frame+2*LOGICFRAMES_PER_SECOND+1);
            continue;
        }
        if(deadline-1>frame || target->getDisabledUntil(DISABLED_EMP)<=frame)continue;
        Player *owner=lotus->getControllingPlayer();
        // Clear the marker first: EMP expiration must restore the original
        // army only when recruitment has NOT completed.
        target->clearDisabled(DISABLED_SCRIPT_DISABLED);
        target->clearDisabled(DISABLED_PARALYZED);
        target->clearDisabled(DISABLED_EMP);
        target->setTeam(owner->getDefaultTeam());
        target->getAI()->aiIdle(CMD_FROM_SCRIPT);
        salvageRecruitSeekGarrison(target,true);
        lotus->setSalvageRecruitReadyFrame(frame+2*LOGICFRAMES_PER_SECOND);
        lotus->getAI()->aiIdle(CMD_FROM_SCRIPT);
        owner->addSkillPoints(25);
    }
}


// Neutral salvage is a boarding opportunity, not a combat target. Derive this
// from authoritative gameplay state, so it ends as soon as a crew retakes it.
bool operationSalvageProtectedTarget(const Object *target)
{
    if(!target || !operationSalvageOpeningEnabled() ||
       target->getControllingPlayer()!=ThePlayerList->getNeutralPlayer())
        return false;
    if(target->isKindOf(KINDOF_VEHICLE) && !target->isKindOf(KINDOF_AIRCRAFT) &&
       target->isDisabledByType(DISABLED_UNMANNED) && target->getContain() &&
       target->getContain()->getContainCount()==0)
        return true;
    return operationSalvageTranquilized(target);
}

static void operationSalvageAlertEnemies(const Coord3D &position, const Player *commander)
{
	// The equipment reclamation creates a local noise event, not a global
	// reveal. Only existing mobile enemies within hearing range react.
	const Real hearingRangeSquared = 450.0f * 450.0f;
	for (Object *enemy = TheGameLogic->getFirstObject(); enemy; enemy = enemy->getNextObject())
	{
		const Player *owner = enemy->getControllingPlayer();
		if (!owner || owner->getPlayerType() != PLAYER_COMPUTER || enemy->isEffectivelyDead() ||
			enemy->isDestroyed() || enemy->isContained() || enemy->isDisabled() ||
			enemy->isKindOf(KINDOF_IMMOBILE) || operationSalvageTranquilized(enemy) ||
			enemy->getName().startsWithNoCase("salvage_guard_sniper_") ||
			!(enemy->isKindOf(KINDOF_INFANTRY) || enemy->isKindOf(KINDOF_VEHICLE)) ||
			commander->getRelationship(enemy->getTeam()) != ENEMIES)
			continue;
		const Real dx = enemy->getPosition()->x - position.x;
		const Real dy = enemy->getPosition()->y - position.y;
		AIUpdateInterface *ai = enemy->getAI();
		// Idle defenders and patrols are drawn to the sound; do not redirect
		// defenders that are already fighting elsewhere.
		if (ai && !salvageRecoveryActive(enemy) && dx*dx + dy*dy <= hearingRangeSquared &&
			(ai->isIdle() || (std::strncmp(enemy->getName().str(), "salvage_scout_", 14) == 0 && ai->isMoving())))
			ai->aiAttackMoveToPosition(&position, NO_MAX_SHOTS_LIMIT, CMD_FROM_SCRIPT);
	}
}

// Lotus's successful ground-vehicle hack ejects its implicit driver, without
// damaging the vehicle. The driver's serialized object name keeps the original
// vehicle, hacker, controller and return deadline in the authoritative state.
bool operationSalvageEjectHackedDriver(Object *lotus,Object *vehicle)
{
    if(!operationSalvageOpeningEnabled() || !lotus || !vehicle ||
       !operationSalvageParticipant(lotus->getControllingPlayer()) ||
       lotus->getName().compareNoCase("salvage_hero_lotus")!=0 ||
       lotus->getRelationship(vehicle)!=ENEMIES ||
       !vehicle->isKindOf(KINDOF_VEHICLE) || vehicle->isKindOf(KINDOF_AIRCRAFT) ||
       vehicle->isEffectivelyDead() || vehicle->isDestroyed() || vehicle->isContained() ||
       vehicle->isDisabledByType(DISABLED_UNMANNED) || !vehicle->getAI() || !vehicle->getContain())
        return false;
    Player *owner=vehicle->getControllingPlayer();
    if(!owner || owner->getPlayerType()!=PLAYER_COMPUTER)
        return false;

    const UnsignedInt attackFrames=5*LOGICFRAMES_PER_SECOND;
    const Coord3D center=*vehicle->getPosition();
    Coord3D exit=center;
    const Coord3D *hacker=lotus->getPosition();
    const Real dx=hacker->x-center.x,dy=hacker->y-center.y;
    const Real length=(Real)Sqrt(dx*dx+dy*dy);
    const Real distance=vehicle->getGeometryInfo().getBoundingCircleRadius()+18.0f;
    exit.x+=length>0.1f ? dx*distance/length : distance;
    exit.y+=length>0.1f ? dy*distance/length : 0.0f;
    AsciiString name;
    name.format("salvage_hack_driver_%u_%u_%u_%u",(unsigned)vehicle->getID(),
        (unsigned)lotus->getID(),(unsigned)owner->getPlayerIndex(),
        (unsigned)(TheGameLogic->getFrame()+attackFrames));
    // The enemy's native vehicles have an implicit driver separate from passengers.
    // Spawn a real enemy infantryman adjacent to the vehicle before stripping ownership.
    Object *driver=salvagePreviewSpawn(salvageEnemyArmy(owner).infantry,name.str(),owner,exit,lotus);
    if(!driver)
        return false; // No legal exit: retain the normal temporary vehicle disable.
    if(!driver->getAI())
    {
        TheGameLogic->destroyObject(driver);
        return false;
    }
    // Eject any carried troops as well, so a Humvee really is empty when boarded.
    vehicle->getAI()->aiIdle(CMD_FROM_SCRIPT);
    vehicle->getContain()->removeAllContained(TRUE);
    vehicle->clearDisabled(DISABLED_HACKED);
    vehicle->setDisabled(DISABLED_UNMANNED);
    TheGameLogic->deselectObject(vehicle,PLAYERMASK_ALL,TRUE);
    vehicle->setTeam(ThePlayerList->getNeutralPlayer()->getDefaultTeam());
    if(vehicle->getPhysics())
        vehicle->getPhysics()->resetDynamicPhysics();

    if(StealthUpdate *stealth=lotus->getStealth())
        stealth->markAsDetected(attackFrames);
    driver->getAI()->aiAttackObject(lotus,NO_MAX_SHOTS_LIMIT,CMD_FROM_SCRIPT);
    return true;
}

static void operationSalvageHackedDriverTick()
{
    const UnsignedInt frame=TheGameLogic->getFrame();
    if(!operationSalvageOpeningEnabled() || frame%10!=0)
        return;
    for(Object *driver=TheGameLogic->getFirstObject(),*next=nullptr;driver;driver=next)
    {
        next=driver->getNextObject();
        if(!driver->getName().startsWithNoCase("salvage_hack_driver_") ||
           !driver->isKindOf(KINDOF_INFANTRY) || driver->isEffectivelyDead() || driver->isDestroyed())
            continue;
        unsigned vehicleID,lotusID,ownerIndex,returnAt;
        if(std::sscanf(driver->getName().str(),"salvage_hack_driver_%u_%u_%u_%u",
                       &vehicleID,&lotusID,&ownerIndex,&returnAt)!=4)
            continue;
        // A temporarily neutral recruit may still return to his seat if
        // recruitment is cancelled. Preserve the original driver metadata.
        if(operationSalvageTranquilized(driver))continue;
        Player *owner=driver->getControllingPlayer();
        // Recruited/captured drivers are real friendly infantry, not returning crew.
        if(!owner || owner->getPlayerType()!=PLAYER_COMPUTER ||
           (unsigned)owner->getPlayerIndex()!=ownerIndex)
        {
            driver->setName(AsciiString::TheEmptyString);
            continue;
        }
        AIUpdateInterface *ai=driver->getAI();
        Object *vehicle=TheGameLogic->findObjectByID((ObjectID)vehicleID);
        if(!ai || !vehicle || vehicle->isEffectivelyDead() || vehicle->isDestroyed() ||
           vehicle->getControllingPlayer()!=ThePlayerList->getNeutralPlayer() ||
           !vehicle->isDisabledByType(DISABLED_UNMANNED) ||
           !vehicle->getContain() || vehicle->getContain()->getContainCount()!=0)
        {
            // No vacant vehicle to reclaim. Surviving crew revert to normal combat AI.
            driver->setName(AsciiString::TheEmptyString);
            if(ai && !ai->isAttacking())ai->aiIdle(CMD_FROM_SCRIPT);
            continue;
        }
        if(driver->isContained() || driver->isDisabled() || operationSalvageTranquilized(driver))
            continue;
        Object *lotus=TheGameLogic->findObjectByID((ObjectID)lotusID);
        if(frame<returnAt && lotus && !lotus->isEffectivelyDead() && !lotus->isDestroyed() &&
           !lotus->isContained() && !lotus->isDisabledByType(DISABLED_SCRIPT_DISABLED) &&
           driver->getRelationship(lotus)==ENEMIES)
        {
            if(ai->getGoalObject()!=lotus || !ai->isAttacking())
                ai->aiAttackObject(lotus,NO_MAX_SHOTS_LIMIT,CMD_FROM_SCRIPT);
            continue;
        }
        // After the retaliation window, walk back to the original vehicle.
        // Reclaim only at boarding distance, never at a distance or from an owner.
        const Coord3D *center=vehicle->getPosition();
        const Coord3D *pos=driver->getPosition();
        const Real dx=pos->x-center->x,dy=pos->y-center->y;
        const Real d2=dx*dx+dy*dy;
        const Real radius=vehicle->getGeometryInfo().getBoundingCircleRadius()+18.0f;
        if(d2<=radius*radius)
        {
            vehicle->setTeam(driver->getTeam());
            vehicle->clearDisabled(DISABLED_UNMANNED);
            vehicle->clearDisabled(DISABLED_HACKED);
            vehicle->getAI()->aiIdle(CMD_FROM_SCRIPT);
            TheGameLogic->destroyObject(driver); // Back in the implicit pilot seat; not a kill.
            continue;
        }
        if(ai->isAttacking() || ai->getGoalObject() || !ai->isMoving())
        {
            const Real length=(Real)Sqrt(d2);
            Coord3D destination=*center;
            destination.x+=dx*(radius-5.0f)/length;
            destination.y+=dy*(radius-5.0f)/length;
            destination.z=TheTerrainLogic->getGroundHeight(destination.x,destination.y);
            ai->aiMoveToPosition(&destination,CMD_FROM_SCRIPT);
        }
    }
}

static void operationSalvageCaptureTick()
{
	if (!operationSalvageOpeningEnabled() || TheGameLogic->getFrame() % 15 != 0)
		return;

	const UnsignedInt frame = TheGameLogic->getFrame();
	for (Object *target = TheGameLogic->getFirstObject(); target; target = target->getNextObject())
	{
		// Neutral tech buildings and vehicles whose crews have been removed.
		if (!operationSalvageCaptureTarget(target))
			continue;
		const bool building=target->isKindOf(KINDOF_STRUCTURE);
		const Real radius=operationSalvageCaptureRadius(target);
		const Real captureRadiusSquared=radius*radius;
        // The station's perimeter must be cleared, not just its doorway.
        const bool radar=target->getName().compareNoCase("salvage_radar_station")==0;
        const Real contestedRadiusSquared=radar ? (std::max)(captureRadiusSquared,190.0f*190.0f) : captureRadiusSquared;
		Object *best = nullptr;
		Real bestDistance = captureRadiusSquared;
		const Coord3D position = *target->getPosition();
		for (Object *hero = TheGameLogic->getFirstObject(); hero; hero = hero->getNextObject())
		{
			Player *commander = hero->getControllingPlayer();
			if (!hero->isKindOf(KINDOF_HERO) || hero->isEffectivelyDead() ||
				hero->isDestroyed() || hero->isContained() || hero->isDisabledByType(DISABLED_SCRIPT_DISABLED) ||
				!operationSalvageParticipant(commander) || !commander->isPlayerActive() ||
				target->getShroudedStatus(commander->getPlayerIndex()) != OBJECTSHROUD_CLEAR)
				continue;
			AIUpdateInterface *ai = hero->getAI();
			if (!ai || ai->getCurrentStateID() != AI_ENTER || ai->getGoalObject() != target || ai->isMoving())
				continue;
			const Real dx = hero->getPosition()->x - position.x;
			const Real dy = hero->getPosition()->y - position.y;
			const Real distance = dx*dx + dy*dy;
			// A hero working on noisy equipment is temporarily detectable.
			// Use the existing serialized detection expiry; no permanent
			// uncloaking and no bypass of the enemy's fog of war.
			if (distance < captureRadiusSquared && hero->getStealth())
				hero->getStealth()->markAsDetected(2*LOGICFRAMES_PER_SECOND);
			if (distance < bestDistance ||
				(distance == bestDistance && best && hero->getID() < best->getID()))
			{
				bestDistance = distance;
				best = hero;
			}
		}
		const UnsignedInt deadline = target->getDisabledUntil(DISABLED_SCRIPT_DISABLED);
		if (!best)
		{
			if (deadline)
				target->clearDisabled(DISABLED_SCRIPT_DISABLED);
			continue;
		}
		if (best)
		{
			Player *commander = best->getControllingPlayer();
			bool contested = false;
			for (Object *enemy = TheGameLogic->getFirstObject(); enemy; enemy = enemy->getNextObject())
			{
				if (enemy->isEffectivelyDead() || enemy->isDestroyed() || enemy->isContained() ||
					!(enemy->isKindOf(KINDOF_INFANTRY) || enemy->isKindOf(KINDOF_VEHICLE)) ||
					commander->getRelationship(enemy->getTeam()) != ENEMIES)
					continue;
				const Real dx = enemy->getPosition()->x - position.x;
				const Real dy = enemy->getPosition()->y - position.y;
				if (dx*dx + dy*dy < contestedRadiusSquared)
				{
					contested = true;
					break;
				}
			}
			if (contested)
			{
				if (deadline)
					target->clearDisabled(DISABLED_SCRIPT_DISABLED);
				continue;
			}
			if (!deadline)
			{
				// The +1 keeps the serialized deadline alive until the final tick.
				target->setDisabledUntil(DISABLED_SCRIPT_DISABLED, frame + (building?10:20)*LOGICFRAMES_PER_SECOND + 1);
				operationSalvageAlertEnemies(position, commander);
				continue;
			}
			if (deadline - 1 <= frame)
			{
				// End each participating capture order before changing owner,
				// so nobody accidentally boards the newly claimed transport.
				for (Object *hero = TheGameLogic->getFirstObject(); hero; hero = hero->getNextObject())
				{
					AIUpdateInterface *ai = hero->getAI();
					if (hero->isKindOf(KINDOF_HERO) && ai && ai->getCurrentStateID() == AI_ENTER &&
						ai->getGoalObject() == target)
						ai->aiIdle(CMD_FROM_SCRIPT);
				}
				target->clearDisabled(DISABLED_SCRIPT_DISABLED);
				target->setTeam(commander->getDefaultTeam());
                commander->addSkillPoints(50);
				if (target->isDisabledByType(DISABLED_UNMANNED))
					target->clearDisabled(DISABLED_UNMANNED);
				target->setCaptured(true);
				commander->getDefaultTeam()->setActive();
			}
			else
			{
				// Match the native building-capture feedback: house-color
				// flash and ticking audio, faster towards completion.
				const UnsignedInt remaining = deadline - 1 - frame;
				const UnsignedInt interval = remaining <= 2*LOGICFRAMES_PER_SECOND ? 15 : 30;
				const Player *local = ThePlayerList->getLocalPlayer();
				if (remaining % interval == 0 && local && target->getDrawable() &&
					target->getShroudedStatus(local->getPlayerIndex()) == OBJECTSHROUD_CLEAR)
				{
					RGBColor color;
					color.setFromInt(commander->getPlayerColor());
					target->getDrawable()->saturateRGB(color, TheGlobalData->m_selectionFlashSaturationFactor);
					target->getDrawable()->flashAsSelected(&color);
					AudioEventRTS tick = TheAudio->getMiscAudio()->m_defectorTimerTickSound;
					tick.setObjectID(target->getID());
					TheAudio->addAudioEvent(&tick);
				}
			}
		}
	}
}

bool operationSalvageHeroDowned(const Object *hero)
{
	// Keep incapacitated objects alive and available for rescue, but make
	// every weapon/attack-state consumer treat them as finished targets.
	return hero && hero->isKindOf(KINDOF_HERO) &&
		hero->isDisabledByType(DISABLED_SCRIPT_DISABLED) &&
		operationSalvageOpeningEnabled() &&
		operationSalvageParticipant(hero->getControllingPlayer());
}

bool operationSalvageCanRevive(const Object *actor, const Object *target)
{
	if (!actor || actor == target || !operationSalvageHeroDowned(target) ||
		target->isEffectivelyDead() || target->isDestroyed() || target->isContained() ||
		!actor->isKindOf(KINDOF_HERO) || actor->isDisabled() ||
		actor->isEffectivelyDead() || actor->isDestroyed() || actor->isContained())
		return false;
	const Player *owner = actor->getControllingPlayer();
	return operationSalvageParticipant(owner) && owner->isPlayerActive() &&
		(owner == target->getControllingPlayer() || owner->getRelationship(target->getTeam()) == ALLIES);
}

// Remember the active interaction before body damage can knock the actor
// down or cause its native AI to abandon the goal.
ObjectID operationSalvageDamagedActionTarget(Object *actor)
{
    if(!actor || !actor->isKindOf(KINDOF_HERO) ||
       !operationSalvageOpeningEnabled() || !operationSalvageParticipant(actor->getControllingPlayer()))
        return INVALID_ID;
    AIUpdateInterface *ai=actor->getAI();
    if(!ai || ai->getCurrentStateID()!=AI_ENTER)return INVALID_ID;
    Object *goal=ai->getGoalObject();
    if(goal && ((operationSalvageCaptureTarget(goal) && goal->getDisabledUntil(DISABLED_SCRIPT_DISABLED)) ||
        ((operationSalvageHeroDowned(goal) || operationSalvageTranquilized(goal)) && goal->getDisabledUntil(DISABLED_PARALYZED))))
        return goal->getID();
    return INVALID_ID;
}

void operationSalvageCancelDamagedAction(ObjectID targetID)
{
    Object *target=TheGameLogic->findObjectByID(targetID);
    if(!target)return;
    if(operationSalvageHeroDowned(target) || operationSalvageTranquilized(target))target->clearDisabled(DISABLED_PARALYZED);
    else if(operationSalvageCaptureTarget(target))target->clearDisabled(DISABLED_SCRIPT_DISABLED);
    else return;
    // A shared timer must not silently resume via another pending helper.
    // All actors working on this target must explicitly issue the order again.
    for(Object *hero=TheGameLogic->getFirstObject();hero;hero=hero->getNextObject())
    {
        AIUpdateInterface *ai=hero->getAI();
        if(hero->isKindOf(KINDOF_HERO) && operationSalvageParticipant(hero->getControllingPlayer()) &&
           ai && ai->getCurrentStateID()==AI_ENTER && ai->getGoalObject()==target)
            ai->aiIdle(CMD_FROM_SCRIPT);
    }
}

static void operationSalvageDownedVisual(Object *hero)
{
	// DYING is a render condition only: never invoke a real death state,
	// SlowDeath, object removal, or a corpse timer for a rescuable hero.
	Drawable *draw = hero->getDrawable();
	if (draw)
		draw->replaceModelConditionFlags(MAKE_MODELCONDITION_MASK(MODELCONDITION_DYING), FALSE);
	if (draw && draw->getTerrainDecalType() != TERRAIN_DECAL_HORDE)
	{
		draw->setTerrainDecal(TERRAIN_DECAL_HORDE);
		draw->setTerrainDecalSize(24.0f, 24.0f);
		draw->setTerrainDecalFadeTarget(1.0f, 0.1f);
	}
}

extern void operationSalvageExtractionRope(Object *,const Coord3D &);
static void operationSalvageExtractionTick()
{
    if(!operationSalvageOpeningEnabled())return;
    const UnsignedInt now=TheGameLogic->getFrame();
    for(auto &m:salvageExtraction)
    {
        if(m.aircraft==INVALID_ID)continue;
        Object *air=TheGameLogic->findObjectByID(m.aircraft),*down=TheGameLogic->findObjectByID(m.target),*base=TheGameLogic->findObjectByID(m.base);
        auto finish=[&](bool rescue)
        {
            if(down && operationSalvageHeroDowned(down))
            {
                Coord3D pos=*down->getPosition();
                if(rescue && base)
                {
                    Coord3D desired=*base->getPosition();
                    desired.x+=base->getGeometryInfo().getBoundingCircleRadius()+22;
                    if(!salvagePreviewFindSpot(desired,down->getTemplate(),down->getControllingPlayer(),pos,base))rescue=false;
                }
                pos.z=TheTerrainLogic->getGroundHeight(pos.x,pos.y);down->setPosition(&pos);
                down->clearModelConditionState(MODELCONDITION_RAPPELLING);
                if(rescue)
                {
                    down->clearDisabled(DISABLED_PARALYZED);down->clearDisabled(DISABLED_SCRIPT_DISABLED);
                    down->clearStatus(MAKE_OBJECT_STATUS_MASK(OBJECT_STATUS_UNSELECTABLE));down->clearModelConditionState(MODELCONDITION_DYING);
                    if(Drawable *draw=down->getDrawable())draw->setTerrainDecalFadeTarget(0.0f,-0.1f);
                    BodyModuleInterface *body=down->getBodyModule();body->setIndestructible(FALSE);
                    down->attemptHealing(body->getMaxHealth()*0.5f-body->getHealth(),air);
                }
                else operationSalvageDownedVisual(down);
            }
            if(air && !air->isEffectivelyDead() && !air->isDestroyed())TheGameLogic->destroyObject(air);
            const UnsignedInt ready=m.ready;m=SalvageExtraction{};m.ready=ready;
        };
        if(!air || air->isEffectivelyDead() || air->isDestroyed() || !down || !operationSalvageHeroDowned(down) ||
           !base || base->isEffectivelyDead() || base->isDestroyed() ||
           (base->getControllingPlayer()!=air->getControllingPlayer() && air->getControllingPlayer()->getRelationship(base->getTeam())!=ALLIES))
        {finish(false);continue;}
        AIUpdateInterface *ai=air->getAI();if(!ai){finish(false);continue;}
        const Coord3D &ap=*air->getPosition();
        if(m.phase==0)
        {
            if(now>=m.deadline){finish(false);continue;}
            if(salvageRoadDistance(ap,*down->getPosition())<=35.0f*35.0f)
            {
                ai->aiIdle(CMD_FROM_SCRIPT);air->setDisabled(DISABLED_HELD);
                m.pickup=*down->getPosition();m.phase=1;m.deadline=now+3*LOGICFRAMES_PER_SECOND;
                operationSalvageExtractionRope(air,m.pickup);
                down->clearModelConditionState(MODELCONDITION_DYING);down->setModelConditionState(MODELCONDITION_RAPPELLING);
            }
            else if(now%30==0 && !ai->isMoving())ai->aiMoveToPosition(down->getPosition(),CMD_FROM_SCRIPT);
        }
        else if(m.phase==1)
        {
            const Real f=1.0f-Real(m.deadline>now?m.deadline-now:0)/Real(3*LOGICFRAMES_PER_SECOND);
            Coord3D pos=m.pickup;pos.x+=(ap.x-pos.x)*f;pos.y+=(ap.y-pos.y)*f;pos.z+=(ap.z-8.0f-pos.z)*f;down->setPosition(&pos);
            if(now>=m.deadline){m.phase=2;m.deadline=now+90*LOGICFRAMES_PER_SECOND;air->clearDisabled(DISABLED_HELD);ai->aiMoveToPosition(base->getPosition(),CMD_FROM_SCRIPT);}
        }
        else
        {
            Coord3D pos=ap;pos.z-=8.0f;down->setPosition(&pos);
            if(salvageRoadDistance(ap,*base->getPosition())<=50.0f*50.0f){finish(true);continue;}
            if(now>=m.deadline){finish(false);continue;}
            if(now%30==0 && !ai->isMoving())ai->aiMoveToPosition(base->getPosition(),CMD_FROM_SCRIPT);
        }
    }
}

static void operationSalvageReviveTick()
{
	if (!operationSalvageOpeningEnabled())
		return;
	const UnsignedInt frame = TheGameLogic->getFrame();
	for (Object *down = TheGameLogic->getFirstObject(); down; down = down->getNextObject())
	{
		Player *owner = down->getControllingPlayer();
		if (!down->isKindOf(KINDOF_HERO) || salvageExtractionReserved(down) || !operationSalvageParticipant(owner) ||
			!down->isDisabledByType(DISABLED_SCRIPT_DISABLED) ||
			down->isEffectivelyDead() || down->isDestroyed() || down->isContained())
			continue;
		operationSalvageDownedVisual(down);
		Object *helper = nullptr;
		for (Object *hero = TheGameLogic->getFirstObject(); hero; hero = hero->getNextObject())
		{
			if (hero == down || !hero->isKindOf(KINDOF_HERO) ||
				!operationSalvageParticipant(hero->getControllingPlayer()) ||
				hero->isEffectivelyDead() || hero->isDestroyed() || hero->isContained() ||
				hero->isDisabled() || (hero->getControllingPlayer() != owner && owner->getRelationship(hero->getTeam()) != ALLIES))
				continue;
			AIUpdateInterface *ai = hero->getAI();
			if (!ai || ai->isMoving() || ai->getCurrentStateID() != AI_ENTER || ai->getGoalObject() != down)
				continue;
            // Hostile hits cancel the order at the actual damage event,
            // not through a timestamp that can automatically restart it.
			const Real dx = hero->getPosition()->x - down->getPosition()->x;
			const Real dy = hero->getPosition()->y - down->getPosition()->y;
			if (dx*dx + dy*dy <= 40.0f*40.0f && (!helper || hero->getID() < helper->getID()))
				helper = hero;
		}
		// Reuse a serialized disable deadline on the already disabled hero.
		// Deadline is one frame beyond completion, so the stock expiration
		// handler cannot clear it before the revive tick sees it.
		const UnsignedInt deadline = down->getDisabledUntil(DISABLED_PARALYZED);
		if (!helper)
		{
			if (deadline)
				down->clearDisabled(DISABLED_PARALYZED);
			continue;
		}
        // Reviving does not reveal either hero. Native detection and damage
        // interruption remain active; do not grant immunity or force a cloak.
		if (!deadline)
		{
			down->setDisabledUntil(DISABLED_PARALYZED, frame + 10*LOGICFRAMES_PER_SECOND + 1);
			continue;
		}
		if (deadline - 1 <= frame)
		{
			down->clearDisabled(DISABLED_PARALYZED);
			down->clearDisabled(DISABLED_SCRIPT_DISABLED);
			down->clearStatus(MAKE_OBJECT_STATUS_MASK(OBJECT_STATUS_UNSELECTABLE));
			down->clearModelConditionState(MODELCONDITION_DYING);
			if (Drawable *draw = down->getDrawable())
				draw->setTerrainDecalFadeTarget(0.0f, -0.1f);
			BodyModuleInterface *body = down->getBodyModule();
			body->setIndestructible(FALSE);
			down->attemptHealing(body->getMaxHealth()*0.5f - body->getHealth(), helper);
            helper->getControllingPlayer()->addSkillPoints(25);
			for (Object *hero = TheGameLogic->getFirstObject(); hero; hero = hero->getNextObject())
			{
				AIUpdateInterface *ai = hero->getAI();
				if (ai && ai->getCurrentStateID() == AI_ENTER && ai->getGoalObject() == down)
					ai->aiIdle(CMD_FROM_SCRIPT);
			}
		}
	}
}

static bool operationSalvageCanBandage(const Object *hero, UnsignedInt frame)
{
	if (!hero || !hero->isKindOf(KINDOF_HERO) ||
		!operationSalvageParticipant(hero->getControllingPlayer()) ||
		!hero->getControllingPlayer()->isPlayerActive() ||
		hero->isEffectivelyDead() || hero->isDestroyed() || hero->isContained() || hero->isDisabled())
		return false;
	const AIUpdateInterface *ai = hero->getAI();
	if (!ai || ai->isMoving() || (ai->isAttacking() && ai->getCurrentVictim()))
		return false;
	const BodyModuleInterface *body = hero->getBodyModule();
	if (!body)
		return false;
	const UnsignedInt *damage = body->getLastDamageTimestamp();
	const DamageInfo *last = body->getLastDamageInfo();
	// Stock healing can update the legacy last-damage timestamp. Ignore
	// healing events themselves rather than interrupting the next bandage.
	if (damage && *damage <= frame && frame - *damage < 3*LOGICFRAMES_PER_SECOND &&
		(!last || last->in.m_damageType != DAMAGE_HEALING))
		return false;
	return true;
}

extern bool operationSalvageSkillUnlocked(const Object *,Int);
static bool operationSalvageCanRepairContainer(const Object *hero)
{
    if(!hero || !hero->isKindOf(KINDOF_HERO) || !operationSalvageSkillUnlocked(hero,0) ||
       !operationSalvageParticipant(hero->getControllingPlayer()) ||
       !hero->getControllingPlayer()->isPlayerActive() || operationSalvageHeroDowned(hero) ||
       hero->isDestroyed() || hero->isEffectivelyDead() || !hero->isContained())
        return false;
    const Object *vehicle=hero->getContainedBy();
    return vehicle && (vehicle->isKindOf(KINDOF_VEHICLE) || vehicle->isKindOf(KINDOF_STRUCTURE)) &&
           vehicle->getContain() && !vehicle->isDestroyed() && !vehicle->isEffectivelyDead() &&
           hero->getRelationship(vehicle)==ALLIES;
}

static void operationSalvageHealingTick()
{
	if (!operationSalvageOpeningEnabled() || TheGameLogic->getFrame() % LOGICFRAMES_PER_SECOND != 0)
		return;

	const UnsignedInt frame = TheGameLogic->getFrame();
	for (Object *hero = TheGameLogic->getFirstObject(); hero; hero = hero->getNextObject())
	{
        // Any living allied hero inside can repair the vehicle or building, even in combat.
        // Choose the lowest-ID eligible occupant so multiple heroes never stack
        // the repair rate or depend on iteration order.
        if (operationSalvageCanRepairContainer(hero))
        {
            Object *vehicle=hero->getContainedBy();
            const ContainedItemsList *items=vehicle->getContain()->getContainedItemsList();
            bool first=true;
            if(items)
                for(const Object *other:*items)
                    if(other && other->getID()<hero->getID() &&
                       other->getContainedBy()==vehicle && operationSalvageCanRepairContainer(other))
                    {first=false;break;}
            if(first)
            {
                const BodyModuleInterface *body=vehicle->getBodyModule();
                if(body && body->getHealth()>0.0f)
                {
                    const Real missing=body->getMaxHealth()-body->getHealth();
                    const Real rate = vehicle->isKindOf(KINDOF_STRUCTURE) ? 0.01f : 0.05f;
                    const Real amount = body->getMaxHealth() * rate;
                    if(missing>0.0f)
                        vehicle->attemptHealing(amount<missing ? amount : missing,hero);
                }
            }
        }
		// Lotus regenerates when genuinely concealed, including while moving.
		// Detection or incapacitation immediately prevents the next heal.
		if (hero->getName().compareNoCase("salvage_hero_lotus")==0 && operationSalvageSkillUnlocked(hero,9) &&
			hero->isKindOf(KINDOF_HERO) && operationSalvageParticipant(hero->getControllingPlayer()) &&
			hero->getControllingPlayer()->isPlayerActive() && !hero->isDestroyed() &&
			!hero->isEffectivelyDead() && !hero->isContained() && !hero->isDisabled() &&
			hero->testStatus(OBJECT_STATUS_STEALTHED) && !hero->testStatus(OBJECT_STATUS_DETECTED))
		{
			const BodyModuleInterface *body=hero->getBodyModule();
			if(body && body->getHealth()>0.0f)
			{
				const Real missing=body->getMaxHealth()-body->getHealth();
				const Real amount=body->getMaxHealth()*0.05f;
				if(missing>0.0f)
				{
					hero->attemptHealing(amount<missing ? amount : missing,hero);
					continue; // Do not stack the passive rate with a nearby bandage.
				}
			}
		}
		if (!operationSalvageCanBandage(hero, frame))
			continue;
		const BodyModuleInterface *body = hero->getBodyModule();
		const Real missing = body->getMaxHealth() - body->getHealth();
		if (missing <= 0.0f)
			continue;

		const Player *owner = hero->getControllingPlayer();
		Object *helper = nullptr;
		for (Object *ally = TheGameLogic->getFirstObject(); ally; ally = ally->getNextObject())
		{
			if (ally == hero || !operationSalvageCanBandage(ally, frame))
				continue;
			const Player *allyOwner = ally->getControllingPlayer();
			if (allyOwner != owner && (owner->getRelationship(ally->getTeam()) != ALLIES ||
				allyOwner->getRelationship(hero->getTeam()) != ALLIES))
				continue;
			const Real dx = ally->getPosition()->x - hero->getPosition()->x;
			const Real dy = ally->getPosition()->y - hero->getPosition()->y;
			if (dx*dx + dy*dy <= 40.0f*40.0f && (!helper || ally->getID() < helper->getID()))
				helper = ally;
		}
		if (helper)
		{
			// One nearby helper is enough. A third hero cannot stack the rate.
			const Real amount = body->getMaxHealth()*0.05f;
			hero->attemptHealing(amount < missing ? amount : missing, helper);
		}
	}
}

static bool operationSalvageQueueUnit(Object *factory, const char *name)
{
	if (!factory || !name || factory->isDisabled() ||
		factory->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))
		return false;
	ProductionUpdateInterface *production = factory->getProductionUpdateInterface();
	const ThingTemplate *plan = TheThingFactory->findTemplate(AsciiString(name));
	if (!production || !plan || production->getProductionCount() != 0 ||
		TheBuildAssistant->canMakeUnit(factory, plan) != CANMAKE_OK ||
		production->canQueueCreateUnit(plan) != CANMAKE_OK)
		return false;
	return production->queueCreateUnit(plan, production->requestUniqueUnitID());
}

static void operationSalvageBuildTrace(const char *plan,const char *site,const char *result,
		Int canMake,const Int *rejected,Int failedBuild)
{
	if(!operationSalvageCampaignPreview() || !std::getenv("GENERALS_SALVAGE_OBSERVE_AI")) return;
	AsciiString path=TheGlobalData->getPath_UserData();
	path.concat("salvage-build-trace.tsv");
	if(FILE *f=fopen(path.str(),"a"))
	{
		fseek(f,0,SEEK_END);
		if(ftell(f)==0) fprintf(f,"frame\tplan\tsite\tresult\tcan_make\tterrain\tflatness\toverlap\tpath\tshroud\tsupplies\tother\tbuild_failed\n");
		fprintf(f,"%u\t%s\t%s\t%s\t%d",TheGameLogic->getFrame(),plan,site,result,canMake);
		for(Int i=1;i<=7;++i)fprintf(f,"\t%d",rejected?rejected[i]:0);
		fprintf(f,"\t%d\n",failedBuild);
		fclose(f);
	}
}
// A new expansion must have native terrain and path clearance. Never spawn a
// structure or teleport a builder; buildObjectNow performs paid construction.
static bool salvageExpansionLegal(Object *dozer, Player *owner, const ThingTemplate *plan, Coord3D &pos,Real angle=0.0f)
{
    Region3D extent;TheTerrainLogic->getExtent(&extent);
    const Real margin=plan->getTemplateGeometryInfo().getBoundingCircleRadius()+15.0f;
    if(pos.x<extent.lo.x+margin || pos.y<extent.lo.y+margin ||
       pos.x>extent.hi.x-margin || pos.y>extent.hi.y-margin ||
       TheTerrainLogic->isUnderwater(pos.x,pos.y))return false;
    pos.z=TheTerrainLogic->getGroundHeight(pos.x,pos.y);
    const LegalBuildCode legal=TheBuildAssistant->isLocationLegalToBuild(&pos,plan,angle,
        BuildAssistant::TERRAIN_RESTRICTIONS|BuildAssistant::NO_OBJECT_OVERLAP|BuildAssistant::CLEAR_PATH,dozer,owner);
    if(TheTerrainVisual)TheTerrainVisual->removeAllBibs();
    if(legal!=LBC_OK)return false;
    // The native CLEAR_PATH check already uses this same pathfinder in retail-compatible builds.
    // Other pathfinders use a separate UI approximation, so retain the simulation check there.
#if RTS_GENERALS && RETAIL_COMPATIBLE_PATHFINDING
    return true;
#else
    return TheAI->pathfinder()->clientSafeQuickDoesPathExist(dozer->getAI()->getLocomotorSet(),dozer->getPosition(),&pos);
#endif
}

static void salvageExpansionTrace(Int index,const SalvageExpansionSite &site,const char *action)
{
    AsciiString path=TheGlobalData->getPath_UserData();path.concat("salvage-expansion-trace.tsv");
    if(FILE *f=fopen(path.str(),"a"))
    {
        fseek(f,0,SEEK_END);
        if(ftell(f)==0)fprintf(f,"frame\tsite\tstage\taction\tbuilder\tx\ty\tdock\tdock_x\tdock_y\tangle\n");
        Object *dock=TheGameLogic->findObjectByID(site.dock);
        fprintf(f,"%u\t%d\t%d\t%s\t%u\t%.1f\t%.1f\t%u\t%.1f\t%.1f\t%.4f\n",TheGameLogic->getFrame(),index,site.stage,action,
                (unsigned)site.builder,(double)site.center.x,(double)site.center.y,(unsigned)site.dock,
                dock?(double)dock->getPosition()->x:-1.0,dock?(double)dock->getPosition()->y:-1.0,(double)site.angle);
        fclose(f);
    }
}

static AsciiString salvageExpansionBuildingName(Int index,Int stage)
{
    AsciiString name;name.format("salvage_enemy_forward_dynamic_%d_%d",index,stage);return name;
}

static bool salvageExpansionObjectAlive(const Object *obj,const Player *owner)
{
    return obj && obj->getControllingPlayer()==owner && !obj->isEffectivelyDead() && !obj->isDestroyed();
}

static Int salvageExpansionLiveStructures(Int index,const Player *owner)
{
    Int count=0;
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
        if(salvageExpansionObjectAlive(o,owner) && o->isKindOf(KINDOF_STRUCTURE) &&
           !o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))
            for(Int stage=0;stage<5;++stage)
                if(o->getName().compareNoCase(salvageExpansionBuildingName(index,stage))==0){++count;break;}
    return count;
}

static bool salvageExpansionReadyBuilder(Object *o,const Player *owner,bool requireIdle=true)
{
    if(!salvageExpansionObjectAlive(o,owner) || o->isDisabled() ||
       !salvageArmyBuilder(o,owner) ||
       o->getName().startsWithNoCase("salvage_scout_dozer_") || !o->getAI())return false;
    auto *tasks=o->getAI()->getDozerAIInterface();
    if(!tasks || tasks->isAnyTaskPending())return false;
    if(!requireIdle || o->getAI()->isIdle())return true;
    // Dedicated GLA construction workers can be in their native supply
    // state. Construction orders switch that state back to builder mode.
    auto *supply=o->getAI()->getSupplyTruckAIInterface();
    return !salvageEnemyArmy(owner).power && supply && supply->isCurrentlyFerryingSupplies();
}

// Stock AI-style resource selection: populated supply warehouses, no nearby
// own center and no second builder claiming the same warehouse.
static const char *salvageExpansionType(const Player *owner,Int stage)
{
    const auto &army=salvageEnemyArmy(owner);
    const char *types[]={army.supply,army.power,army.barracks,army.defense,army.factory};
    return stage>=0 && stage<5?types[stage]:nullptr;
}
static SupplyWarehouseDockUpdate *salvageSupplyDock(Object *o)
{
    if(!o || o->isDestroyed() || o->isEffectivelyDead() || !o->isKindOf(KINDOF_STRUCTURE) ||
       !o->isKindOf(KINDOF_SUPPLY_SOURCE) || o->getTemplate()->getName().startsWithNoCase("SupplyPile"))return nullptr;
    return static_cast<SupplyWarehouseDockUpdate*>(o->findUpdateModule(NAMEKEY("SupplyWarehouseDockUpdate")));
}
static bool salvageDockClaimed(Object *dock,Player *owner)
{
    const Real close=dock->getGeometryInfo().getBoundingCircleRadius()+230.0f;
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
        if(salvageExpansionObjectAlive(o,owner) &&
           salvageArmyMatches(o->getTemplate()->getName(),salvageEnemyArmy(owner).supply) &&
           salvageRoadDistance(*dock->getPosition(),*o->getPosition())<close*close)return true;
    for(const auto &site:salvageExpansionSites)
        if(site.dock==dock->getID() &&
           (site.stage>=0 || TheGameLogic->getFrame()<site.deadline))return true;
    return false;
}
static bool salvagePlotFits( const Coord3D &p,Int stage,const Coord3D *plots,
    const ThingTemplate *const *plans)
{
    const Real radius=plans[stage]->getTemplateGeometryInfo().getBoundingCircleRadius();
    for(Int i=0;i<stage;++i)
    {
        if(!plans[i])continue; // GLA has no power plant.
        const Real clear=radius+plans[i]->getTemplateGeometryInfo().getBoundingCircleRadius()+22.0f;
        if(salvageRoadDistance(p,plots[i])<clear*clear)return false;
    }
    return true;
}
// Plan all five footprints before committing to the dock. The plots occupy
// a compact rotated grid on ONE side of the warehouse, with building lanes.
// Never fall back to unrelated open ground or a disconnected road corridor.
// Ring offsets retain the previous search order: center, then each square
// perimeter in x/y order. Indexing avoids replaying the preceding rings.
static void salvageRingOffset(Int cursor,Int &x,Int &y)
{
    if(!cursor){x=y=0;return;}
    Int ring=1;
    while(cursor>=(2*ring+1)*(2*ring+1))++ring;
    Int index=cursor-(2*ring-1)*(2*ring-1);
    if(index<2*ring+1){x=-ring;y=index-ring;return;}
    index-=2*ring+1;
    if(index<2*(2*ring-1))
    {x=-ring+1+index/2;y=index%2?ring:-ring;return;}
    index-=2*(2*ring-1);x=ring;y=index-ring;
}

static void salvageNextExpansionSupply(SalvageExpansionSearch &search)
{++search.supplyCursor;search.stage=0;search.plotCursor=0;}
static void salvageNextExpansionDock(SalvageExpansionSearch &search)
{++search.dockCursor;search.supplyCursor=0;search.stage=0;search.plotCursor=0;}

static bool salvageQueueExpansionSearch(Object *hq,Object *dozer,Player *owner)
{
    struct Candidate{Object *dock;Real distance;};
    std::vector<Candidate> candidates;
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
    {
        auto *warehouse=salvageSupplyDock(o);
        if(!warehouse || warehouse->getBoxesStored()<=0 || owner->getRelationship(o->getTeam())==ENEMIES ||
           salvageDockClaimed(o,owner))continue;
        candidates.push_back({o,salvageRoadDistance(*dozer->getPosition(),*o->getPosition())});
    }
    std::sort(candidates.begin(),candidates.end(),[](const Candidate &a,const Candidate &b){
        return a.distance!=b.distance?a.distance<b.distance:a.dock->getID()<b.dock->getID();});
    if(candidates.empty())return false;
    SalvageExpansionSearch search={};
    search.builder=dozer->getID();search.origin=*dozer->getPosition();
    for(const auto &candidate:candidates)search.docks.push_back(candidate.dock->getID());
    salvageExpansionSearches.push_back(search);
    return true;
}

enum SalvageSearchResult { SALVAGE_SEARCH_PENDING, SALVAGE_SEARCH_FOUND, SALVAGE_SEARCH_EXHAUSTED };

// Spend at most the fixed candidate budget, independent of wall-clock time.
// All five footprints are revalidated together before claiming the dock.
static SalvageSearchResult salvageStepExpansionSearch(SalvageExpansionSearch &search,Object *dozer,
    Player *owner,Int &budget,SalvageExpansionSite &site,bool funded)
{
    const ThingTemplate *plans[5]={};
    for(Int i=0;i<5;++i)
    {
        const char *type=salvageExpansionType(owner,i);
        if(!type)continue;
        plans[i]=TheThingFactory->findTemplate(type);
        if(!plans[i])return SALVAGE_SEARCH_EXHAUSTED;
    }
    ObjectID checkedDock=INVALID_ID;
    Coord3D anchor={};
    Real angle=0,maxCenter=0,maxPlot=0,minCenter=0;
    Int radii=0,turns[4]={};
    while(budget>0 && (size_t)search.dockCursor<search.docks.size())
    {
        const ObjectID dockID=search.docks[search.dockCursor];
        if(dockID!=checkedDock)
        {
            Object *dock=TheGameLogic->findObjectByID(dockID);
            auto *warehouse=salvageSupplyDock(dock);
            if(!warehouse || warehouse->getBoxesStored()<=0 || owner->getRelationship(dock->getTeam())==ENEMIES ||
                salvageDockClaimed(dock,owner))
            {--budget;salvageNextExpansionDock(search);continue;}
            checkedDock=dockID;anchor=*dock->getPosition();
            angle=salvageRoadAlignedAngle(anchor,dock->getOrientation());
            const Real dockRadius=dock->getGeometryInfo().getBoundingCircleRadius();
            const Real supplyRadius=plans[0]->getTemplateGeometryInfo().getBoundingCircleRadius();
            minCenter=(std::max)(115.0f,dockRadius+supplyRadius+28.0f);
            maxCenter=dockRadius+230.0f;maxPlot=dockRadius+425.0f;
            radii=0;for(Real r=minCenter;r<=maxCenter;r+=35.0f)++radii;
            struct Direction{Int turn;Real distance;};Direction dirs[4];
            for(Int i=0;i<4;++i)
            {
                const Coord3D p=salvageAlignedOffset(anchor,minCenter,0,angle+i*1.5707963268f);
                dirs[i]={i,salvageRoadDistance(search.origin,p)};
            }
            std::sort(dirs,dirs+4,[](const Direction &a,const Direction &b){
                return a.distance!=b.distance?a.distance<b.distance:a.turn<b.turn;});
            for(Int i=0;i<4;++i)turns[i]=dirs[i].turn;
        }
        if(!radii || search.supplyCursor>=4*radii*5)
        {--budget;salvageNextExpansionDock(search);continue;}
        const Int dirIndex=search.supplyCursor/(radii*5);
        const Int radial=(search.supplyCursor/5)%radii;
        const Int lateral=search.supplyCursor%5;
        const Real facing=angle+turns[dirIndex]*1.5707963268f;
        if(search.stage==5)
        {
            if(!funded)return SALVAGE_SEARCH_PENDING;
            --budget;
            // Only the supply center is essential. Follow-up structures are
            // checked again at construction time and may use alternate plots.
            if(!salvageExpansionLegal(dozer,owner,plans[0],search.plots[0],facing))
            {salvageNextExpansionSupply(search);continue;}
            site.center=search.plots[0];site.target=search.plots[0];
            site.dock=dockID;site.angle=facing;
            for(Int i=0;i<5;++i)site.plots[i]=search.plots[i];
            return SALVAGE_SEARCH_FOUND;
        }
        --budget;
        if(!search.stage)
        {
            const Int side=lateral==0?0:(lateral%2?1:-1)*((lateral+1)/2);
            Coord3D p=salvageAlignedOffset(anchor,minCenter+35.0f*radial,side*40.0f,facing);
            if(salvageRoadDistance(anchor,p)>maxCenter*maxCenter ||
               !salvageExpansionLegal(dozer,owner,plans[0],p,facing))
            {salvageNextExpansionSupply(search);continue;}
            search.plots[0]=p;search.stage=1;search.plotCursor=0;
            continue;
        }
        static const Real preferred[5][2]={{0,0},{145,0},{70,-155},{-25,150},{235,150}};
        const Int stage=search.stage;
        if(!plans[stage])
        {search.plots[stage]=search.plots[0];++search.stage;search.plotCursor=0;continue;}
        const Coord3D origin=salvageAlignedOffset(search.plots[0],preferred[stage][0],preferred[stage][1],facing);
        if(search.plotCursor>=81)
        {
            // Keep the preferred location for later native placement. A tight
            // warehouse does not need a complete five-building grid to be useful.
            search.plots[stage]=origin;++search.stage;search.plotCursor=0;continue;
        }
        Int x,y;salvageRingOffset(search.plotCursor++,x,y);
        Coord3D p=salvageAlignedOffset(origin,x*30.0f,y*30.0f,facing);
        if(salvageRoadDistance(p,anchor)>maxPlot*maxPlot ||
           salvageRoadDistance(p,search.plots[0])>335.0f*335.0f ||
           !salvagePlotFits(p,stage,search.plots,plans) ||
           !salvageExpansionLegal(dozer,owner,plans[stage],p,facing))continue;
        search.plots[stage]=p;++search.stage;search.plotCursor=0;
    }
    return (size_t)search.dockCursor>=search.docks.size()?SALVAGE_SEARCH_EXHAUSTED:SALVAGE_SEARCH_PENDING;
}
static bool salvageFindExpansionBuilding(Object *dozer,Player *owner,const ThingTemplate *plan,
    const SalvageExpansionSite &site,Coord3D &result,const Coord3D *avoid=nullptr)
{
    Object *dock=TheGameLogic->findObjectByID(site.dock);
    if(!salvageSupplyDock(dock))return false;
    const Real maxDock=dock->getGeometryInfo().getBoundingCircleRadius()+(site.stage==0?230.0f:425.0f);
    // Use the planned grid. A fresh obstruction can shift a footprint by
    // a few grid cells, but it must remain in the same dock's base.
    for(Int ring=0;ring<=3;++ring)
        for(Int x=-ring;x<=ring;++x)
            for(Int y=-ring;y<=ring;++y)
            {
                if(ring && x!=-ring && x!=ring && y!=-ring && y!=ring)continue;
                Coord3D p=salvageAlignedOffset(site.plots[site.stage],x*25.0f,y*25.0f,site.angle);
                if(salvageRoadDistance(p,*dock->getPosition())>maxDock*maxDock ||
                   salvageRoadDistance(p,site.center)>335.0f*335.0f)continue;
                if(avoid && salvageRoadDistance(p,*avoid)<50.0f*50.0f)continue;
                if(salvageExpansionLegal(dozer,owner,plan,p,site.angle)){result=p;return true;}
            }
    return false;
}
static bool salvageExpansionAssigned(ObjectID id)
{
    for(const auto &site:salvageExpansionSites)if(site.stage>=0 && site.stage<5 && site.builder==id)return true;
    for(const auto &search:salvageExpansionSearches)if(search.builder==id)return true;
    return salvageEconomyJob.kind && salvageEconomyJob.builder==id;
}
static void salvageExpansionFailureTrace(Int index, const SalvageExpansionSite &site,
    const Object *builder, const char *reason)
{
    AsciiString path = TheGlobalData->getPath_UserData();
    path.concat("salvage-expansion-failures.tsv");
    if (FILE *file = fopen(path.str(), "a"))
    {
        fseek(file, 0, SEEK_END);
        if (ftell(file) == 0)
            fprintf(file, "frame\tsite\tstage\treason\tdock\tbuilder\tbuilder_x\tbuilder_y\ttarget_x\ttarget_y\tdeadline\n");
        const Coord3D *pos = builder ? builder->getPosition() : nullptr;
        fprintf(file, "%u\t%d\t%d\t%s\t%u\t%u\t%.1f\t%.1f\t%.1f\t%.1f\t%u\n",
            TheGameLogic->getFrame(), index, site.stage, reason, (unsigned)site.dock, (unsigned)site.builder,
            pos ? (double)pos->x : -1.0, pos ? (double)pos->y : -1.0,
            (double)site.target.x, (double)site.target.y, site.deadline);
        fclose(file);
    }
}

static void operationSalvageAdvanceExpansion(Int working,Player *owner)
{
    const UnsignedInt frame=TheGameLogic->getFrame();
    SalvageExpansionSite &site=salvageExpansionSites[working];
    Object *builder=TheGameLogic->findObjectByID(site.builder);
    auto abandon = [&](const char *reason) {
        salvageExpansionTrace(working,site,"abandoned");
        salvageExpansionFailureTrace(working, site, builder, reason);
        salvageClearRecovery(builder);
        if(salvageExpansionObjectAlive(builder,owner) && builder->getAI())
            builder->getAI()->aiIdle(CMD_FROM_AI);
        site.stage=-1;site.builder=INVALID_ID;site.deadline=frame+120*LOGICFRAMES_PER_SECOND;
    };
    if (!salvageSupplyDock(TheGameLogic->findObjectByID(site.dock)))
    {abandon("dock_unavailable");return;}
    if (!salvageExpansionObjectAlive(builder, owner))
    {abandon("builder_unavailable");return;}
    if (!builder->getAI() || !builder->getAI()->getDozerAIInterface())
    {abandon("builder_missing_construction_ai");return;}
    if (frame >= site.deadline)
    {
        const char *reason = site.foundation != INVALID_ID ? "construction_timeout" :
            builder->isDisabled() ? "builder_disabled_timeout" :
            builder->getAI()->getDozerAIInterface()->isAnyTaskPending() ? "builder_task_timeout" :
            !site.targetChosen ? "plot_unavailable_timeout" :
            salvageRoadDistance(*builder->getPosition(), site.target) > 130.0f * 130.0f ?
                "travel_timeout" : "construction_start_timeout";
        abandon(reason);
        return;
    }
    if(builder->isDisabled())return;
    if(site.foundation!=INVALID_ID)
    {
        Object *built=TheGameLogic->findObjectByID(site.foundation);
        if(!salvageExpansionObjectAlive(built,owner)){abandon("foundation_lost");return;}
        if(built->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))return;
        salvageExpansionTrace(working,site,"structure_complete");
        ++site.stage;site.foundation=INVALID_ID;site.targetChosen=FALSE;
        site.deadline=frame+70*LOGICFRAMES_PER_SECOND;
        if(site.stage==5)
        {
            salvageExpansionTrace(working,site,"base_established");
            site.builder=INVALID_ID;
            return;
        }
    }
    auto *ai=builder->getAI();
    if(ai->getDozerAIInterface()->isAnyTaskPending())return;
    const char *type=salvageExpansionType(owner,site.stage);
    if(!type)
    {
        ++site.stage;site.targetChosen=FALSE;site.deadline=frame+70*LOGICFRAMES_PER_SECOND;
        if(site.stage==5){salvageExpansionTrace(working,site,"base_established");site.builder=INVALID_ID;}
        return;
    }
    const ThingTemplate *plan=TheThingFactory->findTemplate(type);
    if(!plan || TheBuildAssistant->canMakeUnit(builder,plan)!=CANMAKE_OK)return;
    if(!site.targetChosen)
    {
        if(!salvageFindExpansionBuilding(builder,owner,plan,site,site.target))
        {
            if (frame % (10 * LOGICFRAMES_PER_SECOND) == 0)
                salvageExpansionFailureTrace(working, site, builder, "no_legal_plot");
            // Keep a functional supply outpost even if a secondary building
            // cannot fit there. Continue with the next native construction.
            if(site.stage>0)
            {
                salvageExpansionTrace(working,site,"secondary_plot_unavailable");
                ++site.stage;site.deadline=frame+70*LOGICFRAMES_PER_SECOND;
                if(site.stage==5)
                {salvageExpansionTrace(working,site,"base_established");site.builder=INVALID_ID;}
            }
            return;
        }
        site.targetChosen=TRUE;salvageClearRecovery(builder);
    }
    if(salvageRoadDistance(*builder->getPosition(),site.target)>130.0f*130.0f || salvageRecoveryActive(builder))
    {
        if(salvageRecoveryAttempts(builder)>=3 && !salvageRecoveryActive(builder))
        {
            Coord3D alternate;
            if(salvageFindExpansionBuilding(builder,owner,plan,site,alternate,&site.target))
            {
                site.target=alternate;salvageClearRecovery(builder);
                ai->aiIdle(CMD_FROM_AI);
                salvageExpansionTrace(working,site,"alternate_plot");
            }
            else salvageClearRecovery(builder); // retry the plot search only after another three stalls
        }
        if(salvageRecoverTravel(builder,&site.target))return;
        if(salvageRoadDistance(*builder->getPosition(),site.target)>130.0f*130.0f)
        {
            if(ai->isIdle())
            {
                ai->aiMoveToPosition(&site.target,CMD_FROM_AI);
                salvageExpansionTrace(working,site,"dozer_seeking_site");
            }
            return;
        }
    }
    salvageClearRecovery(builder);
    Coord3D pos=site.target;
    if(!salvageExpansionLegal(builder,owner,plan,pos,site.angle))
    {
        if (frame % (10 * LOGICFRAMES_PER_SECOND) == 0)
            salvageExpansionFailureTrace(working, site, builder, "plot_failed_recheck");
        site.targetChosen=FALSE;
        return;
    }
    if(Object *built=TheBuildAssistant->buildObjectNow(builder,plan,&pos,site.angle,owner))
    {
        built->setName(salvageExpansionBuildingName(working,site.stage));
        site.foundation=built->getID();site.deadline=frame+80*LOGICFRAMES_PER_SECOND;
        salvageExpansionTrace(working,site,"native_construction");
    }
    else
    {
        if (frame % (10 * LOGICFRAMES_PER_SECOND) == 0)
            salvageExpansionFailureTrace(working, site, builder, "native_build_rejected");
        site.targetChosen=FALSE;
    }
    return;
}

// A shared per-frame budget prevents multiple spare dozers from multiplying
// the cost of placement. Once selected, their actual construction is parallel.
static void operationSalvageExpansionSearchTick()
{
    if(salvageExpansionSearches.empty())return;
    const UnsignedInt frame=TheGameLogic->getFrame();
    Int budget=16;
    while(budget>0 && !salvageExpansionSearches.empty())
    {
        auto &search=salvageExpansionSearches.front();
        Object *builder=TheGameLogic->findObjectByID(search.builder);
        Player *owner=builder?builder->getControllingPlayer():nullptr;
        Int active=0;
        for(const auto &site:salvageExpansionSites)if(site.stage>=0 && site.stage<5)++active;
        if(!owner || owner->getPlayerType()!=PLAYER_COMPUTER || !owner->isPlayerActive() ||
            !salvageExpansionReadyBuilder(builder,owner,false))
        {salvageExpansionSearches.erase(salvageExpansionSearches.begin());--budget;continue;}
        SalvageExpansionSite site={};
        const bool funded=owner->getMoney()->countMoney()>=(UnsignedInt)(3500*(active+1)+salvageEconomyReserve);
        if(search.stage==5 && !funded)
        {
            // Avoid repeated per-frame geometry checks while saving. Recheck
            // warehouse ownership/resources on the ordinary planning tick.
            if(frame%60!=0)return;
            Object *dock=(size_t)search.dockCursor<search.docks.size()?TheGameLogic->findObjectByID(search.docks[search.dockCursor]):nullptr;
            auto *warehouse=salvageSupplyDock(dock);
            if(warehouse && warehouse->getBoxesStored()>0 &&
                owner->getRelationship(dock->getTeam())!=ENEMIES && !salvageDockClaimed(dock,owner))return;
            salvageNextExpansionDock(search);
        }
        const auto result=salvageStepExpansionSearch(search,builder,owner,budget,site,funded);
        if(result==SALVAGE_SEARCH_PENDING)return;
        salvageExpansionSearches.erase(salvageExpansionSearches.begin());
        if(result==SALVAGE_SEARCH_EXHAUSTED)
        {salvageExpansionNextAttempt=frame+10*LOGICFRAMES_PER_SECOND;continue;}
        salvageClearRecovery(builder);builder->getAI()->aiIdle(CMD_FROM_AI);
        site.builder=builder->getID();site.foundation=INVALID_ID;site.stage=0;
        // Plan for an effective 20 world units/sec, below the stock dozer's
        // top speed, plus time to turn, detour, and begin construction.
        const Real travelDistance = Sqrt(salvageRoadDistance(*builder->getPosition(), site.target));
        const UnsignedInt travelSeconds = (std::max)(90u,
            static_cast<UnsignedInt>(std::ceil(travelDistance / 20.0f)) + 20u);
        site.deadline = frame + travelSeconds * LOGICFRAMES_PER_SECOND;
        site.targetChosen = TRUE;
        salvageExpansionSites.push_back(site);
        const Int working=(Int)salvageExpansionSites.size()-1;
        salvageExpansionTrace(working,salvageExpansionSites[working],"site_selected");
        if (std::getenv("GENERALS_SALVAGE_OBSERVE_AI"))
        {
            AsciiString path = TheGlobalData->getPath_UserData();
            path.concat("salvage-expansion-dispatch.tsv");
            if (FILE *file = fopen(path.str(), "a"))
            {
                fseek(file, 0, SEEK_END);
                if (ftell(file) == 0)
                    fprintf(file, "frame\tsite\tbuilder\tdock\tx\ty\tdistance\ttravel_seconds\tdeadline\n");
                fprintf(file, "%u\t%d\t%u\t%u\t%.1f\t%.1f\t%.1f\t%u\t%u\n",
                    frame, working, (unsigned)site.builder, (unsigned)site.dock,
                    (double)site.target.x, (double)site.target.y, (double)travelDistance,
                    travelSeconds, site.deadline);
                fclose(file);
            }
        }
        operationSalvageAdvanceExpansion(working,owner);
        return;
    }
}

static Int operationSalvageExpansionTick(Object *hq,Player *owner,bool economyReady)
{
    const UnsignedInt frame=TheGameLogic->getFrame();
    Int active=0;
    for(Int i=0;i<(Int)salvageExpansionSites.size();++i)
    {
        if(salvageExpansionSites[i].stage==5 && !salvageExpansionLiveStructures(i,owner))
        {
            salvageExpansionSites[i].stage=-1;
            salvageExpansionSites[i].deadline=frame+120*LOGICFRAMES_PER_SECOND;
        }
        if(salvageExpansionSites[i].stage<0 || salvageExpansionSites[i].stage>=5)continue;
        operationSalvageAdvanceExpansion(i,owner);
        if(salvageExpansionSites[i].stage>=0 && salvageExpansionSites[i].stage<5)++active;
    }
    const Int pending=(Int)salvageExpansionSearches.size();
    if(!economyReady)
    {salvageExpansionSearches.clear();return active;}
    if(frame<40*LOGICFRAMES_PER_SECOND || frame<salvageExpansionNextAttempt)return active;
    // Survey before the budget is available; a proven site creates the
    // reserve. Avoid starting an unlimited queue when the treasury is low.
    if(pending && owner->getMoney()->countMoney()<(UnsignedInt)(3500*(active+pending+1)+salvageEconomyReserve))return active;
    // With one main-base constructor reserved, all spare dozers can seek
    // distinct plots simultaneously. No established-base or attempt cap.
    std::vector<Object*> available;
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
        if(salvageExpansionReadyBuilder(o,owner,false) && !salvageExpansionAssigned(o->getID()))available.push_back(o);
    std::sort(available.begin(),available.end(),[&](const Object *a,const Object *b){
        const Real da=salvageRoadDistance(*a->getPosition(),*hq->getPosition()),db=salvageRoadDistance(*b->getPosition(),*hq->getPosition());
        return da!=db?da>db:a->getID()<b->getID();
    });
    // While the main dozer is assigned to an economy project, the
    // remaining spare dozers need not reserve a second main constructor.
    const size_t reserved=salvageEconomyJob.kind?0:1;
    for(size_t i=0;i+reserved<available.size() &&
        (salvageExpansionSearches.empty() ||
         owner->getMoney()->countMoney()>=(UnsignedInt)(3500*(active+salvageExpansionSearches.size()+1)+salvageEconomyReserve));++i)
    {
        if(!salvageQueueExpansionSearch(hq,available[i],owner))
        {salvageExpansionNextAttempt=frame+10*LOGICFRAMES_PER_SECOND;break;}
    }
    return active;
}

static void salvageEconomyTrace(const char *action,Object *object,Player *owner)
{
    AsciiString path=TheGlobalData->getPath_UserData();path.concat("salvage-economy-trace.tsv");
    if(FILE *out=fopen(path.str(),"a"))
    {
        fseek(out,0,SEEK_END);
        if(ftell(out)==0)fprintf(out,"frame\taction\tobject\tcash\n");
        fprintf(out,"%u\t%s\t%u\t%u\n",TheGameLogic->getFrame(),action,
            object?(unsigned)object->getID():0,owner->getMoney()->countMoney());
        fclose(out);
    }
}
static bool salvageOilTarget(Object *target,Player *owner)
{
    return target && !target->isDestroyed() && !target->isEffectivelyDead() &&
        target->getTemplate()->getName().compareNoCase("TechOilDerrick")==0 &&
        target->getControllingPlayer()==ThePlayerList->getNeutralPlayer() &&
        owner->getRelationship(target->getTeam())!=ALLIES;
}
static bool salvageOilOrder(Object *ranger,Object *oil)
{
    auto *power=ranger->findSpecialPowerModuleInterface(SPECIAL_INFANTRY_CAPTURE_BUILDING);
    if(!power || !ranger->getAI())return false;
    const auto *plan=power->getSpecialPowerTemplate();
    // Check a reachable approach, then explore if shroud prevents capture.
    const Coord3D center=*oil->getPosition(),pos=*ranger->getPosition();
    const Real dx=pos.x-center.x,dy=pos.y-center.y,len=(Real)Sqrt(dx*dx+dy*dy);
    Coord3D approach=center;
    const Real radius=oil->getGeometryInfo().getBoundingCircleRadius()+24.0f;
    approach.x+=len>0.1f?dx*radius/len:radius;
    approach.y+=len>0.1f?dy*radius/len:0.0f;
    approach.z=TheTerrainLogic->getGroundHeight(approach.x,approach.y);
    if(!TheAI->pathfinder()->clientSafeQuickDoesPathExist(ranger->getAI()->getLocomotorSet(),&pos,&approach))return false;
    if(plan && TheActionManager->canDoSpecialPowerAtObject(ranger,oil,CMD_FROM_AI,plan,0))
    {
        power->doSpecialPowerAtObject(oil,0);
        return true;
    }
    if(salvageRoadDistance(pos,approach)>25.0f*25.0f)
        ranger->getAI()->aiMoveToPosition(&approach,CMD_FROM_AI);
    return true;
}
static Int salvageOilEconomy(Player *owner)
{
    const auto &army=salvageEnemyArmy(owner);
    std::vector<Object*> oils,rangers;
    const UnsignedInt frame=TheGameLogic->getFrame();
    Object *barracks=nullptr;
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
    {
        if(salvageOilTarget(o,owner))oils.push_back(o);
        if(!salvageExpansionObjectAlive(o,owner) || o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))continue;
        if(o->getTemplate()->getName().compareNoCase(army.barracks)==0 && o->getProductionUpdateInterface())
        {
            if(!barracks || o->getProductionUpdateInterface()->getProductionCount()<barracks->getProductionUpdateInterface()->getProductionCount())
                barracks=o;
        }
        if(o->getTemplate()->getName().compareNoCase(army.infantry)==0 && o->getAI() && !o->isContained() && !o->isDisabled())
            rangers.push_back(o);
    }
    const UpgradeTemplate *upgrade=TheUpgradeCenter->findUpgrade("Upgrade_InfantryCaptureBuilding");
    if(!upgrade)return 0;
    if(!oils.empty() && !owner->hasUpgradeComplete(upgrade))
    {
        if(owner->hasUpgradeInProduction(upgrade))return 0;
        if(!barracks)return 0;
        auto *pu=barracks->getProductionUpdateInterface();
        if(pu->canQueueUpgrade(upgrade)==CANMAKE_OK && pu->queueUpgrade(upgrade))
        {salvageEconomyTrace("capture_upgrade",barracks,owner);return 0;}
        return upgrade->calcCostToBuild(owner);
    }
    // A named ranger holds a genuine capture assignment until completion,
    // danger, death or timeout. Do not steal permanent base guards.
    std::vector<ObjectID> assigned;
    for(Object *ranger:rangers)
    {
        unsigned targetID,deadline;
        if(std::sscanf(ranger->getName().str(),"salvage_oil_capture_%u_%u",&targetID,&deadline)!=2)continue;
        Object *oil=TheGameLogic->findObjectByID((ObjectID)targetID);
        if(!salvageOilTarget(oil,owner) || frame>=deadline)
        {
            if(oil && oil->getControllingPlayer()==owner)salvageEconomyTrace("oil_captured",oil,owner);
            ranger->setName(AsciiString::TheEmptyString);
            continue;
        }
        assigned.push_back((ObjectID)targetID);
        auto *ability=ranger->findSpecialAbilityUpdate(SPECIAL_INFANTRY_CAPTURE_BUILDING);
        if(ranger->getAI()->isIdle() && (!ability || !ability->isActive()))salvageOilOrder(ranger,oil);
    }
    if(!owner->hasUpgradeComplete(upgrade))return 0;
    for(Object *oil:oils)
    {
        if(std::find(assigned.begin(),assigned.end(),oil->getID())!=assigned.end())continue;
        std::vector<Object*> candidates;
        for(Object *ranger:rangers)
        {
            const auto &name=ranger->getName();
            if(!name.isEmpty() && !name.startsWithNoCase("salvage_scout_"))continue;
            if(ranger->getAI()->isAttacking() || ranger->getAI()->getCurrentVictim())continue;
            candidates.push_back(ranger);
        }
        std::sort(candidates.begin(),candidates.end(),[oil](const Object *a,const Object *b){
            const Real da=salvageRoadDistance(*a->getPosition(),*oil->getPosition());
            const Real db=salvageRoadDistance(*b->getPosition(),*oil->getPosition());
            return da!=db?da<db:a->getID()<b->getID();
        });
        Object *best=nullptr;
        // Bound per-tick path checks; prefer nearby troops and avoid
        // re-scanning the whole map for every ordinary combat unit.
        for(size_t i=0;i<candidates.size() && i<8;++i)
            if(salvageOilOrder(candidates[i],oil)){best=candidates[i];break;}
        if(!best)continue;
        const ObjectID id=best->getID();
        salvageRoadAgents.erase(std::remove_if(salvageRoadAgents.begin(),salvageRoadAgents.end(),
            [id](const SalvageRoadAgent &agent){return agent.id==id;}),salvageRoadAgents.end());
        AsciiString name;name.format("salvage_oil_capture_%u_%u",(unsigned)oil->getID(),
            frame+120*LOGICFRAMES_PER_SECOND);
        best->setName(name);
        salvageEconomyTrace("oil_capture_order",oil,owner);
    }
    return 0;
}

// Build actual secondary-income structures using the native dozer, normal
// prices, prerequisites, and energy. Limit the *search work*, not base size.
static void salvageEconomyStatus(Player *owner,Int active)
{
    const auto &army=salvageEnemyArmy(owner);
    if(TheGameLogic->getFrame()%(30*LOGICFRAMES_PER_SECOND))return;
    Int zones=0,oil=0,centers=0,collectors=0;
    AsciiString path=TheGlobalData->getPath_UserData();path.concat("salvage-economy-status.tsv");
    FILE *out=fopen(path.str(),"a");
    if(!out)return;
    fseek(out,0,SEEK_END);
    if(ftell(out)==0)fprintf(out,"frame\trole\tid\tx\ty\tcount\tclaimed\tcash\treserve\tpower_surplus\n");
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
    {
        if(auto *warehouse=salvageSupplyDock(o))
            fprintf(out,"%u\tdock\t%u\t%.1f\t%.1f\t%d\t%d\t%u\t%d\t%d\n",TheGameLogic->getFrame(),
                (unsigned)o->getID(),(double)o->getPosition()->x,(double)o->getPosition()->y,
                warehouse->getBoxesStored(),salvageDockClaimed(o,owner),owner->getMoney()->countMoney(),
                salvageEconomyReserve+3500*active,owner->getEnergy()->getProduction()-owner->getEnergy()->getConsumption());
        if(!salvageExpansionObjectAlive(o,owner))continue;
        const auto &type=o->getTemplate()->getName();
        if((salvageArmyMatches(type,army.income) || salvageArmyMatches(type,army.hacker)) && !o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))++zones;
        else if(type.compareNoCase("TechOilDerrick")==0)++oil;
        else if(type.compareNoCase(army.supply)==0 && !o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))++centers;
        else if(type.compareNoCase(army.collector)==0 && !salvageArmyBuilder(o,owner))++collectors;
    }
    const char *roles[]={army.hacker?"hackers":army.power?"dropzones":"blackmarkets","oil","centers","collectors"};
    Int counts[]={zones,oil,centers,collectors};
    for(Int i=0;i<4;++i)fprintf(out,"%u\t%s\t0\t0\t0\t%d\t0\t%u\t%d\t%d\n",
        TheGameLogic->getFrame(),roles[i],counts[i],owner->getMoney()->countMoney(),salvageEconomyReserve+3500*active,
        owner->getEnergy()->getProduction()-owner->getEnergy()->getConsumption());
    fclose(out);
}

static Int salvageDropZoneEconomy(Object *hq,Player *owner)
{
    const auto &army=salvageEnemyArmy(owner);
    const UnsignedInt frame=TheGameLogic->getFrame();
    auto &job=salvageEconomyJob;
    const ThingTemplate *drop=army.income?TheThingFactory->findTemplate(army.income):nullptr;
    const ThingTemplate *power=army.power?TheThingFactory->findTemplate(army.power):nullptr;
    if(!drop && !power)return 0;
    Int zones=0,centers=0,factories=0;
    bool strategy=false,powerPending=false,hasPower=false;
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
    {
        if(!salvageExpansionObjectAlive(o,owner))continue;
        const auto &type=o->getTemplate()->getName();
        const bool building=o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION);
        if(type.compareNoCase(army.tech)==0 && !building)strategy=true;
        else if(salvageArmyMatches(type,army.income))++zones;
        else if(type.compareNoCase(army.supply)==0)++centers;
        else if(type.compareNoCase(army.factory)==0)++factories;
        else if(salvageArmyMatches(type,army.power)){hasPower=true;if(building)powerPending=true;}
    }
    if(!strategy && (drop || !hasPower)){job={};return 0;}
    const Int surplus=owner->getEnergy()->getProduction()-owner->getEnergy()->getConsumption();
    // Scale secondary income with industry and outposts; surplus cash can
    // fund additional zones rather than imposing a hard building cap.
    const Int target=(std::max)(3,centers+factories);
    const bool wantDrop=drop && strategy && (zones<target || owner->getMoney()->countMoney()>18000);
    const bool wantPower=power && (surplus<0 || (wantDrop && surplus<4));
    if(!job.kind)
    {
        if(frame<job.retry || (!wantDrop && !wantPower))return 0;
        if(wantPower && powerPending)return drop?drop->calcCostToBuild(owner):0;
        Object *builder=nullptr;Real closest=1.0e20f;
        for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
            if(salvageExpansionReadyBuilder(o,owner) && !salvageExpansionAssigned(o->getID()))
            {
                const Real d=salvageRoadDistance(*o->getPosition(),*hq->getPosition());
                if(d<closest || (d==closest && builder && o->getID()<builder->getID())){builder=o;closest=d;}
            }
        if(!builder)return 0;
        job={};job.builder=builder->getID();job.kind=wantPower?1:2;
        job.origin=*hq->getPosition();job.angle=salvageRoadAlignedAngle(job.origin,hq->getOrientation());
        job.cursor=25;job.deadline=frame+120*LOGICFRAMES_PER_SECOND;
    }
    Object *builder=TheGameLogic->findObjectByID(job.builder);
    if(!salvageExpansionReadyBuilder(builder,owner,false) || frame>=job.deadline)
    {salvageClearRecovery(builder);job={};job.retry=frame+10*LOGICFRAMES_PER_SECOND;return 0;}
    const ThingTemplate *plan=job.kind==1?power:drop;
    if(!plan){job={};return 0;}
    const Int cost=plan->calcCostToBuild(owner);
    if(!job.targetChosen)
    {
        // Twenty candidate checks every two seconds; retain the cursor.
        for(Int i=0;i<20 && job.cursor<1089;++i)
        {
            Int x,y;salvageRingOffset(job.cursor++,x,y);
            Coord3D p=salvageAlignedOffset(job.origin,x*55.0f,y*55.0f,job.angle);
            if(salvageExpansionLegal(builder,owner,plan,p,job.angle))
            {job.target=p;job.targetChosen=TRUE;salvageClearRecovery(builder);break;}
        }
        if(!job.targetChosen)
        {
            if(job.cursor>=1089){job={};job.retry=frame+15*LOGICFRAMES_PER_SECOND;return 0;}
            return 0;
        }
    }
    if(owner->getMoney()->countMoney()<(UnsignedInt)cost ||
        TheBuildAssistant->canMakeUnit(builder,plan)!=CANMAKE_OK)return cost;
    auto *ai=builder->getAI();
    if(salvageRoadDistance(*builder->getPosition(),job.target)>130.0f*130.0f || salvageRecoveryActive(builder))
    {
        if(salvageRecoveryAttempts(builder)>=3 && !salvageRecoveryActive(builder))
        {
            salvageClearRecovery(builder);ai->aiIdle(CMD_FROM_AI);job.targetChosen=FALSE;return cost;
        }
        if(salvageRecoverTravel(builder,&job.target))return cost;
        if(salvageRoadDistance(*builder->getPosition(),job.target)>130.0f*130.0f)
        {
            if(ai->isIdle())ai->aiMoveToPosition(&job.target,CMD_FROM_AI);
            return cost;
        }
    }
    salvageClearRecovery(builder);
    Coord3D p=job.target;
    if(!salvageExpansionLegal(builder,owner,plan,p,job.angle))
    {job.targetChosen=FALSE;return cost;}
    if(Object *built=TheBuildAssistant->buildObjectNow(builder,plan,&p,job.angle,owner))
    {
        AsciiString name;name.format("salvage_enemy_economy_%u",(unsigned)built->getID());built->setName(name);
        salvageEconomyTrace(job.kind==1?"power_construction":army.power?"dropzone_construction":"blackmarket_construction",built,owner);
        job={};return 0;
    }
    job.targetChosen=FALSE;
    return cost;
}

static Int salvageHackerEconomy(Player *owner)
{
    const auto &army=salvageEnemyArmy(owner);
    if(!army.hacker)return 0;
    Int hackers=0,centers=0,factories=0;
    bool tech=false;
    Object *barracks=nullptr;
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
    {
        if(!salvageExpansionObjectAlive(o,owner) || o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))continue;
        const auto &type=o->getTemplate()->getName();
        if(salvageArmyMatches(type,army.hacker))
        {
            ++hackers;
            if(o->getAI() && o->getAI()->isIdle() && !o->isDisabled() && !o->isContained())
                o->getAI()->aiHackInternet(CMD_FROM_AI);
        }
        else if(salvageArmyMatches(type,army.tech))tech=true;
        else if(salvageArmyMatches(type,army.supply))++centers;
        else if(salvageArmyMatches(type,army.factory))++factories;
        else if(salvageArmyMatches(type,army.barracks) && o->getProductionUpdateInterface() &&
                !o->getProductionUpdateInterface()->getProductionCount() && !o->isDisabled())barracks=o;
    }
    if(!tech || hackers>=(std::max)(3,centers+factories))return 0;
    const ThingTemplate *plan=TheThingFactory->findTemplate(army.hacker);
    if(!plan)return 0;
    if(barracks && operationSalvageQueueUnit(barracks,army.hacker))
    {salvageEconomyTrace("hacker_production",barracks,owner);return 0;}
    return plan->calcCostToBuild(owner);
}

// Every finished production facility recruits continuously, constrained by
// native cost, production time, power and a working capital reserve for builders.
static void operationSalvageArmyProduce(Player *owner,Int active)
{
    const auto &army=salvageEnemyArmy(owner);
    Int rangers=0,missiles=0,tanks=0,humvees=0;
    for(Object *unit=TheGameLogic->getFirstObject();unit;unit=unit->getNextObject())
        if(salvageExpansionObjectAlive(unit,owner))
        {
            const AsciiString &type=unit->getTemplate()->getName();
            if(type.compareNoCase(army.infantry)==0)++rangers;
            else if(type.compareNoCase(army.rocket)==0)++missiles;
            else if(type.compareNoCase(army.tank)==0)++tanks;
            else if(salvageArmyUnitMatches(unit,army.light))++humvees;
        }
    for(Object *factory=TheGameLogic->getFirstObject();factory;factory=factory->getNextObject())
    {
        if(!salvageExpansionObjectAlive(factory,owner) || factory->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))continue;
        const AsciiString &type=factory->getTemplate()->getName();
        const char *plan=nullptr;
        if(type.compareNoCase(army.barracks)==0)
            plan=missiles*2<rangers?army.rocket:army.infantry;
        else if(type.compareNoCase(army.factory)==0)
            plan=humvees<tanks?army.light:army.tank;
        else if(type.compareNoCase(army.supply)==0)
        {
            // Native supply collectors scale with each working supply center.
            // Replace lost collectors; do not waste money on empty excess queues.
            Int collectors=0;
            for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
                if(salvageExpansionObjectAlive(o,owner) &&
                   o->getTemplate()->getName().compareNoCase(army.collector)==0 &&
                   o->getAI() && !salvageArmyBuilder(o,owner))
                {
                    auto *supplyAI=o->getAI()->getSupplyTruckAIInterface();
                    if(o->getProducerID()!=factory->getID() &&
                       (!supplyAI || supplyAI->getPreferredDockID()!=factory->getID()))continue;
                    ++collectors;
                    // GLA's worker starts in builder mode; dock it at its own
                    // stash after the native production exit finishes.
                    if(!army.power && supplyAI && o->getAI()->isIdle() &&
                       !supplyAI->isCurrentlyFerryingSupplies() && !o->isDisabled())
                        o->getAI()->aiDock(factory,CMD_FROM_PLAYER);
                }
            if(collectors<army.collectorsPerSupply)
            {
                const ThingTemplate *collector=TheThingFactory->findTemplate(army.collector);
                const Int reserve=collectors==0?0:salvageEconomyReserve+3500*active;
                if(collector && owner->getMoney()->countMoney()>=(UnsignedInt)(reserve+collector->calcCostToBuild(owner)))
                    operationSalvageQueueUnit(factory,army.collector);
            }
            continue;
        }
        bool surveyed=false;
        for(const auto &search:salvageExpansionSearches)if(search.stage==5){surveyed=true;break;}
        if(!plan)continue;
        const ThingTemplate *unitPlan=TheThingFactory->findTemplate(plan);
        if(!unitPlan)continue;
        // Pay the advertised unit cost from funds ABOVE the construction reserve.
        const Int reserve=3500*active+salvageEconomyReserve+(surveyed?3500:0);
        if(owner->getMoney()->countMoney()<(UnsignedInt)(reserve+unitPlan->calcCostToBuild(owner)) ||
            !operationSalvageQueueUnit(factory,plan))continue;
        if(type.compareNoCase(army.barracks)==0)
        {if(!strcmp(plan,army.infantry))++rangers;else ++missiles;}
        else {if(!strcmp(plan,army.light))++humvees;else ++tanks;}
        AsciiString path=TheGlobalData->getPath_UserData();path.concat("salvage-production-trace.tsv");
        if(FILE *f=fopen(path.str(),"a"))
        {
            fseek(f,0,SEEK_END);
            if(ftell(f)==0)fprintf(f,"frame\tproducer\tunit\tcash_remaining\n");
            fprintf(f,"%u\t%s\t%s\t%u\n",TheGameLogic->getFrame(),factory->getName().str(),plan,owner->getMoney()->countMoney());
            fclose(f);
        }
    }
}

static void operationSalvageEnemyBaseTick()
{
	// All decisions use synchronized objects, authored waypoints and the
	// simulation frame. Pay stock prices and use real construction/production.
	const UnsignedInt frame = TheGameLogic->getFrame();
	if (!operationSalvageOpeningEnabled() || !TheTerrainLogic || frame < 90)
		return;
    extern long long operationSalvagePerfStamp();
    extern void operationSalvagePerfRecord(int,long long);
    if(!salvageExpansionSearches.empty())
    {
        const auto stamp=operationSalvagePerfStamp();
        operationSalvageExpansionSearchTick();
        operationSalvagePerfRecord(10,stamp);
    }
    if(frame%60!=0)return;
	Object *hq = nullptr;
	for (Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject())
	{
		Player *owner = obj->getControllingPlayer();
		if (owner && owner->getPlayerType() == PLAYER_COMPUTER && owner->isPlayerActive() &&
			!obj->isEffectivelyDead() && !obj->isDestroyed() &&
			salvageArmyMatches(obj->getTemplate()->getName(),salvageEnemyArmy(owner).hq))
		{
			hq = obj;
			break;
		}
	}
	if (!hq)
	{salvageExpansionSearches.clear();salvageEconomyJob={};salvageEconomyReserve=0;return;}
	Player *owner = hq->getControllingPlayer();
    const auto &army=salvageEnemyArmy(owner);
    if(frame==120 && std::getenv("GENERALS_SALVAGE_OBSERVE_AI"))
    {
        AsciiString path=TheGlobalData->getPath_UserData();path.concat("salvage-docks.tsv");
        if(FILE *f=fopen(path.str(),"w"))
        {
            fprintf(f,"id\tname\ttype\tx\ty\tboxes\tangle\n");
            for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
                if(auto *warehouse=salvageSupplyDock(o))
                    fprintf(f,"%u\t%s\t%s\t%.1f\t%.1f\t%d\t%.4f\n",(unsigned)o->getID(),o->getName().str(),
                      o->getTemplate()->getName().str(),(double)o->getPosition()->x,(double)o->getPosition()->y,
                      warehouse->getBoxesStored(),(double)o->getOrientation());
            fclose(f);
        }
    }
	struct Plan { const char *object; const char *waypoint; };
	const Plan plans[] = {
		{army.power, "salvage_enemy_power"},
		{army.supply, "salvage_enemy_supply"},
		{army.barracks, "salvage_enemy_barracks"},
		{army.factory, "salvage_enemy_factory"},
		{army.power,"salvage_enemy_power2"},
		{army.barracks,"salvage_enemy_barracks2"},
		{army.factory,"salvage_enemy_factory2"},
		{army.defense,"salvage_enemy_defense"},
		{army.tech,"salvage_enemy_strategy"},
		{army.airfield,"salvage_enemy_airfield"},
		{army.power,"salvage_enemy_forward_power"},
		{army.barracks,"salvage_enemy_forward_barracks"},
		{army.defense,"salvage_enemy_forward_defense"}
	};
	const bool hard=operationSalvageHardPreview();
    // Read-only QA trace of actual native objects and faction-specific production.
    if(std::getenv("GENERALS_SALVAGE_TEST_ENEMY_FACTION") && frame%300==0)
    {
        AsciiString path=TheGlobalData->getPath_UserData();path.concat("salvage-faction-trace.tsv");
        if(FILE *f=fopen(path.str(),"a"))
        {
            fseek(f,0,SEEK_END);
            if(ftell(f)==0)fprintf(f,"frame\tfaction\tid\tname\ttype\tbuilding\tqueue\tstate\tproducer\tcash\n");
            for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
            {
                if(!salvageExpansionObjectAlive(o,owner) ||
                    !(o->isKindOf(KINDOF_STRUCTURE) || o->isKindOf(KINDOF_INFANTRY) || o->isKindOf(KINDOF_VEHICLE)))continue;
                auto *pu=o->getProductionUpdateInterface();
                fprintf(f,"%u\t%s\t%u\t%s\t%s\t%d\t%d\t%d\t%u\t%u\n",frame,
                    owner->getPlayerTemplate()->getName().str(),(unsigned)o->getID(),o->getName().str(),
                    o->getTemplate()->getName().str(),o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION),
                    pu?(int)pu->getProductionCount():-1,o->getAI()?(int)o->getAI()->getCurrentStateID():-1,
                    (unsigned)o->getProducerID(),owner->getMoney()->countMoney());
            }
            fclose(f);
        }
    }
    const Int planCount=hard ? 10 : 4;
	Object *buildings[sizeof(plans)/sizeof(plans[0])] = {};
	Object *dozer = nullptr;
	Int dozers = 0, rangers = 0, tanks = 0, chinooks = 0, missiles=0, humvees=0;
	bool building = false;
	for (Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject())
	{
		if (obj->getControllingPlayer() != owner || obj->isEffectivelyDead() || obj->isDestroyed())
			continue;
		const AsciiString &name = obj->getTemplate()->getName();
		for (Int i = 0; i < planCount; ++i)
			if (!buildings[i] && salvageArmyMatches(name,plans[i].object) &&
				(!hard || obj->getName().compareNoCase(plans[i].waypoint)==0))
			{buildings[i] = obj;break;}
		if (obj->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) && !obj->getName().startsWithNoCase("salvage_enemy_forward_dynamic_"))
			building = true;
		if (salvageArmyBuilder(obj,owner))
		{
			if(obj->getName().startsWithNoCase("salvage_scout_dozer_"))continue;
			++dozers;
			DozerAIInterface *tasks = obj->getAI() ? obj->getAI()->getDozerAIInterface() : nullptr;
			if (tasks && !tasks->isAnyTaskPending() && !obj->isDisabled() && (!hard || obj->getAI()->isIdle()))
				dozer = obj;
		}
		else if (name.compareNoCase(army.infantry) == 0) ++rangers;
		else if (name.compareNoCase(army.tank) == 0) ++tanks;
		else if (name.compareNoCase(army.collector) == 0) ++chinooks;
		else if (name.compareNoCase(army.rocket) == 0) ++missiles;
		else if (salvageArmyUnitMatches(obj,army.light)) ++humvees;
	}
    if(hard)
        for(Int i=0;i<planCount;++i)
            if(buildings[i])salvageBuildRetryFrame[i]=frame+(i>=10?60:30)*LOGICFRAMES_PER_SECOND;
	Int activeExpansions=0;
    if (!hard && dozers<1)operationSalvageQueueUnit(hq,army.builder);

    if(hard)
    {
        const bool economyReady=(!army.power || (buildings[0] && !buildings[0]->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))) &&
            buildings[1] && buildings[2] &&
            !buildings[1]->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) &&
            !buildings[2]->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION);
        salvageEconomyReserve=salvageOilEconomy(owner);
        salvageEconomyReserve+=salvageDropZoneEconomy(hq,owner);
        if(army.hacker)salvageEconomyReserve+=salvageHackerEconomy(owner);
        // Reach the native late-game economy prerequisite before spending
        // every supply delivery on troops. Construction itself still pays.
        if(!buildings[8])
            if(const ThingTemplate *strategy=TheThingFactory->findTemplate(army.tech))
                salvageEconomyReserve+=strategy->calcCostToBuild(owner);
        const auto expansionStamp=operationSalvagePerfStamp();
        activeExpansions=operationSalvageExpansionTick(hq,owner,economyReady);
        operationSalvagePerfRecord(11,expansionStamp);
        // A main builder plus a reserve and one builder for every project.
        if(dozers<activeExpansions+2)
        {
            const ThingTemplate *builderPlan=TheThingFactory->findTemplate(army.builder);
            if(builderPlan && !operationSalvageQueueUnit(hq,army.builder) &&
                hq->getProductionUpdateInterface() && !hq->getProductionUpdateInterface()->getProductionCount())
                salvageEconomyReserve+=builderPlan->calcCostToBuild(owner);
        }
        dozer=nullptr;Real closest=1.0e20f;
        for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
            if(!salvageExpansionAssigned(o->getID()) && salvageExpansionReadyBuilder(o,owner))
            {
                const Real d=salvageRoadDistance(*o->getPosition(),*hq->getPosition());
                if(d<closest){closest=d;dozer=o;}
            }
    }
	// Build one structure at a time, waiting for dependencies and the dozer.
	// Missing or destroyed structures are rebuilt only if we have resources.
	const auto mainBaseStamp=operationSalvagePerfStamp();
	if (dozer && !building)
	{
		// Establish the main economy first, then a forward outpost before
		// filling out the rear base. Preserve each site's identity on rebuild.
		static const Int priority[]={0,1,2,3,4,5,6,7,8,9};
		for (Int step = 0; step < planCount; ++step)
		{
			const Int i=hard?priority[step]:step;
			if (!plans[i].object || buildings[i] || (hard && frame<salvageBuildRetryFrame[i]) || (i>=10 && frame<90*LOGICFRAMES_PER_SECOND))
				continue;
			const ThingTemplate *plan = TheThingFactory->findTemplate(AsciiString(plans[i].object));
			Coord3D origin;
			const bool site=operationSalvagePoint(AsciiString(plans[i].waypoint),origin);
			const Int can=plan?(Int)TheBuildAssistant->canMakeUnit(dozer,plan):-1;
			if(!site || !plan || can!=CANMAKE_OK)
			{
				operationSalvageBuildTrace(plans[i].object,plans[i].waypoint,
					!site?"missing_site":!plan?"missing_template":"cannot_make",can,nullptr,0);
				continue;
			}
			static const Int offsets[][2] = {
				{0,0},{40,0},{-40,0},{0,40},{0,-40},{60,60},{-60,60},{60,-60},{-60,-60},
				{100,0},{-100,0},{0,100},{0,-100},{100,100},{-100,100},{100,-100},{-100,-100},
				{160,0},{-160,0},{0,160},{0,-160},{160,100},{-160,100},{160,-100},{-160,-100},
				{220,0},{-220,0},{0,220},{0,-220},{200,160},{-200,160},{200,-160},{-200,-160}
			};
			bool started=false;
			Int rejected[8]={},failedBuild=0;
			Region3D extent;TheTerrainLogic->getExtent(&extent);
			const Real margin=plan->getTemplateGeometryInfo().getBoundingCircleRadius()+10.0f;
			auto trySite=[&](Int dx,Int dy)->bool {
				const Real angle=hard?hq->getOrientation():0.0f;
                Coord3D pos=salvageAlignedOffset(origin,(Real)dx,(Real)dy,angle);
                if(pos.x<extent.lo.x+margin || pos.y<extent.lo.y+margin ||
					pos.x>extent.hi.x-margin || pos.y>extent.hi.y-margin)
				{++rejected[LBC_RESTRICTED_TERRAIN];return false;}
				pos.z=TheTerrainLogic->getGroundHeight(pos.x,pos.y);
				const LegalBuildCode legal=TheBuildAssistant->isLocationLegalToBuild(&pos,plan,angle,
					BuildAssistant::TERRAIN_RESTRICTIONS|BuildAssistant::NO_OBJECT_OVERLAP|
					BuildAssistant::CLEAR_PATH,dozer,owner);
				if(TheTerrainVisual)TheTerrainVisual->removeAllBibs();
				if(legal!=LBC_OK){if((Int)legal<8)++rejected[(Int)legal];return false;}
                // A dozer must travel to the intended site before construction.
                if(hard && salvageRoadDistance(*dozer->getPosition(),pos)>160.0f*160.0f)
                {
                    if(!TheAI->pathfinder()->clientSafeQuickDoesPathExist(dozer->getAI()->getLocomotorSet(),dozer->getPosition(),&pos))return false;
                    dozer->getAI()->aiMoveToPosition(&pos,CMD_FROM_AI);
                    return true;
                }
				if(Object *started=TheBuildAssistant->buildObjectNow(dozer,plan,&pos,angle,owner))
				{
					if(hard)started->setName(AsciiString(plans[i].waypoint));
					return true;
				}
				++failedBuild;return false;
			};
			for(const auto &offset:offsets)
				if(trySite(offset[0],offset[1])){started=true;break;}
			// Hard USA 5 has dense scenery and tight building plots. Search
			// additional nearby ground instead of giving up on a blocked site.
			if(hard && !started)
				for(Int ring=1;ring<=12 && !started;++ring)
					for(Int x=-ring;x<=ring && !started;++x)
						for(Int y=-ring;y<=ring;++y)
						{
							if(x!=-ring && x!=ring && y!=-ring && y!=ring)continue;
							if(trySite(x*40,y*40)){started=true;break;}
						}
			operationSalvageBuildTrace(plans[i].object,plans[i].waypoint,
				started?"started":"no_legal_site",can,rejected,failedBuild);
			if(started)break;
		}
	}
    operationSalvagePerfRecord(12,mainBaseStamp);
    if(hard)
    {
        operationSalvageArmyProduce(owner,activeExpansions);
        salvageEconomyStatus(owner,activeExpansions);
        return;
    }
    if(chinooks<1)operationSalvageQueueUnit(buildings[1],army.collector);
    if(frame>=45*LOGICFRAMES_PER_SECOND && rangers<14)operationSalvageQueueUnit(buildings[2],army.infantry);
    if(frame>=90*LOGICFRAMES_PER_SECOND && tanks<4)operationSalvageQueueUnit(buildings[3],army.tank);
}

static void operationSalvageEngagementTick()
{
	if (!operationSalvageOpeningEnabled() || !ThePartitionManager)
		return;

    // Same two checks per second per fighter, distributed by synchronized
    // object ID instead of re-evaluating the entire army on one frame.
    // No wall-clock budget or local scheduling enters multiplayer logic.
    const UnsignedInt phase=TheGameLogic->getFrame()%15;

	// Moving towards a report is not the same as acquiring a combat target.
	// Give actual attack orders when a hostile unit is in the fighter's own
	// vision and is detectable. Do not overwrite an ongoing attack.
	for (Object *enemy = TheGameLogic->getFirstObject(); enemy; enemy = enemy->getNextObject())
	{
        if((UnsignedInt)enemy->getID()%15!=phase)continue;
		Player *owner = enemy->getControllingPlayer();
		AIUpdateInterface *ai = enemy->getAI();
		if (!owner || owner->getPlayerType() != PLAYER_COMPUTER || !ai ||
			enemy->isEffectivelyDead() || enemy->isDestroyed() || enemy->isContained() ||
			enemy->isDisabled() || !enemy->isAbleToAttack() ||
			!(enemy->isKindOf(KINDOF_INFANTRY) || enemy->isKindOf(KINDOF_VEHICLE)))
			continue;
		        if(salvageRecoveryActive(enemy) || enemy->getName().startsWithNoCase("salvage_hack_driver_"))continue;
        if(enemy->getName().startsWithNoCase("salvage_oil_capture_"))
            if(auto *ability=enemy->findSpecialAbilityUpdate(SPECIAL_INFANTRY_CAPTURE_BUILDING))
                if(ability->isActive())continue;
		const bool sniper=enemy->getName().startsWithNoCase("salvage_guard_sniper_");
		if(sniper)
		{
			AsciiString name;name.format("salvage_guard_home_%s",enemy->getName().str()+14);
			Coord3D home;
			if(operationSalvagePoint(name,home))
			{
				const Real dx=enemy->getPosition()->x-home.x,dy=enemy->getPosition()->y-home.y;
				if(dx*dx+dy*dy>15.0f*15.0f)
				{
					if(!ai->isMoving() || ai->isAttacking())ai->aiMoveToPosition(&home,CMD_FROM_SCRIPT);
					continue;
				}
			}
			Object *victim=ai->getCurrentVictim();
			if(victim && ai->isAttacking() &&
				enemy->getAbleToAttackSpecificObject(ATTACK_NEW_TARGET,victim,CMD_FROM_AI)!=ATTACKRESULT_POSSIBLE)
				ai->aiIdle(CMD_FROM_SCRIPT);
		}
		if (ai->isAttacking() && ai->getCurrentVictim())
		{
			if (!operationSalvageHeroDowned(ai->getCurrentVictim()))
				continue;
			// A downed hero is no longer a combat target. Release the
			// stale attack before choosing a new target or returning to duty.
			ai->aiIdle(CMD_FROM_SCRIPT);
		}

		const Real sight = enemy->getVisionRange();
		if (sight <= 0.0f)
			continue;
		PartitionFilterPlayerAffiliation affiliation(owner, ALLOW_ENEMIES, true);
		PartitionFilterOnMap onMap;
		PartitionFilter *filters[] = { &affiliation, &onMap, nullptr };
		SimpleObjectIterator *iter = ThePartitionManager->iterateObjectsInRange(
			enemy->getPosition(), sight, FROM_BOUNDINGSPHERE_2D, filters, ITER_FASTEST);
		MemoryPoolObjectHolder hold(iter);
		Object *best = nullptr;
		Real bestDistance = sight*sight;
		for (Object *target = iter->first(); target; target = iter->next())
		{
			if (!operationSalvageParticipant(target->getControllingPlayer()) ||
				target->isEffectivelyDead() || target->isDestroyed() || target->isContained() ||
				!(target->isKindOf(KINDOF_STRUCTURE) || target->isKindOf(KINDOF_INFANTRY) || target->isKindOf(KINDOF_VEHICLE)) ||
				(target->isKindOf(KINDOF_HERO) && target->isDisabledByType(DISABLED_SCRIPT_DISABLED)) ||
				target->getShroudedStatus(owner->getPlayerIndex()) != OBJECTSHROUD_CLEAR ||
				(target->testStatus(OBJECT_STATUS_STEALTHED) && !target->testStatus(OBJECT_STATUS_DETECTED)))
				continue;
			const Real dx = enemy->getPosition()->x - target->getPosition()->x;
			const Real dy = enemy->getPosition()->y - target->getPosition()->y;
			Real d = dx*dx + dy*dy;
            if(target->isKindOf(KINDOF_STRUCTURE))
            {
                const Real edge=(std::max)(0.0f,(Real)Sqrt(d)-target->getGeometryInfo().getBoundingCircleRadius());
                d=edge*edge;
            }
            // Do not run the expensive native attack/weapon/path tests for
            // candidates that cannot beat the closest already-legal target.
            // Distance and stable ID tie-breaking remain unchanged.
			if (d < bestDistance || (d == bestDistance && best && target->getID() < best->getID()))
			{
                const CanAttackResult canAttack = enemy->getAbleToAttackSpecificObject(ATTACK_NEW_TARGET,target,CMD_FROM_AI);
                if(canAttack != ATTACKRESULT_POSSIBLE && (sniper || canAttack != ATTACKRESULT_POSSIBLE_AFTER_MOVING))
                    continue;
				best = target;
				bestDistance = d;
			}
		}
		if (best)
			ai->aiAttackObject(best, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
		else if (ai->isIdle() && TheTerrainLogic &&
			std::strncmp(enemy->getName().str(), "salvage_guard_", 14) == 0)
		{
			// An unattended guard returns to its authored post instead of
			// remaining around an incapacitated hero. Scouts patrol below.
			AsciiString name;
			name.format("salvage_guard_home_%s", enemy->getName().str() + 14);
			Coord3D home;
			if (operationSalvagePoint(name,home))
			{
				const Coord3D *pos = &home;
				const Real dx = pos->x - enemy->getPosition()->x;
				const Real dy = pos->y - enemy->getPosition()->y;
				if (dx*dx + dy*dy > 25.0f*25.0f)
					ai->aiMoveToPosition(pos, CMD_FROM_SCRIPT);
			}
		}
	}
}

// An occupied building is a persistent local threat. Only a real observer
// can call nearby available patrols and mobile reserves toward the garrison.
static void operationSalvageLotusAutoAttackTick()
{
    const UnsignedInt frame=TheGameLogic->getFrame();
    if(!operationSalvageOpeningEnabled() || (salvageAmmoActive[1]<=frame && frame%15))return;
    for(Object *hero=TheGameLogic->getFirstObject();hero;hero=hero->getNextObject())
    {
        if(!hero->getName().startsWithNoCase("salvage_hero_lotus") ||
           !operationSalvageParticipant(hero->getControllingPlayer()) ||
           (!operationSalvageSkillUnlocked(hero,16) && !operationSalvageAmmoActive(hero,14)) || hero->isDisabled() ||
           hero->isContained() || hero->isEffectivelyDead() || hero->isDestroyed() ||
           !hero->getAI() || !hero->getAI()->isIdle())continue;
        auto *power=hero->findSpecialPowerModuleInterface(SPECIAL_BLACKLOTUS_CAPTURE_BUILDING);
        auto *ability=hero->findSpecialAbilityUpdate(SPECIAL_BLACKLOTUS_CAPTURE_BUILDING);
        if(!power || !power->isReady() || !ability || ability->isActive())continue;
        Object *best=nullptr; Real bestDist=140.0f*140.0f;
        for(Object *enemy=TheGameLogic->getFirstObject();enemy;enemy=enemy->getNextObject())
        {
            if(!enemy->isKindOf(KINDOF_INFANTRY) || enemy->isKindOf(KINDOF_HERO) ||
               enemy->isEffectivelyDead() || enemy->isDestroyed() || enemy->isDisabled() ||
               enemy->isContained() || !enemy->getAI() || hero->getRelationship(enemy)!=ENEMIES ||
               enemy->getShroudedStatus(hero->getControllingPlayer()->getPlayerIndex())!=OBJECTSHROUD_CLEAR ||
               !TheActionManager->canCaptureBuilding(hero,enemy,CMD_FROM_SCRIPT))continue;
            Real d=salvageRoadDistance(*hero->getPosition(),*enemy->getPosition());
            if(d<bestDist || (best && d==bestDist && enemy->getID()<best->getID()))
            {best=enemy;bestDist=d;}
        }
        if(best)hero->doSpecialPowerAtObject(power->getSpecialPowerTemplate(),best,0);
    }
}
static void operationSalvageBurtonDefenseTick()
{
    if(!operationSalvageOpeningEnabled() || TheGameLogic->getFrame()%15)return;
    for(Object *hero=TheGameLogic->getFirstObject();hero;hero=hero->getNextObject())
    {
        if(!hero->getName().startsWithNoCase("salvage_hero_burton") ||
           !operationSalvageParticipant(hero->getControllingPlayer()) || (hero->isDisabled() && !(hero->isDisabledByType(DISABLED_HELD) && hero->getDisabledFlags().count()==1)) ||
           hero->isEffectivelyDead() || hero->isDestroyed())continue;
        Object *building=hero->getContainedBy();
        if(!building || !building->isKindOf(KINDOF_STRUCTURE) || !building->getContain() ||
           !building->getContain()->isGarrisonable() || !hero->getAI())continue;
        Weapon *rifle=hero->getWeaponInWeaponSlot(PRIMARY_WEAPON);
        if(!rifle)continue;
        if(hero->getCurrentWeapon()!=rifle)
        {
            hero->releaseWeaponLock(LOCKED_PERMANENTLY);
            hero->setWeaponLock(PRIMARY_WEAPON,LOCKED_TEMPORARILY);
        }
        AIUpdateInterface *ai=hero->getAI();
        Object *current=ai->getCurrentVictim();
        if(current && ai->isAttacking() && !current->isEffectivelyDead() &&
           hero->getAbleToAttackSpecificObject(ATTACK_NEW_TARGET,current,CMD_FROM_AI)==ATTACKRESULT_POSSIBLE)continue;
        const Real range=rifle->getAttackRange(hero)+building->getGeometryInfo().getBoundingCircleRadius();
        Object *best=nullptr;Real bestDistance=range*range;bool bestAttacker=false;
        for(Object *enemy=TheGameLogic->getFirstObject();enemy;enemy=enemy->getNextObject())
        {
            if(enemy->isEffectivelyDead() || enemy->isDestroyed() || enemy->isContained() ||
               hero->getRelationship(enemy)!=ENEMIES ||
               !(enemy->isKindOf(KINDOF_INFANTRY)||enemy->isKindOf(KINDOF_VEHICLE)||enemy->isKindOf(KINDOF_STRUCTURE)) ||
               (enemy->testStatus(OBJECT_STATUS_STEALTHED) && !enemy->testStatus(OBJECT_STATUS_DETECTED)) ||
               enemy->getShroudedStatus(hero->getControllingPlayer()->getPlayerIndex())!=OBJECTSHROUD_CLEAR)continue;
            const Real d=salvageRoadDistance(*building->getPosition(),*enemy->getPosition());
            if(d>range*range || hero->getAbleToAttackSpecificObject(ATTACK_NEW_TARGET,enemy,CMD_FROM_AI)!=ATTACKRESULT_POSSIBLE)continue;
            bool attacking=enemy->getAI() && enemy->getAI()->getCurrentVictim()==building && enemy->getAI()->isAttacking();
            if(!best || (attacking&&!bestAttacker) || (attacking==bestAttacker &&
               (d<bestDistance || (d==bestDistance && enemy->getID()<best->getID()))))
            {best=enemy;bestDistance=d;bestAttacker=attacking;}
        }
        if(best)
        {
            ai->aiAttackObject(best,NO_MAX_SHOTS_LIMIT,CMD_FROM_SCRIPT);
            if(std::getenv("GENERALS_SALVAGE_OBSERVE_AI"))
            {
                AsciiString path=TheGlobalData->getPath_UserData();path.concat("salvage-burton-defense.tsv");
                if(FILE *f=fopen(path.str(),"a"))
                {
                    fprintf(f,"%u\t%u\t%u\t%s\t%.1f\t%d\n",TheGameLogic->getFrame(),(unsigned)building->getID(),
                        (unsigned)best->getID(),best->getTemplate()->getName().str(),(double)Sqrt(bestDistance),(int)bestAttacker);
                    fclose(f);
                }
            }
        }
    }
}

static void operationSalvageBaseResponseTick()
{
    if(!operationSalvageOpeningEnabled() || TheGameLogic->getFrame()%(2*LOGICFRAMES_PER_SECOND))return;
    const UnsignedInt now=TheGameLogic->getFrame();
    const Real radius2=1500.0f*1500.0f;
    std::vector<Object *> alerts;
    for(Object *base=TheGameLogic->getFirstObject();base;base=base->getNextObject())
    {
        const Player *owner=base->getControllingPlayer();
        if(!owner || owner->getPlayerType()!=PLAYER_COMPUTER || !base->isKindOf(KINDOF_STRUCTURE) ||
           base->isDestroyed() || base->isEffectivelyDead())continue;
        const BodyModuleInterface *body=base->getBodyModule();
        if(!body)continue;
        const UnsignedInt *stamp=body->getLastDamageTimestamp();
        const DamageInfo *hit=body->getLastDamageInfo();
        if(!stamp || *stamp>now || now-*stamp>12*LOGICFRAMES_PER_SECOND ||
           !hit || hit->in.m_damageType==DAMAGE_HEALING || hit->out.m_actualDamageDealt<=0)continue;
        const Object *attacker=TheGameLogic->findObjectByID(hit->in.m_sourceID);
        if(attacker && operationSalvageParticipant(attacker->getControllingPlayer()) &&
           owner->getRelationship(attacker->getTeam())==ENEMIES)alerts.push_back(base);
    }
    if(alerts.empty())return;
    struct Response { Object *unit; Object *base; Real distance; };
    std::vector<Response> responses;
    for(Object *unit=TheGameLogic->getFirstObject();unit;unit=unit->getNextObject())
    {
        const Player *owner=unit->getControllingPlayer();
        AIUpdateInterface *ai=unit->getAI();
        if(!owner || owner->getPlayerType()!=PLAYER_COMPUTER || !ai || unit->isDestroyed() ||
           unit->isEffectivelyDead() || unit->isContained() || unit->isDisabled() || !unit->isAbleToAttack() ||
           unit->isKindOf(KINDOF_IMMOBILE) || !(unit->isKindOf(KINDOF_INFANTRY) || unit->isKindOf(KINDOF_VEHICLE)) ||
           unit->getName().startsWithNoCase("salvage_guard_sniper_") ||
           unit->getName().startsWithNoCase("salvage_guard_radar_") ||
           unit->getName().startsWithNoCase("salvage_scout_dozer_") ||
           unit->getName().startsWithNoCase("salvage_escort_dozer_") ||
           unit->getName().startsWithNoCase("salvage_oil_capture_") ||
           unit->getName().startsWithNoCase("salvage_hack_driver_") || salvageRecoveryActive(unit) ||
           (ai->isAttacking() && ai->getCurrentVictim()) ||
           (!ai->isIdle() && ai->getCurrentStateID()!=AI_FOLLOW_PATH))continue;
        Object *best=nullptr;
        Real nearest=radius2;
        for(Object *base:alerts)
        {
            if(owner!=base->getControllingPlayer())continue;
            const Real d=salvageRoadDistance(*unit->getPosition(),*base->getPosition());
            if(d<nearest || (d==nearest && (!best || base->getID()<best->getID())))
            {best=base;nearest=d;}
        }
        if(best)responses.push_back({unit,best,nearest});
    }
    std::sort(responses.begin(),responses.end(),[](const Response &a,const Response &b){
        return a.distance!=b.distance?a.distance<b.distance:a.unit->getID()<b.unit->getID();
    });
    // Bound the work per tick, allowing sizeable successive waves without
    // repeatedly interrupting units already responding or fighting.
    Int called=0;
    for(const auto &r:responses)
    {
        if(called>=24)break;
        AIUpdateInterface *ai=r.unit->getAI();
        Coord3D pos=*r.base->getPosition();
        const Real dx=r.unit->getPosition()->x-pos.x,dy=r.unit->getPosition()->y-pos.y;
        const Real len=(Real)Sqrt(dx*dx+dy*dy);
        const Real offset=r.base->getGeometryInfo().getBoundingCircleRadius()+35.0f;
        if(len>offset){pos.x+=dx*offset/len;pos.y+=dy*offset/len;}
        pos.z=TheTerrainLogic->getGroundHeight(pos.x,pos.y);
        if(len<offset || !TheAI->pathfinder()->clientSafeQuickDoesPathExist(ai->getLocomotorSet(),r.unit->getPosition(),&pos))continue;
        ai->aiAttackMoveToPosition(&pos,NO_MAX_SHOTS_LIMIT,CMD_FROM_SCRIPT);
        ++called;
    }
}

static void operationSalvageGarrisonAlertTick()
{
	if(!operationSalvageHardPreview() || !operationSalvageOpeningEnabled() ||
		TheGameLogic->getFrame()%(2*LOGICFRAMES_PER_SECOND))return;
	for(Object *building=TheGameLogic->getFirstObject();building;building=building->getNextObject())
	{
		const ContainModuleInterface *contain=building->getContain();
		if(!building->isKindOf(KINDOF_STRUCTURE) || !contain || !contain->isGarrisonable() ||
			!contain->getContainCount() || building->isEffectivelyDead() || building->isDestroyed() ||
			!operationSalvageParticipant(building->getControllingPlayer()))continue;
		const Coord3D *pos=building->getPosition();
		Player *reporter=nullptr;
		for(Object *enemy=TheGameLogic->getFirstObject();enemy;enemy=enemy->getNextObject())
		{
			Player *owner=enemy->getControllingPlayer();
			if(!owner || owner->getPlayerType()!=PLAYER_COMPUTER || !owner->isPlayableSide() ||
				enemy->isEffectivelyDead() || enemy->isDestroyed() || enemy->isContained() ||
				enemy->isDisabled() || !enemy->isAbleToAttack() ||
				owner->getRelationship(building->getTeam())!=ENEMIES ||
				building->getShroudedStatus(owner->getPlayerIndex())!=OBJECTSHROUD_CLEAR ||
				contain->getApparentControllingPlayer(owner)!=building->getControllingPlayer())continue;
			const Real dx=enemy->getPosition()->x-pos->x,dy=enemy->getPosition()->y-pos->y;
			const Real sight=enemy->getVisionRange();
			if(dx*dx+dy*dy<=sight*sight){reporter=owner;break;}
		}
		if(!reporter)continue;
		Int called=0;
		for(Object *enemy=TheGameLogic->getFirstObject();enemy && called<5;enemy=enemy->getNextObject())
		{
			AIUpdateInterface *ai=enemy->getAI();
			if(enemy->getControllingPlayer()!=reporter || !ai || enemy->isEffectivelyDead() || enemy->isDestroyed() ||
				enemy->isContained() || enemy->isDisabled() || !enemy->isAbleToAttack() ||
				enemy->getName().startsWithNoCase("salvage_guard_sniper_") ||
                enemy->getName().startsWithNoCase("salvage_guard_radar_") || salvageRecoveryActive(enemy) ||
				!(enemy->isKindOf(KINDOF_INFANTRY)||enemy->isKindOf(KINDOF_VEHICLE)) ||
				!(enemy->getName().startsWithNoCase("salvage_scout_") || enemy->getName().startsWithNoCase("salvage_guard_")) ||
				(ai->isAttacking() && ai->getCurrentVictim()))continue;
			const Real dx=enemy->getPosition()->x-pos->x,dy=enemy->getPosition()->y-pos->y;
			if(dx*dx+dy*dy>750.0f*750.0f || (!ai->isIdle() && !enemy->getName().startsWithNoCase("salvage_scout_")))continue;
			const CanAttackResult canAttack=enemy->getAbleToAttackSpecificObject(ATTACK_NEW_TARGET,building,CMD_FROM_AI);
			if(canAttack!=ATTACKRESULT_POSSIBLE && canAttack!=ATTACKRESULT_POSSIBLE_AFTER_MOVING)continue;
			ai->aiAttackObject(building,NO_MAX_SHOTS_LIMIT,CMD_FROM_AI);
			++called;
		}
	}
}

// Send newly trained combat units out of the base once their native
// factory/barracks exit and rally orders finish. Keep the initial guards
// defending the base, along with builders and supply aircraft.
static void operationSalvageReinforcementTick()
{
	if(!operationSalvageHardPreview() || !operationSalvageOpeningEnabled() ||
		TheGameLogic->getFrame()%LOGICFRAMES_PER_SECOND || salvageRoadRoutes.empty())return;
	std::vector<Int> assigned(salvageRoadRoutes.size(),0);
	for(const auto &agent:salvageRoadAgents)
	{
		Object *unit=TheGameLogic->findObjectByID(agent.id);
		if(unit && !unit->isEffectivelyDead() && !unit->isDestroyed() &&
			!unit->isDisabled() && unit->getControllingPlayer() &&
			unit->getControllingPlayer()->getPlayerType()==PLAYER_COMPUTER)
			++assigned[agent.route];
	}
	std::vector<Int> limits;
	for (const auto &route : salvageRoadRoutes)
		limits.push_back(salvageRoadPatrolCapacity(route));
	Coord3D searchDestination;
	if (!operationSalvagePoint(AsciiString("InitialCameraPosition"), searchDestination))
		searchDestination = salvageRoadRoutes.front().front();
	Player *searchOwner = nullptr;
	Int searchGroupSize = 0;
	Coord3D searchTarget = searchDestination;
	for(Object *unit=TheGameLogic->getFirstObject();unit;unit=unit->getNextObject())
	{
		Player *owner=unit->getControllingPlayer();
		AIUpdateInterface *ai=unit->getAI();
		if(!owner || owner->getPlayerType()!=PLAYER_COMPUTER || !owner->isPlayerActive() ||
			!ai || !ai->isIdle() || unit->isEffectivelyDead() || unit->isDestroyed() ||
			unit->isContained() || unit->isDisabled() || !unit->getName().isEmpty())continue;
		const auto &army=salvageEnemyArmy(owner);
        const AsciiString &type=unit->getTemplate()->getName();
		if(type.compareNoCase(army.infantry) && type.compareNoCase(army.rocket) &&
			type.compareNoCase(army.tank) && !salvageArmyUnitMatches(unit,army.light))continue;
		Int bestRoute=-1,bestNode=0;Real bestScore=1.0e20f;
		for(Int route=0;route<(Int)salvageRoadRoutes.size();++route)
		{
			if (assigned[route] >= limits[route]) continue;
			const auto &points=salvageRoadRoutes[route];
			Int closest=0;Real nearest=1.0e20f;
			for(Int node=0;node<(Int)points.size();++node)
			{
				const Real d=salvageRoadDistance(*unit->getPosition(),points[node]);
				if(d<nearest){nearest=d;closest=node;}
			}
			Coord3D insertion;Real forwardPenalty=0;
			if(operationSalvagePoint(AsciiString("InitialCameraPosition"),insertion))
			{
				Real front=1.0e20f;
				for(const auto &point:points)front=(std::min)(front,salvageRoadDistance(insertion,point));
				forwardPenalty=0.45f*(Real)Sqrt(front);
			}
			const Real score=(Real)Sqrt(nearest)+350.0f*assigned[route]+forwardPenalty;
			if(score>=bestScore || !TheAI->pathfinder()->clientSafeQuickDoesPathExist(
				ai->getLocomotorSet(),unit->getPosition(),&points[closest]))continue;
			bestScore=score;bestRoute=route;bestNode=closest;
		}
		if (bestRoute < 0)
		{
			// Send at most one three-unit group per pass. Idle survivors can fill patrol vacancies later.
			if (searchGroupSize >= 3 || (searchOwner && searchOwner != owner)) continue;
			if (!searchOwner)
			{
				Real nearestHero = 1.0e20f;
				for (Object *hero = TheGameLogic->getFirstObject(); hero; hero = hero->getNextObject())
				{
					if (!hero->getName().startsWithNoCase("salvage_hero_") ||
						!operationSalvageParticipant(hero->getControllingPlayer()) ||
						hero->isDestroyed() || hero->isEffectivelyDead() || hero->isContained() ||
						operationSalvageHeroDowned(hero) ||
						hero->getShroudedStatus(owner->getPlayerIndex()) != OBJECTSHROUD_CLEAR ||
						(hero->testStatus(OBJECT_STATUS_STEALTHED) && !hero->testStatus(OBJECT_STATUS_DETECTED)))
						continue;
					const Real distance = salvageRoadDistance(*unit->getPosition(), *hero->getPosition());
					if (distance < nearestHero && TheAI->pathfinder()->clientSafeQuickDoesPathExist(
						ai->getLocomotorSet(), unit->getPosition(), hero->getPosition()))
					{
						nearestHero = distance;
						searchTarget = *hero->getPosition();
					}
				}
			}
			if (salvageRoadDistance(*unit->getPosition(), searchTarget) > 45.0f * 45.0f &&
				TheAI->pathfinder()->clientSafeQuickDoesPathExist(ai->getLocomotorSet(), unit->getPosition(), &searchTarget))
			{
				ai->aiAttackMoveToPosition(&searchTarget, NO_MAX_SHOTS_LIMIT, CMD_FROM_SCRIPT);
				searchOwner = owner;
				++searchGroupSize;
			}
			else if (!searchOwner) searchTarget = searchDestination;
			continue;
		}
		AsciiString name;name.format("salvage_scout_reinforce_%u",(unsigned)unit->getID());
		unit->setName(name);
        unit->setVisionRange((std::max)(unit->getVisionRange(),280.0f));
        unit->setShroudClearingRange((std::max)(unit->getShroudClearingRange(),300.0f));
		const Int dir=bestNode+1<(Int)salvageRoadRoutes[bestRoute].size()?1:-1;
		salvageRoadAgents.push_back({unit->getID(),bestRoute,bestNode,dir,*unit->getPosition(),0,false});
		++assigned[bestRoute];
	}
}

static void operationSalvageEscortTick()
{
	if(!operationSalvageHardPreview() || !operationSalvageOpeningEnabled() ||
		TheGameLogic->getFrame()%LOGICFRAMES_PER_SECOND)return;
	Object *dozer=nullptr;
	for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
		if(o->getName().startsWithNoCase("salvage_scout_dozer_") &&
			!o->isEffectivelyDead() && !o->isDestroyed() && !o->isDisabled() &&
			o->getControllingPlayer() && o->getControllingPlayer()->getPlayerType()==PLAYER_COMPUTER)
		{dozer=o;break;}
	for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
	{
		if(!o->getName().startsWithNoCase("salvage_escort_dozer_") || o->isEffectivelyDead() ||
			o->isDestroyed() || !o->getAI() || !o->getControllingPlayer() ||
			o->getControllingPlayer()->getPlayerType()!=PLAYER_COMPUTER)continue;
		if(dozer && o->getControllingPlayer()==dozer->getControllingPlayer())
		{if(o->getAI()->isIdle() && !salvageRecoveryActive(o))o->getAI()->aiGuardObject(dozer,GUARDMODE_NORMAL,CMD_FROM_SCRIPT);}
		else if(!o->getAI()->isAttacking())
		{
			o->getAI()->aiIdle(CMD_FROM_SCRIPT);
			// A captured/dead dozer is no longer protected by enemies.
			o->setName(AsciiString::TheEmptyString);
		}
	}
}

// Use the existing once-per-second ID phase to check travel of road patrols,
// mobile guards and otherwise unassigned dozers. Deliberately exclude native
// factory exits, oil capture, hacked drivers, aircraft and stationary snipers.
static bool salvageRecoverFieldUnit(Object *unit)
{
    const auto *owner=unit->getControllingPlayer();
    auto *ai=unit->getAI();
    const AsciiString &name=unit->getName();
    const bool scout=name.startsWithNoCase("salvage_scout_");
    const bool guard=name.startsWithNoCase("salvage_guard_") || name.startsWithNoCase("salvage_escort_dozer_");
    const bool dozer=salvageArmyBuilder(unit,owner);
    if(!scout && !guard && !dozer){salvageClearRecovery(unit);return false;}
    if(!owner || owner->getPlayerType()!=PLAYER_COMPUTER || !owner->isPlayerActive() ||
       !ai || unit->isDestroyed() || unit->isEffectivelyDead() || unit->isContained() ||
       unit->isDisabled() || unit->isKindOf(KINDOF_AIRCRAFT) || unit->isKindOf(KINDOF_IMMOBILE) ||
       operationSalvageTranquilized(unit) || name.startsWithNoCase("salvage_guard_sniper_"))
    {salvageClearRecovery(unit);return false;}
    if(scout && ai->getCurrentStateID()==AI_FOLLOW_PATH && !ai->isAttacking() &&
        salvageRoadAgentAssigned(unit->getID()))
    {
        // TheSuperHackers @bugfix Copilot 07/12/2026 Keep slow road patrols on their assigned paths.
        salvageClearRecovery(unit);
        return false;
    }
    if(dozer)
    {
        if(salvageExpansionAssigned(unit->getID()))return false; // explicit builder controller
        auto *tasks=ai->getDozerAIInterface();
        if(tasks && tasks->isAnyTaskPending()){salvageClearRecovery(unit);return false;}
    }
    if(salvageRecoveryActive(unit))return salvageRecoverTravel(unit);
    const UnsignedInt frame=TheGameLogic->getFrame(),lastShot=unit->getLastShotFiredFrame();
    if(lastShot && frame>=lastShot && frame-lastShot<8*LOGICFRAMES_PER_SECOND)
    {salvageClearRecovery(unit);return false;}
    const auto mode=ai->getCurrentStateID();
    Object *victim=ai->getCurrentVictim();
    const bool chasing=ai->isAttacking() && victim &&
        unit->getAbleToAttackSpecificObject(ATTACK_NEW_TARGET,victim,CMD_FROM_AI)==ATTACKRESULT_POSSIBLE_AFTER_MOVING;
    if(ai->isAttacking() && victim && !ai->isMoving() && !chasing)
    {salvageClearRecovery(unit);return false;}
    const bool traveling=mode==AI_MOVE_TO || mode==AI_FOLLOW_PATH || mode==AI_ATTACK_MOVE_TO || chasing ||
        ((mode==AI_ATTACK_OBJECT || mode==AI_ATTACK_AND_FOLLOW_OBJECT || mode==AI_GUARD) && ai->isMoving());
    // A failed scout path can collapse back to idle every second. Retain
    // its progress sample across those failures, but do not move idle guards.
    if(!traveling && !(scout && ai->isIdle() && salvageTravelStates.count(unit->getID())))
    {salvageClearRecovery(unit);return false;}
    return salvageRecoverTravel(unit);
}
static void operationSalvageScoutTick()
{
	if (!operationSalvageOpeningEnabled() || !TheTerrainLogic || !ThePartitionManager)
		return;

	// Patrol schedule depends only on the synchronized frame and map waypoints;
	// no unsaved static state or local wall clock.
	// Each scout still checks once per second, but at a stable synchronized ID phase.
    const UnsignedInt frame=TheGameLogic->getFrame();
    if(frame%60==0)
        for(auto it=salvageTravelStates.begin();it!=salvageTravelStates.end();)
        {
            Object *unit=TheGameLogic->findObjectByID(it->first);
            if(!unit || unit->isDestroyed() || unit->isEffectivelyDead() || unit->isContained() || unit->isDisabled() ||
               !unit->getControllingPlayer() || unit->getControllingPlayer()->getPlayerType()!=PLAYER_COMPUTER ||
               operationSalvageTranquilized(unit))it=salvageTravelStates.erase(it);
            else ++it;
        }
	const UnsignedInt phase = frame % 30;
	const Int route[] = {1, 2, 1, 0};
	const Int leg = route[(TheGameLogic->getFrame() / 330) % 4];
	for (Object *scout = TheGameLogic->getFirstObject(); scout; scout = scout->getNextObject())
	{
		if ((UnsignedInt)scout->getID() % 30 != phase)
			continue;
        if(operationSalvageHardPreview() && salvageRecoverFieldUnit(scout))continue;
		const char *name = scout->getName().str();
		if (scout->isEffectivelyDead() || scout->isDestroyed() || scout->isContained() ||
		    std::strncmp(name, "salvage_scout_", 14) != 0)
			continue;
		Player *enemy = scout->getControllingPlayer();
		AIUpdateInterface *ai = scout->getAI();
		if (!enemy || enemy->getPlayerType() != PLAYER_COMPUTER || !ai || scout->isDisabledByType(DISABLED_UNMANNED) || operationSalvageTranquilized(scout))
			continue;

		Object *seen = nullptr;
		const Coord3D *position = scout->getPosition();
		const Real sight = scout->getVisionRange();
		Real distance = sight * sight;
		// Query only nearby enemies, including the edge of structures.
		PartitionFilterPlayerAffiliation affiliation(enemy, ALLOW_ENEMIES, true);
		PartitionFilterOnMap onMap;
		PartitionFilter *filters[] = { &affiliation, &onMap, nullptr };
		SimpleObjectIterator *iter = ThePartitionManager->iterateObjectsInRange(
			position, sight, FROM_BOUNDINGSPHERE_2D, filters, ITER_FASTEST);
		MemoryPoolObjectHolder hold(iter);
		for (Object *target = iter->first(); target; target = iter->next())
		{
			if (!operationSalvageParticipant(target->getControllingPlayer()) || target->isEffectivelyDead() ||
				operationSalvageHeroDowned(target) || target->isDestroyed() || target->isContained() ||
				!(target->isKindOf(KINDOF_STRUCTURE) || target->isKindOf(KINDOF_INFANTRY) || target->isKindOf(KINDOF_VEHICLE)) ||
				enemy->getRelationship(target->getTeam()) != ENEMIES ||
				target->getShroudedStatus(enemy->getPlayerIndex()) != OBJECTSHROUD_CLEAR ||
				(target->testStatus(OBJECT_STATUS_STEALTHED) && !target->testStatus(OBJECT_STATUS_DETECTED)))
				continue;
			const Real dx = target->getPosition()->x - position->x;
			const Real dy = target->getPosition()->y - position->y;
			Real d = dx*dx + dy*dy;
            if(target->isKindOf(KINDOF_STRUCTURE))
            {
                const Real edge=(std::max)(0.0f,(Real)Sqrt(d)-target->getGeometryInfo().getBoundingCircleRadius());
                d=edge*edge;
            }
			if (d < distance || (d == distance && seen && target->getID() < seen->getID()))
			{
				distance = d;
				seen = target;
			}
		}
		if (seen)
		{
			// Only a surviving scout with a real sighting can call nearby reserves.
			const Coord3D *report = seen->getPosition();
			for (Object *guard = TheGameLogic->getFirstObject(); guard; guard = guard->getNextObject())
			{
				if (guard->getControllingPlayer() != enemy || guard->isEffectivelyDead() ||
					guard->isDestroyed() || guard->isContained() ||
					guard->getName().startsWithNoCase("salvage_guard_sniper_") ||
					std::strncmp(guard->getName().str(), "salvage_guard_", 14) != 0)
					continue;
				AIUpdateInterface *guardAI = guard->getAI();
				const Real dx = guard->getPosition()->x - report->x;
				const Real dy = guard->getPosition()->y - report->y;
				if (guardAI && !salvageRecoveryActive(guard) && guardAI->isIdle() && dx*dx + dy*dy < 700.0f*700.0f)
					guardAI->aiAttackMoveToPosition(report, NO_MAX_SHOTS_LIMIT, CMD_FROM_SCRIPT);
			}
			if (ai->isIdle())
				ai->aiAttackMoveToPosition(report, NO_MAX_SHOTS_LIMIT, CMD_FROM_SCRIPT);
			continue;
		}
		if (operationSalvageHardPreview() && salvageRoadPatrolTick(scout,ai))
			continue;
		if (!ai->isIdle())
			continue;
		const char *lane=name+14;
		const char *member=std::strrchr(lane,'_');
		if(!member || member==lane) continue;
		AsciiString waypointName;
		waypointName.format("salvage_scout_%.*s_%d",(int)(member-lane),lane,leg);
		Coord3D patrol;
		if (operationSalvagePoint(waypointName,patrol))
		{
			const Coord3D *destination = &patrol;
			const Real dx = destination->x - position->x;
			const Real dy = destination->y - position->y;
			if (dx*dx + dy*dy > 25.0f*25.0f)
				ai->aiMoveToPosition(destination, CMD_FROM_SCRIPT);
		}
	}
}

void GameLogic::update()
{
	USE_PERF_TIMER(GameLogic_update)
	PROFILER_SECTION_COLOR(0x4CAF50);

	LatchRestore<Bool> inUpdateLatch(m_isInUpdate, TRUE);
#ifdef DO_UNIT_TIMINGS
	unitTimings();
#endif

	setFPMode();

	/// @todo remove this hack
	if ( m_startNewGame && !TheDisplay->isMoviePlaying())
	{
	#ifdef DUMP_PERF_STATS
		Total_Get_Texture_Time=0;
		Total_Get_HAnim_Time=0;
		Total_Create_Render_Obj_Time=0;
		Total_Load_3D_Assets=0;
	#endif

#ifdef RTS_PROFILE_LEGACY
    Profile::StartRange("map_load");
#endif
		startNewGame( FALSE );
#ifdef RTS_PROFILE_LEGACY
    Profile::StopRange("map_load");
#endif
		m_startNewGame = FALSE;

	#ifdef DUMP_PERF_STATS
		char Buf[1024];
		__int64 freq64;
		GetPrecisionTimerTicksPerSec(&freq64);

		sprintf(Buf,"Texture=%f, Anim=%f, CreateRobj=%f, Load3DAssets=%f",
			((double)Total_Get_Texture_Time/(double)(freq64)*1000.0),
			((double)Total_Get_HAnim_Time/(double)(freq64)*1000.0),
			((double)Total_Create_Render_Obj_Time/(double)(freq64)*1000.0),
			((double)Total_Load_3D_Assets/(double)(freq64)*1000.0));

	DEBUG_LOG(("%s", Buf));
	#endif
	}

	// send the current time to the GameClient
	UnsignedInt now = getFrame();
	TheGameClient->setFrame(now);

	PROFILER_PLOT("LogicFrame", static_cast<int64_t>(now));

	// update (execute) scripts
	{
		TheScriptEngine->UPDATE();
	}

	// TheSuperHackers @info Updates the frozen time status because it may have changed after the script engine update.
	TheFramePacer->setTimeFrozen(TheGameEngine->isTimeFrozen());

	if (TheFramePacer->isTimeFrozen())
		return;

    extern long long operationSalvagePerfStamp();
    extern void operationSalvagePerfRecord(int,long long);
    auto salvageStamp=operationSalvagePerfStamp();
	operationSalvageEnemyBaseTick();
    operationSalvagePerfRecord(5,salvageStamp);salvageStamp=operationSalvagePerfStamp();
	salvageHeroInsertionTick();
	operationSalvageExtractionTick();
	operationSalvageReviveTick();
    const auto recruitStamp=operationSalvagePerfStamp();
	operationSalvageRecruitTick();
    operationSalvagePerfRecord(13,recruitStamp);
	operationSalvageHealingTick();
    if(operationSalvageOpeningEnabled())
        for(Object *hero=TheGameLogic->getFirstObject();hero;hero=hero->getNextObject())
            if(hero->getName().startsWithNoCase("salvage_hero_kell") || hero->getName().startsWithNoCase("salvage_hero_burton"))
                for(Int slot=0;slot<WEAPONSLOT_COUNT;++slot)
                    if(Weapon *weapon=hero->getWeaponInWeaponSlot((WeaponSlotType)slot))
                        weapon->updateSalvageSniperFrenzy(hero);
	operationSalvageHackedDriverTick();
    if(operationSalvageOpeningEnabled())operationSalvageBurnTick();
	operationSalvageCaptureTick();
    operationSalvagePerfRecord(6,salvageStamp);salvageStamp=operationSalvagePerfStamp();
	operationSalvageReinforcementTick();
	operationSalvageEscortTick();
	operationSalvageBaseResponseTick();
    operationSalvageGarrisonAlertTick();
    operationSalvageLotusAutoAttackTick();
    operationSalvageBurtonDefenseTick();
    operationSalvagePerfRecord(7,salvageStamp);salvageStamp=operationSalvagePerfStamp();
	operationSalvageScoutTick();
    operationSalvagePerfRecord(8,salvageStamp);salvageStamp=operationSalvagePerfStamp();
	operationSalvageEngagementTick();
    operationSalvagePerfRecord(9,salvageStamp);

	// Note - TerrainLogic update needs to happen after ScriptEngine update, but before object updates.  jba.
	// This way changes in bridges are noted in the script engine before being cleared in TerrainLogic->update
	{
		TheTerrainLogic->UPDATE();
	}

	// force CRC calculation, so we can keep a cache of the last N CRCs.  We do this right where the recorder
	// would be getting the CRC anyway, so replays can get the CRCs from the exact instant in time as the original.
	Bool isMPGameOrReplay = (TheRecorder && TheRecorder->isMultiplayer() && getGameMode() != GAME_SHELL && getGameMode() != GAME_NONE);
	Bool isSoloGameOrReplay = (TheRecorder && !TheRecorder->isMultiplayer() && getGameMode() != GAME_SHELL && getGameMode() != GAME_NONE);
	extern bool privateHistoricalReplayActive();
    const bool historicalReplay=privateHistoricalReplayActive();
    Bool generateForMP = (!historicalReplay && isMPGameOrReplay && (m_frame % TheGameInfo->getCRCInterval()) == 0);
#ifdef DEBUG_CRC
	Bool generateForSolo = isSoloGameOrReplay && ((m_frame && (m_frame%100 == 0)) ||
		(getFrame() >= TheCRCFirstFrameToLog && getFrame() < TheCRCLastFrameToLog && ((m_frame % REPLAY_CRC_INTERVAL) == 0)));
#else
	Bool generateForSolo = isSoloGameOrReplay && ((m_frame % REPLAY_CRC_INTERVAL) == 0);
#endif // DEBUG_CRC

    // Regression only: deliver one peer's sampled CRC in a later command
    // list, retaining the original sample frame and checksum.
    static UnsignedInt delayedSample=0, delayedCRC=0;
    static bool delayedOnce=false;
    if(delayedSample && m_frame>=delayedSample+5)
    {
        GameMessage *delayed=TheMessageStream->appendMessage(GameMessage::MSG_LOGIC_CRC);
        delayed->appendIntegerArgument(delayedCRC);
        delayed->appendIntegerArgument(delayedSample);
        delayedSample=0;
    }
	if (!historicalReplay && (generateForSolo || generateForMP))
	{
		m_CRC = getCRC( CRC_RECALC );

		const bool isPlayback = TheRecorder && TheRecorder->isPlaybackMode();
		GameMessage *msg = newInstance(GameMessage)(GameMessage::MSG_LOGIC_CRC);
        msg->appendIntegerArgument(m_CRC);
        // Only an opted-in LAN match uses a sampled CRC frame tag. Retail
        // network games and replay playback retain the existing CRC format.
        extern bool privateLanTagCRC();
        const bool tagged=!isPlayback && privateLanTagCRC();
        if(tagged) msg->appendIntegerArgument(m_frame);
        else msg->appendBooleanArgument(isPlayback);
        bool delayThisSample=false;
        if(tagged && !delayedOnce && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_SPLIT_CRC",nullptr,0))
        {
            char slot[16]={}, fault[16]={}, frame[16]={};
            GetEnvironmentVariableA("GENERALS_RESYNC_TEST_SLOT",slot,sizeof(slot));
            GetEnvironmentVariableA("GENERALS_RESYNC_TEST_FAULT_SLOT",fault,sizeof(fault));
            GetEnvironmentVariableA("GENERALS_RESYNC_TEST_FRAME",frame,sizeof(frame));
            if(slot[0] && fault[0] && frame[0] && atoi(slot)==atoi(fault) && m_frame>(UnsignedInt)atoi(frame))
            {
                delayedSample=m_frame; delayedCRC=m_CRC; delayedOnce=true; delayThisSample=true;
            }
        }

		// TheSuperHackers @info helmutbuhler 13/04/2025
		// During replay simulation, we bypass TheMessageStream and instead put the CRC message
		// directly into TheCommandList because we don't update TheMessageStream during simulation.
		GameMessageList *messageList = TheMessageStream;
		if (TheRecorder && TheRecorder->getMode() == RECORDERMODETYPE_SIMULATION_PLAYBACK)
			messageList = TheCommandList;
        if(delayThisSample) deleteInstance(msg);
        else messageList->appendMessage(msg);

		DEBUG_LOG(("Appended %sCRC on frame %d: %8.8X", isPlayback ? "Playback " : "", m_frame, m_CRC));
	}

	// collect stats
	if(TheStatsCollector)
	{
		TheStatsCollector->update();
	}

	// Update the Recorder
	{
		if(!historicalReplay)TheRecorder->UPDATE();
	}

	// process client commands
	{
		processCommandList( TheCommandList );
	}

#ifdef ALLOW_NONSLEEPY_UPDATES
	{
		for (std::list<UpdateModulePtr>::const_iterator it = m_normalUpdates.begin(); it != m_normalUpdates.end(); ++it)
		{
			UpdateModulePtr u = *it;
			DisabledMaskType dis = u->friend_getObject()->getDisabledFlags();
#if RETAIL_COMPATIBLE_CRC
			if (!dis.any() || dis.anyIntersectionWith(u->getDisabledTypesToProcess()))
#else
			// TheSuperHackers @bugfix Stubbjax 15/03/2026 The disabled-types-to-process mask is now exclusive.
			// Previously, if the disabled mask had any bits in common with the disabled-types-to-process mask,
			// the update would be processed. Now, if any *other* bits are set in the disabled mask, the update
			// is no longer processed.
			if (u->getDisabledTypesToProcess().testForAll(dis))
#endif
			{
				USE_PERF_TIMER(GameLogic_update_normal)

				m_curUpdateModule = u;
                privateTransformTraceSource=(unsigned)u->friend_getObject()->getID();
                privateTransformTraceModule=(unsigned)u->getModuleNameKey();

				#ifdef DEBUG_LOGGING
					UpdateSleepTime sleep = u->update();
					DEBUG_ASSERTCRASH(sleep == UPDATE_SLEEP_NONE, ("you must return SLEEPNONE from all nonsleepy modules"));
				#else
					u->update();
				#endif

				m_curUpdateModule = nullptr;
                privateTransformTraceSource=privateTransformTraceModule=0;
			}
		}
	}
#endif

	{
		while (!m_sleepyUpdates.empty())
		{
			UpdateModulePtr u = peekSleepyUpdate();

			if (!u)
			{
				DEBUG_CRASH(("Null update. should not happen."));
				continue;
			}

			// we're done, everyone else is sleeping.
			// break from the loop BEFORE we pop this item off.
			if (u->friend_getNextCallFrame() > now)
			{
				break;
			}

			UpdateSleepTime sleepLen = UPDATE_SLEEP_NONE;	// default, if it is disabled.

			DisabledMaskType dis = u->friend_getObject()->getDisabledFlags();
#if RETAIL_COMPATIBLE_CRC
			if (!dis.any() || dis.anyIntersectionWith(u->getDisabledTypesToProcess()))
#else
			// TheSuperHackers @bugfix Stubbjax 15/03/2026 The disabled-types-to-process mask is now exclusive.
			// Previously, if the disabled mask had any bits in common with the disabled-types-to-process mask,
			// the update would be processed. Now, if any *other* bits are set in the disabled mask, the update
			// is no longer processed.
			if (u->getDisabledTypesToProcess().testForAll(dis))
#endif
			{
				USE_PERF_TIMER(GameLogic_update_sleepy)

				//DEBUG_LOG(("calling update %08lx (%d %d)...",update,update->friend_getNextCallFrame(),update->friend_getNextCallPhase()));
				m_curUpdateModule = u;
                privateTransformTraceSource=(unsigned)u->friend_getObject()->getID();
                privateTransformTraceModule=(unsigned)u->getModuleNameKey();

				sleepLen = u->update();
				DEBUG_ASSERTCRASH(sleepLen > 0, ("you may not return 0 from update"));
				if (sleepLen < 1)
					sleepLen = UPDATE_SLEEP_NONE;

				m_curUpdateModule = nullptr;
                privateTransformTraceSource=privateTransformTraceModule=0;

			}

			// else defer it till next frame and re-push it
			u->friend_setNextCallFrame(now + sleepLen);
			rebalanceSleepyUpdate(0);
		}
	}

	validateSleepyUpdate();

	// update the Artificial Intelligence system
	{
		TheAI->UPDATE();
	}

	// production updates
	{
		TheBuildAssistant->UPDATE();
	}

	// update partition info
	{
		ThePartitionManager->UPDATE();
	}

	//
	// End of frame clean-up
	//

	// destroy all pending objects
	processDestroyList();

	// reset the command list, destroying all messages
	TheCommandList->reset();

	TheWeaponStore->UPDATE();
	TheLocomotorStore->UPDATE();
    // The campaign terrain deliberately omits its original victory scripts.
    // Trigger the stock defeat flow on the synchronized logic tick, even
    // if captured buildings/units are still present or the LAN has one human.
    if (operationSalvageOpeningEnabled() && operationSalvageCampaignPreview() &&
        getFrame() > 10 && !TheScriptEngine->isGameEnding())
    {
        bool participant = false, survivingHero = false;
        for (Int i=0; i<ThePlayerList->getPlayerCount(); ++i)
            if (operationSalvageParticipant(ThePlayerList->getNthPlayer(i)))
                participant = true;
        for (Object *hero = getFirstObject(); hero; hero = hero->getNextObject())
        {
            if (hero->isKindOf(KINDOF_HERO) &&
                operationSalvageParticipant(hero->getControllingPlayer()) &&
                hero->getControllingPlayer()->isPlayerActive() &&
                !hero->isEffectivelyDead() && !hero->isDestroyed() &&
                !operationSalvageHeroDowned(hero))
            {
                survivingHero = true;
                break;
            }
        }
        if (participant && !survivingHero)
        {
            ScriptAction *defeat = newInstance(ScriptAction)(ScriptAction::DEFEAT);
            TheScriptActions->executeAction(defeat);
            deleteInstance(defeat);
        }
    }
	TheVictoryConditions->UPDATE();
    operationSalvageTriggerVictory();

	{
		//Handle disabled statii (and re-enable objects once frame matches)
		for( Object *obj = m_objList; obj; obj = obj->getNextObject() )
		{
			if( obj->isDisabled() )
			{
				obj->checkDisabledStatus();
			}
		}
	}





	// increment world time
	if (!m_startNewGame)
	{
		m_frame++;
		m_hasUpdated = TRUE;
	}
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void GameLogic::preUpdate()
{
	m_hasUpdated = FALSE;

	if (m_pauseFrame == m_frame && m_pauseFrame != 0)
	{
		m_pauseFrame = 0;
		Bool pause = TRUE;
		Bool pauseMusic = FALSE;
		Bool pauseInput = FALSE;
		setGamePaused(pause, pauseMusic, pauseInput);
	}
}

// ------------------------------------------------------------------------------------------------
/** Return the first object in the world list */
// ------------------------------------------------------------------------------------------------
Object *GameLogic::getFirstObject()
{
	return m_objList;
}

// ------------------------------------------------------------------------------------------------
/** Return a new unique object id. */
// ------------------------------------------------------------------------------------------------
ObjectID GameLogic::allocateObjectID()
{
	/// @todo Find unused value in current object set
	ObjectID ret = m_nextObjID;
	m_nextObjID = (ObjectID)((UnsignedInt)m_nextObjID + 1);
	return ret;
}

// ------------------------------------------------------------------------------------------------
/** Add object ID to the lookup table */
// ------------------------------------------------------------------------------------------------
void GameLogic::addObjectToLookupTable( Object *obj )
{

	// sanity
	if( obj == nullptr )
		return;

	// add to lookup
//	m_objHash[ obj->getID() ] = obj;
	ObjectID newID = obj->getID();
	while( newID >= m_objVector.size() ) // Fail case is hella rare, so faster to double up on size() call
		m_objVector.resize(m_objVector.size() * 2, nullptr);

	m_objVector[ newID ] = obj;

}

// ------------------------------------------------------------------------------------------------
/** Remove object from the ID lookup table */
// ------------------------------------------------------------------------------------------------
void GameLogic::removeObjectFromLookupTable( Object *obj )
{

	// sanity
	// TheSuperHackers @fix Mauller/Xezon 24/04/2025 Prevent out of range access to vector lookup table
	if( obj == nullptr || static_cast<size_t>(obj->getID()) >= m_objVector.size() )
		return;

	// remove from lookup table
//	m_objHash.erase( obj->getID() );
	m_objVector[ obj->getID() ] = nullptr;

}

// ------------------------------------------------------------------------------------------------
/** Given an object, register it with the GameLogic and give it a unique ID. */
// ------------------------------------------------------------------------------------------------
void GameLogic::registerObject( Object *obj )
{

	// add the object to the global list
	obj->prependToList(&m_objList);

	// add object to lookup table
	addObjectToLookupTable( obj );

	UnsignedInt now = getFrame();
	if (now == 0)
		now = 1;
	for (BehaviorModule** b = obj->getBehaviorModules(); *b; ++b)
	{
#ifdef DIRECT_UPDATEMODULE_ACCESS
		// evil, but necessary at this point. (srj)
		UpdateModulePtr u = (UpdateModulePtr)((*b)->getUpdate());
#else
		UpdateModulePtr u = (*b)->getUpdate();
#endif
		if (!u)
			continue;

		UnsignedInt when = u->friend_getNextCallFrame();
#ifdef ALLOW_NONSLEEPY_UPDATES
		if (when == 0)
		{
			// zero is the magic value for "never sleeps"
			m_normalUpdates.push_back(u);
		}
		else
#else
		// note that 'when' can be zero here for any update module
		// that didn't bother to call setWakeFrame() in its ctor.
		// this is legal.
		if (when == 0)
			u->friend_setNextCallFrame(now);
#endif
		{
			DEBUG_ASSERTCRASH(u->friend_getNextCallFrame() >= now, ("you may not specify a zero initial sleep time for sleepy modules (%d %d)",u->friend_getNextCallFrame(),now));
			pushSleepyUpdate(u);
		}
	}

}

// ------------------------------------------------------------------------------------------------
/** create an object based on the thing template, the reason that this is
	* here and not in the ThingFactory is so that we can mirror what the
	* creation process is on the client side because clients have specific
	* device dependent drawables (such as a W3DDrawable derived from Drawable).
	* here we will allocate an object of the correct type based on thing
	* template properties
	*
	* if we want to have the thing manager actually contain the pools of
	* object and drawable storage it seems OK to have it be friends with the
	* GameLogic/Client for those purposes, or we could put the allocation pools
	* in the GameLogic and GameClient themselves */
// ------------------------------------------------------------------------------------------------
Object *GameLogic::friend_createObject( const ThingTemplate *thing, const ObjectStatusMaskType &statusBits, Team *team )
{
	Object *obj;

	obj = newInstance(Object)( thing, statusBits, team );

	return obj;
}

// ------------------------------------------------------------------------------------------------
/** Mark the object as destroyed, and place on list for deletion at the end of the next update.
 * This is the only interface to destroy objects - objects cannot be directly deleted. */
// ------------------------------------------------------------------------------------------------
void GameLogic::destroyObject( Object *obj )
{
	DEBUG_ASSERTCRASH(obj != nullptr, ("destroying null object"));

	// if already flagged for destruction, ignore
	if (!obj || obj->isDestroyed())
		return;

	// run the object onDestroy event if provided
	for (BehaviorModule** m = obj->getBehaviorModules(); *m; ++m)
	{
		DestroyModuleInterface* destroy = (*m)->getDestroy();
		if (destroy)
			destroy->onDestroy();
	}

	// mark object as destroyed
	obj->setStatus( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_DESTROYED ) );

	// We desperately need to stop here, or else the destructor of the statemachine will try to do
	// stopping logic, which uses virtual functions and deleted modules, which will crash us.
	AIUpdateInterface *ai = obj->getAIUpdateInterface();
	if( ai )
	{
		ai->setLocomotorGoalNone();
		ai->destroyPath();
	}

	// add to end of destruction list, in case something is being destroyed and trying to destroy subobjects
	m_objectsToDestroy.push_back(obj);

	// run any on destroy logic internal to the object
	obj->onDestroy();

	// remove wall pieces from the pathfinder
	if( obj->isKindOf( KINDOF_WALK_ON_TOP_OF_WALL ) )
		TheAI->pathfinder()->removeWallPiece( obj );

	//Clean up special power shortcut bars
	if( obj->hasAnySpecialPower() )
	{
		if( obj->isLocallyControlled() )
		{
			TheControlBar->markUIDirty();
		}
	}


}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
Bool inCRCGen = FALSE;

// Recovery-time diagnostic only. Sorted object IDs let a host distinguish
// individual object divergence from a different list order. The regular CRC
// remains the authority for whether recovery can resume.
void privateLanDescribeState(UnsignedInt *out,std::vector<UnsignedInt> &objects)
{
    objects.clear();
    std::map<UnsignedInt,UnsignedInt> objectHashes;
    XferCRC all;
    all.open("privateObjects");
    for(Object *obj=TheGameLogic->getFirstObject();obj;obj=obj->getNextObject())
    {
        all.xferSnapshot(obj);
        if(objectHashes.size()<65536){
            XferCRC one;
            one.open("privateObject");
            one.xferSnapshot(obj);
            one.close();
            objectHashes[(UnsignedInt)obj->getID()]=one.getCRC();
        }
    }
    all.close();out[0]=all.getCRC();
    for(auto &entry:objectHashes){objects.push_back(entry.first);objects.push_back(entry.second);}
    Snapshot *components[]={ThePlayerList,ThePartitionManager,TheAI};
    for(int i=0;i<3;++i){
        XferCRC one;
        one.open("privateComponent");
        one.xferSnapshot(components[i]);
        one.close();
        out[i+1]=one.getCRC();
    }
}
UnsignedInt GameLogic::getCRC( Int mode, AsciiString deepCRCFileName )
{
	if (mode != CRC_RECALC)
		return m_CRC;

	setFPMode();

	LatchRestore<Bool> latch(inCRCGen, !isInGameLogicUpdate());

	XferCRC *xferCRC;
	AsciiString marker;
	if (deepCRCFileName.isNotEmpty())
	{
		xferCRC = NEW XferDeepCRC;
		xferCRC->open(deepCRCFileName.str());
	}
	else
	{
		AsciiString crcName;
#ifdef DEBUG_CRC
		// TheSuperHackers @info helmutbuhler 04/09/2025
		// This allows you to save the binary data that is involved in the crc calculation
		// to a binary file per frame.
		// This was apparently used early in development and isn't that useful, because diffing
		// that binary data is very difficult. The CRC logging is much easier to diff and also more
		// granular than this because it can capture changes between two frames.
		if (isInGameLogicUpdate() && g_keepCRCSaves && m_frame < 5)
		{
			xferCRC = NEW XferDeepCRC;
			crcName.format("logicFrame%d.crc", (m_frame%5));
		}
		else
#endif // DEBUG_CRC
		{
			xferCRC = NEW XferCRC;
			crcName = "lightCRC";
		}
		xferCRC->open(crcName);
	}

	    FILE *checkpointCRCTrace = nullptr;
    char phase[64], dir[1024], tracePath[1200];
    DWORD pl = GetEnvironmentVariableA("GENERALS_RESYNC_TEST_CRC_PHASE", phase, sizeof(phase));
    DWORD dl = GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA", dir, sizeof(dir));
    if (pl && pl < sizeof(phase) && dl && dl < sizeof(dir))
    {
        snprintf(tracePath, sizeof(tracePath), "%s\\crc-%s.txt", dir, phase);
        checkpointCRCTrace = fopen(tracePath, "w");
    }

    // calculate CRCs
	Object *obj;
	DEBUG_ASSERTCRASH(this == TheGameLogic, ("Not in GameLogic"));
	if (isInGameLogicUpdate())
	{
		CRCGEN_LOG(("CRC at start of frame %d is 0x%8.8X", m_frame, xferCRC->getCRC()));
	}

	marker = "MARKER:Objects";
	xferCRC->xferAsciiString(&marker);
	for( obj = m_objList; obj; obj=obj->getNextObject() )
	{
		xferCRC->xferSnapshot( obj ); if (checkpointCRCTrace) fprintf(checkpointCRCTrace, "object %u %08X\n", (unsigned int)obj->getID(), (unsigned int)xferCRC->getCRC());
	}
	if(isInLanGame() && operationSalvageCampaignPreview())
		xferSalvageScenarioState(xferCRC);
	UnsignedInt seed = GetGameLogicRandomSeedCRC();
	if (isInGameLogicUpdate())
	{
		CRCGEN_LOG(("CRC after objects for frame %d is 0x%8.8X", m_frame, xferCRC->getCRC()));
	}

	if (isInGameLogicUpdate())
	{
		CRCGEN_LOG(("RandomSeed: %d", seed));
	}
	if (xferCRC->getXferMode() == XFER_CRC)
	{
		xferCRC->xferUnsignedInt( &seed );
	}
	if (operationSalvageOpeningEnabled())
	{
		marker = "MARKER:SalvageCapture";
		xferCRC->xferAsciiString(&marker);
		for (Object *target = m_objList; target; target = target->getNextObject())
		{
			if (!operationSalvageCaptureTarget(target))
				continue;
			UnsignedInt id = target->getID(), deadline = target->getDisabledUntil(DISABLED_SCRIPT_DISABLED);
			xferCRC->xferUnsignedInt(&id);
			xferCRC->xferUnsignedInt(&deadline);
		}
        marker = "MARKER:SalvageTranquilized";
        xferCRC->xferAsciiString(&marker);
        for(Object *target=m_objList;target;target=target->getNextObject())
        {
            if(!operationSalvageTranquilized(target))continue;
            UnsignedInt id=target->getID(),stun=target->getDisabledUntil(DISABLED_EMP),
                recruit=target->getDisabledUntil(DISABLED_PARALYZED);
            xferCRC->xferUnsignedInt(&id);xferCRC->xferUnsignedInt(&stun);xferCRC->xferUnsignedInt(&recruit);
        }
		marker = "MARKER:SalvageRevive";
		xferCRC->xferAsciiString(&marker);
		for (Object *hero = m_objList; hero; hero = hero->getNextObject())
		{
			if (!hero->isKindOf(KINDOF_HERO) || !operationSalvageParticipant(hero->getControllingPlayer()))
				continue;
			UnsignedInt id = hero->getID(), deadline = hero->getDisabledUntil(DISABLED_PARALYZED);
			Bool down = hero->isDisabledByType(DISABLED_SCRIPT_DISABLED);
			xferCRC->xferUnsignedInt(&id);
			xferCRC->xferBool(&down);
			xferCRC->xferUnsignedInt(&deadline);
		}
	}
	marker = "MARKER:ThePartitionManager";
	xferCRC->xferAsciiString(&marker);
	xferCRC->xferSnapshot( ThePartitionManager ); if (checkpointCRCTrace) fprintf(checkpointCRCTrace, "ThePartitionManager %08X\n", (unsigned int)xferCRC->getCRC());
	if (isInGameLogicUpdate())
	{
		CRCGEN_LOG(("CRC after partition manager for frame %d is 0x%8.8X", m_frame, xferCRC->getCRC()));
	}

#ifdef DEBUG_CRC
	if ((g_crcModuleDataFromClient && !isInGameLogicUpdate()) ||
		(g_crcModuleDataFromLogic && isInGameLogicUpdate()))
	{
		marker = "MARKER:TheModuleFactory";
		xferCRC->xferAsciiString(&marker);
		xferCRC->xferSnapshot( TheModuleFactory );
		if (isInGameLogicUpdate())
		{
			CRCGEN_LOG(("CRC after module factory for frame %d is 0x%8.8X", m_frame, xferCRC->getCRC()));
		}
	}
#endif // DEBUG_CRC

	marker = "MARKER:ThePlayerList";
	xferCRC->xferAsciiString(&marker);
	xferCRC->xferSnapshot( ThePlayerList ); if (checkpointCRCTrace) fprintf(checkpointCRCTrace, "ThePlayerList %08X\n", (unsigned int)xferCRC->getCRC());
	if (isInGameLogicUpdate())
	{
		CRCGEN_LOG(("CRC after PlayerList for frame %d is 0x%8.8X", m_frame, xferCRC->getCRC()));
	}

	marker = "MARKER:TheAI";
	xferCRC->xferAsciiString(&marker);
	xferCRC->xferSnapshot( TheAI ); if (checkpointCRCTrace) fprintf(checkpointCRCTrace, "TheAI %08X\n", (unsigned int)xferCRC->getCRC());
	if (isInGameLogicUpdate())
	{
		CRCGEN_LOG(("CRC after AI for frame %d is 0x%8.8X", m_frame, xferCRC->getCRC()));
	}

	if (xferCRC->getXferMode() == XFER_SAVE)
	{
		marker = "MARKER:GameSave";
		xferCRC->xferAsciiString(&marker);
		TheGameState->friend_xferSaveDataForCRC(xferCRC, SNAPSHOT_DEEPCRC_LOGICONLY);
	}

	    if (checkpointCRCTrace)
    {
        // Independent checksums avoid conflating a prior component's divergence.
        Snapshot *components[] = { ThePartitionManager, ThePlayerList, TheAI };
        const char *names[] = { "partition", "players", "ai" };
        for (int i = 0; i != 3; ++i)
        {
            XferCRC independent;
            independent.open("checkpointComponent");
            independent.xferSnapshot(components[i]);
            independent.close();
            fprintf(checkpointCRCTrace, "independent %s %08X\n", names[i], (unsigned int)independent.getCRC());
        }
        fclose(checkpointCRCTrace);
    }
    xferCRC->close();

	UnsignedInt theCRC = xferCRC->getCRC();

	delete xferCRC;
	xferCRC = nullptr;

	if (isInGameLogicUpdate())
	{
		CRCGEN_LOG(("CRC for frame %d is 0x%8.8X", m_frame, theCRC));
	}
	return theCRC;
}

// ------------------------------------------------------------------------------------------------
void GameLogic::exitGame()
{
	// TheSuperHackers @fix The logic update must not be halted to process the game exit message.
	setGamePaused(FALSE);
	TheScriptEngine->forceUnfreezeTime();
	TheScriptEngine->doUnfreezeTime();

	TheMessageStream->appendMessage(GameMessage::MSG_CLEAR_GAME_DATA);

#ifdef PROFILER_ENABLED
	AsciiString message;
	message.format("GameEnd: %s", TheGlobalData->m_mapName.str());
	PROFILER_MSG(message.str(), message.getLength());
#endif
}

// ------------------------------------------------------------------------------------------------

void GameLogic::quit(Bool toDesktop)
{
	const Bool isNotLoading = (!isLoadingMap() && !isLoadingSave());

	if (isInGame())
	{
		if (isInInteractiveGame())
		{
			if (canOpenQuitMenu())
			{
				ToggleQuitMenu();
				return;
			}

			if (isInMultiplayerGame() && !isInSkirmishGame() && TheGameInfo && !TheGameInfo->isSandbox())
			{
				GameMessage *msg = TheMessageStream->appendMessage(GameMessage::MSG_SELF_DESTRUCT);
				msg->appendBooleanArgument(TRUE);
			}
		}

		if (TheRecorder && TheRecorder->getMode() == RECORDERMODETYPE_RECORD)
		{
			TheRecorder->stopRecording();
		}

		setGamePaused(FALSE);

		if (TheScriptEngine && isNotLoading)
		{
			TheScriptEngine->forceUnfreezeTime();
			TheScriptEngine->doUnfreezeTime();
		}

		if (toDesktop)
		{
			if (isInMultiplayerGame())
			{
				m_quitToDesktopAfterMatch = TRUE;
				if (isNotLoading)
				{
					exitGame();
				}
			}
			else
			{
				if (isNotLoading)
				{
					clearGameData();
				}
			}
		}
		else
		{
			exitGame();
		}
	}

	if (toDesktop)
	{
		if (!isInMultiplayerGame())
		{
			TheGameEngine->setQuitting(TRUE);
		}
	}

	if (TheInGameUI)
	{
		TheInGameUI->setClientQuiet(TRUE);
	}
}

// ------------------------------------------------------------------------------------------------
/** A new GameLogic object has been constructed, therefore create
 * a corresponding drawable and bind them together. */
// ------------------------------------------------------------------------------------------------
void GameLogic::sendObjectCreated( Object *obj )
{
	Drawable *draw = TheThingFactory->newDrawable(obj->getTemplate());

/// @todo COLIN ... shouldn't we have a check here for existing drawable!!!!!

	// bind drawable to object and object to drawable
	bindObjectAndDrawable(obj, draw);

}

// ------------------------------------------------------------------------------------------------
void GameLogic::bindObjectAndDrawable(Object* obj, Drawable* draw)
{
	draw->friend_bindToObject( obj );
	obj->friend_bindToDrawable( draw );
}

// ------------------------------------------------------------------------------------------------
/** Send notification of object destruction. */
// ------------------------------------------------------------------------------------------------
void GameLogic::sendObjectDestroyed( Object *obj )
{
	// Because this implementation is a bridge between the Logic and Interface,
	// we must take extra care to handle such cases as when the system it
	// shutting down.
	if(TheGameClient == nullptr)
		return;

	// destroy the drawable
	Drawable *draw = obj->getDrawable();
	if(draw)
	{
		TheGameClient->destroyDrawable( draw );
	}

	// erase the binding of the drawable to this object
	obj->friend_bindToDrawable( nullptr );

}

// ------------------------------------------------------------------------------------------------
/** Return if the game is paused or not */
// ------------------------------------------------------------------------------------------------
Bool GameLogic::isGamePaused()
{
	return m_gamePaused;
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void GameLogic::setGamePausedInFrame( UnsignedInt frame, Bool disableLogicTimeScale )
{
	if (frame >= m_frame)
	{
		m_pauseFrame = frame;

		if (disableLogicTimeScale)
		{
			m_logicTimeScaleEnabledMemory = TheFramePacer->isLogicTimeScaleEnabled();
			TheFramePacer->enableLogicTimeScale(FALSE);
		}
	}
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void GameLogic::setGamePaused( Bool paused, Bool pauseMusic, Bool pauseInput )
{
	// We need to ignore an unpause called when we are unpaused or else:
	// Mouse is hidden for some reason (script or something)
	// GamePaused
	// Remember that we were hidden
	// Show mouse
	// GameUnpaused
	// Set mouse the way it was

	// Time passes, mouse is unhidden

	// GameUnpaused
	// Set mouse the way it "was" <--- Was counting on right answer being set in Pause.

	pauseGameLogic(paused);
	pauseGameSound(paused);
	pauseGameMusic(paused && pauseMusic);
	pauseGameInput(paused && pauseInput);

	updateDisplayBusyState();
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void GameLogic::pauseGameLogic(Bool paused)
{
	m_gamePaused = paused;

	if (!paused && m_logicTimeScaleEnabledMemory)
	{
		m_logicTimeScaleEnabledMemory = FALSE;
		TheFramePacer->enableLogicTimeScale(TRUE);
	}
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void GameLogic::pauseGameSound(Bool paused)
{
	if(m_pauseSound == paused)
		return;

	m_pauseSound = paused;

	if(paused)
	{
		TheAudio->pauseAudio((AudioAffect)(AudioAffect_All & ~AudioAffect_Music));

#if 0 // Kris added this code some time ago. I'm not sure why -- the pauseAudio should stop the
      // ambients by itself. Everything seems to work fine without it and it's messing up my
      // custom ambient code. Hopefully he can explain it to me, but until he gets back, I'm
      // disabling it. -Ian

		//Stop all ambient sounds!
		Drawable *drawable = TheGameClient->getDrawableList();
		while( drawable )
		{
			drawable->stopAmbientSound();
			drawable = drawable->getNextDrawable();
		}
#endif
	}
	else
	{
		TheAudio->resumeAudio((AudioAffect)(AudioAffect_All & ~AudioAffect_Music));

#if 0
		//Start all ambient sounds!
		Drawable *drawable = TheGameClient->getDrawableList();
		while( drawable )
		{
			drawable->startAmbientSound();
			drawable = drawable->getNextDrawable();
		}
#endif
	}
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void GameLogic::pauseGameMusic(Bool paused)
{
	if(m_pauseMusic == paused)
		return;

	m_pauseMusic = paused;

	if(paused)
	{
		TheAudio->pauseAudio(AudioAffect_Music);
	}
	else
	{
		TheAudio->resumeAudio(AudioAffect_Music);
	}
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void GameLogic::pauseGameInput(Bool paused)
{
	if(m_pauseInput == paused)
		return;

	m_pauseInput = paused;

	TheMouse->onGamePaused(paused);

	if(paused)
	{
		// remember the state of the mouse/input so we can return to the same state once we "unpause"
		m_inputEnabledMemory = TheInGameUI->getInputEnabled();
		m_mouseVisibleMemory = TheMouse->getVisibility();

		// Make sure the mouse is visible and the cursor is an arrow
		TheMouse->setVisibility(TRUE);
		TheMouse->setCursor( Mouse::ARROW );

		// if Input is enabled, disable it
		if(m_inputEnabledMemory)
		{
			TheInGameUI->setInputEnabled(FALSE);
		}
	}
	else
	{
		// set the mouse/input states to what they were before we paused.
		TheMouse->setVisibility(m_mouseVisibleMemory);
		if(m_inputEnabledMemory)
		{
			TheInGameUI->setInputEnabled(TRUE);
		}
	}
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void GameLogic::processProgress(Int playerId, Int percentage)
{
	if(m_loadScreen)
		m_loadScreen->processProgress(playerId, percentage);
	lastHeardFrom(playerId);
}

// ------------------------------------------------------------------------------------------------
/** Whenever we get a progress complete packet for a Net Game,
	* Set a flag that that player is ready */
// ------------------------------------------------------------------------------------------------
void GameLogic::processProgressComplete(Int playerId)
{
	if(playerId < 0 || playerId >= MAX_SLOTS)
	{
		DEBUG_CRASH(("GameLogic::processProgressComplete, Invalid playerid was passed in %d", playerId));
		return;
	}
	if(m_progressComplete[playerId] == TRUE)
	{
		DEBUG_LOG(("GameLogic::processProgressComplete, playerId %d is marked TRUE already yet we're trying to mark him as true again", playerId));
		return;
	}
	DEBUG_LOG(("Progress Complete for Player %d", playerId));
	m_progressComplete[playerId] = TRUE;
	lastHeardFrom(playerId);
}

// ------------------------------------------------------------------------------------------------
/// @TODO: Add check to account for timeouts
// ------------------------------------------------------------------------------------------------
Bool GameLogic::isProgressComplete()
{
	//If we're not in a network game, always return true
	if(!isInMultiplayerGame() || !TheNetwork || m_forceGameStartByTimeOut || GetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE", nullptr, 0))
		return TRUE;

	// Only loop on the Number of players we got in here
	for(Int i =0; i < MAX_SLOTS; ++i)
	{
		if(!m_progressComplete[i])
			return FALSE;
	}
	return TRUE;
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void GameLogic::lastHeardFrom( Int playerId )
{
	if( playerId < 0 || playerId >= MAX_SLOTS)
		return;
	m_progressCompleteTimeout[playerId] = timeGetTime();
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void GameLogic::testTimeOut()
{
	// if everyone is loaded, lets just load the game like normal.
	if(isProgressComplete())
		return;

	Int curTime = timeGetTime();
	// Loop and test everyone in our game.
	for(Int i =0; i < MAX_SLOTS; ++i)
	{
		// If they've completed their progress, ignore them
		if(m_progressComplete[i])
			continue;
		if(	m_progressCompleteTimeout[i] + PROGRESS_COMPLETE_TIMEOUT > curTime )
			return;
	}
	// if we made it this far, that means everyone has timed out.
	m_forceGameStartByTimeOut = TRUE;
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void GameLogic::timeOutGameStart()
{
	DEBUG_LOG(("We got the Force TimeOut Start Message"));
	m_forceGameStartByTimeOut = TRUE;
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void GameLogic::initTimeOutValues()
{
	if (!TheNetwork)
		return;
	for(Int i = 0; i < TheNetwork->getNumPlayers(); ++i)
	{
		m_progressCompleteTimeout[i] = timeGetTime();
	}
}

// ------------------------------------------------------------------------------------------------
/** returns the total number of objects in the world */
// ------------------------------------------------------------------------------------------------
UnsignedInt GameLogic::getObjectCount()
{
	UnsignedInt totalObjects = 0;
	Object *obj;
	for( obj = getFirstObject(); obj; obj = obj->getNextObject() )
	{
		++totalObjects;
	}
	return totalObjects;
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
GhostObjectManager *GameLogic::createGhostObjectManager(bool dummy)
{
	if (dummy)
		return NEW GhostObjectManagerDummy;
	return NEW GhostObjectManager;
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
TerrainLogic *GameLogic::createTerrainLogic()
{
	return NEW TerrainLogic;
}

// ------------------------------------------------------------------------------------------------
void GameLogic::setBuildableStatusOverride(const ThingTemplate* tt, BuildableStatus bs)
{
	if (tt)
	{
		m_thingTemplateBuildableOverrides[tt->getName()] = bs;
	}
}

// ------------------------------------------------------------------------------------------------
Bool GameLogic::findBuildableStatusOverride(const ThingTemplate* tt, BuildableStatus& bs) const
{
	if (tt)
	{
		BuildableMap::const_iterator it = m_thingTemplateBuildableOverrides.find(tt->getName());
		if (it != m_thingTemplateBuildableOverrides.end())
		{
			bs = it->second;
			return true;
		}
	}
	return false;
}

// ------------------------------------------------------------------------------------------------
void GameLogic::setControlBarOverride(const AsciiString& commandSetName, Int slot, ConstCommandButtonPtr commandButton)
{
	char buf[256];
	buf[0] = '0' + slot;
	strcpy(&buf[1], commandSetName.str());
	m_controlBarOverrides[buf] = commandButton;
}

// ------------------------------------------------------------------------------------------------
Bool GameLogic::findControlBarOverride(const AsciiString& commandSetName, Int slot, ConstCommandButtonPtr& commandButton) const
{
	char buf[256];
	buf[0] = '0' + slot;
	strcpy(&buf[1], commandSetName.str());

	ControlBarOverrideMap::const_iterator it = m_controlBarOverrides.find(buf);
	if (it != m_controlBarOverrides.end())
	{
		commandButton = it->second;	// could be null.
		return true;
	}

	// leave commandButton unmodified.
	return false;
}

#ifdef DUMP_PERF_STATS
// ------------------------------------------------------------------------------------------------
void GameLogic::getAIMetricsStatistics( UnsignedInt *numAI, UnsignedInt *numMoving, UnsignedInt *numAttacking, UnsignedInt *numWaitingForPath, UnsignedInt *overallFailedPathfinds )
{
	Object *obj;
	*numAI = 0;
	*numMoving = 0;
	*numAttacking = 0;
	*numWaitingForPath = 0;
	for( obj = getFirstObject(); obj; obj = obj->getNextObject() )
	{
		AIUpdateInterface *ai = obj->getAI();
		if( ai )
		{
			(*numAI)++;

			if( ai->isMoving() )
			{
				(*numMoving)++;
			}
			if( ai->isWaitingForPath() )
			{
				(*numWaitingForPath)++;
			}
			if( ai->isAttacking() )
			{
				(*numAttacking)++;
			}
		}
	}
	*overallFailedPathfinds = m_overallFailedPathfinds;
}
#endif

// ------------------------------------------------------------------------------------------------
/** Light CRC */
// ------------------------------------------------------------------------------------------------
void GameLogic::crc( Xfer *xfer )
{

}

// ------------------------------------------------------------------------------------------------
/** Given a string name, find the object TOC entry (if any) associated with it */
// ------------------------------------------------------------------------------------------------
GameLogic::ObjectTOCEntry *GameLogic::findTOCEntryByName( AsciiString name )
{

	for( ObjectTOCListIterator it = m_objectTOC.begin(); it != m_objectTOC.end(); ++it )
		if( (*it).name == name )
			return &(*it);

	return nullptr;

}

// ------------------------------------------------------------------------------------------------
/** Given a object TOC identifier, find the object TOC if any */
// ------------------------------------------------------------------------------------------------
GameLogic::ObjectTOCEntry *GameLogic::findTOCEntryById( UnsignedShort id )
{

	for( ObjectTOCListIterator it = m_objectTOC.begin(); it != m_objectTOC.end(); ++it )
		if( (*it).id == id )
			return &(*it);

	return nullptr;

}

// ------------------------------------------------------------------------------------------------
/** Add an object TOC entry */
// ------------------------------------------------------------------------------------------------
void GameLogic::addTOCEntry( AsciiString name, UnsignedShort id )
{

	ObjectTOCEntry tocEntry;
	tocEntry.name = name;
	tocEntry.id = id;
	m_objectTOC.push_back( tocEntry );

}

// ------------------------------------------------------------------------------------------------
/** Xfer object table of contents */
// ------------------------------------------------------------------------------------------------
void GameLogic::xferObjectTOC( Xfer *xfer )
{

	// version
	const XferVersion currentVersion = 1;
	XferVersion version = currentVersion;
	xfer->xferVersion( &version, currentVersion );

	// clear our current table of contents
	m_objectTOC.clear();

	// xfer the table
	UnsignedInt tocCount = 0;
	if( xfer->getXferMode() == XFER_SAVE )
	{
		AsciiString templateName;

		// generate a new TOC based on the objects that are in the map
		for( Object *obj = getFirstObject(); obj; obj = obj->getNextObject() )
		{

			// get the name we're working with
			templateName = obj->getTemplate()->getName();

			// if is this object name already in the TOC, skip it
			if( findTOCEntryByName( templateName ) != nullptr )
				continue;

			// add this entry to the TOC
			addTOCEntry( obj->getTemplate()->getName(), ++tocCount );

		}

		// xfer entries in the TOC
		xfer->xferUnsignedInt( &tocCount );

		// xfer each TOC entry
		ObjectTOCListIterator it;
		ObjectTOCEntry *tocEntry;
		for( it = m_objectTOC.begin(); it != m_objectTOC.end(); ++it )
		{

			// get this toc entry
			tocEntry = &(*it);

			// xfer the name
			xfer->xferAsciiString( &tocEntry->name );

			// xfer the paired id
			xfer->xferUnsignedShort( &tocEntry->id );

		}

	}
	else
	{
		AsciiString templateName;
		UnsignedShort id;

		// how many entries are we going to read
		xfer->xferUnsignedInt( &tocCount );

		// read all the entries
		for( UnsignedInt i = 0; i < tocCount; ++i )
		{

			// read the name
			xfer->xferAsciiString( &templateName );

			// read the id
			xfer->xferUnsignedShort( &id );

			// add this to the TOC
			addTOCEntry( templateName, id );

		}

	}

}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
void GameLogic::prepareLogicForObjectLoad()
{

	//
	// this is a band-aid :(
	// when loading from a map file, objects were created for the bridges, towers, walls etc.
	// since we're going to load that data from the save game file we will destroy any of
	// those bridge objects and tower objects so that we can create them from the save data
	//
	Object *obj, *next;
	for( obj = getFirstObject(); obj; obj = next )
	{

		// get next
		next = obj->getNextObject();

		// is this a bridge object?
		if( obj->isKindOf( KINDOF_BRIDGE ) )
		{
			Bridge *bridge = TheTerrainLogic->findBridgeAt( obj->getPosition() );

			// sanity
			DEBUG_ASSERTCRASH( bridge, ("GameLogic::prepareLogicForObjectLoad - Unable to find bridge" ));

			// get the old object that is in the bridge info
			const BridgeInfo *bridgeInfo = bridge->peekBridgeInfo();
			Object *oldObject = findObjectByID( bridgeInfo->bridgeObjectID );
			DEBUG_ASSERTCRASH( oldObject, ("GameLogic::prepareLogicForObjectLoad - Unable to find old bridge object") );
			DEBUG_ASSERTCRASH( oldObject == obj, ("GameLogic::prepareLogicForObjectLoad - obj != oldObject") );

			//
			// destroy the 4 towers that are attached to this old object (they will be loaded from
			// the save game file
			//
			Object *oldTower;
			for( Int i = 0; i < BRIDGE_MAX_TOWERS; ++i )
			{

				oldTower = findObjectByID( bridgeInfo->towerObjectID[ i ] );
				if (oldTower) {
					destroyObject( oldTower );
				}

			}

			// destroy the old bridge object
			destroyObject( oldObject );

		}
		else if( obj->isKindOf( KINDOF_WALK_ON_TOP_OF_WALL ) )
		{

			// destroy walk on top of wall things too
			destroyObject( obj );

		}

	}

	// process the destruction of these objects immediately before we proceed with the load process
	processDestroyList();

	// there should be no objects anywhere
	DEBUG_ASSERTCRASH( getFirstObject() == nullptr,
										 ("GameLogic::prepareLogicForObjectLoad - There are still objects loaded in the engine, but it should be empty (Top is '%s')",
										 getFirstObject()->getTemplate()->getName().str()) );

}

// ------------------------------------------------------------------------------------------------
/** Load/Save game logic to xfer
	*	Version Info:
	* 1: Initial version
	* 2: Added m_isScoringEnabled flag (BGC)
	* 3: Added polygon triggers (CBD)
	* 4: Added block markers around object data, no version checking is done and therefore
	*		 this version breaks compatibility with previous versions. (CBD)
	* 5: Added xfering the BuildAssistant's sell list.
	* 9: Added m_rankPointsToAddAtGameStart, or else on a load game, your RestartGame button will forget your exp
  * 10: xfer m_superweaponRestriction
  * 11: TheSuperHackers @fix Save objects in reverse order so they load in correct order
	*/
// ------------------------------------------------------------------------------------------------
namespace {
struct CheckpointUpdateEntry
{
    ObjectID owner;
    UnsignedInt moduleIndex;
    UnsignedInt priority;
};
// No serialized pointers: these identifiers are resolved after the world has been loaded.
static std::vector<CheckpointUpdateEntry> checkpointUpdateOrder;
static bool checkpointUpdateOrderPending = false;
}
void GameLogic::xfer( Xfer *xfer )
{

	// version
#if RETAIL_COMPATIBLE_XFER_SAVE
	const XferVersion ordinaryVersion = 10;
#else
	const XferVersion ordinaryVersion = 11;
#endif
	    const bool checkpoint = (GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER", nullptr, 0) != 0 || (!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PRODUCTION_XFER",nullptr,0) && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA", nullptr, 0) != 0 && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_FRAME", nullptr, 0) != 0));
    const bool salvageCheckpoint=checkpoint && isInLanGame() && operationSalvageCampaignPreview();
    const XferVersion currentVersion = salvageCheckpoint ? 21 : checkpoint ? 12 : ordinaryVersion;
    if (xfer->getXferMode() == XFER_LOAD)
    {
        checkpointUpdateOrder.clear();
        checkpointUpdateOrderPending = false;
    }
    XferVersion version = currentVersion;
	xfer->xferVersion( &version, currentVersion );

	// logic frame number
	xfer->xferUnsignedInt( &m_frame );

	//
	// note that we do not do the id counter here, we did it in the game state block because
	// it's important to do that part very early in the load process
	//
	// !!!DON'T DO THIS!!! ----> xfer->xferObjectID( &m_nextObjectID ); <---- !!!DON'T DO THIS!!!

	//
	// xfer a table of contents that contains thing template and identifier pairs.  this
	// table of contents is good for this save file only as unique numbers are only
	// generated and stored for the actual things that are on this map
	//
	xferObjectTOC( xfer );

	// when loading, we need to clean up bridges and get them ready for a load
	if( xfer->getXferMode() == XFER_LOAD )
		prepareLogicForObjectLoad();

	// object count
	UnsignedInt objectCount = getObjectCount();
	xfer->xferUnsignedInt( &objectCount );

	// object data
	Object *obj;
	ObjectTOCEntry *tocEntry;
	if( xfer->getXferMode() == XFER_SAVE )
	{
#if !RETAIL_COMPATIBLE_XFER_SAVE
		// TheSuperHackers @fix bobtista 07/03/2026 Save objects in reverse order (newest first)
		// so they load in the correct order (oldest objects at head of list).
		Object *lastObj = nullptr;
		for( obj = getFirstObject(); obj; obj = obj->getNextObject() )
			lastObj = obj;

		for( obj = lastObj; obj; obj = obj->getPrevObject() )
#else
		for( obj = getFirstObject(); obj; obj = obj->getNextObject() )
#endif
		{

			// get the object TOC entry for this template
			tocEntry = findTOCEntryByName( obj->getTemplate()->getName() );
			if( tocEntry == nullptr )
			{

				DEBUG_CRASH(( "GameLogic::xfer - Object TOC entry not found for '%s'", obj->getTemplate()->getName().str() ));
				throw SC_INVALID_DATA;

			}

			// transfer TOC id entry
			xfer->xferUnsignedShort( &tocEntry->id );

			// begin a block of data
			xfer->beginBlock();

			// write object data
			xfer->xferSnapshot( obj );

			// end a block of data
			xfer->endBlock();

		}

	}
	else
	{
		Team *defaultTeam = ThePlayerList->getNeutralPlayer()->getDefaultTeam();
		const ThingTemplate *thingTemplate;

        // Test-only trace: compare the snapshot roster against objects actually created.
        const bool auditLoad = version >= 12 &&
            GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA", nullptr, 0) &&
            GetEnvironmentVariableA("GENERALS_RESYNC_TEST_OBJECT_LOAD_AUDIT", nullptr, 0);
        if (auditLoad)
            fprintf(stderr,"RECOVERY_LOAD_AUDIT_BEGIN saved_count=%u initial_count=%u next_id=%u\n",
                (unsigned)objectCount,(unsigned)getObjectCount(),(unsigned)m_nextObjID);
		// read all objects
		Int objectDataSize;
		UnsignedShort tocID;
		ObjectTOCEntry *tocEntry;
		for( UnsignedInt i = 0; i < objectCount; ++i )
		{

			// read toc entry identifier
			xfer->xferUnsignedShort( &tocID );

			// find Object TOC entry with this identifier
			tocEntry = findTOCEntryById( tocID );
			if( tocEntry == nullptr )
			{

				DEBUG_CRASH(( "GameLogic::xfer - No TOC entry match for id '%d'", tocID ));
				throw SC_INVALID_DATA;

			}

			// a block of data has begun
			objectDataSize = xfer->beginBlock();

			// find matching thing template
			thingTemplate = TheThingFactory->findTemplate( tocEntry->name );
			if( thingTemplate == nullptr )
			{

				DEBUG_CRASH(( "GameLogic::xfer - Unrecognized thing template name '%s', skipping.  ENGINEERS - Are you *sure* it's OK to be ignoring this object from the save file???  Think hard about it!",
											tocEntry->name.str() ));
				xfer->skip( objectDataSize );
				continue;

			}

            const UnsignedInt beforeCount = auditLoad ? getObjectCount() : 0;
			// create new object
			obj = TheThingFactory->newObject( thingTemplate, defaultTeam );
            const ObjectID temporaryID = auditLoad ? obj->getID() : INVALID_ID;
            const UnsignedInt afterCreate = auditLoad ? getObjectCount() : 0;

			// xfer the rest of the object data
			xfer->xferSnapshot( obj );
            if (auditLoad)
            {
                const UnsignedInt afterXfer = getObjectCount();
                if (afterCreate != beforeCount + 1 || afterXfer != afterCreate)
                    fprintf(stderr,"RECOVERY_LOAD_SIDE_EFFECT index=%u name=%s temp_id=%u saved_id=%u before=%u created=%u transferred=%u\n",
                        (unsigned)i,thingTemplate->getName().str(),(unsigned)temporaryID,(unsigned)obj->getID(),
                        (unsigned)beforeCount,(unsigned)afterCreate,(unsigned)afterXfer);
                if (obj->getID() >= temporaryID)
                    fprintf(stderr,"RECOVERY_LOAD_UNEXPECTED_ID index=%u name=%s id=%u temporary=%u\n",
                        (unsigned)i,thingTemplate->getName().str(),(unsigned)obj->getID(),(unsigned)temporaryID);
            }

			// end of block of data (not necessary in a load, but looks symettrically nice)
			xfer->endBlock();

			// special case for wall pieces, need to add them to the pathfinder
			if( obj->isKindOf( KINDOF_WALK_ON_TOP_OF_WALL ) )
				TheAI->pathfinder()->addWallPiece( obj );

		}

        const UnsignedInt restoredCount = version >= 12 ? getObjectCount() : 0;
        if (auditLoad)
            fprintf(stderr,"RECOVERY_LOAD_AUDIT_END saved_count=%u actual_count=%u next_id=%u\n",
                (unsigned)objectCount,(unsigned)restoredCount,(unsigned)m_nextObjID);
        // A private checkpoint describes the complete object roster. If load
        // side-effects created or dropped any object, fail before postprocess.
        if (version >= 12 && restoredCount != objectCount)
        {
            fprintf(stderr,"RECOVERY_OBJECT_COUNT_INVALID saved=%u restored=%u\n",
                (unsigned)objectCount,(unsigned)restoredCount);
            throw SC_INVALID_DATA;
        }

		// TheSuperHackers @fix bobtista 07/03/2026 Reverse object list after load.
		// Objects are prepended during creation, which reverses the saved order.
		// Version 11+ saves in reverse order so they load in the correct order.
		if ( version <= 10 )
		{
			Object *prev = nullptr;
			Object *current = m_objList;
			Object *next = nullptr;
			while ( current != nullptr )
			{
				next = current->getNextObject();
				current->friend_setNextObject( prev );
				current->friend_setPrevObject( next );
				prev = current;
				current = next;
			}
			m_objList = prev;
		}

	}

	// campaign info
	xfer->xferSnapshot( TheCampaignManager );

	// cave system info
	xfer->xferSnapshot( TheCaveSystem );

	// is scoring enabled
	if( version >= 2 )
		xfer->xferBool(&m_isScoringEnabled);

	// polygon triggers
	if( version >= 3 )
	{
		PolygonTrigger *poly;

		// count the number of polygon triggers we have
		UnsignedInt triggerCount = 0;
		for( poly = PolygonTrigger::getFirstPolygonTrigger(); poly; poly = poly->getNext() )
			triggerCount++;

		// sanity count
		UnsignedInt sanityTriggerCount = triggerCount;

		// xfer count
		xfer->xferUnsignedInt( &triggerCount );

		//
		// since the save game loaded should have exactly the same number of polygon triggers
		// in it that we did from loading the map this is just a sanity check here
		//
		if( sanityTriggerCount != triggerCount )
		{

			DEBUG_CRASH(( "GameLogic::xfer - Polygon trigger count mismatch.  Save file has a count of '%d', but map had '%d' triggers",
										sanityTriggerCount, triggerCount ));
			throw SC_INVALID_DATA;

		}

		// xfer each of the polygon triggers
		if( xfer->getXferMode() == XFER_SAVE )
		{
			Int triggerID;

			for( poly = PolygonTrigger::getFirstPolygonTrigger(); poly; poly = poly->getNext() )
			{

				// write polygon ID
				triggerID = poly->getID();
				xfer->xferInt( &triggerID );

				// xfer polygon data
				xfer->xferSnapshot( poly );

			}

		}
		else
		{
			Int triggerID;

			// loop through all triggers
			for( UnsignedInt i = 0; i < triggerCount; ++i )
			{

				// read ID
				xfer->xferInt( &triggerID );

				// find this polygon trigger
				poly = PolygonTrigger::getPolygonTriggerByID( triggerID );

				// sanity
				if( poly == nullptr )
				{

					DEBUG_CRASH(( "GameLogic::xfer - Unable to find polygon trigger with id '%d'",
												triggerID ));
					throw SC_INVALID_DATA;

				}

				// xfer polygon data
				xfer->xferSnapshot( poly );

			}

			//
			// force a recalculation of the pathfinding cause some of these polygon triggers
			// are water which can move during run-time, and therefore affecting the area
			// that objects can move on. Also, map objects need recalculation. jba.
			//
			TheAI->pathfinder()->newMap();

		}

	}

	// note that version=4 is the same as version=3
	if (version >= 5)
	{
		xfer->xferInt(&m_rankLevelLimit);
	}

	if (version>=6) {
		// We need the list of buildings in process of being sold.
		TheBuildAssistant->xferTheSellList(xfer);
	}

	if (version >= 7)
	{
		if( xfer->getXferMode() == XFER_SAVE )
		{
			for (BuildableMap::const_iterator it = m_thingTemplateBuildableOverrides.begin(); it != m_thingTemplateBuildableOverrides.end(); ++it )
			{
				AsciiString name = it->first;
				BuildableStatus bs = it->second;
				xfer->xferAsciiString(&name);
				xfer->xferUser(&bs, sizeof(bs));
			}
			AsciiString empty;
			xfer->xferAsciiString(&empty);
		}
		else if (xfer->getXferMode() == XFER_LOAD)
		{
			if (m_thingTemplateBuildableOverrides.empty() == false)
			{
				DEBUG_CRASH(( "GameLogic::xfer - m_thingTemplateBuildableOverrides should be empty, but is not"));
				throw SC_INVALID_DATA;
			}

			for (;;)
			{
				AsciiString name;
				xfer->xferAsciiString(&name);
				if (name.isEmpty())
					break;
				BuildableStatus bs;
				xfer->xferUser(&bs, sizeof(bs));
				m_thingTemplateBuildableOverrides[name] = bs;
			}
		}
	}

	if (version >= 8)
	{
		xfer->xferBool(&m_showBehindBuildingMarkers);
		xfer->xferBool(&m_drawIconUI);
		xfer->xferBool(&m_showDynamicLOD);
		xfer->xferInt(&m_scriptHulkMaxLifetimeOverride);

		if( xfer->getXferMode() == XFER_SAVE )
		{
			for (ControlBarOverrideMap::const_iterator it = m_controlBarOverrides.begin(); it != m_controlBarOverrides.end(); ++it )
			{
				AsciiString name = it->first;
				AsciiString value = it->second ? it->second->getName() : AsciiString::TheEmptyString;
				xfer->xferAsciiString(&name);
				xfer->xferAsciiString(&value);
			}
			AsciiString empty;
			xfer->xferAsciiString(&empty);
		}
		else if (xfer->getXferMode() == XFER_LOAD)
		{
			if (m_controlBarOverrides.empty() == false)
			{
				DEBUG_CRASH(( "GameLogic::xfer - m_controlBarOverrides should be empty, but is not"));
				throw SC_INVALID_DATA;
			}

			for (;;)
			{
				AsciiString name;
				xfer->xferAsciiString(&name);
				if (name.isEmpty())
					break;
				AsciiString value;
				xfer->xferAsciiString(&value);
				ConstCommandButtonPtr button = nullptr;
				if (value.isNotEmpty())
				{
					button = TheControlBar->findCommandButton(value);
					DEBUG_ASSERTCRASH(button != nullptr, ("Could not find button %s",value.str()));
				}
				m_controlBarOverrides[name] = button;
			}
		}
	}

	if (version >= 9)
	{
		xfer->xferInt(&m_rankPointsToAddAtGameStart);
	}

  if ( version >= 10 )
  {
    xfer->xferUnsignedShort( &m_superweaponRestriction );
  }
  else if ( xfer->getXferMode() == XFER_LOAD )
  {
    m_superweaponRestriction = 0;
  }

    // version 12: the heap layout itself determines ordering of equal-priority updates.
    // Rebuilding it from the object list can assign random values to different objects.
    if (version >= 12)
    {
        UnsignedInt count = (UnsignedInt)m_sleepyUpdates.size();
        xfer->xferUnsignedInt(&count);
        if (count > 1000000) throw SC_INVALID_DATA;
        if (xfer->getXferMode() == XFER_SAVE)
        {
            for (UnsignedInt i = 0; i < count; ++i)
            {
                UpdateModulePtr update = m_sleepyUpdates[i];
                const Object *owner = update->friend_getObject();
                if (!owner) throw SC_INVALID_DATA;
                CheckpointUpdateEntry entry = { owner->getID(), 0, update->friend_getPriority() };
                BehaviorModule **module = owner->getBehaviorModules();
                for (; *module; ++module, ++entry.moduleIndex)
                    if ((*module)->getUpdate() == update) break;
                if (!*module) throw SC_INVALID_DATA;
                xfer->xferObjectID(&entry.owner);
                xfer->xferUnsignedInt(&entry.moduleIndex);
                xfer->xferUnsignedInt(&entry.priority);
            }
        }
        else
        {
            checkpointUpdateOrder.resize(count);
            for (UnsignedInt i = 0; i < count; ++i)
            {
                CheckpointUpdateEntry &entry = checkpointUpdateOrder[i];
                xfer->xferObjectID(&entry.owner);
                xfer->xferUnsignedInt(&entry.moduleIndex);
                xfer->xferUnsignedInt(&entry.priority);
            }
            checkpointUpdateOrderPending = true;
        }
    }
    if(version>=13)
        xferSalvageScenarioState(xfer,version>=14,version>=15,version>=16,version>=17,version>=18,version>=19,version>=20,version>=21);
    else if(salvageCheckpoint && xfer->getXferMode()==XFER_LOAD)
        throw SC_INVALID_DATA; // Older USA05 snapshots omit simulation-critical patrol state.
}

// ------------------------------------------------------------------------------------------------
/** Load post process entry point */
// ------------------------------------------------------------------------------------------------
extern ObjectID privateLanLoadedObjectIDCounter();
void GameLogic::loadPostProcess()
{

	//
	// the act of loading objects can (theoretically) as a side effect create other objects,
	// our m_nextObjID that we maintain to give objects unique ID is also continually
	// climbing higher and higher due to us allocating objects during load (even though
	// those objects have their ids overwritten with data from the file.  To prevent the
	// m_nextObjID from getting un-necessarily high we will set it to the next available
	// id from the objects that are now in the world and actually in use
	//
	m_nextObjID = INVALID_ID;
	Object *obj;
	for( obj = getFirstObject(); obj; obj = obj->getNextObject() )
		if( obj->getID() >= m_nextObjID )
            m_nextObjID = (ObjectID)((UnsignedInt)obj->getID() + 1);

    if (checkpointUpdateOrderPending)
    {
        const ObjectID savedCounter = privateLanLoadedObjectIDCounter();
        if (savedCounter == INVALID_ID || savedCounter < m_nextObjID)
        {
            fprintf(stderr,"RECOVERY_OBJECT_ID_INVALID saved=%u in_use_next=%u\n",(unsigned)savedCounter,(unsigned)m_nextObjID);
            if (GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA", nullptr, 0) &&
                GetEnvironmentVariableA("GENERALS_RESYNC_TEST_OBJECT_LOAD_AUDIT", nullptr, 0))
                for (Object *unexpected = getFirstObject(); unexpected; unexpected = unexpected->getNextObject())
                    if (unexpected->getID() >= savedCounter)
                        fprintf(stderr,"RECOVERY_UNSAVED_OBJECT id=%u name=%s\n",
                            (unsigned)unexpected->getID(),unexpected->getTemplate()->getName().str());
            throw SC_INVALID_DATA;
        }
        if (GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA", nullptr, 0))
            fprintf(stderr,"RECOVERY_OBJECT_ID_COUNTER saved=%u in_use_next=%u\n",(unsigned)savedCounter,(unsigned)m_nextObjID);
        m_nextObjID=savedCounter;
    }

	// blow away the sleepy update and normal update module lists
	for (std::vector<UpdateModulePtr>::iterator it = m_sleepyUpdates.begin(); it != m_sleepyUpdates.end(); ++it)
	{
		(*it)->friend_setIndexInLogic(-1);
	}
	m_sleepyUpdates.clear();
#ifdef ALLOW_NONSLEEPY_UPDATES
	m_normalUpdates.clear();
#else
	UnsignedInt now = getFrame();
	if (now == 0)
		now = 1;
#endif

	// go through all objects, examine each update module and put it on the appropriate update list
	for( obj = getFirstObject(); obj; obj = obj->getNextObject() )
	{

		// get the update list of modules for this object
		for( BehaviorModule** b = obj->getBehaviorModules(); *b; ++b )
		{
#ifdef DIRECT_UPDATEMODULE_ACCESS
			// evil, but necessary at this point. (srj)
			UpdateModulePtr u = (UpdateModulePtr)((*b)->getUpdate());
#else
			UpdateModulePtr u = (*b)->getUpdate();
#endif
			if (!u)
				continue;

			DEBUG_ASSERTCRASH(u->friend_getIndexInLogic() == -1, ("Hmm, expected index to be -1 here"));

			// check each update module
			UnsignedInt when = u->friend_getNextCallFrame();
#ifdef ALLOW_NONSLEEPY_UPDATES
			if( when == 0 )
			{
				// zero if the magic value for "never sleeps"
				m_normalUpdates.push_back(u);
			}
			else
#else
			// note that 'when' will only be zero for legacy save files.
			if (when == 0)
				u->friend_setNextCallFrame(now);
#endif
			{
				m_sleepyUpdates.push_back(u);
				u->friend_setIndexInLogic(m_sleepyUpdates.size() - 1);
			}

		}

	}

	// re-sort the priority queue all at once now that all modules are on it
	remakeSleepyUpdate();
    if (checkpointUpdateOrderPending)
    {
        checkpointUpdateOrderPending = false;
        if (checkpointUpdateOrder.size() != m_sleepyUpdates.size()){
            fprintf(stderr,"RECOVERY_HEAP_SIZE saved=%u rebuilt=%u\n",(unsigned)checkpointUpdateOrder.size(),(unsigned)m_sleepyUpdates.size());
            throw SC_INVALID_DATA;
        }
        std::vector<UpdateModulePtr> restored;
        restored.reserve(checkpointUpdateOrder.size());
        std::vector<bool> seen(m_sleepyUpdates.size(), false);
        for (const CheckpointUpdateEntry &entry : checkpointUpdateOrder)
        {
            Object *owner = findObjectByID(entry.owner);
            if (!owner){fprintf(stderr,"RECOVERY_HEAP_OWNER id=%u\n",(unsigned)entry.owner);throw SC_INVALID_DATA;}
            BehaviorModule **module = owner->getBehaviorModules();
            UnsignedInt i = 0;
            while (*module && i < entry.moduleIndex) { ++module; ++i; }
            if (!*module){fprintf(stderr,"RECOVERY_HEAP_MODULE owner=%u module=%u\n",(unsigned)entry.owner,entry.moduleIndex);throw SC_INVALID_DATA;}
#ifdef DIRECT_UPDATEMODULE_ACCESS
            UpdateModulePtr update = (UpdateModulePtr)((*module)->getUpdate());
#else
            UpdateModulePtr update = (*module)->getUpdate();
#endif
            if (!update){fprintf(stderr,"RECOVERY_HEAP_TYPE owner=%u module=%u\n",(unsigned)entry.owner,entry.moduleIndex);throw SC_INVALID_DATA;}
            int oldIndex = update->friend_getIndexInLogic();
            if (oldIndex < 0 || (size_t)oldIndex >= seen.size() || seen[oldIndex] ||
                m_sleepyUpdates[oldIndex] != update){fprintf(stderr,"RECOVERY_HEAP_INDEX owner=%u module=%u old=%d\n",(unsigned)entry.owner,entry.moduleIndex,oldIndex);throw SC_INVALID_DATA;}
            seen[oldIndex] = true;
            update->friend_setNextCallFrame(entry.priority >> 2);
            if (update->friend_getPriority() != entry.priority){fprintf(stderr,"RECOVERY_HEAP_PRIORITY owner=%u module=%u saved=%u actual=%u\n",(unsigned)entry.owner,entry.moduleIndex,entry.priority,update->friend_getPriority());throw SC_INVALID_DATA;}
            if (!restored.empty() && isLowerPriority(restored[(restored.size()-1)/2], update)){
                fprintf(stderr,"RECOVERY_HEAP_ORDER owner=%u module=%u pos=%u saved=%u parent=%u\n",(unsigned)entry.owner,entry.moduleIndex,(unsigned)restored.size(),entry.priority,restored[(restored.size()-1)/2]->friend_getPriority());
                throw SC_INVALID_DATA;
            }
            restored.push_back(update);
        }
        m_sleepyUpdates.swap(restored);
        for (size_t i = 0; i < m_sleepyUpdates.size(); ++i)
            m_sleepyUpdates[i]->friend_setIndexInLogic((Int)i);
        checkpointUpdateOrder.clear();
    }

}

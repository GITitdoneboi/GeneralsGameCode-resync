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
#include "Common/SalvageTelemetry.h"	// This must go first in EVERY cpp file in the GameEngine
#include "Common/SalvageTrafficRecorder.h"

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
#include "GameLogic/Module/RailroadGuideAIUpdate.h"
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
    const char *collector,*infantry,*rocket,*guard,*tank,*light,*hacker,*extraVehicle,*advancedVehicle,*rareVehicle;
    Int collectorsPerSupply;
};
static const SalvageEnemyArmy &salvageEnemyArmy(const Player *owner)
{
    static const SalvageEnemyArmy usa={
        "AmericaCommandCenter","AmericaVehicleDozer","AmericaSupplyCenter","AmericaPowerPlant",
        "AmericaBarracks","AmericaWarFactory","AmericaPatriotBattery","AmericaStrategyCenter",
        "AmericaAirfield","AmericaSupplyDropZone","AmericaVehicleChinook","AmericaInfantryRanger",
        "AmericaInfantryMissileDefender","AmericaInfantryPathfinder","AmericaTankCrusader","AmericaVehicleHumvee",nullptr,
        "AmericaTankAvenger","AmericaVehicleTomahawk","AmericaTankPaladin",2};
    static const SalvageEnemyArmy china={
        "ChinaCommandCenter","ChinaVehicleDozer","ChinaSupplyCenter","ChinaPowerPlant",
        "ChinaBarracks","ChinaWarFactory","ChinaGattlingCannon","ChinaPropagandaCenter",
        "ChinaAirfield",nullptr,"ChinaVehicleSupplyTruck","ChinaInfantryRedguard",
        "ChinaInfantryTankHunter","ChinaInfantryTankHunter","ChinaTankBattleMaster","ChinaTankGattling","ChinaInfantryHacker",
        "ChinaTankDragon","ChinaTankOverlord",nullptr,2};
    static const SalvageEnemyArmy gla={
        "GLACommandCenter","GLAInfantryWorker","GLASupplyStash",nullptr,
        "GLABarracks","GLAArmsDealer","GLAStingerSite","GLAPalace",
        nullptr,"GLABlackMarket","GLAInfantryWorker","GLAInfantryRebel",
        "GLAInfantryTunnelDefender","GLAInfantryTunnelDefender","GLATankScorpion","GLAVehicleTechnical",nullptr,
        "GLAVehicleQuadCannon","GLAVehicleRocketBuggy",nullptr,4};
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
    Real trafficOffset=0; UnsignedInt trafficUntil=0,trafficFrame=0;
    ObjectID passTarget=INVALID_ID;
    Int passPhase=0,passSide=0;
    Real passOffset=0;
    UnsignedInt passStart=0,clearSince=0,retryAfter=0,trafficWait=0;
};
static std::vector<std::vector<Coord3D>> salvageRoadRoutes;
static std::vector<SalvageRoadAgent> salvageRoadAgents;
bool salvageTelemetryPatrol(unsigned objectId, int &route, int &next, int &direction,
                            unsigned &lastProgress, unsigned &trafficWait, bool &truncated,
                            bool *ordered)
{
    unsigned scanned=0;
    for(const auto &agent:salvageRoadAgents)
    {
        if(scanned++==8192){truncated=true;break;}
        if((unsigned)agent.id==objectId)
        {
            route=agent.route;next=agent.next;direction=agent.direction;
            lastProgress=agent.lastProgress;trafficWait=agent.trafficWait;
            if(ordered)*ordered=agent.ordered;
            return true;
        }
    }
    return false;
}
static bool salvageRoadAgentAssigned(ObjectID id)
{
	for (const auto &agent : salvageRoadAgents)
		if (agent.id == id)
			return true;
	return false;
}
static UnsignedInt salvageBuildRetryFrame[13]={};
static UnsignedInt salvageTrainNextFrame=0;
static UnsignedInt salvageNextTrainAfter(UnsignedInt frame)
{
    const UnsignedInt first=60*LOGICFRAMES_PER_SECOND;
    const UnsignedInt interval=300*LOGICFRAMES_PER_SECOND;
    return frame<first?first:first+((frame-first)/interval+1)*interval;
}
static void privateSalvageTrainTrace(const char *action,Object *train)
{
    AsciiString path=TheGlobalData->getPath_UserData();path.concat("salvage-train-schedule.tsv");
    if(FILE *out=fopen(path.str(),"a"))
    {
        fseek(out,0,SEEK_END);
        if(ftell(out)==0)fprintf(out,"frame\taction\tobject_id\tx\ty\tnext_frame\n");
        fprintf(out,"%u\t%s\t%u\t%.1f\t%.1f\t%u\n",TheGameLogic->getFrame(),action,
            train?(unsigned)train->getID():0,train?(double)train->getPosition()->x:-1.0,
            train?(double)train->getPosition()->y:-1.0,salvageTrainNextFrame);
        fclose(out);
    }
}
void privateSalvageTrainTick()
{
    if(!TheGlobalData || !TheGameLogic || !ThePlayerList || !TheThingFactory ||
       !TheGlobalData->m_mapName.endsWithNoCase("Maps\\MD_CHI05\\MD_CHI05.map"))
        return;
    if(!operationSalvageOpeningEnabled() || !TheGameLogic->isInLanGame())
        return;
    const UnsignedInt frame=TheGameLogic->getFrame();
    if(!salvageTrainNextFrame)
        salvageTrainNextFrame=60*LOGICFRAMES_PER_SECOND;
    if(frame<salvageTrainNextFrame)
        return;
    Player *neutral=ThePlayerList->getNeutralPlayer();
    if(!neutral)
        return;
    const ThingTemplate *trainTemplate=TheThingFactory->findTemplate(AsciiString("TrainEngine"));
    if(!trainTemplate)
    {
        privateSalvageTrainTrace("template_missing",nullptr);
        salvageTrainNextFrame=frame+300*LOGICFRAMES_PER_SECOND;
        return;
    }
    Object *existing=nullptr;
    for(Object *object=TheGameLogic->getFirstObject();object;object=object->getNextObject())
    {
        if(!object->isDestroyed() && !object->isEffectivelyDead() &&
           object->getTemplate()->getName().compareNoCase("TrainEngine")==0)
        {existing=object;break;}
    }
    if(existing)
    {
        static const NameKeyType railroadKey=NAMEKEY("RailroadBehavior");
        RailroadBehavior *railroad=static_cast<RailroadBehavior*>(existing->findUpdateModule(railroadKey));
        if(railroad)
            railroad->destroyTheWholeTrainNow();
        else
            TheGameLogic->destroyObject(existing);
    }
    Coord3D pos={4830.9f,-154.1f,0.0f};
    pos.z=TheTerrainLogic?TheTerrainLogic->getGroundHeight(pos.x,pos.y):0.0f;
    Real angle=-1.629f;
    Object *train=placeObjectAtPosition(0,AsciiString("TrainEngine"),pos,neutral,neutral->getPlayerTemplate(),&angle);
    if(train)
    {
        train->setName(AsciiString("salvage_iron_gorge_train"));
        neutral->onUnitCreated(nullptr, train);
    }
    salvageTrainNextFrame=frame+300*LOGICFRAMES_PER_SECOND;
    privateSalvageTrainTrace(train?"spawn":"spawn_failed",train);
}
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
    if(salvageTelemetryEnabled()){
        char type[256],event[96],json[640];
        salvageTelemetryEscape(unit->getTemplate()->getName().str(),type,sizeof(type));
        salvageTelemetryEscape(action,event,sizeof(event));
        snprintf(json,sizeof(json),"{\"event\":\"%s\",\"id\":%u,\"type\":\"%s\",\"x\":%.1f,\"y\":%.1f,\"goal_x\":%.1f,\"goal_y\":%.1f,\"attempt\":%d}",
            event,(unsigned)unit->getID(),type,(double)unit->getPosition()->x,(double)unit->getPosition()->y,
            (double)goal.x,(double)goal.y,attempt);
        salvageTelemetryEmit("movement",TheGameLogic->getFrame(),json);
    }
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
static SalvageExtraction salvageSoloExtraction;
static Coord3D salvageSoloDestination={};
static Int salvageSoloRescuesUsed=0;
static Bool salvageSoloHealthApplied=FALSE;
struct SalvageFreeRescue { SalvageExtraction extraction; Coord3D destination={}; Int used=0; ObjectID failedTarget=INVALID_ID; };
static SalvageFreeRescue salvageFreeRescue[MAX_PLAYER_COUNT];
static const UnsignedInt salvageFreeRescueCutoff=10*60*LOGICFRAMES_PER_SECOND;
// TheSuperHackers @bugfix Copilot 12/12/2026 Count only the free rescue attempt that was actually consumed.
static bool operationSalvageSolo();
static void consumeSalvageFreeRescue(SalvageFreeRescue &rescue, Bool free, Object *target)
{
    if(free && rescue.used<2)++rescue.used;
    if(free && operationSalvageSolo() && target)rescue.failedTarget=target->getID();
}
static constexpr bool salvageFreeRescueAvailableAt(UnsignedInt frame)
{
    return frame<salvageFreeRescueCutoff;
}
static_assert(salvageFreeRescueAvailableAt(salvageFreeRescueCutoff-1) &&
              !salvageFreeRescueAvailableAt(salvageFreeRescueCutoff), "free rescue cutoff");

static Int salvageFreeRescueIndex(const Player *player)
{
    if(!operationSalvageParticipant(player))return -1;
    const Int index=player->getPlayerIndex();
    return index>=0 && index<MAX_PLAYER_COUNT?index:-1;
}

// TheSuperHackers @feature Copilot 10/12/2026 Give a solo commander additional survivability.
static bool operationSalvageSolo()
{
    if(!operationSalvageSoloMode() || !ThePlayerList)return false;
    Int humans=0;
    for(Int i=0;i<ThePlayerList->getPlayerCount();++i)
        if(operationSalvageParticipant(ThePlayerList->getNthPlayer(i)))++humans;
    return humans==1;
}

bool operationSalvageRescueDestination(const Player *player,Coord3D &destination)
{
    AsciiString startName("Player_1_Start");
    const Int slot=ThePlayerList->getSlotIndex(player->getPlayerIndex());
    if(!operationSalvageCampaignPreview() && TheGameLogic->isInLanGame() && TheGameInfo &&
       slot>=0 && slot<MAX_SLOTS && TheGameInfo->getConstSlot(slot))
        startName.format("Player_%d_Start",TheGameInfo->getConstSlot(slot)->getStartPos()+1);
    return (operationSalvageCampaignPreview() && operationSalvagePoint(AsciiString("InitialCameraPosition"),destination)) ||
        operationSalvagePoint(startName,destination);
}

bool operationSalvageFreeRevivePending()
{
    if(!operationSalvageOpeningEnabled())return false;
    for(const auto &rescue:salvageFreeRescue)
        if(rescue.extraction.aircraft!=INVALID_ID)return true;
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
    {
        const Int index=salvageFreeRescueIndex(o->getControllingPlayer());
        if(index<0 || salvageFreeRescue[index].failedTarget==o->getID() || !operationSalvageHeroDowned(o) ||
           o->isDestroyed() || o->isEffectivelyDead())continue;
        const bool free=salvageFreeRescueAvailableAt(TheGameLogic->getFrame()) && salvageFreeRescue[index].used<2;
        if(free || (operationSalvageSolo() && o->getControllingPlayer()->getMoney()->countMoney()>=5000))
            return true;
    }
    return false;
}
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
    for(const auto &rescue:salvageFreeRescue)
        if(rescue.extraction.aircraft!=INVALID_ID && rescue.extraction.target==o->getID())return true;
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
    if(skill==15 && operationSalvageSolo())return -2;
    const UnsignedInt now=TheGameLogic->getFrame();
    if(salvageAmmoActive[role]>now)return -2-Int((salvageAmmoActive[role]-now+LOGICFRAMES_PER_SECOND-1)/LOGICFRAMES_PER_SECOND);
    return salvageAmmoReady[role]>now?Int((salvageAmmoReady[role]-now+LOGICFRAMES_PER_SECOND-1)/LOGICFRAMES_PER_SECOND):0;
}
// Native button clock expects elapsed recharge percentage, not seconds.
Int operationSalvageAmmoPercentReady(const Player *p,Int skill)
{
    const Int role=operationSalvageSkillRole(p);
    if(role<=0 || role>=3 || skill!=13+role || !p->hasScience(operationSalvageSkillId(skill)))return -1;
    if(skill==15 && operationSalvageSolo())return 100;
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
    if(skill==15 && !hero->getName().startsWithNoCase("salvage_hero_kell"))return false;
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
static void xferSalvageScenarioState(Xfer *xfer, bool rebuildTimers=true, bool expansionState=true,bool dockState=true,bool searchState=true,bool economyState=true,bool travelState=true,bool ammoState=true,bool extractionState=true,bool trafficState=true,bool passState=true,bool trainState=true,bool soloState=true,bool freeRescueState=true,bool paidRescueState=true)
{
	const bool load=xfer->getXferMode()==XFER_LOAD;
    if(trainState)xfer->xferUnsignedInt(&salvageTrainNextFrame);
    else if(load)salvageTrainNextFrame=salvageNextTrainAfter(TheGameLogic->getFrame());
    if(load && !salvageTrainNextFrame)
        salvageTrainNextFrame=salvageNextTrainAfter(TheGameLogic->getFrame());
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
        if(trafficState){xfer->xferReal(&agent.trafficOffset);xfer->xferUnsignedInt(&agent.trafficUntil);xfer->xferUnsignedInt(&agent.trafficFrame);}
        else if(load){agent.trafficOffset=0;agent.trafficUntil=0;agent.trafficFrame=0;}
        if(passState){
            xfer->xferObjectID(&agent.passTarget);xfer->xferInt(&agent.passPhase);xfer->xferInt(&agent.passSide);
            xfer->xferReal(&agent.passOffset);xfer->xferUnsignedInt(&agent.passStart);xfer->xferUnsignedInt(&agent.clearSince);
            xfer->xferUnsignedInt(&agent.retryAfter);xfer->xferUnsignedInt(&agent.trafficWait);
        }else if(load){agent.passTarget=INVALID_ID;agent.passPhase=agent.passSide=0;agent.passOffset=0;agent.passStart=agent.clearSince=agent.retryAfter=agent.trafficWait=0;}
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
    if(soloState)
    {
        xfer->xferBool(&salvageSoloHealthApplied);
        xfer->xferInt(&salvageSoloRescuesUsed);
        xfer->xferObjectID(&salvageSoloExtraction.aircraft);
        xfer->xferObjectID(&salvageSoloExtraction.target);
        xfer->xferUnsignedInt(&salvageSoloExtraction.deadline);
        xfer->xferInt(&salvageSoloExtraction.phase);
        xfer->xferCoord3D(&salvageSoloExtraction.pickup);
        xfer->xferCoord3D(&salvageSoloDestination);
        if(salvageSoloRescuesUsed<0 || salvageSoloRescuesUsed>2 ||
           salvageSoloExtraction.phase<0 || salvageSoloExtraction.phase>2)throw SC_INVALID_DATA;
    }
    else if(load)
    {
        salvageSoloHealthApplied=FALSE;salvageSoloRescuesUsed=0;
        salvageSoloExtraction=SalvageExtraction{};salvageSoloDestination={};
        for(auto &rescue:salvageFreeRescue)rescue=SalvageFreeRescue{};
    }
    if(freeRescueState)
    {
        for(auto &rescue:salvageFreeRescue)
        {
            xfer->xferInt(&rescue.used);
            xfer->xferObjectID(&rescue.extraction.aircraft);
            xfer->xferObjectID(&rescue.extraction.target);
            xfer->xferUnsignedInt(&rescue.extraction.deadline);
            xfer->xferInt(&rescue.extraction.phase);
            xfer->xferCoord3D(&rescue.extraction.pickup);
            xfer->xferCoord3D(&rescue.destination);
            if(paidRescueState)xfer->xferObjectID(&rescue.failedTarget);
            else if(load)rescue.failedTarget=INVALID_ID;
            if(rescue.used<0 || rescue.used>2 || rescue.extraction.phase<0 || rescue.extraction.phase>2)
                throw SC_INVALID_DATA;
        }
    }
    else if(load)
    {
        for(auto &rescue:salvageFreeRescue)rescue=SalvageFreeRescue{};
        if(soloState && (salvageSoloRescuesUsed || salvageSoloExtraction.aircraft!=INVALID_ID))
        {
            Int index=-1;
            Object *target=TheGameLogic->findObjectByID(salvageSoloExtraction.target);
            if(target)index=salvageFreeRescueIndex(target->getControllingPlayer());
            if(index<0)
                for(Int i=0;i<ThePlayerList->getPlayerCount();++i)
                {
                    index=salvageFreeRescueIndex(ThePlayerList->getNthPlayer(i));
                    if(index>=0)break;
                }
            if(index<0)throw SC_INVALID_DATA;
            salvageFreeRescue[index].used=salvageSoloRescuesUsed;
            salvageFreeRescue[index].extraction=salvageSoloExtraction;
            salvageFreeRescue[index].destination=salvageSoloDestination;
        }
    }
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
	const Real spacing = 110.0f;
	return (std::min)(15, 1 + (Int)(length / spacing));
}

static void salvagePreviewRoadPatrols(Object *anchor, Player *enemy)
{
    const auto &army=salvageEnemyArmy(enemy);
	salvageRoadRoutes.clear();salvageRoadAgents.clear();
	std::vector<SalvageRoadNode> nodes;
	const bool chinaFive = TheGlobalData->m_mapName.endsWithNoCase("Maps\\MD_CHI05\\MD_CHI05.map");
	const bool usaFive = TheGlobalData->m_mapName.endsWithNoCase("MD_USA05.map");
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
	for(MapObject *m=(usaFive || TheGlobalData->m_mapName.endsWithNoCase("MD_CHI04.map") || TheGlobalData->m_mapName.endsWithNoCase("MD_GLA05.map"))?nullptr:MapObject::getFirstMapObject();m;m=m->getNext())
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
	// User-edited patrol graphs.
	if (TheGlobalData->m_mapName.endsWithNoCase("MD_CHI05.map"))
	{
		const std::vector<Coord3D> tracks[] = {
			{{1155.000f,3505.000f,0},{1205.000f,3475.000f,0},{1353.100f,3433.200f,0},{1405.000f,3405.000f,0},{1445.000f,3405.000f,0}},
			{{2325.000f,3495.000f,0},{2195.000f,3555.000f,0},{2095.000f,3545.000f,0},{2065.000f,3605.000f,0},{1995.000f,3615.000f,0},{1855.000f,3515.000f,0},{1585.000f,3515.000f,0},{1495.000f,3465.000f,0},{1445.000f,3405.000f,0}},
			{{2325.000f,3495.000f,0},{2405.000f,3485.000f,0},{2435.000f,3455.000f,0},{2465.000f,3315.000f,0},{2464.900f,3244.500f,0},{2521.600f,3203.600f,0},{2605.800f,3240.900f,0},{2644.900f,3240.900f,0},{2673.900f,3206.900f,0},{2750.800f,3144.200f,0},{2825.000f,3135.000f,0},{2874.700f,3133.200f,0}},
			{{2325.000f,3495.000f,0},{2324.100f,3387.200f,0}},
			{{2735.000f,3485.000f,0},{2877.400f,3429.100f,0},{2883.800f,3367.300f,0},{2864.100f,3343.100f,0},{2865.000f,3295.000f,0},{2895.000f,3255.000f,0},{2965.000f,3245.000f,0},{2985.000f,3215.000f,0}},
			{{1445.000f,3405.000f,0},{1465.000f,3335.000f,0},{1465.000f,3205.000f,0},{1399.300f,3065.900f,0}},
			{{2324.100f,3387.200f,0},{2278.600f,3349.800f,0}},
			{{2324.100f,3387.200f,0},{2278.600f,3349.800f,0}},
			{{2278.600f,3349.800f,0},{2186.400f,3344.000f,0}},
			{{3375.000f,3325.000f,0},{3325.000f,3325.000f,0},{3256.900f,3366.000f,0},{3210.700f,3367.800f,0},{3079.900f,3294.200f,0},{2985.000f,3215.000f,0}},
			{{2985.000f,3215.000f,0},{2874.700f,3133.200f,0}},
			{{2874.700f,3133.200f,0},{2875.000f,2985.000f,0},{2855.000f,2895.000f,0}},
			{{1816.700f,3098.000f,0},{1861.500f,3055.100f,0},{1896.800f,3026.000f,0}},
			{{1399.300f,3065.900f,0},{1345.000f,2985.000f,0},{1305.000f,2965.000f,0},{1245.000f,2965.000f,0},{1125.000f,3015.000f,0},{1065.000f,3015.000f,0}},
			{{1399.300f,3065.900f,0},{1475.000f,2955.000f,0},{1559.600f,2897.600f,0}},
			{{1896.800f,3026.000f,0},{1925.000f,2995.000f,0},{1925.000f,2895.000f,0}},
			{{2445.000f,2975.000f,0},{2495.000f,2935.000f,0},{2505.000f,2885.000f,0}},
			{{1559.600f,2897.600f,0},{1685.000f,2875.000f,0},{1705.000f,2855.000f,0},{1765.000f,2855.000f,0},{1825.000f,2895.000f,0},{1925.000f,2895.000f,0}},
			{{1559.600f,2897.600f,0},{1507.700f,2864.900f,0},{1425.000f,2755.000f,0},{1375.000f,2615.000f,0},{1375.000f,2525.000f,0},{1405.000f,2475.000f,0},{1465.000f,2455.000f,0},{1475.000f,2425.000f,0},{1605.000f,2305.000f,0},{1625.000f,2245.000f,0},{1655.000f,2235.000f,0},{1655.000f,2205.000f,0}},
			{{1925.000f,2895.000f,0},{1935.000f,2855.000f,0},{1995.000f,2815.000f,0},{1995.000f,2795.000f,0}},
			{{2855.000f,2895.000f,0},{2765.000f,2875.000f,0},{2715.000f,2895.000f,0},{2685.000f,2935.000f,0},{2615.000f,2935.000f,0},{2505.000f,2885.000f,0}},
			{{2855.000f,2895.000f,0},{2895.000f,2685.000f,0},{2949.400f,2610.900f,0}},
			{{2505.000f,2885.000f,0},{2505.000f,2875.000f,0}},
			{{2505.000f,2875.000f,0},{2435.000f,2875.000f,0},{2385.000f,2825.000f,0}},
			{{2505.000f,2875.000f,0},{2505.000f,2595.000f,0},{2522.600f,2506.900f,0},{2465.000f,2385.000f,0},{2396.900f,2318.100f,0}},
			{{2385.000f,2825.000f,0},{2195.000f,2815.000f,0}},
			{{2385.000f,2825.000f,0},{2405.000f,2725.000f,0}},
			{{2195.000f,2815.000f,0},{1995.000f,2795.000f,0}},
			{{2195.000f,2815.000f,0},{2195.000f,2785.000f,0},{2235.000f,2755.000f,0},{2235.000f,2685.000f,0},{2202.100f,2676.000f,0}},
			{{1995.000f,2795.000f,0},{1995.000f,2765.000f,0},{1955.000f,2735.000f,0},{1935.000f,2655.000f,0}},
			{{1935.000f,2655.000f,0},{1905.000f,2635.000f,0},{1905.000f,2605.000f,0}},
			{{2175.000f,2345.000f,0},{2265.000f,2335.000f,0},{2323.300f,2281.500f,0},{2396.900f,2318.100f,0}},
			{{2396.900f,2318.100f,0},{2388.200f,2235.800f,0},{2345.000f,2165.000f,0},{2325.000f,2065.000f,0}},
			{{1655.000f,2205.000f,0},{1695.000f,2205.000f,0},{1825.000f,2075.000f,0}},
			{{1655.000f,2205.000f,0},{1595.000f,2145.000f,0},{1575.000f,2075.000f,0},{1535.000f,2025.000f,0},{1455.000f,2025.000f,0},{1385.100f,2091.800f,0}},
			{{1825.000f,2075.000f,0},{1905.000f,2065.000f,0},{1985.000f,2025.000f,0},{2185.000f,2025.000f,0},{2325.000f,2065.000f,0}},
			{{1825.000f,2075.000f,0},{1775.000f,1995.000f,0},{1765.000f,1885.000f,0},{1735.000f,1855.000f,0},{1665.000f,1835.000f,0},{1373.183f,1463.013f,0},{1279.569f,1466.513f,0},{1178.076f,1478.537f,0},{1038.933f,1457.130f,0},{969.185f,1420.426f,0},{907.574f,1351.219f,0},{824.213f,1161.500f,0},{776.520f,1046.802f,0},{716.111f,986.119f,0},{578.700f,1032.100f,0},{474.545f,1066.889f,0},{406.023f,1212.344f,0},{378.106f,1489.555f,0},{463.657f,1619.353f,0},{454.029f,1757.965f,0},{561.690f,2252.037f,0}},
			{{2325.000f,2065.000f,0},{2425.000f,1825.000f,0},{2415.000f,1675.000f,0},{2315.000f,1615.000f,0},{2245.000f,1615.000f,0},{2145.000f,1645.000f,0}}
		};
		for (const auto &track : tracks)
		{
			Int previous=-1;
			for (Coord3D p : track)
			{
				if(p.x<extent.lo.x+30||p.y<extent.lo.y+30||p.x>extent.hi.x-30||p.y>extent.hi.y-30||
					salvageRoadDistance(p,*anchor->getPosition())<240.0f*240.0f||TheTerrainLogic->isUnderwater(p.x,p.y))
					{previous=-1;continue;}
				p.z=TheTerrainLogic->getGroundHeight(p.x,p.y);
				if(!path->clientSafeQuickDoesPathExist(loco,anchor->getPosition(),&p)){previous=-1;continue;}
				Int index=nodeFor(p,AsciiString("DirtMarkedFarmTrack"));link(previous,index);previous=index;
			}
		}
	}

	if (TheGlobalData->m_mapName.endsWithNoCase("MD_USA05.map"))
	{
		const std::vector<Coord3D> tracks[] = {
			{{2536.435f,128.425f,0},{2492.344f,36.498f,0}},
			{{2510.199f,247.671f,0},{2536.435f,128.425f,0}},
			{{2608.315f,301.919f,0},{2510.199f,247.671f,0}},
			{{2636.318f,386.985f,0},{2608.315f,301.919f,0}},
			{{2746.881f,408.826f,0},{2636.318f,386.985f,0}},
			{{2825.812f,486.460f,0},{2746.881f,408.826f,0}},
			{{2959.568f,391.790f,0},{2825.812f,486.460f,0}},
			{{3107.983f,1089.434f,0},{3066.542f,920.002f,0}},
			{{705.657f,1994.248f,0},{593.091f,1886.910f,0}},
			{{593.091f,1886.910f,0},{638.528f,1841.472f,0}},
			{{280.000f,2200.000f,0},{593.091f,1886.910f,0}},
			{{1353.780f,2232.240f,0},{1215.328f,2372.449f,0}},
			{{989.143f,2126.616f,0},{1127.305f,1996.265f,0}},
			{{638.528f,1841.472f,0},{685.387f,1794.613f,0}},
			{{685.387f,1794.613f,0},{736.957f,1743.043f,0}},
			{{736.957f,1743.043f,0},{785.934f,1694.066f,0}},
			{{760.181f,1247.722f,0},{695.595f,1248.019f,0}},
			{{1006.405f,566.336f,0},{950.699f,504.260f,0}},
			{{2283.826f,910.147f,0},{2177.662f,801.615f,0}},
			{{2177.662f,801.615f,0},{2144.040f,629.828f,0}},
			{{2144.040f,629.828f,0},{2025.401f,638.339f,0}},
			{{2025.401f,638.339f,0},{1928.942f,537.550f,0}},
			{{2294.081f,483.894f,0},{2344.666f,374.302f,0}},
			{{2344.666f,374.302f,0},{2409.481f,342.883f,0}},
			{{1747.028f,1343.350f,0},{1671.146f,1339.954f,0}},
			{{1671.146f,1339.954f,0},{1620.966f,1376.170f,0}},
			{{1620.966f,1376.170f,0},{1570.036f,1320.736f,0}},
			{{1570.036f,1320.736f,0},{1690.000f,1210.000f,0}},
			{{1430.000f,1450.000f,0},{1570.036f,1320.736f,0}},
			{{2866.329f,608.930f,0},{3022.099f,442.590f,0},{3280.461f,147.502f,0}},
			{{4161.198f,94.456f,0},{3719.457f,204.110f,0}},
			{{3719.457f,204.110f,0},{3552.003f,406.968f,0}},
			{{3698.450f,545.149f,0},{3552.003f,406.968f,0}},
			{{3280.461f,147.502f,0},{3552.003f,406.968f,0}},
			{{3698.450f,545.149f,0},{3641.426f,665.528f,0}},
			{{3641.426f,665.528f,0},{3420.642f,884.163f,0}},
			{{3420.642f,884.163f,0},{3420.429f,1021.815f,0}},
			{{3552.003f,406.968f,0},{3118.898f,863.353f,0}},
			{{3420.429f,1021.815f,0},{3362.560f,1084.413f,0}},
			{{3758.516f,1458.929f,0},{3362.560f,1084.413f,0}},
			{{3362.560f,1084.413f,0},{3183.900f,1247.300f,0},{3119.833f,1305.714f,0}},
			{{3119.833f,1305.714f,0},{3136.539f,1521.933f,0}},
			{{3136.539f,1521.933f,0},{3014.227f,1880.622f,0}},
			{{3014.227f,1880.622f,0},{3040.099f,2164.059f,0}},
			{{3016.598f,2247.452f,0},{3040.099f,2164.059f,0}},
			{{3758.516f,1458.929f,0},{3804.198f,1596.657f,0}},
			{{3804.198f,1596.657f,0},{3728.291f,1729.708f,0}},
			{{3728.291f,1729.708f,0},{3733.945f,1900.374f,0}},
			{{3733.945f,1900.374f,0},{3692.190f,2059.246f,0}},
			{{3692.190f,2059.246f,0},{3713.900f,2150.000f,0},{3755.044f,2321.879f,0}},
			{{3673.354f,2479.852f,0},{3755.044f,2321.879f,0}},
			{{2933.255f,2655.275f,0},{2988.612f,2574.609f,0}},
			{{2933.255f,2655.275f,0},{2881.761f,2762.405f,0}},
			{{2988.612f,2574.609f,0},{3101.938f,2644.085f,0}},
			{{3101.938f,2644.085f,0},{3395.212f,2779.007f,0}},
			{{3395.212f,2779.007f,0},{3549.870f,2971.490f,0}},
			{{3549.870f,2971.490f,0},{3569.546f,3073.924f,0}},
			{{3569.546f,3073.924f,0},{3455.132f,3171.132f,0}},
			{{3455.132f,3171.132f,0},{3185.355f,3092.609f,0}},
			{{2881.761f,2762.405f,0},{3185.355f,3092.609f,0}},
			{{3395.212f,2779.007f,0},{3477.441f,2681.579f,0}},
			{{2988.612f,2574.609f,0},{2979.484f,2463.415f,0}},
			{{2285.425f,1936.423f,0},{2251.448f,1785.866f,0}},
			{{1580.000f,1630.000f,0},{1430.000f,1450.000f,0}},
			{{1050.000f,1830.000f,0},{1430.000f,1450.000f,0}},
			{{1050.000f,1830.000f,0},{1200.000f,2000.000f,0}},
			{{1580.000f,1630.000f,0},{1200.000f,2000.000f,0}},
			{{1200.000f,2000.000f,0},{1385.600f,2201.186f,0},{1450.000f,2270.000f,0}},
			{{1830.000f,1890.000f,0},{1450.000f,2270.000f,0}},
			{{1830.000f,1890.000f,0},{1580.000f,1630.000f,0}},
			{{2180.000f,1710.000f,0},{2251.448f,1785.866f,0}},
			{{2180.000f,1710.000f,0},{2090.000f,1630.000f,0}},
			{{1830.000f,1890.000f,0},{2090.000f,1630.000f,0}},
			{{2090.000f,1630.000f,0},{1840.000f,1390.000f,0}},
			{{1050.000f,1830.000f,0},{953.400f,1729.900f,0},{852.500f,1625.200f,0},{782.287f,1552.457f,0}},
			{{1430.000f,1450.000f,0},{1170.000f,1170.000f,0}},
			{{782.287f,1552.457f,0},{1170.000f,1170.000f,0}},
			{{1420.000f,920.000f,0},{1560.200f,1070.600f,0},{1690.000f,1210.000f,0}},
			{{1420.000f,920.000f,0},{1170.000f,1170.000f,0}},
			{{1170.000f,1170.000f,0},{930.000f,910.000f,0}},
			{{1420.000f,920.000f,0},{1180.000f,660.000f,0}},
			{{1180.000f,660.000f,0},{1340.000f,510.000f,0}},
			{{930.000f,910.000f,0},{1180.000f,660.000f,0}},
			{{1730.000f,100.000f,0},{1550.400f,288.800f,0},{1340.000f,510.000f,0}},
			{{1730.000f,100.000f,0},{2040.000f,390.000f,0}},
			{{2150.000f,1080.000f,0},{1840.000f,1390.000f,0}},
			{{2460.000f,760.000f,0},{2150.000f,1080.000f,0}},
			{{2460.000f,760.000f,0},{2221.800f,550.200f,0},{2040.000f,390.000f,0}},
			{{2400.000f,1300.000f,0},{2090.000f,1630.000f,0}},
			{{2400.000f,1300.000f,0},{2150.000f,1080.000f,0}},
			{{2460.000f,760.000f,0},{2700.000f,970.000f,0}},
			{{2700.000f,970.000f,0},{2562.800f,1120.900f,0},{2400.000f,1300.000f,0}},
			{{491.231f,2786.270f,0},{416.638f,2677.925f,0}},
			{{416.638f,2677.925f,0},{303.018f,2621.404f,0}},
			{{303.018f,2621.404f,0},{280.000f,2510.000f,0}},
			{{280.000f,2510.000f,0},{280.000f,2200.000f,0}},
			{{1786.950f,2936.661f,0},{1827.751f,2973.105f,0}},
			{{1695.127f,2894.186f,0},{1786.950f,2936.661f,0}},
			{{1691.564f,945.259f,0},{1780.997f,839.683f,0}},
			{{973.266f,2487.098f,0},{1093.026f,2487.542f,0}},
			{{918.843f,2536.304f,0},{973.266f,2487.098f,0}},
			{{1730.857f,2799.082f,0},{1695.127f,2894.186f,0}},
			{{1704.879f,2732.351f,0},{1730.857f,2799.082f,0}},
			{{1621.922f,2695.532f,0},{1704.879f,2732.351f,0}},
			{{1542.780f,2711.968f,0},{1621.922f,2695.532f,0}},
			{{1476.710f,2663.270f,0},{1542.780f,2711.968f,0}},
			{{969.055f,2763.552f,0},{760.096f,2975.136f,0}},
			{{950.000f,2640.000f,0},{969.055f,2763.552f,0}},
			{{1093.026f,2487.542f,0},{950.000f,2640.000f,0}},
			{{1215.328f,2372.449f,0},{1093.026f,2487.542f,0}},
			{{1313.504f,2493.732f,0},{1476.710f,2663.270f,0}},
			{{1215.328f,2372.449f,0},{1313.504f,2493.732f,0}},
			{{637.418f,1186.263f,0},{550.954f,1202.267f,0}},
			{{695.595f,1248.019f,0},{637.418f,1186.263f,0}},
			{{688.945f,1390.479f,0},{695.595f,1248.019f,0}},
			{{3411.709f,2112.390f,0},{3532.320f,2127.873f,0}},
			{{3314.613f,2005.278f,0},{3411.709f,2112.390f,0}},
			{{3179.656f,1969.778f,0},{3314.613f,2005.278f,0}},
			{{3093.510f,1877.828f,0},{3179.656f,1969.778f,0}},
			{{2664.785f,1862.958f,0},{2521.046f,1906.864f,0}},
			{{2909.304f,1912.947f,0},{2664.785f,1862.958f,0}},
			{{1932.361f,458.022f,0},{1938.174f,323.981f,0}},
			{{1928.942f,537.550f,0},{1932.361f,458.022f,0}},
			{{1788.579f,696.170f,0},{1928.942f,537.550f,0}},
			{{1780.997f,839.683f,0},{1788.579f,696.170f,0}},
			{{1456.308f,209.085f,0},{1302.289f,259.251f,0}},
			{{688.945f,1390.479f,0},{782.287f,1552.457f,0}},
			{{1456.308f,209.085f,0},{1550.400f,288.800f,0}},
			{{2221.800f,550.200f,0},{2144.040f,629.828f,0}},
			{{2294.081f,483.894f,0},{2221.800f,550.200f,0}},
			{{2409.481f,342.883f,0},{2510.199f,247.671f,0}},
			{{1180.000f,660.000f,0},{1006.405f,566.336f,0}},
			{{1560.200f,1070.600f,0},{1691.564f,945.259f,0}},
			{{3016.598f,2247.452f,0},{2979.484f,2463.415f,0}},
			{{3477.441f,2681.579f,0},{3673.354f,2479.852f,0}},
			{{2372.389f,2072.475f,0},{2285.425f,1936.423f,0}},
			{{2021.603f,2119.201f,0},{2229.581f,2203.698f,0}},
			{{2959.568f,391.790f,0},{3022.099f,442.590f,0}},
			{{3107.983f,1089.434f,0},{3183.900f,1247.300f,0}},
			{{3093.510f,1877.828f,0},{3014.227f,1880.622f,0}},
			{{3014.227f,1880.622f,0},{2909.304f,1912.947f,0}},
			{{564.627f,2922.510f,0},{760.096f,2975.136f,0}},
			{{491.231f,2786.270f,0},{564.627f,2922.510f,0}},
			{{1353.780f,2232.240f,0},{1385.600f,2201.186f,0}},
			{{1127.305f,1996.265f,0},{1200.000f,2000.000f,0}},
			{{2562.800f,1120.900f,0},{2618.367f,1140.726f,0},{2742.654f,1072.409f,0}},
			{{2521.046f,1906.864f,0},{2372.389f,2072.475f,0}},
			{{2372.389f,2072.475f,0},{2229.581f,2203.698f,0}},
			{{1830.000f,1890.000f,0},{2021.603f,2119.201f,0}},
			{{705.657f,1994.248f,0},{953.400f,1729.900f,0}},
			{{3532.320f,2127.873f,0},{3713.900f,2150.000f,0}},
			{{3066.542f,920.002f,0},{3118.898f,863.353f,0}},
			{{785.934f,1694.066f,0},{852.500f,1625.200f,0}},
			{{2866.329f,608.930f,0},{3118.898f,863.353f,0}},
			{{3118.898f,863.353f,0},{3362.560f,1084.413f,0}},
			{{2742.654f,1072.409f,0},{3107.983f,1089.434f,0}},
			{{1747.028f,1343.350f,0},{1840.000f,1390.000f,0}}
		};
		for (const auto &track : tracks)
		{
			Int previous=-1;
			for (Coord3D p : track)
			{
				if(p.x<extent.lo.x+30||p.y<extent.lo.y+30||p.x>extent.hi.x-30||p.y>extent.hi.y-30||
					salvageRoadDistance(p,*anchor->getPosition())<240.0f*240.0f||TheTerrainLogic->isUnderwater(p.x,p.y))
					{previous=-1;continue;}
				p.z=TheTerrainLogic->getGroundHeight(p.x,p.y);
				if(!path->clientSafeQuickDoesPathExist(loco,anchor->getPosition(),&p)){previous=-1;continue;}
				Int index=nodeFor(p,AsciiString("EditedUSA05Road"));link(previous,index);previous=index;
			}
		}
	}

	if (TheGlobalData->m_mapName.endsWithNoCase("MD_CHI04.map"))
	{
		const std::vector<Coord3D> tracks[] = {
			{{2200.859f,1034.038f,0},{2302.047f,953.273f,0}},
			{{2124.554f,1143.295f,0},{2200.859f,1034.038f,0}},
			{{2200.859f,1034.038f,0},{2183.777f,1018.679f,0}},
			{{2234.253f,1065.580f,0},{2200.859f,1034.038f,0}},
			{{2443.411f,1081.509f,0},{2302.047f,953.273f,0}},
			{{2259.043f,1274.084f,0},{2124.554f,1143.295f,0}},
			{{2443.411f,1081.509f,0},{2381.427f,1144.858f,0}},
			{{2488.485f,1035.443f,0},{2443.411f,1081.509f,0}},
			{{2259.043f,1274.084f,0},{2209.063f,1327.400f,0}},
			{{2319.340f,1209.761f,0},{2259.043f,1274.084f,0}},
			{{2384.989f,1212.988f,0},{2448.644f,1270.594f,0}},
			{{2281.255f,1175.320f,0},{2319.340f,1209.761f,0}},
			{{2311.017f,1143.286f,0},{2281.255f,1175.320f,0}},
			{{2343.800f,1112.113f,0},{2311.017f,1143.286f,0}},
			{{2381.427f,1144.858f,0},{2343.800f,1112.113f,0}},
			{{2381.427f,1144.858f,0},{2417.934f,1178.580f,0}},
			{{2384.989f,1212.988f,0},{2417.934f,1178.580f,0}},
			{{2355.066f,1240.861f,0},{2384.989f,1212.988f,0}},
			{{2319.340f,1209.761f,0},{2355.066f,1240.861f,0}},
			{{2421.797f,814.277f,0},{2408.896f,800.790f,0}},
			{{2398.287f,837.641f,0},{2421.797f,814.277f,0}},
			{{2366.934f,869.168f,0},{2398.287f,837.641f,0}},
			{{2423.210f,789.785f,0},{2529.030f,688.125f,0}},
			{{2380.236f,879.279f,0},{2462.414f,955.424f,0}},
			{{2624.685f,784.528f,0},{2462.414f,955.424f,0}},
			{{2529.030f,688.125f,0},{2624.685f,784.528f,0}},
			{{2608.423f,1121.649f,0},{2792.118f,919.413f,0}},
			{{2309.805f,1452.457f,0},{2608.423f,1121.649f,0}},
			{{2017.946f,1164.178f,0},{2324.294f,854.953f,0}},
			{{2140.826f,1456.238f,0},{2208.437f,1521.133f,0}},
			{{2023.392f,1473.573f,0},{2066.931f,1429.552f,0}},
			{{2073.154f,1520.644f,0},{2023.392f,1473.573f,0}},
			{{2106.952f,1553.267f,0},{2073.154f,1520.644f,0}},
			{{2147.390f,1592.048f,0},{2106.952f,1553.267f,0}},
			{{2195.478f,1542.084f,0},{2147.390f,1592.048f,0}},
			{{2232.149f,1503.342f,0},{2195.478f,1542.084f,0}},
			{{2280.386f,1453.230f,0},{2232.149f,1503.342f,0}},
			{{2202.312f,1377.173f,0},{2280.386f,1453.230f,0}},
			{{2159.303f,1335.071f,0},{2202.312f,1377.173f,0}},
			{{2109.856f,1385.658f,0},{2159.303f,1335.071f,0}},
			{{2159.835f,3111.342f,0},{2194.954f,3148.064f,0}},
			{{2110.586f,3104.569f,0},{2159.835f,3111.342f,0}},
			{{2027.885f,3172.761f,0},{2110.586f,3104.569f,0}},
			{{1868.270f,3209.029f,0},{2027.885f,3172.761f,0}},
			{{2782.802f,746.940f,0},{2842.721f,684.346f,0}},
			{{2715.898f,814.439f,0},{2782.802f,746.940f,0}},
			{{2702.468f,648.915f,0},{2755.729f,595.314f,0}},
			{{2626.520f,725.265f,0},{2702.468f,648.915f,0}},
			{{919.822f,3189.125f,0},{1108.488f,3270.733f,0}},
			{{793.898f,3018.491f,0},{919.822f,3189.125f,0}},
			{{1731.675f,2044.169f,0},{1763.751f,2068.054f,0}},
			{{1789.881f,2089.408f,0},{1763.751f,2068.054f,0}},
			{{2491.088f,2258.070f,0},{2552.282f,2346.513f,0}},
			{{1124.850f,942.783f,0},{1172.775f,987.851f,0}},
			{{1105.637f,852.580f,0},{1124.850f,942.783f,0}},
			{{2464.401f,2188.595f,0},{2494.368f,2068.688f,0}},
			{{2491.088f,2258.070f,0},{2464.401f,2188.595f,0}},
			{{1712.641f,739.921f,0},{1809.736f,818.516f,0}},
			{{1575.445f,826.209f,0},{1712.641f,739.921f,0}},
			{{1429.497f,932.222f,0},{1575.445f,826.209f,0}},
			{{2110.288f,1661.698f,0},{2148.331f,1622.152f,0}},
			{{2113.606f,1860.704f,0},{2110.288f,1661.698f,0}},
			{{2407.660f,1974.215f,0},{2494.368f,2068.688f,0}},
			{{2377.305f,1939.914f,0},{2346.045f,1900.177f,0}},
			{{2377.305f,1939.914f,0},{2407.660f,1974.215f,0}},
			{{2245.836f,1803.404f,0},{2346.045f,1900.177f,0}},
			{{2148.331f,1622.152f,0},{2245.836f,1803.404f,0}},
			{{1642.891f,1278.973f,0},{1702.961f,1277.842f,0}},
			{{1608.170f,1252.652f,0},{1642.891f,1278.973f,0}},
			{{2543.972f,1715.179f,0},{2598.027f,1709.758f,0}},
			{{2491.995f,1776.701f,0},{2543.972f,1715.179f,0}},
			{{2478.373f,1885.369f,0},{2491.995f,1776.701f,0}},
			{{2407.660f,1974.215f,0},{2478.373f,1885.369f,0}},
			{{2286.739f,2096.809f,0},{2407.660f,1974.215f,0}},
			{{2203.863f,2149.779f,0},{2286.739f,2096.809f,0}},
			{{2226.642f,2220.090f,0},{2203.863f,2149.779f,0}},
			{{2209.639f,2320.343f,0},{2226.642f,2220.090f,0}},
			{{2137.013f,2357.526f,0},{2209.639f,2320.343f,0}},
			{{1702.961f,1277.842f,0},{1754.192f,1222.311f,0}},
			{{1685.385f,1360.465f,0},{1702.961f,1277.842f,0}},
			{{1828.573f,355.417f,0},{1947.810f,363.690f,0}},
			{{1749.620f,330.608f,0},{1828.573f,355.417f,0}},
			{{1696.407f,300.208f,0},{1749.620f,330.608f,0}},
			{{1623.895f,235.751f,0},{1696.407f,300.208f,0}},
			{{1589.516f,159.269f,0},{1623.895f,235.751f,0}},
			{{382.997f,799.461f,0},{396.332f,784.927f,0}},
			{{406.635f,657.508f,0},{467.546f,616.269f,0}},
			{{417.092f,712.002f,0},{406.635f,657.508f,0}},
			{{421.475f,761.881f,0},{417.092f,712.002f,0}},
			{{396.332f,784.927f,0},{421.475f,761.881f,0}},
			{{2098.850f,1434.873f,0},{2081.344f,1417.831f,0}},
			{{2120.709f,1414.343f,0},{2102.301f,1396.356f,0}},
			{{2110.606f,1424.723f,0},{2091.960f,1406.240f,0}},
			{{2098.850f,1434.873f,0},{2120.709f,1414.343f,0}},
			{{1124.263f,1692.326f,0},{1153.835f,1726.946f,0}},
			{{1081.229f,1782.173f,0},{1027.549f,1783.008f,0}},
			{{1142.331f,1780.391f,0},{1081.229f,1782.173f,0}},
			{{1082.981f,1692.142f,0},{1025.217f,1691.945f,0}},
			{{1124.263f,1692.326f,0},{1082.981f,1692.142f,0}},
			{{1027.169f,1734.387f,0},{1025.217f,1691.945f,0}},
			{{1153.835f,1726.946f,0},{1142.331f,1780.391f,0}},
			{{1209.000f,1778.350f,0},{1142.331f,1780.391f,0}},
			{{903.830f,1737.849f,0},{1027.169f,1734.387f,0}},
			{{758.000f,1735.955f,0},{903.830f,1737.849f,0}},
			{{1300.083f,3197.397f,0},{1383.188f,3020.702f,0}},
			{{1108.488f,3270.733f,0},{1300.083f,3197.397f,0}},
			{{612.495f,2929.200f,0},{793.898f,3018.491f,0}},
			{{1453.031f,2898.756f,0},{1383.188f,3020.702f,0}},
			{{2278.652f,425.568f,0},{2529.008f,658.605f,0}},
			{{2056.974f,423.746f,0},{2278.652f,425.568f,0}},
			{{1851.873f,1331.324f,0},{1993.699f,1473.625f,0}},
			{{1512.561f,952.649f,0},{1754.192f,1222.311f,0},{1851.873f,1331.324f,0}},
			{{1851.873f,1331.324f,0},{2017.946f,1164.178f,0}},
			{{2324.294f,854.953f,0},{2529.008f,658.605f,0}},
			{{2463.608f,985.348f,0},{2324.294f,854.953f,0}},
			{{2159.305f,1305.517f,0},{2017.946f,1164.178f,0}},
			{{1993.699f,1473.625f,0},{2148.331f,1622.152f,0}},
			{{2159.305f,1305.517f,0},{1993.699f,1473.625f,0}},
			{{2608.423f,1121.649f,0},{2463.608f,985.348f,0}},
			{{841.814f,2688.566f,0},{981.805f,2507.338f,0}},
			{{649.006f,2802.567f,0},{841.814f,2688.566f,0}},
			{{612.495f,2929.200f,0},{649.006f,2802.567f,0}},
			{{226.652f,3331.063f,0},{612.495f,2929.200f,0}},
			{{1992.118f,2049.045f,0},{2113.606f,1860.704f,0}},
			{{1846.490f,2054.222f,0},{1992.118f,2049.045f,0}},
			{{2309.805f,1452.457f,0},{2309.805f,1452.457f,0}},
			{{2159.305f,1305.517f,0},{2309.805f,1452.457f,0}},
			{{3280.150f,1234.074f,0},{3469.812f,1423.739f,0}},
			{{2893.861f,1006.144f,0},{3280.150f,1234.074f,0}},
			{{2529.008f,658.605f,0},{2654.012f,784.405f,0}},
			{{2463.608f,985.348f,0},{2654.012f,784.405f,0}},
			{{2681.705f,494.066f,0},{2958.359f,744.547f,0}},
			{{2681.705f,494.066f,0},{2681.705f,494.066f,0}},
			{{2529.008f,658.605f,0},{2681.705f,494.066f,0}},
			{{2792.118f,919.413f,0},{2958.359f,744.547f,0}},
			{{2709.513f,106.042f,0},{2681.705f,494.066f,0}},
			{{3833.642f,1652.267f,0},{4178.542f,1699.078f,0}},
			{{3469.812f,1423.739f,0},{3833.642f,1652.267f,0}},
			{{2792.118f,919.413f,0},{2893.861f,1006.144f,0}},
			{{2654.012f,784.405f,0},{2792.118f,919.413f,0}},
			{{1731.122f,244.480f,0},{1947.810f,363.690f,0},{2056.974f,423.746f,0}},
			{{1531.001f,124.058f,0},{1589.516f,159.269f,0},{1731.122f,244.480f,0}},
			{{2148.331f,1622.152f,0},{2309.805f,1452.457f,0}},
			{{1288.930f,2776.137f,0},{1846.490f,2054.222f,0}},
			{{1868.270f,3209.029f,0},{2367.422f,4312.817f,0}},
			{{1288.930f,2776.137f,0},{1453.031f,2898.756f,0},{1868.270f,3209.029f,0}},
			{{734.967f,2291.302f,0},{981.805f,2507.338f,0},{1288.930f,2776.137f,0}},
			{{760.596f,1673.360f,0},{758.000f,1735.955f,0},{734.967f,2291.302f,0}},
			{{824.588f,1228.682f,0},{760.596f,1673.360f,0}},
			{{1105.637f,852.580f,0},{1429.497f,932.222f,0},{1512.561f,952.649f,0}},
			{{903.681f,818.196f,0},{1105.637f,852.580f,0}},
			{{688.578f,904.703f,0},{903.681f,818.196f,0}},
			{{688.578f,904.703f,0},{824.588f,1228.682f,0}},
			{{327.690f,433.766f,0},{467.546f,616.269f,0},{688.578f,904.703f,0}},
			{{118.158f,297.188f,0},{327.690f,433.766f,0}},
			{{385.512f,1704.720f,0},{734.967f,2291.302f,0}},
			{{385.512f,1704.720f,0},{80.700f,1418.000f,0}},
			{{1027.169f,1734.387f,0},{1027.549f,1783.008f,0}}
		};
		for (const auto &track : tracks)
		{
			Int previous=-1;
			for (Coord3D p : track)
			{
				if(p.x<extent.lo.x+30||p.y<extent.lo.y+30||p.x>extent.hi.x-30||p.y>extent.hi.y-30||
					salvageRoadDistance(p,*anchor->getPosition())<240.0f*240.0f||TheTerrainLogic->isUnderwater(p.x,p.y))
					{previous=-1;continue;}
				p.z=TheTerrainLogic->getGroundHeight(p.x,p.y);
				if(!path->clientSafeQuickDoesPathExist(loco,anchor->getPosition(),&p)){previous=-1;continue;}
				Int index=nodeFor(p,AsciiString("EditedCHI04Road"));link(previous,index);previous=index;
			}
		}
	}

	if (TheGlobalData->m_mapName.endsWithNoCase("MD_GLA05.map"))
	{
		const std::vector<Coord3D> tracks[] = {
			{{3555.376f,4554.249f,0},{3531.971f,4623.686f,0}},
			{{3477.306f,4194.034f,0},{3373.080f,4211.250f,0}},
			{{3130.298f,4266.518f,0},{3068.335f,4402.482f,0}},
			{{2997.386f,3847.332f,0},{2900.475f,3886.067f,0}},
			{{4000.589f,3779.787f,0},{3883.540f,3731.959f,0}},
			{{3979.329f,3876.704f,0},{3913.531f,3955.844f,0}},
			{{3674.461f,3765.064f,0},{3748.623f,3712.593f,0}},
			{{2854.180f,3917.717f,0},{2927.816f,3847.648f,0}},
			{{2897.396f,3676.947f,0},{2981.645f,3760.140f,0}},
			{{3148.280f,3974.963f,0},{3179.305f,3881.693f,0}},
			{{3198.943f,3831.956f,0},{3317.930f,3774.261f,0}},
			{{4586.538f,1968.107f,0},{4620.876f,1927.685f,0}},
			{{4586.538f,1968.107f,0},{4546.702f,1935.097f,0}},
			{{2203.122f,455.999f,0},{2240.756f,494.058f,0}},
			{{2165.359f,432.073f,0},{2254.901f,525.589f,0}},
			{{2071.842f,2269.948f,0},{2010.522f,2212.376f,0}},
			{{2175.939f,2367.680f,0},{2111.347f,2306.159f,0}},
			{{2062.304f,2489.843f,0},{2102.050f,2447.446f,0}},
			{{2137.143f,2409.192f,0},{2175.939f,2367.680f,0}},
			{{241.865f,4316.708f,0},{258.917f,4301.195f,0}},
			{{124.147f,4192.811f,0},{140.428f,4177.517f,0}},
			{{113.266f,4443.106f,0},{130.245f,4426.845f,0}},
			{{19.035f,4330.861f,0},{49.349f,4359.961f,0}},
			{{75.694f,4389.091f,0},{101.863f,4414.732f,0}},
			{{144.932f,4370.334f,0},{168.604f,4394.231f,0}},
			{{92.936f,4318.031f,0},{121.188f,4347.539f,0}},
			{{41.523f,4263.899f,0},{67.049f,4289.993f,0}},
			{{188.994f,4319.342f,0},{213.269f,4344.030f,0}},
			{{142.629f,4267.084f,0},{173.646f,4298.386f,0}},
			{{94.133f,4219.176f,0},{120.454f,4246.084f,0}},
			{{537.572f,4569.523f,0},{520.366f,4552.642f,0}},
			{{588.531f,4512.703f,0},{570.058f,4495.368f,0}},
			{{588.531f,4512.703f,0},{570.058f,4495.368f,0}},
			{{520.976f,4580.881f,0},{552.182f,4549.340f,0}},
			{{571.425f,4524.101f,0},{597.467f,4498.577f,0}},
			{{3567.536f,3722.808f,0},{3579.660f,3724.420f,0}},
			{{3553.023f,3725.761f,0},{3567.536f,3722.808f,0}},
			{{3539.304f,3817.316f,0},{3568.896f,3848.160f,0}},
			{{3539.304f,3817.316f,0},{3570.568f,3786.484f,0}},
			{{3570.568f,3786.484f,0},{3600.481f,3816.894f,0}},
			{{3568.896f,3848.160f,0},{3600.481f,3816.894f,0}},
			{{3577.285f,3801.918f,0},{3550.969f,3827.535f,0}},
			{{3539.304f,3817.316f,0},{3568.896f,3848.160f,0}},
			{{3539.304f,3817.316f,0},{3570.568f,3786.484f,0}},
			{{3570.568f,3786.484f,0},{3600.481f,3816.894f,0}},
			{{3568.896f,3848.160f,0},{3600.481f,3816.894f,0}},
			{{3577.285f,3801.918f,0},{3550.969f,3827.535f,0}},
			{{3520.417f,3827.291f,0},{3476.211f,3872.028f,0}},
			{{3425.214f,3871.539f,0},{3479.353f,3930.662f,0}},
			{{3402.553f,4006.998f,0},{3479.353f,3930.662f,0}},
			{{3479.353f,3930.662f,0},{3620.807f,4072.643f,0}},
			{{2448.172f,3926.554f,0},{2459.510f,3947.627f,0}},
			{{2425.141f,3821.711f,0},{2439.049f,3805.527f,0}},
			{{3411.535f,3965.264f,0},{3364.300f,3912.805f,0}},
			{{3451.886f,3928.431f,0},{3402.020f,3875.920f,0}},
			{{3364.300f,3912.805f,0},{3402.020f,3875.920f,0}},
			{{3141.206f,3899.917f,0},{3093.809f,3852.502f,0}},
			{{3093.809f,3852.502f,0},{3054.516f,3889.393f,0}},
			{{3212.993f,3740.604f,0},{3093.809f,3852.502f,0}},
			{{3141.206f,3899.917f,0},{3103.091f,3937.907f,0}},
			{{1558.232f,3188.857f,0},{1412.238f,3300.252f,0}},
			{{1895.349f,2996.150f,0},{1558.232f,3188.857f,0}},
			{{1670.256f,2815.229f,0},{1619.216f,2810.435f,0}},
			{{1610.145f,2762.064f,0},{1614.817f,2799.946f,0}},
			{{1619.216f,2810.435f,0},{1569.518f,2857.696f,0}},
			{{3477.034f,1923.106f,0},{3499.852f,1899.348f,0}},
			{{3910.818f,2686.551f,0},{3986.156f,2744.194f,0}},
			{{3986.156f,2744.194f,0},{4109.120f,2582.459f,0}},
			{{4040.860f,2492.436f,0},{4109.120f,2582.459f,0}},
			{{3910.818f,2686.551f,0},{4040.860f,2492.436f,0}},
			{{3640.736f,2425.151f,0},{3581.100f,2424.745f,0}},
			{{3640.000f,2440.685f,0},{3700.340f,2440.635f,0}},
			{{3640.000f,2440.685f,0},{3639.972f,2581.135f,0}},
			{{3640.736f,2425.151f,0},{3640.000f,2440.685f,0}},
			{{3700.271f,2472.746f,0},{3759.070f,2471.782f,0}},
			{{3700.271f,2472.746f,0},{3699.973f,2611.672f,0}},
			{{3700.340f,2440.635f,0},{3700.271f,2472.746f,0}},
			{{3759.110f,2502.925f,0},{3816.795f,2504.337f,0}},
			{{3759.110f,2502.925f,0},{3759.282f,2636.809f,0}},
			{{3759.070f,2471.782f,0},{3759.110f,2502.925f,0}},
			{{3818.268f,2467.085f,0},{3878.924f,2471.896f,0}},
			{{3620.886f,2702.523f,0},{3680.213f,2703.967f,0}},
			{{3682.951f,2741.317f,0},{3742.156f,2739.647f,0}},
			{{3742.156f,2739.647f,0},{3849.307f,2739.239f,0}},
			{{256.794f,4267.807f,0},{250.393f,4252.252f,0}},
			{{292.011f,4302.125f,0},{256.794f,4267.807f,0}},
			{{250.393f,4252.252f,0},{240.554f,4259.767f,0}},
			{{210.540f,4451.986f,0},{194.774f,4436.178f,0}},
			{{32.902f,4467.451f,0},{59.486f,4495.416f,0}},
			{{235.513f,4457.027f,0},{189.501f,4411.850f,0}},
			{{329.863f,4291.076f,0},{229.227f,4387.104f,0}},
			{{252.109f,4423.199f,0},{352.473f,4326.391f,0}},
			{{307.254f,4465.231f,0},{296.760f,4453.446f,0}},
			{{450.385f,4477.654f,0},{489.757f,4438.515f,0}},
			{{154.692f,4618.689f,0},{155.783f,4656.769f,0}},
			{{192.403f,4585.108f,0},{193.598f,4620.843f,0}},
			{{214.075f,4029.590f,0},{239.731f,4067.389f,0}},
			{{214.075f,4029.590f,0},{196.328f,4007.903f,0}},
			{{177.419f,3964.684f,0},{196.328f,4007.903f,0}},
			{{394.295f,4357.551f,0},{457.240f,4423.402f,0}},
			{{457.240f,4423.402f,0},{291.710f,4589.434f,0}},
			{{291.710f,4589.434f,0},{225.307f,4519.238f,0}},
			{{394.295f,4357.551f,0},{225.307f,4519.238f,0}},
			{{198.119f,4392.572f,0},{252.066f,4446.056f,0}},
			{{279.266f,4553.396f,0},{252.446f,4525.293f,0}},
			{{204.374f,4567.193f,0},{230.651f,4594.695f,0}},
			{{110.752f,4641.396f,0},{139.730f,4613.390f,0}},
			{{280.744f,4605.178f,0},{209.879f,4529.780f,0}},
			{{260.637f,2000.604f,0},{239.777f,2007.891f,0}},
			{{239.777f,2007.891f,0},{195.992f,1975.249f,0}},
			{{147.530f,1798.696f,0},{147.491f,1823.848f,0}},
			{{147.491f,1823.848f,0},{143.511f,1883.477f,0}},
			{{195.992f,1975.249f,0},{147.682f,1938.175f,0}},
			{{110.693f,1986.963f,0},{147.682f,1938.175f,0}},
			{{147.682f,1938.175f,0},{143.511f,1883.477f,0}},
			{{143.511f,1883.477f,0},{96.241f,1907.558f,0}},
			{{489.757f,4438.515f,0},{546.065f,4440.402f,0}},
			{{546.065f,4440.402f,0},{622.281f,4512.842f,0}},
			{{622.281f,4512.842f,0},{619.565f,4524.304f,0}},
			{{619.565f,4524.304f,0},{554.256f,4601.758f,0}},
			{{554.256f,4601.758f,0},{525.928f,4601.896f,0}},
			{{450.385f,4477.654f,0},{452.354f,4529.999f,0}},
			{{525.928f,4601.896f,0},{452.354f,4529.999f,0}},
			{{3244.854f,3561.043f,0},{3227.198f,3561.484f,0}},
			{{2722.494f,4386.053f,0},{2805.271f,4303.938f,0}},
			{{2805.271f,4303.938f,0},{2828.070f,4282.642f,0}},
			{{2828.070f,4282.642f,0},{2836.946f,4273.766f,0}},
			{{3020.515f,4517.422f,0},{3001.379f,4531.066f,0}},
			{{3035.793f,4508.620f,0},{3020.515f,4517.422f,0}},
			{{3046.587f,4505.544f,0},{3035.793f,4508.620f,0}},
			{{3063.854f,4503.616f,0},{3046.587f,4505.544f,0}},
			{{2836.946f,4273.766f,0},{3063.854f,4503.616f,0}},
			{{3108.305f,4521.964f,0},{3046.568f,4522.079f,0}},
			{{3169.567f,4521.918f,0},{3108.305f,4521.964f,0}},
			{{3115.176f,4503.440f,0},{2866.011f,4253.789f,0}},
			{{2866.011f,4253.789f,0},{2848.868f,4240.850f,0}},
			{{2848.868f,4240.850f,0},{2832.340f,4240.033f,0}},
			{{2832.340f,4240.033f,0},{2820.034f,4243.408f,0}},
			{{2820.034f,4243.408f,0},{2807.041f,4252.201f,0}},
			{{2807.041f,4252.201f,0},{2739.988f,4183.369f,0}},
			{{2713.954f,4210.177f,0},{2779.887f,4277.579f,0}},
			{{2779.887f,4277.579f,0},{2696.515f,4359.118f,0}},
			{{3108.305f,4521.964f,0},{2838.623f,4250.661f,0}},
			{{2838.623f,4250.661f,0},{2805.993f,4278.693f,0}},
			{{2805.993f,4278.693f,0},{2713.830f,4183.674f,0}},
			{{2805.993f,4278.693f,0},{2696.519f,4385.688f,0}},
			{{2696.519f,4385.688f,0},{2602.471f,4290.691f,0}},
			{{2905.006f,4599.003f,0},{2696.519f,4385.688f,0}},
			{{2713.830f,4183.674f,0},{2657.625f,4238.500f,0}},
			{{2800.371f,4098.358f,0},{2713.830f,4183.674f,0}},
			{{2696.515f,4359.118f,0},{2628.427f,4291.524f,0}},
			{{2908.847f,4577.381f,0},{2722.494f,4386.053f,0}},
			{{2816.019f,4109.157f,0},{2739.988f,4183.369f,0}},
			{{2713.954f,4210.177f,0},{2672.666f,4249.431f,0}},
			{{3182.025f,3557.410f,0},{3182.793f,3717.258f,0}},
			{{3063.292f,3826.923f,0},{3182.793f,3717.258f,0}},
			{{3063.292f,3826.923f,0},{2981.645f,3760.140f,0}},
			{{2981.645f,3760.140f,0},{2972.896f,3753.798f,0}},
			{{2972.896f,3753.798f,0},{2963.078f,3749.222f,0}},
			{{2963.078f,3749.222f,0},{2950.985f,3748.407f,0}},
			{{3218.092f,3556.597f,0},{3219.185f,3648.484f,0}},
			{{3219.185f,3648.484f,0},{3327.036f,3653.566f,0}},
			{{3327.036f,3653.566f,0},{3341.249f,3656.161f,0}},
			{{3341.249f,3656.161f,0},{3350.757f,3660.241f,0}},
			{{3350.757f,3660.241f,0},{3364.443f,3670.395f,0}},
			{{3364.443f,3670.395f,0},{3408.742f,3713.801f,0}},
			{{3353.799f,3709.333f,0},{3330.903f,3691.838f,0}},
			{{3330.903f,3691.838f,0},{3220.655f,3686.785f,0}},
			{{3220.655f,3686.785f,0},{3220.143f,3724.271f,0}},
			{{3220.143f,3724.271f,0},{3212.993f,3740.604f,0}},
			{{3479.531f,3958.067f,0},{3440.495f,3994.733f,0}},
			{{3440.495f,3994.733f,0},{3428.864f,4000.535f,0}},
			{{3428.864f,4000.535f,0},{3413.026f,4006.290f,0}},
			{{3413.026f,4006.290f,0},{3388.912f,4006.666f,0}},
			{{3388.912f,4006.666f,0},{3374.387f,4004.122f,0}},
			{{3374.387f,4004.122f,0},{3360.171f,3996.282f,0}},
			{{3360.171f,3996.282f,0},{3333.223f,3974.643f,0}},
			{{3333.223f,3974.643f,0},{3296.823f,3970.208f,0}},
			{{3249.409f,4004.846f,0},{3238.969f,4014.520f,0}},
			{{3228.715f,4022.421f,0},{3238.969f,4014.520f,0}},
			{{3228.715f,4022.421f,0},{3215.654f,4025.193f,0}},
			{{3296.823f,3970.208f,0},{3249.409f,4004.846f,0}},
			{{3215.654f,4025.193f,0},{3088.325f,4039.896f,0}},
			{{3088.325f,4039.896f,0},{3078.029f,4036.773f,0}},
			{{3078.029f,4036.773f,0},{3069.606f,4030.740f,0}},
			{{3069.606f,4030.740f,0},{2985.731f,3952.549f,0}},
			{{2985.731f,3952.549f,0},{2816.019f,4109.157f,0}},
			{{2672.666f,4249.431f,0},{2628.427f,4291.524f,0}},
			{{2774.938f,3836.831f,0},{2801.835f,3807.236f,0}},
			{{2801.835f,3807.236f,0},{2820.748f,3797.855f,0}},
			{{2820.748f,3797.855f,0},{2952.632f,3785.755f,0}},
			{{2952.632f,3785.755f,0},{3036.355f,3853.118f,0}},
			{{2786.991f,4084.698f,0},{2714.217f,4156.432f,0}},
			{{2871.918f,4006.594f,0},{2786.991f,4084.698f,0}},
			{{3036.355f,3853.118f,0},{2871.918f,4006.594f,0}},
			{{2714.217f,4156.432f,0},{2657.251f,4211.523f,0}},
			{{2950.985f,3748.407f,0},{2811.081f,3762.438f,0}},
			{{2811.081f,3762.438f,0},{2800.786f,3765.357f,0}},
			{{2800.786f,3765.357f,0},{2789.965f,3769.426f,0}},
			{{2789.965f,3769.426f,0},{2780.098f,3776.949f,0}},
			{{2752.666f,3803.321f,0},{2780.098f,3776.949f,0}},
			{{3384.030f,3967.963f,0},{3352.422f,3941.435f,0}},
			{{3397.734f,3970.460f,0},{3384.030f,3967.963f,0}},
			{{3514.582f,3760.681f,0},{3445.787f,3826.633f,0}},
			{{3538.479f,3737.664f,0},{3514.582f,3760.681f,0}},
			{{3538.479f,3737.664f,0},{3553.023f,3725.761f,0}},
			{{3579.660f,3724.420f,0},{3593.304f,3732.222f,0}},
			{{3593.304f,3732.222f,0},{3614.280f,3753.537f,0}},
			{{3614.280f,3753.537f,0},{3676.817f,3814.955f,0}},
			{{3750.037f,3747.337f,0},{3779.063f,3719.810f,0}},
			{{3676.817f,3814.955f,0},{3750.037f,3747.337f,0}},
			{{3794.760f,3705.990f,0},{3779.063f,3719.810f,0}},
			{{3794.760f,3705.990f,0},{3792.620f,3606.892f,0}},
			{{3792.527f,3790.622f,0},{3775.059f,3774.465f,0}},
			{{3775.059f,3774.465f,0},{3701.850f,3842.163f,0}},
			{{3792.527f,3790.622f,0},{3722.234f,3862.102f,0}},
			{{3722.234f,3862.102f,0},{3701.850f,3842.163f,0}},
			{{3775.779f,3748.589f,0},{3676.352f,3841.749f,0}},
			{{3676.352f,3841.749f,0},{3722.254f,3887.896f,0}},
			{{3568.756f,3734.622f,0},{3676.352f,3841.749f,0}},
			{{3831.021f,3702.992f,0},{3828.250f,3718.217f,0}},
			{{3828.250f,3718.217f,0},{3822.358f,3728.596f,0}},
			{{3829.310f,3607.279f,0},{3831.021f,3702.992f,0}},
			{{3871.525f,3608.331f,0},{3869.001f,3714.909f,0}},
			{{3869.001f,3714.909f,0},{3818.801f,3763.664f,0}},
			{{3822.358f,3728.596f,0},{3802.745f,3748.512f,0}},
			{{3818.801f,3763.664f,0},{3802.745f,3748.512f,0}},
			{{3906.818f,3607.310f,0},{3905.743f,3707.703f,0}},
			{{3905.743f,3707.703f,0},{3905.347f,3721.136f,0}},
			{{3905.347f,3721.136f,0},{3901.919f,3731.054f,0}},
			{{3901.919f,3731.054f,0},{3894.624f,3740.088f,0}},
			{{3894.624f,3740.088f,0},{3844.256f,3789.722f,0}},
			{{3844.256f,3789.722f,0},{3851.280f,3797.560f,0}},
			{{3851.280f,3797.560f,0},{3924.513f,3872.543f,0}},
			{{3924.513f,3872.543f,0},{3932.344f,3882.969f,0}},
			{{3932.344f,3882.969f,0},{3937.086f,3893.260f,0}},
			{{3937.086f,3893.260f,0},{3936.690f,3905.597f,0}},
			{{3936.690f,3905.597f,0},{3932.972f,3917.500f,0}},
			{{3932.972f,3917.500f,0},{3927.600f,3926.312f,0}},
			{{3927.600f,3926.312f,0},{3900.456f,3953.939f,0}},
			{{3900.456f,3953.939f,0},{3938.935f,3991.572f,0}},
			{{3433.206f,3671.449f,0},{3407.653f,3696.756f,0}},
			{{3341.443f,3672.177f,0},{3201.030f,3666.601f,0}},
			{{3201.030f,3666.601f,0},{3199.818f,3726.230f,0}},
			{{3199.457f,3558.344f,0},{3201.030f,3666.601f,0}},
			{{3404.559f,3733.400f,0},{3341.443f,3672.177f,0}},
			{{3479.531f,3958.067f,0},{3641.559f,4117.714f,0}},
			{{3641.559f,4117.714f,0},{3651.339f,4121.764f,0}},
			{{3651.339f,4121.764f,0},{3664.578f,4122.447f,0}},
			{{3664.578f,4122.447f,0},{3674.922f,4119.007f,0}},
			{{3674.922f,4119.007f,0},{3713.740f,4083.259f,0}},
			{{3817.105f,4075.843f,0},{3761.301f,4129.725f,0}},
			{{3867.146f,4164.717f,0},{3749.919f,4046.704f,0}},
			{{3802.586f,3991.794f,0},{3812.562f,4001.562f,0}},
			{{3860.413f,4032.965f,0},{3893.865f,3999.181f,0}},
			{{3860.413f,4032.965f,0},{3852.010f,4024.808f,0}},
			{{3802.586f,3991.794f,0},{3749.919f,4046.704f,0}},
			{{3842.072f,4030.167f,0},{3834.297f,4022.481f,0}},
			{{3834.297f,4022.481f,0},{3875.007f,3980.448f,0}},
			{{3875.007f,3980.448f,0},{3893.865f,3999.181f,0}},
			{{3818.294f,4058.412f,0},{3808.230f,4048.813f,0}},
			{{3782.494f,4074.729f,0},{3808.230f,4048.813f,0}},
			{{3626.499f,4546.108f,0},{3618.451f,4537.591f,0}},
			{{3618.451f,4537.591f,0},{3582.209f,4500.334f,0}},
			{{3662.212f,4582.959f,0},{3626.499f,4546.108f,0}},
			{{3662.212f,4582.959f,0},{3710.167f,4534.388f,0}},
			{{3626.499f,4546.108f,0},{3674.028f,4498.418f,0}},
			{{3618.451f,4537.591f,0},{3666.214f,4490.360f,0}},
			{{3710.167f,4534.388f,0},{3674.028f,4498.418f,0}},
			{{3674.028f,4498.418f,0},{3666.214f,4490.360f,0}},
			{{3666.214f,4490.360f,0},{3631.299f,4455.189f,0}},
			{{3631.299f,4455.189f,0},{3582.209f,4500.334f,0}},
			{{3674.277f,4417.100f,0},{3631.299f,4455.189f,0}},
			{{3582.209f,4500.334f,0},{3556.950f,4522.268f,0}},
			{{4003.637f,4554.274f,0},{3978.888f,4578.958f,0}},
			{{4003.637f,4554.274f,0},{3883.540f,4429.349f,0}},
			{{3883.540f,4429.349f,0},{3855.179f,4404.104f,0}},
			{{3855.179f,4404.104f,0},{3823.619f,4373.238f,0}},
			{{3811.545f,4451.427f,0},{3831.422f,4431.208f,0}},
			{{3839.156f,4476.518f,0},{3858.298f,4457.102f,0}},
			{{3858.298f,4457.102f,0},{3831.422f,4431.208f,0}},
			{{3978.888f,4578.958f,0},{3858.298f,4457.102f,0}},
			{{3831.422f,4431.208f,0},{3804.406f,4404.022f,0}},
			{{3821.190f,4467.275f,0},{3857.029f,4431.037f,0}},
			{{3892.306f,4465.325f,0},{3857.029f,4431.037f,0}},
			{{3988.624f,4564.367f,0},{3892.306f,4465.325f,0}},
			{{3776.771f,4386.816f,0},{3804.406f,4404.022f,0}},
			{{3857.029f,4431.037f,0},{3778.590f,4367.787f,0}},
			{{3778.590f,4367.787f,0},{3665.296f,4399.912f,0}},
			{{4129.157f,4264.920f,0},{3778.590f,4367.787f,0}},
			{{4133.407f,4283.266f,0},{3823.619f,4373.238f,0}},
			{{3776.771f,4386.816f,0},{3686.371f,4413.167f,0}},
			{{4279.345f,4054.564f,0},{4279.259f,4090.045f,0}},
			{{4276.650f,3954.204f,0},{4279.345f,4054.564f,0}},
			{{4279.259f,4090.045f,0},{4138.590f,4231.774f,0}},
			{{4138.590f,4231.774f,0},{4119.364f,4249.158f,0}},
			{{4119.364f,4249.158f,0},{3689.631f,4373.552f,0}},
			{{3689.631f,4373.552f,0},{3658.408f,4382.415f,0}},
			{{3658.408f,4382.415f,0},{3650.411f,4388.664f,0}},
			{{3650.411f,4388.664f,0},{3538.882f,4489.582f,0}},
			{{4164.482f,4257.632f,0},{4142.240f,4278.250f,0}},
			{{4142.240f,4278.250f,0},{4133.407f,4283.266f,0}},
			{{3686.371f,4413.167f,0},{3674.277f,4417.100f,0}},
			{{3545.178f,4531.984f,0},{3556.950f,4522.268f,0}},
			{{3545.178f,4531.984f,0},{3534.532f,4534.708f,0}},
			{{4377.933f,4558.269f,0},{4356.820f,4537.649f,0}},
			{{4479.098f,4540.971f,0},{4415.599f,4478.906f,0}},
			{{4415.599f,4478.906f,0},{4425.158f,4469.208f,0}},
			{{4356.820f,4537.649f,0},{4415.599f,4478.906f,0}},
			{{4066.814f,4526.742f,0},{4092.404f,4551.843f,0}},
			{{4092.404f,4551.843f,0},{4298.432f,4342.914f,0}},
			{{4312.084f,3953.575f,0},{4315.083f,4054.161f,0}},
			{{4348.486f,3951.924f,0},{4349.238f,4021.329f,0}},
			{{4315.083f,4054.161f,0},{4349.238f,4021.329f,0}},
			{{4385.397f,3950.737f,0},{4385.999f,4009.653f,0}},
			{{4385.999f,4009.653f,0},{4386.306f,4020.961f,0}},
			{{4386.306f,4020.961f,0},{4383.747f,4032.076f,0}},
			{{4383.747f,4032.076f,0},{4377.957f,4040.910f,0}},
			{{4377.957f,4040.910f,0},{4190.875f,4231.487f,0}},
			{{4525.392f,4153.860f,0},{4317.659f,4361.299f,0}},
			{{4317.659f,4361.299f,0},{4425.158f,4469.208f,0}},
			{{4190.875f,4231.487f,0},{4317.659f,4361.299f,0}},
			{{4525.392f,4153.860f,0},{4596.547f,4223.725f,0}},
			{{4596.547f,4223.725f,0},{4555.101f,4265.468f,0}},
			{{4570.871f,4281.091f,0},{4555.101f,4265.468f,0}},
			{{4593.453f,4303.512f,0},{4570.871f,4281.091f,0}},
			{{4556.638f,4296.178f,0},{4570.871f,4281.091f,0}},
			{{4552.993f,4317.342f,0},{4566.677f,4330.482f,0}},
			{{4566.677f,4330.482f,0},{4549.295f,4348.055f,0}},
			{{4593.453f,4303.512f,0},{4566.677f,4330.482f,0}},
			{{4549.295f,4348.055f,0},{4560.457f,4359.120f,0}},
			{{4560.457f,4359.120f,0},{4492.808f,4426.112f,0}},
			{{4492.808f,4426.112f,0},{4480.919f,4414.115f,0}},
			{{4480.919f,4414.115f,0},{4425.158f,4469.208f,0}},
			{{4066.814f,4526.742f,0},{4248.028f,4342.954f,0}},
			{{4164.482f,4257.632f,0},{4248.028f,4342.954f,0}},
			{{4081.888f,4537.203f,0},{4273.823f,4343.188f,0}},
			{{4273.823f,4343.188f,0},{4164.930f,4231.436f,0}},
			{{4164.930f,4231.436f,0},{4297.086f,4096.391f,0}},
			{{4129.157f,4264.920f,0},{4164.930f,4231.436f,0}},
			{{4099.792f,4342.379f,0},{4124.753f,4317.852f,0}},
			{{3850.747f,4065.104f,0},{3808.016f,4022.865f,0}},
			{{3808.016f,4022.865f,0},{3832.792f,3997.080f,0}},
			{{3771.814f,4059.022f,0},{3808.016f,4022.865f,0}},
			{{3775.615f,3967.350f,0},{3601.773f,3793.215f,0}},
			{{3601.773f,3793.215f,0},{3587.756f,3779.840f,0}},
			{{3587.756f,3779.840f,0},{3568.540f,3760.798f,0}},
			{{3568.540f,3760.798f,0},{3557.219f,3771.403f,0}},
			{{3557.219f,3771.403f,0},{3548.062f,3780.388f,0}},
			{{3548.062f,3780.388f,0},{3448.837f,3871.639f,0}},
			{{3448.837f,3871.639f,0},{3476.444f,3900.893f,0}},
			{{3476.444f,3900.893f,0},{3485.841f,3910.289f,0}},
			{{3485.841f,3910.289f,0},{3502.244f,3927.745f,0}},
			{{3502.244f,3927.745f,0},{3659.525f,4085.916f,0}},
			{{3659.525f,4085.916f,0},{3775.615f,3967.350f,0}},
			{{3977.852f,4055.961f,0},{3874.283f,3954.441f,0}},
			{{3874.283f,3954.441f,0},{3832.792f,3997.080f,0}},
			{{3925.820f,3901.020f,0},{3874.283f,3954.441f,0}},
			{{4297.086f,4096.391f,0},{4367.839f,4025.176f,0}},
			{{4294.225f,3955.326f,0},{4297.086f,4096.391f,0}},
			{{4366.498f,3953.449f,0},{4367.839f,4025.176f,0}},
			{{3844.051f,3642.877f,0},{3863.662f,3642.910f,0}},
			{{3811.084f,3607.505f,0},{3812.433f,3712.880f,0}},
			{{3722.254f,3887.896f,0},{3802.170f,3967.454f,0}},
			{{3722.254f,3887.896f,0},{3818.818f,3790.273f,0}},
			{{3775.779f,3748.589f,0},{3818.818f,3790.273f,0}},
			{{3887.204f,3721.161f,0},{3818.818f,3790.273f,0}},
			{{3812.433f,3712.880f,0},{3775.779f,3748.589f,0}},
			{{3890.171f,3608.699f,0},{3887.204f,3721.161f,0}},
			{{3818.818f,3790.273f,0},{3925.820f,3901.020f,0}},
			{{3832.792f,3997.080f,0},{3802.170f,3967.454f,0}},
			{{4384.498f,1727.670f,0},{4417.003f,1721.462f,0}},
			{{3534.532f,4534.708f,0},{3168.645f,4540.025f,0}},
			{{3168.645f,4540.025f,0},{3101.131f,4540.160f,0}},
			{{2903.211f,4613.860f,0},{2919.713f,4612.780f,0}},
			{{2932.540f,4606.923f,0},{2919.713f,4612.780f,0}},
			{{2890.168f,4609.134f,0},{2903.211f,4613.860f,0}},
			{{3101.131f,4540.160f,0},{3069.869f,4540.535f,0}},
			{{3069.869f,4540.535f,0},{3053.962f,4541.619f,0}},
			{{3053.962f,4541.619f,0},{3042.397f,4546.222f,0}},
			{{3042.397f,4546.222f,0},{3024.191f,4557.761f,0}},
			{{3024.191f,4557.761f,0},{3002.680f,4571.224f,0}},
			{{3002.680f,4571.224f,0},{2987.283f,4581.060f,0}},
			{{2987.283f,4581.060f,0},{2932.540f,4606.923f,0}},
			{{2890.168f,4609.134f,0},{2834.163f,4554.004f,0}},
			{{3526.377f,4497.589f,0},{3179.091f,4503.742f,0}},
			{{3538.882f,4489.582f,0},{3526.377f,4497.589f,0}},
			{{3179.091f,4503.742f,0},{3162.697f,4503.983f,0}},
			{{3162.697f,4503.983f,0},{3150.136f,4503.591f,0}},
			{{3150.136f,4503.591f,0},{3115.176f,4503.440f,0}},
			{{3001.379f,4531.066f,0},{2982.627f,4541.578f,0}},
			{{2982.627f,4541.578f,0},{2908.847f,4577.381f,0}},
			{{3665.296f,4399.912f,0},{3536.915f,4516.404f,0}},
			{{3536.915f,4516.404f,0},{3169.567f,4521.918f,0}},
			{{2657.251f,4211.523f,0},{2625.994f,4173.970f,0}},
			{{2625.994f,4173.970f,0},{2613.481f,3989.385f,0}},
			{{2451.242f,3871.030f,0},{2536.711f,3856.078f,0}},
			{{2536.711f,3856.078f,0},{2537.925f,3866.266f,0}},
			{{2450.090f,3882.552f,0},{2537.925f,3866.266f,0}},
			{{2459.510f,3947.627f,0},{2549.642f,3930.500f,0}},
			{{2549.642f,3930.500f,0},{2576.617f,3998.398f,0}},
			{{2576.617f,3998.398f,0},{2587.546f,4163.800f,0}},
			{{2587.546f,4163.800f,0},{2588.207f,4175.665f,0}},
			{{2588.207f,4175.665f,0},{2590.722f,4188.408f,0}},
			{{2590.722f,4188.408f,0},{2590.722f,4188.408f,0}},
			{{2590.722f,4188.408f,0},{2597.877f,4199.507f,0}},
			{{2597.877f,4199.507f,0},{2631.755f,4237.562f,0}},
			{{2602.032f,4264.855f,0},{2631.755f,4237.562f,0}},
			{{2602.032f,4264.855f,0},{2588.531f,4255.590f,0}},
			{{2588.531f,4255.590f,0},{2574.288f,4254.312f,0}},
			{{2574.288f,4254.312f,0},{2564.488f,4256.384f,0}},
			{{2564.488f,4256.384f,0},{2554.763f,4262.539f,0}},
			{{2554.763f,4262.539f,0},{2523.085f,4295.808f,0}},
			{{2523.085f,4295.808f,0},{2508.455f,4311.196f,0}},
			{{2508.455f,4311.196f,0},{2498.616f,4322.444f,0}},
			{{2498.616f,4322.444f,0},{2493.392f,4334.946f,0}},
			{{2493.392f,4334.946f,0},{2494.002f,4349.665f,0}},
			{{2494.002f,4349.665f,0},{2504.010f,4367.071f,0}},
			{{2504.010f,4367.071f,0},{2548.582f,4412.520f,0}},
			{{2557.326f,4477.027f,0},{2569.086f,4488.512f,0}},
			{{2569.086f,4488.512f,0},{2596.823f,4461.149f,0}},
			{{2557.326f,4477.027f,0},{2585.260f,4449.514f,0}},
			{{2631.751f,4496.390f,0},{2600.195f,4528.291f,0}},
			{{2600.195f,4528.291f,0},{2610.630f,4538.253f,0}},
			{{2642.370f,4506.731f,0},{2610.630f,4538.253f,0}},
			{{2653.597f,4584.793f,0},{2644.415f,4576.188f,0}},
			{{2678.053f,4543.090f,0},{2644.415f,4576.188f,0}},
			{{2686.681f,4551.963f,0},{2653.597f,4584.793f,0}},
			{{2738.550f,4604.016f,0},{2764.495f,4578.107f,0}},
			{{2764.495f,4578.107f,0},{2750.695f,4563.688f,0}},
			{{2785.768f,4600.333f,0},{2764.495f,4578.107f,0}},
			{{2686.681f,4551.963f,0},{2678.053f,4543.090f,0}},
			{{2738.550f,4604.016f,0},{2686.681f,4551.963f,0}},
			{{2678.053f,4543.090f,0},{2642.370f,4506.731f,0}},
			{{2642.370f,4506.731f,0},{2631.751f,4496.390f,0}},
			{{2631.751f,4496.390f,0},{2596.823f,4461.149f,0}},
			{{2596.823f,4461.149f,0},{2585.260f,4449.514f,0}},
			{{2585.260f,4449.514f,0},{2548.582f,4412.520f,0}},
			{{2573.735f,4384.840f,0},{2621.867f,4337.176f,0}},
			{{2566.042f,4376.719f,0},{2614.094f,4329.020f,0}},
			{{2621.867f,4337.176f,0},{2614.094f,4329.020f,0}},
			{{2656.767f,4372.772f,0},{2621.867f,4337.176f,0}},
			{{2614.094f,4329.020f,0},{2577.198f,4291.949f,0}},
			{{2566.042f,4376.719f,0},{2531.259f,4341.272f,0}},
			{{2573.735f,4384.840f,0},{2566.042f,4376.719f,0}},
			{{2609.604f,4420.808f,0},{2573.735f,4384.840f,0}},
			{{2664.759f,4380.833f,0},{2617.677f,4428.858f,0}},
			{{2656.767f,4372.772f,0},{2609.604f,4420.808f,0}},
			{{2617.677f,4428.858f,0},{2609.604f,4420.808f,0}},
			{{2652.860f,4464.581f,0},{2617.677f,4428.858f,0}},
			{{2664.759f,4380.833f,0},{2656.767f,4372.772f,0}},
			{{2700.493f,4417.333f,0},{2664.759f,4380.833f,0}},
			{{2700.493f,4417.333f,0},{2652.860f,4464.581f,0}},
			{{2707.990f,4424.864f,0},{2660.572f,4472.503f,0}},
			{{2660.572f,4472.503f,0},{2652.860f,4464.581f,0}},
			{{2696.313f,4508.636f,0},{2660.572f,4472.503f,0}},
			{{2707.990f,4424.864f,0},{2700.493f,4417.333f,0}},
			{{2743.858f,4461.479f,0},{2707.990f,4424.864f,0}},
			{{2704.837f,4517.559f,0},{2752.963f,4470.629f,0}},
			{{2696.313f,4508.636f,0},{2743.858f,4461.479f,0}},
			{{2752.963f,4470.629f,0},{2743.858f,4461.479f,0}},
			{{2788.338f,4506.518f,0},{2752.963f,4470.629f,0}},
			{{2704.837f,4517.559f,0},{2696.313f,4508.636f,0}},
			{{2740.870f,4553.787f,0},{2704.837f,4517.559f,0}},
			{{2785.768f,4600.333f,0},{2834.163f,4554.004f,0}},
			{{2740.870f,4553.787f,0},{2788.338f,4506.518f,0}},
			{{2750.695f,4563.688f,0},{2798.642f,4516.989f,0}},
			{{2798.642f,4516.989f,0},{2788.338f,4506.518f,0}},
			{{2834.163f,4554.004f,0},{2798.642f,4516.989f,0}},
			{{2750.695f,4563.688f,0},{2740.870f,4553.787f,0}},
			{{2531.259f,4341.272f,0},{2577.198f,4291.949f,0}},
			{{2749.178f,4588.354f,0},{2504.788f,4341.522f,0}},
			{{2504.788f,4341.522f,0},{2576.998f,4264.891f,0}},
			{{2576.998f,4264.891f,0},{2602.471f,4290.691f,0}},
			{{3046.568f,4522.079f,0},{2992.111f,4558.253f,0}},
			{{2992.111f,4558.253f,0},{2905.006f,4599.003f,0}},
			{{2441.338f,272.190f,0},{2474.740f,306.222f,0}},
			{{2397.438f,312.248f,0},{2425.688f,342.113f,0}},
			{{2313.304f,309.780f,0},{2384.300f,384.625f,0}},
			{{2030.885f,271.287f,0},{2069.954f,313.036f,0}},
			{{1986.745f,242.221f,0},{2088.649f,350.750f,0}},
			{{783.082f,3219.417f,0},{739.459f,3100.830f,0}},
			{{860.888f,3299.448f,0},{783.082f,3219.417f,0}},
			{{1592.997f,1874.053f,0},{1597.419f,1892.452f,0}},
			{{1597.419f,1892.452f,0},{1595.071f,1915.834f,0}},
			{{1595.071f,1915.834f,0},{1589.672f,1932.392f,0}},
			{{1589.672f,1932.392f,0},{1568.928f,1953.250f,0}},
			{{1818.288f,2231.180f,0},{1797.417f,2249.371f,0}},
			{{1772.863f,2268.107f,0},{1756.417f,2283.077f,0}},
			{{1797.417f,2249.371f,0},{1764.402f,2221.668f,0}},
			{{1764.402f,2221.668f,0},{1739.743f,2201.562f,0}},
			{{1739.743f,2201.562f,0},{1713.315f,2184.097f,0}},
			{{1713.315f,2184.097f,0},{1698.510f,2173.487f,0}},
			{{1698.510f,2173.487f,0},{1679.468f,2166.704f,0}},
			{{1679.468f,2166.704f,0},{1666.475f,2164.713f,0}},
			{{1666.475f,2164.713f,0},{1651.881f,2162.765f,0}},
			{{1651.881f,2162.765f,0},{1617.649f,2164.985f,0}},
			{{1617.649f,2164.985f,0},{1585.710f,2166.575f,0}},
			{{1585.710f,2166.575f,0},{1558.604f,2166.250f,0}},
			{{1558.604f,2166.250f,0},{1534.886f,2166.889f,0}},
			{{1534.886f,2166.889f,0},{1490.094f,2175.815f,0}},
			{{1490.094f,2175.815f,0},{1476.905f,2182.833f,0}},
			{{1476.905f,2182.833f,0},{1448.473f,2199.510f,0}},
			{{1794.134f,2269.989f,0},{1754.643f,2232.733f,0}},
			{{1568.928f,1953.250f,0},{1544.102f,1955.779f,0}},
			{{1544.102f,1955.779f,0},{1513.659f,1970.510f,0}},
			{{1513.659f,1970.510f,0},{1471.784f,1993.198f,0}},
			{{1471.784f,1993.198f,0},{1454.429f,2011.820f,0}},
			{{1448.473f,2199.510f,0},{1389.495f,2203.720f,0}},
			{{1389.495f,2203.720f,0},{1371.191f,2207.966f,0}},
			{{1371.191f,2207.966f,0},{1354.310f,2213.474f,0}},
			{{1354.310f,2213.474f,0},{1345.365f,2207.310f,0}},
			{{1335.279f,2198.775f,0},{1331.016f,2217.513f,0}},
			{{1454.429f,2011.820f,0},{1435.153f,2052.759f,0}},
			{{1435.153f,2052.759f,0},{1409.905f,2075.649f,0}},
			{{1409.905f,2075.649f,0},{1382.656f,2092.529f,0}},
			{{1382.656f,2092.529f,0},{1359.390f,2109.054f,0}},
			{{1359.390f,2109.054f,0},{1344.805f,2123.461f,0}},
			{{1344.805f,2123.461f,0},{1325.767f,2138.892f,0}},
			{{1325.767f,2138.892f,0},{1310.806f,2173.897f,0}},
			{{1754.643f,2232.733f,0},{1730.344f,2213.716f,0}},
			{{1730.344f,2213.716f,0},{1688.296f,2185.084f,0}},
			{{1688.296f,2185.084f,0},{1652.744f,2177.248f,0}},
			{{1652.744f,2177.248f,0},{1598.813f,2181.469f,0}},
			{{1598.813f,2181.469f,0},{1540.623f,2182.058f,0}},
			{{1540.623f,2182.058f,0},{1493.960f,2190.889f,0}},
			{{1493.960f,2190.889f,0},{1451.816f,2215.309f,0}},
			{{1451.816f,2215.309f,0},{1399.619f,2216.234f,0}},
			{{1399.619f,2216.234f,0},{1350.475f,2228.285f,0}},
			{{1350.475f,2228.285f,0},{1322.088f,2209.038f,0}},
			{{1322.088f,2209.038f,0},{1310.806f,2173.897f,0}},
			{{1383.145f,3386.075f,0},{1405.452f,3403.943f,0}},
			{{1427.616f,3427.831f,0},{1405.452f,3403.943f,0}},
			{{1471.441f,3381.041f,0},{1445.482f,3361.839f,0}},
			{{1412.238f,3300.252f,0},{1445.482f,3361.839f,0}},
			{{105.757f,74.313f,0},{136.563f,104.868f,0}},
			{{136.563f,104.868f,0},{168.280f,72.399f,0}},
			{{168.280f,72.399f,0},{137.396f,42.770f,0}},
			{{105.757f,74.313f,0},{137.396f,42.770f,0}},
			{{460.441f,112.895f,0},{429.327f,80.020f,0}},
			{{460.441f,112.895f,0},{491.638f,82.884f,0}},
			{{491.638f,82.884f,0},{461.101f,50.037f,0}},
			{{429.327f,80.020f,0},{461.101f,50.037f,0}},
			{{160.393f,257.351f,0},{97.521f,201.052f,0}},
			{{256.029f,101.116f,0},{241.058f,113.897f,0}},
			{{285.265f,132.608f,0},{271.539f,143.857f,0}},
			{{256.029f,101.116f,0},{285.265f,132.608f,0}},
			{{228.225f,75.806f,0},{256.029f,101.116f,0}},
			{{285.265f,132.608f,0},{312.704f,162.543f,0}},
			{{97.521f,201.052f,0},{228.225f,75.806f,0}},
			{{182.709f,402.845f,0},{200.918f,384.609f,0}},
			{{358.434f,96.318f,0},{375.729f,79.399f,0}},
			{{328.288f,124.598f,0},{346.007f,107.976f,0}},
			{{292.430f,88.111f,0},{311.613f,69.774f,0}},
			{{322.376f,60.350f,0},{340.387f,42.268f,0}},
			{{318.579f,107.952f,0},{344.541f,135.137f,0}},
			{{282.392f,70.588f,0},{307.460f,96.934f,0}},
			{{348.082f,80.268f,0},{371.185f,104.389f,0}},
			{{311.877f,42.985f,0},{337.583f,70.001f,0}},
			{{165.553f,4188.297f,0},{131.244f,4153.195f,0}},
			{{111.964f,4472.660f,0},{280.944f,4305.171f,0}},
			{{246.096f,4269.516f,0},{280.944f,4305.171f,0}},
			{{240.554f,4259.767f,0},{176.172f,4193.558f,0}},
			{{220.278f,4249.213f,0},{185.654f,4213.335f,0}},
			{{3411.524f,2309.074f,0},{3424.543f,2309.010f,0}},
			{{3411.716f,2228.019f,0},{3426.122f,2228.318f,0}},
			{{3410.902f,2242.423f,0},{3426.697f,2242.406f,0}},
			{{3410.659f,2255.063f,0},{3424.035f,2254.883f,0}},
			{{3411.014f,2268.530f,0},{3424.879f,2268.169f,0}},
			{{3412.261f,2284.686f,0},{3424.427f,2284.095f,0}},
			{{3411.569f,2208.921f,0},{3423.237f,2207.942f,0}},
			{{3412.586f,2172.481f,0},{3423.221f,2182.692f,0}},
			{{3405.798f,2190.174f,0},{3423.221f,2182.692f,0}},
			{{3405.798f,2190.174f,0},{3412.586f,2172.481f,0}},
			{{3387.179f,2187.100f,0},{3387.688f,2171.485f,0}},
			{{4429.454f,1545.127f,0},{4420.552f,1562.231f,0}},
			{{4429.454f,1545.127f,0},{4420.155f,1532.808f,0}},
			{{4420.155f,1532.808f,0},{4418.167f,1510.004f,0}},
			{{4437.996f,1492.049f,0},{4452.294f,1496.920f,0}},
			{{4418.167f,1510.004f,0},{4423.902f,1496.060f,0}},
			{{4437.996f,1492.049f,0},{4423.902f,1496.060f,0}},
			{{4457.138f,1526.390f,0},{4481.104f,1480.217f,0}},
			{{4558.275f,1596.993f,0},{4605.418f,1576.612f,0}},
			{{4485.453f,1463.258f,0},{4605.628f,1524.650f,0}},
			{{4605.628f,1524.650f,0},{4605.418f,1576.612f,0}},
			{{4558.275f,1596.993f,0},{4532.931f,1595.255f,0}},
			{{4532.931f,1595.255f,0},{4462.068f,1550.205f,0}},
			{{4457.613f,1511.248f,0},{4468.113f,1491.820f,0}},
			{{78.466f,58.224f,0},{77.081f,23.903f,0}},
			{{77.765f,523.321f,0},{78.213f,488.536f,0}},
			{{567.510f,55.655f,0},{567.136f,24.511f,0}},
			{{562.306f,490.972f,0},{563.222f,533.853f,0}},
			{{190.166f,246.285f,0},{147.872f,203.606f,0}},
			{{222.562f,120.964f,0},{267.907f,166.997f,0}},
			{{218.552f,439.165f,0},{235.847f,422.246f,0}},
			{{186.235f,468.670f,0},{203.954f,452.048f,0}},
			{{150.377f,432.183f,0},{169.560f,413.846f,0}},
			{{176.526f,452.024f,0},{202.488f,479.209f,0}},
			{{140.339f,414.660f,0},{165.407f,441.006f,0}},
			{{208.200f,423.115f,0},{231.303f,447.236f,0}},
			{{171.995f,385.831f,0},{197.701f,412.847f,0}},
			{{152.476f,80.603f,0},{123.659f,52.218f,0}},
			{{453.200f,96.834f,0},{482.366f,68.804f,0}},
			{{561.053f,183.903f,0},{508.686f,236.225f,0}},
			{{561.053f,183.903f,0},{516.392f,137.711f,0}},
			{{516.392f,137.711f,0},{464.088f,192.164f,0}},
			{{508.686f,236.225f,0},{464.088f,192.164f,0}},
			{{435.912f,309.715f,0},{487.683f,258.098f,0}},
			{{487.683f,258.098f,0},{442.635f,212.809f,0}},
			{{442.635f,212.809f,0},{391.712f,265.504f,0}},
			{{435.912f,309.715f,0},{391.712f,265.504f,0}},
			{{363.266f,241.074f,0},{317.499f,194.485f,0}},
			{{363.266f,241.074f,0},{416.076f,188.376f,0}},
			{{416.076f,188.376f,0},{369.192f,142.309f,0}},
			{{317.499f,194.485f,0},{369.192f,142.309f,0}},
			{{213.451f,355.372f,0},{216.886f,303.662f,0}},
			{{216.886f,303.662f,0},{283.676f,236.187f,0}},
			{{216.886f,303.662f,0},{190.060f,273.920f,0}},
			{{164.079f,300.185f,0},{190.060f,273.920f,0}},
			{{308.035f,207.745f,0},{364.521f,263.320f,0}},
			{{308.035f,207.745f,0},{283.676f,236.187f,0}},
			{{299.476f,251.482f,0},{283.676f,236.187f,0}},
			{{439.034f,190.632f,0},{364.521f,263.320f,0}},
			{{439.034f,190.632f,0},{512.133f,262.872f,0}},
			{{537.657f,265.735f,0},{512.133f,262.872f,0}},
			{{453.568f,314.497f,0},{476.272f,323.432f,0}},
			{{539.712f,323.933f,0},{476.272f,323.432f,0}},
			{{453.568f,314.497f,0},{429.601f,331.493f,0}},
			{{364.521f,263.320f,0},{429.601f,331.493f,0}},
			{{429.601f,331.493f,0},{354.605f,407.430f,0}},
			{{349.308f,487.950f,0},{354.605f,407.430f,0}},
			{{213.451f,355.372f,0},{269.934f,409.747f,0}},
			{{264.965f,483.418f,0},{269.934f,409.747f,0}},
			{{360.320f,498.988f,0},{335.833f,498.907f,0}},
			{{253.210f,504.114f,0},{274.308f,503.722f,0}},
			{{558.104f,256.301f,0},{557.304f,275.489f,0}},
			{{564.682f,333.464f,0},{564.950f,314.303f,0}},
			{{579.332f,243.586f,0},{578.883f,290.877f,0}},
			{{373.107f,519.556f,0},{316.388f,518.570f,0}},
			{{238.997f,522.933f,0},{292.680f,523.702f,0}},
			{{222.817f,530.858f,0},{401.434f,530.582f,0}},
			{{590.619f,235.081f,0},{590.744f,366.245f,0}},
			{{583.801f,347.525f,0},{583.914f,300.378f,0}},
			{{162.167f,315.129f,0},{143.683f,297.024f,0}},
			{{314.848f,253.589f,0},{296.575f,272.007f,0}},
			{{590.744f,366.245f,0},{589.639f,529.282f,0}},
			{{401.434f,530.582f,0},{589.639f,529.282f,0}},
			{{590.619f,235.081f,0},{585.200f,17.942f,0}},
			{{585.200f,17.942f,0},{50.183f,19.542f,0}},
			{{50.183f,19.542f,0},{51.550f,532.701f,0}},
			{{222.817f,530.858f,0},{51.550f,532.701f,0}},
			{{1562.632f,2662.988f,0},{1603.175f,2620.940f,0}},
			{{1465.176f,2763.911f,0},{1562.632f,2662.988f,0}},
			{{4550.253f,2249.161f,0},{4173.528f,2254.783f,0}},
			{{4173.528f,2254.783f,0},{3964.373f,2141.396f,0}},
			{{3964.373f,2141.396f,0},{3576.538f,2141.438f,0}},
			{{1720.421f,2290.199f,0},{1730.044f,2301.743f,0}},
			{{3141.048f,1995.334f,0},{3116.081f,1995.037f,0}},
			{{3140.131f,2030.329f,0},{3116.542f,2030.246f,0}},
			{{3243.618f,2055.533f,0},{3257.550f,2055.593f,0}},
			{{3242.872f,1969.078f,0},{3256.254f,1969.216f,0}},
			{{3242.300f,2041.549f,0},{3243.618f,2055.533f,0}},
			{{3242.304f,1983.299f,0},{3242.872f,1969.078f,0}},
			{{2120.833f,2259.202f,0},{2237.668f,2365.400f,0}},
			{{2011.457f,2156.043f,0},{2120.833f,2259.202f,0}},
			{{1350.163f,2784.961f,0},{1338.390f,2775.250f,0}},
			{{1383.617f,2689.458f,0},{1440.273f,2741.939f,0}},
			{{1440.273f,2741.939f,0},{1577.563f,2599.446f,0}},
			{{1276.013f,2791.292f,0},{1324.560f,2736.236f,0}},
			{{1372.852f,2686.095f,0},{1324.560f,2736.236f,0}},
			{{1379.026f,2729.292f,0},{1307.564f,2806.601f,0}},
			{{1379.026f,2729.292f,0},{1418.492f,2766.105f,0}},
			{{1418.492f,2766.105f,0},{1322.906f,2866.352f,0}},
			{{1377.702f,2706.772f,0},{1441.459f,2764.971f,0}},
			{{1377.702f,2706.772f,0},{1339.833f,2746.640f,0}},
			{{1339.833f,2746.640f,0},{1292.218f,2798.888f,0}},
			{{2237.668f,2365.400f,0},{2076.086f,2536.793f,0}},
			{{2212.750f,2366.065f,0},{2064.828f,2523.388f,0}},
			{{2062.400f,2500.257f,0},{2187.613f,2367.454f,0}},
			{{2187.613f,2367.454f,0},{2010.236f,2200.760f,0}},
			{{2212.750f,2366.065f,0},{2008.508f,2176.772f,0}},
			{{1725.332f,2395.512f,0},{1703.451f,2370.181f,0}},
			{{1629.244f,2417.021f,0},{1621.729f,2424.535f,0}},
			{{1640.301f,2424.835f,0},{1630.892f,2434.118f,0}},
			{{1650.094f,2433.844f,0},{1640.355f,2443.680f,0}},
			{{1660.441f,2443.743f,0},{1650.336f,2453.924f,0}},
			{{1668.841f,2457.285f,0},{1660.859f,2464.521f,0}},
			{{1745.171f,2503.064f,0},{1733.215f,2491.331f,0}},
			{{1758.032f,2493.894f,0},{1744.532f,2480.205f,0}},
			{{1767.873f,2483.025f,0},{1754.152f,2469.937f,0}},
			{{1777.074f,2466.250f,0},{1766.697f,2456.041f,0}},
			{{1774.637f,2376.984f,0},{1782.878f,2385.823f,0}},
			{{1753.711f,2399.758f,0},{1761.543f,2407.669f,0}},
			{{1742.498f,2411.956f,0},{1749.883f,2419.381f,0}},
			{{1992.547f,2510.815f,0},{2004.745f,2499.172f,0}},
			{{2076.086f,2536.793f,0},{2059.106f,2554.980f,0}},
			{{2059.106f,2554.980f,0},{2036.395f,2579.286f,0}},
			{{2036.395f,2579.286f,0},{2015.501f,2602.891f,0}},
			{{2015.501f,2602.891f,0},{1995.011f,2626.703f,0}},
			{{1995.011f,2626.703f,0},{1971.804f,2640.242f,0}},
			{{1971.804f,2640.242f,0},{1945.435f,2648.331f,0}},
			{{1808.323f,2820.865f,0},{1804.724f,2833.444f,0}},
			{{1755.889f,2891.337f,0},{1804.724f,2833.444f,0}},
			{{1755.889f,2891.337f,0},{1691.737f,2959.045f,0}},
			{{1691.737f,2959.045f,0},{1675.865f,2974.611f,0}},
			{{1675.865f,2974.611f,0},{1654.327f,2974.995f,0}},
			{{1654.327f,2974.995f,0},{1641.025f,2966.957f,0}},
			{{1641.025f,2966.957f,0},{1546.877f,2882.098f,0}},
			{{1276.013f,2791.292f,0},{1273.651f,2806.011f,0}},
			{{1273.651f,2806.011f,0},{1269.577f,2826.842f,0}},
			{{1269.577f,2826.842f,0},{1265.804f,2849.195f,0}},
			{{1265.804f,2849.195f,0},{1268.581f,2862.565f,0}},
			{{1268.581f,2862.565f,0},{1287.462f,2879.995f,0}},
			{{1287.462f,2879.995f,0},{1307.543f,2896.155f,0}},
			{{1307.543f,2896.155f,0},{1319.792f,2901.440f,0}},
			{{1319.792f,2901.440f,0},{1336.912f,2898.793f,0}},
			{{1545.544f,2352.757f,0},{1521.964f,2374.861f,0}},
			{{1545.544f,2352.757f,0},{1570.293f,2376.822f,0}},
			{{1570.293f,2376.822f,0},{1590.792f,2359.161f,0}},
			{{1590.792f,2359.161f,0},{1604.647f,2347.498f,0}},
			{{1604.647f,2347.498f,0},{1616.285f,2341.385f,0}},
			{{1616.285f,2341.385f,0},{1630.107f,2336.064f,0}},
			{{1630.107f,2336.064f,0},{1648.469f,2335.508f,0}},
			{{1648.469f,2335.508f,0},{1662.584f,2339.851f,0}},
			{{1662.584f,2339.851f,0},{1676.286f,2342.436f,0}},
			{{1676.286f,2342.436f,0},{1687.976f,2341.016f,0}},
			{{1687.976f,2341.016f,0},{1697.113f,2334.770f,0}},
			{{1697.113f,2334.770f,0},{1709.287f,2324.404f,0}},
			{{1709.287f,2324.404f,0},{1722.884f,2312.113f,0}},
			{{1722.884f,2312.113f,0},{1743.625f,2294.411f,0}},
			{{1844.731f,2279.546f,0},{1837.137f,2287.464f,0}},
			{{1856.485f,2287.531f,0},{1847.164f,2297.472f,0}},
			{{1856.485f,2287.531f,0},{1868.912f,2298.586f,0}},
			{{1865.596f,2274.542f,0},{1880.489f,2287.989f,0}},
			{{1879.742f,2267.073f,0},{1890.194f,2276.273f,0}},
			{{1890.352f,2256.872f,0},{1900.421f,2266.841f,0}},
			{{1901.807f,2246.331f,0},{1910.797f,2254.154f,0}},
			{{1912.172f,2233.235f,0},{1920.540f,2241.187f,0}},
			{{1921.795f,2224.271f,0},{1930.695f,2232.191f,0}},
			{{1949.281f,2185.276f,0},{1961.738f,2197.564f,0}},
			{{2756.566f,3827.230f,0},{2799.562f,3782.215f,0}},
			{{2010.236f,2200.760f,0},{1882.922f,2334.523f,0}},
			{{2062.400f,2500.257f,0},{1882.922f,2334.523f,0}},
			{{1743.625f,2294.411f,0},{1756.417f,2283.077f,0}},
			{{1797.417f,2249.371f,0},{1817.352f,2268.224f,0}},
			{{1817.352f,2268.224f,0},{1827.771f,2278.506f,0}},
			{{1827.771f,2278.506f,0},{1861.347f,2309.839f,0}},
			{{2001.585f,2160.318f,0},{1861.347f,2309.839f,0}},
			{{1806.247f,2535.490f,0},{1792.946f,2521.338f,0}},
			{{1782.131f,2531.806f,0},{1792.946f,2521.338f,0}},
			{{1790.873f,2480.515f,0},{1800.863f,2489.717f,0}},
			{{1800.863f,2489.717f,0},{1820.886f,2467.231f,0}},
			{{1820.886f,2467.231f,0},{1828.245f,2474.617f,0}},
			{{1871.341f,2388.677f,0},{1882.017f,2377.712f,0}},
			{{1634.855f,2870.223f,0},{1619.905f,2857.130f,0}},
			{{1619.905f,2857.130f,0},{1606.985f,2846.027f,0}},
			{{1619.905f,2857.130f,0},{1627.922f,2848.015f,0}},
			{{1627.922f,2848.015f,0},{1649.039f,2865.549f,0}},
			{{1649.039f,2865.549f,0},{1657.908f,2855.954f,0}},
			{{1668.514f,2865.715f,0},{1657.908f,2855.954f,0}},
			{{1652.498f,2911.818f,0},{1644.106f,2919.905f,0}},
			{{1642.812f,2899.308f,0},{1631.471f,2911.373f,0}},
			{{1632.214f,2887.470f,0},{1619.705f,2900.219f,0}},
			{{1686.540f,2457.066f,0},{1699.723f,2470.228f,0}},
			{{1700.948f,2448.755f,0},{1711.045f,2458.917f,0}},
			{{1711.340f,2438.273f,0},{1721.258f,2448.520f,0}},
			{{4327.772f,4359.481f,0},{4427.254f,4457.647f,0}},
			{{4427.254f,4457.647f,0},{4482.333f,4402.758f,0}},
			{{4482.333f,4402.758f,0},{4493.405f,4413.762f,0}},
			{{4493.405f,4413.762f,0},{4547.837f,4360.570f,0}},
			{{4327.772f,4359.481f,0},{4524.425f,4163.853f,0}},
			{{4547.837f,4360.570f,0},{4499.207f,4312.379f,0}},
			{{4499.207f,4312.379f,0},{4586.037f,4224.092f,0}},
			{{4524.425f,4163.853f,0},{4586.037f,4224.092f,0}},
			{{4522.493f,4226.995f,0},{4555.021f,4194.085f,0}},
			{{2626.296f,186.857f,0},{2729.982f,283.939f,0}},
			{{2626.296f,186.857f,0},{2580.611f,233.516f,0}},
			{{2580.611f,233.516f,0},{2569.980f,222.856f,0}},
			{{2569.980f,222.856f,0},{2509.977f,282.954f,0}},
			{{2509.977f,282.954f,0},{2556.628f,328.773f,0}},
			{{2556.628f,328.773f,0},{2482.500f,405.258f,0}},
			{{2729.982f,283.939f,0},{2543.823f,467.769f,0}},
			{{2543.823f,467.769f,0},{2482.500f,405.258f,0}},
			{{2536.476f,408.919f,0},{2510.108f,434.870f,0}},
			{{4378.980f,4189.546f,0},{4467.326f,4105.182f,0}},
			{{4378.980f,4189.546f,0},{4429.105f,4239.729f,0}},
			{{4429.105f,4239.729f,0},{4368.607f,4300.581f,0}},
			{{4368.607f,4300.581f,0},{4357.625f,4289.686f,0}},
			{{4297.156f,4352.879f,0},{4358.314f,4413.930f,0}},
			{{4103.574f,4547.777f,0},{4214.260f,4436.753f,0}},
			{{4103.574f,4547.777f,0},{4200.478f,4645.181f,0}},
			{{4200.478f,4645.181f,0},{4250.653f,4596.867f,0}},
			{{4250.653f,4596.867f,0},{4261.978f,4609.015f,0}},
			{{4261.978f,4609.015f,0},{4323.084f,4548.329f,0}},
			{{4323.084f,4548.329f,0},{4273.069f,4499.396f,0}},
			{{4214.260f,4436.753f,0},{4297.156f,4352.879f,0}},
			{{4273.069f,4499.396f,0},{4358.314f,4413.930f,0}},
			{{4299.232f,4413.250f,0},{4328.021f,4384.412f,0}},
			{{4210.546f,4240.597f,0},{4321.233f,4129.573f,0}},
			{{4210.546f,4240.597f,0},{4307.450f,4338.000f,0}},
			{{4307.450f,4338.000f,0},{4357.625f,4289.686f,0}},
			{{4321.233f,4129.573f,0},{4402.204f,4045.872f,0}},
			{{4467.326f,4105.182f,0},{4402.204f,4045.872f,0}},
			{{4402.812f,4109.474f,0},{4435.119f,4077.475f,0}},
			{{3235.089f,4138.027f,0},{3264.680f,4168.872f,0}},
			{{3235.089f,4138.027f,0},{3266.352f,4107.195f,0}},
			{{3266.352f,4107.195f,0},{3296.265f,4137.605f,0}},
			{{3264.680f,4168.872f,0},{3296.265f,4137.605f,0}},
			{{3273.070f,4122.629f,0},{3246.753f,4148.247f,0}},
			{{1806.623f,2343.635f,0},{1815.645f,2352.935f,0}},
			{{1759.716f,2349.101f,0},{1748.447f,2337.479f,0}},
			{{1740.514f,2373.150f,0},{1726.073f,2358.297f,0}},
			{{1623.988f,2399.756f,0},{1610.368f,2413.022f,0}},
			{{1618.378f,2379.455f,0},{1593.998f,2400.915f,0}},
			{{1630.112f,2370.459f,0},{1618.378f,2379.455f,0}},
			{{1642.864f,2368.024f,0},{1674.185f,2375.953f,0}},
			{{1630.112f,2370.459f,0},{1642.864f,2368.024f,0}},
			{{1807.382f,2305.911f,0},{1794.806f,2293.315f,0}},
			{{1822.713f,2319.761f,0},{1807.382f,2305.911f,0}},
			{{1822.713f,2319.761f,0},{1838.434f,2334.319f,0}},
			{{1794.806f,2293.315f,0},{1783.527f,2303.871f,0}},
			{{1783.527f,2303.871f,0},{1772.281f,2311.829f,0}},
			{{1772.281f,2311.829f,0},{1713.115f,2364.972f,0}},
			{{1713.115f,2364.972f,0},{1703.451f,2370.181f,0}},
			{{1674.185f,2375.953f,0},{1690.207f,2375.623f,0}},
			{{1703.451f,2370.181f,0},{1690.207f,2375.623f,0}},
			{{1838.434f,2334.319f,0},{1682.965f,2491.821f,0}},
			{{1682.965f,2491.821f,0},{1593.998f,2400.915f,0}},
			{{1834.054f,2784.983f,0},{1819.708f,2780.857f,0}},
			{{1833.016f,2736.345f,0},{1873.978f,2697.473f,0}},
			{{1825.099f,2749.124f,0},{1833.016f,2736.345f,0}},
			{{1808.323f,2820.865f,0},{1825.099f,2749.124f,0}},
			{{1873.978f,2697.473f,0},{1894.167f,2672.277f,0}},
			{{1894.167f,2672.277f,0},{1915.850f,2658.023f,0}},
			{{1945.435f,2648.331f,0},{1915.850f,2658.023f,0}},
			{{1791.688f,2553.844f,0},{1772.411f,2546.502f,0}},
			{{1772.411f,2546.502f,0},{1757.135f,2562.491f,0}},
			{{1791.688f,2553.844f,0},{1817.184f,2528.268f,0}},
			{{1814.921f,2574.418f,0},{1830.541f,2558.450f,0}},
			{{1834.554f,2606.760f,0},{1848.007f,2595.473f,0}},
			{{1737.706f,2516.653f,0},{1722.218f,2500.550f,0}},
			{{1442.162f,2841.150f,0},{1419.349f,2818.348f,0}},
			{{1417.675f,2868.332f,0},{1394.657f,2846.296f,0}},
			{{1546.877f,2882.098f,0},{1441.927f,2788.681f,0}},
			{{1336.912f,2898.793f,0},{1441.927f,2788.681f,0}},
			{{1807.080f,2412.172f,0},{1862.696f,2357.260f,0}},
			{{1706.806f,2515.856f,0},{1807.080f,2412.172f,0}},
			{{1813.697f,2494.797f,0},{1820.620f,2484.492f,0}},
			{{1811.800f,2510.289f,0},{1813.697f,2494.797f,0}},
			{{1820.620f,2484.492f,0},{1900.318f,2392.965f,0}},
			{{1787.601f,2594.757f,0},{1859.579f,2662.534f,0}},
			{{1706.806f,2515.856f,0},{1787.601f,2594.757f,0}},
			{{1871.292f,2647.497f,0},{1859.579f,2662.534f,0}},
			{{1871.292f,2647.497f,0},{1811.800f,2510.289f,0}},
			{{1900.318f,2392.965f,0},{1862.696f,2357.260f,0}},
			{{1708.425f,2852.853f,0},{1727.510f,2871.042f,0}},
			{{1681.505f,2706.627f,0},{1698.450f,2712.099f,0}},
			{{1666.112f,2703.891f,0},{1681.505f,2706.627f,0}},
			{{1714.241f,2794.875f,0},{1705.576f,2804.812f,0}},
			{{1721.046f,2781.515f,0},{1714.241f,2794.875f,0}},
			{{1723.145f,2767.446f,0},{1721.046f,2781.515f,0}},
			{{1724.389f,2757.150f,0},{1723.145f,2767.446f,0}},
			{{1722.171f,2744.005f,0},{1724.389f,2757.150f,0}},
			{{1717.705f,2731.161f,0},{1722.171f,2744.005f,0}},
			{{1641.975f,2828.305f,0},{1624.959f,2826.811f,0}},
			{{1659.046f,2829.805f,0},{1641.975f,2828.305f,0}},
			{{1599.324f,2788.496f,0},{1597.394f,2768.671f,0}},
			{{1602.282f,2803.887f,0},{1599.324f,2788.496f,0}},
			{{1602.075f,2750.409f,0},{1612.203f,2734.078f,0}},
			{{1597.394f,2768.671f,0},{1602.075f,2750.409f,0}},
			{{1556.849f,2846.067f,0},{1602.282f,2803.887f,0}},
			{{1612.203f,2734.078f,0},{1625.588f,2719.499f,0}},
			{{1625.588f,2719.499f,0},{1644.107f,2708.846f,0}},
			{{1644.107f,2708.846f,0},{1666.112f,2703.891f,0}},
			{{1698.450f,2712.099f,0},{1709.318f,2718.695f,0}},
			{{1709.318f,2718.695f,0},{1717.705f,2731.161f,0}},
			{{1705.576f,2804.812f,0},{1681.410f,2823.956f,0}},
			{{1681.410f,2823.956f,0},{1659.046f,2829.805f,0}},
			{{1624.959f,2826.811f,0},{1582.438f,2868.327f,0}},
			{{1582.438f,2868.327f,0},{1662.603f,2939.958f,0}},
			{{1734.950f,2862.995f,0},{1750.527f,2844.792f,0}},
			{{1662.603f,2939.958f,0},{1734.950f,2862.995f,0}},
			{{1772.913f,2817.429f,0},{1750.527f,2844.792f,0}},
			{{1792.218f,2742.859f,0},{1796.338f,2729.779f,0}},
			{{1772.913f,2817.429f,0},{1792.218f,2742.859f,0}},
			{{1796.338f,2729.779f,0},{1805.560f,2717.055f,0}},
			{{1805.560f,2717.055f,0},{1837.356f,2687.317f,0}},
			{{1603.175f,2620.940f,0},{1683.671f,2539.995f,0}},
			{{1719.234f,2601.101f,0},{1731.451f,2589.479f,0}},
			{{1966.600f,2603.750f,0},{1900.354f,2629.092f,0}},
			{{1966.600f,2603.750f,0},{2041.549f,2524.103f,0}},
			{{2041.549f,2524.103f,0},{1924.968f,2417.185f,0}},
			{{1900.354f,2629.092f,0},{1846.256f,2505.985f,0}},
			{{1846.256f,2505.985f,0},{1924.968f,2417.185f,0}},
			{{3491.330f,2102.339f,0},{3331.991f,2102.259f,0}},
			{{3331.975f,2012.383f,0},{3492.449f,2012.441f,0}},
			{{1556.849f,2846.067f,0},{1465.176f,2763.911f,0}},
			{{1837.356f,2687.317f,0},{1683.671f,2539.995f,0}},
			{{1577.563f,2599.446f,0},{1660.265f,2515.472f,0}},
			{{1307.564f,2806.601f,0},{1299.939f,2844.617f,0}},
			{{1299.939f,2844.617f,0},{1322.906f,2866.352f,0}},
			{{1521.964f,2374.861f,0},{1660.265f,2515.472f,0}},
			{{2921.743f,2141.167f,0},{3576.538f,2141.438f,0}},
			{{3352.418f,2107.306f,0},{3352.418f,2007.306f,0}},
			{{3472.418f,2107.306f,0},{3472.418f,2007.306f,0}},
			{{3428.643f,2097.393f,0},{3428.430f,2017.208f,0}},
			{{3398.254f,2098.483f,0},{3396.700f,2017.396f,0}},
			{{3342.418f,2097.306f,0},{3482.418f,2097.306f,0}},
			{{3342.418f,2017.306f,0},{3482.418f,2017.306f,0}},
			{{3377.293f,2107.639f,0},{3377.293f,2007.639f,0}},
			{{3412.418f,2107.306f,0},{3412.418f,2007.306f,0}},
			{{3482.418f,2107.306f,0},{3482.418f,2007.306f,0}},
			{{3447.050f,2107.306f,0},{3447.050f,2007.306f,0}},
			{{3342.418f,2107.306f,0},{3342.418f,2007.306f,0}},
			{{3312.418f,2107.306f,0},{3312.418f,2007.306f,0}},
			{{3512.418f,2107.306f,0},{3312.418f,2107.306f,0}},
			{{3512.418f,2107.306f,0},{3512.418f,2007.306f,0}},
			{{3312.418f,2007.306f,0},{3512.418f,2007.306f,0}},
			{{3416.092f,1784.054f,0},{3363.093f,1839.443f,0}},
			{{3377.415f,1838.476f,0},{3416.845f,1797.759f,0}},
			{{3430.000f,1797.331f,0},{3387.723f,1842.258f,0}},
			{{3363.823f,1825.578f,0},{3406.457f,1780.060f,0}},
			{{3499.852f,1899.348f,0},{3463.684f,1864.488f,0}},
			{{3528.418f,1929.308f,0},{3499.852f,1899.348f,0}},
			{{3437.286f,1891.434f,0},{3463.684f,1864.488f,0}},
			{{3528.612f,2113.680f,0},{3528.418f,1929.308f,0}},
			{{3296.270f,2113.695f,0},{3528.612f,2113.680f,0}},
			{{3296.282f,1740.124f,0},{3296.270f,2113.695f,0}},
			{{3417.595f,1818.477f,0},{3463.684f,1864.488f,0}},
			{{3339.810f,1740.124f,0},{3390.495f,1791.040f,0}},
			{{3296.282f,1740.124f,0},{3339.810f,1740.124f,0}},
			{{3039.000f,2062.777f,0},{3038.862f,2094.698f,0}},
			{{3017.537f,2113.753f,0},{2956.069f,2113.847f,0}},
			{{3017.537f,2113.753f,0},{3017.559f,2094.542f,0}},
			{{3078.209f,2113.819f,0},{3017.537f,2113.753f,0}},
			{{3017.559f,2094.542f,0},{3038.862f,2094.698f,0}},
			{{2994.344f,2094.565f,0},{2994.431f,2058.155f,0}},
			{{3017.559f,2094.542f,0},{2994.344f,2094.565f,0}},
			{{2956.186f,2058.622f,0},{2955.539f,2007.305f,0}},
			{{2956.069f,2113.847f,0},{2956.186f,2058.622f,0}},
			{{2994.431f,2058.155f,0},{2956.186f,2058.622f,0}},
			{{2994.431f,2058.155f,0},{2994.365f,2030.076f,0}},
			{{2994.365f,2030.076f,0},{3038.804f,2030.282f,0}},
			{{3039.000f,2062.777f,0},{3038.804f,2030.282f,0}},
			{{3078.213f,2062.678f,0},{3039.000f,2062.777f,0}},
			{{3078.213f,2062.678f,0},{3078.209f,2113.819f,0}},
			{{3078.228f,1975.748f,0},{3078.213f,2062.678f,0}},
			{{2955.539f,2007.305f,0},{2956.182f,1958.948f,0}},
			{{3040.246f,1976.127f,0},{3078.228f,1975.748f,0}},
			{{3078.716f,1928.634f,0},{3078.228f,1975.748f,0}},
			{{3024.698f,1960.695f,0},{3040.246f,1976.127f,0}},
			{{3005.857f,1941.358f,0},{2990.219f,1925.358f,0}},
			{{2990.219f,1925.358f,0},{3037.138f,1878.435f,0}},
			{{2956.182f,1958.948f,0},{2990.219f,1925.358f,0}},
			{{3032.761f,1947.967f,0},{3045.290f,1949.024f,0}},
			{{3021.634f,1935.716f,0},{3020.846f,1923.246f,0}},
			{{3020.846f,1923.246f,0},{3031.858f,1922.050f,0}},
			{{3039.136f,1928.933f,0},{3031.858f,1922.050f,0}},
			{{3046.290f,1936.430f,0},{3039.136f,1928.933f,0}},
			{{3045.290f,1949.024f,0},{3046.290f,1936.430f,0}},
			{{3061.324f,1907.529f,0},{3078.716f,1928.634f,0}},
			{{3039.136f,1928.933f,0},{3061.324f,1907.529f,0}},
			{{3061.324f,1907.529f,0},{3037.138f,1878.435f,0}},
			{{3292.441f,2509.408f,0},{3257.214f,2544.395f,0}},
			{{3306.985f,2494.944f,0},{3292.441f,2509.408f,0}},
			{{3208.951f,2496.052f,0},{3226.716f,2513.748f,0}},
			{{3181.216f,2468.298f,0},{3208.951f,2496.052f,0}},
			{{3226.716f,2513.748f,0},{3257.214f,2544.395f,0}},
			{{3350.321f,2451.665f,0},{3306.985f,2494.944f,0}},
			{{3318.626f,2419.540f,0},{3350.321f,2451.665f,0}},
			{{3300.212f,2401.189f,0},{3318.626f,2419.540f,0}},
			{{3274.243f,2375.371f,0},{3300.212f,2401.189f,0}},
			{{3127.230f,2382.845f,0},{3135.805f,2373.999f,0}},
			{{3180.383f,2435.433f,0},{3127.230f,2382.845f,0}},
			{{3244.456f,2369.196f,0},{3180.383f,2435.433f,0}},
			{{3244.456f,2369.196f,0},{3191.968f,2316.995f,0}},
			{{3170.397f,2338.608f,0},{3191.968f,2316.995f,0}},
			{{3187.280f,2288.409f,0},{3274.243f,2375.371f,0}},
			{{3153.908f,2321.902f,0},{3187.280f,2288.409f,0}},
			{{3093.858f,2381.328f,0},{3181.216f,2468.298f,0}},
			{{3093.858f,2381.328f,0},{3118.417f,2357.388f,0}},
			{{3170.397f,2338.608f,0},{3153.908f,2321.902f,0}},
			{{3135.805f,2373.999f,0},{3170.397f,2338.608f,0}},
			{{3135.805f,2373.999f,0},{3118.417f,2357.388f,0}},
			{{3118.417f,2357.388f,0},{3153.908f,2321.902f,0}},
			{{3008.916f,2245.389f,0},{2983.909f,2270.839f,0}},
			{{3008.829f,2234.856f,0},{2994.815f,2249.986f,0}},
			{{3019.660f,2244.835f,0},{3004.883f,2260.115f,0}},
			{{2994.815f,2249.986f,0},{2994.255f,2260.468f,0}},
			{{3004.883f,2260.115f,0},{2994.255f,2260.468f,0}},
			{{2994.255f,2260.468f,0},{2983.909f,2270.839f,0}},
			{{2983.909f,2270.839f,0},{3022.353f,2309.381f,0}},
			{{2967.409f,2254.563f,0},{2983.909f,2270.839f,0}},
			{{2967.409f,2254.563f,0},{2956.288f,2243.346f,0}},
			{{2955.973f,2169.074f,0},{2956.288f,2243.346f,0}},
			{{3018.503f,2169.146f,0},{2955.973f,2169.074f,0}},
			{{3073.031f,2169.166f,0},{3018.503f,2169.146f,0}},
			{{3067.097f,2354.464f,0},{3022.353f,2309.381f,0}},
			{{3067.097f,2354.464f,0},{3100.826f,2320.608f,0}},
			{{3100.826f,2320.608f,0},{3160.160f,2261.577f,0}},
			{{3126.630f,2226.210f,0},{3160.160f,2261.577f,0}},
			{{3105.331f,2204.191f,0},{3126.630f,2226.210f,0}},
			{{3073.031f,2169.166f,0},{3105.331f,2204.191f,0}},
			{{3326.320f,2373.389f,0},{3235.667f,2282.774f,0}},
			{{3408.733f,2392.664f,0},{3377.188f,2424.473f,0}},
			{{3326.320f,2373.389f,0},{3377.188f,2424.473f,0}},
			{{3371.584f,2328.729f,0},{3427.590f,2329.976f,0}},
			{{3326.320f,2373.389f,0},{3357.518f,2342.396f,0}},
			{{3371.584f,2328.729f,0},{3357.518f,2342.396f,0}},
			{{3408.733f,2392.664f,0},{3357.518f,2342.396f,0}},
			{{3426.697f,2242.406f,0},{3426.122f,2228.318f,0}},
			{{3427.590f,2329.976f,0},{3428.087f,2373.590f,0}},
			{{3426.697f,2242.406f,0},{3427.590f,2329.976f,0}},
			{{3408.733f,2392.664f,0},{3428.087f,2373.590f,0}},
			{{3426.122f,2228.318f,0},{3426.122f,2228.318f,0}},
			{{3425.479f,2169.435f,0},{3426.122f,2228.318f,0}},
			{{3364.691f,2169.067f,0},{3425.479f,2169.435f,0}},
			{{3304.495f,2169.012f,0},{3364.691f,2169.067f,0}},
			{{3291.526f,2183.562f,0},{3304.495f,2169.012f,0}},
			{{3313.062f,2204.822f,0},{3291.526f,2183.562f,0}},
			{{3214.092f,2261.221f,0},{3291.526f,2183.562f,0}},
			{{3235.667f,2282.774f,0},{3214.092f,2261.221f,0}},
			{{3313.062f,2204.822f,0},{3235.667f,2282.774f,0}},
			{{3116.542f,2030.246f,0},{3116.360f,2113.728f,0}},
			{{3116.177f,1925.370f,0},{3116.542f,2030.246f,0}},
			{{3258.066f,2031.434f,0},{3258.175f,1878.320f,0}},
			{{3258.110f,2113.950f,0},{3258.066f,2031.434f,0}},
			{{3116.360f,2113.728f,0},{3258.110f,2113.950f,0}},
			{{3112.099f,1910.651f,0},{3116.177f,1925.370f,0}},
			{{3224.772f,1841.468f,0},{3185.585f,1841.727f,0}},
			{{3225.351f,1878.535f,0},{3224.772f,1841.468f,0}},
			{{3225.351f,1878.535f,0},{3258.175f,1878.320f,0}},
			{{3186.855f,1878.715f,0},{3225.351f,1878.535f,0}},
			{{3186.855f,1878.715f,0},{3185.585f,1841.727f,0}},
			{{3142.681f,1878.770f,0},{3186.855f,1878.715f,0}},
			{{3142.718f,1889.156f,0},{3142.681f,1878.770f,0}},
			{{3142.681f,1878.770f,0},{3142.426f,1842.264f,0}},
			{{3185.585f,1841.727f,0},{3142.426f,1842.264f,0}},
			{{3064.130f,1851.471f,0},{3112.099f,1910.651f,0}},
			{{3258.219f,1830.521f,0},{3258.175f,1878.320f,0}},
			{{3207.329f,1830.388f,0},{3258.219f,1830.521f,0}},
			{{3185.313f,1830.542f,0},{3185.585f,1841.727f,0}},
			{{3185.313f,1830.542f,0},{3207.329f,1830.388f,0}},
			{{3085.104f,1830.477f,0},{3185.313f,1830.542f,0}},
			{{3064.130f,1851.471f,0},{3085.104f,1830.477f,0}},
			{{3261.663f,1544.776f,0},{3088.243f,1548.222f,0}},
			{{3044.268f,1602.604f,0},{3088.243f,1548.222f,0}},
			{{3118.029f,1623.256f,0},{3089.156f,1622.741f,0}},
			{{3036.816f,1667.824f,0},{3062.615f,1641.112f,0}},
			{{3089.156f,1622.741f,0},{3062.615f,1641.112f,0}},
			{{3062.615f,1641.112f,0},{3032.965f,1637.061f,0}},
			{{3032.965f,1637.061f,0},{3044.268f,1602.604f,0}},
			{{3007.286f,1781.434f,0},{3032.965f,1637.061f,0}},
			{{3047.286f,1821.434f,0},{3007.286f,1781.434f,0}},
			{{3258.708f,1721.450f,0},{3277.286f,1721.434f,0}},
			{{3187.198f,2234.974f,0},{3124.475f,2168.560f,0}},
			{{3253.076f,2168.986f,0},{3187.198f,2234.974f,0}},
			{{3124.475f,2168.560f,0},{3253.076f,2168.986f,0}},
			{{3277.286f,1811.434f,0},{3277.286f,1721.434f,0}},
			{{3277.197f,2117.870f,0},{3277.286f,1811.434f,0}},
			{{3377.286f,2451.434f,0},{3257.286f,2571.434f,0}},
			{{3447.286f,2381.434f,0},{3377.286f,2451.434f,0}},
			{{3067.286f,2381.434f,0},{2937.286f,2251.434f,0}},
			{{3257.286f,2571.434f,0},{3067.286f,2381.434f,0}},
			{{3037.286f,1851.434f,0},{3077.286f,1811.434f,0}},
			{{2937.286f,1951.434f,0},{3037.286f,1851.434f,0}},
			{{3097.286f,1921.434f,0},{3097.367f,2117.261f,0}},
			{{3037.286f,1851.434f,0},{3097.286f,1921.434f,0}},
			{{3187.286f,2261.434f,0},{3281.924f,2165.856f,0}},
			{{3187.286f,2261.434f,0},{3094.902f,2165.258f,0}},
			{{3187.286f,2261.434f,0},{3377.286f,2451.434f,0}},
			{{3067.286f,2381.434f,0},{3187.286f,2261.434f,0}},
			{{3077.286f,1811.434f,0},{3277.286f,1811.434f,0}},
			{{2937.004f,2117.496f,0},{2937.286f,1951.434f,0}},
			{{2937.286f,2251.434f,0},{2937.127f,2164.922f,0}},
			{{3447.286f,2381.434f,0},{3444.422f,2165.344f,0}},
			{{3547.286f,1921.434f,0},{3547.187f,2117.724f,0}},
			{{3347.286f,1721.434f,0},{3547.286f,1921.434f,0}},
			{{3347.286f,1721.434f,0},{3277.286f,1721.434f,0}},
			{{4261.732f,3950.590f,0},{4395.833f,3946.460f,0}},
			{{4340.969f,3962.419f,0},{4321.932f,3962.123f,0}},
			{{4546.001f,4099.335f,0},{4534.625f,3930.475f,0}},
			{{4119.036f,4075.447f,0},{4121.961f,3946.408f,0}},
			{{4121.961f,3946.408f,0},{4534.625f,3930.475f,0}},
			{{1392.264f,2584.382f,0},{1373.567f,2580.479f,0}},
			{{1343.695f,2563.845f,0},{1373.567f,2580.479f,0}},
			{{1358.242f,2590.219f,0},{1343.576f,2606.759f,0}},
			{{1373.567f,2580.479f,0},{1358.242f,2590.219f,0}},
			{{1342.305f,2668.678f,0},{1210.553f,2668.939f,0}},
			{{1342.305f,2668.678f,0},{1339.536f,2539.945f,0}},
			{{1340.697f,2589.009f,0},{1211.999f,2589.450f,0}},
			{{3685.724f,3681.796f,0},{3782.585f,3679.795f,0}},
			{{3781.667f,3614.563f,0},{3782.585f,3679.795f,0}},
			{{3924.507f,3613.102f,0},{3923.441f,3661.372f,0}},
			{{3285.872f,3550.391f,0},{3334.123f,3550.189f,0}},
			{{3331.254f,3634.993f,0},{3334.123f,3550.189f,0}},
			{{2927.306f,3607.732f,0},{2926.142f,3551.046f,0}},
			{{3112.636f,3547.771f,0},{2926.142f,3551.046f,0}},
			{{3617.218f,2636.101f,0},{3597.614f,2661.793f,0}},
			{{3597.614f,2661.793f,0},{3573.057f,2664.023f,0}},
			{{3549.228f,2684.936f,0},{3573.057f,2664.023f,0}},
			{{3597.893f,2552.207f,0},{3607.530f,2567.012f,0}},
			{{3628.926f,2579.413f,0},{3607.530f,2567.012f,0}},
			{{3593.536f,2580.508f,0},{3607.530f,2567.012f,0}},
			{{4458.787f,2738.596f,0},{4465.430f,2502.476f,0}},
			{{4460.181f,2319.051f,0},{4636.423f,2318.648f,0}},
			{{4520.255f,2319.179f,0},{4519.707f,2505.913f,0}},
			{{4579.593f,2322.173f,0},{4579.349f,2506.544f,0}},
			{{4638.697f,2300.098f,0},{4639.932f,2507.725f,0}},
			{{4460.181f,2319.051f,0},{4457.883f,2509.184f,0}},
			{{4606.356f,2959.549f,0},{4610.759f,2749.846f,0}},
			{{3878.924f,2471.896f,0},{3883.573f,2628.931f,0}},
			{{3849.307f,2739.239f,0},{3850.585f,2638.301f,0}},
			{{3883.573f,2628.931f,0},{3823.432f,2628.182f,0}},
			{{3581.100f,2424.745f,0},{3579.963f,2548.484f,0}},
			{{3579.963f,2548.484f,0},{3638.726f,2549.112f,0}},
			{{3620.886f,2702.523f,0},{3617.225f,2579.735f,0}},
			{{3617.225f,2579.735f,0},{3697.859f,2580.196f,0}},
			{{3682.951f,2741.317f,0},{3678.521f,2580.800f,0}},
			{{3678.293f,2610.650f,0},{3758.376f,2612.205f,0}},
			{{3850.585f,2638.301f,0},{3745.035f,2638.827f,0}},
			{{3818.268f,2467.085f,0},{3820.755f,2637.873f,0}},
			{{3742.156f,2739.647f,0},{3741.220f,2612.138f,0}},
			{{52.073f,2646.744f,0},{70.416f,2656.854f,0}},
			{{148.460f,2694.465f,0},{121.941f,2656.226f,0}},
			{{125.037f,2646.024f,0},{121.941f,2656.226f,0}},
			{{121.941f,2656.226f,0},{80.139f,2647.639f,0}},
			{{29.423f,2650.647f,0},{62.738f,2673.772f,0}},
			{{62.738f,2673.772f,0},{80.139f,2647.639f,0}},
			{{335.582f,2821.781f,0},{334.746f,2919.026f,0}},
			{{138.354f,2919.597f,0},{334.746f,2919.026f,0}},
			{{180.349f,2916.345f,0},{178.677f,2820.357f,0}},
			{{229.050f,2917.660f,0},{229.225f,2819.035f,0}},
			{{279.780f,2914.986f,0},{279.592f,2820.646f,0}},
			{{149.930f,2532.666f,0},{148.989f,2648.756f,0}},
			{{150.964f,2817.892f,0},{148.989f,2648.756f,0}},
			{{125.047f,2610.862f,0},{148.989f,2648.756f,0}},
			{{210.107f,2523.822f,0},{211.291f,2822.610f,0}},
			{{269.368f,2520.845f,0},{269.579f,2822.422f,0}},
			{{468.229f,2911.452f,0},{347.937f,2912.344f,0}},
			{{468.390f,2858.584f,0},{347.795f,2860.385f,0}},
			{{347.937f,2912.344f,0},{345.457f,2512.365f,0}},
			{{471.066f,2809.889f,0},{335.597f,2810.896f,0}},
			{{471.296f,2760.000f,0},{335.602f,2761.786f,0}},
			{{471.232f,2710.326f,0},{334.533f,2710.035f,0}},
			{{470.543f,2659.901f,0},{332.566f,2660.988f,0}},
			{{467.431f,2608.622f,0},{331.837f,2609.597f,0}},
			{{466.390f,2558.054f,0},{331.825f,2558.941f,0}},
			{{332.446f,2515.716f,0},{335.582f,2821.781f,0}},
			{{128.850f,2818.502f,0},{335.582f,2821.781f,0}},
			{{272.285f,4156.525f,0},{374.668f,4224.484f,0}},
			{{217.236f,4134.836f,0},{200.535f,4093.970f,0}},
			{{217.236f,4134.836f,0},{272.285f,4156.525f,0}},
			{{281.768f,4660.024f,0},{300.555f,4601.646f,0}},
			{{300.555f,4601.646f,0},{355.067f,4545.576f,0}},
			{{355.067f,4545.576f,0},{443.750f,4456.283f,0}},
			{{443.750f,4456.283f,0},{503.477f,4394.820f,0}},
			{{503.477f,4394.820f,0},{514.550f,4338.736f,0}},
			{{514.550f,4338.736f,0},{374.668f,4224.484f,0}},
			{{213.178f,4219.023f,0},{272.285f,4156.525f,0}},
			{{3235.089f,4138.027f,0},{3264.680f,4168.872f,0}},
			{{3235.089f,4138.027f,0},{3266.352f,4107.195f,0}},
			{{3266.352f,4107.195f,0},{3296.265f,4137.605f,0}},
			{{3264.680f,4168.872f,0},{3296.265f,4137.605f,0}},
			{{3273.070f,4122.629f,0},{3246.753f,4148.247f,0}},
			{{3920.922f,3602.191f,0},{3783.175f,3602.132f,0}},
			{{3171.306f,3561.106f,0},{3152.088f,3560.621f,0}},
			{{3275.812f,3551.713f,0},{3123.159f,3551.792f,0}},
			{{1976.035f,2620.253f,0},{2064.828f,2523.388f,0}},
			{{1976.035f,2620.253f,0},{1894.516f,2652.182f,0}},
			{{739.459f,3100.830f,0},{667.042f,3130.236f,0}},
			{{800.543f,3040.836f,0},{739.459f,3100.830f,0}},
			{{1079.387f,3359.069f,0},{860.888f,3299.448f,0}},
			{{1339.281f,3378.631f,0},{1079.387f,3359.069f,0}},
			{{1383.145f,3386.075f,0},{1339.281f,3378.631f,0}},
			{{2375.716f,1975.403f,0},{2397.748f,1975.500f,0}},
			{{2397.748f,1975.500f,0},{2432.723f,1947.918f,0}},
			{{2480.141f,1945.825f,0},{2432.723f,1947.918f,0}},
			{{2549.407f,1953.112f,0},{2607.503f,1882.359f,0}},
			{{2693.508f,1884.535f,0},{2607.503f,1882.359f,0}},
			{{2516.256f,1885.576f,0},{2477.250f,1800.482f,0}},
			{{2419.354f,1811.662f,0},{2477.250f,1800.482f,0}},
			{{2477.250f,1800.482f,0},{2512.870f,1741.536f,0}},
			{{2512.870f,1741.536f,0},{2557.585f,1714.367f,0}},
			{{2557.585f,1714.367f,0},{2600.322f,1709.447f,0}},
			{{2600.322f,1709.447f,0},{2669.304f,1634.243f,0}},
			{{2669.304f,1634.243f,0},{2679.777f,1686.718f,0}},
			{{2717.637f,1744.040f,0},{2679.777f,1686.718f,0}},
			{{2669.546f,1569.206f,0},{2669.304f,1634.243f,0}},
			{{2673.309f,1537.070f,0},{2679.503f,1472.694f,0}},
			{{2725.770f,1452.584f,0},{2679.503f,1472.694f,0}},
			{{2920.124f,375.174f,0},{2913.540f,314.920f,0}},
			{{2913.540f,314.920f,0},{2930.159f,262.744f,0}},
			{{2930.159f,262.744f,0},{2980.878f,177.638f,0}},
			{{2939.776f,59.592f,0},{2980.878f,177.638f,0}},
			{{2480.866f,35.050f,0},{2791.549f,329.155f,0}},
			{{2527.692f,609.932f,0},{2791.549f,329.155f,0}},
			{{2517.988f,1106.450f,0},{2520.313f,1294.957f,0}},
			{{2517.988f,1106.450f,0},{2489.801f,971.026f,0}},
			{{2349.101f,1733.602f,0},{2369.525f,1854.613f,0}},
			{{2359.426f,1945.043f,0},{2369.525f,1854.613f,0}},
			{{2359.426f,1945.043f,0},{2363.676f,2072.275f,0}},
			{{2363.676f,2072.275f,0},{2318.861f,2351.526f,0}},
			{{667.042f,3130.236f,0},{497.716f,3174.706f,0}},
			{{390.763f,3143.521f,0},{497.716f,3174.706f,0}},
			{{2520.313f,1294.957f,0},{2482.139f,1345.786f,0}},
			{{2482.139f,1345.786f,0},{2513.421f,1435.250f,0}},
			{{2513.421f,1435.250f,0},{2449.168f,1516.262f,0}},
			{{2449.168f,1516.262f,0},{2405.010f,1576.930f,0}},
			{{2364.928f,1712.943f,0},{2425.401f,1653.516f,0}},
			{{2405.010f,1576.930f,0},{2425.401f,1653.516f,0}},
			{{2364.928f,1712.943f,0},{2338.282f,1731.547f,0}},
			{{2338.282f,1731.547f,0},{2310.511f,1749.111f,0}},
			{{2403.200f,616.012f,0},{2346.978f,552.743f,0}},
			{{2346.978f,552.743f,0},{2306.956f,589.179f,0}},
			{{2306.956f,589.179f,0},{2078.604f,347.670f,0}},
			{{2511.456f,61.290f,0},{2435.529f,133.936f,0}},
			{{2584.299f,138.813f,0},{2513.264f,208.405f,0}},
			{{2513.264f,208.405f,0},{2435.529f,133.936f,0}},
			{{2519.712f,66.979f,0},{2580.634f,126.857f,0}},
			{{2580.634f,126.857f,0},{2510.808f,192.989f,0}},
			{{2519.712f,66.979f,0},{2447.681f,133.706f,0}},
			{{2510.808f,192.989f,0},{2447.681f,133.706f,0}},
			{{2492.038f,196.475f,0},{2447.312f,153.938f,0}},
			{{2565.270f,211.589f,0},{2592.573f,184.046f,0}},
			{{2498.013f,405.936f,0},{2551.048f,460.243f,0}},
			{{3539.830f,3846.728f,0},{3494.257f,3893.380f,0}},
			{{3347.090f,3782.287f,0},{3370.596f,3757.412f,0}},
			{{3315.453f,3814.402f,0},{3339.069f,3790.349f,0}},
			{{3416.705f,3705.262f,0},{3408.742f,3713.801f,0}},
			{{3389.908f,3733.760f,0},{3376.902f,3744.920f,0}},
			{{3222.507f,3875.573f,0},{3289.685f,3806.443f,0}},
			{{3335.498f,3861.266f,0},{3287.060f,3816.980f,0}},
			{{1757.449f,1170.939f,0},{1757.704f,1245.651f,0}},
			{{1736.047f,1170.768f,0},{1736.707f,1243.955f,0}},
			{{1791.309f,1101.295f,0},{1823.667f,1101.836f,0}},
			{{1747.766f,1100.502f,0},{1780.234f,1101.399f,0}},
			{{1704.320f,1100.399f,0},{1737.386f,1101.266f,0}},
			{{1772.391f,1172.375f,0},{1692.480f,1171.694f,0}},
			{{1746.135f,1177.541f,0},{1747.013f,1240.813f,0}},
			{{1874.773f,1188.996f,0},{1895.514f,1189.377f,0}},
			{{1859.142f,1141.095f,0},{1838.092f,1140.425f,0}},
			{{1886.468f,1169.028f,0},{1887.847f,1128.993f,0}},
			{{1703.378f,1058.784f,0},{1968.518f,1056.942f,0}},
			{{1902.012f,1084.709f,0},{1833.579f,1084.175f,0}},
			{{1898.229f,1066.071f,0},{1834.940f,1065.562f,0}},
			{{1848.403f,1161.053f,0},{1847.569f,1199.223f,0}},
			{{4566.871f,4225.023f,0},{4513.194f,4171.827f,0}},
			{{4445.537f,4107.667f,0},{4396.335f,4062.073f,0}},
			{{4338.830f,4416.964f,0},{4291.221f,4368.116f,0}},
			{{4138.726f,4346.365f,0},{4096.874f,4302.830f,0}},
			{{2791.097f,4344.740f,0},{2745.731f,4389.322f,0}},
			{{4462.963f,3620.317f,0},{4369.515f,3620.327f,0}},
			{{4443.311f,3536.606f,0},{4477.488f,3536.777f,0}},
			{{4369.030f,3537.098f,0},{4403.237f,3536.966f,0}},
			{{4627.642f,3815.537f,0},{4390.165f,3816.512f,0}},
			{{4387.064f,3707.920f,0},{4610.848f,3705.789f,0}},
			{{4488.376f,3623.767f,0},{4527.316f,3623.083f,0}},
			{{4543.499f,3804.642f,0},{4400.698f,3805.613f,0}},
			{{4398.354f,3718.694f,0},{4547.695f,3716.887f,0}},
			{{3247.835f,3873.834f,0},{3291.421f,3828.947f,0}},
			{{3219.053f,3886.761f,0},{3287.060f,3816.980f,0}},
			{{3343.022f,3842.750f,0},{3392.427f,3791.342f,0}},
			{{3938.935f,3991.572f,0},{3975.511f,3954.258f,0}},
			{{1979.128f,1120.307f,0},{1978.855f,1052.723f,0}},
			{{1978.855f,1052.723f,0},{1693.486f,1054.707f,0}},
			{{1692.480f,1171.694f,0},{1693.486f,1054.707f,0}},
			{{3620.807f,4072.643f,0},{3659.308f,4111.093f,0}},
			{{3802.170f,3967.454f,0},{3659.308f,4111.093f,0}},
			{{3831.687f,3970.142f,0},{3748.983f,3886.426f,0}},
			{{3748.983f,3886.426f,0},{3818.089f,3817.748f,0}},
			{{3818.089f,3817.748f,0},{3898.409f,3900.678f,0}},
			{{3831.687f,3970.142f,0},{3898.409f,3900.678f,0}},
			{{3975.511f,3954.258f,0},{4023.278f,4001.792f,0}},
			{{4023.278f,4001.792f,0},{3986.790f,4038.546f,0}},
			{{3986.790f,4038.546f,0},{3938.935f,3991.572f,0}},
			{{3713.740f,4083.259f,0},{3749.919f,4046.704f,0}},
			{{3713.740f,4083.259f,0},{3761.301f,4129.725f,0}},
			{{3965.179f,4069.905f,0},{3867.146f,4164.717f,0}},
			{{3965.179f,4069.905f,0},{3893.865f,3999.181f,0}},
			{{3809.541f,4068.693f,0},{3817.105f,4075.843f,0}},
			{{879.337f,2866.796f,0},{886.294f,2699.071f,0}},
			{{800.543f,3040.836f,0},{879.337f,2866.796f,0}},
			{{1875.366f,1349.738f,0},{1854.168f,1432.536f,0}},
			{{1878.902f,1259.881f,0},{1875.366f,1349.738f,0}},
			{{1658.700f,1160.069f,0},{1696.661f,1248.059f,0}},
			{{2886.883f,1331.023f,0},{3028.796f,1322.435f,0},{3094.857f,1262.200f,0}},
			{{2520.313f,1294.957f,0},{2886.883f,1331.023f,0}},
			{{3183.575f,876.489f,0},{3152.583f,1113.953f,0}},
			{{3214.544f,776.728f,0},{3183.575f,876.489f,0}},
			{{3283.013f,515.636f,0},{3214.544f,776.728f,0}},
			{{3328.811f,272.038f,0},{3283.013f,515.636f,0}},
			{{3327.097f,67.677f,0},{3328.811f,272.038f,0}},
			{{3152.583f,1113.953f,0},{3094.857f,1262.200f,0}},
			{{82.161f,2865.107f,0},{120.407f,2949.892f,0}},
			{{120.407f,2949.892f,0},{247.057f,2950.703f,0}},
			{{308.885f,3026.124f,0},{247.057f,2950.703f,0}},
			{{308.885f,3026.124f,0},{390.763f,3143.521f,0}},
			{{886.294f,2699.071f,0},{785.190f,2392.603f,0}},
			{{785.190f,2392.603f,0},{833.344f,2236.037f,0}},
			{{833.344f,2236.037f,0},{938.099f,2089.078f,0}},
			{{938.099f,2089.078f,0},{1309.719f,2023.112f,0}},
			{{1494.229f,1908.345f,0},{1309.719f,2023.112f,0}},
			{{1625.427f,1859.502f,0},{1494.229f,1908.345f,0}},
			{{1854.168f,1432.536f,0},{1793.275f,1542.849f,0}},
			{{1793.275f,1542.849f,0},{1767.644f,1741.371f,0}},
			{{1995.954f,1119.755f,0},{1995.890f,1244.869f,0}},
			{{1696.661f,1248.059f,0},{1790.981f,1253.610f,0}},
			{{1995.890f,1244.869f,0},{1878.902f,1259.881f,0}},
			{{1878.902f,1259.881f,0},{1790.981f,1253.610f,0}},
			{{1625.427f,1859.502f,0},{1767.644f,1741.371f,0}},
			{{2310.511f,1749.111f,0},{2277.166f,1732.892f,0}},
			{{2277.166f,1732.892f,0},{2037.259f,1709.537f,0}},
			{{2037.259f,1709.537f,0},{1909.263f,1780.147f,0}},
			{{1767.644f,1741.371f,0},{1909.263f,1780.147f,0}},
			{{4071.231f,2482.981f,0},{4070.539f,2466.358f,0}},
			{{4079.350f,2494.145f,0},{4071.231f,2482.981f,0}},
			{{4070.539f,2466.358f,0},{4087.267f,2452.807f,0}},
			{{4087.267f,2452.807f,0},{4143.658f,2407.802f,0}},
			{{4143.658f,2407.802f,0},{4197.213f,2486.407f,0}},
			{{4079.350f,2494.145f,0},{4135.004f,2566.547f,0}},
			{{4197.213f,2486.407f,0},{4135.004f,2566.547f,0}},
			{{4137.979f,2609.217f,0},{4041.696f,2728.617f,0}},
			{{4042.202f,2793.710f,0},{4045.543f,2812.291f,0}},
			{{4041.696f,2728.617f,0},{4042.202f,2793.710f,0}},
			{{4045.543f,2812.291f,0},{4062.197f,2826.818f,0}},
			{{4137.979f,2609.217f,0},{4234.534f,2750.879f,0}},
			{{4062.197f,2826.818f,0},{4136.900f,2838.231f,0}},
			{{4136.900f,2838.231f,0},{4234.534f,2750.879f,0}},
			{{4325.125f,2670.605f,0},{4258.874f,2730.190f,0}},
			{{4325.125f,2670.605f,0},{4211.999f,2519.426f,0}},
			{{4211.999f,2519.426f,0},{4160.298f,2586.932f,0}},
			{{4258.874f,2730.190f,0},{4160.298f,2586.932f,0}},
			{{1744.687f,3604.840f,0},{2083.662f,3866.450f,0}},
			{{1724.173f,3628.561f,0},{2074.781f,3897.045f,0}},
			{{2064.828f,2523.388f,0},{1924.091f,2392.451f,0}},
			{{1687.778f,2365.431f,0},{1631.877f,2346.292f,0}},
			{{1794.134f,2269.989f,0},{1687.778f,2365.431f,0}},
			{{1292.218f,2798.888f,0},{1282.106f,2851.865f,0}},
			{{1324.091f,2888.969f,0},{1282.106f,2851.865f,0}},
			{{1894.516f,2652.182f,0},{1825.718f,2502.793f,0}},
			{{1860.630f,2686.640f,0},{1894.516f,2652.182f,0}},
			{{1698.507f,2731.280f,0},{1654.681f,2711.229f,0}},
			{{1717.729f,2769.297f,0},{1698.507f,2731.280f,0}},
			{{1670.256f,2815.229f,0},{1717.729f,2769.297f,0}},
			{{1654.681f,2711.229f,0},{1610.145f,2762.064f,0}},
			{{1558.573f,2869.481f,0},{1441.459f,2764.971f,0}},
			{{1663.024f,2962.692f,0},{1558.573f,2869.481f,0}},
			{{4654.554f,1779.940f,0},{4581.025f,1780.351f,0}},
			{{2062.304f,2489.843f,0},{1990.824f,2425.093f,0}},
			{{1893.905f,2334.463f,0},{1990.824f,2425.093f,0}},
			{{1972.193f,2252.875f,0},{2010.522f,2212.376f,0}},
			{{1930.170f,2296.112f,0},{1893.905f,2334.463f,0}},
			{{4576.355f,2008.420f,0},{4584.952f,2034.630f,0}},
			{{4584.952f,2034.630f,0},{4548.800f,2076.753f,0}},
			{{4489.383f,1890.105f,0},{4444.703f,1885.580f,0}},
			{{4444.703f,1885.580f,0},{4439.686f,1813.626f,0}},
			{{4439.686f,1813.626f,0},{4478.437f,1774.903f,0}},
			{{4417.003f,1721.462f,0},{4478.437f,1774.903f,0}},
			{{4478.437f,1774.903f,0},{4509.201f,1738.320f,0}},
			{{4548.800f,2076.753f,0},{4546.524f,2123.346f,0}},
			{{4546.524f,2123.346f,0},{4616.223f,2189.043f,0}},
			{{4654.930f,1988.567f,0},{4622.284f,1987.493f,0}},
			{{4622.284f,1987.493f,0},{4603.119f,2005.857f,0}},
			{{4611.790f,2039.344f,0},{4603.394f,2024.615f,0}},
			{{4603.119f,2005.857f,0},{4603.394f,2024.615f,0}},
			{{4611.790f,2039.344f,0},{4569.011f,2084.852f,0}},
			{{4569.011f,2084.852f,0},{4567.813f,2112.606f,0}},
			{{4567.813f,2112.606f,0},{4619.283f,2159.080f,0}},
			{{4668.014f,2104.574f,0},{4619.283f,2159.080f,0}},
			{{4509.201f,1738.320f,0},{4534.556f,1704.258f,0}},
			{{4581.025f,1780.351f,0},{4534.556f,1704.258f,0}},
			{{4489.383f,1890.105f,0},{4649.447f,1859.285f,0}},
			{{4632.734f,1986.277f,0},{4649.447f,1859.285f,0}},
			{{4475.646f,1735.652f,0},{4509.267f,1692.786f,0}},
			{{4509.267f,1692.786f,0},{4470.246f,1661.022f,0}},
			{{4470.246f,1661.022f,0},{4435.294f,1701.281f,0}},
			{{4475.646f,1735.652f,0},{4435.294f,1701.281f,0}},
			{{4546.702f,1935.097f,0},{4581.418f,1894.099f,0}},
			{{4620.876f,1927.685f,0},{4581.418f,1894.099f,0}},
			{{2466.420f,589.646f,0},{2489.801f,971.026f,0}},
			{{1895.349f,2996.150f,0},{2152.567f,2632.259f,0}},
			{{2152.567f,2632.259f,0},{2259.854f,2475.699f,0}},
			{{4492.730f,2223.424f,0},{4316.921f,1525.704f,0}},
			{{4316.921f,1525.704f,0},{4288.717f,1125.050f,0}},
			{{4288.717f,1125.050f,0},{3948.708f,947.447f,0}},
			{{3948.708f,947.447f,0},{3551.577f,605.469f,0}},
			{{2359.638f,415.234f,0},{2430.331f,376.468f,0}},
			{{2287.455f,341.199f,0},{2359.638f,415.234f,0}},
			{{2430.331f,376.468f,0},{2508.553f,456.813f,0}},
			{{2508.553f,456.813f,0},{2553.163f,493.119f,0}},
			{{2553.163f,493.119f,0},{2466.420f,589.646f,0}},
			{{2318.861f,2351.526f,0},{2259.854f,2475.699f,0}},
			{{2008.508f,2176.772f,0},{1862.180f,2333.560f,0}},
			{{1663.024f,2962.692f,0},{1743.776f,2878.280f,0}},
			{{1743.776f,2878.280f,0},{1788.054f,2825.110f,0}},
			{{1788.054f,2825.110f,0},{1811.923f,2733.317f,0}},
			{{1537.720f,2368.083f,0},{1570.318f,2400.689f,0}},
			{{1441.459f,2764.971f,0},{1591.104f,2609.353f,0}},
			{{1324.091f,2888.969f,0},{1441.459f,2764.971f,0}},
			{{1811.923f,2733.317f,0},{1860.630f,2686.640f,0}},
			{{1860.630f,2686.640f,0},{1775.287f,2606.809f,0}},
			{{1825.718f,2502.793f,0},{1924.091f,2392.451f,0}},
			{{1795.734f,2400.487f,0},{1862.180f,2333.560f,0}},
			{{1862.180f,2333.560f,0},{1794.134f,2269.989f,0}},
			{{1924.091f,2392.451f,0},{1862.180f,2333.560f,0}},
			{{1631.877f,2346.292f,0},{1570.318f,2400.689f,0}},
			{{1570.318f,2400.689f,0},{1591.524f,2421.809f,0}},
			{{1591.104f,2609.353f,0},{1683.106f,2515.965f,0}},
			{{1591.524f,2421.809f,0},{1683.106f,2515.965f,0}},
			{{1775.287f,2606.809f,0},{1683.106f,2515.965f,0}},
			{{1795.734f,2400.487f,0},{1683.106f,2515.965f,0}},
			{{3568.756f,3734.622f,0},{3425.214f,3871.539f,0}},
			{{3402.553f,4006.998f,0},{3339.344f,3956.593f,0}},
			{{3339.344f,3956.593f,0},{3290.032f,3952.113f,0}},
			{{3088.095f,4022.221f,0},{2986.198f,3926.506f,0}},
			{{2986.198f,3926.506f,0},{2800.371f,4098.358f,0}},
			{{3062.907f,3853.601f,0},{2986.198f,3926.506f,0}},
			{{3088.095f,4022.221f,0},{3220.529f,4006.632f,0}},
			{{3290.032f,3952.113f,0},{3220.529f,4006.632f,0}},
			{{2799.562f,3782.215f,0},{2959.104f,3766.022f,0}},
			{{3199.818f,3726.230f,0},{3112.408f,3806.574f,0}},
			{{3112.408f,3806.574f,0},{3062.907f,3853.601f,0}},
			{{3062.907f,3853.601f,0},{2959.104f,3766.022f,0}},
			{{2602.471f,4290.691f,0},{2657.625f,4238.500f,0}},
			{{2657.625f,4238.500f,0},{2607.704f,4183.049f,0}},
			{{2607.704f,4183.049f,0},{2594.250f,3993.723f,0}},
			{{2613.481f,3989.385f,0},{2586.118f,3924.833f,0}},
			{{2547.059f,3817.896f,0},{2566.697f,3825.326f,0}},
			{{2502.205f,3824.176f,0},{2547.059f,3817.896f,0}},
			{{2524.742f,3799.458f,0},{2539.704f,3766.310f,0}},
			{{2502.205f,3824.176f,0},{2524.742f,3799.458f,0}},
			{{2586.118f,3924.833f,0},{2566.697f,3825.326f,0}},
			{{2539.704f,3766.310f,0},{2531.065f,3708.048f,0}},
			{{2492.895f,3728.019f,0},{2493.474f,3694.813f,0}},
			{{2499.071f,3755.502f,0},{2492.895f,3728.019f,0}},
			{{2497.076f,3781.188f,0},{2499.071f,3755.502f,0}},
			{{2473.989f,3798.967f,0},{2497.076f,3781.188f,0}},
			{{2439.049f,3805.527f,0},{2473.989f,3798.967f,0}},
			{{2571.837f,3517.267f,0},{2601.006f,3562.552f,0}},
			{{2601.006f,3562.552f,0},{2639.274f,3538.851f,0}},
			{{2547.460f,3602.865f,0},{2601.006f,3562.552f,0}},
			{{2571.837f,3517.267f,0},{2513.974f,3556.853f,0}},
			{{2513.974f,3556.853f,0},{2547.460f,3602.865f,0}},
			{{2493.474f,3694.813f,0},{2547.460f,3602.865f,0}},
			{{2531.065f,3708.048f,0},{2580.611f,3622.262f,0}},
			{{2580.611f,3622.262f,0},{2649.398f,3576.841f,0}},
			{{2649.398f,3576.841f,0},{2792.855f,3565.519f,0}},
			{{2792.250f,3527.364f,0},{2639.274f,3538.851f,0}},
			{{2792.250f,3527.364f,0},{2824.925f,3509.622f,0}},
			{{2824.925f,3509.622f,0},{2873.907f,3535.490f,0}},
			{{2792.855f,3565.519f,0},{2832.341f,3572.650f,0}},
			{{2873.907f,3535.490f,0},{2832.341f,3572.650f,0}},
			{{239.731f,4067.389f,0},{433.849f,3931.393f,0}},
			{{433.849f,3931.393f,0},{586.394f,3941.371f,0}},
			{{586.394f,3941.371f,0},{674.972f,3996.231f,0}},
			{{674.972f,3996.231f,0},{747.385f,4068.906f,0}},
			{{747.385f,4068.906f,0},{789.500f,4107.209f,0}},
			{{789.500f,4107.209f,0},{834.333f,4148.686f,0}},
			{{907.868f,4534.299f,0},{891.794f,4427.133f,0}},
			{{864.553f,4326.280f,0},{853.679f,4280.434f,0}},
			{{891.794f,4427.133f,0},{864.553f,4326.280f,0}},
			{{853.679f,4280.434f,0},{834.333f,4148.686f,0}},
			{{1680.626f,3678.312f,0},{2079.731f,3983.583f,0}},
			{{1700.332f,3654.456f,0},{2086.284f,3950.087f,0}},
			{{2199.587f,3960.702f,0},{2079.731f,3983.583f,0}},
			{{2193.907f,3932.324f,0},{2086.284f,3950.087f,0}},
			{{2189.899f,3887.885f,0},{2074.781f,3897.045f,0}},
			{{2222.660f,3855.979f,0},{2083.662f,3866.450f,0}},
			{{2594.250f,3993.723f,0},{2562.845f,3908.636f,0}},
			{{2480.638f,3927.132f,0},{2562.845f,3908.636f,0}},
			{{2562.845f,3908.636f,0},{2557.838f,3879.984f,0}},
			{{2478.257f,3895.728f,0},{2557.838f,3879.984f,0}},
			{{2552.004f,3834.219f,0},{2557.838f,3879.984f,0}},
			{{2481.794f,3847.857f,0},{2552.004f,3834.219f,0}},
			{{2644.017f,3557.378f,0},{2792.280f,3546.278f,0}},
			{{2566.939f,3605.765f,0},{2644.017f,3557.378f,0}},
			{{2510.294f,3704.680f,0},{2566.939f,3605.765f,0}},
			{{2523.491f,3786.297f,0},{2510.294f,3704.680f,0}},
			{{2480.486f,3818.574f,0},{2523.491f,3786.297f,0}},
			{{2442.620f,3824.888f,0},{2480.486f,3818.574f,0}},
			{{2448.592f,3854.595f,0},{2481.794f,3847.857f,0}},
			{{2454.656f,3898.411f,0},{2478.257f,3895.728f,0}},
			{{2458.763f,3929.930f,0},{2480.638f,3927.132f,0}},
			{{3411.535f,3965.264f,0},{3397.734f,3970.460f,0}},
			{{3451.886f,3928.431f,0},{3411.535f,3965.264f,0}},
			{{3352.422f,3941.435f,0},{3316.887f,3934.212f,0}},
			{{3322.910f,3874.537f,0},{3336.160f,3871.468f,0}},
			{{3284.714f,3912.334f,0},{3322.910f,3874.537f,0}},
			{{3336.160f,3871.468f,0},{3351.173f,3867.506f,0}},
			{{3206.800f,3967.564f,0},{3262.398f,3921.607f,0}},
			{{3064.051f,3975.215f,0},{3103.091f,3937.907f,0}},
			{{3407.653f,3696.756f,0},{3416.705f,3705.262f,0}},
			{{3376.902f,3744.920f,0},{3355.684f,3725.430f,0}},
			{{3538.479f,3737.664f,0},{3461.808f,3661.715f,0}},
			{{3461.808f,3661.715f,0},{3442.450f,3679.966f,0}},
			{{3433.206f,3671.449f,0},{3442.450f,3679.966f,0}},
			{{3215.568f,3988.468f,0},{3284.393f,3934.015f,0}},
			{{3831.687f,3970.142f,0},{3748.983f,3886.426f,0}},
			{{3748.983f,3886.426f,0},{3818.089f,3817.748f,0}},
			{{3818.089f,3817.748f,0},{3898.409f,3900.678f,0}},
			{{3831.687f,3970.142f,0},{3898.409f,3900.678f,0}},
			{{3975.511f,3954.258f,0},{4023.278f,4001.792f,0}},
			{{4023.278f,4001.792f,0},{3986.790f,4038.546f,0}},
			{{3986.790f,4038.546f,0},{3938.935f,3991.572f,0}},
			{{3713.740f,4083.259f,0},{3749.919f,4046.704f,0}},
			{{3713.740f,4083.259f,0},{3761.301f,4129.725f,0}},
			{{3965.179f,4069.905f,0},{3867.146f,4164.717f,0}},
			{{3965.179f,4069.905f,0},{3893.865f,3999.181f,0}},
			{{3852.010f,4024.808f,0},{3809.541f,4068.693f,0}},
			{{3809.541f,4068.693f,0},{3817.105f,4075.843f,0}},
			{{3054.516f,3889.393f,0},{3103.091f,3937.907f,0}},
			{{3054.516f,3889.393f,0},{3014.334f,3927.726f,0}},
			{{3014.334f,3927.726f,0},{3064.051f,3975.215f,0}},
			{{3215.568f,3988.468f,0},{3186.959f,3954.098f,0}},
			{{3445.787f,3826.633f,0},{3418.081f,3800.647f,0}},
			{{3418.081f,3800.647f,0},{3351.173f,3867.506f,0}},
			{{3284.393f,3934.015f,0},{3316.887f,3934.212f,0}},
			{{3186.959f,3954.098f,0},{3206.248f,3897.458f,0}},
			{{3230.636f,3869.339f,0},{3206.248f,3897.458f,0}},
			{{3240.621f,3881.372f,0},{3230.636f,3869.339f,0}},
			{{3248.074f,3891.938f,0},{3240.621f,3881.372f,0}},
			{{3284.393f,3934.015f,0},{3248.074f,3891.938f,0}},
			{{3301.601f,3780.413f,0},{3342.449f,3738.376f,0}},
			{{3355.684f,3725.430f,0},{3342.449f,3738.376f,0}},
			{{3281.601f,3800.413f,0},{3301.601f,3780.413f,0}},
			{{3351.173f,3867.506f,0},{3281.601f,3800.413f,0}},
			{{4558.510f,3582.982f,0},{4558.402f,3559.285f,0}},
			{{4558.402f,3559.285f,0},{4609.636f,3559.288f,0}},
			{{4519.112f,3559.056f,0},{4558.402f,3559.285f,0}},
			{{4588.234f,3695.694f,0},{4624.972f,3705.481f,0}},
			{{4568.234f,3685.694f,0},{4588.234f,3695.694f,0}},
			{{4316.027f,3678.693f,0},{4531.725f,3677.070f,0}},
			{{4324.197f,3655.941f,0},{4326.747f,3513.035f,0}},
			{{4498.234f,3655.694f,0},{4324.197f,3655.941f,0}},
			{{4508.234f,3665.694f,0},{4498.234f,3655.694f,0}},
			{{4538.234f,3665.694f,0},{4508.234f,3665.694f,0}},
			{{4538.234f,3685.694f,0},{4538.234f,3665.694f,0}},
			{{4518.234f,3695.694f,0},{4538.234f,3685.694f,0}},
			{{4384.771f,3695.694f,0},{4518.234f,3695.694f,0}},
			{{4384.872f,3827.817f,0},{4384.771f,3695.694f,0}},
			{{4625.339f,3827.559f,0},{4384.872f,3827.817f,0}},
			{{4624.972f,3705.481f,0},{4625.339f,3827.559f,0}},
			{{4568.234f,3665.694f,0},{4568.234f,3685.694f,0}},
			{{4611.159f,3665.899f,0},{4568.234f,3665.694f,0}},
			{{4611.159f,3665.899f,0},{4609.636f,3559.288f,0}},
			{{4509.344f,3544.512f,0},{4519.112f,3559.056f,0}},
			{{4508.012f,3507.403f,0},{4509.344f,3544.512f,0}},
			{{4326.747f,3513.035f,0},{4508.012f,3507.403f,0}},
			{{2673.309f,1537.070f,0},{2669.546f,1569.206f,0}},
			{{2419.354f,1811.662f,0},{2369.525f,1854.613f,0}},
			{{2480.141f,1945.825f,0},{2516.256f,1885.576f,0}},
			{{2516.256f,1885.576f,0},{2549.407f,1953.112f,0}},
			{{2717.637f,1744.040f,0},{2693.508f,1884.535f,0}},
			{{3551.577f,605.469f,0},{3375.741f,58.860f,0},{3327.097f,67.677f,0}}
		};
		for (const auto &track : tracks)
		{
			Int previous=-1;
			for (Coord3D p : track)
			{
				if(p.x<extent.lo.x+30||p.y<extent.lo.y+30||p.x>extent.hi.x-30||p.y>extent.hi.y-30||
					salvageRoadDistance(p,*anchor->getPosition())<240.0f*240.0f||TheTerrainLogic->isUnderwater(p.x,p.y))
					{previous=-1;continue;}
				p.z=TheTerrainLogic->getGroundHeight(p.x,p.y);
				if(!path->clientSafeQuickDoesPathExist(loco,anchor->getPosition(),&p)){previous=-1;continue;}
				Int index=nodeFor(p,AsciiString("EditedGLA05Road"));link(previous,index);previous=index;
			}
		}
	}
	// Only authored road edges and genuinely coincident nodes are linked. No proximity shortcuts.
	std::vector<bool> used(nodes.size(),false);
	std::vector<Int> chosen;
	std::vector<bool> triedDirt(nodes.size(), false);
	FILE *trace=nullptr;
	{
		AsciiString filename=TheGlobalData->getPath_UserData();filename.concat("salvage-road-routes.tsv");
		trace=fopen(filename.str(),"w");
		if(trace)fprintf(trace,"route\tpoint\tx\ty\troad_type\n");
	}
	std::vector<bool> bridgeRoutes;
    auto addRoute = [&](const std::vector<Coord3D> &points, bool bridgeRoute) {
        salvageRoadRoutes.push_back(points);
        bridgeRoutes.push_back(bridgeRoute);
    };
    Int remaining[4]={10,20,30,40};
    const Int desired[4]={10,20,30,40};
    const char *types[4]={army.tank,army.light,army.rocket,army.infantry};
    auto spawnRoute = [&](Int route, Int membersPerRoute) {
        const auto &points=salvageRoadRoutes[route];
        const bool bridgeRoute=bridgeRoutes[route];

        std::vector<Real> cumulative(points.size(),0);
        for(size_t i=1;i<points.size();++i)
            cumulative[i]=cumulative[i-1]+Sqrt(salvageRoadDistance(points[i-1],points[i]));
		for(Int member=0;member<membersPerRoute;++member)
		{
			Int role=-1; for(Int k=bridgeRoute?2:0;k<4;++k) if(remaining[k]>0 && (role<0 || remaining[k]*desired[role]>remaining[role]*desired[k]))role=k; if(role<0)continue; const char *type=types[role];
			const Real target=cumulative.back()*(member+0.5f)/membersPerRoute;
            Int spawnIndex=0;
            while(spawnIndex+1<(Int)points.size() && cumulative[spawnIndex+1]<target)++spawnIndex;
            Coord3D spawn=points[spawnIndex];
            if(spawnIndex+1<(Int)points.size() && cumulative[spawnIndex+1]>cumulative[spawnIndex])
            {
                const Real t=(target-cumulative[spawnIndex])/(cumulative[spawnIndex+1]-cumulative[spawnIndex]);
                const Coord3D &b=points[spawnIndex+1];
                spawn.x+=(b.x-spawn.x)*t;spawn.y+=(b.y-spawn.y)*t;
                spawn.z=TheTerrainLogic->getGroundHeight(spawn.x,spawn.y);
            }
			AsciiString name;name.format("salvage_scout_road%d_%d",route,member+1);
			Object *unit=salvagePreviewSpawn(type,name.str(),enemy,spawn,anchor);
			if(unit)
			{
				unit->setVisionRange((std::max)(unit->getVisionRange(),280.0f));
                unit->setShroudClearingRange((std::max)(unit->getShroudClearingRange(),300.0f));
                const Int dir=spawnIndex+1<(Int)points.size()?1:-1;
				salvageRoadAgents.push_back({unit->getID(),route,spawnIndex+dir,dir,*unit->getPosition(),0,false});
                --remaining[role];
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
	const Int routeLimit = 24; // Common route ceiling across battlefields.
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
			if(depth[index]>0 && d>farthest && d>=(dirtOnly ? 160.0f*160.0f : 300.0f*300.0f)){end=index;farthest=d;}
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
	// Allocate a common opening budget, proportional to safe route capacity.
    // Never exceed the physical spacing limit merely to meet the target.
    const Int openingBudget=100;
    std::vector<Int> allocation(salvageRoadRoutes.size(),1), capacity;
    for(size_t i=0;i<salvageRoadRoutes.size();++i)
        capacity.push_back(bridgeRoutes[i]?1:salvageRoadPatrolCapacity(salvageRoadRoutes[i]));
    for(Int total=(Int)allocation.size();total<openingBudget;++total)
    {
        Int best=-1;
        for(Int i=0;i<(Int)allocation.size();++i)
            if(allocation[i]<capacity[i] && (best<0 || capacity[i]*(allocation[best]+1)>capacity[best]*(allocation[i]+1)))best=i;
        if(best<0)break;
        ++allocation[best];
    }
    for(Int i=0;i<(Int)allocation.size();++i)if(bridgeRoutes[i])spawnRoute(i,allocation[i]);
    for(Int i=0;i<(Int)allocation.size();++i)if(!bridgeRoutes[i])spawnRoute(i,allocation[i]);
    if(trace)fclose(trace);
}

// Adjust only the transient locomotor target, not the queued patrol path.
void operationSalvagePatrolSteering(Object *unit, Coord3D &goal, Real remaining, Real &speed)
{
    const bool infantry=unit->isKindOf(KINDOF_INFANTRY);
    if((!infantry && !unit->isKindOf(KINDOF_VEHICLE)) || remaining<8.0f ||
       !salvageRoadAgentAssigned(unit->getID()) || unit->isDisabled() ||
       !unit->getControllingPlayer() || unit->getControllingPlayer()->getPlayerType()!=PLAYER_COMPUTER ||
       unit->getAI()->getCurrentStateID()!=AI_FOLLOW_PATH ||
       (unit->getAI()->isAttacking() && unit->getAI()->getCurrentVictim()))return;
    SalvageRoadAgent *traffic=nullptr;
    for(auto &entry:salvageRoadAgents)if(entry.id==unit->getID()){traffic=&entry;break;}
    if(!traffic)return;
    const UnsignedInt frame=TheGameLogic->getFrame();
    const Coord3D pos=*unit->getPosition();
    if(unit->getLayer()!=LAYER_GROUND)return;
    auto *ai=unit->getAI();
    const Int index=ai->friend_getCurrentGoalPathIndex();
    const Coord3D *end=ai->friend_getGoalPathPosition(index);
    const Coord3D *start=ai->friend_getGoalPathPosition(index-1);
    if(!end)return;
    if(!start)start=&pos;
    const Real dx=end->x-start->x,dy=end->y-start->y;
    const Real len=Sqrt(dx*dx+dy*dy);
    if(len<10.0f)return;
    const Real fx=dx/len,fy=dy/len;
    Real best=0; Real clearance=0;
    Real opposing=0; bool nearby=false; bool hullConflict=false; ObjectID clearanceVehicle=INVALID_ID;
    const bool sample=(frame+(UnsignedInt)unit->getID())%15==0;
    Real nearest=300.0f*300.0f, nearLong=0,nearSide=0,nearSpeed=0,closing=0,nearHeading=0;
    ObjectID nearID=INVALID_ID;
    const Coord3D *uv=unit->getPhysics()?unit->getPhysics()->getVelocity():nullptr;
    const Real unitSpeed=uv?Sqrt(uv->x*uv->x+uv->y*uv->y):0;
    const Real actual=(pos.x-start->x)*fy-(pos.y-start->y)*fx;
    const UnsignedInt oldUntil=traffic->trafficUntil;
    const bool light=!infantry && ai->getCurLocomotor();
    const Real maxSpeed=light?ai->getCurLocomotor()->getMaxSpeedForCondition(unit->getBodyModule()->getDamageState()):0;
    ObjectID leader=INVALID_ID;
    Real gap=250.0f, leaderSpeed=0;
    const Real originalSpeed=speed;
    for(const auto &agent:salvageRoadAgents)
    {
        Object *v=TheGameLogic->findObjectByID(agent.id);
        if(!v || v==unit || !v->isKindOf(KINDOF_VEHICLE) || v->isDestroyed() || v->isEffectivelyDead() ||
           v->isContained() || v->isDisabled() || v->getLayer()!=unit->getLayer() ||
           v->getControllingPlayer()!=unit->getControllingPlayer() || !v->getAI() ||
           v->getAI()->getCurrentStateID()!=AI_FOLLOW_PATH || !v->getPhysics())continue;
        const Real x=v->getPosition()->x-pos.x,y=v->getPosition()->y-pos.y;
        if(x*x+y*y<160.0f*160.0f)nearby=true;
        const Real behind=-(x*fx+y*fy),side=x*fy-y*fx;

        const Coord3D *vel=v->getPhysics()->getVelocity();
        const Real forward=vel->x*fx+vel->y*fy;
        const Real heading=Cos(v->getOrientation())*fx+Sin(v->getOrientation())*fy;
        if(sample && x*x+y*y<nearest)
        {
            nearest=x*x+y*y;nearID=v->getID();nearLong=-behind;nearSide=side;nearHeading=heading;
            nearSpeed=Sqrt(vel->x*vel->x+vel->y*vel->y);
            const Real distance=Sqrt(nearest);
            closing=distance>0.01f?-(x*(vel->x-(uv?uv->x:0))+y*(vel->y-(uv?uv->y:0)))/distance:0;
        }
        if(light && behind<0 && behind>=-250.0f && heading>0.5f &&
           v->getAI()->getCurLocomotor() &&
           maxSpeed>=1.25f*v->getAI()->getCurLocomotor()->getMaxSpeedForCondition(v->getBodyModule()->getDamageState()))
        {
            const Real radii=unit->getGeometryInfo().getBoundingCircleRadius()+v->getGeometryInfo().getBoundingCircleRadius();
            const Real hullGap=-behind-radii;
            if(fabs(side)<radii+12.0f && hullGap<gap)
            {leader=v->getID();gap=hullGap;leaderSpeed=(std::max)(0.0f,forward);}
        }
        // Check clearance relative to the road centre, not the displaced infantry.
        if(infantry && traffic->trafficOffset!=0)
        {
            const Real margin=unit->getGeometryInfo().getBoundingCircleRadius()+v->getGeometryInfo().getBoundingCircleRadius()+20.0f;
            if(fabs(side+actual)<margin+30.0f && fabs(behind)<margin)
            {hullConflict=true;clearanceVehicle=v->getID();}
        }
        if(fabs(side)>85.0f)continue;
        if(behind<0 && behind>=-250.0f && (forward< -0.05f || heading< -0.5f))
            opposing=(std::max)(opposing,(std::min)(1.0f,(250.0f+behind)/100.0f));
        if(!infantry || fabs(behind)>250.0f)continue;
        const Real relative=forward-(uv?uv->x*fx+uv->y*fy:0);
        const bool approaching=(behind>=0 && (relative>0.05f || heading>0.5f)) ||
            (behind<0 && (relative< -0.05f || heading< -0.5f));
        if(!approaching && fabs(behind)>65.0f)continue;
        const Real eta=fabs(behind)/(std::max)(0.05f,fabs(relative));
        const Real proximity=(std::min)(1.0f,(250.0f-fabs(behind))/100.0f);
        const Real urgency=(std::max)(0.0f,1.0f-eta/(5.0f*LOGICFRAMES_PER_SECOND));
        const Real weight=(std::max)(proximity,urgency);
        if(weight>best)best=weight;
        clearance=(std::max)(clearance,unit->getGeometryInfo().getBoundingCircleRadius()+v->getGeometryInfo().getBoundingCircleRadius()+10.0f);
    }
    // Assess a swept corridor, including moving objects outside the patrol roster.
    const char *reject="clear";
    unsigned decisionReason=0,decisionBlocker=0;
    struct TrafficDecisionCapture {
        bool enabled;
        unsigned id,frame;
        ObjectID &leader;
        unsigned &blocker,&reason;
        Real requested,&limited;
        ~TrafficDecisionCapture(){
            if(enabled)salvageTrafficRecordDecision(id,frame,(unsigned)leader,blocker,
                reason?reason:(limited<requested?(leader!=INVALID_ID?4u:5u):0u),requested,limited);
        }
    } decisionCapture={salvageTrafficRecorderEnabled(),(unsigned)unit->getID(),frame,
                       leader,decisionBlocker,decisionReason,originalSpeed,speed};
    // Sample the queued route, allowing short consecutive segments and gentle bends.
    auto routePoint=[&](Real distance,Real offset,Coord3D &out)->bool
    {
        Coord3D from=pos;
        from.x-=fy*actual;from.y+=fx*actual;
        for(Int j=index;j<index+64;++j)
        {
            const Coord3D *to=ai->friend_getGoalPathPosition(j);
            if(!to)return false;
            const Real x=to->x-from.x,y=to->y-from.y,d=Sqrt(x*x+y*y);
            if(d<1){from=*to;continue;}
            if((x*fx+y*fy)/d< -0.5f)return false;
            if(distance<=d){
                out.x=from.x+x*distance/d+y*offset/d;
                out.y=from.y+y*distance/d-x*offset/d;
                out.z=TheTerrainLogic->getGroundHeight(out.x,out.y);return true;
            }
            distance-=d;from=*to;
        }
        return false;
    };
    auto clearCorridor=[&](Real offset,Real ahead,ObjectID ignore)->bool
    {
        const Real radius=unit->getGeometryInfo().getBoundingCircleRadius();
        Coord3D prev=pos;
        PartitionFilterOnMap onMap;
        PartitionFilter *filters[]={&onMap,nullptr};
        SimpleObjectIterator *iter=ThePartitionManager->iterateObjectsInRange(&pos,650.0f,FROM_BOUNDINGSPHERE_2D,filters,ITER_FASTEST);
        MemoryPoolObjectHolder hold(iter);
        const Int steps=(std::max)(3,(Int)(ahead/15)+1);
        for(Int i=1;i<=steps;++i)
        {
            const Real d=ahead*i/steps;
            const Real blend=(std::min)(1.0f,(Real)i/steps*(ahead<1?1.0f:2.0f));
            Coord3D point;
            if(!routePoint(d,actual+(offset-actual)*blend,point)){reject="route_length_or_bend";decisionReason=3;decisionBlocker=0;return false;}
            if(TheTerrainLogic->isUnderwater(point.x,point.y)){reject="terrain";decisionReason=6;decisionBlocker=0;return false;}
            if(!ai->isValidLocomotorPosition(&point)){reject="terrain";decisionReason=7;decisionBlocker=0;return false;}
            if(!TheAI->pathfinder()->isGroundPathPassable(false,prev,unit->getLayer(),point,1)){reject="terrain";decisionReason=8;decisionBlocker=0;return false;}
            const Real time=d/(std::max)(0.5f,maxSpeed);
            for(Object *o=iter->first();o;o=iter->next())
            {
                if(o==unit || o->isDestroyed() || o->isEffectivelyDead() || o->isContained() || o->isAirborneTarget() ||
                   !(o->isKindOf(KINDOF_STRUCTURE)||o->isKindOf(KINDOF_VEHICLE)||o->isKindOf(KINDOF_INFANTRY)))continue;
                const Coord3D *v=o->getPhysics()?o->getPhysics()->getVelocity():nullptr;
                const Real margin=radius+o->getGeometryInfo().getBoundingCircleRadius()+10;
                // Test current and time-aligned predicted positions; never ignore the passing target.
                for(Int k=0;k<3;++k){
                    const Real t=k==0?0:time*(k==1?0.8f:1.2f);
                    const Real x=o->getPosition()->x+(v?v->x*t:0)-point.x;
                    const Real y=o->getPosition()->y+(v?v->y*t:0)-point.y;
                    if(x*x+y*y<margin*margin){
                        reject=o->getID()==ignore?"target_clearance":o->isKindOf(KINDOF_INFANTRY)?"infantry":o->isKindOf(KINDOF_VEHICLE)?"vehicle":"structure";
                        decisionReason=2;decisionBlocker=(unsigned)o->getID();return false;
                    }
                }
            }
            prev=point;
        }
        reject="clear";decisionReason=0;decisionBlocker=0;return true;
    };
    auto passLog=[&](const char *event){
        if(!sample && strcmp(event,"start") && strcmp(event,"completed"))return;
        AsciiString file=TheGlobalData->getPath_UserData();file.concat("salvage-overtake.tsv");
        if(FILE *log=fopen(file.str(),"a")){
            if(fseek(log,0,SEEK_END)==0 && ftell(log)==0)fprintf(log,"frame\tid\ttarget\tphase\tside\toffset\tevent\n");
            fprintf(log,"%u\t%u\t%u\t%d\t%d\t%.2f\t%s\n",frame,(UnsignedInt)unit->getID(),(UnsignedInt)traffic->passTarget,traffic->passPhase,traffic->passSide,(double)traffic->passOffset,event);fclose(log);
        }
    };
    if(light)
    {
        if(traffic->passPhase)
        {
            Object *target=TheGameLogic->findObjectByID(traffic->passTarget);
            if(!target || target->isDestroyed() || target->isEffectivelyDead() || target->isContained())traffic->passPhase=3;
            else
            {
                const Real x=target->getPosition()->x-pos.x,y=target->getPosition()->y-pos.y;
                const Real front=x*fx+y*fy;
                const Real radii=unit->getGeometryInfo().getBoundingCircleRadius()+target->getGeometryInfo().getBoundingCircleRadius();
                if(traffic->passPhase==1 && fabs(actual-traffic->passOffset)<8)traffic->passPhase=2;
                if(traffic->passPhase==2 && front< -radii-30)traffic->passPhase=3;
            }
            const Real offset=traffic->passPhase==3?0:traffic->passOffset;
            if(frame-traffic->passStart>12*LOGICFRAMES_PER_SECOND && traffic->passPhase!=3 &&
               clearCorridor(0,45,INVALID_ID)){traffic->passPhase=3;passLog("timeout_merge");}
            const Real activeOffset=traffic->passPhase==3?0:offset;
            Real advance=traffic->passPhase==1?0.0f:30.0f;
            bool safe=clearCorridor(activeOffset,advance,traffic->passTarget);
            if(!safe && traffic->passPhase==3){advance=0;safe=clearCorridor(0,advance,INVALID_ID);}
            if(safe)
            {
                Coord3D candidate=pos;
                routePoint(advance,activeOffset,candidate);
                candidate.z=TheTerrainLogic->getGroundHeight(candidate.x,candidate.y);
                goal=candidate;
                if(advance==0)speed=(std::min)(maxSpeed,0.8f);
                if(traffic->passPhase==3 && fabs(actual)<8){passLog("completed");traffic->passPhase=0;traffic->passTarget=INVALID_ID;traffic->retryAfter=frame+3*LOGICFRAMES_PER_SECOND;traffic->clearSince=0;traffic->trafficOffset=0;}
                else passLog("committed");
            }
            else {
                passLog(reject);
                if(clearCorridor(traffic->passOffset,15,traffic->passTarget)){
                    routePoint(15,traffic->passOffset,goal);speed=(std::min)(maxSpeed,0.8f);passLog("alternate_advance");
                }else if(frame-traffic->passStart>12*LOGICFRAMES_PER_SECOND && clearCorridor(0,0,INVALID_ID)){
                    traffic->passPhase=3;routePoint(0,0,goal);speed=(std::min)(maxSpeed,0.8f);passLog("lateral_merge");
                }else speed=0;
            }
            traffic->trafficWait=frame;
            return;
        }
        if(leader!=INVALID_ID && frame>=traffic->retryAfter && gap<100 && opposing==0)
        {
            Object *target=TheGameLogic->findObjectByID(leader);
            const Real offset=unit->getGeometryInfo().getBoundingCircleRadius()+target->getGeometryInfo().getBoundingCircleRadius()+15;
            bool reserved=false;
            for(const auto &other:salvageRoadAgents)
            {
                if(other.id==unit->getID() || !other.passPhase)continue;
                Object *o=TheGameLogic->findObjectByID(other.id);
                if(o && !o->isDestroyed() && !o->isEffectivelyDead() && salvageRoadDistance(pos,*o->getPosition())<300*300){reserved=true;break;}
            }
            Int side=0;
            if(!reserved){
                const Real relative=(std::max)(0.25f,maxSpeed-leaderSpeed);
                const Real distance=(std::max)(90.0f,(std::min)(300.0f,(gap+2*offset+30)*maxSpeed/relative));
                if(clearCorridor(offset,0,leader) && clearCorridor(offset,distance,leader))side=1;
                else if(clearCorridor(-offset,0,leader) && clearCorridor(-offset,distance,leader))side=-1;
            }
            if(side)
            {
                if(traffic->passTarget!=leader || traffic->passSide!=side || !traffic->clearSince){traffic->clearSince=frame;traffic->passTarget=leader;traffic->passSide=side;}
                else if(frame-traffic->clearSince>=LOGICFRAMES_PER_SECOND/2){
                    traffic->passPhase=1;traffic->passOffset=offset*side;traffic->passStart=frame;passLog("start");
                }
            }else{traffic->clearSince=0;passLog(reserved?"reserved":reject);}
        }else traffic->clearSince=0;
        if(leader!=INVALID_ID)traffic->trafficWait=frame;
    }
    // Follow the tank rather than force a pass into occupied space.
    if(leader!=INVALID_ID)
    {
        const Real targetGap=40.0f+unitSpeed*15.0f;
        const Real cap=gap<20?0.0f:(std::max)(0.0f,leaderSpeed+(gap-targetGap)/20.0f);
        speed=(std::min)(speed,cap);
        if(sample)
        {
            AsciiString file=TheGlobalData->getPath_UserData();file.concat("salvage-vehicle-follow.tsv");
            if(FILE *log=fopen(file.str(),"a"))
            {
                if(fseek(log,0,SEEK_END)==0 && ftell(log)==0)fprintf(log,"frame\thumvee\ttank\tgap\ttarget_gap\ttank_speed\tactual_speed\trequested_speed\tlimited_speed\n");
                fprintf(log,"%u\t%u\t%u\t%.2f\t%.2f\t%.3f\t%.3f\t%.3f\t%.3f\n",frame,(UnsignedInt)unit->getID(),(UnsignedInt)leader,(double)gap,(double)targetGap,(double)leaderSpeed,(double)unitSpeed,(double)originalSpeed,(double)speed);
                fclose(log);
            }
        }
    }
    const Real weight=(std::max)(best,opposing);
    if(infantry && hullConflict)traffic->passTarget=clearanceVehicle;
    if(infantry && !hullConflict && best<=0 && frame>=traffic->trafficUntil)traffic->passTarget=INVALID_ID;
    if(infantry?(best>0 || hullConflict || (nearby && traffic->trafficOffset!=0)):weight>0)
        traffic->trafficUntil=frame+(infantry?5:3)*LOGICFRAMES_PER_SECOND;
    // Infantry yield predictively only for a detected vehicle conflict.
    // Existing signed offset persists the selected side across simulation frames.
    Real desired=infantry?(best>0.0f?(std::max)(45.0f,clearance+20.0f):0.0f):30.0f*weight;
    if(frame<traffic->trafficUntil)desired=(std::max)(desired,fabs(traffic->trafficOffset));
    if(traffic->trafficOffset<0)desired=-desired;
    const Real step=(infantry?(desired==0.0f?0.5f:2.5f):0.7f)*(std::min)(3u,frame-traffic->trafficFrame);
    traffic->trafficFrame=frame;
    traffic->trafficOffset+=(std::max)(-step,(std::min)(step,desired-traffic->trafficOffset));
    auto logTraffic=[&](const char *result)
    {
        if(decisionCapture.enabled){
            if(!strcmp(result,"water"))decisionReason=6;
            else if(!strcmp(result,"invalid_position"))decisionReason=7;
            else if(!strcmp(result,"blocked_path"))decisionReason=8;
            if(decisionReason>=6)decisionBlocker=0;
        }
        if(!sample || (nearID==INVALID_ID && fabs(traffic->trafficOffset)<0.01f))return;
        AsciiString file=TheGlobalData->getPath_UserData();file.concat("salvage-traffic-predictive.tsv");
        if(FILE *log=fopen(file.str(),"a"))
        {
            if(fseek(log,0,SEEK_END)==0 && ftell(log)==0)fprintf(log,"frame\tid\tinfantry\tvehicle\tdistance\tlongitudinal\tlateral\tvehicle_speed\tunit_speed\tclosing_per_frame\tttc_seconds\theading\tweight\tdesired\toffset\tactual\thold_before\thold_until\tresult\n");
            fprintf(log,"%u\t%u\t%d\t%u\t%.2f\t%.2f\t%.2f\t%.3f\t%.3f\t%.3f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%u\t%u\t%s\n",
                frame,(UnsignedInt)unit->getID(),infantry?1:0,(UnsignedInt)nearID,(double)Sqrt(nearest),(double)nearLong,(double)nearSide,(double)nearSpeed,(double)unitSpeed,(double)closing,
                closing>0.01f?(double)(Sqrt(nearest)/closing/LOGICFRAMES_PER_SECOND):-1.0,(double)nearHeading,(double)weight,(double)desired,(double)traffic->trafficOffset,(double)actual,oldUntil,traffic->trafficUntil,result);
            fclose(log);
        }
    };
    if(fabs(traffic->trafficOffset)<0.01f){logTraffic("no_offset");return;}
    // Keep moving on the native path during a brief failed-shoulder retry interval.
    // Infantry reuse serialized vehicle-only pass fields for the blocked segment and position.
    const bool escape=infantry && best>0 && nearby && traffic->lastProgress && frame-traffic->lastProgress>=LOGICFRAMES_PER_SECOND;
    if(infantry && traffic->retryAfter)
    {
        const Real along=(pos.x-start->x)*fx+(pos.y-start->y)*fy;
        if(!escape && !hullConflict && frame<traffic->trafficUntil && traffic->passSide==index && along-traffic->passOffset<20.0f)
        {logTraffic("direct_retry");return;}
        traffic->retryAfter=0;
    }
    // Bias the forward target gently; never issue a new move or stop order.
    const Real shift=fabs(traffic->trafficOffset);
    const Real nx=fy,ny=-fx;
    // Prefer the committed shoulder; try the other side only before lateral displacement.
    for(Int side=0;side<(infantry?(escape?8:4):1);++side)
    {
        const Real preferredSign=traffic->trafficOffset<0?-1.0f:1.0f;
        const Real sign=preferredSign*((escape && side>=4)?-1.0f:1.0f);

        Coord3D candidate=goal;
        const Real shoulderShift=shift*(infantry?(1.0f-0.25f*(side%4)):1.0f);
        if(infantry)
        {
            const Real limit=escape?25.0f:8.0f;
            const Real lateral=actual+(std::max)(-limit,(std::min)(limit,shoulderShift*sign-actual));
            if(escape){candidate=pos;candidate.x+=fx*5.0f+nx*(lateral-actual);candidate.y+=fy*5.0f+ny*(lateral-actual);if(fabs(lateral-actual)<4.0f)continue;}
            else if(!routePoint(35.0f,lateral,candidate))continue;
        }
        else
        {
            const Real along=(pos.x-start->x)*fx+(pos.y-start->y)*fy;
            const Real ahead=(std::min)(len,along+(infantry?20.0f:45.0f));
            if(ahead<=along+2.0f){logTraffic("segment_end");continue;}

            candidate.x=start->x+fx*ahead+nx*shoulderShift*sign;
            candidate.y=start->y+fy*ahead+ny*shoulderShift*sign;
        }

        if(infantry && (candidate.x-pos.x)*fx+(candidate.y-pos.y)*fy<=2.0f)continue;
        if(TheTerrainLogic->isUnderwater(candidate.x,candidate.y)){logTraffic("water");continue;}
        candidate.z=TheTerrainLogic->getGroundHeight(candidate.x,candidate.y);
        auto *path=TheAI->pathfinder();
        if(!unit->getAI()->isValidLocomotorPosition(&candidate)){logTraffic("invalid_position");continue;}
        if(!path->isGroundPathPassable(false,pos,unit->getLayer(),candidate,1)){logTraffic("blocked_path");continue;}
        goal=candidate; if(!infantry || sign!=preferredSign)traffic->trafficOffset=shift*sign; logTraffic(escape?"deadlock_escape":(hullConflict?"clearance_hold":(side?"accepted_alternate":"accepted")));
        if(infantry && (TheGameLogic->getFrame()+static_cast<UnsignedInt>(unit->getID()))%30==0)
        {
            AsciiString file=TheGlobalData->getPath_UserData();file.concat("salvage-yield.tsv");
            if(FILE *log=fopen(file.str(),"a"))
            {
                fprintf(log,"%u\t%u\t%.1f\t%.1f\t%.1f\n",TheGameLogic->getFrame(),(UnsignedInt)unit->getID(),(double)shift,(double)candidate.x,(double)candidate.y);
                fclose(log);
            }
        }
        return;
    }
    if(infantry){traffic->retryAfter=1;traffic->passSide=index;traffic->passOffset=(pos.x-start->x)*fx+(pos.y-start->y)*fy;logTraffic("direct_fallback");}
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
		if(!following){agent.passPhase=0;agent.passTarget=INVALID_ID;agent.clearSince=0;}
        if(following && agent.trafficWait && frame-agent.trafficWait<=LOGICFRAMES_PER_SECOND){agent.lastProgress=frame;return true;}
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
		// Retry the same direction first. Reversing into following traffic worsens jams.
        if(stalled)
        {
            bool crowded=false;
            for(const auto &other:salvageRoadAgents)
            {
                if(other.id==agent.id)continue;
                Object *u=TheGameLogic->findObjectByID(other.id);
                if(u && !u->isEffectivelyDead() && !u->isDestroyed() && !u->isContained() &&
                    salvageRoadDistance(pos,*u->getPosition())<65.0f*65.0f){crowded=true;break;}
            }
            if(crowded && frame-agent.lastProgress<12*LOGICFRAMES_PER_SECOND)return true;
            if(frame-agent.lastProgress>=12*LOGICFRAMES_PER_SECOND)agent.direction=-agent.direction;
        }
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
        // TheSuperHackers @bugfix Copilot 11/12/2026 Enter and leave the hovercraft from the map edge instead of popping in on screen.
        Region3D extent;
        TheTerrainLogic->getExtent(&extent);
        for (Real x = start.x - 40.0f; x > extent.lo.x + 20.0f && TheTerrainLogic->isUnderwater(x, start.y); x -= 40.0f)
            start.x = x;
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
    // The hovercraft sails in from the map edge, so it needs a longer window than the bus and Chinook.
    if (frame > 70 * LOGICFRAMES_PER_SECOND || !operationSalvageCampaignPreview())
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
            if (frame > 36 * LOGICFRAMES_PER_SECOND)
                return;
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
        const UnsignedInt arriveLimit = (pier ? 40 : 9) * LOGICFRAMES_PER_SECOND;
        const UnsignedInt departLimit = (pier ? 65 : 16) * LOGICFRAMES_PER_SECOND;
        if (arriving && (distanceSquared(stop) <= 25.0f * 25.0f || frame >= arriveLimit))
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
            frame >= departLimit))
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
    salvageSoloHealthApplied=FALSE;salvageSoloRescuesUsed=0;
    salvageSoloExtraction=SalvageExtraction{};salvageSoloDestination={};
	// TheSuperHackers @bugfix Copilot 12/12/2026 Reset free rescue attempts for each new Salvage campaign.
	for(auto &rescue:salvageFreeRescue)rescue=SalvageFreeRescue{};
	if(salvageCampaign)
	{
		salvagePreviewPoints.clear();salvageRoadRoutes.clear();salvageRoadAgents.clear();
        for(auto &retry:salvageBuildRetryFrame)retry=0;
        salvageTrainNextFrame=60*LOGICFRAMES_PER_SECOND;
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

			// TheSuperHackers @bugfix Copilot 10/12/2026 The Salvage scheduler owns Iron Gorge's train timing.
			if(salvageNetwork && operationSalvageOpeningEnabled() &&
			   TheGlobalData->m_mapName.endsWithNoCase("Maps\\MD_CHI05\\MD_CHI05.map") &&
			   thingTemplate->getName().compareNoCase("TrainEngine")==0)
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

static void operationSalvageSoloTick()
{
    if(!salvageSoloHealthApplied && operationSalvageSolo())
    {
        for(Object *hero=TheGameLogic->getFirstObject();hero;hero=hero->getNextObject())
            if(hero->isKindOf(KINDOF_HERO) && operationSalvageParticipant(hero->getControllingPlayer()))
            {
                BodyModuleInterface *body=hero->getBodyModule();
                if(body)body->setMaxHealth(body->getMaxHealth()*2.0f,PRESERVE_RATIO);
            }
        salvageSoloHealthApplied=TRUE;
    }
    if(!operationSalvageOpeningEnabled())return;
    for(auto &rescue:salvageFreeRescue)
    {
        Object *failed=TheGameLogic->findObjectByID(rescue.failedTarget);
        if(!failed || !operationSalvageHeroDowned(failed))rescue.failedTarget=INVALID_ID;
    }
    // TheSuperHackers @performance Copilot 11/12/2026 Find rescue candidates in one world scan.
    Object *targets[MAX_PLAYER_COUNT]={};
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
    {
        if(!operationSalvageHeroDowned(o) || o->isDestroyed() || o->isEffectivelyDead())continue;
        const Int index=salvageFreeRescueIndex(o->getControllingPlayer());
        if(index<0 || salvageFreeRescue[index].extraction.aircraft!=INVALID_ID ||
           salvageFreeRescue[index].failedTarget==o->getID() ||
           (targets[index] && targets[index]->getID()<=o->getID()) || salvageExtractionReserved(o))continue;
        const bool free=salvageFreeRescueAvailableAt(TheGameLogic->getFrame()) && salvageFreeRescue[index].used<2;
        if(!free && (!operationSalvageSolo() || o->getControllingPlayer()->getMoney()->countMoney()<5000))continue;
        targets[index]=o;
    }
    for(Int index=0;index<MAX_PLAYER_COUNT;++index)
    {
    auto &rescue=salvageFreeRescue[index];
    if(rescue.extraction.aircraft!=INVALID_ID)continue;
    Object *target=targets[index];
    if(!target)continue;
    // TheSuperHackers @feature Copilot 11/12/2026 Keep the free rescues before charging for solo flights.
    const bool free=salvageFreeRescueAvailableAt(TheGameLogic->getFrame()) && rescue.used<2;
    if(target->isContained())
    {
        Object *container=target->getContainedBy();
        Coord3D exit;
        if(!container || !container->getContain() ||
           !salvagePreviewFindSpot(*container->getPosition(),target->getTemplate(),target->getControllingPlayer(),exit))
        {
            DEBUG_LOG(("Salvage solo rescue unavailable: no safe exit for the downed hero\n"));
            consumeSalvageFreeRescue(rescue, free, target);
            continue;
        }
        container->getContain()->removeFromContain(target,TRUE);
        target->setLayer(LAYER_GROUND);
        target->setPosition(&exit);
    }
    Coord3D destination;
    const ThingTemplate *templ=TheThingFactory->findTemplate(AsciiString("AirF_AmericaVehicleChinook"));
    if(!templ || !operationSalvageRescueDestination(target->getControllingPlayer(),destination))
    {
        DEBUG_LOG(("Salvage solo rescue unavailable: missing aircraft template or starting point\n"));
        consumeSalvageFreeRescue(rescue, free, target);
        continue;
    }
    Object *air=TheThingFactory->newObject(templ,target->getControllingPlayer()->getDefaultTeam());
    if(!air || !air->getAI())
    {
        DEBUG_LOG(("Salvage solo rescue unavailable: aircraft creation or AI failed\n"));
        if(air)TheGameLogic->destroyObject(air);
        consumeSalvageFreeRescue(rescue, free, target);
        continue;
    }
    Coord3D pos=destination;pos.z=TheTerrainLogic->getGroundHeight(pos.x,pos.y)+80.0f;
    air->setPosition(&pos);
    AsciiString name;name.format("salvage_rescue_%u",(unsigned)air->getID());air->setName(name);
    BodyModuleInterface *body=air->getBodyModule();
    if(body)body->setMaxHealth(body->getMaxHealth()*2.0f,FULLY_HEAL);
    rescue.destination=destination;
    rescue.extraction.aircraft=air->getID();rescue.extraction.target=target->getID();
    rescue.extraction.deadline=TheGameLogic->getFrame()+90*LOGICFRAMES_PER_SECOND;
    rescue.extraction.phase=0;rescue.extraction.pickup=*target->getPosition();
    if(free)++rescue.used;
    else target->getControllingPlayer()->getMoney()->withdraw(5000,FALSE);
    target->clearDisabled(DISABLED_PARALYZED);
    air->getAI()->aiMoveToPosition(target->getPosition(),CMD_FROM_SCRIPT);
    }
}

extern void operationSalvageExtractionRope(Object *,const Coord3D &);
static void operationSalvageExtractionTick()
{
    if(!operationSalvageOpeningEnabled())return;
    const UnsignedInt now=TheGameLogic->getFrame();
    for(Int index=0;index<3+MAX_PLAYER_COUNT;++index)
    {
        const bool freeRescue=index>=3;
        auto &m=freeRescue?salvageFreeRescue[index-3].extraction:salvageExtraction[index];
        const Coord3D *freeDestination=freeRescue?&salvageFreeRescue[index-3].destination:nullptr;
        if(m.aircraft==INVALID_ID)continue;
        Object *air=TheGameLogic->findObjectByID(m.aircraft),*down=TheGameLogic->findObjectByID(m.target),*base=TheGameLogic->findObjectByID(m.base);
        auto finish=[&](bool rescue)
        {
            if(down && operationSalvageHeroDowned(down))
            {
                Coord3D pos=*down->getPosition();
                if(rescue)
                {
                    Coord3D desired=freeRescue?*freeDestination:*base->getPosition();
                    if(base)desired.x+=base->getGeometryInfo().getBoundingCircleRadius()+22;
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
            if(!rescue && freeRescue && down && operationSalvageSolo() && operationSalvageHeroDowned(down))
                salvageFreeRescue[index-3].failedTarget=down->getID();
            if(air && !air->isEffectivelyDead() && !air->isDestroyed())TheGameLogic->destroyObject(air);
            const UnsignedInt ready=m.ready;m=SalvageExtraction{};m.ready=ready;
        };
        if(!air || air->isEffectivelyDead() || air->isDestroyed() || !down || !operationSalvageHeroDowned(down) ||
           (!freeRescue && (!base || base->isEffectivelyDead() || base->isDestroyed() ||
           (base->getControllingPlayer()!=air->getControllingPlayer() && air->getControllingPlayer()->getRelationship(base->getTeam())!=ALLIES))))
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
            if(now>=m.deadline){m.phase=2;m.deadline=now+90*LOGICFRAMES_PER_SECOND;air->clearDisabled(DISABLED_HELD);ai->aiMoveToPosition(freeRescue?freeDestination:base->getPosition(),CMD_FROM_SCRIPT);}
        }
        else
        {
            Coord3D pos=ap;pos.z-=8.0f;down->setPosition(&pos);
            const Coord3D &destination=freeRescue?*freeDestination:*base->getPosition();
            if(salvageRoadDistance(ap,destination)<=50.0f*50.0f){finish(true);continue;}
            if(now>=m.deadline){finish(false);continue;}
            if(now%30==0 && !ai->isMoving())ai->aiMoveToPosition(&destination,CMD_FROM_SCRIPT);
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
	if(!operationSalvageCampaignPreview())return;
    if(salvageTelemetryEnabled()){
        char p[192],s[192],r[96],json[768];
        salvageTelemetryEscape(plan,p,sizeof(p));salvageTelemetryEscape(site,s,sizeof(s));salvageTelemetryEscape(result,r,sizeof(r));
        snprintf(json,sizeof(json),"{\"plan\":\"%s\",\"site\":\"%s\",\"result\":\"%s\",\"can_make\":%d,"
            "\"terrain\":%d,\"flatness\":%d,\"overlap\":%d,\"path\":%d,\"shroud\":%d,\"supplies\":%d,\"other\":%d,\"build_failed\":%d}",
            p,s,r,canMake,rejected?rejected[1]:0,rejected?rejected[2]:0,rejected?rejected[3]:0,
            rejected?rejected[4]:0,rejected?rejected[5]:0,rejected?rejected[6]:0,rejected?rejected[7]:0,failedBuild);
        salvageTelemetryEmit("construction",TheGameLogic->getFrame(),json);
    }
    if(!std::getenv("GENERALS_SALVAGE_OBSERVE_AI"))return;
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
    if(plan->isKindOf(KINDOF_FS_WARFACTORY))
    {
        const Real radius=plan->getTemplateGeometryInfo().getBoundingCircleRadius();
        Int clearDirections=0;
        for(Int direction=0;direction<8;++direction)
        {
            const Real heading=angle+(Real)direction*3.141592653589793f/4.0f;
            Coord3D exit=pos;
            exit.x+=(Real)Cos(heading)*(radius+150.0f);
            exit.y+=(Real)Sin(heading)*(radius+150.0f);
            if(exit.x<extent.lo.x+30||exit.y<extent.lo.y+30||
               exit.x>extent.hi.x-30||exit.y>extent.hi.y-30||
               TheTerrainLogic->isUnderwater(exit.x,exit.y))continue;
            exit.z=TheTerrainLogic->getGroundHeight(exit.x,exit.y);
            Int cellX=REAL_TO_INT(exit.x/PATHFIND_CELL_SIZE);
            Int cellY=REAL_TO_INT(exit.y/PATHFIND_CELL_SIZE);
            PathfindCell *cell=TheAI->pathfinder()->getCell(LAYER_GROUND,cellX,cellY);
            if(!cell || cell->getType()==PathfindCell::CELL_CLIFF ||
               cell->getType()==PathfindCell::CELL_WATER ||
               cell->getType()==PathfindCell::CELL_IMPASSABLE ||
               fabs(exit.z-pos.z)>100.0f)continue;
            if(dozer->getAI() &&
               TheAI->pathfinder()->clientSafeQuickDoesPathExist(
                   dozer->getAI()->getLocomotorSet(),&pos,&exit))
                ++clearDirections;
        }
        if(clearDirections<2)return false;
    }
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
// Keep produced vehicles from being assigned a cliff, water or enclosed
// natural rally point. This runs after the native building exists, so module
// exit data and the real footprint are authoritative.
static bool salvageFactoryExitReady(Object *factory,Object *builder)
{
    if(!factory || !builder || !factory->isKindOf(KINDOF_FS_WARFACTORY))
        return true;
    ExitInterface *exit=factory->getObjectExitInterface();
    if(!exit)return true;
    Coord3D origin;
    if(!exit->getExitPosition(origin))origin=*factory->getPosition();
    origin.z=TheTerrainLogic?TheTerrainLogic->getGroundHeight(origin.x,origin.y):0.0f;
    Coord3D natural;
    if(!exit->getNaturalRallyPoint(natural,TRUE))
        natural=*factory->getPosition();
    natural.z=TheTerrainLogic?TheTerrainLogic->getGroundHeight(natural.x,natural.y):0.0f;
    Int originCellX=REAL_TO_INT(origin.x/PATHFIND_CELL_SIZE);
    Int originCellY=REAL_TO_INT(origin.y/PATHFIND_CELL_SIZE);
    PathfindCell *originCell=TheAI->pathfinder()->getCell(LAYER_GROUND,originCellX,originCellY);
    if(!originCell || originCell->getType()==PathfindCell::CELL_CLIFF ||
       originCell->getType()==PathfindCell::CELL_WATER ||
       originCell->getType()==PathfindCell::CELL_IMPASSABLE ||
       TheTerrainLogic->isUnderwater(origin.x,origin.y))
        return false;
    auto clear=[&](const Coord3D &point)
    {
        if(TheTerrainLogic->isUnderwater(point.x,point.y))return false;
        Int cellX=REAL_TO_INT(point.x/PATHFIND_CELL_SIZE);
        Int cellY=REAL_TO_INT(point.y/PATHFIND_CELL_SIZE);
        PathfindCell *cell=TheAI->pathfinder()->getCell(LAYER_GROUND,cellX,cellY);
        if(!cell || cell->getType()==PathfindCell::CELL_CLIFF ||
           cell->getType()==PathfindCell::CELL_WATER ||
           cell->getType()==PathfindCell::CELL_IMPASSABLE)return false;
        return builder->getAI() &&
            TheAI->pathfinder()->clientSafeQuickDoesPathExist(
                builder->getAI()->getLocomotorSet(),&origin,&point);
    };
    if(clear(natural)){exit->setRallyPoint(&natural);return true;}
    const Real radius=factory->getGeometryInfo().getBoundingCircleRadius()+120.0f;
    for(Real distance=radius;distance<=radius+240.0f;distance+=60.0f)
        for(Int direction=0;direction<8;++direction)
        {
            const Real heading=factory->getOrientation()+direction*3.141592653589793f/4.0f;
            Coord3D point=*factory->getPosition();
            point.x+=(Real)Cos(heading)*distance;
            point.y+=(Real)Sin(heading)*distance;
            point.z=TheTerrainLogic?TheTerrainLogic->getGroundHeight(point.x,point.y):0.0f;
            if(clear(point)){exit->setRallyPoint(&point);return true;}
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
        if(built->isKindOf(KINDOF_FS_WARFACTORY) && !salvageFactoryExitReady(built,builder))
        {
            salvageExpansionTrace(working,site,"unsafe_factory_exit");
            TheGameLogic->destroyObject(built);
            site.foundation=INVALID_ID;
            site.targetChosen=FALSE;
            site.deadline=frame+70*LOGICFRAMES_PER_SECOND;
            return;
        }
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
    const char *infantryTypes[3]={army.infantry,army.rocket,army.guard};
    const char *vehicleTypes[5]={army.tank,army.light,army.extraVehicle,army.advancedVehicle,army.rareVehicle};
    const Int infantryWeights[3]={4,2,1},vehicleWeights[5]={3,3,2,1,1};
    Int infantryCounts[3]={},vehicleCounts[5]={};
    for(Object *unit=TheGameLogic->getFirstObject();unit;unit=unit->getNextObject())
        if(salvageExpansionObjectAlive(unit,owner))
        {
            for(Int i=0;i<3;++i)
                if(salvageArmyUnitMatches(unit,infantryTypes[i])){++infantryCounts[i];break;}
            for(Int i=0;i<5;++i)
                if(salvageArmyUnitMatches(unit,vehicleTypes[i])){++vehicleCounts[i];break;}
            ProductionUpdateInterface *production=unit->getProductionUpdateInterface();
            if(production)
                for(const ProductionEntry *entry=production->firstProduction();entry;entry=production->nextProduction(entry))
                {
                    if(entry->getProductionType()!=PRODUCTION_UNIT || !entry->getProductionObject())continue;
                    const ThingTemplate *queued=entry->getProductionObject();
                    for(Int i=0;i<3;++i)
                        if(infantryTypes[i] && queued->isEquivalentTo(TheThingFactory->findTemplate(infantryTypes[i])))
                        {infantryCounts[i]+=entry->getProductionQuantityRemaining();break;}
                    for(Int i=0;i<5;++i)
                        if(vehicleTypes[i] && queued->isEquivalentTo(TheThingFactory->findTemplate(vehicleTypes[i])))
                        {vehicleCounts[i]+=entry->getProductionQuantityRemaining();break;}
                }
        }
    for(Object *factory=TheGameLogic->getFirstObject();factory;factory=factory->getNextObject())
    {
        if(!salvageExpansionObjectAlive(factory,owner) || factory->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))continue;
        const AsciiString &type=factory->getTemplate()->getName();
        const bool barracks=type.compareNoCase(army.barracks)==0;
        const bool warFactory=type.compareNoCase(army.factory)==0;
        if(type.compareNoCase(army.supply)==0)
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
        if(!barracks && !warFactory)continue;
        ProductionUpdateInterface *production=factory->getProductionUpdateInterface();
        if(!production || production->getProductionCount()!=0 || factory->isDisabled())continue;
        bool surveyed=false;
        for(const auto &search:salvageExpansionSearches)if(search.stage==5){surveyed=true;break;}
        const Int reserve=3500*active+salvageEconomyReserve+(surveyed?3500:0);
        const char *const *choices=barracks?infantryTypes:vehicleTypes;
        const Int *weights=barracks?infantryWeights:vehicleWeights;
        Int *counts=barracks?infantryCounts:vehicleCounts;
        const Int n=barracks?3:5;
        bool tried[5]={};
        const char *plan=nullptr;
        // TheSuperHackers @feature Copilot 13/12/2026 Balance native faction roles, including rarer Paladins, without bypassing production prerequisites.
        for(Int attempt=0;attempt<n;++attempt)
        {
            Int best=-1;
            for(Int i=0;i<n;++i)
            {
                if(tried[i] || !choices[i])continue;
                // Avengers provide anti-air support and cannot replace ground attackers.
                if(warFactory && i==2 && !strcmp(choices[i],"AmericaTankAvenger") && counts[i]>=2)continue;
                bool duplicate=false;
                for(Int j=0;j<i;++j)
                    if(choices[j] && !strcmp(choices[i],choices[j])){duplicate=true;break;}
                if(duplicate)continue;
                if(best<0 || counts[i]*weights[best]<counts[best]*weights[i])best=i;
            }
            if(best<0)break;
            tried[best]=true;
            const ThingTemplate *unitPlan=TheThingFactory->findTemplate(choices[best]);
            if(!unitPlan || owner->getMoney()->countMoney()<(UnsignedInt)(reserve+unitPlan->calcCostToBuild(owner)) ||
               !operationSalvageQueueUnit(factory,choices[best]))continue;
            plan=choices[best];
            ++counts[best];
            break;
        }
        if(!plan)continue;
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
// TheSuperHackers @feature Copilot 11/12/2026 Let armed garrisoned heroes retaliate against attackers.
static void operationSalvageGarrisonDefenseTick()
{
    if(!operationSalvageOpeningEnabled() || TheGameLogic->getFrame()%15)return;
    for(Object *hero=TheGameLogic->getFirstObject();hero;hero=hero->getNextObject())
    {
        const bool burton=hero->getName().startsWithNoCase("salvage_hero_burton");
        const bool kell=hero->getName().startsWithNoCase("salvage_hero_kell");
        if((!burton && !kell) ||
           !operationSalvageParticipant(hero->getControllingPlayer()) || (hero->isDisabled() && !(hero->isDisabledByType(DISABLED_HELD) && hero->getDisabledFlags().count()==1)) ||
           hero->isEffectivelyDead() || hero->isDestroyed())continue;
        Object *building=hero->getContainedBy();
        if(!building || !(building->isKindOf(KINDOF_STRUCTURE) || building->isKindOf(KINDOF_VEHICLE)) ||
           !building->getContain() || !building->getContain()->isPassengerAllowedToFire(hero->getID()) || !hero->getAI())continue;
        Weapon *rifle=hero->getWeaponInWeaponSlot(PRIMARY_WEAPON);
        if(!rifle)continue;
        if(burton && building->isKindOf(KINDOF_STRUCTURE) && hero->getCurrentWeapon()!=rifle)
        {
            hero->releaseWeaponLock(LOCKED_PERMANENTLY);
            hero->setWeaponLock(PRIMARY_WEAPON,LOCKED_TEMPORARILY);
        }
        AIUpdateInterface *ai=hero->getAI();
        Object *current=ai->getCurrentVictim();
        // TheSuperHackers @bugfix Copilot 13/12/2026 Keep explicit orders and let Kell defend against infantry while his automatic driver snipe reloads.
        if(kell && building->isKindOf(KINDOF_STRUCTURE) && ai->isAttacking() &&
           ai->getLastCommandSource()==CMD_FROM_PLAYER)continue;
        Weapon *currentWeapon=hero->getCurrentWeapon();
        const bool seekInfantry=kell && building->isKindOf(KINDOF_STRUCTURE) &&
            current && !current->isEffectivelyDead() && !current->isDestroyed() &&
            current->isKindOf(KINDOF_VEHICLE) && ai->isAttacking() &&
            ai->getCurrentStateID()==AI_ATTACK_OBJECT && ai->getLastCommandSource()==CMD_FROM_AI &&
            !hero->isCurWeaponLocked() &&
            !operationSalvageAmmoActive(hero,15) &&
            currentWeapon && currentWeapon->getDamageType()==DAMAGE_KILLPILOT &&
            currentWeapon->getStatus()==RELOADING_CLIP && rifle->getStatus()==READY_TO_FIRE;
        if(current && ai->isAttacking() && !current->isEffectivelyDead() &&
           hero->getAbleToAttackSpecificObject(ATTACK_NEW_TARGET,current,CMD_FROM_AI)==ATTACKRESULT_POSSIBLE && !seekInfantry)continue;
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
            const Object *victim=enemy->getAI()?enemy->getAI()->getCurrentVictim():nullptr;
            bool attacking=enemy->getAI() && (victim==building || victim==hero) && enemy->getAI()->isAttacking();
            if(!attacking && !(burton && building->isKindOf(KINDOF_STRUCTURE)))continue;
            if(seekInfantry)
            {
                if(!enemy->isKindOf(KINDOF_INFANTRY) || !TheAI || !TheAI->pathfinder())continue;
                Coord3D origin=*hero->getPosition(),bestOrigin;
                if(building->getContain()->calcBestGarrisonPosition(&bestOrigin,enemy->getPosition()))
                {
                    const Coord3D *target=enemy->getPosition();
                    const Real dx=origin.x-target->x,dy=origin.y-target->y,dz=origin.z-target->z;
                    const Real bx=bestOrigin.x-target->x,by=bestOrigin.y-target->y,bz=bestOrigin.z-target->z;
                    if(bx*bx+by*by+bz*bz<dx*dx+dy*dy+dz*dz)origin=bestOrigin;
                }
                if(!rifle->isSourceObjectWithGoalPositionWithinAttackRange(hero,&origin,enemy,enemy->getPosition()) ||
                   TheAI->pathfinder()->isAttackViewBlockedByObstacle(hero,origin,enemy,*enemy->getPosition()))continue;
            }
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

// Read-only diagnostic snapshot; no simulation state or random calls.
static void salvagePatrolStatusTick()
{
    if(!operationSalvageOpeningEnabled() || !operationSalvageHardPreview())return;
    const UnsignedInt frame=TheGameLogic->getFrame();
    if(frame%(5*LOGICFRAMES_PER_SECOND))return;
    AsciiString path=TheGlobalData->getPath_UserData();path.concat("salvage-patrol-status.tsv");
    FILE *out=fopen(path.str(),"w");
    // TheSuperHackers @feature Copilot 12/12/2026 Keep live diagnostics independent of the legacy snapshot file.
    const bool live=salvageTelemetryEnabled();
    if(!out && !live)return;
    if(out)fprintf(out,"frame\tmap\tid\troute\ttype\tx\ty\tstate\tstalled_seconds\tnearby_patrols\n");
    for(const auto &agent:salvageRoadAgents)
    {
        Object *u=TheGameLogic->findObjectByID(agent.id);
        if(!u || u->isDestroyed() || u->isEffectivelyDead() || u->isContained() ||
           !u->getControllingPlayer() || u->getControllingPlayer()->getPlayerType()!=PLAYER_COMPUTER)continue;
        const AIUpdateInterface *ai=u->getAI();
        Int nearby=0;
        for(const auto &other:salvageRoadAgents)
        {
            if(other.id==agent.id)continue;
            Object *v=TheGameLogic->findObjectByID(other.id);
            if(v && !v->isDestroyed() && !v->isEffectivelyDead() && !v->isContained() &&
               salvageRoadDistance(*u->getPosition(),*v->getPosition())<65.0f*65.0f)++nearby;
        }
        const bool following=ai && ai->getCurrentStateID()==AI_FOLLOW_PATH;
        const char *state=u->isDisabled()?"disabled":!ai?"no_ai":ai->isAttacking()&&ai->getCurrentVictim()?"combat":following?"patrol":ai->isIdle()?"idle":"other";
        const double stalled=following && agent.lastProgress && frame>=agent.lastProgress?(double)(frame-agent.lastProgress)/LOGICFRAMES_PER_SECOND:0.0;
        if(out)fprintf(out,"%u\t%s\t%u\t%d\t%s\t%.1f\t%.1f\t%s\t%.1f\t%d\n",frame,
            TheGlobalData->m_mapName.str(),(unsigned)agent.id,agent.route,u->getTemplate()->getName().str(),
            (double)u->getPosition()->x,(double)u->getPosition()->y,state,stalled,nearby);
        if(live){
            char type[256],json[600];
            salvageTelemetryEscape(u->getTemplate()->getName().str(),type,sizeof(type));
            snprintf(json,sizeof(json),"{\"id\":%u,\"route\":%d,\"type\":\"%s\",\"x\":%.1f,\"y\":%.1f,"
                "\"state\":\"%s\",\"stalled_seconds\":%.1f,\"nearby_patrols\":%d}",
                (unsigned)agent.id,agent.route,type,(double)u->getPosition()->x,(double)u->getPosition()->y,state,stalled,nearby);
            salvageTelemetryEmit("patrol",frame,json);
        }
    }
    if(out)fclose(out);
}

static void operationSalvageBaseResponseTick()
{
    if(!operationSalvageOpeningEnabled() || TheGameLogic->getFrame()%(2*LOGICFRAMES_PER_SECOND))return;
    const UnsignedInt now=TheGameLogic->getFrame();
    const Real radius2=1500.0f*1500.0f;
    const Real patrolRadius2=2000.0f*2000.0f;
    std::vector<Object *> alerts;
    for(Object *base=TheGameLogic->getFirstObject();base;base=base->getNextObject())
    {
        const Player *owner=base->getControllingPlayer();
        if(!owner || owner->getPlayerType()!=PLAYER_COMPUTER || !(base->isKindOf(KINDOF_STRUCTURE) || salvageRoadAgentAssigned(base->getID())) ||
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
        const bool patrol=salvageRoadAgentAssigned(unit->getID());
        Real nearest=patrol?patrolRadius2:radius2;
        for(Object *base:alerts)
        {
            if(owner!=base->getControllingPlayer() || unit==base ||
                (!patrol && !base->isKindOf(KINDOF_STRUCTURE)))continue;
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
        const Real offset=r.base->getGeometryInfo().getBoundingCircleRadius()+
            55.0f+20.0f*((UnsignedInt)r.unit->getID()%4);
        if(len>offset){pos.x+=dx*offset/len;pos.y+=dy*offset/len;}
        pos.z=TheTerrainLogic->getGroundHeight(pos.x,pos.y);
        if(len<offset || !TheAI->pathfinder()->clientSafeQuickDoesPathExist(ai->getLocomotorSet(),r.unit->getPosition(),&pos))continue;
        ai->aiAttackMoveToPosition(&pos,NO_MAX_SHOTS_LIMIT,CMD_FROM_SCRIPT);
        ++called;
        if(salvageRoadAgentAssigned(r.unit->getID()))
            salvageTravelTrace(r.unit,"road_attack_response",pos,0);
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
			type.compareNoCase(army.guard) && type.compareNoCase(army.tank) &&
			!salvageArmyUnitMatches(unit,army.light) && !salvageArmyUnitMatches(unit,army.extraVehicle) &&
			!salvageArmyUnitMatches(unit,army.advancedVehicle) && !salvageArmyUnitMatches(unit,army.rareVehicle))continue;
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
			Real congestion=0;
            for(const auto &other:salvageRoadAgents)
            {
                Object *u=TheGameLogic->findObjectByID(other.id);
                if(u && !u->isEffectivelyDead() && !u->isDestroyed() && !u->isContained() &&
                    salvageRoadDistance(points[closest],*u->getPosition())<100.0f*100.0f)congestion+=250.0f;
            }
            const Real score=(Real)Sqrt(nearest)+350.0f*assigned[route]+forwardPenalty+congestion;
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
    operationSalvageSoloTick();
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
    salvagePatrolStatusTick();
    operationSalvageGarrisonAlertTick();
    operationSalvageLotusAutoAttackTick();
    operationSalvageGarrisonDefenseTick();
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
    // TheSuperHackers @feature Copilot 10/12/2026 Dispatch rescues for heroes downed during this frame.
    operationSalvageSoloTick();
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
        if (participant && !survivingHero && !operationSalvageFreeRevivePending())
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





    // Sample after this logic frame so decisions and observed state share its frame number.
    salvageTrafficSample();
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
    // TheSuperHackers @feature Copilot 10/12/2026 Persist solo rescue state in Salvage checkpoints.
    const XferVersion currentVersion = salvageCheckpoint ? 27 : checkpoint ? 12 : ordinaryVersion;
    if (xfer->getXferMode() == XFER_LOAD)
    {
        checkpointUpdateOrder.clear();
        checkpointUpdateOrderPending = false;
    }
    XferVersion version = currentVersion;
	xfer->xferVersion( &version, currentVersion );
    // Version 23 was published both with and without a train timer.
    if(version==23 && xfer->getXferMode()==XFER_LOAD)
        throw SC_INVALID_DATA;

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
        xferSalvageScenarioState(xfer,version>=14,version>=15,version>=16,version>=17,version>=18,version>=19,version>=20,version>=21,version>=22,version>=23,version>=24,version>=25,version>=26,version>=27);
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

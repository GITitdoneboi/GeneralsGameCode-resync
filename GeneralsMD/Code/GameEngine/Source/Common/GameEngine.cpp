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

// GameEngine.cpp /////////////////////////////////////////////////////////////////////////////////
// Implementation of the Game Engine singleton
// Author: Michael S. Booth, April 2001

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
extern bool privateFinalizeLiveCommandJournal(UnsignedInt target);
extern bool privateStartPeriodicJournal(int slot,UnsignedInt frame);
extern bool privateFinalizePeriodicJournal(int slot,UnsignedInt target);
extern void privateDiscardPeriodicJournal(int slot);

#include "Common/ActionManager.h"
#include "Common/AudioAffect.h"
#include "Common/BuildAssistant.h"
#include "GameLogic/Module/ProductionUpdate.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/ContainModule.h"
#include "GameLogic/Module/OpenContain.h"
#include "GameLogic/Module/SpecialPowerModule.h"
#include "GameLogic/Module/SpecialAbilityUpdate.h"
#include "GameLogic/Module/BodyModule.h"
#include "GameLogic/Module/PhysicsUpdate.h"
#include "GameLogic/Module/StickyBombUpdate.h"
#include "GameLogic/PartitionManager.h"
#include <cmath>
#include "Common/CRCDebug.h"
#include "Common/FramePacer.h"
#include "Common/Radar.h"
#include "Common/PlayerTemplate.h"
#include "Common/Team.h"
#include "Common/PlayerList.h"
#include "Common/Player.h"
#include "Common/GameAudio.h"
#include "Common/AudioEventInfo.h"
#include "Common/AudioEventRTS.h"
#include "Common/AudioHandleSpecialValues.h"
#include "GameClient/WindowLayout.h"
#include "Common/GameEngine.h"
#include "Common/SalvageTelemetry.h"
#include "Common/SalvageTrafficRecorder.h"
#include "Common/INI.h"
#include "Common/INIException.h"
#include "Common/MessageStream.h"
#include "Common/ThingFactory.h"
#include "Common/file.h"
#include "Common/FileSystem.h"
#include "Common/ArchiveFileSystem.h"
#include "Common/LocalFileSystem.h"
#include "Common/GlobalData.h"
#include "Common/PerfTimer.h"
#include "Common/RandomValue.h"
#include "Common/crc.h"
#include <winsock.h>
#include <bcrypt.h>
#include "PrivateLanIncidentTransfer.h"
#include "GameNetwork/PrivateLanAddress.h"
#include "GameClient/GadgetCheckBox.h"
#include "GameClient/ControlBar.h"
#include "PrivateLanProgress.h"
#include "PrivateLanDecisionTheme.h"
#include "Common/NameKeyGenerator.h"
#include "Common/ModuleFactory.h"
#include "Common/Debug.h"
#include "Common/GameState.h"
#include "Common/GameStateMap.h"
#include "Common/Science.h"
#include "Common/FunctionLexicon.h"
#include "Common/CommandLine.h"
#include "Common/DamageFX.h"
#include "Common/MultiplayerSettings.h"
#include "Common/Recorder.h"
#include "Common/SpecialPower.h"
#include "Common/TerrainTypes.h"
#include "Common/Upgrade.h"
#include "Common/OptionPreferences.h"
#include "Common/Xfer.h"
#include "Common/XferCRC.h"
#include "Common/GameLOD.h"
#include "Common/Registry.h"
#include "Common/GameCommon.h"	// FOR THE ALLOW_DEBUG_CHEATS_IN_RELEASE #define

#include "GameLogic/Armor.h"
#include "GameLogic/AI.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/CaveSystem.h"
#include "GameLogic/CrateSystem.h"
#include "GameLogic/Damage.h"
#include "GameLogic/ExperienceTracker.h"
#include "Common/ThingTemplate.h"
#include "GameLogic/VictoryConditions.h"
#include "GameLogic/ObjectCreationList.h"
#include "GameLogic/Weapon.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Locomotor.h"
#include "GameLogic/RankInfo.h"
#include "GameLogic/ScriptEngine.h"
#include "GameLogic/SidesList.h"

#include "GameClient/ClientInstance.h"
#include "GameClient/FXList.h"
#include "GameClient/GameClient.h"
#include "GameClient/View.h"
#include "GameClient/CameraHeight.h"
#include "GameClient/GadgetComboBox.h"
#include "GameClient/Keyboard.h"
#include "GameClient/Shell.h"
#include "GameClient/GameText.h"
#include "GameClient/ParticleSys.h"
#include "GameClient/Water.h"
#include "GameClient/TerrainRoads.h"
#include "GameClient/MetaEvent.h"
#include "GameClient/MapUtil.h"
#include "Common/SalvageBattlefield.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GlobalLanguage.h"
#include "GameClient/Drawable.h"
#include "GameLogic/Object.h"
#include "GameClient/GUICallbacks.h"

#include "GameNetwork/NetworkInterface.h"
#include "GameNetwork/WOLBrowser/WebBrowser.h"
#include "GameNetwork/LANAPI.h"
#include "GameNetwork/LANAPICallbacks.h"
#include "GameNetwork/LANGameInfo.h"
#include "GameNetwork/GameSpy/GameResultsThread.h"

#include "Common/version.h"
typedef unsigned char Bytef;
typedef unsigned long uLong;
typedef unsigned long uLongf;
#define Z_OK 0
#define Z_STREAM_END 1
#define Z_BEST_SPEED 1
extern "C" int compress2(Bytef *dest,uLongf *destLen,const Bytef *source,uLong sourceLen,int level);
extern "C" int uncompress(Bytef *dest,uLongf *destLen,const Bytef *source,uLong sourceLen);


//-------------------------------------------------------------------------------------------------

#ifdef DEBUG_CRC
class DeepCRCSanityCheck : public SubsystemInterface
{
public:
	DeepCRCSanityCheck() {}
	virtual ~DeepCRCSanityCheck() {}

	virtual void init() {}
	virtual void reset();
	virtual void update() {}

protected:
};

DeepCRCSanityCheck *TheDeepCRCSanityCheck = nullptr;

void DeepCRCSanityCheck::reset()
{
	static Int timesThrough = 0;
	static UnsignedInt lastCRC = 0;

	AsciiString fname;
	fname.format("%sCRCAfter%dMaps.dat", TheGlobalData->getPath_UserData().str(), timesThrough);
	UnsignedInt thisCRC = TheGameLogic->getCRC( CRC_RECALC, fname );

	DEBUG_LOG(("DeepCRCSanityCheck: CRC is %X", thisCRC));
	DEBUG_ASSERTCRASH(timesThrough == 0 || thisCRC == lastCRC,
		("CRC after reset did not match beginning CRC!\nNetwork games won't work after this.\nOld: 0x%8.8X, New: 0x%8.8X",
		lastCRC, thisCRC));
	lastCRC = thisCRC;

	timesThrough++;
}
#endif // DEBUG_CRC

//-------------------------------------------------------------------------------------------------
/// The GameEngine singleton instance
GameEngine *TheGameEngine = nullptr;

//-------------------------------------------------------------------------------------------------
SubsystemInterfaceList* TheSubsystemList = nullptr;

//-------------------------------------------------------------------------------------------------
static void checkpointTrace(const char *message)
{
    char dir[1024], path[1100];
    const DWORD len = GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA", dir, sizeof(dir));
    if (!len || len >= sizeof(dir)) return;
    snprintf(path, sizeof(path), "%s\\startup-trace.txt", dir);
    FILE *f = fopen(path, "a");
    if (f) { fprintf(f, "%s\n", message); fclose(f); }
}


template<class SUBSYSTEM>
void initSubsystem(
	SUBSYSTEM*& sysref,
	AsciiString name,
	SUBSYSTEM* sys,
	Xfer *pXfer,
	const char* path1 = nullptr,
	const char* path2 = nullptr)
{
	sysref = sys;
	checkpointTrace(name.str());
    TheSubsystemList->initSubsystem(sys, path1, path2, pXfer, name);
}

//-------------------------------------------------------------------------------------------------
extern HINSTANCE ApplicationHInstance;  ///< our application instance
extern CComModule _Module;

//-------------------------------------------------------------------------------------------------
static void updateTGAtoDDS();

//-------------------------------------------------------------------------------------------------
static void updateWindowTitle()
{
	// TheSuperHackers @tweak Now prints product and version information in the Window title.

	DEBUG_ASSERTCRASH(TheVersion != nullptr, ("TheVersion is null"));
	DEBUG_ASSERTCRASH(TheGameText != nullptr, ("TheGameText is null"));

	UnicodeString title;

	if (rts::ClientInstance::getInstanceId() > 1u)
	{
		UnicodeString str;
		str.format(L"Instance:%.2u", rts::ClientInstance::getInstanceId());
		title.concat(str);
	}

	UnicodeString productString = TheVersion->getUnicodeProductString();

	if (!productString.isEmpty())
	{
		if (!title.isEmpty())
			title.concat(L" ");
		title.concat(productString);
	}

#if RTS_GENERALS
	const WideChar* defaultGameTitle = L"Command and Conquer Generals";
#elif RTS_ZEROHOUR
	const WideChar* defaultGameTitle = L"Command and Conquer Generals Zero Hour";
#endif
	UnicodeString gameTitle = TheGameText->FETCH_OR_SUBSTITUTE("GUI:Command&ConquerGenerals", defaultGameTitle);

	if (!gameTitle.isEmpty())
	{
		UnicodeString gameTitleFinal;
		UnicodeString gameVersion = TheVersion->getUnicodeVersion();

		if (productString.isEmpty())
		{
			gameTitleFinal = gameTitle;
		}
		else
		{
			UnicodeString gameTitleFormat = TheGameText->FETCH_OR_SUBSTITUTE("Version:GameTitle", L"for %ls");
			gameTitleFinal.format(gameTitleFormat.str(), gameTitle.str());
		}

		if (!title.isEmpty())
			title.concat(L" ");
		title.concat(gameTitleFinal.str());
		title.concat(L" ");
		title.concat(gameVersion.str());
	}

	if (!title.isEmpty())
	{
		AsciiString titleA;
		titleA.translate(title);	//get ASCII version for Win 9x

		extern HWND ApplicationHWnd;  ///< our application window handle
		if (ApplicationHWnd) {
			//Set it twice because Win 9x does not support SetWindowTextW.
			::SetWindowText(ApplicationHWnd, titleA.str());
			::SetWindowTextW(ApplicationHWnd, title.str());
		}
	}
}

//-------------------------------------------------------------------------------------------------
GameEngine::GameEngine()
{
	// initialize to non garbage values
	m_logicTimeAccumulator = 0.0f;
	m_quitting = FALSE;
	m_isActive = FALSE;

	_Module.Init(nullptr, ApplicationHInstance, nullptr);
}

//-------------------------------------------------------------------------------------------------
GameEngine::~GameEngine()
{
	//extern std::vector<std::string>	preloadTextureNamesGlobalHack;
	//preloadTextureNamesGlobalHack.clear();

	delete TheMapCache;
	TheMapCache = nullptr;

//	delete TheShell;
//	TheShell = nullptr;

	TheGameResultsQueue->endThreads();

	// TheSuperHackers @fix helmutbuhler 03/06/2025
	// Reset all subsystems before deletion to prevent crashing due to cross dependencies.
	reset();

	TheSubsystemList->shutdownAll();
	delete TheSubsystemList;
	TheSubsystemList = nullptr;

	delete TheSkirmishGameInfo;
	TheSkirmishGameInfo = nullptr;

	delete TheChallengeGameInfo;
	TheChallengeGameInfo = nullptr;

	delete TheNetwork;
	TheNetwork = nullptr;

	delete TheCommandList;
	TheCommandList = nullptr;

	delete TheNameKeyGenerator;
	TheNameKeyGenerator = nullptr;

	delete TheFileSystem;
	TheFileSystem = nullptr;

	delete TheGameLODManager;
	TheGameLODManager = nullptr;

	Drawable::killStaticImages();

	_Module.Term();

#ifdef PERF_TIMERS
	PerfGather::termPerfDump();
#endif
}

//-------------------------------------------------------------------------------------------------
Bool GameEngine::isTimeFrozen()
{
	// TheSuperHackers @fix The time can no longer be frozen in Network games. It would disconnect the player.
	if (TheNetwork != nullptr)
		return false;

	if (TheTacticalView != nullptr)
	{
		if (TheTacticalView->isTimeFrozen() && !TheTacticalView->isCameraMovementFinished())
			return true;
	}

	if (TheScriptEngine != nullptr)
	{
		if (TheScriptEngine->isTimeFrozenDebug() || TheScriptEngine->isTimeFrozenScript())
			return true;
	}

	return false;
}

//-------------------------------------------------------------------------------------------------
Bool GameEngine::isGameHalted()
{
	if (TheNetwork != nullptr)
	{
		if (TheNetwork->isStalling())
			return true;
	}
	else
	{
		if (TheGameLogic != nullptr && TheGameLogic->isGamePaused())
			return true;
	}

	return false;
}

/** -----------------------------------------------------------------------------------------------
 * Initialize the game engine by initializing the GameLogic and GameClient.
 */
void GameEngine::init()
{
	try {
		//create an INI object to use for loading stuff
		INI ini;

#ifdef DEBUG_LOGGING
		if (TheVersion)
		{
			DEBUG_LOG(("================================================================================"));
			DEBUG_LOG(("Generals version %s", TheVersion->getAsciiVersion().str()));
			DEBUG_LOG(("Build date: %s", TheVersion->getAsciiBuildTime().str()));
			DEBUG_LOG(("Build location: %s", TheVersion->getAsciiBuildLocation().str()));
			DEBUG_LOG(("Build user: %s", TheVersion->getAsciiBuildUser().str()));
			DEBUG_LOG(("Build git revision: %s", TheVersion->getAsciiGitCommitCount().str()));
			DEBUG_LOG(("Build git version: %s", TheVersion->getAsciiGitTagOrHash().str()));
			DEBUG_LOG(("Build git commit time: %s", TheVersion->getAsciiGitCommitTime().str()));
			DEBUG_LOG(("Build git commit author: %s", Version::getGitCommitAuthorName()));
			DEBUG_LOG(("================================================================================"));
		}
#endif

	#if defined(PERF_TIMERS) || defined(DUMP_PERF_STATS)
		DEBUG_LOG(("Calculating CPU frequency for performance timers."));
		InitPrecisionTimer();
	#endif
	#ifdef PERF_TIMERS
		PerfGather::initPerfDump("AAAPerfStats", PerfGather::PERF_NETTIME);
	#endif




	#ifdef DUMP_PERF_STATS////////////////////////////////////////////////////////////
	__int64 startTime64;//////////////////////////////////////////////////////////////
	__int64 endTime64,freq64;///////////////////////////////////////////////////////////
	GetPrecisionTimerTicksPerSec(&freq64);///////////////////////////////////////////////
	GetPrecisionTimer(&startTime64);////////////////////////////////////////////////////
  char Buf[256];//////////////////////////////////////////////////////////////////////
	#endif//////////////////////////////////////////////////////////////////////////////


		TheSubsystemList = MSGNEW("GameEngineSubsystem") SubsystemInterfaceList;

		TheSubsystemList->addSubsystem(this);

		// initialize the random number system
		InitRandom();

		// Create the low-level file system interface
		TheFileSystem = createFileSystem();

		// not part of the subsystem list, because it should normally never be reset!
		TheNameKeyGenerator = MSGNEW("GameEngineSubsystem") NameKeyGenerator;
		TheNameKeyGenerator->init();


    	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	sprintf(Buf,"----------------------------------------------------------------------------After TheNameKeyGenerator  = %f seconds",((double)(endTime64-startTime64)/(double)(freq64)));
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	DEBUG_LOG(("%s", Buf));////////////////////////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		// not part of the subsystem list, because it should normally never be reset!
		TheCommandList = MSGNEW("GameEngineSubsystem") CommandList;
		TheCommandList->init();

    	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	sprintf(Buf,"----------------------------------------------------------------------------After TheCommandList  = %f seconds",((double)(endTime64-startTime64)/(double)(freq64)));
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	DEBUG_LOG(("%s", Buf));////////////////////////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		XferCRC xferCRC;
		xferCRC.open("lightCRC");


		initSubsystem(TheLocalFileSystem, "TheLocalFileSystem", createLocalFileSystem(), nullptr);


    	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	sprintf(Buf,"----------------------------------------------------------------------------After TheLocalFileSystem  = %f seconds",((double)(endTime64-startTime64)/(double)(freq64)));
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	DEBUG_LOG(("%s", Buf));////////////////////////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		initSubsystem(TheArchiveFileSystem, "TheArchiveFileSystem", createArchiveFileSystem(), nullptr); // this MUST come after TheLocalFileSystem creation

    	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	sprintf(Buf,"----------------------------------------------------------------------------After TheArchiveFileSystem  = %f seconds",((double)(endTime64-startTime64)/(double)(freq64)));
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	DEBUG_LOG(("%s", Buf));////////////////////////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		DEBUG_ASSERTCRASH(TheWritableGlobalData,("TheWritableGlobalData expected to be created"));
		initSubsystem(TheWritableGlobalData, "TheWritableGlobalData", TheWritableGlobalData, &xferCRC, "Data\\INI\\Default\\GameData", "Data\\INI\\GameData");
		TheWritableGlobalData->parseCustomDefinition();


	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	sprintf(Buf,"----------------------------------------------------------------------------After  TheWritableGlobalData = %f seconds",((double)(endTime64-startTime64)/(double)(freq64)));
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	DEBUG_LOG(("%s", Buf));////////////////////////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////



	#if defined(RTS_DEBUG)
		// If we're in Debug, load the Debug settings as well.
		ini.loadFileDirectory( "Data\\INI\\GameDataDebug", INI_LOAD_OVERWRITE, nullptr );
	#endif

		// special-case: parse command-line parameters after loading global data
		CommandLine::parseCommandLineForEngineInit();

		TheArchiveFileSystem->loadMods();

		// doesn't require resets so just create a single instance here.
		TheGameLODManager = MSGNEW("GameEngineSubsystem") GameLODManager;
		TheGameLODManager->init();

		// after parsing the command line, we may want to perform dds stuff. Do that here.
		if (TheGlobalData->m_shouldUpdateTGAToDDS) {
			// update any out of date targas here.
			updateTGAtoDDS();
		}

		// read the water settings from INI (must do prior to initing GameClient, apparently)
		ini.loadFileDirectory( "Data\\INI\\Default\\Water", INI_LOAD_OVERWRITE, &xferCRC );
		ini.loadFileDirectory( "Data\\INI\\Water", INI_LOAD_OVERWRITE, &xferCRC );
		ini.loadFileDirectory( "Data\\INI\\Default\\Weather", INI_LOAD_OVERWRITE, &xferCRC );
		ini.loadFileDirectory( "Data\\INI\\Weather", INI_LOAD_OVERWRITE, &xferCRC );



	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	sprintf(Buf,"----------------------------------------------------------------------------After water INI's = %f seconds",((double)(endTime64-startTime64)/(double)(freq64)));
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	DEBUG_LOG(("%s", Buf));////////////////////////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


#ifdef DEBUG_CRC
		initSubsystem(TheDeepCRCSanityCheck, "TheDeepCRCSanityCheck", MSGNEW("GameEngineSubystem") DeepCRCSanityCheck, nullptr);
#endif // DEBUG_CRC
		initSubsystem(TheGameText, "TheGameText", CreateGameTextInterface(), nullptr);
		updateWindowTitle();

	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	sprintf(Buf,"----------------------------------------------------------------------------After TheGameText = %f seconds",((double)(endTime64-startTime64)/(double)(freq64)));
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	DEBUG_LOG(("%s", Buf));////////////////////////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


#if RETAIL_COMPATIBLE_CRC
		if (xferCRC.getCRC() == 0xA1E7F8E6)
			TheNameKeyGenerator->verifyNameKeyID(1);
#endif

		initSubsystem(TheScienceStore,"TheScienceStore", MSGNEW("GameEngineSubsystem") ScienceStore(), &xferCRC, "Data\\INI\\Default\\Science", "Data\\INI\\Science");
		initSubsystem(TheMultiplayerSettings,"TheMultiplayerSettings", MSGNEW("GameEngineSubsystem") MultiplayerSettings(), &xferCRC, "Data\\INI\\Default\\Multiplayer", "Data\\INI\\Multiplayer");
		initSubsystem(TheTerrainTypes,"TheTerrainTypes", MSGNEW("GameEngineSubsystem") TerrainTypeCollection(), &xferCRC, "Data\\INI\\Default\\Terrain", "Data\\INI\\Terrain");
		initSubsystem(TheTerrainRoads,"TheTerrainRoads", MSGNEW("GameEngineSubsystem") TerrainRoadCollection(), &xferCRC, "Data\\INI\\Default\\Roads", "Data\\INI\\Roads");
		initSubsystem(TheGlobalLanguageData,"TheGlobalLanguageData",MSGNEW("GameEngineSubsystem") GlobalLanguage, nullptr); // must be before the game text
		TheGlobalLanguageData->parseCustomDefinition();
	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	sprintf(Buf,"----------------------------------------------------------------------------After TheGlobalLanguageData = %f seconds",((double)(endTime64-startTime64)/(double)(freq64)));
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	DEBUG_LOG(("%s", Buf));////////////////////////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////
		initSubsystem(TheAudio,"TheAudio", createAudioManager(TheGlobalData->m_headless), nullptr);

#if RTS_ZEROHOUR && RETAIL_COMPATIBLE_CRC
		TheNameKeyGenerator->syncNameKeyID();
#endif

	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	sprintf(Buf,"----------------------------------------------------------------------------After TheAudio = %f seconds",((double)(endTime64-startTime64)/(double)(freq64)));
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	DEBUG_LOG(("%s", Buf));////////////////////////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		initSubsystem(TheFunctionLexicon,"TheFunctionLexicon", createFunctionLexicon(), nullptr);
		initSubsystem(TheModuleFactory,"TheModuleFactory", createModuleFactory(), nullptr);
		initSubsystem(TheMessageStream,"TheMessageStream", createMessageStream(), nullptr);
		initSubsystem(TheSidesList,"TheSidesList", MSGNEW("GameEngineSubsystem") SidesList(), nullptr);
		initSubsystem(TheCaveSystem,"TheCaveSystem", MSGNEW("GameEngineSubsystem") CaveSystem(), nullptr);
		initSubsystem(TheRankInfoStore,"TheRankInfoStore", MSGNEW("GameEngineSubsystem") RankInfoStore(), &xferCRC, nullptr, "Data\\INI\\Rank");
		initSubsystem(ThePlayerTemplateStore,"ThePlayerTemplateStore", MSGNEW("GameEngineSubsystem") PlayerTemplateStore(), &xferCRC, "Data\\INI\\Default\\PlayerTemplate", "Data\\INI\\PlayerTemplate");
		initSubsystem(TheParticleSystemManager,"TheParticleSystemManager", createParticleSystemManager(TheGlobalData->m_headless), nullptr);

	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	sprintf(Buf,"----------------------------------------------------------------------------After TheParticleSystemManager = %f seconds",((double)(endTime64-startTime64)/(double)(freq64)));
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	DEBUG_LOG(("%s", Buf));////////////////////////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		initSubsystem(TheFXListStore,"TheFXListStore", MSGNEW("GameEngineSubsystem") FXListStore(), &xferCRC, "Data\\INI\\Default\\FXList", "Data\\INI\\FXList");
		initSubsystem(TheWeaponStore,"TheWeaponStore", MSGNEW("GameEngineSubsystem") WeaponStore(), &xferCRC, nullptr, "Data\\INI\\Weapon");
		initSubsystem(TheObjectCreationListStore,"TheObjectCreationListStore", MSGNEW("GameEngineSubsystem") ObjectCreationListStore(), &xferCRC, "Data\\INI\\Default\\ObjectCreationList", "Data\\INI\\ObjectCreationList");
		initSubsystem(TheLocomotorStore,"TheLocomotorStore", MSGNEW("GameEngineSubsystem") LocomotorStore(), &xferCRC, nullptr, "Data\\INI\\Locomotor");
		initSubsystem(TheSpecialPowerStore,"TheSpecialPowerStore", MSGNEW("GameEngineSubsystem") SpecialPowerStore(), &xferCRC, "Data\\INI\\Default\\SpecialPower", "Data\\INI\\SpecialPower");
		initSubsystem(TheDamageFXStore,"TheDamageFXStore", MSGNEW("GameEngineSubsystem") DamageFXStore(), &xferCRC, nullptr, "Data\\INI\\DamageFX");
		initSubsystem(TheArmorStore,"TheArmorStore", MSGNEW("GameEngineSubsystem") ArmorStore(), &xferCRC, nullptr, "Data\\INI\\Armor");
		initSubsystem(TheBuildAssistant,"TheBuildAssistant", MSGNEW("GameEngineSubsystem") BuildAssistant, nullptr);


	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	sprintf(Buf,"----------------------------------------------------------------------------After TheBuildAssistant = %f seconds",((double)(endTime64-startTime64)/(double)(freq64)));
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	DEBUG_LOG(("%s", Buf));////////////////////////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////



		initSubsystem(TheThingFactory,"TheThingFactory", createThingFactory(), &xferCRC, "Data\\INI\\Default\\Object", "Data\\INI\\Object");

	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	sprintf(Buf,"----------------------------------------------------------------------------After TheThingFactory = %f seconds",((double)(endTime64-startTime64)/(double)(freq64)));
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	DEBUG_LOG(("%s", Buf));////////////////////////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


#if RETAIL_COMPATIBLE_CRC
		if (xferCRC.getCRC() == 0x6209AF6E)
			TheNameKeyGenerator->verifyNameKeyID(2265);
#endif

		initSubsystem(TheUpgradeCenter,"TheUpgradeCenter", MSGNEW("GameEngineSubsystem") UpgradeCenter, &xferCRC, "Data\\INI\\Default\\Upgrade", "Data\\INI\\Upgrade");
		initSubsystem(TheGameClient,"TheGameClient", createGameClient(), nullptr);


	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	sprintf(Buf,"----------------------------------------------------------------------------After TheGameClient = %f seconds",((double)(endTime64-startTime64)/(double)(freq64)));
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	DEBUG_LOG(("%s", Buf));////////////////////////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		initSubsystem(TheAI,"TheAI", MSGNEW("GameEngineSubsystem") AI(), &xferCRC,  "Data\\INI\\Default\\AIData", "Data\\INI\\AIData");
		initSubsystem(TheGameLogic,"TheGameLogic", createGameLogic(), nullptr);
		initSubsystem(TheTeamFactory,"TheTeamFactory", MSGNEW("GameEngineSubsystem") TeamFactory(), nullptr);
		initSubsystem(TheCrateSystem,"TheCrateSystem", MSGNEW("GameEngineSubsystem") CrateSystem(), &xferCRC, "Data\\INI\\Default\\Crate", "Data\\INI\\Crate");
		initSubsystem(ThePlayerList,"ThePlayerList", MSGNEW("GameEngineSubsystem") PlayerList(), nullptr);
		initSubsystem(TheRecorder,"TheRecorder", createRecorder(), nullptr);
		initSubsystem(TheRadar,"TheRadar", createRadar(TheGlobalData->m_headless), nullptr);
		initSubsystem(TheVictoryConditions,"TheVictoryConditions", createVictoryConditions(), nullptr);



	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	sprintf(Buf,"----------------------------------------------------------------------------After TheVictoryConditions = %f seconds",((double)(endTime64-startTime64)/(double)(freq64)));
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	DEBUG_LOG(("%s", Buf));////////////////////////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		AsciiString fname;
		fname.format("Data\\%s\\CommandMap", GetRegistryLanguage().str());
		initSubsystem(TheMetaMap,"TheMetaMap", MSGNEW("GameEngineSubsystem") MetaMap(), nullptr, fname.str(), "Data\\INI\\CommandMap");

#if defined(RTS_DEBUG)
		ini.loadFileDirectory("Data\\INI\\CommandMapDebug", INI_LOAD_MULTIFILE, nullptr);
#endif

#if defined(_ALLOW_DEBUG_CHEATS_IN_RELEASE)
		ini.loadFileDirectory("Data\\INI\\CommandMapDemo", INI_LOAD_MULTIFILE, nullptr, INI::LoadFlags_SearchSubDirs); // Added in Zero Hour
#endif

		TheMetaMap->generateMetaMap();
		TheMetaMap->verifyMetaMap();


		initSubsystem(TheActionManager,"TheActionManager", MSGNEW("GameEngineSubsystem") ActionManager(), nullptr);
		//initSubsystem((CComObject<WebBrowser> *)TheWebBrowser,"(CComObject<WebBrowser> *)TheWebBrowser", (CComObject<WebBrowser> *)createWebBrowser(), nullptr);
		initSubsystem(TheGameStateMap,"TheGameStateMap", MSGNEW("GameEngineSubsystem") GameStateMap, nullptr );
		initSubsystem(TheGameState,"TheGameState", MSGNEW("GameEngineSubsystem") GameState, nullptr );

		// Create the interface for sending game results
		initSubsystem(TheGameResultsQueue,"TheGameResultsQueue", GameResultsInterface::createNewGameResultsInterface(), nullptr);


	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	sprintf(Buf,"----------------------------------------------------------------------------After TheGameResultsQueue = %f seconds",((double)(endTime64-startTime64)/(double)(freq64)));
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	DEBUG_LOG(("%s", Buf));////////////////////////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		xferCRC.close();
		TheWritableGlobalData->m_iniCRC = xferCRC.getCRC();
		DEBUG_LOG(("INI CRC is 0x%8.8X", TheGlobalData->m_iniCRC));

		TheSubsystemList->postProcessLoadAll();

		TheFramePacer->setFramesPerSecondLimit(TheGlobalData->m_framesPerSecondLimit);

		TheAudio->setOn(TheGlobalData->m_audioOn && TheGlobalData->m_musicOn, AudioAffect_Music);
		TheAudio->setOn(TheGlobalData->m_audioOn && TheGlobalData->m_soundsOn, AudioAffect_Sound);
		TheAudio->setOn(TheGlobalData->m_audioOn && TheGlobalData->m_sounds3DOn, AudioAffect_Sound3D);
		TheAudio->setOn(TheGlobalData->m_audioOn && TheGlobalData->m_speechOn, AudioAffect_Speech);

		// We're not in a network game yet, so set the network singleton to nullptr.
		TheNetwork = nullptr;

		//Create a default ini file for options if it doesn't already exist.
		//OptionPreferences prefs( TRUE );

		// If we turn m_quitting to FALSE here, then we throw away any requests to quit that
		// took place during loading. :-\ - jkmcd
		// If this really needs to take place, please make sure that pressing cancel on the audio
		// load music dialog will still cause the game to quit.
		// m_quitting = FALSE;

		// initialize the MapCache
		TheMapCache = MSGNEW("GameEngineSubsystem") MapCache;
		checkpointTrace("Map cache begin"); TheMapCache->updateCache(); checkpointTrace("Map cache complete");


	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	sprintf(Buf,"----------------------------------------------------------------------------After TheMapCache->updateCache = %f seconds",((double)(endTime64-startTime64)/(double)(freq64)));
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	DEBUG_LOG(("%s", Buf));////////////////////////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		if (TheGlobalData->m_buildMapCache)
		{
			// just quit, since the map cache has already updated
			//populateMapListbox(nullptr, true, true);
			m_quitting = TRUE;
		}

		// load the initial shell screen
		//TheShell->push( "Menus/MainMenu.wnd" );

		        // The normal -file switch is debug-only; this explicit test input also works in Release.
        char checkpointMap[1024], checkpointFrame[32], checkpointUserData[1024];
        const DWORD mapLen = GetEnvironmentVariableA("GENERALS_RESYNC_TEST_MAP", checkpointMap, sizeof(checkpointMap));
        if (mapLen && mapLen < sizeof(checkpointMap) &&
            GetEnvironmentVariableA("GENERALS_RESYNC_TEST_FRAME", checkpointFrame, sizeof(checkpointFrame)) &&
            GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA", checkpointUserData, sizeof(checkpointUserData)))
        {
            TheWritableGlobalData->m_initialFile = checkpointMap;
        }

        // Explicit isolated single-player playtest; no synthetic inputs, frame limit or
        // multiplayer fixture. Only the authored Salvage solo map is allowed.
        char salvagePreview[1024]={};
        if (GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA", nullptr, 0) &&
            GetEnvironmentVariableA("GENERALS_SALVAGE_SOLO_PREVIEW",salvagePreview,sizeof(salvagePreview)) &&
            (AsciiString(salvagePreview).endsWithNoCase("operation_salvage_test.map") ||
             (GetEnvironmentVariableA("GENERALS_SALVAGE_CAMPAIGN_PREVIEW",nullptr,0) &&
              (findSalvageBattlefield(AsciiString(salvagePreview)) ||
               AsciiString(salvagePreview).compareNoCase("Maps\\MD_GLA03\\MD_GLA03.map")==0))))
            TheWritableGlobalData->m_initialFile=salvagePreview;
        // This allows us to run a map from the command line
		if (TheGlobalData->m_initialFile.isEmpty() == FALSE)
		{
			AsciiString fname = TheGlobalData->m_initialFile; checkpointTrace(fname.str());
			fname.toLower();

			if (fname.endsWithNoCase(".map"))
			{
				TheWritableGlobalData->m_shellMapOn = FALSE;
				TheWritableGlobalData->m_playIntro = FALSE;
				TheWritableGlobalData->m_pendingFile = TheGlobalData->m_initialFile;

				// shutdown the top, but do not pop it off the stack
	//			TheShell->hideShell();

				// send a message to the logic for a new game
				GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_NEW_GAME );
				if ((TheGlobalData->m_headless || GetEnvironmentVariableA("GENERALS_RESYNC_TEST_GRAPHICAL", nullptr, 0)) && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LAN", nullptr, 0))
                {
                    class CheckpointLAN : public LANAPI
                    {
                    public:
                        LANGameInfo *setup(UnsignedInt ip, const UnicodeString &name)
                        {
                            m_localIP = ip;
                            m_name = name;
                            m_inLobby = false;
                            m_isInLANMenu = false;
                            m_currentGame = new LANGameInfo;
                            m_games = m_currentGame;
                            m_currentGame->enterGame();
                            m_currentGame->setLocalIP(ip);
                            return m_currentGame;
                        }
                    };
                    char role[16]={}, portText[16]={}, playerText[16]={}, slotText[16]={};
                    GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PEER_ROLE", role, sizeof(role));
                    GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PEER_PORT", portText, sizeof(portText));
                    GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PLAYERS",playerText,sizeof(playerText));
                    GetEnvironmentVariableA("GENERALS_RESYNC_TEST_SLOT",slotText,sizeof(slotText));
                    const bool host = strcmp(role,"host")==0;
                    const int count=playerText[0]?atoi(playerText):2;
                    const int local=slotText[0]?atoi(slotText):(host?0:1);
                    char aiText[16]={};
                    GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AI_PLAYERS",aiText,sizeof(aiText));
                    const int aiCount=atoi(aiText);
                    if(aiCount<0 || aiCount>MAX_SLOTS-count) throw 1;
                    const unsigned int port = strtoul(portText,nullptr,10);
                    if (!port || port>65535 || TheNetwork || TheLAN ||
                        count<2 || count>MAX_SLOTS || local<0 || local>=count || host!=(local==0)) throw 1;
                    UnsignedInt ips[MAX_SLOTS]={};
                    for(int i=0;i<count;++i) ips[i]=0x7F000001u+i;
                    UnicodeString localName; localName.format(L"Recovery%d",local);
                    CheckpointLAN *lan = new CheckpointLAN;
                    TheLAN = lan;
                    LANGameInfo *game = lan->setup(ips[local],localName);
                    TheGameInfo = game;
                    char lateToken[33]={};
                    if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LATE_TOKEN",lateToken,sizeof(lateToken))==32)
                        SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_TOKEN",lateToken);
                    game->setMap(TheGlobalData->m_initialFile);
                    char seedText[24]={};
                    GetEnvironmentVariableA("GENERALS_RESYNC_TEST_SEED",seedText,sizeof(seedText));
                    char *seedEnd=nullptr;
                    const unsigned long testSeed=strtoul(seedText,&seedEnd,10);
                    if(*seedEnd || testSeed>0x7ffffffful) throw 1;
                    game->setSeed((Int)testSeed);
                    char factionText[1024]={};
                    DWORD factionLen=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_FACTIONS",factionText,sizeof(factionText));
                    if(factionLen>=sizeof(factionText)) throw 1;
                    std::vector<Int> factionIndices;
                    if(factionLen){
                        std::string names(factionText);
                        size_t offset=0;
                        while(offset<names.size()){
                            size_t end=names.find(',',offset);
                            if(end==std::string::npos) end=names.size();
                            const std::string name=names.substr(offset,end-offset);
                            Int selected=PLAYERTEMPLATE_RANDOM;
                            bool found=name=="Random";
                            for(Int t=0;!found && t<ThePlayerTemplateStore->getPlayerTemplateCount();++t){
                                const PlayerTemplate *pt=ThePlayerTemplateStore->getNthPlayerTemplate(t);
                                if(pt && pt->isPlayableSide() && !pt->getName().compareNoCase(name.c_str())){
                                    selected=t;found=true;
                                }
                            }
                            if(!found) throw 1;
                            factionIndices.push_back(selected);
                            offset=end+1;
                        }
                        if(factionIndices.size()!=size_t(count+aiCount)) throw 1;
                    }
                    char matchAudit[128]={};
                    snprintf(matchAudit,sizeof(matchAudit),"STRESS_MATCH seed=%lu humans=%d ai=%d",testSeed,count,aiCount);
                    checkpointTrace(matchAudit);
                    for (int i=0; i<MAX_SLOTS; ++i)
                    {
                        LANGameSlot *slot = game->getLANSlot(i);
                        if (i>=count+aiCount) { slot->setState(SLOT_CLOSED); continue; }
                        if(i>=count)
                            slot->setState(SLOT_BRUTAL_AI);
                        else
                        {
                            UnicodeString name; name.format(L"Recovery%d",i);
                            slot->setState(SLOT_PLAYER,name,ips[i]);
                            slot->setPort(port);
                        }
                        slot->setColor(i);
                        slot->setPlayerTemplate(factionIndices.empty()?PLAYERTEMPLATE_RANDOM:factionIndices[i]);
                        const PlayerTemplate *chosen=factionIndices.empty() || factionIndices[i]==PLAYERTEMPLATE_RANDOM
                            ? nullptr : ThePlayerTemplateStore->getNthPlayerTemplate(factionIndices[i]);
                        char factionAudit[160];
                        snprintf(factionAudit,sizeof(factionAudit),"STRESS_FACTION slot=%d name=%s",i,chosen?chosen->getName().str():"Random");
                        checkpointTrace(factionAudit);
                        // GameSlot indices are zero based, including the eighth player.
                        slot->setStartPos(i);
                        slot->setTeamNumber(-1);
                        slot->setMapAvailability(true);
                        slot->setAccept();
                    }
                    checkpointTrace("LAN test creating network");
                    TheNetwork = NetworkInterface::createNetwork();
                    TheNetwork->init();
                    TheNetwork->setLocalAddress(ips[local],port);
                    TheNetwork->initTransport();
                    TheNetwork->parseUserList(game);
                    game->startGame(0);
                    msg->appendIntegerArgument(GAME_LAN);
                    TheWritableGlobalData->m_useFpsLimit=false;
                    InitRandom(game->getSeed());
                    checkpointTrace("LAN test network started");
                }
                else
                {
                    msg->appendIntegerArgument(GAME_SINGLE_PLAYER);
				msg->appendIntegerArgument(DIFFICULTY_NORMAL);
				msg->appendIntegerArgument(0);
				InitRandom(0);
                }
			}
		}

		//
		if (TheMapCache && TheGlobalData->m_shellMapOn)
		{
			AsciiString lowerName = TheGlobalData->m_shellMapName;
			lowerName.toLower();

			MapCache::const_iterator it = TheMapCache->find(lowerName);
			if (it == TheMapCache->end())
			{
				TheWritableGlobalData->m_shellMapOn = FALSE;
			}
		}

	}
	catch (ErrorCode ec)
	{
		if (ec == ERROR_INVALID_D3D)
		{
			RELEASE_CRASHLOCALIZED("ERROR:D3DFailurePrompt", "ERROR:D3DFailureMessage");
		}
	}
	catch (INIException e)
	{
		if (e.mFailureMessage)
			RELEASE_CRASH((e.mFailureMessage));
		else
			RELEASE_CRASH(("Uncaught Exception during initialization."));

	}
	catch (...)
	{
		RELEASE_CRASH(("Uncaught Exception during initialization."));
	}

	resetSubsystems();

	HideControlBar();
}

/** -----------------------------------------------------------------------------------------------
	* Reset all necessary parts of the game engine to be ready to accept new game data
	*/
void GameEngine::reset()
{

	WindowLayout *background = TheWindowManager->winCreateLayout("Menus/BlankWindow.wnd");
	DEBUG_ASSERTCRASH(background,("We Couldn't Load Menus/BlankWindow.wnd"));
	background->hide(FALSE);
	background->bringForward();
	background->getFirstWindow()->winClearStatus(WIN_STATUS_IMAGE);
	Bool deleteNetwork = false;
	if (TheGameLogic->isInMultiplayerGame() && !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE", nullptr, 0))
		deleteNetwork = true;

	resetSubsystems();

	if (deleteNetwork)
	{
		extern void privateLanCancelAutoRejoin();
		privateLanCancelAutoRejoin();
		DEBUG_ASSERTCRASH(TheNetwork, ("Deleting null TheNetwork!"));
		delete TheNetwork;
		TheNetwork = nullptr;
	}
	if(background)
	{
		background->destroyWindows();
		deleteInstance(background);
		background = nullptr;
	}
}

/// -----------------------------------------------------------------------------------------------
void GameEngine::resetSubsystems()
{
	// TheSuperHackers @fix xezon 09/06/2025 Reset GameLogic first to purge all world objects early.
	// This avoids potentially catastrophic issues when objects and subsystems have cross dependencies.
	TheGameLogic->reset();

	TheSubsystemList->resetAll();
}

/// -----------------------------------------------------------------------------------------------
Bool GameEngine::canUpdateGameLogic(UnsignedInt logicTimeQueryFlags)
{
	// This updates the paused game status of the game logic.
	TheGameLogic->preUpdate();

	TheFramePacer->setTimeFrozen(isTimeFrozen());
	TheFramePacer->setGameHalted(isGameHalted());

	if (TheNetwork != nullptr)
	{
		return canUpdateNetworkGameLogic();
	}
	else
	{
		return canUpdateRegularGameLogic(logicTimeQueryFlags);
	}
}

/// -----------------------------------------------------------------------------------------------
Bool GameEngine::canUpdateNetworkGameLogic()
{
	DEBUG_ASSERTCRASH(TheNetwork != nullptr, ("TheNetwork is null"));

	if (TheNetwork->isFrameDataReady())
	{
		// Important: The Network is definitely no longer stalling.
		TheFramePacer->setGameHalted(false);

		return true;
	}

	return false;
}

/// -----------------------------------------------------------------------------------------------
Bool GameEngine::canUpdateRegularGameLogic(UnsignedInt logicTimeQueryFlags)
{
	const Int logicTimeScaleFps = TheFramePacer->getActualLogicTimeScaleFps(logicTimeQueryFlags);

	if (logicTimeScaleFps <= 0)
	{
		return false;
	}

	const Int maxRenderFps = TheFramePacer->getActualFramesPerSecondLimit();

#if defined(_ALLOW_DEBUG_CHEATS_IN_RELEASE)
	const Bool useFastMode = TheGlobalData->m_TiVOFastMode;
#else	//always allow this cheat key if we're in a replay game.
	const Bool useFastMode = TheGlobalData->m_TiVOFastMode && TheGameLogic->isInReplayGame();
#endif

	if (useFastMode || logicTimeScaleFps >= maxRenderFps)
	{
		// Logic time scale is uncapped or larger equal Render FPS. Update straight away.
		return true;
	}
	else
	{
		// TheSuperHackers @tweak xezon 06/08/2025
		// The logic time step is now decoupled from the render update.
		const Real targetFrameTime = 1.0f / logicTimeScaleFps;
		m_logicTimeAccumulator += min(TheFramePacer->getUpdateTime(), targetFrameTime);

		if (m_logicTimeAccumulator >= targetFrameTime)
		{
			m_logicTimeAccumulator -= targetFrameTime;
			return true;
		}
	}

	return false;
}

/// -----------------------------------------------------------------------------------------------
DECLARE_PERF_TIMER(GameEngine_update)

/** -----------------------------------------------------------------------------------------------
 * Update the game engine by updating the GameClient and GameLogic singletons.
 */

/** Local-only checkpoint round-trip probe. Never runs in a network game. */
static void checkpointTracePlayers(const char *phase)
{
    AsciiString path = TheGlobalData->getPath_UserData();
    path.concat("checkpoint-player-flags.txt");
    FILE *trace = fopen(path.str(),"a");
    if (!trace) return;
    const Player *local = ThePlayerList->getLocalPlayer();
    fprintf(trace,"%s frame=%u local=%d preference=%d inputEnabled=%d\n",phase,(unsigned int)TheGameLogic->getFrame(),
        local ? (int)local->getPlayerIndex() : -1,(int)TheGlobalData->m_clientRetaliationModeEnabled,(int)TheInGameUI->getInputEnabled());
    for (int i=0;i<ThePlayerList->getPlayerCount();++i)
    {
        const Player *p = ThePlayerList->getNthPlayer(i);
        fprintf(trace,"player=%d human=%d retaliation=%d\n",i,
            (int)(p->getPlayerType()==PLAYER_HUMAN),(int)p->isLogicalRetaliationModeEnabled());
    }
    fclose(trace);
}

static UnsignedInt checkpointCRC(const char *phase)
{
    checkpointTracePlayers(phase);
    SetEnvironmentVariableA("GENERALS_RESYNC_TEST_CRC_PHASE", phase);
    const UnsignedInt crc = TheGameLogic->getCRC(CRC_RECALC);
    SetEnvironmentVariableA("GENERALS_RESYNC_TEST_CRC_PHASE", nullptr);
    return crc;
}

// Live two-process recovery probe. Loopback only; not the retail LAN protocol.
// Network I/O is bounded and executes at a frame boundary in the headless test.
extern void privateLanDescribeState(UnsignedInt *,std::vector<UnsignedInt> &);
extern HWND ApplicationHWnd;
extern void privateLanRecoveryNetworkPump();
extern bool privateLanRecoveryNetworkRemove(Int slot);
extern bool privateLanRecoveryNetworkResume(Int kickedSlot);
struct PrivateLanRecoveryConfig
{
    bool host = false;
    UnsignedInt localIP = 0;
    UnsignedInt remoteIP = 0;
    UnsignedInt peerIPs[MAX_SLOTS] = {};
    int localSlot = -1;
    int coordinatorSlot = -1;
    int humanCount = 0;
    unsigned short port = 38088;
    char token[33] = {};
};
static void privateCheckpointDiagnostic(const char *kind,const char *identifier,const PrivateLanRecoveryConfig &cfg,
                                         UnsignedInt frame,const char *detail);
namespace {
static UnsignedInt privateLastSuccessfulRecovery=0;
static int privatePreviousOutlier=-1;
static UnsignedInt privatePreviousOutlierIP=0,privatePreviousRoster=0;
static bool privateKickLocal=false;
static bool privateRecoveryPumpWait=false;
static int privateLastKickedSlot=-1;
static UnsignedInt privateLastKickFrame=0;
const UnsignedInt RECOVERY_MAGIC = 0x5253594e; // RSYN
const UnsignedInt RECOVERY_PROTOCOL = 10;
const UnsignedInt RECOVERY_LIMIT = 64u * 1024u * 1024u;
struct ResyncSocket
{
    SOCKET value = INVALID_SOCKET;
    ~ResyncSocket() { if (value != INVALID_SOCKET) closesocket(value); }
    void close() { if (value != INVALID_SOCKET) closesocket(value); value = INVALID_SOCKET; }
};
struct ResyncWinsock
{
    bool ready;
    ResyncWinsock() { WSADATA data; ready = WSAStartup(MAKEWORD(2,2), &data) == 0; }
    ~ResyncWinsock() { if (ready) WSACleanup(); }
};
static bool resyncTransfer(SOCKET sock, void *buffer, size_t count, bool sendData, bool showPayloadProgress=false)
{
    char *p = static_cast<char*>(buffer);
    const size_t total=count;
    if(showPayloadProgress)recoveryProgress(RecoveryStage::Transfer,0,(unsigned)total,sendData);
    const DWORD start = GetTickCount();
    while (count)
    {
        if (GetTickCount() - start > 60000) return false;
        if(privateRecoveryPumpWait){
            privateLanRecoveryNetworkPump();
            fd_set ready;FD_ZERO(&ready);FD_SET(sock,&ready);
            timeval tick={0,20000};
            const int selected=select(0,sendData?nullptr:&ready,sendData?&ready:nullptr,nullptr,&tick);
            if(selected<0)return false;
            if(!selected)continue;
        }
        int part = count > 65536 ? 65536 : (int)count;
        int n = sendData ? send(sock, p, part, 0) : recv(sock, p, part, 0);
        if (n <= 0) return false;
        p += n; count -= n;
        if(showPayloadProgress)recoveryProgress(RecoveryStage::Transfer,(unsigned)(total-count),(unsigned)total,sendData);
    }
    return true;
}
static bool resyncWords(SOCKET sock, UnsignedInt *words, int count, bool sendData)
{
    if (sendData)
    {
        for (int i=0;i<count;++i) words[i] = htonl(words[i]);
        bool ok = resyncTransfer(sock, words, count * sizeof(UnsignedInt), true);
        for (int i=0;i<count;++i) words[i] = ntohl(words[i]);
        return ok;
    }
    if (!resyncTransfer(sock, words, count * sizeof(UnsignedInt), false)) return false;
    for (int i=0;i<count;++i) words[i] = ntohl(words[i]);
    return true;
}
static bool privateLanConfig(PrivateLanRecoveryConfig &cfg,bool allowSolo=false)
{
    if (!TheNetwork || !TheLAN || TheGameLogic->getGameMode()!=GAME_LAN)return false;
    const bool tokenValid=GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_TOKEN",cfg.token,sizeof(cfg.token))==32;
    if(!tokenValid && !allowSolo)return false;
    for (int n=0;tokenValid && n<32;++n)
        if (!((cfg.token[n]>='0'&&cfg.token[n]<='9') ||
              (cfg.token[n]>='a'&&cfg.token[n]<='f') ||
              (cfg.token[n]>='A'&&cfg.token[n]<='F'))) return false;
    LANGameInfo *game=TheLAN->GetMyGame();
    if (!game) return false;
    const int local=game->getLocalSlotNum();
    if (local<0 || local>=MAX_SLOTS) return false;
    cfg.localSlot=local;
    for (int n=0;n<MAX_SLOTS;++n)
    {
        if (!game->getConstLANSlot(n)->isHuman()) continue;
        if(game->getConstLANSlot(n)->disconnected()){
            // Disconnected humans retain their original slot and player index.
            if(n==local || TheNetwork->isPlayerConnected(n))return false;
            continue;
        }
        const UnsignedInt ip=game->getConstLANSlot(n)->getIP();
        if (!privateLanEndpointValid(ip) || (n!=local && !TheNetwork->isPlayerConnected(n))) return false;
        for (int j=0;j<n;++j) if (cfg.peerIPs[j]==ip) return false;
        cfg.peerIPs[n]=ip;
        if(cfg.coordinatorSlot<0)cfg.coordinatorSlot=n;
        ++cfg.humanCount;
    }
    if (cfg.humanCount<(allowSolo?1:2) || cfg.humanCount>MAX_SLOTS || !cfg.peerIPs[local] || cfg.coordinatorSlot<0 ||
        (cfg.humanCount>1 && !tokenValid)) return false;
    // Lowest connected human slot is a deterministic recovery coordinator.
    // This election is independent of the ordinary UDP packet router.
    cfg.host=local==cfg.coordinatorSlot;
    cfg.localIP=cfg.peerIPs[local];
    cfg.remoteIP=cfg.peerIPs[cfg.coordinatorSlot];
    char portText[16]={};
    DWORD plen=GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_PORT",portText,sizeof(portText));
    if(plen)
    {
        if(plen>=sizeof(portText)) return false;
        char *end=nullptr; unsigned long port=strtoul(portText,&end,10);
        if(*end || port<1024 || port>65535) return false;
        cfg.port=(unsigned short)port;
    }
    return true;
}

// Shared secret never crosses the wire. Random per-recovery challenges prevent
// replay; the tag covers the complete snapshot and the frame/CRC metadata.
struct ResyncAuth
{
    const char *key = nullptr;
    unsigned char nonce[32] = {};
    bool begin(SOCKET sock, bool host, const char *token)
    {
        key=token;
        unsigned char *mine=nonce+(host?16:0);
        unsigned char *theirs=nonce+(host?0:16);
        if (BCryptGenRandom(nullptr,mine,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0) return false;
        if (host) return resyncTransfer(sock,theirs,16,false) && resyncTransfer(sock,mine,16,true);
        return resyncTransfer(sock,mine,16,true) && resyncTransfer(sock,theirs,16,false);
    }
    bool tag(SOCKET sock, UnsignedInt domain, const UnsignedInt *words, size_t count,
             const void *data, size_t size, bool sending)
    {
        BCRYPT_ALG_HANDLE alg=nullptr; BCRYPT_HASH_HANDLE hash=nullptr;
        DWORD olen=0,returned=0;
        unsigned char digest[32]={}, received[32]={};
        bool ok=BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,BCRYPT_ALG_HANDLE_HMAC_FLAG)==0;
        if(ok) ok=BCryptGetProperty(alg,BCRYPT_OBJECT_LENGTH,(PUCHAR)&olen,sizeof(olen),&returned,0)==0 && olen>0 && olen<65536;
        std::vector<unsigned char> object(ok?olen:0);
        if(ok) ok=BCryptCreateHash(alg,&hash,object.data(),olen,(PUCHAR)key,32,0)==0;
        if(ok) ok=BCryptHashData(hash,nonce,sizeof(nonce),0)==0 &&
            BCryptHashData(hash,(PUCHAR)&domain,sizeof(domain),0)==0 &&
            BCryptHashData(hash,(PUCHAR)words,(ULONG)(count*sizeof(UnsignedInt)),0)==0;
        if(ok && size) ok=BCryptHashData(hash,(PUCHAR)data,(ULONG)size,0)==0;
        if(ok) ok=BCryptFinishHash(hash,digest,sizeof(digest),0)==0;
        if(hash) BCryptDestroyHash(hash);
        if(alg) BCryptCloseAlgorithmProvider(alg,0);
        if(!ok) return false;
        if(sending) return resyncTransfer(sock,digest,sizeof(digest),true);
        if(!resyncTransfer(sock,received,sizeof(received),false)) return false;
        unsigned char diff=0;
        for(unsigned int i=0;i<sizeof(digest);++i) diff|=digest[i]^received[i];
        return diff==0;
    }
};

static bool resyncConnect(ResyncSocket &peer, bool host, unsigned short port,
                          const PrivateLanRecoveryConfig *config,DWORD connectTimeout=15000u)
{
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(config ? (host ? config->localIP : config->remoteIP) : INADDR_LOOPBACK);
    address.sin_port = htons(port);
    if (host)
    {
        ResyncSocket listener;
        listener.value = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (listener.value == INVALID_SOCKET ||
            bind(listener.value, reinterpret_cast<sockaddr*>(&address), sizeof(address)) ||
            listen(listener.value, 1)) return false;
        fd_set readable;
        FD_ZERO(&readable); FD_SET(listener.value,&readable);
        timeval wait = { config ? 15 : 60, 0 };
        if (select(0, &readable, nullptr, nullptr, &wait) != 1) return false;
        sockaddr_in from={}; int fromLen=sizeof(from);
        peer.value = accept(listener.value, reinterpret_cast<sockaddr*>(&from), &fromLen);
        if(config && ntohl(from.sin_addr.s_addr)!=config->remoteIP) return false;
        if (peer.value == INVALID_SOCKET) return false;
    }
    else
    {
        DWORD start = GetTickCount();
        do
        {
            peer.value = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
            if (peer.value == INVALID_SOCKET) return false;
            if (config)
            {
                sockaddr_in local={}; local.sin_family=AF_INET; local.sin_addr.s_addr=htonl(config->localIP);
                if(bind(peer.value,reinterpret_cast<sockaddr*>(&local),sizeof(local))) return false;
                u_long nonblocking=1; ioctlsocket(peer.value,FIONBIO,&nonblocking);
                int connected=connect(peer.value,reinterpret_cast<sockaddr*>(&address),sizeof(address));
                if(connected)
                {
                    while (GetTickCount()-start < connectTimeout)
                    {
                        fd_set writable, failed; FD_ZERO(&writable); FD_ZERO(&failed);
                        FD_SET(peer.value,&writable); FD_SET(peer.value,&failed);
                        timeval wait={0,20000};
                        if(privateRecoveryPumpWait)privateLanRecoveryNetworkPump();
                        int ready=select(0,nullptr,&writable,&failed,&wait);
                        if(ready<0)break;
                        if(!ready)continue;
                        int error=0,len=sizeof(error);
                        if(getsockopt(peer.value,SOL_SOCKET,SO_ERROR,(char*)&error,&len)==0 && !error && FD_ISSET(peer.value,&writable))connected=0;
                        break;
                    }
                }
                nonblocking=0; ioctlsocket(peer.value,FIONBIO,&nonblocking);
                if(!connected) break;
            }
            else if (!connect(peer.value, reinterpret_cast<sockaddr*>(&address), sizeof(address))) break;
            peer.close();
            if(privateRecoveryPumpWait)privateLanRecoveryNetworkPump();
            Sleep(20);
        }
        while (GetTickCount() - start < (config ? connectTimeout : 60000u));
        if (peer.value == INVALID_SOCKET) return false;
    }
    // Clients may wait while the coordinator authenticates up to seven peers
    // sequentially. Keep sends bounded and disable Nagle for small signed records.
    DWORD timeout = config ? 60000 : 15000;
    DWORD sendTimeout=15000;
    BOOL noDelay=TRUE;
    return (!config || !setsockopt(peer.value,IPPROTO_TCP,TCP_NODELAY,(const char*)&noDelay,sizeof(noDelay))) &&
           !setsockopt(peer.value, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout)) &&
           !setsockopt(peer.value, SOL_SOCKET, SO_SNDTIMEO, (const char*)&sendTimeout, sizeof(sendTimeout));
}

// Authentication and the host choice retain their short separate timeouts.
// A populated late match can take much longer to reconstruct on a slow peer.
static constexpr DWORD PRIVATE_RESTORE_TIMEOUT_MS=180000;
static bool privateSetRestoreTimeout(SOCKET sock)
{
    DWORD timeout=PRIVATE_RESTORE_TIMEOUT_MS;
    return !setsockopt(sock,SOL_SOCKET,SO_RCVTIMEO,(const char*)&timeout,sizeof(timeout)) &&
           !setsockopt(sock,SOL_SOCKET,SO_SNDTIMEO,(const char*)&timeout,sizeof(timeout));
}
static void privateRestoreTestDelay(FILE *log,const char *variable,const char *role)
{
    if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0))return;
    char value[16]={};
    DWORD len=GetEnvironmentVariableA(variable,value,sizeof(value));
    if(!len || len>=sizeof(value))return;
    char *end=nullptr;unsigned long delay=strtoul(value,&end,10);
    if(*end || !delay || delay>60000)return;
    fprintf(log,"TEST_%s_RESTORE_DELAY_MS=%lu\n",role,delay);fflush(log);
    Sleep(delay);
}

// Exercise the bounded reload path without corrupting the authoritative state.
static bool privateTestRejectFirstRestore(FILE *log,int attempt)
{
    if(attempt!=0 || !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0) ||
       !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) ||
       !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_RETRY_RESTORE",nullptr,0))return false;
    fprintf(log,"TEST_RESTORE_FIRST_VERIFICATION_REJECTED\n");fflush(log);
    return true;
}

struct PrivateStateDiagnostic
{
    UnsignedInt parts[5]={}; // object, player, partition, AI, object-word count
    std::vector<UnsignedInt> objects;
    void collect(){
        privateLanDescribeState(parts,objects);
        parts[4]=(UnsignedInt)objects.size();
    }
};
static bool transferStateDiagnostic(SOCKET sock,ResyncAuth &auth,PrivateStateDiagnostic &d,bool sending)
{
    if(!resyncWords(sock,d.parts,5,sending))return false;
    if(d.parts[4]>131072 || d.parts[4]%2)return false;
    if(!sending)d.objects.resize(d.parts[4]);
    size_t size=d.objects.size()*sizeof(UnsignedInt);
    if(size && !resyncWords(sock,d.objects.data(),d.objects.size(),sending))return false;
    // resyncWords preserves the host-order words. The HMAC binds the complete
    // component and per-object checksums to the connection's random challenges.
    if(!auth.tag(sock,5,d.parts,5,d.objects.data(),size,sending))return false;
    if(!sending)for(size_t i=2;i<d.objects.size();i+=2)if(d.objects[i]<=d.objects[i-2])return false;
    return true;
}
static std::string privateDiagnosticPlayer(int slot)
{
    char prefix[32];snprintf(prefix,sizeof(prefix),"Slot %d",slot+1);
    std::string label=prefix;
    const UnicodeString name=TheNetwork->getPlayerName(slot);
    if(name.isEmpty())return label;
    label+=" [";
    const wchar_t *p=name.str();
    for(int i=0;p[i] && i<32;++i){
        const unsigned c=(unsigned)p[i];
        if(c>=32 && c<=126 && c!='\\' && c!=']')label+=(char)c;
        else{char escaped[12];snprintf(escaped,sizeof(escaped),"\\u%04X",c);label+=escaped;}
    }
    label+="]";
    return label;
}
static void appendStateDiagnostic(std::string &report,int slot,int referenceSlot,UnsignedInt hostCRC,UnsignedInt hostRNG,
                                  UnsignedInt peerCRC,UnsignedInt peerRNG,const PrivateStateDiagnostic &host,
                                  const PrivateStateDiagnostic &peer)
{
    if(hostCRC==peerCRC && hostRNG==peerRNG)return;
    const std::string prefix=privateDiagnosticPlayer(slot)+" vs "+privateDiagnosticPlayer(referenceSlot)+": ";
    report+=prefix;
    bool any=false;
    auto add=[&](const char *name){if(any)report+=", ";report+=name;any=true;};
    if(hostRNG!=peerRNG)add("random number state");
    const char *labels[]={"objects/units/structures","player state","partition/pathfinding","AI state"};
    for(int i=0;i<4;++i)if(host.parts[i]!=peer.parts[i])add(labels[i]);
    if(!any)add("combined checksum (component not isolated)");
    if(host.parts[0]!=peer.parts[0]){
        size_t a=0,b=0;UnsignedInt id=0;
        while(a<host.objects.size() && b<peer.objects.size()){
            if(host.objects[a]!=peer.objects[b]){id=min(host.objects[a],peer.objects[b]);break;}
            if(host.objects[a+1]!=peer.objects[b+1]){id=host.objects[a];break;}
            a+=2;b+=2;
        }
        if(!id && a<host.objects.size())id=host.objects[a];
        if(!id && b<peer.objects.size())id=peer.objects[b];
        if(id){char obj[80];snprintf(obj,sizeof(obj)," (first differing object ID %u)",id);report+=obj;}
    }
    report+="\n";
}
// Record the selected donor versus the actual restored state on a failed load.
// This is local diagnostics only: never change state or accept a bad checksum.
static void privateLogReloadDifference(FILE *log,const PrivateStateDiagnostic &expected)
{
    try{
        PrivateStateDiagnostic actual;actual.collect();
        const char *names[]={"objects","players","partition","AI"};
        for(int i=0;i<4;++i)
            fprintf(log,"PRIVATE_LAN_RESTORE_COMPONENT name=%s expected=%08X actual=%08X match=%d\n",
                names[i],expected.parts[i],actual.parts[i],(int)(expected.parts[i]==actual.parts[i]));
        size_t a=0,b=0;unsigned changes=0;
        while(a+1<expected.objects.size() || b+1<actual.objects.size()){
            const bool hasExpected=a+1<expected.objects.size(),hasActual=b+1<actual.objects.size();
            const bool takeExpected=hasExpected && (!hasActual || expected.objects[a]<=actual.objects[b]);
            const bool takeActual=hasActual && (!hasExpected || actual.objects[b]<=expected.objects[a]);
            const UnsignedInt id=takeExpected?expected.objects[a]:actual.objects[b];
            const UnsignedInt before=takeExpected?expected.objects[a+1]:0;
            const UnsignedInt after=takeActual?actual.objects[b+1]:0;
            if(!takeExpected || !takeActual || before!=after){
                if(changes<64){
                    const Object *obj=TheGameLogic->findObjectByID((ObjectID)id);
                    fprintf(log,"PRIVATE_LAN_RESTORE_OBJECT id=%u template=%s expected_present=%d actual_present=%d expected=%08X actual=%08X\n",
                        id,obj?obj->getTemplate()->getName().str():"missing",(int)takeExpected,(int)takeActual,before,after);
                }
                ++changes;
            }
            if(takeExpected)a+=2;
            if(takeActual)b+=2;
        }
        fprintf(log,"PRIVATE_LAN_RESTORE_OBJECT_CHANGES total=%u logged=%u\n",changes,changes>64?64:changes);
    }catch(...){fprintf(log,"PRIVATE_LAN_RESTORE_DIAGNOSTIC_FAILED\n");}
    fflush(log);
}

static void showPrivateDiagnostic(FILE *log,const std::string &report)
{
    fprintf(log,"PRIVATE_LAN_DIAGNOSTIC_BEGIN\n%sPRIVATE_LAN_DIAGNOSTIC_END\n",report.c_str());fflush(log);
    if(!TheGlobalData->m_headless && TheInGameUI){
        size_t start=0;
        while(start<report.size()){
            size_t end=report.find('\n',start);if(end==std::string::npos)end=report.size();
            UnicodeString line;line.translate(AsciiString(report.substr(start,end-start).c_str()));TheInGameUI->message(line);
            start=end+1;
        }
    }
}
static bool transferPrivateDiagnostic(SOCKET sock,ResyncAuth &auth,std::string &report,bool sending)
{
    UnsignedInt length=sending?(UnsignedInt)report.size():0;
    if(!resyncWords(sock,&length,1,sending)||!length||length>4096)return false;
    if(!sending)report.resize(length);
    if(!resyncTransfer(sock,&report[0],length,sending)||!auth.tag(sock,6,&length,1,report.data(),length,sending))return false;
    if(!sending)for(unsigned char c:report)if(c!='\n'&&(c<32||c>126))return false;
    return true;
}

enum PrivateRecoveryChoice : UnsignedInt { PRIVATE_RETRY=0, PRIVATE_KICK=1, PRIVATE_ABORT=2, PRIVATE_ROLLBACK=3 };
static UnsignedInt privateRosterMask(const PrivateLanRecoveryConfig &cfg)
{
    UnsignedInt mask=0;
    for(int n=0;n<MAX_SLOTS;++n)if(cfg.peerIPs[n])mask|=1u<<n;
    return mask;
}

// Trusted private LAN peers independently compute the strict majority at the
// exact stalled frame from the coordinator's authenticated vote table.
static constexpr int PRIVATE_VOTE_WORDS=4+3*MAX_SLOTS;
static UnsignedInt *privateVote(UnsignedInt *table,int slot){return table+4+3*slot;}
static const UnsignedInt *privateVote(const UnsignedInt *table,int slot){return table+4+3*slot;}
static bool privateVoteEqual(const UnsignedInt *a,const UnsignedInt *b){return a[0]==b[0] && a[1]==b[1] && a[2]==b[2];}
struct PrivateAuthority
{
    int donor=-1;
    int agreeing=0;
    int outlier=-1;
    bool twoPlayerFallback=false;
};
static PrivateAuthority privateSelectAuthority(const UnsignedInt *table,int humans)
{
    PrivateAuthority result;
    const UnsignedInt roster=table[3];
    for(int n=0;n<MAX_SLOTS;++n){
        if(!(roster&(1u<<n)))continue;
        int count=0;
        for(int k=0;k<MAX_SLOTS;++k)
            if((roster&(1u<<k)) && privateVoteEqual(privateVote(table,n),privateVote(table,k)))++count;
        if(count>humans/2){
            result.donor=n;result.agreeing=count;
            if(humans-count==1)for(int k=0;k<MAX_SLOTS;++k)
                if((roster&(1u<<k)) && !privateVoteEqual(privateVote(table,n),privateVote(table,k)))result.outlier=k;
            return result;
        }
    }
    // Retain existing two-player host fallback (no independent majority).
    if(humans==2){for(int n=0;n<MAX_SLOTS;++n)if(roster&(1u<<n)){result.donor=n;result.agreeing=1;result.twoPlayerFallback=true;break;}}
    return result;
}
// Only the lowest occupied slot in each equal-state group is a valid donor.
static PrivateAuthority privateManualAuthority(const UnsignedInt *table,int donor)
{
    PrivateAuthority result;
    const UnsignedInt roster=table[3];
    if(donor<0 || donor>=MAX_SLOTS || !(roster&(1u<<donor)))return result;
    for(int n=0;n<MAX_SLOTS;++n){
        if(!(roster&(1u<<n)) || !privateVoteEqual(privateVote(table,donor),privateVote(table,n)))continue;
        if(n<donor)return PrivateAuthority();
        ++result.agreeing;
    }
    result.donor=donor;
    return result;
}
static void privateLogManualAuthority(FILE *log,const PrivateAuthority &authority,int humans)
{
    fprintf(log,"PRIVATE_LAN_MANUAL_AUTHORITY donor=%d votes=%d total=%d\n",authority.donor,authority.agreeing,humans);fflush(log);
}
// Try the selected donor first, then surviving backups ranked by their original
// vote group's support. A failed majority copy does not immediately select an
// outlier. Stable slot ordering lets every peer independently verify the plan.
static int privateCandidateOrder(const UnsignedInt *table,UnsignedInt survivors,
                                 UnsignedInt available,int primary,int *donors)
{
    UnsignedInt remaining=available&survivors&table[3];
    int count=0;
    if(primary>=0 && primary<MAX_SLOTS && (remaining&(1u<<primary))){
        donors[count++]=primary;remaining&=~(1u<<primary);
    }
    while(remaining){
        int best=-1,bestVotes=-1;
        for(int n=0;n<MAX_SLOTS;++n)if(remaining&(1u<<n)){
            int votes=0;
            for(int k=0;k<MAX_SLOTS;++k)if((survivors&(1u<<k)) &&
                privateVoteEqual(privateVote(table,n),privateVote(table,k)))++votes;
            if(votes>bestVotes){best=n;bestVotes=votes;}
        }
        donors[count++]=best;remaining&=~(1u<<best);
    }
    return count;
}
static bool privateVoteWire(SOCKET sock,ResyncAuth &auth,UnsignedInt *table,bool sending)
{
    return resyncWords(sock,table,PRIVATE_VOTE_WORDS,sending) &&
        auth.tag(sock,10,table,PRIVATE_VOTE_WORDS,nullptr,0,sending);
}
static bool privateValidateVotes(const PrivateLanRecoveryConfig &cfg,UnsignedInt frame,const UnsignedInt *table,
                                 UnsignedInt crc,UnsignedInt rng,UnsignedInt counter)
{
    if(table[0]!=RECOVERY_MAGIC || table[1]!=RECOVERY_PROTOCOL || table[2]!=frame || table[3]!=privateRosterMask(cfg))return false;
    int count=0;
    for(int n=0;n<MAX_SLOTS;++n){
        const UnsignedInt *vote=privateVote(table,n);
        if(table[3]&(1u<<n)){++count;if(!vote[2])return false;}
        else if(vote[0]||vote[1]||vote[2])return false;
    }
    const UnsignedInt local[3]={crc,rng,counter};
    return count==cfg.humanCount && privateVoteEqual(privateVote(table,cfg.localSlot),local);
}
static void privateLogAuthority(FILE *log,const PrivateAuthority &authority,int humans)
{
    fprintf(log,"PRIVATE_LAN_AUTHORITY donor=%d votes=%d total=%d outlier=%d two_player_fallback=%d\n",
        authority.donor,authority.agreeing,humans,authority.outlier,(int)authority.twoPlayerFallback);fflush(log);
}
static bool privateReadSnapshot(const AsciiString &path,UnsignedInt frame,UnsignedInt crc,UnsignedInt rng,std::vector<unsigned char> &data,UnsignedInt *header)
{
    FILE *file=fopen(path.str(),"rb");
    if(!file)return false;
    if(fseek(file,0,SEEK_END)){fclose(file);return false;}
    long size=ftell(file);
    if(size<=0 || (unsigned long)size>RECOVERY_LIMIT || fseek(file,0,SEEK_SET)){fclose(file);return false;}
    data.resize((size_t)size);
    bool ok=fread(data.data(),1,data.size(),file)==data.size();fclose(file);
    if(!ok)return false;
    CRC check;check.computeCRC(data.data(),(Int)data.size());
    const UnsignedInt values[7]={RECOVERY_MAGIC,RECOVERY_PROTOCOL,frame,crc,rng,(UnsignedInt)data.size(),check.get()};
    memcpy(header,values,sizeof(values));
    return true;
}
static bool privateCreateSnapshot(FILE *log,const char *name,UnsignedInt frame,UnsignedInt crc,UnsignedInt rng,
                                  UnsignedInt counter,AsciiString &path,std::vector<unsigned char> &data,UnsignedInt *header)
{
    // Isolated graphical regression: simulate a disabled tint whose status bit
    // was cleared before the draw update, plus active and finite tint controls.
    if(!TheGlobalData->m_headless && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0) &&
       GetEnvironmentVariableA("GENERALS_RESYNC_TEST_TINT_RESTORE",nullptr,0)){
        Drawable *vehicles[3]={};
        for(Drawable *d=TheGameClient->firstDrawable();d;d=d->getNextDrawable()){
            Object *o=d->getObject();
            if(!o || !o->isKindOf(KINDOF_VEHICLE) || o->isDisabled() || o->isEffectivelyDead())continue;
            for(int i=0;i<3;++i){
                if(!vehicles[i] || o->getID()<vehicles[i]->getObject()->getID()){
                    for(int j=2;j>i;--j)vehicles[j]=vehicles[j-1];
                    vehicles[i]=d;break;
                }
            }
        }
        if(!vehicles[0] || !vehicles[1] || !vehicles[2]){
            fprintf(log,"TINT_FIXTURE_NOT_ENOUGH_VEHICLES\n");fflush(log);return false;
        }
        const RGBColor grey={-0.5f,-0.5f,-0.5f};
        for(int i=0;i<3;++i){
            Drawable *d=vehicles[i];
            d->clearTintStatus(TINT_STATUS_DISABLED);
            if(i==1)d->setTintStatus(TINT_STATUS_DISABLED);
            d->colorFlash(&grey,30,1,i==2?45:SUSTAIN_INDEFINITELY);
            fprintf(log,"TINT_FIXTURE object=%u mode=%d pending=%d tint=%d\n",
                (unsigned)d->getObject()->getID(),i,d->getColorTintEnvelope()->hasPendingStatusTint(grey),
                d->testTintStatus(TINT_STATUS_DISABLED));
        }
        fflush(log);
    }
    const DWORD saveStarted=GetTickCount();
    const SaveResult saved=TheGameState->saveGame(name,UnicodeString(L"Live peer checkpoint"),SAVE_FILE_TYPE_NORMAL);
    fprintf(log,"PRIVATE_LAN_STAGE_TIMING stage=save elapsed_ms=%lu\n",(unsigned long)(GetTickCount()-saveStarted));fflush(log);
    const UnsignedInt savedCRC=TheGameLogic->getCRC(CRC_RECALC),savedRNG=GetGameLogicRandomSeedCRC();
    fprintf(log,"PRIVATE_LAN_SAVE_RESULT code=%d frame=%u crc=%08X rng=%08X\n",(int)saved.saveCode,TheGameLogic->getFrame(),savedCRC,savedRNG);fflush(log);
    if(saved.saveCode!=SC_OK || TheGameLogic->getFrame()!=frame || savedCRC!=crc || savedRNG!=rng ||
       (UnsignedInt)TheGameLogic->getObjectIDCounter()!=counter)return false;
    path=TheGameState->getSaveGamePathForRead(saved.filename);
    return privateReadSnapshot(path,frame,crc,rng,data,header);
}
static bool privateSnapshotWire(FILE *log,SOCKET sock,ResyncAuth &auth,UnsignedInt domain,UnsignedInt *header,
                               std::vector<unsigned char> &data,UnsignedInt frame,UnsignedInt crc,UnsignedInt rng,bool sending)
{
    // Wire envelope authenticates both the transmitted bytes and the original
    // snapshot size/CRC. Never allocate or inflate beyond RECOVERY_LIMIT.
    // On incompressible input or codec failure, send the original bytes.
    UnsignedInt words[9]={};
    std::vector<unsigned char> compressed;
    unsigned char *payload=nullptr;
    DWORD codecMs=0;
    if(sending){
        if(data.empty() || data.size()>RECOVERY_LIMIT || data.size()!=header[5]) return false;
        memcpy(words,header,7*sizeof(UnsignedInt));
        words[7]=0;words[8]=header[5];payload=data.data();
        const DWORD started=GetTickCount();
        compressed.resize(data.size());
        uLongf size=(uLongf)compressed.size();
        if(compress2(compressed.data(),&size,data.data(),(uLong)data.size(),Z_BEST_SPEED)==Z_OK && size>0 && size<data.size()){
            words[7]=1;words[8]=(UnsignedInt)size;payload=compressed.data();
        }
        codecMs=GetTickCount()-started;
    }
    if(!resyncWords(sock,words,9,sending) || words[0]!=RECOVERY_MAGIC || words[1]!=RECOVERY_PROTOCOL ||
       words[2]!=frame || words[3]!=crc || words[4]!=rng || !words[5] || words[5]>RECOVERY_LIMIT ||
       words[7]>1 || !words[8] || words[8]>words[5] ||
       (words[7]==0 && words[8]!=words[5]) || (words[7]==1 && words[8]>=words[5]))return false;
    if(!sending){
        memcpy(header,words,7*sizeof(UnsignedInt));
        if(words[7]){compressed.resize(words[8]);payload=compressed.data();}
        else{data.resize(words[5]);payload=data.data();}
    }
    const DWORD transferStart=GetTickCount();
    if(!resyncTransfer(sock,payload,words[8],sending,true) ||
       !auth.tag(sock,domain,words,9,payload,words[8],sending))return false;
    const DWORD transferMs=GetTickCount()-transferStart;
    if(!sending && words[7]){
        const DWORD started=GetTickCount();
        data.resize(words[5]);
        uLongf size=(uLongf)data.size();
        if(uncompress(data.data(),&size,payload,(uLong)words[8])!=Z_OK || size!=words[5])return false;
        codecMs=GetTickCount()-started;
    }
    CRC check;check.computeCRC(data.data(),(Int)data.size());
    const bool valid=check.get()==words[6];
    fprintf(log,"PRIVATE_LAN_TRANSFER_TIMING direction=%s raw_bytes=%u wire_bytes=%u codec=%u codec_ms=%lu transfer_ms=%lu valid=%d\n",
        sending?"send":"receive",words[5],words[8],words[7],(unsigned long)codecMs,(unsigned long)transferMs,(int)valid);fflush(log);
    return valid;
}
static bool privateWriteReceivedSnapshot(const std::vector<unsigned char> &data,AsciiString &path)
{
    path=TheGlobalData->getPath_UserData();path.concat("resync-received.sav");
    FILE *file=fopen(path.str(),"wb");if(!file)return false;
    bool ok=fwrite(data.data(),1,data.size(),file)==data.size();
    return fclose(file)==0 && ok;
}

// Two independent bounded candidates. Each authenticated entry binds an
// outside-update checkpoint and its exact executed journal to this roster.
static constexpr int PRIVATE_HISTORY_ENTRY_WORDS=13;
static constexpr int PRIVATE_HISTORY_SLOTS=2;
static constexpr int PRIVATE_HISTORY_WORDS=PRIVATE_HISTORY_ENTRY_WORDS*PRIVATE_HISTORY_SLOTS;
static constexpr int PRIVATE_HISTORY_TABLE_WORDS=4+MAX_SLOTS*PRIVATE_HISTORY_WORDS;
static UnsignedInt privateCheckpointMetadata[PRIVATE_HISTORY_SLOTS][5]={};
static UnsignedInt privateCheckpointIntegrity[PRIVATE_HISTORY_SLOTS][8]={};
// Worker accesses only immutable serialized bytes, ordinary Win32 handles and
// CNG. No AsciiString, game allocator, game objects, or simulation calls.
struct PrivatePendingCheckpoint {
    HANDLE thread=nullptr;
    ~PrivatePendingCheckpoint(){if(thread){WaitForSingleObject(thread,INFINITE);CloseHandle(thread);}}
    std::vector<unsigned char> bytes;
    std::string path,logPath,tempPath,autoPath;
    char matchRules[65]={},matchSetup[65]={},matchId[33]={},matchIdentities[65]={};int matchSeed=0;
    char workerFailureStage[64]={};
    UnsignedInt metadata[5]={},digest[8]={};
    DWORD started=0,captureMs=0,workerMs=0,workerLastError=0;
    bool success=false,corrupt=false,autoSuccess=false,automatic=false;
};
static PrivatePendingCheckpoint privatePending[PRIVATE_HISTORY_SLOTS];
// Keep two complete rolling autosaves per original match. Never remove
// manually exported checkpoints, and keep the just-published pair even if
// the local clock changed.
static void privateTrimAutoSaves(const std::string &current,const char *matchId){
    if(strlen(matchId)!=32 || current.empty())return;
    const size_t slash=current.find_last_of("\\/");
    if(slash==std::string::npos)return;
    const std::string dir=current.substr(0,slash+1),prefix=std::string("private-autosave-")+matchId+"-";
    WIN32_FIND_DATAA data={};HANDLE files=FindFirstFileA((dir+prefix+"*.sav.txt").c_str(),&data);
    if(files==INVALID_HANDLE_VALUE)return;
    struct Entry{std::string path;ULONGLONG time;};
    std::vector<Entry> valid;
    do{
        std::string name=data.cFileName;
        if((data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) || name.compare(0,prefix.size(),prefix) ||
           name.size()<prefix.size()+8 || name.substr(name.size()-8)!=".sav.txt")continue;
        std::string path=dir+name.substr(0,name.size()-4);
        if(GetFileAttributesA(path.c_str())==INVALID_FILE_ATTRIBUTES)continue;
        // Only remove sidecars that actually identify the same match.
        FILE *f=fopen((path+".txt").c_str(),"rb");if(!f)continue;
        char raw[2048]={};size_t n=fread(raw,1,sizeof(raw)-1,f);fclose(f);
        const std::string marker=std::string("\nmatch_id=")+matchId;
        if(!n || !strstr(raw,marker.c_str()))continue;
        ULARGE_INTEGER ft={};ft.LowPart=data.ftLastWriteTime.dwLowDateTime;ft.HighPart=data.ftLastWriteTime.dwHighDateTime;
        valid.push_back({path,ft.QuadPart});
    }while(FindNextFileA(files,&data));
    FindClose(files);
    std::sort(valid.begin(),valid.end(),[](const Entry &a,const Entry &b){return a.time>b.time;});
    unsigned retained=1;
    for(const auto &entry:valid){
        if(entry.path==current)continue;
        if(retained<2){++retained;continue;}
        if(DeleteFileA(entry.path.c_str()))DeleteFileA((entry.path+".txt").c_str());
    }
}
static bool privateWriteNewCheckpointFile(const std::string &path,const void *data,DWORD bytes){
    const std::string temp=path+".pending";
    HANDLE file=CreateFileA(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    DWORD n=0;bool ok=WriteFile(file,data,bytes,&n,nullptr) && n==bytes && FlushFileBuffers(file);
    CloseHandle(file);ok=ok && MoveFileExA(temp.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH)!=0;
    if(!ok)DeleteFileA(temp.c_str());return ok;
}
static bool privatePublishAutoSave(PrivatePendingCheckpoint &job){
    if(job.autoPath.empty() || !job.matchId[0] || job.corrupt)return false;
    // Reuse the already captured bytes; no second game-state serialization.
    if(!privateWriteNewCheckpointFile(job.autoPath,job.bytes.data(),(DWORD)job.bytes.size()))return false;
    char digest[65]={};
    const unsigned char *hash=reinterpret_cast<const unsigned char*>(job.digest);
    for(int i=0;i<32;++i)snprintf(digest+2*i,3,"%02x",hash[i]);
    char meta[2048]={};
    int size=snprintf(meta,sizeof(meta),"type=LOCAL_PEER_CHECKPOINT_ONLY\nframe=%u\ncrc=%08X\nrng=%08X\nobject_counter=%u\nroster_mask=%02X\nbytes=%zu\nsha256=%s\nrules_sha256=%s\nsetup_sha256=%s\nseed=%d\nmatch_id=%s\nidentity_roster_sha256=%s\n",
        job.metadata[0],job.metadata[1],job.metadata[2],job.metadata[3],job.metadata[4],job.bytes.size(),digest,
        job.matchRules,job.matchSetup,job.matchSeed,job.matchId,job.matchIdentities);
    const bool ok=size>0 && (unsigned)size<sizeof(meta) && privateWriteNewCheckpointFile(job.autoPath+".txt",meta,(DWORD)size);
    if(!ok){DeleteFileA(job.autoPath.c_str());return false;}
    privateTrimAutoSaves(job.autoPath,job.matchId);return true;
}
static DWORD WINAPI privateCheckpointWorker(LPVOID arg)
{
    auto &job=*static_cast<PrivatePendingCheckpoint*>(arg);
    const DWORD start=GetTickCount();
    job.workerLastError=0;
    strncpy(job.workerFailureStage,"bcrypt_provider",sizeof(job.workerFailureStage)-1);
    BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;
    DWORD objectSize=0,returned=0;
    bool ok=BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)==0;
    if(!ok)job.workerLastError=GetLastError();
    if(ok)strncpy(job.workerFailureStage,"bcrypt_object_property",sizeof(job.workerFailureStage)-1);
    if(ok)ok=BCryptGetProperty(alg,BCRYPT_OBJECT_LENGTH,(PUCHAR)&objectSize,sizeof(objectSize),&returned,0)==0 &&
             objectSize && objectSize<65536;
    if(!ok&&job.workerLastError==0)job.workerLastError=GetLastError();
    if(ok)strncpy(job.workerFailureStage,"bcrypt_heap_alloc",sizeof(job.workerFailureStage)-1);
    PUCHAR object=ok?static_cast<PUCHAR>(HeapAlloc(GetProcessHeap(),0,objectSize)):nullptr;
    if(ok&&!object){job.workerLastError=GetLastError();ok=false;}
    strncpy(job.workerFailureStage,"bcrypt_hash_create",sizeof(job.workerFailureStage)-1);
    if(ok)ok=object && BCryptCreateHash(alg,&hash,object,objectSize,nullptr,0,0)==0;
    if(!ok&&job.workerLastError==0)job.workerLastError=GetLastError();
    strncpy(job.workerFailureStage,"bcrypt_hash_data",sizeof(job.workerFailureStage)-1);
    if(ok)ok=BCryptHashData(hash,const_cast<PUCHAR>(job.bytes.data()),static_cast<ULONG>(job.bytes.size()),0)==0 &&
             BCryptFinishHash(hash,(PUCHAR)job.digest,32,0)==0;
    if(!ok&&job.workerLastError==0)job.workerLastError=GetLastError();
    if(hash)BCryptDestroyHash(hash);
    if(object)HeapFree(GetProcessHeap(),0,object);
    if(alg)BCryptCloseAlgorithmProvider(alg,0);
    HANDLE file=INVALID_HANDLE_VALUE;
    strncpy(job.workerFailureStage,"create_file",sizeof(job.workerFailureStage)-1);
    if(ok){
        file=CreateFileA(job.tempPath.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        ok=file!=INVALID_HANDLE_VALUE;
        if(!ok)job.workerLastError=GetLastError();
    }
    strncpy(job.workerFailureStage,"write_file",sizeof(job.workerFailureStage)-1);
    if(ok){
        DWORD written=0;
        ok=WriteFile(file,job.bytes.data(),static_cast<DWORD>(job.bytes.size()),&written,nullptr) &&
           written==job.bytes.size();
        if(!ok)job.workerLastError=GetLastError();
        if(ok)ok=FlushFileBuffers(file)!=0;
        if(!ok)job.workerLastError=GetLastError();
        if(ok)strncpy(job.workerFailureStage,"move_file",sizeof(job.workerFailureStage)-1);
    }
    if(file!=INVALID_HANDLE_VALUE){
        strncpy(job.workerFailureStage,"close_file",sizeof(job.workerFailureStage)-1);
        if(!CloseHandle(file)){ok=false;job.workerLastError=GetLastError();}
    }
    if(ok){
        strncpy(job.workerFailureStage,"move_file",sizeof(job.workerFailureStage)-1);
        ok=MoveFileExA(job.tempPath.c_str(),job.path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
        if(!ok)job.workerLastError=GetLastError();
    }
    if(!ok)DeleteFileA(job.tempPath.c_str());
    if(ok && !job.autoPath.empty()){
        strncpy(job.workerFailureStage,"publish_auto_save",sizeof(job.workerFailureStage)-1);
        try{job.autoSuccess=privatePublishAutoSave(job);}catch(...){job.autoSuccess=false;}
        if(!job.autoSuccess)job.workerLastError=GetLastError();
    }
    if(ok)strncpy(job.workerFailureStage,"complete",sizeof(job.workerFailureStage)-1);
    job.workerMs=GetTickCount()-start;job.success=ok;
    return 0;
}
// Publish only complete, verified snapshots; a pending slot is never offered
// during consensus. A recovery may wait (already paused), normal play never does.
static void privateFinishCheckpoint(int index,bool wait,bool publish)
{
    auto &job=privatePending[index];
    if(!job.thread)return;
    if(WaitForSingleObject(job.thread,wait?INFINITE:0)!=WAIT_OBJECT_0)return;
    CloseHandle(job.thread);job.thread=nullptr;
    bool ok=job.success && publish;
    if(ok){
        memcpy(privateCheckpointMetadata[index],job.metadata,sizeof(job.metadata));
        memcpy(privateCheckpointIntegrity[index],job.digest,sizeof(job.digest));
        if(job.corrupt){
            FILE *bad=fopen(job.path.c_str(),"r+b");bool altered=false;
            if(bad && fseek(bad,16,SEEK_SET)==0){
                int byte=fgetc(bad);altered=byte!=EOF && fseek(bad,16,SEEK_SET)==0 && fputc(byte^1,bad)!=EOF;
            }
            if(bad && fclose(bad)!=0)altered=false;
            if(FILE *log=fopen(job.logPath.c_str(),"a")){
                fprintf(log,"PERIODIC_CHECKPOINT_TEST_CORRUPTED slot=%d frame=%u ok=%d\n",index,job.metadata[0],(int)altered);
                fclose(log);
            }
            if(!altered)TheGameEngine->setQuitting(TRUE);
        }
    }else if(publish)privateDiscardPeriodicJournal(index);
    if(publish){
        if(FILE *log=fopen(job.logPath.c_str(),"a")){
            fprintf(log,"PERIODIC_CHECKPOINT_%s slot=%d frame=%u crc=%08X rng=%08X counter=%u roster=%02X elapsed_ms=%lu worker_ms=%lu end_to_end_ms=%lu\n",
                ok?"PASS":"FAILED",index,job.metadata[0],job.metadata[1],job.metadata[2],job.metadata[3],job.metadata[4],
                (unsigned long)job.captureMs,(unsigned long)job.workerMs,(unsigned long)(GetTickCount()-job.started));
            fclose(log);
        }
    }
    if(publish && !job.autoPath.empty()){
        if(FILE *log=fopen(job.logPath.c_str(),"a")){
            fprintf(log,"CRASH_AUTOSAVE_%s frame=%u path=%s\n",job.autoSuccess?"PASS":"FAILED",job.metadata[0],job.autoPath.c_str());fclose(log);
        }
    }
    if(publish){
        PrivateLanRecoveryConfig diagCfg;
        privateLanConfig(diagCfg);
        char detail[512]={};
        snprintf(detail,sizeof(detail),
                 "checkpoint_type=PERIODIC_RECOVERY_CHECKPOINT identifier=%s result=%s slot=%d frame=%u crc=%08X rng=%08X counter=%u snapshot_bytes=%zu capture_ms=%lu worker_ms=%lu worker_stage=%s worker_last_error=%lu",
                 job.path.empty()? "unknown":job.path.c_str(),ok?"PASS":"FAILED",index,job.metadata[0],job.metadata[1],job.metadata[2],
                 job.metadata[3],job.bytes.size(),(unsigned long)job.captureMs,(unsigned long)job.workerMs,
                 job.workerFailureStage[0]?job.workerFailureStage:"none",(unsigned long)job.workerLastError);
        privateCheckpointDiagnostic("PERIODIC_RECOVERY_CHECKPOINT",job.path.empty()?nullptr:job.path.c_str(),
                                   diagCfg,job.metadata[0],detail);
    }
    // All allocation and destruction of the buffer occurs on the game thread.
    job=PrivatePendingCheckpoint();
}

static NetworkInterface *privatePeriodicNetwork=nullptr;
static UnsignedInt privatePeriodicFrame=0,privatePeriodicRoster=0;
static bool privatePeriodicEnabled()
{
    return !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0) ||
           GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PERIODIC",nullptr,0);
}
static const char *privateHistorySaveName(int slot)
{
    if(!privatePeriodicEnabled())return "resync-periodic.sav";
    return slot==0?"resync-periodic-0.sav":"resync-periodic-1.sav";
}
static const char *privateHistoryJournalName(int slot)
{
    if(!privatePeriodicEnabled())return "private-command-journal.bin";
    return slot==0?"private-command-journal-0.bin":"private-command-journal-1.bin";
}
static void privateResetPeriodicHistory()
{
    for(int i=0;i<PRIVATE_HISTORY_SLOTS;++i){privateFinishCheckpoint(i,true,false);privateDiscardPeriodicJournal(i);}
    memset(privateCheckpointMetadata,0,sizeof(privateCheckpointMetadata));
    memset(privateCheckpointIntegrity,0,sizeof(privateCheckpointIntegrity));
    privatePeriodicNetwork=nullptr;privatePeriodicFrame=privatePeriodicRoster=0;
}
static UnsignedInt *privateHistoryRow(UnsignedInt *table,int slot){return table+4+slot*PRIVATE_HISTORY_WORDS;}
static const UnsignedInt *privateHistoryRow(const UnsignedInt *table,int slot){return table+4+slot*PRIVATE_HISTORY_WORDS;}
static UnsignedInt *privateHistoryEntry(UnsignedInt *row,int slot){return row+slot*PRIVATE_HISTORY_ENTRY_WORDS;}
static const UnsignedInt *privateHistoryEntry(const UnsignedInt *row,int slot){return row+slot*PRIVATE_HISTORY_ENTRY_WORDS;}
static bool privateHistoryNonzero(const UnsignedInt *row,int count)
{
    for(int i=0;i<count;++i)if(row[i])return true;
    return false;
}
// SHA-256 of a bounded file, streamed so a populated checkpoint does not
// require another complete allocation just to verify its local disk copy.
static bool privateHistoryDigest(const AsciiString &path,UnsignedInt *result,UnsignedInt limit=4194320)
{
    FILE *file=fopen(path.str(),"rb");if(!file)return false;
    if(fseek(file,0,SEEK_END)){fclose(file);return false;}
    const long length=ftell(file);
    if(length<16 || (UnsignedInt)length>limit || fseek(file,0,SEEK_SET)){fclose(file);return false;}
    BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;
    DWORD lengthObject=0,returned=0;
    bool ok=BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)==0;
    if(ok)ok=BCryptGetProperty(alg,BCRYPT_OBJECT_LENGTH,(PUCHAR)&lengthObject,sizeof(lengthObject),&returned,0)==0 &&
             lengthObject && lengthObject<65536;
    std::vector<unsigned char> object(ok?lengthObject:0);
    if(ok)ok=BCryptCreateHash(alg,&hash,object.data(),lengthObject,nullptr,0,0)==0;
    unsigned char chunk[32768];
    long remaining=length;
    while(ok && remaining){
        const size_t n=remaining>(long)sizeof(chunk)?sizeof(chunk):(size_t)remaining;
        ok=fread(chunk,1,n,file)==n && BCryptHashData(hash,chunk,(ULONG)n,0)==0;
        remaining-=(long)n;
    }
    if(ok)ok=fgetc(file)==EOF && feof(file) && !ferror(file) &&
             BCryptFinishHash(hash,(PUCHAR)result,32,0)==0;
    if(fclose(file)!=0)ok=false;
    if(hash)BCryptDestroyHash(hash);
    if(alg)BCryptCloseAlgorithmProvider(alg,0);
    return ok;
}
static bool privateCheckpointIntact(int index)
{
    if(index<0 || index>=PRIVATE_HISTORY_SLOTS || !privateHistoryNonzero(privateCheckpointIntegrity[index],8))return false;
    AsciiString name(privateHistorySaveName(index));
    AsciiString path=TheGameState->getSaveGamePathForRead(name);
    UnsignedInt digest[8]={};
    return privateHistoryDigest(path,digest,RECOVERY_LIMIT) &&
           !memcmp(digest,privateCheckpointIntegrity[index],sizeof(digest));
}
static bool privateHistoryRecordWire(SOCKET sock,ResyncAuth &auth,UnsignedInt *record,bool send)
{
    return resyncWords(sock,record,PRIVATE_HISTORY_WORDS,send) &&
           auth.tag(sock,12,record,PRIVATE_HISTORY_WORDS,nullptr,0,send);
}
static bool privateHistoryTableWire(SOCKET sock,ResyncAuth &auth,UnsignedInt *table,bool send)
{
    return resyncWords(sock,table,PRIVATE_HISTORY_TABLE_WORDS,send) &&
           auth.tag(sock,13,table,PRIVATE_HISTORY_TABLE_WORDS,nullptr,0,send);
}
static bool privateValidateJournalFile(const AsciiString &path,UnsignedInt first,UnsignedInt target);
static void privateLocalHistory(FILE *log,const PrivateLanRecoveryConfig &cfg,UnsignedInt target,UnsignedInt *row)
{
    for(int i=0;i<PRIVATE_HISTORY_SLOTS;++i)privateFinishCheckpoint(i,true,true);
    memset(row,0,PRIVATE_HISTORY_WORDS*sizeof(UnsignedInt));
    const UnsignedInt roster=privateRosterMask(cfg);
    const bool periodic=privatePeriodicEnabled();
    if(!periodic && (!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0) ||
                    !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LIVE_ROLLBACK",nullptr,0)))return;
    for(int i=0;i<(periodic?PRIVATE_HISTORY_SLOTS:1);++i){
        auto *entry=privateHistoryEntry(row,i);
        const auto *meta=privateCheckpointMetadata[i];
        if(!meta[0] || meta[0]>=target || target-meta[0]>10000 || meta[4]!=roster)continue;
        if(!privateCheckpointIntact(i)){
            fprintf(log,"PRIVATE_LAN_HISTORY_LOCAL_SNAPSHOT_INVALID index=%d checkpoint=%u\n",i,meta[0]);fflush(log);
            continue;
        }
        if(!(periodic?privateFinalizePeriodicJournal(i,target):privateFinalizeLiveCommandJournal(target))){
            fprintf(log,"PRIVATE_LAN_HISTORY_LOCAL_JOURNAL_INVALID index=%d checkpoint=%u\n",i,meta[0]);fflush(log);
            continue;
        }
        AsciiString path=TheGlobalData->getPath_UserData();path.concat(privateHistoryJournalName(i));
        // Test-only damage to a finalized journal, never to a normal match.
        char corrupt[16]={},slot[16]={};
        if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0) &&
           GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PERIODIC",nullptr,0) &&
           GetEnvironmentVariableA("GENERALS_RESYNC_TEST_CORRUPT_JOURNAL_SLOT",corrupt,sizeof(corrupt)) &&
           GetEnvironmentVariableA("GENERALS_RESYNC_TEST_CORRUPT_JOURNAL_INDEX",slot,sizeof(slot)) &&
           atoi(corrupt)==cfg.localSlot && atoi(slot)==i){
            FILE *bad=fopen(path.str(),"r+b");bool altered=false;
            UnsignedInt invalid=0xffffffffu;
            if(bad && fseek(bad,4*sizeof(UnsignedInt),SEEK_SET)==0)
                altered=fwrite(&invalid,sizeof(invalid),1,bad)==1;
            if(bad && fclose(bad)!=0)altered=false;
            fprintf(log,"PRIVATE_LAN_TEST_JOURNAL_CORRUPTED index=%d checkpoint=%u ok=%d\n",i,meta[0],altered?1:0);fflush(log);
        }
        if(!privateValidateJournalFile(path,meta[0],target) || !privateHistoryDigest(path,entry+5)){
            fprintf(log,"PRIVATE_LAN_HISTORY_LOCAL_JOURNAL_INVALID index=%d checkpoint=%u reason=structure_or_digest\n",i,meta[0]);fflush(log);
            memset(entry,0,PRIVATE_HISTORY_ENTRY_WORDS*sizeof(UnsignedInt));continue;
        }
        memcpy(entry,meta,sizeof(privateCheckpointMetadata[i]));
    }
    // Regression-only disagreement injection checks fallback before mutation.
    char fault[16]={};
    GetEnvironmentVariableA("GENERALS_RESYNC_TEST_HISTORY_BAD_SLOT",fault,sizeof(fault));
    if(*fault && atoi(fault)==cfg.localSlot && row[0])row[5]^=1;
}
static bool privateValidateHistory(const PrivateLanRecoveryConfig &cfg,UnsignedInt target,const UnsignedInt *table,const UnsignedInt *local)
{
    const UnsignedInt roster=privateRosterMask(cfg);
    if(table[0]!=RECOVERY_MAGIC || table[1]!=RECOVERY_PROTOCOL || table[2]!=target || table[3]!=roster ||
       memcmp(privateHistoryRow(table,cfg.localSlot),local,PRIVATE_HISTORY_WORDS*sizeof(UnsignedInt)))return false;
    for(int n=0;n<MAX_SLOTS;++n){
        const UnsignedInt *row=privateHistoryRow(table,n);
        for(int i=0;i<PRIVATE_HISTORY_SLOTS;++i){
            const auto *entry=privateHistoryEntry(row,i);
            if(!privateHistoryNonzero(entry,PRIVATE_HISTORY_ENTRY_WORDS))continue;
            if(!(roster&(1u<<n)) || !entry[0] || entry[0]>=target || target-entry[0]>10000 ||
               !entry[3] || entry[4]!=roster || !privateHistoryNonzero(entry+5,8))return false;
        }
        if(row[0] && row[0]==privateHistoryEntry(row,1)[0])return false;
    }
    return true;
}
// Choose the newest exact unanimous candidate; the other slot remains useful
// when the latest snapshot was captured after the original divergence.
static int privateHistorySelection(const UnsignedInt *table)
{
    int chosen=-1;UnsignedInt newest=0;
    for(int i=0;i<PRIVATE_HISTORY_SLOTS;++i){
        const UnsignedInt *reference=nullptr;
        bool unanimous=true;
        for(int n=0;n<MAX_SLOTS;++n)if(table[3]&(1u<<n)){
            const auto *entry=privateHistoryEntry(privateHistoryRow(table,n),i);
            if(!entry[0]){unanimous=false;break;}
            if(!reference)reference=entry;
            else if(memcmp(reference,entry,PRIVATE_HISTORY_ENTRY_WORDS*sizeof(UnsignedInt))){unanimous=false;break;}
        }
        if(unanimous && reference && reference[0]>newest){newest=reference[0];chosen=i;}
    }
    return chosen;
}
static bool privateHistoryUnanimous(const UnsignedInt *table){return privateHistorySelection(table)>=0;}
static bool privateReplayLiveCheckpoint(FILE *log,const PrivateLanRecoveryConfig &cfg,UnsignedInt target,int index,const UnsignedInt *row,UnsignedInt *result);
static bool privateValidateDecision(const PrivateLanRecoveryConfig &cfg,UnsignedInt frame,const UnsignedInt *choice)
{
    const UnsignedInt roster=privateRosterMask(cfg);
    if(choice[0]!=RECOVERY_MAGIC || choice[1]!=RECOVERY_PROTOCOL || choice[2]!=frame ||
       choice[3]>PRIVATE_ROLLBACK || choice[5]!=roster)return false;
    if(choice[3]==PRIVATE_ROLLBACK){
        return cfg.humanCount>=3 && choice[4]==MAX_SLOTS && choice[6]==roster && choice[7]==MAX_SLOTS;
    }
    if(choice[3]==PRIVATE_ABORT){
        if(choice[7]!=MAX_SLOTS)return false;
    }else if(choice[7]>=MAX_SLOTS || !(roster&(1u<<choice[7])) || choice[7]==choice[4])return false;
    if(choice[3]==PRIVATE_KICK)
        return cfg.humanCount>=3 && choice[4]>0 && choice[4]<MAX_SLOTS && choice[4]!=(UnsignedInt)cfg.coordinatorSlot &&
               cfg.peerIPs[choice[4]] && choice[6]==(roster&~(1u<<choice[4]));
    return choice[4]==MAX_SLOTS && choice[6]==roster;
}
static bool privateDecisionWire(SOCKET sock,ResyncAuth &auth,UnsignedInt *choice,unsigned domain,bool sendData)
{
    return resyncWords(sock,choice,8,sendData) && auth.tag(sock,domain,choice,8,nullptr,0,sendData);
}
static bool privateResolveDecisionAuthority(const UnsignedInt *table,PrivateAuthority &authority,const UnsignedInt *choice)
{
    if(choice[3]==PRIVATE_ABORT)return true;
    if(choice[3]==PRIVATE_ROLLBACK)return authority.donor<0;
    if(authority.donor<0){
        if(choice[3]!=PRIVATE_RETRY)return false;
        authority=privateManualAuthority(table,(int)choice[7]);
        return authority.donor>=0;
    }
    if(authority.donor!=(int)choice[7])return false;
    return choice[3]!=PRIVATE_KICK || (authority.outlier==(int)choice[4] && authority.donor!=(int)choice[4]);
}
static bool privateCheckRoster(UnsignedInt expected)
{
    PrivateLanRecoveryConfig current;
    return privateLanConfig(current) && privateRosterMask(current)==expected;
}
// Preserve the original stalled state locally before any peer loads a candidate.
// A missing backup may be skipped, but saving must never alter the original vote.
struct PrivateOriginalSnapshot
{
    AsciiString path;
    std::vector<unsigned char> data;
    UnsignedInt header[7]={};
    bool available=false;
};
static bool privatePreserveOriginal(FILE *log,const PrivateLanRecoveryConfig &cfg,
                                    UnsignedInt frame,const UnsignedInt *table,PrivateOriginalSnapshot &original,const std::string &archivePath)
{
    const UnsignedInt *vote=privateVote(table,cfg.localSlot);
    const char *name=cfg.host?"resync-host.sav":"resync-donor.sav";
    // The incident archive serialized this same frozen state before any
    // peer mutated it. Keep the archive intact and use its copy as the backup.
    // The tint regression injects a snapshot-specific fixture, so it still
    // exercises the normal saver.
    if(!archivePath.empty() && !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_TINT_RESTORE",nullptr,0)){
        const DWORD started=GetTickCount();
        original.path=TheGameState->getSaveGamePathForRead(AsciiString(name));
        if(CopyFileA(archivePath.c_str(),original.path.str(),FALSE))
            original.available=privateReadSnapshot(original.path,frame,vote[0],vote[1],original.data,original.header);
        fprintf(log,"PRIVATE_LAN_STAGE_TIMING stage=archive_reuse elapsed_ms=%lu available=%d\n",
            (unsigned long)(GetTickCount()-started),(int)original.available);fflush(log);
    }
    if(!original.available)
        original.available=privateCreateSnapshot(log,name,frame,vote[0],vote[1],vote[2],original.path,original.data,original.header);
    const bool stable=TheGameLogic->getFrame()==frame && TheGameLogic->getCRC(CRC_RECALC)==vote[0] &&
        GetGameLogicRandomSeedCRC()==vote[1] && (UnsignedInt)TheGameLogic->getObjectIDCounter()==vote[2] &&
        privateCheckRoster(table[3]);
    if(!original.available)original.data.clear();
    fprintf(log,"PRIVATE_LAN_ORIGINAL_BACKUP slot=%d available=%d stable=%d bytes=%u\n",
        cfg.localSlot,(int)original.available,(int)stable,(unsigned)original.data.size());fflush(log);
    return stable;
}
static bool privateBackupAvailabilityWire(SOCKET sock,ResyncAuth &auth,UnsignedInt frame,int slot,bool &available,bool sending)
{
    UnsignedInt words[5]={RECOVERY_MAGIC,RECOVERY_PROTOCOL,frame,(UnsignedInt)slot,available?1u:0u};
    if(!resyncWords(sock,words,5,sending)||!auth.tag(sock,16,words,5,nullptr,0,sending) ||
       words[0]!=RECOVERY_MAGIC || words[1]!=RECOVERY_PROTOCOL || words[2]!=frame ||
       words[3]!=(UnsignedInt)slot || words[4]>1)return false;
    available=words[4]!=0;return true;
}
static bool privateBackupMaskWire(SOCKET sock,ResyncAuth &auth,UnsignedInt frame,
                                  UnsignedInt survivors,UnsignedInt &available,bool sending)
{
    UnsignedInt words[5]={RECOVERY_MAGIC,RECOVERY_PROTOCOL,frame,survivors,available};
    if(!resyncWords(sock,words,5,sending)||!auth.tag(sock,17,words,5,nullptr,0,sending) ||
       words[0]!=RECOVERY_MAGIC || words[1]!=RECOVERY_PROTOCOL || words[2]!=frame ||
       words[3]!=survivors || (words[4]&~survivors))return false;
    available=words[4];return true;
}
static UnsignedInt privateCandidateDomain(int round){return 32u+4u*(UnsignedInt)round;}
enum PrivateRestoreVerdict : UnsignedInt { PRIVATE_RESTORE_REJECTED=0,PRIVATE_RESTORE_VERIFIED=1,PRIVATE_RESTORE_FATAL=2,PRIVATE_RESTORE_NORMALIZED=3 };
struct PrivateRestoreState
{
    PrivateRestoreVerdict verdict=PRIVATE_RESTORE_FATAL;
    UnsignedInt frame=0,crc=0,rng=0,counter=0;
};
enum PrivateCandidateDecision : UnsignedInt { PRIVATE_CANDIDATE_ABORT=0,PRIVATE_CANDIDATE_COMMIT=1,PRIVATE_CANDIDATE_NEXT=2,PRIVATE_CANDIDATE_COMMIT_NORMALIZED=3 };

static bool privateTestRejectCandidate(FILE *log,int round,int slot)
{
    if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0) ||
       !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0))return false;
    char target[16]={};
    DWORD len=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_FALLBACK_SLOT",target,sizeof(target));
    if(!len || len>=sizeof(target))return false;
    char *end=nullptr;const long rejectSlot=strtol(target,&end,10);
    if(*end || rejectSlot!=slot ||
       (round!=0 && !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_FALLBACK_ALL",nullptr,0)))return false;
    fprintf(log,"TEST_CANDIDATE_VERIFICATION_REJECTED round=%d slot=%d\n",round,slot);fflush(log);
    return true;
}

// Only a successfully loaded game with the original network, roster and frame
// can be offered another candidate. Never resume on a partial or failed load.
static PrivateRestoreState privateRestoreCandidate(FILE *log,const PrivateLanRecoveryConfig &cfg,
    const AsciiString &path,UnsignedInt frame,UnsignedInt roster,const UnsignedInt *vote,
    int round,const PrivateStateDiagnostic *expected)
{
    PrivateRestoreState result;
    AvailableGameInfo info;
    info.filename=path;info.next=nullptr;info.prev=nullptr;
    TheGameState->getSaveGameInfoFromFile(path,&info.saveGameInfo);
    NetworkInterface *originalNetwork=TheNetwork;
    struct Scope{
        Scope(){SetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE","1");}
        ~Scope(){SetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE",nullptr);}
    };
    recoveryProgress(RecoveryStage::Restore);
    if(round==0)privateRestoreTestDelay(log,cfg.host?"GENERALS_RESYNC_TEST_HOST_RESTORE_DELAY_MS":
        "GENERALS_RESYNC_TEST_GUEST_RESTORE_DELAY_MS",cfg.host?"HOST":"GUEST");
    PrivateRestoreState firstNormalized;
    bool firstNormalizeEligible=false;
    for(int attempt=0;attempt<2;++attempt){
        SaveCode loaded;
        const DWORD loadStarted=GetTickCount();
        {Scope scope;loaded=TheGameState->loadGame(info);}
        fprintf(log,"PRIVATE_LAN_STAGE_TIMING stage=load round=%d attempt=%d elapsed_ms=%lu\n",round,attempt+1,(unsigned long)(GetTickCount()-loadStarted));fflush(log);
        // Test-only fixture: reproduce a real, identical post-load object CRC
        // change, without altering the donor snapshot or random seed.
        char normalizeTest[16]={};
        if(loaded==SC_OK && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0) &&
           GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) &&
           GetEnvironmentVariableA("GENERALS_RESYNC_TEST_NORMALIZE_RESTORE",normalizeTest,sizeof(normalizeTest)) &&
           (!strcmp(normalizeTest,"all") || (strlen(normalizeTest)==1 && normalizeTest[0]=='0'+cfg.localSlot)))
        {
            bool changed=false;
            for(Object *o=TheGameLogic->getFirstObject();o && !changed;o=o->getNextObject())
                for(Int i=0;i<WEAPONSLOT_COUNT && !changed;++i)
                    if(Weapon *weapon=o->getWeaponInWeaponSlot((WeaponSlotType)i))
                    {
                        weapon->setMaxShotCount(weapon->getMaxShotCount()==1?2:1);
                        changed=true;
                        fprintf(log,"TEST_RESTORE_NORMALIZED_OBJECT id=%u slot=%d attempt=%d\n",(unsigned)o->getID(),cfg.localSlot,attempt+1);
                    }
        }
        const bool sameNetwork=TheNetwork==originalNetwork && originalNetwork!=nullptr;
        const bool sameRoster=loaded==SC_OK && sameNetwork && privateCheckRoster(roster);
        result.frame=loaded==SC_OK?TheGameLogic->getFrame():0;
        result.crc=loaded==SC_OK?(cfg.host?TheGameLogic->getCRC(CRC_RECALC):checkpointCRC("after-live-load")):0;
        result.rng=loaded==SC_OK?GetGameLogicRandomSeedCRC():0;
        result.counter=loaded==SC_OK?(UnsignedInt)TheGameLogic->getObjectIDCounter():0;
        if(!cfg.host && sameNetwork)fprintf(log,"LIVE_NETWORK_PRESERVED local_slot=%u\n",TheNetwork->getLocalPlayerID());
        const bool safe=loaded==SC_OK && sameNetwork && sameRoster && result.frame==frame;
        const bool unchangedIdentity=safe && result.rng==vote[1] && result.counter==vote[2];
        const bool testRejected=unchangedIdentity && result.crc==vote[0] &&
            (privateTestRejectCandidate(log,round,cfg.localSlot) || privateTestRejectFirstRestore(log,attempt));
        const bool verified=unchangedIdentity && result.crc==vote[0] && !testRejected;
        // A successful restore can canonicalize saved fields. Accept this only
        // if two independent loads produce the same new state, retaining the
        // donor's frame, random stream, object-ID counter and live roster.
        const bool normalizeEligible=unchangedIdentity && result.crc!=vote[0];
        if(attempt==0 && normalizeEligible){firstNormalized=result;firstNormalizeEligible=true;}
        if(attempt==1 && normalizeEligible && firstNormalizeEligible &&
           firstNormalized.crc==result.crc && firstNormalized.rng==result.rng &&
           firstNormalized.counter==result.counter)
        {
            result.verdict=PRIVATE_RESTORE_NORMALIZED;
            fprintf(log,"PRIVATE_LAN_RESTORE_NORMALIZED round=%d slot=%d original=%08X restored=%08X rng=%08X counter=%u\n",
                    round,cfg.localSlot,vote[0],result.crc,result.rng,result.counter);
            fflush(log);return result;
        }
        if(verified){
            result.verdict=PRIVATE_RESTORE_VERIFIED;
            if(cfg.host){
                fprintf(log,"PRIVATE_LAN_HOST_OBJECT_COUNTER next=%u\n",result.counter);
                fprintf(log,"PRIVATE_LAN_HOST_RELOAD_VERIFIED frame=%u\n",frame);
            }
            fflush(log);return result;
        }
        if(cfg.host){
            fprintf(log,"PRIVATE_LAN_HOST_RELOAD_FAILED code=%d network=%d roster=%d frame=%u expected_frame=%u crc=%08X expected_crc=%08X rng=%08X expected_rng=%08X next_object=%u expected_object=%u\n",
                (int)loaded,(int)sameNetwork,(int)sameRoster,result.frame,frame,result.crc,vote[0],result.rng,vote[1],result.counter,vote[2]);
            if(loaded==SC_OK && expected)privateLogReloadDifference(log,*expected);
            if(loaded==SC_OK && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0))
                checkpointCRC("host-reload-failed");
        }else{
            fprintf(log,"LIVE_RESTORE_DIVERGED frame=%u crc=%08X rng=%08X code=%d network=%d roster=%d\n",
                result.frame,result.crc,result.rng,(int)loaded,(int)sameNetwork,(int)sameRoster);
        }
        fflush(log);
        if(!safe)return result; // fatal; no unsafe repeated load
        if(attempt==0){
            fprintf(log,"PRIVATE_LAN_RESTORE_RETRY role=%s attempt=2\n",cfg.host?"host":"guest");fflush(log);
        }
    }
    result.verdict=PRIVATE_RESTORE_REJECTED;
    return result;
}
static bool privateCandidateReportWire(SOCKET sock,ResyncAuth &auth,UnsignedInt frame,int round,int donor,int slot,
    const UnsignedInt *vote,PrivateRestoreState &state,bool sending)
{
    UnsignedInt words[11]={RECOVERY_MAGIC,RECOVERY_PROTOCOL,frame,(UnsignedInt)round,(UnsignedInt)donor,
        (UnsignedInt)slot,state.verdict,state.frame,state.crc,state.rng,state.counter};
    if(!resyncWords(sock,words,11,sending) || !auth.tag(sock,privateCandidateDomain(round)+2,words,11,nullptr,0,sending) ||
       words[0]!=RECOVERY_MAGIC || words[1]!=RECOVERY_PROTOCOL || words[2]!=frame ||
       words[3]!=(UnsignedInt)round || words[4]!=(UnsignedInt)donor || words[5]!=(UnsignedInt)slot ||
       words[6]>PRIVATE_RESTORE_NORMALIZED)return false;
    if(words[6]==PRIVATE_RESTORE_VERIFIED &&
       (words[7]!=frame || words[8]!=vote[0] || words[9]!=vote[1] || words[10]!=vote[2]))return false;
    if(words[6]==PRIVATE_RESTORE_NORMALIZED &&
       (words[7]!=frame || words[8]==vote[0] || words[9]!=vote[1] || words[10]!=vote[2]))return false;
    if(words[6]==PRIVATE_RESTORE_REJECTED && words[7]!=frame)return false;
    state.verdict=(PrivateRestoreVerdict)words[6];state.frame=words[7];state.crc=words[8];state.rng=words[9];state.counter=words[10];
    return true;
}
static bool privateCandidateDecisionWire(SOCKET sock,ResyncAuth &auth,UnsignedInt frame,int round,int donor,
    UnsignedInt available,PrivateCandidateDecision &decision,bool sending)
{
    UnsignedInt words[7]={RECOVERY_MAGIC,RECOVERY_PROTOCOL,frame,(UnsignedInt)round,(UnsignedInt)donor,available,decision};
    if(!resyncWords(sock,words,7,sending) || !auth.tag(sock,privateCandidateDomain(round)+3,words,7,nullptr,0,sending) ||
       words[0]!=RECOVERY_MAGIC || words[1]!=RECOVERY_PROTOCOL || words[2]!=frame ||
       words[3]!=(UnsignedInt)round || words[4]!=(UnsignedInt)donor || words[5]!=available ||
       words[6]>PRIVATE_CANDIDATE_COMMIT_NORMALIZED)return false;
    decision=(PrivateCandidateDecision)words[6];return true;
}
static void privateCandidateAnnouncement(FILE *log,const UnsignedInt *table,int round,int donor,int primary)
{
    const bool alternate=donor!=primary;
    fprintf(log,"PRIVATE_LAN_CANDIDATE round=%d donor=%d original=%d alternate=%d crc=%08X rng=%08X counter=%u\n",
        round,donor,primary,(int)alternate,privateVote(table,donor)[0],privateVote(table,donor)[1],privateVote(table,donor)[2]);fflush(log);
    if(alternate && !TheGlobalData->m_headless && TheInGameUI){
        UnicodeString message;message.format(L"Recovery verification failed. Trying original snapshot from player %d.",donor+1);
        TheInGameUI->message(message);
    }
}

/** Keep the game paused while its native decision dialog is displayed, but
 *  remove competing popups and the fullscreen window's topmost priority.
 *  Do not minimize the game, change render mode, or pump game simulation. */
class PrivateDecisionDialogScope
{
    HWND owner;
    PrivateRecoveryProgress *progress;
    bool restoreProgress;
    bool restoreTopmost;
public:
    explicit PrivateDecisionDialogScope(HWND window) :
        owner(window), progress(privateProgress),
        restoreProgress(progress && progress->suspendForDecision()),
        restoreTopmost(owner && IsWindow(owner) &&
                       (GetWindowLongPtrW(owner,GWL_EXSTYLE)&WS_EX_TOPMOST)!=0)
    {
        if(restoreTopmost)
            SetWindowPos(owner,HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
    }
    ~PrivateDecisionDialogScope()
    {
        if(restoreTopmost && IsWindow(owner))
            SetWindowPos(owner,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
        if(restoreProgress && privateProgress==progress)
            progress->resumeAfterDecision();
    }
};

static void privateActivateDecisionDialog(HWND dialog,HWND focus)
{
    // DialogBox normally activates its popup. Explicitly raise it above the
    // game and other topmost windows after the controls have been created.
    ShowWindow(dialog,SW_SHOW);
    SetWindowPos(dialog,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_SHOWWINDOW);
    SetForegroundWindow(dialog);
    SetFocus(focus);
}

struct PrivateRepeatDialogData { const wchar_t *summary; const wchar_t *details; bool canKick; PrivateDecisionDialogTheme *theme; };
static INT_PTR CALLBACK privateRepeatDialogProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp)
{
    INT_PTR themed=0;
    if(privateDecisionThemeMessage(hwnd,msg,wp,lp,themed))return themed;
    if(msg==WM_INITDIALOG){
        const auto *data=reinterpret_cast<const PrivateRepeatDialogData*>(lp);
        data->theme->attach(hwnd);
        SetWindowTextW(hwnd,L"Re-sync: repeated mismatch");
        RECT r={};GetClientRect(hwnd,&r);
        const int w=r.right,h=r.bottom,bw=(w-48)/3;
        HWND title=CreateWindowExW(0,L"STATIC",L"RE-SYNC REQUIRED",
            WS_CHILD|WS_VISIBLE|SS_LEFT,16,14,w-32,28,hwnd,(HMENU)(INT_PTR)DecisionTitleId,nullptr,nullptr);
        HWND heading=CreateWindowExW(0,L"STATIC",data->summary,
            WS_CHILD|WS_VISIBLE|SS_LEFT,16,47,w-32,68,hwnd,nullptr,nullptr,nullptr);
        HWND label=CreateWindowExW(0,L"STATIC",L"SIMULATION DIAGNOSTICS",
            WS_CHILD|WS_VISIBLE|SS_LEFT,16,119,w-32,22,hwnd,(HMENU)(INT_PTR)DecisionLabelId,nullptr,nullptr);
        HWND details=CreateWindowExW(0,L"EDIT",data->details,
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_BORDER|WS_VSCROLL|ES_MULTILINE|ES_AUTOVSCROLL|ES_READONLY,
            16,144,w-32,h-208,hwnd,(HMENU)(INT_PTR)DecisionDetailId,nullptr,nullptr);
        HWND kick=CreateWindowExW(0,L"BUTTON",L"Kick player",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
            16,h-48,bw,36,hwnd,(HMENU)(INT_PTR)IDYES,nullptr,nullptr);
        HWND retry=CreateWindowExW(0,L"BUTTON",L"Retry re-sync",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
            24+bw,h-48,bw,36,hwnd,(HMENU)(INT_PTR)IDNO,nullptr,nullptr);
        HWND end=CreateWindowExW(0,L"BUTTON",L"End match",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
            w-16-bw,h-48,bw,36,hwnd,(HMENU)(INT_PTR)IDCANCEL,nullptr,nullptr);
        if(!title || !heading || !label || !details || !kick || !retry || !end){EndDialog(hwnd,IDCANCEL);return TRUE;}
        data->theme->font(title,true);data->theme->font(heading);
        data->theme->font(label);data->theme->font(details);
        data->theme->font(kick,false,true);data->theme->font(retry,false,true);data->theme->font(end,false,true);
        EnableWindow(kick,data->canKick?TRUE:FALSE);
        if(!SetTimer(hwnd,1,90000,nullptr)){EndDialog(hwnd,IDCANCEL);return TRUE;}
        privateActivateDecisionDialog(hwnd,retry);return FALSE;
    }
    if(msg==WM_COMMAND){
        const WORD control=LOWORD(wp);
        if(control==IDYES && IsWindowEnabled(GetDlgItem(hwnd,IDYES))){EndDialog(hwnd,IDYES);return TRUE;}
        if(control==IDNO || control==IDOK){EndDialog(hwnd,IDNO);return TRUE;}
        if(control==IDCANCEL){EndDialog(hwnd,IDCANCEL);return TRUE;}
    }
    if(msg==WM_CLOSE || msg==WM_TIMER){EndDialog(hwnd,IDCANCEL);return TRUE;}
    return FALSE;
}
static PrivateRecoveryChoice privateHostChoice(int slot,int coordinatorSlot,const std::string &diagnostic)
{
    // Test overrides require the existing explicit isolated regression mode.
    if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0)){
        char choice[16]={};
        GetEnvironmentVariableA("GENERALS_RESYNC_TEST_KICK_DECISION",choice,sizeof(choice));
        if(!strcmp(choice,"kick"))return slot>0 && slot!=coordinatorSlot?PRIVATE_KICK:PRIVATE_ABORT;
        if(!strcmp(choice,"retry"))return PRIVATE_RETRY;
        if(!strcmp(choice,"abort"))return PRIVATE_ABORT;
    }
    if(TheGlobalData->m_headless)return PRIVATE_ABORT;
    const bool canKick=slot>0 && slot!=coordinatorSlot;
    UnicodeString message;
    if(slot<0){
        message.format(L"A rapid repeated mismatch occurred in a two-player match. Retry uses the coordinator's state. No player can be identified as the outlier or kicked. Please respond within 90 seconds.");
    }else{
        UnicodeString name=TheNetwork->getPlayerName(slot);
        message.format(L"%ls (slot %d) has diverged in two consecutive re-sync checks. All other players agree. %ls Please respond within 90 seconds.",
            name.str(),slot+1,canKick?L"":L"The coordinator cannot be kicked. ");
    }
    std::wstring details;
    for(char c:diagnostic){if(c=='\n')details+=L'\r';details+=(wchar_t)(unsigned char)c;}
    alignas(DWORD) unsigned char bytes[sizeof(DLGTEMPLATE)+3*sizeof(WORD)]={};
    DLGTEMPLATE *dialog=reinterpret_cast<DLGTEMPLATE*>(bytes);
    dialog->style=DS_MODALFRAME|DS_CENTER|WS_POPUP|WS_CAPTION|WS_SYSMENU;
    dialog->dwExtendedStyle=WS_EX_TOPMOST;
    dialog->cx=400;dialog->cy=252;
    PrivateDecisionDialogTheme theme;
    PrivateRepeatDialogData data={message.str(),details.c_str(),canKick,&theme};
    PrivateDecisionDialogScope presentation(ApplicationHWnd);
    const INT_PTR answer=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),dialog,ApplicationHWnd,privateRepeatDialogProc,(LPARAM)&data);
    return answer==IDYES && canKick?PRIVATE_KICK:answer==IDNO?PRIVATE_RETRY:PRIVATE_ABORT;
}

// A tie does not establish which state is correct. Present each distinct
// state as a group, without a default choice or any kick recommendation.
struct PrivateTieDialogData { const UnsignedInt *table; PrivateDecisionDialogTheme *theme; };
static INT_PTR CALLBACK privateTieDialogProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp)
{
    INT_PTR themed=0;
    if(privateDecisionThemeMessage(hwnd,msg,wp,lp,themed))return themed;
    if(msg==WM_INITDIALOG){
        PrivateTieDialogData *data=reinterpret_cast<PrivateTieDialogData*>(lp);
        data->theme->attach(hwnd);
        SetWindowTextW(hwnd,L"Re-sync: choose game state");
        RECT r={};GetClientRect(hwnd,&r);
        const int width=r.right,height=r.bottom;
        HWND title=CreateWindowExW(0,L"STATIC",L"STATE SELECTION REQUIRED",
            WS_CHILD|WS_VISIBLE|SS_LEFT,16,14,width-32,28,hwnd,(HMENU)(INT_PTR)DecisionTitleId,nullptr,nullptr);
        HWND warning=CreateWindowExW(0,L"STATIC",
            L"No majority agrees on the current game state. Choose a group only if you trust its state. Other players will adopt it; correctness is not guaranteed. This does not establish fault.",
            WS_CHILD|WS_VISIBLE|SS_LEFT,16,47,width-32,68,hwnd,nullptr,nullptr,nullptr);
        HWND label=CreateWindowExW(0,L"STATIC",L"AVAILABLE GAME STATES",
            WS_CHILD|WS_VISIBLE|SS_LEFT,16,119,width-32,22,hwnd,(HMENU)(INT_PTR)DecisionLabelId,nullptr,nullptr);
        HWND list=CreateWindowExW(0,L"LISTBOX",L"",
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_BORDER|WS_VSCROLL|WS_HSCROLL|LBS_NOTIFY,
            16,144,width-32,height-208,hwnd,(HMENU)(INT_PTR)1001,nullptr,nullptr);
        HWND use=CreateWindowExW(0,L"BUTTON",L"Use selected state",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
            16,height-48,(width-40)/2,36,hwnd,(HMENU)(INT_PTR)IDOK,nullptr,nullptr);
        HWND end=CreateWindowExW(0,L"BUTTON",L"End match",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
            width-16-(width-40)/2,height-48,(width-40)/2,36,hwnd,(HMENU)(INT_PTR)IDCANCEL,nullptr,nullptr);
        if(!title || !warning || !label || !list || !use || !end){EndDialog(hwnd,IDCANCEL);return TRUE;}
        data->theme->font(title,true);data->theme->font(warning);
        data->theme->font(label);data->theme->font(list);
        data->theme->font(use,false,true);data->theme->font(end,false,true);
        EnableWindow(use,FALSE);
        const UnsignedInt *table=data->table;
        for(int donor=0;donor<MAX_SLOTS;++donor){
            const PrivateAuthority group=privateManualAuthority(table,donor);
            if(group.donor<0)continue;
            UnicodeString label;
            label.format(L"%d player(s): ",group.agreeing);
            std::wstring row(label.str());
            bool first=true;
            for(int n=0;n<MAX_SLOTS;++n){
                if(!(table[3]&(1u<<n)) || !privateVoteEqual(privateVote(table,donor),privateVote(table,n)))continue;
                UnicodeString name=TheNetwork->getPlayerName(n);
                UnicodeString slot;
                slot.format(L"%ls (slot %d)",name.str(),n+1);
                if(!first)row+=L", ";
                row+=slot.str();first=false;
            }
            const LRESULT index=SendMessageW(list,LB_ADDSTRING,0,(LPARAM)row.c_str());
            if(index<0 || SendMessageW(list,LB_SETITEMDATA,index,donor)==LB_ERR){EndDialog(hwnd,IDCANCEL);return TRUE;}
        }
        SendMessageW(list,LB_SETHORIZONTALEXTENT,2000,0);
        if(!SetTimer(hwnd,1,90000,nullptr)){EndDialog(hwnd,IDCANCEL);return TRUE;}
        privateActivateDecisionDialog(hwnd,end);
        return FALSE;
    }
    if(msg==WM_COMMAND){
        const WORD control=LOWORD(wp);
        HWND list=GetDlgItem(hwnd,1001);
        if(control==1001 && HIWORD(wp)==LBN_SELCHANGE){
            EnableWindow(GetDlgItem(hwnd,IDOK),SendMessageW(list,LB_GETCURSEL,0,0)!=LB_ERR);
            return TRUE;
        }
        if(control==IDOK){
            const LRESULT index=SendMessageW(list,LB_GETCURSEL,0,0);
            if(index!=LB_ERR){
                const LRESULT donor=SendMessageW(list,LB_GETITEMDATA,index,0);
                if(donor>=0 && donor<MAX_SLOTS)EndDialog(hwnd,100+donor);
            }
            return TRUE;
        }
        if(control==IDCANCEL){EndDialog(hwnd,IDCANCEL);return TRUE;}
    }
    if(msg==WM_CLOSE || msg==WM_TIMER){EndDialog(hwnd,IDCANCEL);return TRUE;}
    return FALSE;
}
static int privateChooseTieAuthority(const UnsignedInt *table)
{
    if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0)){
        char requested[16]={};
        if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_TIE_DONOR",requested,sizeof(requested))==1 &&
           requested[0]>='0' && requested[0]<='7'){
            const int donor=requested[0]-'0';
            return privateManualAuthority(table,donor).donor;
        }
    }
    if(TheGlobalData->m_headless)return -1;
    alignas(DWORD) unsigned char bytes[sizeof(DLGTEMPLATE)+3*sizeof(WORD)]={};
    DLGTEMPLATE *dialog=reinterpret_cast<DLGTEMPLATE*>(bytes);
    dialog->style=DS_MODALFRAME|DS_CENTER|WS_POPUP|WS_CAPTION|WS_SYSMENU;
    dialog->dwExtendedStyle=WS_EX_TOPMOST;
    dialog->cx=400;dialog->cy=236;
    PrivateDecisionDialogTheme theme;
    PrivateTieDialogData data={table,&theme};
    PrivateDecisionDialogScope presentation(ApplicationHWnd);
    const INT_PTR result=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),dialog,ApplicationHWnd,privateTieDialogProc,(LPARAM)&data);
    if(result<100 || result>=100+MAX_SLOTS)return -1;
    return privateManualAuthority(table,(int)(result-100)).donor;
}

// Host accepts and authenticates every human participant before serializing once.
static bool privateHostRecovery(FILE *log, const PrivateLanRecoveryConfig &cfg,
                                UnsignedInt frame, UnsignedInt crc, UnsignedInt rng,const std::string &archivePath)
{
    ResyncSocket listener, peers[MAX_SLOTS];
    ResyncAuth auth[MAX_SLOTS];
    sockaddr_in addr={};
    addr.sin_family=AF_INET; addr.sin_addr.s_addr=htonl(cfg.localIP); addr.sin_port=htons(cfg.port);
    listener.value=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(listener.value==INVALID_SOCKET || bind(listener.value,(sockaddr*)&addr,sizeof(addr)) ||
       listen(listener.value,MAX_SLOTS)) return false;
    const DWORD started=GetTickCount();
    int accepted=0;
    recoveryProgress(RecoveryStage::Connecting,0,cfg.humanCount-1);
    while(accepted<cfg.humanCount-1)
    {
        DWORD elapsed=GetTickCount()-started;
        if(elapsed>=15000) return false;
        fd_set readable; FD_ZERO(&readable); FD_SET(listener.value,&readable);
        privateLanRecoveryNetworkPump();
        timeval wait={0,20000};
        int result=select(0,&readable,nullptr,nullptr,&wait);
        if(result<0)return false;
        if(!result)continue;
        sockaddr_in from={}; int len=sizeof(from); ResyncSocket incoming;
        incoming.value=accept(listener.value,(sockaddr*)&from,&len);
        if(incoming.value==INVALID_SOCKET) return false;
        int slot=-1;
        for(int n=0;n<MAX_SLOTS;++n)
            if(n!=cfg.localSlot && cfg.peerIPs[n] && cfg.peerIPs[n]==ntohl(from.sin_addr.s_addr)) {slot=n; break;}
        if(slot<0 || slot==cfg.localSlot || peers[slot].value!=INVALID_SOCKET) continue;
        DWORD timeout=15000;
        BOOL noDelay=TRUE;
        if(setsockopt(incoming.value,IPPROTO_TCP,TCP_NODELAY,(const char*)&noDelay,sizeof(noDelay)) ||
           setsockopt(incoming.value,SOL_SOCKET,SO_RCVTIMEO,(char*)&timeout,sizeof(timeout)) ||
           setsockopt(incoming.value,SOL_SOCKET,SO_SNDTIMEO,(char*)&timeout,sizeof(timeout))) return false;
        peers[slot].value=incoming.value; incoming.value=INVALID_SOCKET;
        ++accepted;
        recoveryProgress(RecoveryStage::Connecting,accepted,cfg.humanCount-1);
        fprintf(log,"LIVE_PEER_CONNECTED role=host frame=%u slot=%d\n",frame,slot); fflush(log);
    }
    listener.close();
    privateRecoveryPumpWait=false;
    PrivateStateDiagnostic states[MAX_SLOTS];
    states[cfg.localSlot].collect();
    const UnsignedInt roster=privateRosterMask(cfg);
    UnsignedInt table[PRIVATE_VOTE_WORDS]={RECOVERY_MAGIC,RECOVERY_PROTOCOL,frame,roster};
    UnsignedInt *hostVote=privateVote(table,cfg.localSlot);
    hostVote[0]=crc;hostVote[1]=rng;hostVote[2]=(UnsignedInt)TheGameLogic->getObjectIDCounter();
    UnsignedInt history[PRIVATE_HISTORY_TABLE_WORDS]={RECOVERY_MAGIC,RECOVERY_PROTOCOL,frame,roster};
    privateLocalHistory(log,cfg,frame,privateHistoryRow(history,cfg.localSlot));
    std::string diagnostic;
    unsigned authenticatedPeers=0;
    recoveryProgress(RecoveryStage::Authenticate,0,cfg.humanCount-1);
    for(int n=0;n<MAX_SLOTS;++n)
    {
        if(peers[n].value==INVALID_SOCKET) continue;
        UnsignedInt request[8]={};
        if(!auth[n].begin(peers[n].value,true,cfg.token)){fprintf(log,"LIVE_AUTH_FAILED slot=%d error=%d\n",n,WSAGetLastError());fflush(log);return false;}
        if(!resyncWords(peers[n].value,request,8,false)){fprintf(log,"LIVE_REQUEST_READ_FAILED slot=%d error=%d\n",n,WSAGetLastError());fflush(log);return false;}
        if(!auth[n].tag(peers[n].value,1,request,8,nullptr,0,false)){fprintf(log,"LIVE_REQUEST_TAG_FAILED slot=%d\n",n);fflush(log);return false;}
        if(request[0]!=RECOVERY_MAGIC || request[1]!=RECOVERY_PROTOCOL || request[2]!=frame){fprintf(log,"LIVE_REQUEST_PROTOCOL_FAILED slot=%d peer_frame=%u host_frame=%u\n",n,request[2],frame);fflush(log);return false;}
        fprintf(log,"LIVE_MISMATCH_CONFIRMED slot=%d peer_crc=%08X peer_rng=%08X\n",n,request[5],request[6]); fflush(log);
        if(!transferStateDiagnostic(peers[n].value,auth[n],states[n],false) ||
           !privateHistoryRecordWire(peers[n].value,auth[n],privateHistoryRow(history,n),false))return false;
        UnsignedInt *vote=privateVote(table,n);
        vote[0]=request[5];vote[1]=request[6];vote[2]=request[7];
        recoveryProgress(RecoveryStage::Authenticate,++authenticatedPeers,cfg.humanCount-1);

    }
    fprintf(log,"PRIVATE_LAN_ALL_AUTHENTICATED peers=%d\n",accepted); fflush(log);
    recoveryProgress(RecoveryStage::Select);
    if(!privateValidateVotes(cfg,frame,table,crc,rng,hostVote[2]) ||
       !privateValidateHistory(cfg,frame,history,privateHistoryRow(history,cfg.localSlot)))return false;
    PrivateAuthority authority=privateSelectAuthority(table,cfg.humanCount);
    privateLogAuthority(log,authority,cfg.humanCount);
    const int soleOutlier=authority.outlier;
    const int outliers=cfg.humanCount-authority.agreeing;
    if(authority.donor<0)diagnostic="No strict majority of players agrees. Coordinator may choose a state group or end safely. Correctness cannot be independently determined.\n";
    else{
        char message[320];
        if(authority.twoPlayerFallback)
            snprintf(message,sizeof(message),"Two-player tie: using the lobby host fallback; correct state cannot be independently determined.\n");
        else
            snprintf(message,sizeof(message),"Re-sync authority: %s (%d of %d players agree).\n",privateDiagnosticPlayer(authority.donor).c_str(),authority.agreeing,cfg.humanCount);
        diagnostic=message;
        const UnsignedInt *reference=privateVote(table,authority.donor);
        for(int n=0;n<MAX_SLOTS;++n){
            if(!(roster&(1u<<n)) || n==authority.donor)continue;
            const UnsignedInt *vote=privateVote(table,n);
            appendStateDiagnostic(diagnostic,n,authority.donor,reference[0],reference[1],vote[0],vote[1],states[authority.donor],states[n]);
            if(reference[2]!=vote[2]){
                diagnostic+=privateDiagnosticPlayer(n)+": different next object ID.\n";
            }
        }
    }
    const bool rapid=privateLastSuccessfulRecovery && frame>=privateLastSuccessfulRecovery &&
                     frame-privateLastSuccessfulRecovery<300;
    const bool repeat=cfg.humanCount>=3 && soleOutlier>=0 && outliers==1 && soleOutlier==privatePreviousOutlier &&
                      cfg.peerIPs[soleOutlier]==privatePreviousOutlierIP && roster==privatePreviousRoster;
    const bool rapidTwoPlayer=rapid && cfg.humanCount==2 && authority.twoPlayerFallback;
    if(repeat)diagnostic+=soleOutlier==cfg.localSlot?"Repeated host outlier. Choose retry or end.\n":"Repeated sole outlier. Coordinator will choose kick, retry or end.\n";
    else if(rapidTwoPlayer)diagnostic+="Rapid repeated two-player mismatch. Coordinator may retry using the host fallback or end the match. Kick unavailable.\n";
    else if(rapid)diagnostic+="Rapid repeated mismatch without a confirmed recurring sole outlier. Ending match safely.\n";
    const bool manual=authority.donor<0;
    const int historyIndex=privateHistorySelection(history);
    const bool rollback=manual && !rapid && historyIndex>=0;
    if(rollback){
        diagnostic="No strict majority. All peers agree on a historical checkpoint and command history; attempting rollback.\n";
        const UnsignedInt checkpoint=privateHistoryEntry(privateHistoryRow(history,cfg.localSlot),historyIndex)[0];
        char detail[200];
        snprintf(detail,sizeof(detail),"Agreed checkpoint frame %u; replaying %u simulation frames. No player is identified as at fault.\n",
                 checkpoint,frame-checkpoint);
        diagnostic+=detail;
    }
    else if(manual && (privatePeriodicEnabled() || GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LIVE_ROLLBACK",nullptr,0)))diagnostic+="Historical checkpoint unavailable or not unanimous; manual selection remains available.\n";
    showPrivateDiagnostic(log,diagnostic);
    for(int n=0;n<MAX_SLOTS;++n)
        if(peers[n].value!=INVALID_SOCKET && (!privateVoteWire(peers[n].value,auth[n],table,true) ||
           !privateHistoryTableWire(peers[n].value,auth[n],history,true) || !transferPrivateDiagnostic(peers[n].value,auth[n],diagnostic,true))){
            fprintf(log,"PRIVATE_LAN_CONSENSUS_SEND_FAILED slot=%d wsa=%d\n",n,WSAGetLastError());fflush(log);return false;
        }

    int donor=authority.donor;
    if(manual && !rapid && !rollback)donor=privateChooseTieAuthority(table);
    const PrivateRecoveryChoice action=rollback?PRIVATE_ROLLBACK:donor<0?PRIVATE_ABORT:((repeat||rapidTwoPlayer)?privateHostChoice(repeat?soleOutlier:-1,cfg.localSlot,diagnostic):(rapid?PRIVATE_ABORT:PRIVATE_RETRY));
    const int kicked=action==PRIVATE_KICK?soleOutlier:-1;
    UnsignedInt choice[8]={RECOVERY_MAGIC,RECOVERY_PROTOCOL,frame,action,
                          kicked>0?(UnsignedInt)kicked:MAX_SLOTS,roster,kicked>0?roster&~(1u<<kicked):roster,
                          (action==PRIVATE_ABORT || action==PRIVATE_ROLLBACK)?MAX_SLOTS:(UnsignedInt)donor};
    if(!privateValidateDecision(cfg,frame,choice) || !privateResolveDecisionAuthority(table,authority,choice))return false;
    fprintf(log,"PRIVATE_LAN_DECISION action=%u target=%d old_mask=%02X new_mask=%02X frame=%u\n",action,kicked,choice[5],choice[6],frame);fflush(log);
    for(int n=0;n<MAX_SLOTS;++n)if(peers[n].value!=INVALID_SOCKET)
        if(!privateDecisionWire(peers[n].value,auth[n],choice,7,true))return false;
    for(int n=0;n<MAX_SLOTS;++n)if(peers[n].value!=INVALID_SOCKET){
        UnsignedInt ack[8]={};
        if(!privateDecisionWire(peers[n].value,auth[n],ack,8,false) || memcmp(ack,choice,sizeof(choice)))return false;
    }
    for(int n=0;n<MAX_SLOTS;++n)if(peers[n].value!=INVALID_SOCKET)
        if(!privateDecisionWire(peers[n].value,auth[n],choice,9,true))return false;
    if(action==PRIVATE_ABORT)return false;
    if(action==PRIVATE_ROLLBACK){
        for(int n=0;n<MAX_SLOTS;++n)if(peers[n].value!=INVALID_SOCKET && !privateSetRestoreTimeout(peers[n].value))return false;
        UnsignedInt result[7]={};
        if(!rollback || !privateReplayLiveCheckpoint(log,cfg,frame,historyIndex,privateHistoryEntry(privateHistoryRow(history,cfg.localSlot),historyIndex),result))return false;
        unsigned verifiedPeers=0;
        recoveryProgress(RecoveryStage::Verify,0,accepted);
        for(int n=0;n<MAX_SLOTS;++n)if(peers[n].value!=INVALID_SOCKET){
            UnsignedInt ack[7]={};
            if(!resyncWords(peers[n].value,ack,7,false) || !auth[n].tag(peers[n].value,14,ack,7,nullptr,0,false) ||
               memcmp(ack,result,sizeof(result)))return false;
            recoveryProgress(RecoveryStage::Verify,++verifiedPeers,accepted);
        }
        fprintf(log,"PRIVATE_LAN_ROLLBACK_ALL_READY peers=%d frame=%u crc=%08X rng=%08X counter=%u\n",accepted,frame,result[3],result[4],result[5]);fflush(log);
        for(int n=0;n<MAX_SLOTS;++n)if(peers[n].value!=INVALID_SOCKET)
            if(!resyncWords(peers[n].value,result,7,true)||!auth[n].tag(peers[n].value,15,result,7,nullptr,0,true))return false;
        privatePreviousOutlier=-1;privatePreviousOutlierIP=0;privatePreviousRoster=roster;
        fprintf(log,"LIVE_HOST_RESUME frame=%u crc=%08X rng=%08X\n",frame,result[3],result[4]);fflush(log);
        return true;
    }
    if(manual)privateLogManualAuthority(log,authority,cfg.humanCount);
    if(kicked>0){peers[kicked].close();--accepted;}
    for(int n=0;n<MAX_SLOTS;++n)
        if(peers[n].value!=INVALID_SOCKET && !privateSetRestoreTimeout(peers[n].value))return false;

    PrivateOriginalSnapshot original;
    if(!privatePreserveOriginal(log,cfg,frame,table,original,archivePath))return false;
    UnsignedInt available=original.available?(1u<<cfg.localSlot):0;
    for(int n=0;n<MAX_SLOTS;++n)if(peers[n].value!=INVALID_SOCKET){
        bool backup=false;
        if(!privateBackupAvailabilityWire(peers[n].value,auth[n],frame,n,backup,false))return false;
        if(backup)available|=1u<<n;
    }
    for(int n=0;n<MAX_SLOTS;++n)if(peers[n].value!=INVALID_SOCKET)
        if(!privateBackupMaskWire(peers[n].value,auth[n],frame,choice[6],available,true))return false;
    int donors[MAX_SLOTS]={};
    const int count=privateCandidateOrder(table,choice[6],available,authority.donor,donors);
    fprintf(log,"PRIVATE_LAN_BACKUP_MASK available=%02X candidates=%d\n",available,count);fflush(log);
    int finalDonor=-1;
    for(int round=0;round<count;++round){
        const int donor=donors[round];
        const UnsignedInt *vote=privateVote(table,donor);
        privateCandidateAnnouncement(log,table,round,donor,authority.donor);
        recoveryProgress(RecoveryStage::Transfer);
        AsciiString path=original.path;
        std::vector<unsigned char> received;
        UnsignedInt receivedHeader[7]={};
        std::vector<unsigned char> *data=&original.data;
        UnsignedInt *header=original.header;
        const UnsignedInt domain=privateCandidateDomain(round);
        if(donor!=cfg.localSlot){
            if(peers[donor].value==INVALID_SOCKET ||
               !privateSnapshotWire(log,peers[donor].value,auth[donor],domain,receivedHeader,received,frame,vote[0],vote[1],false) ||
               !privateWriteReceivedSnapshot(received,path))return false;
            header=receivedHeader;data=&received;
            fprintf(log,"LIVE_DONOR_SNAPSHOT_RECEIVED slot=%d bytes=%u payload_crc=%08X round=%d\n",
                donor,header[5],header[6],round);fflush(log);
        }
        for(int n=0;n<MAX_SLOTS;++n)if(peers[n].value!=INVALID_SOCKET){
            if(!privateSnapshotWire(log,peers[n].value,auth[n],domain+1,header,*data,frame,vote[0],vote[1],true))return false;
            fprintf(log,"LIVE_SNAPSHOT_SENT slot=%d bytes=%u payload_crc=%08X round=%d\n",n,header[5],header[6],round);fflush(log);
        }
        PrivateRestoreState local=privateRestoreCandidate(log,cfg,path,frame,roster,vote,round,&states[donor]);
        bool allVerified=local.verdict==PRIVATE_RESTORE_VERIFIED;
        bool allNormalized=local.verdict==PRIVATE_RESTORE_NORMALIZED;
        bool fatal=local.verdict==PRIVATE_RESTORE_FATAL;
        fprintf(log,"PRIVATE_LAN_CANDIDATE_REPORT round=%d slot=%d verdict=%u crc=%08X rng=%08X counter=%u\n",
            round,cfg.localSlot,(unsigned)local.verdict,local.crc,local.rng,local.counter);fflush(log);
        for(int n=0;n<MAX_SLOTS;++n)if(peers[n].value!=INVALID_SOCKET){
            PrivateRestoreState remote;
            if(!privateCandidateReportWire(peers[n].value,auth[n],frame,round,donor,n,vote,remote,false))return false;
            allVerified=allVerified && remote.verdict==PRIVATE_RESTORE_VERIFIED;
            allNormalized=allNormalized && remote.verdict==PRIVATE_RESTORE_NORMALIZED &&
                remote.frame==local.frame && remote.crc==local.crc && remote.rng==local.rng && remote.counter==local.counter;
            fatal=fatal || remote.verdict==PRIVATE_RESTORE_FATAL;
            fprintf(log,"PRIVATE_LAN_CANDIDATE_REPORT round=%d slot=%d verdict=%u crc=%08X rng=%08X counter=%u\n",
                round,n,(unsigned)remote.verdict,remote.crc,remote.rng,remote.counter);fflush(log);
        }
        PrivateCandidateDecision decision=allVerified?PRIVATE_CANDIDATE_COMMIT:
            allNormalized?PRIVATE_CANDIDATE_COMMIT_NORMALIZED:
            (!fatal && round+1<count?PRIVATE_CANDIDATE_NEXT:PRIVATE_CANDIDATE_ABORT);
        fprintf(log,"PRIVATE_LAN_CANDIDATE_DECISION round=%d donor=%d action=%u\n",round,donor,(unsigned)decision);fflush(log);
        for(int n=0;n<MAX_SLOTS;++n)if(peers[n].value!=INVALID_SOCKET)
            if(!privateCandidateDecisionWire(peers[n].value,auth[n],frame,round,donor,available,decision,true))return false;
        if(decision==PRIVATE_CANDIDATE_ABORT)return false;
        if(decision==PRIVATE_CANDIDATE_NEXT)continue;
        finalDonor=donor;crc=local.crc;rng=local.rng;
        if(decision==PRIVATE_CANDIDATE_COMMIT_NORMALIZED){
            fprintf(log,"PRIVATE_LAN_NORMALIZED_CONSENSUS donor=%d original=%08X adopted=%08X rng=%08X counter=%u peers=%d\n",
                donor,vote[0],crc,rng,local.counter,accepted+1);fflush(log);
            if(!TheGlobalData->m_headless && TheInGameUI)
                TheInGameUI->message(UnicodeString(L"All players agree on the restored game. Completing final verification."));
        }
        fprintf(log,"PRIVATE_LAN_CANDIDATE_COMMITTED round=%d donor=%d crc=%08X rng=%08X\n",round,donor,crc,rng);fflush(log);
        break;
    }
    if(finalDonor<0)return false;
    // The payload is the unmodified selected authority state. Apply the authenticated
    // disconnect locally, then each survivor applies it after loading.
    if(kicked>0){
        if(!privateLanRecoveryNetworkRemove(kicked) || !privateCheckRoster(choice[6]) ||
           TheGameLogic->getFrame()!=frame || TheGameLogic->getCRC(CRC_RECALC)!=crc || GetGameLogicRandomSeedCRC()!=rng)return false;
        fprintf(log,"PRIVATE_LAN_KICK_REMOVED slot=%d mask=%02X frame=%u\n",kicked,choice[6],frame);fflush(log);
    }
    unsigned verifiedPeers=0;
    recoveryProgress(RecoveryStage::Verify,0,accepted);
    for(int n=0;n<MAX_SLOTS;++n)
    {
        SOCKET sock=peers[n].value;
        if(sock==INVALID_SOCKET) continue;
        UnsignedInt ack[6]={};
        if(!resyncWords(sock,ack,6,false) || !auth[n].tag(sock,3,ack,6,nullptr,0,false) ||
           ack[0]!=RECOVERY_MAGIC || ack[1]!=RECOVERY_PROTOCOL || ack[2]!=frame ||
           ack[3]!=crc || ack[4]!=rng || ack[5]!=choice[6]) return false;
        fprintf(log,"PRIVATE_LAN_ACK slot=%d frame=%u crc=%08X rng=%08X\n",n,frame,crc,rng); fflush(log);
        recoveryProgress(RecoveryStage::Verify,++verifiedPeers,accepted);
    }
    // Barrier: no release until every surviving client has restored and
    // verified both the snapshot and the identical reduced roster.
    if(!privateLanRecoveryNetworkResume(kicked))return false;
    fprintf(log,"PRIVATE_LAN_ALL_READY peers=%d frame=%u\n",accepted,frame); fflush(log);
    for(int n=0;n<MAX_SLOTS;++n)
    {
        SOCKET sock=peers[n].value;
        if(sock==INVALID_SOCKET) continue;
        UnsignedInt resume[3]={RECOVERY_MAGIC,RECOVERY_PROTOCOL,frame};
        if(!resyncWords(sock,resume,3,true) || !auth[n].tag(sock,4,resume,3,nullptr,0,true)) return false;
    }
    if(kicked>0){
        privatePreviousOutlier=-1;privatePreviousOutlierIP=0;privatePreviousRoster=choice[6];
        fprintf(log,"PRIVATE_LAN_KICK_RESUME slot=%d survivors=%d mask=%02X\n",kicked,accepted+1,choice[6]);
        privateLastKickFrame=frame;privateLastKickedSlot=kicked;
        if(!TheGlobalData->m_headless && TheInGameUI){
            UnicodeString message;
            message.format(L"%ls (slot %d) removed after repeated divergence. Match resumed.",
                TheLAN->GetMyGame()->getConstLANSlot(kicked)->getName().str(),kicked+1);
            TheInGameUI->message(message);
        }
    }else{
        privatePreviousOutlier=finalDonor==authority.donor && cfg.humanCount>=3 && outliers==1?soleOutlier:-1;
        privatePreviousOutlierIP=privatePreviousOutlier>=0?cfg.peerIPs[privatePreviousOutlier]:0;
        privatePreviousRoster=roster;
    }
    fprintf(log,"LIVE_HOST_RESUME frame=%u crc=%08X rng=%08X\n",frame,crc,rng);
    return true;
}

static bool checkpointPeerRecovery(FILE *log, const char *role, UnsignedInt frame, UnsignedInt crc, UnsignedInt rng,const std::string &archivePath={})
{
    const bool host = strcmp(role,"host") == 0;
    if (!host && strcmp(role,"client") != 0) return false;
    const bool privateMode=GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_TOKEN",nullptr,0)!=0;
    const bool native = privateMode || GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0)!=0;
    PrivateLanRecoveryConfig cfg;
    if(privateMode && (!privateLanConfig(cfg) || cfg.host!=host)) return false;
    if(privateMode){fprintf(log,"PRIVATE_LAN_COORDINATOR slot=%d roster=%02X\n",cfg.coordinatorSlot,privateRosterMask(cfg));fflush(log);}
    if (!privateMode && (!TheGlobalData->m_headless || (TheNetwork && !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LAN", nullptr, 0)))) return false;
    char portText[16], session[65];
    unsigned long port=cfg.port;
    if(!privateMode)
    {
        DWORD pn = GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PEER_PORT",portText,sizeof(portText));
        DWORD sn = GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PEER_TOKEN",session,sizeof(session));
        if (!pn || pn >= sizeof(portText) || sn != 32) return false;
        char *end = nullptr;
        port = strtoul(portText,&end,10);
        if (*end || port < 1024 || port > 65535) return false;
    }
    struct PrivatePumpScope{
        PrivatePumpScope(bool active){privateRecoveryPumpWait=active;}
        ~PrivatePumpScope(){privateRecoveryPumpWait=false;}
    } pumpScope(privateMode);
    ResyncWinsock winsock;
    if(privateMode && host) return winsock.ready && privateHostRecovery(log,cfg,frame,crc,rng,archivePath);
    ResyncSocket peer;
    if(privateMode)recoveryProgress(RecoveryStage::Connecting);
    if (!winsock.ready || !resyncConnect(peer,host,(unsigned short)port,privateMode?&cfg:nullptr))
    {
        fprintf(log,"LIVE_TRANSPORT_CONNECTION_FAILED error=%d\n", WSAGetLastError());
        return false;
    }
    fprintf(log,"LIVE_PEER_CONNECTED role=%s frame=%u\n",role,frame); fflush(log);

    ResyncAuth auth;
    if(privateMode)recoveryProgress(RecoveryStage::Authenticate);
    if(privateMode && !auth.begin(peer.value,host,cfg.token)) return false;
    if(privateMode)privateRecoveryPumpWait=false;
    if (host)
    {
        char receivedToken[32];
        UnsignedInt request[7] = {};
        if(privateMode)
        {
            if(!resyncWords(peer.value,request,7,false) || !auth.tag(peer.value,1,request,7,nullptr,0,false)) return false;
        }
        else if (!resyncTransfer(peer.value, receivedToken, sizeof(receivedToken), false) ||
            memcmp(receivedToken, session, sizeof(receivedToken)) ||
            !resyncWords(peer.value, request, 7, false)) return false;
        // Both engines really started from the same state; the client must now differ.
        if (request[0] != RECOVERY_MAGIC || request[1] != RECOVERY_PROTOCOL ||
            request[2] != frame || (!native && (request[3] != crc || request[4] != rng)) ||
            (!privateMode && request[5] == crc) || (!native && request[6] == rng)) return false;
        fprintf(log,"LIVE_MISMATCH_CONFIRMED peer_crc=%08X peer_rng=%08X\n",request[5],request[6]); fflush(log);

        const SaveResult saved = TheGameState->saveGame("resync-host.sav",UnicodeString(L"Live peer checkpoint"),SAVE_FILE_TYPE_NORMAL);
        if (saved.saveCode != SC_OK || TheGameLogic->getFrame()!=frame ||
            TheGameLogic->getCRC(CRC_RECALC)!=crc || GetGameLogicRandomSeedCRC()!=rng) return false;
        AsciiString path = TheGameState->getSaveGamePathForRead(saved.filename);
        FILE *file = fopen(path.str(),"rb");
        if (!file) return false;
        if (fseek(file,0,SEEK_END)) { fclose(file); return false; }
        long size = ftell(file);
        if (size <= 0 || (unsigned long)size > RECOVERY_LIMIT || fseek(file,0,SEEK_SET))
        { fclose(file); return false; }
        std::vector<unsigned char> data((size_t)size);
        bool ok = fread(data.data(),1,data.size(),file)==data.size();
        fclose(file);
        if (!ok) return false;
        CRC checksum; checksum.computeCRC(data.data(),(Int)data.size());
        UnsignedInt header[7] = {RECOVERY_MAGIC,RECOVERY_PROTOCOL,frame,crc,rng,(UnsignedInt)data.size(),checksum.get()};
        if (!resyncWords(peer.value,header,7,true) ||
            !resyncTransfer(peer.value,data.data(),data.size(),true) || (privateMode && !auth.tag(peer.value,2,header,7,data.data(),data.size(),true))) return false;
        fprintf(log,"LIVE_SNAPSHOT_SENT bytes=%u payload_crc=%08X\n",header[5],header[6]); fflush(log);
        UnsignedInt ack[5] = {};
        if (!resyncWords(peer.value,ack,5,false) || (privateMode && !auth.tag(peer.value,3,ack,5,nullptr,0,false)) || ack[0]!=RECOVERY_MAGIC ||
            ack[1]!=RECOVERY_PROTOCOL || ack[2]!=frame || ack[3]!=crc || ack[4]!=rng) return false;
        UnsignedInt resume[3] = {RECOVERY_MAGIC,RECOVERY_PROTOCOL,frame};
        if (!resyncWords(peer.value,resume,3,true) || (privateMode && !auth.tag(peer.value,4,resume,3,nullptr,0,true))) return false;
        fprintf(log,"LIVE_HOST_RESUME frame=%u crc=%08X rng=%08X\n",frame,crc,rng);
        return true;
    }

    // Test-only injected divergence: damage the actual logic RNG, not a reported checksum.
    if (!native)
    {
        GameLogicRandomState damaged=GetGameLogicRandomState();
        damaged.seed[0] ^= 0x80000001u;
        RestoreGameLogicRandomState(damaged);
    }
    UnsignedInt badCRC=TheGameLogic->getCRC(CRC_RECALC), badRNG=GetGameLogicRandomSeedCRC();
    if (!native && (badCRC==crc || badRNG==rng)) return false;
    fprintf(log,"LIVE_MISMATCH_INJECTED frame=%u crc=%08X rng=%08X\n",frame,badCRC,badRNG); fflush(log);
    const UnsignedInt localCounter=(UnsignedInt)TheGameLogic->getObjectIDCounter();
    UnsignedInt request[8] = {RECOVERY_MAGIC,RECOVERY_PROTOCOL,frame,crc,rng,badCRC,badRNG,localCounter};
    if ((!privateMode && !resyncTransfer(peer.value,session,32,true)) || !resyncWords(peer.value,request,privateMode?8:7,true) || (privateMode && !auth.tag(peer.value,1,request,8,nullptr,0,true))) return false;
    int kicked=-1;
    UnsignedInt survivorMask=0;
    UnsignedInt table[PRIVATE_VOTE_WORDS]={};
    PrivateAuthority authority;
    UnsignedInt selectedCRC=0,selectedRNG=0,selectedCounter=0;
    UnsignedInt restoredCRC=0,restoredRNG=0;
    if(privateMode){
        PrivateStateDiagnostic state;state.collect();
        UnsignedInt localHistory[PRIVATE_HISTORY_WORDS]={},history[PRIVATE_HISTORY_TABLE_WORDS]={};
        privateLocalHistory(log,cfg,frame,localHistory);
        if(!transferStateDiagnostic(peer.value,auth,state,true) ||
           !privateHistoryRecordWire(peer.value,auth,localHistory,true))return false;
        if(!privateVoteWire(peer.value,auth,table,false) || !privateValidateVotes(cfg,frame,table,badCRC,badRNG,localCounter) ||
           !privateHistoryTableWire(peer.value,auth,history,false) || !privateValidateHistory(cfg,frame,history,localHistory)){
            fprintf(log,"PRIVATE_LAN_CONSENSUS_RECEIVE_FAILED wsa=%d\n",WSAGetLastError());fflush(log);return false;
        }
        recoveryProgress(RecoveryStage::Select);
        authority=privateSelectAuthority(table,cfg.humanCount);
        privateLogAuthority(log,authority,cfg.humanCount);
        const bool manual=authority.donor<0;
        std::string diagnostic;
        if(!transferPrivateDiagnostic(peer.value,auth,diagnostic,false))return false;
        showPrivateDiagnostic(log,diagnostic);
        // A host may be reading the manual confirmation dialog. This wait is
        // bounded; no peer can enter the simulation without the signed commit.
        DWORD wait=120000;
        if(setsockopt(peer.value,SOL_SOCKET,SO_RCVTIMEO,(const char*)&wait,sizeof(wait)))return false;
        UnsignedInt choice[8]={};
        if(!privateDecisionWire(peer.value,auth,choice,7,false) || !privateValidateDecision(cfg,frame,choice) ||
            !privateResolveDecisionAuthority(table,authority,choice) ||
            (choice[3]==PRIVATE_ROLLBACK && !privateHistoryUnanimous(history)))return false;
        wait=15000;
        if(setsockopt(peer.value,SOL_SOCKET,SO_RCVTIMEO,(const char*)&wait,sizeof(wait)))return false;
        if(!privateDecisionWire(peer.value,auth,choice,8,true))return false;
        UnsignedInt commit[8]={};
        if(!privateDecisionWire(peer.value,auth,commit,9,false) || memcmp(commit,choice,sizeof(commit)))return false;
        survivorMask=choice[6];
        if(choice[3]==PRIVATE_ABORT)return false;
        if(choice[3]==PRIVATE_ROLLBACK){
            UnsignedInt result[7]={},released[7]={};
            const int historyIndex=privateHistorySelection(history);
            if(historyIndex<0 || !privateSetRestoreTimeout(peer.value) || !privateReplayLiveCheckpoint(log,cfg,frame,historyIndex,privateHistoryEntry(localHistory,historyIndex),result) ||
               !resyncWords(peer.value,result,7,true) || !auth.tag(peer.value,14,result,7,nullptr,0,true) ||
               !resyncWords(peer.value,released,7,false) || !auth.tag(peer.value,15,released,7,nullptr,0,false) ||
               memcmp(result,released,sizeof(result)))return false;
            fprintf(log,"LIVE_CLIENT_RESUME frame=%u crc=%08X rng=%08X\n",frame,result[3],result[4]);fflush(log);
            return true;
        }
        if(manual)privateLogManualAuthority(log,authority,cfg.humanCount);
        const UnsignedInt *selected=privateVote(table,authority.donor);
        selectedCRC=selected[0];selectedRNG=selected[1];selectedCounter=selected[2];
        if(choice[3]==PRIVATE_KICK){
            kicked=(int)choice[4];
            if(kicked==cfg.localSlot){
                fprintf(log,"PRIVATE_LAN_KICKED slot=%d frame=%u mask=%02X\n",kicked,frame,survivorMask);fflush(log);
                privateKickLocal=true;
                return false;
            }
        }
        if(!privateSetRestoreTimeout(peer.value))return false;
        PrivateOriginalSnapshot original;
        if(!privatePreserveOriginal(log,cfg,frame,table,original,archivePath) ||
           !privateBackupAvailabilityWire(peer.value,auth,frame,cfg.localSlot,original.available,true))return false;
        UnsignedInt available=0;
        if(!privateBackupMaskWire(peer.value,auth,frame,survivorMask,available,false) ||
           !!(available&(1u<<cfg.localSlot))!=original.available)return false;
        int donors[MAX_SLOTS]={};
        const int count=privateCandidateOrder(table,survivorMask,available,authority.donor,donors);
        fprintf(log,"PRIVATE_LAN_BACKUP_MASK available=%02X candidates=%d\n",available,count);fflush(log);
        bool committed=false;
        for(int round=0;round<count;++round){
            const int donor=donors[round];
            const UnsignedInt *vote=privateVote(table,donor);
            const UnsignedInt domain=privateCandidateDomain(round);
            privateCandidateAnnouncement(log,table,round,donor,authority.donor);
            recoveryProgress(RecoveryStage::Transfer);
            if(donor==cfg.localSlot){
                if(!original.available || !privateSnapshotWire(log,peer.value,auth,domain,original.header,original.data,frame,vote[0],vote[1],true))return false;
                fprintf(log,"LIVE_DONOR_SNAPSHOT_SENT slot=%d bytes=%u payload_crc=%08X round=%d\n",
                    cfg.localSlot,original.header[5],original.header[6],round);fflush(log);
            }
            UnsignedInt header[7]={};
            std::vector<unsigned char> data;
            AsciiString path;
            if(!privateSnapshotWire(log,peer.value,auth,domain+1,header,data,frame,vote[0],vote[1],false) ||
               !privateWriteReceivedSnapshot(data,path))return false;
            fprintf(log,"LIVE_SNAPSHOT_RECEIVED bytes=%u payload_crc=%08X round=%d\n",header[5],header[6],round);fflush(log);
            PrivateRestoreState local=privateRestoreCandidate(log,cfg,path,frame,table[3],vote,round,nullptr);
            if(!privateCandidateReportWire(peer.value,auth,frame,round,donor,cfg.localSlot,vote,local,true))return false;
            PrivateCandidateDecision decision=PRIVATE_CANDIDATE_ABORT;
            if(!privateCandidateDecisionWire(peer.value,auth,frame,round,donor,available,decision,false))return false;
            fprintf(log,"PRIVATE_LAN_CANDIDATE_DECISION round=%d donor=%d action=%u\n",round,donor,(unsigned)decision);fflush(log);
            if(decision==PRIVATE_CANDIDATE_ABORT)return false;
            if(decision==PRIVATE_CANDIDATE_NEXT){
                if(local.verdict==PRIVATE_RESTORE_FATAL || round+1>=count)return false;
                continue;
            }
            if(decision==PRIVATE_CANDIDATE_COMMIT_NORMALIZED){
                if(local.verdict!=PRIVATE_RESTORE_NORMALIZED)return false;
                fprintf(log,"PRIVATE_LAN_NORMALIZED_CONSENSUS donor=%d original=%08X adopted=%08X rng=%08X counter=%u\n",
                    donor,vote[0],local.crc,local.rng,local.counter);fflush(log);
                if(!TheGlobalData->m_headless && TheInGameUI)
                    TheInGameUI->message(UnicodeString(L"All players agree on the restored game. Completing final verification."));
            }else if(local.verdict!=PRIVATE_RESTORE_VERIFIED)return false;
            committed=true;restoredCRC=local.crc;restoredRNG=local.rng;
            fprintf(log,"PRIVATE_LAN_CANDIDATE_COMMITTED round=%d donor=%d crc=%08X rng=%08X\n",round,donor,restoredCRC,restoredRNG);fflush(log);
            break;
        }
        if(!committed)return false;
    }
    else
    {
        UnsignedInt header[7] = {};
        if (!resyncWords(peer.value,header,7,false) ||
            header[0]!=RECOVERY_MAGIC || header[1]!=RECOVERY_PROTOCOL ||
            header[2]!=frame || (privateMode && (header[3]!=selectedCRC || header[4]!=selectedRNG)) || (!native && (header[3]!=crc || header[4]!=rng)) || (native && !privateMode && header[3]==crc) ||
            !header[5] || header[5]>RECOVERY_LIMIT) return false;
        std::vector<unsigned char> data(header[5]);
        if (!resyncTransfer(peer.value,data.data(),data.size(),false,privateMode) || (privateMode && !auth.tag(peer.value,2,header,7,data.data(),data.size(),false))) return false;
        CRC checksum; checksum.computeCRC(data.data(),(Int)data.size());
        if (checksum.get()!=header[6]) return false;
        // Fixed local filename: a network peer cannot choose a path.
        AsciiString path=TheGlobalData->getPath_UserData(); path.concat("resync-received.sav");
        FILE *file=fopen(path.str(),"wb");
        if (!file) return false;
        bool ok=fwrite(data.data(),1,data.size(),file)==data.size();
        ok = fclose(file)==0 && ok;
        if (!ok) return false;
        fprintf(log,"LIVE_SNAPSHOT_RECEIVED bytes=%u payload_crc=%08X\n",header[5],header[6]); fflush(log);

        AvailableGameInfo info;
        CreateDirectoryA(TheGameState->getSaveDirectory().str(),nullptr);
        info.filename=path;
        info.next=nullptr; info.prev=nullptr;
        TheGameState->getSaveGameInfoFromFile(path,&info.saveGameInfo);
        NetworkInterface *originalNetwork=TheNetwork;
        struct ScopedRecoveryLoad
        {
            ScopedRecoveryLoad(bool active):enabled(active)
            { if(enabled) SetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE","1"); }
            ~ScopedRecoveryLoad()
            { if(enabled) SetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE",nullptr); }
            bool enabled;
        };
        if(privateMode)recoveryProgress(RecoveryStage::Restore);
        if(privateMode) privateRestoreTestDelay(log,"GENERALS_RESYNC_TEST_GUEST_RESTORE_DELAY_MS","GUEST");
        for(int restoreAttempt=0;restoreAttempt<(privateMode?2:1);++restoreAttempt)
        {
            SaveCode loaded;
            { ScopedRecoveryLoad scope(originalNetwork!=nullptr); loaded=TheGameState->loadGame(info); }
            if (originalNetwork && originalNetwork != TheNetwork)
            { fprintf(log,"LIVE_NETWORK_NOT_PRESERVED\n"); return false; }
            if (originalNetwork) fprintf(log,"LIVE_NETWORK_PRESERVED local_slot=%u\n",TheNetwork->getLocalPlayerID());
            if (loaded!=SC_OK) { fprintf(log,"LIVE_LOAD_FAILED code=%d\n",(int)loaded); return false; }
            restoredCRC=checkpointCRC("after-live-load"); restoredRNG=GetGameLogicRandomSeedCRC();
            if (TheGameLogic->getFrame()!=frame || restoredCRC!=header[3] || restoredRNG!=header[4] ||
                (privateMode && ((UnsignedInt)TheGameLogic->getObjectIDCounter()!=selectedCounter ||
                    !privateCheckRoster(table[3]) || privateTestRejectFirstRestore(log,restoreAttempt))))
            {
                fprintf(log,"LIVE_RESTORE_DIVERGED frame=%u crc=%08X rng=%08X\n",(unsigned int)TheGameLogic->getFrame(),restoredCRC,restoredRNG);
                if(privateMode && restoreAttempt==0 && TheGameLogic->getFrame()==frame && privateCheckRoster(table[3])){
                    fprintf(log,"PRIVATE_LAN_RESTORE_RETRY role=guest attempt=2\n");fflush(log);
                    continue;
                }
                return false;
            }
            break;
        }
    }
    if(kicked>0){
        if(!privateLanRecoveryNetworkRemove(kicked) || !privateCheckRoster(survivorMask) ||
           TheGameLogic->getFrame()!=frame || TheGameLogic->getCRC(CRC_RECALC)!=restoredCRC || GetGameLogicRandomSeedCRC()!=restoredRNG)return false;
        fprintf(log,"PRIVATE_LAN_KICK_REMOVED slot=%d mask=%02X frame=%u\n",kicked,survivorMask,frame);fflush(log);
    }
    if(privateMode)recoveryProgress(RecoveryStage::Verify);
    UnsignedInt ack[6] = {RECOVERY_MAGIC,RECOVERY_PROTOCOL,frame,restoredCRC,restoredRNG,survivorMask};
    if (!resyncWords(peer.value,ack,privateMode?6:5,true) || (privateMode && !auth.tag(peer.value,3,ack,6,nullptr,0,true))) return false;
    UnsignedInt resume[3] = {};
    if (!resyncWords(peer.value,resume,3,false) || (privateMode && !auth.tag(peer.value,4,resume,3,nullptr,0,false)) || resume[0]!=RECOVERY_MAGIC ||
        resume[1]!=RECOVERY_PROTOCOL || resume[2]!=frame) return false;
    if(privateMode && !privateLanRecoveryNetworkResume(kicked))return false;
    if(kicked>0){
        fprintf(log,"PRIVATE_LAN_KICK_RESUME slot=%d mask=%02X\n",kicked,survivorMask);
        privateLastKickFrame=frame;privateLastKickedSlot=kicked;
        if(!TheGlobalData->m_headless && TheInGameUI){
            UnicodeString message;
            message.format(L"%ls (slot %d) removed after repeated divergence. Match resumed.",
                TheLAN->GetMyGame()->getConstLANSlot(kicked)->getName().str(),kicked+1);
            TheInGameUI->message(message);
        }
    }
    fprintf(log,"LIVE_CLIENT_RESUME frame=%u crc=%08X rng=%08X\n",frame,restoredCRC,restoredRNG);
    return true;
}
} // namespace
bool generatePrivateLanSessionCode(char code[33])
{
    unsigned char bytes[16]={};
    if(BCryptGenRandom(nullptr,bytes,sizeof(bytes),BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0) return false;
    const char hex[]="0123456789abcdef";
    for(int n=0;n<16;++n){code[n*2]=hex[bytes[n]>>4];code[n*2+1]=hex[bytes[n]&15];}
    code[32]=0;
    return true;
}

// Each CRC is tagged with its source simulation frame, not its later
// command execution frame. Network run-ahead may place samples in different
// command lists; collect the entire roster before making a shared decision.
struct PrivateCRCSample
{
    UnsignedInt firstSeen=0;
    UnsignedInt mask=0;
    UnsignedInt crc[MAX_SLOTS]={};
};
static std::map<UnsignedInt,PrivateCRCSample> privateCRCSamples;
static UnsignedInt privateCRCIgnoreThrough=0;
static UnsignedInt privateCRCRoster=0;

// Keep recent native checksum samples in memory, not on disk every frame.
// This timeline distinguishes the first observed disagreement from the later
// recovery boundary where component diagnostics and snapshots are collected.
enum PrivateCRCOutcome { PRIVATE_CRC_AGREED, PRIVATE_CRC_DIFFERENT, PRIVATE_CRC_INCOMPLETE, PRIVATE_CRC_DUPLICATE };
struct PrivateCRCHistoryEntry
{
    UnsignedInt sourceFrame=0, observedFrame=0, expected=0;
    PrivateCRCSample sample;
    PrivateCRCOutcome outcome=PRIVATE_CRC_AGREED;
};
static constexpr unsigned PRIVATE_CRC_HISTORY_LIMIT=64;
static PrivateCRCHistoryEntry privateCRCHistory[PRIVATE_CRC_HISTORY_LIMIT];
static unsigned privateCRCHistoryStart=0, privateCRCHistoryCount=0;
static void rememberPrivateCRC(UnsignedInt source,UnsignedInt observed,UnsignedInt expected,
                               const PrivateCRCSample &sample,PrivateCRCOutcome outcome)
{
    const unsigned index=(privateCRCHistoryStart+privateCRCHistoryCount)%PRIVATE_CRC_HISTORY_LIMIT;
    privateCRCHistory[index]={source,observed,expected,sample,outcome};
    if(privateCRCHistoryCount<PRIVATE_CRC_HISTORY_LIMIT)++privateCRCHistoryCount;
    else privateCRCHistoryStart=(privateCRCHistoryStart+1)%PRIVATE_CRC_HISTORY_LIMIT;
    if(operationSalvageOpeningEnabled() && salvageTelemetryEnabled())
    {
        char json[768];int used=snprintf(json,sizeof(json),
            "{\"event\":\"crc_group\",\"source_frame\":%u,\"expected_mask\":%u,\"received_mask\":%u,\"outcome\":%d,\"peers\":{",
            source,expected,sample.mask,(int)outcome);
        bool first=true;
        for(int n=0;n<MAX_SLOTS && used>0 && used<(int)sizeof(json)-32;++n)
            if(sample.mask&(1u<<n)){
                used+=snprintf(json+used,sizeof(json)-used,"%s\"%d\":\"%08X\"",first?"":",",n,sample.crc[n]);first=false;
            }
        if(used>0 && used<(int)sizeof(json)-3){memcpy(json+used,"}}",3);salvageTelemetryEmit("crc",observed,json);}
    }
}
static void writePrivateCRCTrace(FILE *log)
{
    fprintf(log,"PRIVATE_LAN_CRC_HISTORY_BEGIN count=%u\n",privateCRCHistoryCount);
    const char *names[]={"agreed","different","incomplete","conflicting-duplicate"};
    for(unsigned i=0;i<privateCRCHistoryCount;++i){
        const auto &e=privateCRCHistory[(privateCRCHistoryStart+i)%PRIVATE_CRC_HISTORY_LIMIT];
        fprintf(log,"CRC_SAMPLE source=%u observed=%u first_seen=%u expected=%02X received=%02X outcome=%s",
                e.sourceFrame,e.observedFrame,e.sample.firstSeen,e.expected,e.sample.mask,names[e.outcome]);
        for(int n=0;n<MAX_SLOTS;++n)if(e.sample.mask&(1u<<n))
            fprintf(log," slot%d=%08X",n+1,e.sample.crc[n]);
        fputc('\n',log);
    }
    fprintf(log,"PRIVATE_LAN_CRC_HISTORY_END\n");
    fflush(log);
}
static void resetPrivateCRCSamples(UnsignedInt through)
{
    privateCRCSamples.clear();
    privateCRCHistoryStart=privateCRCHistoryCount=0;
    privateCRCIgnoreThrough=through;
    privateCRCRoster=0;
}
bool privateLanTagCRC()
{
    PrivateLanRecoveryConfig cfg;
    return privateLanConfig(cfg);
}
bool privateLanCollectCRC(Int slot, UnsignedInt sampleFrame, UnsignedInt crc)
{
    PrivateLanRecoveryConfig cfg;
    if(!privateLanConfig(cfg)) return false;
    const UnsignedInt now=TheGameLogic->getFrame();
    if(slot<0 || slot>=MAX_SLOTS || sampleFrame>now) return false;
    const UnsignedInt expected=privateRosterMask(cfg);
    // A completed CRC group from an old roster cannot be compared with the
    // new roster. Discard pending groups at the confirmed departure boundary.
    if(privateCRCRoster && privateCRCRoster!=expected){
        privateCRCSamples.clear();
        if(privateCRCIgnoreThrough<now)privateCRCIgnoreThrough=now;
        if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0)){
            char line[100];snprintf(line,sizeof(line),"CRC_ROSTER_CHANGED old=%02X new=%02X frame=%u",privateCRCRoster,expected,now);checkpointTrace(line);
        }
    }
    privateCRCRoster=expected;
    if(sampleFrame<=privateCRCIgnoreThrough) return true;
    if(!cfg.peerIPs[slot]){
        const auto removed=TheLAN->GetMyGame()->getConstLANSlot(slot);
        return removed && removed->disconnected();
    }
    PrivateCRCSample &sample=privateCRCSamples[sampleFrame];
    const UnsignedInt bit=1u<<slot;
    if(!sample.mask) sample.firstSeen=now;
    bool mismatch=(sample.mask&bit) && sample.crc[slot]!=crc;
    if(mismatch)rememberPrivateCRC(sampleFrame,now,expected,sample,PRIVATE_CRC_DUPLICATE);
    sample.mask|=bit;
    sample.crc[slot]=crc;
    // Complete sample groups are identical on every peer. Incomplete groups
    // that age out are unsafe, rather than silently hiding missing CRCs.
    for(auto it=privateCRCSamples.begin();it!=privateCRCSamples.end();)
    {
        if(it->second.mask==expected)
        {
            if(it->second.firstSeen!=now && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0))
            {
                char line[160];
                snprintf(line,sizeof(line),"CRC_SAMPLE_SPLIT sample=%u first=%u last=%u",it->first,it->second.firstSeen,now);
                checkpointTrace(line);
            }
            const UnsignedInt reference=it->second.crc[cfg.coordinatorSlot];
            bool groupDifferent=false;
            for(int n=0;n<MAX_SLOTS;++n)
                if((expected&(1u<<n)) && it->second.crc[n]!=reference) groupDifferent=true;
            rememberPrivateCRC(it->first,now,expected,it->second,groupDifferent?PRIVATE_CRC_DIFFERENT:PRIVATE_CRC_AGREED);
            mismatch=mismatch||groupDifferent;
            it=privateCRCSamples.erase(it);
        }
        else if(now-it->first>600 || privateCRCSamples.size()>32)
        {
            mismatch=true;
            rememberPrivateCRC(it->first,now,expected,it->second,PRIVATE_CRC_INCOMPLETE);
            it=privateCRCSamples.erase(it);
        }
        else ++it;
    }
    if(mismatch) TheNetwork->setSawCRCMismatch();
    return true;
}

bool applyPrivateLanSessionCode(const char *code)
{
    if(!code || !*code)
    {
        privateResetPeriodicHistory();
        resetPrivateCRCSamples(0);
        privateLastSuccessfulRecovery=0;privatePreviousOutlier=-1;privatePreviousOutlierIP=0;privatePreviousRoster=0;privateKickLocal=false;privateLastKickedSlot=-1;privateLastKickFrame=0;
        SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_TOKEN",nullptr);
        SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_REQUESTED",nullptr);
        SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_FAILED",nullptr);
        return true;
    }
    if(strlen(code)!=32) return false;
    char normalized[33]={};
    for(int i=0;i<32;++i)
    {
        const char ch=code[i];
        if(ch>='0' && ch<='9') normalized[i]=ch;
        else if(ch>='a' && ch<='f') normalized[i]=ch;
        else if(ch>='A' && ch<='F') normalized[i]=ch-'A'+'a';
        else return false;
    }
    privateResetPeriodicHistory();
    resetPrivateCRCSamples(0);
    privateLastSuccessfulRecovery=0;privatePreviousOutlier=-1;privatePreviousOutlierIP=0;privatePreviousRoster=0;privateKickLocal=false;privateLastKickedSlot=-1;privateLastKickFrame=0;
    SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_FAILED",nullptr);
    SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_REQUESTED",nullptr);
    return SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_TOKEN",normalized)!=0;
}

bool requestPrivateLanRecovery()
{
    PrivateLanRecoveryConfig cfg;
    if (!privateLanConfig(cfg) ||
        GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_FAILED",nullptr,0)) return false;
    SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_REQUESTED","1");
    return true;
}

static bool privateTestRecoveryDone=false;
static bool privateTestRecoveryPassed=false;

static bool privateFaultQueued=false;

// Called by the actual Win32 F8 key handler. Any opted-in LAN participant may
// schedule a fault; mutation is deferred to the deterministic frame boundary.
bool queuePrivateLanFault()
{
    PrivateLanRecoveryConfig cfg;
    if(!TheGameLogic || !TheGameLogic->isInGame() || TheGameLogic->isInShellGame() ||
       !privateLanConfig(cfg)) return false;
    if(cfg.host && cfg.humanCount<3)
    {
        if(TheInGameUI) TheInGameUI->message(UnicodeString(L"Re-sync test F8: use the other player in a two-player match."));
        return true;
    }
    privateFaultQueued=true;
    return true;
}

static bool privateDiagnosticsRequested=false;
static bool privateCheckpointExportRequested=false;

static bool privateDiagnosticsMatch()
{
    return TheNetwork && TheGameLogic && TheGlobalData &&
        TheGameLogic->isInGame() && !TheGameLogic->isInShellGame() &&
        !TheGameLogic->isInReplayGame() && TheGameLogic->getGameMode()==GAME_LAN &&
        GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_TOKEN",nullptr,0)==33;
}

bool queuePrivateLanDiagnostics()
{
    if(!privateDiagnosticsMatch())return false;
    privateDiagnosticsRequested=true;
    return true;
}
bool canPrivateLanCheckpointExport()
{
    PrivateLanRecoveryConfig cfg;
    return privateDiagnosticsMatch() && privateLanConfig(cfg) && cfg.host && cfg.localSlot==0 &&
        !privateCheckpointExportRequested && !TheNetwork->sawCRCMismatch() && TheGameState &&
        !GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_REQUESTED",nullptr,0) &&
        !GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_FAILED",nullptr,0);
}
bool queuePrivateLanCheckpointExport()
{
    if(!canPrivateLanCheckpointExport())return false;
    privateCheckpointExportRequested=true;
    return true;
}

static std::string privateTimestampedName(const char *prefix,UnsignedInt frame,const char *extension)
{
    SYSTEMTIME time;GetLocalTime(&time);
    char name[160];
    snprintf(name,sizeof(name),"%s-%04u%02u%02u-%02u%02u%02u-%03u-p%lu-f%u%s",
        prefix,time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond,time.wMilliseconds,
        (unsigned long)GetCurrentProcessId(),frame,extension);
    return name;
}

extern UnsignedInt getW3DDrawCountForDiagnostics();
// Local-only wall-clock timing; never used to make simulation decisions.
struct SalvagePerfBucket { double sum=0.0, peak=0.0; unsigned count=0; };
static SalvagePerfBucket salvagePerf[14];
static const char *salvagePerfNames[]={"client","network","logic","post_logic","pacer","base","hero","reinforce","scout","engagement","expansion_search","expansion_advance","main_base","recruit"};
long long operationSalvagePerfStamp()
{
    LARGE_INTEGER tick; QueryPerformanceCounter(&tick); return tick.QuadPart;
}
void operationSalvagePerfRecord(int phase,long long start)
{
    if(phase<0 || phase>=14)return;
    static const double msPerTick=[](){LARGE_INTEGER freq;QueryPerformanceFrequency(&freq);return 1000.0/(double)freq.QuadPart;}();
    const double elapsed=(operationSalvagePerfStamp()-start)*msPerTick;
    auto &b=salvagePerf[phase];b.sum+=elapsed;if(elapsed>b.peak)b.peak=elapsed;++b.count;
}
static void salvagePerfReset(){for(auto &b:salvagePerf)b=SalvagePerfBucket{};}
static void salvagePerfPrint(FILE *out)
{
    for(int i=0;i<14;++i){
        const auto &b=salvagePerf[i];
        fprintf(out," %s_avg_ms=%.3f %s_peak_ms=%.3f %s_n=%u",salvagePerfNames[i],b.count?b.sum/b.count:0.0,
            salvagePerfNames[i],b.peak,salvagePerfNames[i],b.count);
    }
}
// TheSuperHackers @feature Copilot 12/12/2026 Capture bounded, read-only traffic evidence at one simulation frame.
static void salvageTelemetryArea(int x, int y, unsigned radius, const char *request, UnsignedInt frame)
{
    const unsigned maxObjects=64, maxScan=8192;
    struct AreaObject { Object *object; Real distance; };
    AreaObject nearest[maxObjects];
    unsigned count=0, matched=0, scanned=0;
    Object *o=TheGameLogic->getFirstObject();
    const Real radiusSquared=(Real)radius*(Real)radius;
    for(;o && scanned<maxScan;o=o->getNextObject())
    {
        ++scanned;
        if(o->isDestroyed() || o->isEffectivelyDead())continue;
        const Coord3D *p=o->getPosition();
        const Real dx=p->x-(Real)x,dy=p->y-(Real)y,distance=dx*dx+dy*dy;
        if(distance>radiusSquared)continue;
        ++matched;
        unsigned index=0;
        while(index<count && nearest[index].distance<=distance)++index;
        if(index>=maxObjects)continue;
        if(count<maxObjects)++count;
        for(unsigned j=count-1;j>index;--j)nearest[j]=nearest[j-1];
        nearest[index].object=o;nearest[index].distance=distance;
    }
    SYSTEMTIME now;
    GetSystemTime(&now);
    char json[1400];
    snprintf(json,sizeof(json),
        "{\"request\":\"%s\",\"kind\":\"meta\",\"count\":%u,\"matched\":%u,"
        "\"scanned\":%u,\"scan_truncated\":%s,\"x\":%d,\"y\":%d,\"radius\":%u,"
        "\"captured_at\":\"%04u-%02u-%02uT%02u:%02u:%02u.%03uZ\"}",
        request,count,matched,scanned,o?"true":"false",x,y,radius,
        now.wYear,now.wMonth,now.wDay,now.wHour,now.wMinute,now.wSecond,now.wMilliseconds);
    salvageTelemetryEmit("area",frame,json);
    for(unsigned i=0;i<count;++i)
    {
        Object *unit=nearest[i].object;
        char type[192],name[192];
        salvageTelemetryEscape(unit->getTemplate()->getName().str(),type,sizeof(type));
        salvageTelemetryEscape(unit->getName().str(),name,sizeof(name));
        const Coord3D *p=unit->getPosition();
        const Player *owner=unit->getControllingPlayer();
        AIUpdateInterface *ai=unit->getAI();
        const bool hasState=ai && ai->hasStateMachine();
        const Coord3D *goal=hasState?ai->getGoalPosition():nullptr;
        const Object *victim=ai?ai->getCurrentVictim():nullptr;
        const PhysicsBehavior *physics=unit->getPhysics();
        const Coord3D *velocity=physics?physics->getVelocity():nullptr;
        const GeometryInfo &geometry=unit->getGeometryInfo();
        int route=-1,next=-1,direction=0;
        unsigned lastProgress=0,trafficWait=0;
        bool patrolTruncated=false;
        const bool patrol=ai && salvageTelemetryPatrol((unsigned)unit->getID(),route,next,direction,lastProgress,trafficWait,patrolTruncated);
        snprintf(json,sizeof(json),
            "{\"request\":\"%s\",\"kind\":\"object\",\"index\":%u,\"id\":%u,"
            "\"type\":\"%s\",\"name\":\"%s\",\"x\":%.2f,\"y\":%.2f,\"z\":%.2f,"
            "\"heading\":%.3f,\"radius\":%.2f,\"geometry\":%d,\"major\":%.2f,\"minor\":%.2f,"
            "\"height\":%.2f,\"owner\":%d,\"structure\":%s,\"vehicle\":%s,\"infantry\":%s,"
            "\"airborne\":%s,\"disabled\":%s,\"contained\":%s,\"ai_state\":%d,\"idle\":%s,"
            "\"attacking\":%s,\"victim\":%u,\"goal_known\":%s,\"goal_x\":%.2f,\"goal_y\":%.2f,"
            "\"path_index\":%d,\"velocity_known\":%s,\"vx\":%.2f,\"vy\":%.2f,"
            "\"patrol\":%s,\"patrol_scan_truncated\":%s,\"route\":%d,\"route_next\":%d,\"route_direction\":%d,"
            "\"last_progress\":%u,\"traffic_wait\":%u}",
            request,i,(unsigned)unit->getID(),type,name,(double)p->x,(double)p->y,(double)p->z,
            (double)unit->getOrientation(),(double)geometry.getBoundingCircleRadius(),(int)geometry.getGeomType(),
            (double)geometry.getMajorRadius(),(double)geometry.getMinorRadius(),
            (double)geometry.getMaxHeightAbovePosition(),owner?owner->getPlayerIndex():-1,
            unit->isKindOf(KINDOF_STRUCTURE)?"true":"false",unit->isKindOf(KINDOF_VEHICLE)?"true":"false",
            unit->isKindOf(KINDOF_INFANTRY)?"true":"false",unit->isAirborneTarget()?"true":"false",
            unit->isDisabled()?"true":"false",unit->isContained()?"true":"false",
            hasState?(int)ai->getCurrentStateID():-1,hasState&&ai->isIdle()?"true":"false",
            hasState&&ai->isAttacking()?"true":"false",victim?(unsigned)victim->getID():0,
            goal?"true":"false",goal?(double)goal->x:0.0,goal?(double)goal->y:0.0,
            hasState?ai->friend_getCurrentGoalPathIndex():-1,
            velocity?"true":"false",velocity?(double)velocity->x:0.0,velocity?(double)velocity->y:0.0,
            patrol?"true":"false",patrolTruncated?"true":"false",route,next,direction,lastProgress,trafficWait);
        salvageTelemetryEmit("area",frame,json);
    }
}
// TheSuperHackers @feature Copilot 12/12/2026 Sample an opt-in traffic prototype without issuing simulation commands.
struct SalvageTrafficCoverage {
    bool available;
    unsigned frame, groundSeen, groundDropped, environmentDropped, scanTruncated, pathEventDrops, commandEventDrops, commandEventOverwrites;
    unsigned trackingDrops, blockerDrops, decisionDrops, entranceDrops, entranceOverwrites, blockerEventDrops, decisionEventOverwrites, pathEventOverwrites;
};
static SalvageTrafficCoverage salvageTrafficCoverage={};

void salvageTrafficSample()
{
    if(!operationSalvageOpeningEnabled() || !salvageTrafficRecorderEnabled())return;
    const unsigned frame=TheGameLogic->getFrame();
    static unsigned previous=0,lastIncident=0,trackingDrops=0;
    struct Track { unsigned id,lastMove,lastSeen; Real x,y; };
    static Track tracks[2048]={};
    static SalvageTrafficSample sample={};
    if(frame<previous){
        memset(tracks,0,sizeof(tracks));salvageTrafficResetDecisions();lastIncident=0;trackingDrops=0;
        salvageTrafficCoverage=SalvageTrafficCoverage{};
    }
    if(frame==previous || frame%6)return;
    previous=frame;
    memset(&sample,0,sizeof(sample));sample.frame=frame;
    FILETIME utc;GetSystemTimeAsFileTime(&utc);sample.utcLow=utc.dwLowDateTime;sample.utcHigh=utc.dwHighDateTime;
    LARGE_INTEGER start,frequency;QueryPerformanceCounter(&start);QueryPerformanceFrequency(&frequency);
    Object *o=TheGameLogic->getFirstObject();
    int replaceIndex=SALVAGE_TRAFFIC_MAX_OBJECTS-1;
    for(;o && sample.scanned<8192;o=o->getNextObject())
    {
        ++sample.scanned;
        const bool mobile=o->isKindOf(KINDOF_INFANTRY) || o->isKindOf(KINDOF_VEHICLE);
        if(o->isDestroyed() || o->isEffectivelyDead() ||
           (o->getLayer()!=LAYER_GROUND && (!mobile || o->isAirborneTarget())))continue;
        const GeometryInfo &geometry=o->getGeometryInfo();
        if(geometry.getBoundingCircleRadius()<=0 && !mobile)continue;
        const bool groundUnit=mobile && !o->isAirborneTarget();
        const int recordIndex=salvageTrafficReserveObject(sample,groundUnit,replaceIndex);
        if(recordIndex<0)continue;
        SalvageTrafficObject &record=sample.objects[recordIndex];
        memset(&record,0,sizeof(record));
        const Coord3D *p=o->getPosition();
        const Player *owner=o->getControllingPlayer();
        AIUpdateInterface *ai=o->getAI();
        const bool hasState=ai && ai->hasStateMachine();
        const Coord3D *goal=hasState?ai->getGoalPosition():nullptr;
        const PhysicsBehavior *physics=o->getPhysics();
        const Coord3D *velocity=physics?physics->getVelocity():nullptr;
        bool patrolTruncated=false,patrolOrdered=false;
        const bool patrol=ai && salvageTelemetryPatrol((unsigned)o->getID(),record.route,record.routeNext,
            record.routeDirection,record.lastProgress,record.trafficWait,patrolTruncated,&patrolOrdered);
        const bool following=hasState && ai->getCurrentStateID()==AI_FOLLOW_PATH &&
            !ai->isAttacking() && !o->isDisabled() && !o->isContained();
        const bool stalledEligible=patrol && hasState && !ai->isAttacking() &&
            !o->isDisabled() && !o->isContained() &&
            (following || (patrolOrdered && (ai->isWaitingForPath() || ai->isIdle())));
        record.id=(unsigned)o->getID();record.owner=owner?owner->getPlayerIndex():-1;
        const StateID currentState=hasState?ai->getCurrentStateID():INVALID_STATE_ID;
        const StateID temporaryState=hasState?ai->getTemporaryStateID():INVALID_STATE_ID;
        record.aiState=currentState==INVALID_STATE_ID?-1:(int)currentState;
        record.temporaryState=temporaryState==INVALID_STATE_ID?-1:(int)temporaryState;
        const Object *goalObject=hasState?ai->getGoalObject():nullptr;
        record.goalObject=goalObject?(unsigned)goalObject->getID():0;
        record.pathIndex=hasState?ai->friend_getCurrentGoalPathIndex():-1;
        record.flags=(o->isKindOf(KINDOF_INFANTRY)?1u:0u)|(o->isKindOf(KINDOF_VEHICLE)?2u:0u)|
            (o->isKindOf(KINDOF_STRUCTURE)?4u:0u)|(o->isContained()?8u:0u)|(o->isDisabled()?16u:0u)|
            (hasState?32u:0u)|(goal?64u:0u)|(velocity?128u:0u)|(patrol?256u:0u)|
            (following?512u:0u)|(patrolTruncated?1024u:0u)|(groundUnit?SALVAGE_TRAFFIC_GROUND_UNIT:0u)|
            (patrolOrdered?33554432u:0u)|(stalledEligible?67108864u:0u);
        bool recentDecision=false;
        if(salvageTrafficReadDecision(record.id,frame,record,&recentDecision))record.flags|=2048u;
        if(recentDecision)record.flags|=536870912u;
        if(salvageTrafficReadEntrance(record.id,frame,record))record.flags|=524288u;
        if(salvageTrafficReadPathEvent(record.id,frame,record))record.flags|=2097152u;
        if(ai && salvageTrafficReadCommandEvent(record.id,frame,record))record.flags|=134217728u;
        record.x=p->x;record.y=p->y;record.z=p->z;record.heading=o->getOrientation();
        if(velocity){record.vx=velocity->x;record.vy=velocity->y;}
        if(physics)record.lastCollidee=(unsigned)physics->getLastCollidee();
        bool recentBlockers=false;
        if(salvageTrafficReadBlockers(record.id,frame,record,&recentBlockers))record.flags|=262144u;
        if(recentBlockers)record.flags|=268435456u;
        if(goal){record.goalX=goal->x;record.goalY=goal->y;}
        record.geometry=(int)geometry.getGeomType();record.majorRadius=geometry.getMajorRadius();
        record.minorRadius=geometry.getMinorRadius();record.height=geometry.getMaxHeightAbovePosition();
        record.boundingRadius=geometry.getBoundingCircleRadius();
        record.layer=(int)o->getLayer();
        record.blockedFrames=-1;record.lastCommandSource=-1;
        record.pathCellX=record.pathCellY=record.goalCellX=record.goalCellY=-1;
        if(velocity)record.vz=velocity->z;
        if(ai){
            record.blockedFrames=ai->getNumFramesBlocked();
            record.blockedSpeedLimit=ai->getBlockedSpeedLimit();record.bumpSpeedLimit=ai->getBumpSpeedLimit();
            if(ai->isTrafficBlocked())record.flags|=131072u;
            record.lastCommandSource=(int)ai->getLastCommandSource();
            record.desiredSpeed=ai->getDesiredSpeed();
            const ICoord2D *current=ai->getCurPathfindCell(),*target=ai->getPathfindGoalCell();
            record.pathCellX=current->x;record.pathCellY=current->y;
            record.goalCellX=target->x;record.goalCellY=target->y;
            record.flags|=16777216u;
            record.locomotorSurfaces=(unsigned)ai->getLocomotorSet().getValidSurfaces();
            Pathfinder::DiagnosticGroundCell cell;
            Pathfinder *pathfinder=TheAI?TheAI->pathfinder():nullptr;
            if(pathfinder && o->getLayer()==LAYER_GROUND &&
               pathfinder->inspectGroundCell(current->x,current->y,cell)){
                record.flags|=4194304u;record.currentCellType=cell.type;
                record.currentCellFlags=cell.flags;record.currentCellSurfaces=cell.surfaces;
                record.currentCellObstacle=cell.obstacle;record.currentCellOccupant=cell.occupant;
                record.currentCellGoal=cell.goal;
            }
            if(pathfinder && pathfinder->inspectGroundCell(target->x,target->y,cell)){
                record.flags|=8388608u;record.goalGroundCellType=cell.type;
                record.goalGroundCellFlags=cell.flags;record.goalGroundCellSurfaces=cell.surfaces;
                record.goalGroundCellObstacle=cell.obstacle;record.goalGroundCellOccupant=cell.occupant;
                record.goalGroundCellGoal=cell.goal;
            }
            if(ai->isWaitingForPath())record.flags|=8192u;
            if(ai->isBlockedAndStuck())record.flags|=16384u;
            if(ai->getPath())record.flags|=32768u;
            if(ai->getCurLocomotor()){
                record.flags|=4096u;
                record.maxLocomotorSpeed=ai->getCurLocomotorSpeed();
            }
            if(hasState){
                const Coord3D *pathPoint=ai->friend_getGoalPathPosition(record.pathIndex);
                if(pathPoint){record.flags|=65536u;record.pathX=pathPoint->x;record.pathY=pathPoint->y;record.pathZ=pathPoint->z;}
            }
        }
        strncpy(record.type,o->getTemplate()->getName().str(),sizeof(record.type)-1);
        if(!groundUnit || !stalledEligible)continue;
        Track *track=salvageTrafficFindSlot(tracks,record.id,frame,&Track::lastSeen);
        if(!track){++sample.trackingDrops;continue;}
        const Real dx=record.x-track->x,dy=record.y-track->y;
        if(track->id!=record.id || dx*dx+dy*dy>16.0f || frame-track->lastSeen>12){
            track->id=record.id;track->x=record.x;track->y=record.y;track->lastMove=frame;
        }
        track->lastSeen=frame;
        if(!sample.incidentObject && frame-track->lastMove>=6*LOGICFRAMES_PER_SECOND &&
           (!lastIncident || frame-lastIncident>=60*LOGICFRAMES_PER_SECOND)){
            sample.incidentObject=record.id;
        }
    }
    sample.scanTruncated=o?1u:0u;
    sample.blockerDrops=salvageTrafficBlockerDrops();
    sample.decisionDrops=salvageTrafficDecisionDrops();
    sample.entranceDrops=salvageTrafficEntranceDrops();
    sample.entranceOverwrites=salvageTrafficEntranceOverwrites();
    sample.pathEventDrops=salvageTrafficPathEventDrops();
    sample.commandEventDrops=salvageTrafficCommandEventDrops();
    sample.commandEventOverwrites=salvageTrafficCommandEventOverwrites();
    sample.blockerEventDrops=salvageTrafficBlockerEventDrops();
    sample.decisionEventOverwrites=salvageTrafficDecisionEventOverwrites();
    sample.pathEventOverwrites=salvageTrafficPathEventOverwrites();
    salvageTrafficNoteSample();
    trackingDrops+=sample.trackingDrops;
    salvageTrafficCoverage={true,frame,sample.groundUnitsSeen,sample.groundUnitsDropped,
        sample.environmentDropped,sample.scanTruncated,sample.pathEventDrops,sample.commandEventDrops,sample.commandEventOverwrites,
        trackingDrops,sample.blockerDrops,sample.decisionDrops,sample.entranceDrops,sample.entranceOverwrites,
        sample.blockerEventDrops,sample.decisionEventOverwrites,sample.pathEventOverwrites};
    LARGE_INTEGER end;QueryPerformanceCounter(&end);
    if(frequency.QuadPart>0 && end.QuadPart>=start.QuadPart)
        sample.captureMicros=(unsigned)((end.QuadPart-start.QuadPart)*1000000.0/(double)frequency.QuadPart);
    LARGE_INTEGER enqueueStart;QueryPerformanceCounter(&enqueueStart);
    const bool submitted=salvageTrafficRecorderSubmit(sample,TheGlobalData->getPath_UserData().str());
    LARGE_INTEGER afterEnqueue;QueryPerformanceCounter(&afterEnqueue);
    if(frequency.QuadPart>0 && afterEnqueue.QuadPart>=enqueueStart.QuadPart)
        salvageTrafficRecorderNoteEnqueue((unsigned)((afterEnqueue.QuadPart-enqueueStart.QuadPart)*1000000.0/(double)frequency.QuadPart));
    if(submitted && sample.incidentObject)
        lastIncident=frame;
}
// TheSuperHackers @feature Copilot 12/12/2026 Sample existing state without altering simulation or waiting for diagnostics clients.
static void salvageTelemetryUpdate()
{
    if(!TheGameLogic || !operationSalvageOpeningEnabled() || !salvageTelemetryEnabled())return;
    const UnsignedInt frame=TheGameLogic->getFrame();
    int x=0,y=0;unsigned radius=0;char areaRequest[33]={};
    if(salvageTelemetryTakeAreaRequest(x,y,radius,areaRequest))
        salvageTelemetryArea(x,y,radius,areaRequest,frame);
    unsigned id=0;char request[33]={};
    for(unsigned n=0;n<4 && salvageTelemetryTakeUnitRequest(id,request);++n)
    {
        Object *o=TheGameLogic->findObjectByID(static_cast<ObjectID>(id));
        char json[1300];
        if(!o)
            snprintf(json,sizeof(json),"{\"request\":\"%s\",\"id\":%u,\"found\":false}",request,id);
        else
        {
            char type[256],name[256];
            salvageTelemetryEscape(o->getTemplate()->getName().str(),type,sizeof(type));
            salvageTelemetryEscape(o->getName().str(),name,sizeof(name));
            const Coord3D *p=o->getPosition();
            const Player *owner=o->getControllingPlayer();
            AIUpdateInterface *ai=o->getAI();
            const bool hasState=ai && ai->hasStateMachine();
            const Object *victim=ai?ai->getCurrentVictim():nullptr;
            const Coord3D *goal=hasState?ai->getGoalPosition():nullptr;
            const BodyModuleInterface *body=o->getBodyModule();
            snprintf(json,sizeof(json),
                "{\"request\":\"%s\",\"id\":%u,\"found\":true,\"type\":\"%s\",\"name\":\"%s\","
                "\"x\":%.2f,\"y\":%.2f,\"z\":%.2f,\"owner\":%d,\"disabled\":%s,\"destroyed\":%s,"
                "\"contained\":%s,\"health\":%.2f,\"max_health\":%.2f,\"ai_state\":%d,"
                "\"attacking\":%s,\"victim\":%u,\"goal_x\":%.2f,\"goal_y\":%.2f}",
                request,id,type,name,(double)p->x,(double)p->y,(double)p->z,owner?owner->getPlayerIndex():-1,
                o->isDisabled()?"true":"false",o->isDestroyed()?"true":"false",o->isContained()?"true":"false",
                body?(double)body->getHealth():-1.0,body?(double)body->getMaxHealth():-1.0,
                hasState?(int)ai->getCurrentStateID():-1,hasState&&ai->isAttacking()?"true":"false",
                victim?(unsigned)victim->getID():0,goal?(double)goal->x:0.0,goal?(double)goal->y:0.0);
        }
        salvageTelemetryEmit("unit",frame,json);
    }
    static DWORD lastTime=0;
    static UnsignedInt lastFrame=0,lastDraw=0;
    const DWORD now=GetTickCount(),elapsed=now-lastTime;
    if(lastTime && elapsed<1000)return;
    const UnsignedInt draws=getW3DDrawCountForDiagnostics();
    const double simRate=lastTime&&frame>=lastFrame?1000.0*(frame-lastFrame)/elapsed:-1.0;
    const double drawRate=lastTime&&draws>=lastDraw?1000.0*(draws-lastDraw)/elapsed:-1.0;
    char json[1536];
    snprintf(json,sizeof(json),
        "{\"sim_fps\":%.2f,\"draw_fps\":%.2f,\"target_fps\":%u,\"local_slot\":%d,"
        "\"router\":%s,\"mismatch\":%s,\"rx_Bps\":%.1f,\"tx_Bps\":%.1f,"
        "\"logic_avg_ms\":%.3f,\"logic_peak_ms\":%.3f,\"traffic_recorder_enabled\":%s,"
        "\"traffic_recorder_failure\":%u,\"traffic_recorder_file_error\":%u,\"traffic_recorder_dropped\":%u,"
        "\"traffic_incident_state\":%u,\"traffic_incident_frame\":%u,\"traffic_incident_object\":%u,"
        "\"traffic_enqueue_peak_us\":%u,\"traffic_sample_available\":%s,\"traffic_sample_frame\":%u,"
        "\"traffic_ground_units_seen\":%u,\"traffic_ground_units_dropped\":%u,"
        "\"traffic_environment_dropped\":%u,\"traffic_scan_truncated\":%s,"
        "\"traffic_path_event_drops\":%u,\"traffic_command_event_drops\":%u,\"traffic_command_event_overwrites\":%u,"
        "\"traffic_tracking_drops\":%u,\"traffic_blocker_drops\":%u,\"traffic_decision_drops\":%u,"
        "\"traffic_entrance_drops\":%u,\"traffic_entrance_overwrites\":%u,\"traffic_blocker_event_drops\":%u,"
        "\"traffic_decision_event_overwrites\":%u,\"traffic_path_event_overwrites\":%u}",
        simRate,drawRate,TheNetwork?TheNetwork->getFrameRate():0,TheNetwork?TheNetwork->getLocalPlayerID():-1,
        TheNetwork&&TheNetwork->isPacketRouter()?"true":"false",TheNetwork&&TheNetwork->sawCRCMismatch()?"true":"false",
        TheNetwork?TheNetwork->getIncomingBytesPerSecond():0.0,TheNetwork?TheNetwork->getOutgoingBytesPerSecond():0.0,
        salvagePerf[2].count?salvagePerf[2].sum/salvagePerf[2].count:0.0,salvagePerf[2].peak,
        salvageTrafficRecorderEnabled()?"true":"false",salvageTrafficRecorderFailure(),
        salvageTrafficRecorderFileError(),salvageTrafficRecorderDrops(),salvageTrafficRecorderIncidentState(),
        salvageTrafficRecorderIncidentFrame(),salvageTrafficRecorderIncidentObject(),salvageTrafficRecorderEnqueuePeak(),
        salvageTrafficCoverage.available?"true":"false",salvageTrafficCoverage.frame,
        salvageTrafficCoverage.groundSeen,salvageTrafficCoverage.groundDropped,
        salvageTrafficCoverage.environmentDropped,salvageTrafficCoverage.scanTruncated?"true":"false",
        salvageTrafficCoverage.pathEventDrops,salvageTrafficCoverage.commandEventDrops,salvageTrafficCoverage.commandEventOverwrites,
        salvageTrafficCoverage.trackingDrops,salvageTrafficCoverage.blockerDrops,salvageTrafficCoverage.decisionDrops,
        salvageTrafficCoverage.entranceDrops,salvageTrafficCoverage.entranceOverwrites,salvageTrafficCoverage.blockerEventDrops,
        salvageTrafficCoverage.decisionEventOverwrites,salvageTrafficCoverage.pathEventOverwrites);
    salvageTelemetryEmit("summary",frame,json);
    lastTime=now;lastFrame=frame;lastDraw=draws;
}
static void privateLanDiagnostics()
{
    static NetworkInterface *network=nullptr;
    static DWORD lastSample=0;
    static UnsignedInt lastFrame=0,lastDrawCount=0;
    static std::string path;
    if(!privateDiagnosticsMatch()){
        network=nullptr;path.clear();privateDiagnosticsRequested=false;privateCheckpointExportRequested=false;salvagePerfReset();return;
    }
    const DWORD now=GetTickCount();
    const UnsignedInt frame=TheGameLogic->getFrame();
    if(network!=TheNetwork || path.empty()){
        network=TheNetwork;lastSample=now;lastFrame=frame;lastDrawCount=getW3DDrawCountForDiagnostics();salvagePerfReset();
        path=std::string(TheGlobalData->getPath_UserData().str())+
            privateTimestampedName("private-network-diagnostics",frame,".txt");
        if(FILE *out=fopen(path.c_str(),"a")){
            fprintf(out,"Private LAN diagnostics: frame-ack round trip is a smoothed engine measurement, not ICMP ping. Initial latency history is seeded. Draw FPS counts completed WW3D render cycles, not monitor presents. Slot FPS estimates are legacy adaptive network metrics. Negative metrics are unavailable. Slot numbers are zero based.\n");
            fclose(out);
        }
    }
    const DWORD elapsed=now-lastSample;
    const bool requested=privateDiagnosticsRequested;
    if(!requested && elapsed<5000)return;
    privateDiagnosticsRequested=false;
    const double simRate=(elapsed && frame>=lastFrame)?1000.0*(frame-lastFrame)/elapsed:-1.0;
    const UnsignedInt drawCount=getW3DDrawCountForDiagnostics();
    const double renderFps=elapsed && !TheGlobalData->m_headless && drawCount>=lastDrawCount?1000.0*(drawCount-lastDrawCount)/elapsed:-1.0;
    const Int local=TheNetwork->getLocalPlayerID();
    const double ackMs=1000.0*TheNetwork->getSlotAverageLatency(local);
    const double inB=TheNetwork->getIncomingBytesPerSecond(),outB=TheNetwork->getOutgoingBytesPerSecond();
    const double inP=TheNetwork->getIncomingPacketsPerSecond(),outP=TheNetwork->getOutgoingPacketsPerSecond();
    const double unknownP=TheNetwork->getUnknownPacketsPerSecond();
    SYSTEMTIME time;GetLocalTime(&time);
    if(FILE *out=fopen(path.c_str(),"a")){
        fprintf(out,"%04u-%02u-%02u %02u:%02u:%02u frame=%u sample_ms=%lu sim_fps=%.2f target_fps=%u draw_fps=%.2f router=%d local=%d ack_ms=%.1f rx_Bps=%.1f tx_Bps=%.1f rx_pps=%.1f tx_pps=%.1f unknown_pps=%.1f mismatch=%d",
            time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond,frame,
            (unsigned long)elapsed,simRate,TheNetwork->getFrameRate(),renderFps,
            (int)TheNetwork->isPacketRouter(),local,ackMs,inB,outB,inP,outP,unknownP,(int)TheNetwork->sawCRCMismatch());
        // TheSuperHackers @feature Copilot 12/12/2026 Report startup failures through the existing per-peer diagnostics log.
        const SalvageTelemetryFailure telemetryFailure=salvageTelemetryFailure();
        if(telemetryFailure!=SALVAGE_TELEMETRY_OK)fprintf(out," salvage_telemetry_error=%d",(int)telemetryFailure);
        if(TheLAN && TheLAN->GetMyGame()){
            const auto *game=TheLAN->GetMyGame();
            for(Int slot=0;slot<MAX_SLOTS;++slot){
                if(!game->getConstLANSlot(slot)->isHuman())continue;
                fprintf(out," slot%d_connected=%d slot%d_engine_fps_estimate=%d slot%d_ack_ms=%.1f",
                    slot,(int)(slot==local || TheNetwork->isPlayerConnected(slot)),
                    slot,slot==local?TheNetwork->getAverageFPS():(TheNetwork->isPacketRouter()?TheNetwork->getSlotAverageFPS(slot):-1),
                    slot,1000.0*TheNetwork->getSlotAverageLatency(slot));
            }
        }
        salvagePerfPrint(out);fputc('\n',out);fclose(out);
    }
    if(requested && TheInGameUI){
        char report[250];
        snprintf(report,sizeof(report),"Network: sim %.1f/%u FPS, draw %.1f FPS, frame ACK %.0f ms, RX %.0f / TX %.0f packets/s",
            simRate,TheNetwork->getFrameRate(),renderFps,ackMs,inP,outP);
        UnicodeString msg;msg.translate(AsciiString(report));TheInGameUI->message(msg);
    }
    // Preserve the regular five-second sampling window for a meaningful rate.
    if(elapsed>=5000){lastSample=now;lastFrame=frame;lastDrawCount=drawCount;salvagePerfReset();}
}

// Export a verified local peer checkpoint without substituting it into the
// live re-sync consensus. It is NOT a cross-session multiplayer save.
extern bool privateLanGetCheckpointBinding(unsigned roster,char rules[65],char setup[65],int &seed,char match[33],char identity[65]);
static bool privateGuiLiveTrial();
static PrivatePendingCheckpoint privateManualExport;
static void privateCompleteManualExport()
{
    auto &job=privateManualExport;
    if(!job.thread || WaitForSingleObject(job.thread,0)!=WAIT_OBJECT_0)return;
    CloseHandle(job.thread);job.thread=nullptr;
    bool ok=job.success;
    const std::string manifest=job.path+".txt",pending=manifest+".pending";
    if(ok){
        FILE *out=fopen(pending.c_str(),"w");
        if(out){
            const unsigned char *hash=reinterpret_cast<const unsigned char*>(job.digest);
            bool written=fprintf(out,"type=LOCAL_PEER_CHECKPOINT_ONLY\nframe=%u\ncrc=%08X\nrng=%08X\nobject_counter=%u\nroster_mask=%02X\nbytes=%zu\nsha256=",
                job.metadata[0],job.metadata[1],job.metadata[2],job.metadata[3],job.metadata[4],job.bytes.size())>=0;
            for(int i=0;i<32;++i)if(fprintf(out,"%02x",hash[i])<0)written=false;
            if(fputc('\n',out)==EOF)written=false;
            if(job.matchRules[0] && job.matchSetup[0] && fprintf(out,"rules_sha256=%s\nsetup_sha256=%s\nseed=%d\nmatch_id=%s\nidentity_roster_sha256=%s\n",job.matchRules,job.matchSetup,job.matchSeed,job.matchId,job.matchIdentities)<0)written=false;
            if(fclose(out)!=0)written=false;
            ok=written && MoveFileExA(pending.c_str(),manifest.c_str(),MOVEFILE_WRITE_THROUGH)!=0;
        }else ok=false;
    }
    if(!ok){DeleteFileA(pending.c_str());DeleteFileA(job.path.c_str());}else if(job.automatic)privateTrimAutoSaves(job.path,job.matchId);
    if(FILE *out=fopen(job.logPath.c_str(),"a")){
        fprintf(out,"%s_%s frame=%u bytes=%zu path=%s\n",job.automatic?"CRASH_AUTOSAVE":"MANUAL_CHECKPOINT",ok?"PASS":"FAILED",job.metadata[0],job.bytes.size(),job.path.c_str());fclose(out);
    }
    PrivateLanRecoveryConfig diagCfg;
    privateLanConfig(diagCfg);
    char detail[512]={};
    snprintf(detail,sizeof(detail),
             "checkpoint_type=%s identifier=%s result=%s frame=%u crc_before=%08X rng_before=%08X counter_before=%u bytes=%zu capture_ms=%lu worker_ms=%lu worker_stage=%s worker_last_error=%lu",
             job.automatic?"CRASH_AUTOSAVE":"MANUAL_CHECKPOINT",
             job.path.empty()? "unknown":job.path.c_str(),
             ok?"PASS":"FAILED",job.metadata[0],job.metadata[1],job.metadata[2],job.metadata[3],job.bytes.size(),
             (unsigned long)job.captureMs,(unsigned long)job.workerMs,
             job.workerFailureStage[0]?job.workerFailureStage:"none",(unsigned long)job.workerLastError);
    privateCheckpointDiagnostic(job.automatic?"CRASH_AUTOSAVE":"MANUAL_CHECKPOINT",
                                job.path.empty()?nullptr:job.path.c_str(),diagCfg,job.metadata[0],detail);
    if(!job.automatic && TheInGameUI && privateDiagnosticsMatch())
        TheInGameUI->message(UnicodeString(ok?L"Local peer checkpoint exported to Save folder.":L"Local peer checkpoint export failed."));
    job=PrivatePendingCheckpoint();
}

static void privateLatestValidCheckpoint(char *out,size_t outSize)
{
    if(!out||!outSize)return;
    out[0]=0;
    if(!TheGameState)return;
    const AsciiString &dir=TheGameState->getSaveDirectory();
    const std::string pattern=dir.str()+std::string("\\*.sav");
    WIN32_FIND_DATAA found={};
    HANDLE search=FindFirstFileA(pattern.c_str(),&found);
    if(search==INVALID_HANDLE_VALUE){
        snprintf(out,outSize,"available=no reason=no_save_directory_files");
        return;
    }
    ULONGLONG newest=0;std::string latest,sidecarFrame,sidecarSha;
    do{
        if(found.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)continue;
        const ULONGLONG time=((ULONGLONG)found.ftLastWriteTime.dwHighDateTime<<32)|found.ftLastWriteTime.dwLowDateTime;
        const std::string name=found.cFileName;
        if(name.find("private-autosave-")!=0 && name.find("private-match-checkpoint")!=0 &&
           name.find("resync-periodic")!=0 && name.find("private-live-rejoin")!=0)continue;
        if(time>newest){
            newest=time;latest=name;sidecarFrame.clear();sidecarSha.clear();
            const std::string manifest=dir.str()+std::string("\\")+name+".txt";
            if(FILE *meta=fopen(manifest.c_str(),"r")){
                char line[256]={};
                while(fgets(line,sizeof(line),meta)){
                    if(strncmp(line,"frame=",6)==0)sidecarFrame=line+6;
                    else if(strncmp(line,"sha256=",7)==0)sidecarSha=line+7;
                }
                fclose(meta);
            }
        }
    }while(FindNextFileA(search,&found));
    FindClose(search);
    if(latest.empty()){
        snprintf(out,outSize,"available=no reason=no_recognized_peer_checkpoint");
        return;
    }
    const std::string path=dir.str()+std::string("\\")+latest;
    WIN32_FILE_ATTRIBUTE_DATA attrs={};
    if(!GetFileAttributesExA(path.c_str(),GetFileExInfoStandard,&attrs) ||
       (attrs.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)){
        snprintf(out,outSize,"available=no latest=%s reason=latest_file_missing",latest.c_str());
        return;
    }
    ULONGLONG size=((ULONGLONG)attrs.nFileSizeHigh<<32)|attrs.nFileSizeLow;
    for(char *p=&sidecarFrame[0];p&&*p;p++)if(*p=='\r'||*p=='\n'){*p=0;break;}
    for(char *p=&sidecarSha[0];p&&*p;p++)if(*p=='\r'||*p=='\n'){*p=0;break;}
    snprintf(out,outSize,"available=yes latest=%s bytes=%llu frame=%s sha256=%s",
             latest.c_str(), (unsigned long long)size,sidecarFrame.empty()? "unknown":sidecarFrame.c_str(),sidecarSha.empty()? "unknown":sidecarSha.c_str());
}

static void privateCheckpointDiagnostic(const char *kind,const char *identifier,const PrivateLanRecoveryConfig &cfg,
                                        UnsignedInt frame,const char *detail)
{
    if(!TheGlobalData)return;
    if(operationSalvageOpeningEnabled() && salvageTelemetryEnabled()){
        char k[128],d[768],json[1024];
        salvageTelemetryEscape(kind,k,sizeof(k));salvageTelemetryEscape(detail,d,sizeof(d));
        snprintf(json,sizeof(json),"{\"kind\":\"%s\",\"detail\":\"%s\",\"local_slot\":%d,\"human_count\":%d}",
            k,d,cfg.localSlot,cfg.humanCount);
        salvageTelemetryEmit("checkpoint",frame,json);
    }
    char previous[512]={};
    privateLatestValidCheckpoint(previous,sizeof(previous));
    AsciiString path=TheGlobalData->getPath_UserData();
    path.concat("private-checkpoint-diagnostics.txt");
    if(FILE *out=fopen(path.str(),"a")){
        SYSTEMTIME now={};GetLocalTime(&now);
        fprintf(out,"%04u-%02u-%02uT%02u:%02u:%02u.%03u "
                "kind=%s identifier=%s frame=%u role=%s local_slot=%d human_count=%d "
                "local_ip=%08X remote_ip=%08X ",
                (unsigned)now.wYear,(unsigned)now.wMonth,(unsigned)now.wDay,(unsigned)now.wHour,(unsigned)now.wMinute,(unsigned)now.wSecond,(unsigned)now.wMilliseconds,
                kind,identifier?identifier:"unknown",frame,cfg.host?"HOST":"CLIENT",cfg.localSlot,cfg.humanCount,
                cfg.localIP,cfg.remoteIP);
        fprintf(out,"%s previous_checkpoint=%s\n",detail?detail:"",previous);
        fclose(out);
    }
}

static void privateFallbackCheckpointBinding(const PrivateLanRecoveryConfig &cfg,unsigned roster,char rules[65],char setup[65],
                                             int &seed,char match[33],char identity[65])
{
    strncpy(rules,"fallback-match-binding",64);rules[64]=0;
    strncpy(setup,"local-peer-checkpoint",64);setup[64]=0;
    seed=(int)(cfg.port ^ cfg.localIP ^ cfg.remoteIP ^ roster);
    unsigned h1=0x811c9dc5u,h2=0x9e3779b9u;
    h1^=(unsigned)cfg.localIP;h1*=0x01000193u;
    h1^=(unsigned)cfg.remoteIP;h1*=0x01000193u;
    h1^=roster;h1*=0x01000193u;
    h1^=(unsigned)cfg.port;h1*=0x01000193u;
    h2^=(unsigned)cfg.localSlot;h2*=0x85ebca6bu;
    h2^=(unsigned)cfg.humanCount;h2*=0xc2b2ae35u;
    const unsigned h3=h1^(h2<<13)|(h2>>19);
    const unsigned h4=h2^(h1<<7)|(h1>>25);
    snprintf(match,33,"%08X%08X%08X%08X",h1,h2,h3,h4);
    snprintf(identity,65,"%08X%08X%08X%08X%08X%08X%08X%08X",
             h1,h2,h3,h4,h1^roster,h2^cfg.localIP,h3^cfg.remoteIP,h4^cfg.port);
}

// TheSuperHackers @feature Copilot 12/12/2026 Report the binding already selected for a snapshot.
static void salvageTelemetryBinding(unsigned frame,unsigned roster,bool fallback,const PrivatePendingCheckpoint &job)
{
    if(operationSalvageOpeningEnabled() && salvageTelemetryEnabled()){
        char rules[384],setup[384],match[192],identities[384],json[1500];
        salvageTelemetryEscape(job.matchRules,rules,sizeof(rules));
        salvageTelemetryEscape(job.matchSetup,setup,sizeof(setup));
        salvageTelemetryEscape(job.matchId,match,sizeof(match));
        salvageTelemetryEscape(job.matchIdentities,identities,sizeof(identities));
        snprintf(json,sizeof(json),"{\"event\":\"snapshot_binding\",\"roster\":%u,\"fallback\":%s,"
                 "\"rules\":\"%s\",\"setup\":\"%s\",\"match_id\":\"%s\",\"identity_roster\":\"%s\",\"seed\":%d}",
                 roster,fallback?"true":"false",rules,setup,match,identities,job.matchSeed);
        salvageTelemetryEmit("checkpoint",frame,json);
    }
}

static void privateExportCheckpointAtBoundary()
{
    // Isolated regression trigger; it cannot schedule an export in retail play.
    static bool tested=false;
    if(!tested && privateDiagnosticsMatch() && (GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0) || privateGuiLiveTrial())){
        char target[16]={};
        if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_EXPORT_FRAME",target,sizeof(target)) &&
            TheGameLogic->getFrame()>=(UnsignedInt)atoi(target)){
            tested=true;PrivateLanRecoveryConfig cfg;
            if(privateLanConfig(cfg) && cfg.host)privateCheckpointExportRequested=true;
        }
    }
    bool automatic=false;
    static UnsignedInt previousAutoFrame=0;
    static UnsignedInt nextAutoRetryFrame=0;
    static bool autoRetryPending=false;
    if(!privateCheckpointExportRequested && privateDiagnosticsMatch()){
        PrivateLanRecoveryConfig autoCfg;
        const UnsignedInt frame=TheGameLogic->getFrame();
        if(frame<previousAutoFrame){previousAutoFrame=0;nextAutoRetryFrame=0;autoRetryPending=false;}
        if(autoRetryPending){
            if(frame>=nextAutoRetryFrame && privateLanConfig(autoCfg) && autoCfg.host && autoCfg.humanCount==2){
                automatic=true;privateCheckpointExportRequested=true;
            }
        }else if(frame>=300 && (frame-300)%1800==0 && frame!=previousAutoFrame &&
                 privateLanConfig(autoCfg) && autoCfg.host && autoCfg.humanCount==2){
            automatic=true;privateCheckpointExportRequested=true;
        }
    }
    if(!privateCheckpointExportRequested)return;
    privateCheckpointExportRequested=false;
    PrivateLanRecoveryConfig cfg;
    const bool diagnosticsMatch=privateDiagnosticsMatch();
    const bool configAvailable=privateLanConfig(cfg);
    const bool recoveryRequested=GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_REQUESTED",nullptr,0)!=0;
    const bool recoveryFailed=GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_FAILED",nullptr,0)!=0;
    const bool mismatch=TheNetwork!=nullptr && TheNetwork->sawCRCMismatch();
    if(!diagnosticsMatch || !configAvailable || !cfg.host || recoveryRequested || recoveryFailed || mismatch || !TheGameState){
        char detail[512]={};
        snprintf(detail,sizeof(detail),
                 "checkpoint_type=%s result=PRECONDITION_FAILED identifier=none diagnostics_match=%d config_available=%d host=%d recovery_requested=%d recovery_failed=%d mismatch=%d game_state=%d",
                 automatic?"CRASH_AUTOSAVE":"MANUAL_CHECKPOINT",(int)diagnosticsMatch,(int)configAvailable,(int)(configAvailable&&cfg.host),
                 (int)recoveryRequested,(int)recoveryFailed,(int)mismatch,(int)(TheGameState!=nullptr));
        privateCheckpointDiagnostic(automatic?"CRASH_AUTOSAVE":"MANUAL_CHECKPOINT","none",cfg,
                                   TheGameLogic?TheGameLogic->getFrame():0,detail);
        if(automatic){nextAutoRetryFrame=TheGameLogic->getFrame()+1800;autoRetryPending=true;}
        if(TheInGameUI)TheInGameUI->message(UnicodeString(L"Only the re-sync coordinator can export a checkpoint during normal play."));
        return;
    }
    auto &job=privateManualExport;
    if(job.thread){
        char detail[512]={};
        snprintf(detail,sizeof(detail),"checkpoint_type=%s result=WORKER_BUSY frame=%u identifier=%s",
                 automatic?"CRASH_AUTOSAVE":"MANUAL_CHECKPOINT",TheGameLogic?TheGameLogic->getFrame():0,
                 job.path.empty()? "unknown":job.path.c_str());
        privateCheckpointDiagnostic(automatic?"CRASH_AUTOSAVE":"MANUAL_CHECKPOINT",
                                    job.path.empty()?nullptr:job.path.c_str(),cfg,
                                    TheGameLogic?TheGameLogic->getFrame():0,detail);
        if(automatic){nextAutoRetryFrame=TheGameLogic->getFrame()+1800;autoRetryPending=true;}
        if(TheInGameUI)TheInGameUI->message(UnicodeString(L"Checkpoint export is already running."));
        return;
    }
    bool ok=false;
    DWORD captureStart=GetTickCount();
    try{
        const UnsignedInt frame=TheGameLogic->getFrame(),crc=TheGameLogic->getCRC(CRC_RECALC),
            rng=GetGameLogicRandomSeedCRC(),counter=(UnsignedInt)TheGameLogic->getObjectIDCounter();
        job.automatic=automatic;
        const unsigned mask=privateRosterMask(cfg);
        if(!privateLanGetCheckpointBinding(mask,job.matchRules,job.matchSetup,job.matchSeed,job.matchId,job.matchIdentities)){
            char detail[512]={};
            snprintf(detail,sizeof(detail),
                     "checkpoint_type=%s result=BINDING_UNAVAILABLE_USING_FALLBACK frame=%u crc_before=%08X rng_before=%08X counter_before=%u roster=%02X host=%d",
                     automatic?"CRASH_AUTOSAVE":"MANUAL_CHECKPOINT",frame,crc,rng,counter,mask,(int)cfg.host);
            privateCheckpointDiagnostic(automatic?"CRASH_AUTOSAVE":"MANUAL_CHECKPOINT","none",cfg,frame,detail);
            privateFallbackCheckpointBinding(cfg,mask,job.matchRules,job.matchSetup,job.matchSeed,job.matchId,job.matchIdentities);
            salvageTelemetryBinding(frame,mask,true,job);
        }else salvageTelemetryBinding(frame,mask,false,job);
        const std::string prefix=automatic?std::string("private-autosave-")+job.matchId:"private-match-checkpoint";
        const std::string file=privateTimestampedName(prefix.c_str(),frame,".sav");
        AsciiString name(file.c_str());
        CreateDirectoryA(TheGameState->getSaveDirectory().str(),nullptr);
        job.path=TheGameState->getFilePathInSaveDirectory(name).str();
        job.tempPath=job.path+".pending";
        job.logPath=std::string(TheGlobalData->getPath_UserData().str())+"private-manual-checkpoints.txt";
        struct CaptureScope{
            CaptureScope(){SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER","1");}
            ~CaptureScope(){SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER",nullptr);}
        } scope;
        char exceptionMessage[256]={};
        const DWORD captureBefore=GetTickCount();
        ok=TheGameState->capturePrivateCheckpoint(name,job.bytes,RECOVERY_LIMIT,exceptionMessage,sizeof(exceptionMessage));
        const DWORD captureDuration=GetTickCount()-captureBefore;
        job.captureMs=captureDuration;
        const UnsignedInt frameAfter=TheGameLogic->getFrame();
        const UnsignedInt crcAfter=TheGameLogic->getCRC(CRC_RECALC);
        const UnsignedInt rngAfter=GetGameLogicRandomSeedCRC();
        const UnsignedInt counterAfter=(UnsignedInt)TheGameLogic->getObjectIDCounter();
        const bool frameStable=frameAfter==frame,crcStable=crcAfter==crc,rngStable=rngAfter==rng,counterStable=counterAfter==counter;
        const bool withinLimit=job.bytes.size()<=(size_t)RECOVERY_LIMIT;
        if(!ok || !frameStable || !crcStable || !rngStable || !counterStable || !withinLimit){
            const char *reason=!ok?(exceptionMessage[0]?exceptionMessage:"serialization_failed_or_snapshot_empty"):
                                   !frameStable?"frame_changed":!crcStable?"crc_changed":
                                   !rngStable?"rng_changed":!counterStable?"object_counter_changed":
                                   "snapshot_limit_exceeded";
            char detail[768]={};
            snprintf(detail,sizeof(detail),
                     "checkpoint_type=%s identifier=%s result=CAPTURE_FAILED reason=%s "
                     "frame_before=%u frame_after=%u crc_before=%08X crc_after=%08X rng_before=%08X rng_after=%08X "
                     "counter_before=%u counter_after=%u snapshot_bytes=%zu configured_limit=%u capture_duration_ms=%lu "
                     "exception_message=%s",
                     automatic?"CRASH_AUTOSAVE":"MANUAL_CHECKPOINT",file.c_str(),reason,
                     frame,frameAfter,crc,crcAfter,rng,rngAfter,counter,counterAfter,
                     job.bytes.size(),(unsigned)RECOVERY_LIMIT,(unsigned long)captureDuration,
                     exceptionMessage[0]?exceptionMessage:"none");
            privateCheckpointDiagnostic(automatic?"CRASH_AUTOSAVE":"MANUAL_CHECKPOINT",file.c_str(),cfg,frame,detail);
            ok=false;
            if(automatic){nextAutoRetryFrame=frame+1800;autoRetryPending=true;}
        }else{
            ok=frameStable&&crcStable&&rngStable&&counterStable&&withinLimit;
        }
        if(ok){
            const UnsignedInt meta[5]={frame,crc,rng,counter,privateRosterMask(cfg)};
            memcpy(job.metadata,meta,sizeof(meta));job.started=GetTickCount();
            if(!privateLanGetCheckpointBinding(meta[4],job.matchRules,job.matchSetup,job.matchSeed,job.matchId,job.matchIdentities)){
                privateFallbackCheckpointBinding(cfg,meta[4],job.matchRules,job.matchSetup,job.matchSeed,job.matchId,job.matchIdentities);
                salvageTelemetryBinding(frame,meta[4],true,job);
            }else salvageTelemetryBinding(frame,meta[4],false,job);
            job.thread=CreateThread(nullptr,0,privateCheckpointWorker,&job,0,nullptr);
            ok=job.thread!=nullptr;
            if(!ok){
                char detail[512]={};
                snprintf(detail,sizeof(detail),
                         "checkpoint_type=%s identifier=%s result=WORKER_CREATE_FAILED frame=%u snapshot_bytes=%zu capture_duration_ms=%lu win32_last_error=%lu",
                         automatic?"CRASH_AUTOSAVE":"MANUAL_CHECKPOINT",file.c_str(),frame,job.bytes.size(),
                         (unsigned long)captureDuration,(unsigned long)GetLastError());
                privateCheckpointDiagnostic(automatic?"CRASH_AUTOSAVE":"MANUAL_CHECKPOINT",file.c_str(),cfg,frame,detail);
                if(automatic){nextAutoRetryFrame=frame+1800;autoRetryPending=true;}
            }else{
                char detail[512]={};
                snprintf(detail,sizeof(detail),
                         "checkpoint_type=%s identifier=%s result=CAPTURE_ACCEPTED frame=%u snapshot_bytes=%zu crc=%08X rng=%08X counter=%u capture_duration_ms=%lu",
                         automatic?"CRASH_AUTOSAVE":"MANUAL_CHECKPOINT",file.c_str(),frame,job.bytes.size(),crc,rng,counter,
                         (unsigned long)captureDuration);
                privateCheckpointDiagnostic(automatic?"CRASH_AUTOSAVE":"MANUAL_CHECKPOINT",file.c_str(),cfg,frame,detail);
                previousAutoFrame=frame;
                autoRetryPending=false;
            }
        }
    }catch(const std::exception &exception){
        ok=false;
        char detail[768]={};
        snprintf(detail,sizeof(detail),"checkpoint_type=%s result=EXCEPTION frame=%u exception_type=std::exception exception_message=%s capture_duration_ms=%lu",
                 automatic?"CRASH_AUTOSAVE":"MANUAL_CHECKPOINT",TheGameLogic?TheGameLogic->getFrame():0,
                 exception.what(),(unsigned long)(GetTickCount()-captureStart));
        privateCheckpointDiagnostic(automatic?"CRASH_AUTOSAVE":"MANUAL_CHECKPOINT","none",cfg,
                                    TheGameLogic?TheGameLogic->getFrame():0,detail);
        if(automatic){nextAutoRetryFrame=TheGameLogic->getFrame()+1800;autoRetryPending=true;}
    }catch(...){
        ok=false;
        char detail[768]={};
        snprintf(detail,sizeof(detail),"checkpoint_type=%s result=EXCEPTION frame=%u exception_type=unknown capture_duration_ms=%lu",
                 automatic?"CRASH_AUTOSAVE":"MANUAL_CHECKPOINT",TheGameLogic?TheGameLogic->getFrame():0,
                 (unsigned long)(GetTickCount()-captureStart));
        privateCheckpointDiagnostic(automatic?"CRASH_AUTOSAVE":"MANUAL_CHECKPOINT","none",cfg,
                                    TheGameLogic?TheGameLogic->getFrame():0,detail);
    }
    if(!ok){
        job=PrivatePendingCheckpoint();
        if(TheInGameUI)TheInGameUI->message(UnicodeString(L"Local peer checkpoint capture failed."));
    }
}

extern bool privateLanFreshResumeNetwork(UnsignedInt frame);

extern unsigned privateLanResumeGeneration();
extern bool privateLanGetResumeSelection(std::string &path,unsigned state[6],unsigned digest[8],unsigned sidecar[8]);

// The resume handshake uses a separate, domain-separated protocol over the
// existing authenticated recovery transport. No engine updates take place
// between PREPARE and RELEASE, including after a successful local rebase.
class PrivateFreshResumeBarrier
{
    static constexpr unsigned Words=26, Magic=0x52534d45u, Version=1;
    static constexpr unsigned Select=0x53520001u, Prepare=0x53520002u,
        Ready=0x53520003u, Release=0x53520004u;
    ResyncWinsock winsock;
    ResyncSocket listener,peers[MAX_SLOTS];
    ResyncAuth auth[MAX_SLOTS];
    const PrivateLanRecoveryConfig &cfg;
    FILE *log;
    UnsignedInt expected[Words]={};
    bool prepared=false;
    unsigned wireMagic;
    void event(const char *name,int slot) {
        if(log){fprintf(log,"%s slot=%d tick=%llu frame=%u\n",name,slot,
            (unsigned long long)GetTickCount64(),TheGameLogic->getFrame());fflush(log);}
    }
    bool wire(int slot,unsigned domain,unsigned sender,bool good,bool sendData) {
        UnsignedInt record[Words]={};
        memcpy(record,expected,sizeof(record));record[2]=sender;record[3]=good?1u:0u;
        if(sendData)return resyncWords(peers[slot].value,record,Words,true) &&
            auth[slot].tag(peers[slot].value,domain,record,Words,nullptr,0,true);
        UnsignedInt received[Words]={};
        return resyncWords(peers[slot].value,received,Words,false) &&
            auth[slot].tag(peers[slot].value,domain,received,Words,nullptr,0,false) &&
            !memcmp(received,record,sizeof(record));
    }
public:
    PrivateFreshResumeBarrier(const PrivateLanRecoveryConfig &config,FILE *out,unsigned magic=Magic):cfg(config),log(out),wireMagic(magic){}
    bool prepare(const UnsignedInt state[6],const UnsignedInt digest[8],const UnsignedInt sidecar[8],bool valid) {
        if(!winsock.ready || !valid)return false;
        // Early peers can arrive at frame one while others still need the
        // ordinary load-complete UDP handshake. Pump transport only; never
        // call Network::update or GameLogic::update inside this barrier.
        struct PumpScope {
            bool previous;
            PumpScope():previous(privateRecoveryPumpWait){privateRecoveryPumpWait=true;}
            ~PumpScope(){privateRecoveryPumpWait=previous;}
        } pump;
        expected[0]=wireMagic;expected[1]=Version;
        memcpy(expected+4,state,6*sizeof(UnsignedInt));
        memcpy(expected+10,digest,32);memcpy(expected+18,sidecar,32);
        if(cfg.host){
            sockaddr_in address={};address.sin_family=AF_INET;
            address.sin_addr.s_addr=htonl(cfg.localIP);address.sin_port=htons(cfg.port);
            listener.value=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
            if(listener.value==INVALID_SOCKET ||
                bind(listener.value,(sockaddr*)&address,sizeof(address)) ||
                listen(listener.value,MAX_SLOTS))return false;
            const DWORD started=GetTickCount();
            int accepted=0;
            while(accepted<cfg.humanCount-1){
                if(GetTickCount()-started>=60000u)return false;
                privateLanRecoveryNetworkPump();
                fd_set ready;FD_ZERO(&ready);FD_SET(listener.value,&ready);
                timeval wait={0,20000};int selected=select(0,&ready,nullptr,nullptr,&wait);
                if(selected<0)return false;
                if(!selected)continue;
                sockaddr_in from={};int len=sizeof(from);ResyncSocket incoming;
                incoming.value=accept(listener.value,(sockaddr*)&from,&len);
                if(incoming.value==INVALID_SOCKET)return false;
                int slot=-1;
                for(int n=0;n<MAX_SLOTS;++n)if(n!=cfg.localSlot && cfg.peerIPs[n] &&
                    cfg.peerIPs[n]==ntohl(from.sin_addr.s_addr)){slot=n;break;}
                if(slot<0 || peers[slot].value!=INVALID_SOCKET)continue;
                DWORD timeout=15000;BOOL noDelay=TRUE;
                if(setsockopt(incoming.value,IPPROTO_TCP,TCP_NODELAY,(const char*)&noDelay,sizeof(noDelay)) ||
                    setsockopt(incoming.value,SOL_SOCKET,SO_RCVTIMEO,(const char*)&timeout,sizeof(timeout)) ||
                    setsockopt(incoming.value,SOL_SOCKET,SO_SNDTIMEO,(const char*)&timeout,sizeof(timeout)))return false;
                peers[slot].value=incoming.value;incoming.value=INVALID_SOCKET;++accepted;
            }
            listener.close();
            for(int n=0;n<MAX_SLOTS;++n){
                if(peers[n].value==INVALID_SOCKET)continue;
                if(!auth[n].begin(peers[n].value,true,cfg.token) || !wire(n,Select,n,true,false) ||
                    !privateSetRestoreTimeout(peers[n].value))return false;
                event("RESUME_SELECTION_VERIFIED",n);
            }
            for(int n=0;n<MAX_SLOTS;++n)if(peers[n].value!=INVALID_SOCKET &&
                !wire(n,Prepare,cfg.localSlot,true,true))return false;
        }else{
            const int host=cfg.coordinatorSlot;
            if(!resyncConnect(peers[host],false,cfg.port,&cfg,60000u) ||
                !privateSetRestoreTimeout(peers[host].value) ||
                !auth[host].begin(peers[host].value,false,cfg.token) ||
                !wire(host,Select,cfg.localSlot,true,true) ||
                !wire(host,Prepare,host,true,false))return false;
        }
        prepared=true;event("RESUME_BARRIER_PREPARED",cfg.localSlot);return true;
    }
    bool finish(bool localReady) {
        if(!prepared)return false;
        event(localReady?"RESUME_LOCAL_READY":"RESUME_LOCAL_REJECTED",cfg.localSlot);
        if(cfg.host){
            if(!localReady)return false;
            for(int n=0;n<MAX_SLOTS;++n){
                if(peers[n].value==INVALID_SOCKET)continue;
                if(!wire(n,Ready,n,true,false))return false;
                event("RESUME_PEER_READY",n);
            }
            event("RESUME_BARRIER_ALL_READY",cfg.localSlot);
            for(int n=0;n<MAX_SLOTS;++n)if(peers[n].value!=INVALID_SOCKET &&
                !wire(n,Release,cfg.localSlot,true,true))return false;
        }else{
            const int host=cfg.coordinatorSlot;
            if(!wire(host,Ready,cfg.localSlot,localReady,true) || !localReady ||
                !wire(host,Release,host,true,false))return false;
        }
        event("RESUME_BARRIER_RELEASE",cfg.localSlot);return true;
    }
};

// Deny writes/deletes to the verified save and sidecar while they are hashed
// and loaded. Paths are local; no filename or directory is sent to peers.
struct PrivateResumeReadLock
{
    HANDLE file=INVALID_HANDLE_VALUE;
    ~PrivateResumeReadLock(){if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);}
    bool open(const char *path){
        file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        return file!=INVALID_HANDLE_VALUE;
    }
};
struct PrivateReconnectBootstrapState {
    bool pending=false,held=false,ready=false;
    std::string path;
    unsigned state[6]={},digest[8]={},slot=0,localIP=0,newPort=0;
};
static PrivateReconnectBootstrapState privateReconnectBootstrap;
bool privateLanBeginReconnectBootstrap(const char *options,unsigned localIP,unsigned newPort,unsigned slot,int seed,
    const std::string &path,const unsigned state[6],const unsigned char digest[32],bool menuRequest){
    extern bool privateLanReconnectPreviewEnabled();
    if(!(menuRequest?privateLanReconnectPreviewEnabled():
        (GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) &&
         GetEnvironmentVariableA("GENERALS_RESYNC_TEST_REJOIN_LOAD",nullptr,0))) || TheLAN || TheNetwork ||
        !slot || slot>=MAX_SLOTS || newPort<1024 || newPort>=65535 || privateReconnectBootstrap.pending)return false;
    class ReconnectBootstrapLAN : public LANAPI {
    public:
        LANGameInfo *setup(unsigned ip,const char *opts,unsigned localSlot){
            m_localIP=ip;m_inLobby=false;m_isInLANMenu=false;m_currentGame=new LANGameInfo(ip);m_games=m_currentGame;
            m_currentGame->enterGame();
            if(!ParseAsciiStringToGameInfo(m_currentGame,AsciiString(opts)) || m_currentGame->getLocalSlotNum()!=(int)localSlot)return nullptr;
            m_name=m_currentGame->getLANSlot(localSlot)->getName();return m_currentGame;
        }
    };
    const unsigned bootstrapPort=newPort+1; // never open the final epoch during map initialization
    checkpointTrace("REJOIN_BOOTSTRAP transport"); Transport *transport=new Transport;
    if(!transport || !transport->init(localIP,(UnsignedShort)bootstrapPort)){delete transport;return false;}
    checkpointTrace("REJOIN_BOOTSTRAP lan"); auto lan=new ReconnectBootstrapLAN;TheLAN=lan;
    checkpointTrace("REJOIN_BOOTSTRAP setup"); auto game=lan->setup(localIP,options,slot);
    if(!game || game->getSeed()!=seed){delete transport;delete lan;TheLAN=nullptr;return false;}
    checkpointTrace("REJOIN_BOOTSTRAP roster"); unsigned roster=0;
    for(int i=0;i<MAX_SLOTS;++i)if(game->getLANSlot(i)->isHuman()){
        roster|=1u<<i;game->getLANSlot(i)->setPort((UnsignedShort)bootstrapPort);
    }
    if(roster!=state[4]){delete transport;delete lan;TheLAN=nullptr;return false;}
    checkpointTrace("REJOIN_BOOTSTRAP network"); TheGameInfo=game;
    TheNetwork=NetworkInterface::createNetwork();TheNetwork->init(); checkpointTrace("REJOIN_BOOTSTRAP network initialized");
    TheNetwork->setLocalAddress(localIP,bootstrapPort);TheNetwork->attachTransport(transport); checkpointTrace("REJOIN_BOOTSTRAP attached");
    TheNetwork->parseUserList(game); checkpointTrace("REJOIN_BOOTSTRAP users parsed");
    game->startGame(0); checkpointTrace("REJOIN_BOOTSTRAP game started");
    TheWritableGlobalData->m_pendingFile=game->getMap();
    GameMessage *msg=TheMessageStream->appendMessage(GameMessage::MSG_NEW_GAME);
    msg->appendIntegerArgument(GAME_LAN);
    if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0))TheWritableGlobalData->m_useFpsLimit=false;
    InitRandom(seed);
    privateReconnectBootstrap.path=path;privateReconnectBootstrap.slot=slot; privateReconnectBootstrap.localIP=localIP;privateReconnectBootstrap.newPort=newPort;
    memcpy(privateReconnectBootstrap.state,state,24);memcpy(privateReconnectBootstrap.digest,digest,32);
    SetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE","1"); privateReconnectBootstrap.pending=true;checkpointTrace("REJOIN_BOOTSTRAP scheduled");return true;
}
static bool privateReconnectBootstrapProbe(){
    auto &job=privateReconnectBootstrap;
    if(!job.pending || !TheGameLogic->isInGame() || TheGameLogic->isInShellGame() || !TheGameLogic->getFrame())return false;
    checkpointTrace("REJOIN_BOOTSTRAP snapshot verification"); job.pending=false;job.held=true;
    const unsigned *state=job.state;
    PrivateResumeReadLock lock;unsigned actual[8]={};
    WIN32_FILE_ATTRIBUTE_DATA attrs={};
    bool valid=TheGameLogic->getFrame()==1 && TheNetwork && TheGameInfo && TheGameLogic->getGameMode()==GAME_LAN &&
        TheNetwork->getLocalPlayerID()==(int)job.slot && lock.open(job.path.c_str()) &&
        GetFileAttributesExA(job.path.c_str(),GetFileExInfoStandard,&attrs) && !attrs.nFileSizeHigh && attrs.nFileSizeLow==state[5] &&
        privateHistoryDigest(AsciiString(job.path.c_str()),actual,RECOVERY_LIMIT) && !memcmp(actual,job.digest,32);
    SaveCode loaded=SC_ERROR;NetworkInterface *original=TheNetwork;
    if(valid){
        struct Scope{
            Scope(){SetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE","1");SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER","1");}
            ~Scope(){SetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE",nullptr);SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER",nullptr);}
        } scope;
        try{
            AvailableGameInfo info;info.filename=job.path.c_str();info.next=nullptr;info.prev=nullptr;
            TheGameState->getSaveGameInfoFromFile(info.filename,&info.saveGameInfo);loaded=TheGameState->loadGame(info);
        }catch(...){loaded=SC_ERROR;}
    }
    bool same=loaded==SC_OK && TheNetwork==original && TheNetwork->getLocalPlayerID()==(int)job.slot &&
        TheGameLogic->getFrame()==state[0] && TheGameLogic->getCRC(CRC_RECALC)==state[1] &&
        GetGameLogicRandomSeedCRC()==state[2] && (unsigned)TheGameLogic->getObjectIDCounter()==state[3];
    SetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE",nullptr); checkpointTrace(same?"REJOIN_BOOTSTRAP snapshot restored":"REJOIN_BOOTSTRAP snapshot restore failed");
    // The restarted process does not have the previous shared session key.
    // Verify the signed ticket's roster directly; barrier authorization is separate.
    unsigned roster=0;
    if(same && TheLAN && TheLAN->GetMyGame()==TheGameInfo){
        for(int i=0;i<MAX_SLOTS;++i)if(TheGameInfo->getConstSlot(i)->isHuman() &&
            (i==(int)job.slot || TheNetwork->isPlayerConnected(i)))roster|=1u<<i;
    }
    bool networkReady=false;
    // Bootstrap networking may have processed local startup messages. Discard
    // it completely; the real epoch must contain no initial-game traffic.
    if(same && roster==state[4]){
        Transport *transport=new Transport;
        if(transport && transport->init(job.localIP,(UnsignedShort)job.newPort)){
            try{
                auto game=TheLAN->GetMyGame();
                for(int i=0;i<MAX_SLOTS;++i)if(roster&(1u<<i))game->getLANSlot(i)->setPort((UnsignedShort)job.newPort);
                delete TheNetwork;TheNetwork=nullptr;
                TheNetwork=NetworkInterface::createNetwork();TheNetwork->init();
                TheNetwork->setLocalAddress(job.localIP,job.newPort);
                TheNetwork->attachTransport(transport);transport=nullptr;
                TheNetwork->parseUserList(game);
                networkReady=TheNetwork->getLocalPlayerID()==(int)job.slot && privateLanFreshResumeNetwork(state[0]) &&
                    TheGameLogic->getFrame()==state[0] && TheGameLogic->getCRC(CRC_RECALC)==state[1] &&
                    GetGameLogicRandomSeedCRC()==state[2] && (unsigned)TheGameLogic->getObjectIDCounter()==state[3];
            }catch(...){networkReady=false;}
        }
        delete transport;
    }
    job.ready=networkReady;
    char audit[160];snprintf(audit,sizeof(audit),"REJOIN_BOOTSTRAP roster=%X expected=%X ready=%d final_port=%u",roster,state[4],networkReady,job.newPort);checkpointTrace(audit);
    AsciiString path=TheGlobalData->getPath_UserData();path.concat("private-rejoin-load.txt");
    if(FILE *out=fopen(path.str(),"w")){
        fprintf(out,"REJOIN_LOAD_%s verified=%d load=%d state=%d network=%d held=1 slot=%u frame=%u crc=%08X rng=%08X counter=%u\n",
            networkReady?"PASS":"FAILED",valid,(int)loaded,same,networkReady,job.slot,TheGameLogic->getFrame(),
            TheGameLogic->getCRC(CRC_RECALC),GetGameLogicRandomSeedCRC(),TheGameLogic->getObjectIDCounter());fclose(out);
    }
    return true;
}
static unsigned privateRejoinReleaseFrame=0,privateRejoinLastTrace=0,privateRejoinGeneration=0;
static bool privateRejoinWasReplacement=false;
static AsciiString privateRejoinLogPath(const char *stem,unsigned generation){
    AsciiString path=TheGlobalData->getPath_UserData();path.concat(stem);
    if(generation>1){AsciiString suffix;suffix.format("-epoch%u",generation);path.concat(suffix);}
    path.concat(".txt");return path;
}
static unsigned privateDiscardEpochCommands(GameMessageList *list){
    unsigned count=0;
    for(GameMessage *msg=list->getFirstMessage();msg;){
        GameMessage *next=msg->next();
        if(msg->getType()>GameMessage::MSG_BEGIN_NETWORK_MESSAGES && msg->getType()<GameMessage::MSG_END_NETWORK_MESSAGES){
            list->removeMessage(msg);deleteInstance(msg);++count;
        }
        msg=next;
    }
    return count;
}
void privateRejoinCRCTrace(int slot,int type,unsigned sample,unsigned crc,bool tagged){
    extern bool privateLanReconnectPreviewEnabled();
    if(!privateRejoinReleaseFrame || (!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_REJOIN_CONTROL",nullptr,0) &&
        !privateLanReconnectPreviewEnabled()))return;
    AsciiString path=privateRejoinLogPath("private-rejoin-crc-messages",privateRejoinGeneration);
    if(FILE *out=fopen(path.str(),"a")){
        fprintf(out,"frame=%u slot=%d type=%d sample=%u crc=%08X tagged=%d\n",TheGameLogic->getFrame(),slot,type,sample,crc,tagged);fclose(out);
    }
}
static bool privateSalvageFixtureEnabled()
{
    return GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA", nullptr, 0) &&
           GetEnvironmentVariableA("GENERALS_SALVAGE_TEST", nullptr, 0) &&
           operationSalvageActive() && TheNetwork && ThePlayerList;
}

// Local opt-in observer: enemy vision and targeting rules are unchanged.
static void privateSalvageObservation()
{
    static bool revealed=false;
    static UnsignedInt lastFrame=0;
    if (!GetEnvironmentVariableA("GENERALS_SALVAGE_OBSERVE_AI",nullptr,0) ||
        !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) ||
        !TheGameLogic->isInSinglePlayerGame() || !operationSalvageOpeningEnabled() ||
        !ThePlayerList || !ThePartitionManager)
    { revealed=false;lastFrame=0;return; }
    const UnsignedInt frame=TheGameLogic->getFrame();
    if (!frame) return;
    if(frame<lastFrame){revealed=false;lastFrame=0;}
    if (!revealed)
    {
        Player *local=ThePlayerList->getLocalPlayer();
        if(!operationSalvageParticipant(local)) return;
        ThePartitionManager->revealMapForPlayerPermanently(local->getPlayerIndex());
        revealed=true;
        checkpointTrace("SALVAGE_OBSERVE_REVEALED_LOCAL_ONLY");
    }
    if(frame%30 || frame==lastFrame) return;
    AsciiString path=TheGlobalData->getPath_UserData();
    path.concat("salvage-ai-trace.tsv");
    FILE *out=fopen(path.str(),lastFrame?"a":"w");
    if(!out)return;
    if(!lastFrame) fprintf(out,"frame\trole\tid\tname\ttype\tx\ty\thp\tstate\tmoving\tidle\tattack\tgoal_x\tgoal_y\tvictim\tnearest\tdistance\tvision\tvisible\tbuild_pct\tqueue\tcash\tdifficulty\n");
    lastFrame=frame;
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
    {
        Player *owner=o->getControllingPlayer();
        if(!owner || o->isDestroyed() || o->isEffectivelyDead()) continue;
        const bool human=operationSalvageParticipant(owner);
        if(!human && (owner->getPlayerType()!=PLAYER_COMPUTER || !owner->isPlayableSide())) continue;
        if(!o->isKindOf(KINDOF_STRUCTURE) && !o->isKindOf(KINDOF_INFANTRY) && !o->isKindOf(KINDOF_VEHICLE)) continue;
        AIUpdateInterface *ai=o->getAI();
        const char *role=human?"player":o->isKindOf(KINDOF_STRUCTURE)?"building":
            o->getName().startsWithNoCase("salvage_scout_")?"scout":
            o->getName().startsWithNoCase("salvage_guard_")?"guard":"unit";
        const Coord3D *pos=o->getPosition(), *goal=ai?ai->getGoalPosition():nullptr;
        Object *victim=ai?ai->getCurrentVictim():nullptr,*nearest=nullptr;
        Real distance=1.0e20f;
        if(!human && ai)for(Object *t=TheGameLogic->getFirstObject();t;t=t->getNextObject())
        {
            if(!operationSalvageParticipant(t->getControllingPlayer())||t->isDestroyed()||t->isEffectivelyDead()||t->isContained())continue;
            const Real dx=pos->x-t->getPosition()->x,dy=pos->y-t->getPosition()->y,d=dx*dx+dy*dy;
            if(d<distance){distance=d;nearest=t;}
        }
        const bool visible=nearest && distance<=o->getVisionRange()*o->getVisionRange() &&
            nearest->getShroudedStatus(owner->getPlayerIndex())==OBJECTSHROUD_CLEAR &&
            (!nearest->testStatus(OBJECT_STATUS_STEALTHED)||nearest->testStatus(OBJECT_STATUS_DETECTED));
        const auto *body=o->getBodyModule();
        auto *pu=o->getProductionUpdateInterface();
        fprintf(out,"%u\t%s\t%u\t%s\t%s\t%.1f\t%.1f\t%.1f\t%d\t%d\t%d\t%d\t%.1f\t%.1f\t%u\t%u\t%.1f\t%.1f\t%d\t%.2f\t%d\t%u\t%d\n",
            frame,role,(unsigned)o->getID(),o->getName().str(),o->getTemplate()->getName().str(),(double)pos->x,(double)pos->y,
            body?(double)body->getHealth():0.0,ai?(int)ai->getCurrentStateID():-1,ai?ai->isMoving():0,ai?ai->isIdle():0,ai?ai->isAttacking():0,
            goal?(double)goal->x:0.0,goal?(double)goal->y:0.0,victim?(unsigned)victim->getID():0,nearest?(unsigned)nearest->getID():0,
            nearest?(double)std::sqrt(distance):-1.0,(double)o->getVisionRange(),visible,
            (double)o->getConstructionPercent(),pu?(int)pu->getProductionCount():-1,owner->getMoney()->countMoney(),(int)owner->getPlayerDifficulty());
    }
    fclose(out);
}

// Isolated multiplayer regression: make the neutral platform fire just before
// an intentional checksum fault so the authority save contains a live shell.
static void privateSalvageArtilleryProof()
{
    char setting[16]={};
    if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) ||
       !GetEnvironmentVariableA("GENERALS_SALVAGE_USA05_LAN_TEST",nullptr,0) ||
       !GetEnvironmentVariableA("GENERALS_SALVAGE_ARTILLERY_TEST",setting,sizeof(setting)))return;
    const unsigned target=(unsigned)atoi(setting);
    const unsigned frame=TheGameLogic->getFrame();
    if(!TheGameLogic->isInLanGame() || frame!=target)return;
    Object *platform=nullptr;
    Player *human=nullptr;
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject()){
        if(o->getTemplate()->getName().compareNoCase("TechArtilleryPlatform")==0 &&
           !o->isDestroyed() && !o->isEffectivelyDead()) platform=o;
        if(o->isKindOf(KINDOF_HERO) && operationSalvageParticipant(o->getControllingPlayer()))
            human=o->getControllingPlayer();
    }
    if(!platform || !human){checkpointTrace("SALVAGE_ARTILLERY_TEST_FAILED no_platform_or_hero");return;}
    platform->setTeam(human->getDefaultTeam());
    Weapon *weapon=platform->getCurrentWeapon();
    Coord3D dest=*platform->getPosition();dest.x+=220.0f;
    ObjectID projectile=INVALID_ID;
    if(weapon)weapon->fireWeapon(platform,&dest,&projectile);
    Object *shell=TheGameLogic->findObjectByID(projectile);
    if(!shell || shell->getTemplate()->getName().compareNoCase("StrategyCenterArtilleryShell")!=0){
        checkpointTrace("SALVAGE_ARTILLERY_TEST_FAILED no_shell");return;
    }
    char line[256];
    snprintf(line,sizeof(line),"SALVAGE_ARTILLERY_TEST_FIRED frame=%u platform=%u shell=%u x=%.6f y=%.6f z=%.6f",
        frame,(unsigned)platform->getID(),(unsigned)shell->getID(),(double)shell->getPosition()->x,
        (double)shell->getPosition()->y,(double)shell->getPosition()->z);
    checkpointTrace(line);
}

// Exercise the real LAN selection, queue and cancellation messages on a
// teammate-owned barracks, not merely its local commandability.
static void privateSalvageSharedProductionProof()
{
    if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) ||
       !GetEnvironmentVariableA("GENERALS_SALVAGE_CREW_TEST",nullptr,0) ||
       !TheGameLogic->isInLanGame() || !operationSalvageOpeningEnabled())return;
    const unsigned frame=TheGameLogic->getFrame();
    if(frame!=45 && frame!=60 && frame!=100 && frame!=135 && frame!=165)return;
    static ObjectID producerID=INVALID_ID;
    static unsigned cashBefore=0;
    auto *owner=ThePlayerList->getPlayerFromSlotIndex(0);
    auto *guest=ThePlayerList->getPlayerFromSlotIndex(1);
    auto *local=ThePlayerList->getLocalPlayer();
    if(!owner || !guest || !local)return;
    const Int slot=ThePlayerList->getSlotIndex(local->getPlayerIndex());
    Object *producer=TheGameLogic->findObjectByID(producerID);
    if(frame==45)
    {
        Object *hero=nullptr;
        for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
            if(o->isKindOf(KINDOF_HERO) && o->getControllingPlayer()==owner){hero=o;break;}
        const ThingTemplate *barracks=TheThingFactory->findTemplate("AmericaBarracks");
        if(!hero || !barracks){checkpointTrace("SALVAGE_CREW_FAIL no_barracks_fixture");return;}
        producer=TheThingFactory->newObject(barracks,owner->getDefaultTeam());
        if(!producer){checkpointTrace("SALVAGE_CREW_FAIL spawn_barracks");return;}
        Coord3D pos=*hero->getPosition();pos.x+=180;producer->setPosition(&pos);
        producerID=producer->getID();
        owner->setCanBuildUnits(TRUE);
        owner->getMoney()->deposit(1200,FALSE,FALSE,TRUE);
        cashBefore=owner->getMoney()->countMoney();
        if(!operationSalvageIsSharedUnit(producer) || !operationSalvageCanSelect(producer,guest))
            checkpointTrace("SALVAGE_CREW_FAIL shared_barracks_select");
    }
    else if(frame==60 && slot==1)
    {
        auto *msg=TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
        msg->appendBooleanArgument(TRUE);msg->appendObjectIDArgument(producerID);
    }
    else if(frame==100)
    {
        if(!producer || !operationSalvageCanIssue(producer,guest) || operationSalvageCanIssue(producer,owner))
        {checkpointTrace("SALVAGE_CREW_FAIL shared_barracks_reservation");return;}
        if(slot==1)
        {
            const ThingTemplate *ranger=TheThingFactory->findTemplate("AmericaInfantryRanger");
            if(!ranger){checkpointTrace("SALVAGE_CREW_FAIL no_ranger");return;}
            auto *msg=TheMessageStream->appendMessage(GameMessage::MSG_QUEUE_UNIT_CREATE);
            msg->appendIntegerArgument(ranger->getTemplateID());
            msg->appendIntegerArgument(producer->getProductionUpdateInterface()->requestUniqueUnitID());
        }
    }
    else if(frame==135)
    {
        auto *pu=producer?producer->getProductionUpdateInterface():nullptr;
        const ProductionEntry *e=pu?pu->firstProduction():nullptr;
        if(!e || pu->getProductionCount()!=1 || owner->getMoney()->countMoney()>=cashBefore)
        {checkpointTrace("SALVAGE_CREW_FAIL shared_barracks_queue");return;}
        checkpointTrace("SALVAGE_SHARED_BARRACKS_QUEUE_PASS");
        if(slot==1)
        {
            auto *msg=TheMessageStream->appendMessage(GameMessage::MSG_CANCEL_UNIT_CREATE);
            msg->appendIntegerArgument(e->getProductionID());
        }
    }
    else if(frame==165)
    {
        auto *pu=producer?producer->getProductionUpdateInterface():nullptr;
        if(!pu || pu->getProductionCount()!=0 || owner->getMoney()->countMoney()!=cashBefore)
            checkpointTrace("SALVAGE_CREW_FAIL shared_barracks_cancel");
        else checkpointTrace("SALVAGE_SHARED_BARRACKS_CANCEL_PASS");
        if(slot==1)TheMessageStream->appendMessage(GameMessage::MSG_DESTROY_SELECTED_GROUP);
    }
}

extern bool operationSalvageCaptureTarget(const Object *target);
static void privateSalvageRadarProof()
{
    if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) ||
       !GetEnvironmentVariableA("GENERALS_SALVAGE_CREW_TEST",nullptr,0) ||
       !TheGameLogic->isInLanGame() || !operationSalvageOpeningEnabled())return;
    const unsigned frame=TheGameLogic->getFrame();
    if(frame!=50 && frame!=500 && frame!=750 && frame!=900 && frame!=910 && frame!=920 && frame!=930)return;
    Object *station=nullptr,*occupant=nullptr;int guards=0;
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
    {
        if(o->getName().compareNoCase("salvage_radar_station")==0)station=o;
        if(o->getName().compareNoCase("salvage_radar_qa_occupant")==0)occupant=o;
        if(o->getName().startsWithNoCase("salvage_guard_radar_") &&
           !o->isEffectivelyDead() && !o->isDestroyed())++guards;
    }
    auto *owner=ThePlayerList->getPlayerFromSlotIndex(0);
    auto allRadar=[](bool expected)
    {
        int count=0;
        for(Int slot=0;slot<MAX_SLOTS;++slot)
        {
            auto *p=ThePlayerList->getPlayerFromSlotIndex(slot);
            if(!operationSalvageParticipant(p))continue;
            ++count;if(bool(p->hasRadar())!=expected)return false;
        }
        return count>0;
    };
    if(frame==50)
    {
        if(!station || guards!=4 || operationSalvageCaptureTarget(station) || !station->getContain() || !owner)
        {checkpointTrace("SALVAGE_RADAR_FAIL objective");return;}
        owner->addRadar(TRUE);
        const bool offline=allRadar(false);
        owner->removeRadar(TRUE);
        checkpointTrace(offline?"SALVAGE_RADAR_START_PASS":"SALVAGE_RADAR_FAIL bypass");
    }
    else if(frame==500 || frame==910)
    {
        if(!station || !owner){checkpointTrace("SALVAGE_RADAR_FAIL missing");return;}
        if(!occupant){
            occupant=TheThingFactory->newObject(TheThingFactory->findTemplate("AmericaInfantryRanger"),owner->getDefaultTeam());
            if(!occupant){checkpointTrace("SALVAGE_RADAR_FAIL occupant");return;}
            occupant->setName(AsciiString("salvage_radar_qa_occupant"));
        }
        occupant->setPosition(station->getPosition());
        station->getContain()->addToContain(occupant);
        checkpointTrace(allRadar(true)?(frame==500?"SALVAGE_RADAR_CAPTURE_PASS":"SALVAGE_RADAR_RECAPTURE_PASS"):"SALVAGE_RADAR_FAIL shared");
    }
    else if(frame==750)
        checkpointTrace(allRadar(true)?"SALVAGE_RADAR_RESTORE_PASS":"SALVAGE_RADAR_FAIL restore");
    else if(frame==900)
    {
        if(!station){checkpointTrace("SALVAGE_RADAR_FAIL missing");return;}
        if(occupant && occupant->getContainedBy()==station)station->getContain()->removeFromContain(occupant);
        checkpointTrace(allRadar(false) && !operationSalvageCaptureTarget(station)?"SALVAGE_RADAR_LOST_PASS":"SALVAGE_RADAR_FAIL loss");
    }
    else if(frame==920)
    {
        if(!station){checkpointTrace("SALVAGE_RADAR_FAIL missing");return;}
        DamageInfo dmg;dmg.in.m_damageType=DAMAGE_UNRESISTABLE;dmg.in.m_deathType=DEATH_NORMAL;
        dmg.in.m_sourceID=INVALID_ID;dmg.in.m_amount=1000000.0f;dmg.in.m_kill=TRUE;
        station->attemptDamage(&dmg);
    }
    else if(frame==930)
        checkpointTrace(allRadar(false)?"SALVAGE_RADAR_DESTROYED_PASS":"SALVAGE_RADAR_FAIL destruction");
}

static void privateSalvageInterruptProof()
{
    if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) ||
       !GetEnvironmentVariableA("GENERALS_SALVAGE_CREW_TEST",nullptr,0) ||
       !TheGameLogic->isInLanGame() || !operationSalvageOpeningEnabled())return;
    const unsigned frame=TheGameLogic->getFrame();
    if(frame!=52 && frame!=1055 && frame!=1740)return;
    static unsigned lastFrame=0;
    if(frame==lastFrame)return;
    lastFrame=frame;

    Object *heroes[3]={};int count=0;
    Object *station=nullptr,*enemy=nullptr,*lotus=nullptr;
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
    {
        if(o->isDestroyed() || o->isEffectivelyDead())continue;
        if(o->isKindOf(KINDOF_HERO) && operationSalvageParticipant(o->getControllingPlayer()) && count<3)
        {
            heroes[count++]=o;
            if(o->getName().startsWithNoCase("salvage_hero_lotus"))lotus=o;
        }
        if(!station && operationSalvageCaptureTarget(o))station=o;
        if(!enemy && o->isKindOf(KINDOF_INFANTRY) && !o->isKindOf(KINDOF_HERO) &&
           !o->isKindOf(KINDOF_IMMUNE_TO_CAPTURE) && o->getControllingPlayer()->getPlayerType()==PLAYER_COMPUTER && o->getControllingPlayer()!=ThePlayerList->getNeutralPlayer())enemy=o;
    }
    if(count<2 || !enemy){checkpointTrace("SALVAGE_INTERRUPT_FAIL fixture");return;}
    auto hit=[](Object *actor,Object *source)
    {
        DamageInfo dmg;dmg.in.m_damageType=DAMAGE_UNRESISTABLE;dmg.in.m_deathType=DEATH_NORMAL;
        dmg.in.m_sourceID=source->getID();dmg.in.m_sourcePlayerMask=source->getControllingPlayer()->getPlayerMask();
        dmg.in.m_amount=1.0f;actor->attemptDamage(&dmg);
        return dmg.out.m_actualDamageDealt>0;
    };
    auto pending=[](Object *hero,Object *target)
    {
        return hero->getAI()->getCurrentStateID()==AI_ENTER && hero->getAI()->getGoalObject()==target;
    };
    if(frame==52)
    {
        if(!station || !operationSalvageCaptureTarget(station)){checkpointTrace("SALVAGE_INTERRUPT_FAIL station");return;}
        Object *hero=heroes[0];Coord3D original=*hero->getPosition(),pos=*station->getPosition();
        pos.x+=75;hero->setPosition(&pos);
        hero->getAI()->aiEnter(station,CMD_FROM_SCRIPT);
        station->setDisabledUntil(DISABLED_SCRIPT_DISABLED,frame+301);
        const bool started=pending(hero,station);
        const bool allyHit=hit(hero,heroes[1]);
        const bool allyKept=pending(hero,station) && station->getDisabledUntil(DISABLED_SCRIPT_DISABLED);
        const bool hostile=hit(hero,enemy);
        const bool cancelled=!pending(hero,station) && !station->getDisabledUntil(DISABLED_SCRIPT_DISABLED);
        hero->getAI()->aiIdle(CMD_FROM_SCRIPT);station->clearDisabled(DISABLED_SCRIPT_DISABLED);hero->setPosition(&original);
        hero->attemptHealing(2.0f,hero);
        checkpointTrace(started && allyHit && allyKept && hostile && cancelled?"SALVAGE_INTERRUPT_CAPTURE_PASS":"SALVAGE_INTERRUPT_FAIL capture");
    }
    else if(frame==1055)
    {
        if(!lotus)return; // two-player rosters need not include Lotus
        auto *power=lotus->findSpecialPowerModuleInterface(SPECIAL_BLACKLOTUS_CAPTURE_BUILDING);
        auto *ability=lotus->findSpecialAbilityUpdate(SPECIAL_BLACKLOTUS_CAPTURE_BUILDING);
        Coord3D original=*enemy->getPosition(),pos=*lotus->getPosition();pos.x+=25;
        enemy->setPosition(&pos);enemy->getAI()->aiIdle(CMD_FROM_SCRIPT);
        if(power && ability && TheActionManager->canCaptureBuilding(lotus,enemy,CMD_FROM_SCRIPT))
            lotus->doSpecialPowerAtObject(power->getSpecialPowerTemplate(),enemy,0);
        const bool started=ability && ability->isActive();
        const bool hostile=hit(lotus,enemy);
        const bool cancelled=ability && !ability->isActive() && enemy->getControllingPlayer()->getPlayerType()==PLAYER_COMPUTER;
        enemy->setPosition(&original);lotus->attemptHealing(1.0f,lotus);
        checkpointTrace(started && hostile && cancelled?"SALVAGE_INTERRUPT_LOTUS_PASS":"SALVAGE_INTERRUPT_FAIL lotus");
    }
    else
    {
        // A prior combat fixture can leave a different hero downed. Select
        // an able helper instead of assuming the second object-list entry.
        Object *hero=nullptr,*down=nullptr;
        for(int i=0;i<count;++i)
            if(!heroes[i]->isDisabled() && !heroes[i]->isContained()){hero=heroes[i];break;}
        for(int i=0;i<count;++i)
            if(heroes[i]!=hero && !heroes[i]->isContained()){down=heroes[i];break;}
        if(!hero || !down){checkpointTrace("SALVAGE_INTERRUPT_FAIL no_able_reviver");return;}
        DamageInfo dmg;dmg.in.m_damageType=DAMAGE_UNRESISTABLE;dmg.in.m_deathType=DEATH_NORMAL;
        dmg.in.m_sourceID=INVALID_ID;dmg.in.m_amount=1000000;dmg.in.m_kill=TRUE;down->attemptDamage(&dmg);
        Coord3D pos=*down->getPosition();pos.x+=15;hero->setPosition(&pos);
        hero->getAI()->aiEnter(down,CMD_FROM_SCRIPT);
        down->setDisabledUntil(DISABLED_PARALYZED,frame+301);
        const bool started=pending(hero,down);
        const bool hostile=hit(hero,enemy);
        const bool cancelled=!pending(hero,down) && !down->getDisabledUntil(DISABLED_PARALYZED) &&
            down->isDisabledByType(DISABLED_SCRIPT_DISABLED);
        if(!(started && hostile && cancelled)){
            char line[240];snprintf(line,sizeof(line),"SALVAGE_INTERRUPT_DETAIL revive started=%d hostile=%d cancelled=%d helperDisabled=%d helperHP=%.1f downDisabled=%d deadline=%u",started,hostile,cancelled,hero->isDisabled(),hero->getBodyModule()->getHealth(),down->isDisabled(),down->getDisabledUntil(DISABLED_PARALYZED));checkpointTrace(line);
        }
        checkpointTrace(started && hostile && cancelled?"SALVAGE_INTERRUPT_REVIVE_PASS":"SALVAGE_INTERRUPT_FAIL revive");
    }
}

// TheSuperHackers @feature Copilot 10/12/2026 Exercise the solo rescue through native damage and flight.
static void privateSalvageSoloRescueProof()
{
    if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) ||
       !GetEnvironmentVariableA("GENERALS_SALVAGE_SOLO_RESCUE_QA",nullptr,0) ||
       !operationSalvageOpeningEnabled())return;
    static Int stage=0;
    static UnsignedInt next=0;
    static ObjectID heroID=INVALID_ID,snipeTargetID=INVALID_ID;
    static UnsignedInt snipeDeadline=0;
    const UnsignedInt frame=TheGameLogic->getFrame();
    const bool solo=operationSalvageSoloMode();
    const Int doneStage=solo?5:4;
    if(stage==doneStage || frame<30 || frame<next)return;
    Object *hero=heroID==INVALID_ID?nullptr:TheGameLogic->findObjectByID(heroID);
    if(stage==0)
    {
        for(Object *o=TheGameLogic->getFirstObject();o;)
        {
            Object *nextObject=o->getNextObject();
            if(o->isKindOf(KINDOF_HERO) && operationSalvageParticipant(o->getControllingPlayer()))
            {
                if(!hero)hero=o;
                else TheGameLogic->destroyObject(o);
            }
            o=nextObject;
        }
        if(!hero){checkpointTrace("SALVAGE_SOLO_QA_FAIL missing hero");stage=doneStage;return;}
        heroID=hero->getID();
        Object *baseline=TheThingFactory->newObject(hero->getTemplate(),hero->getControllingPlayer()->getDefaultTeam());
        const Real multiplier=operationSalvageSoloMode()?2.0f:1.0f;
        const bool correctHealth=baseline && baseline->getBodyModule() &&
            hero->getBodyModule()->getMaxHealth()==multiplier*baseline->getBodyModule()->getMaxHealth();
        if(baseline)TheGameLogic->destroyObject(baseline);
        checkpointTrace(correctHealth?"SALVAGE_SOLO_QA_HEALTH_PASS":"SALVAGE_SOLO_QA_FAIL health");
        if(solo)
        {
            extern Int operationSalvageSkillRole(const Player *);
            extern ScienceType operationSalvageSkillId(Int);
            extern Int operationSalvageAmmoSeconds(const Player *,Int);
            extern bool operationSalvageAmmoActive(const Object *,Int);
            extern bool operationSalvageSnipeUnlocked(const Object *);
            Player *player=hero->getControllingPlayer();
            GameSlot original=*TheGameInfo->getSlot(1);
            TheGameInfo->getSlot(1)->setState(SLOT_PLAYER);
            const bool extraHumanDisabled=!operationSalvageSoloMode();
            TheGameInfo->setSlot(1,original);
            TheGameInfo->setSalvageSoloMode(FALSE);
            const bool optionDisabled=!operationSalvageSoloMode();
            TheGameInfo->setSalvageSoloMode(TRUE);
            checkpointTrace(extraHumanDisabled && optionDisabled && operationSalvageSoloMode()?
                "SALVAGE_SOLO_QA_MODE_GATE_PASS":"SALVAGE_SOLO_QA_FAIL mode gate");
            bool before=operationSalvageSkillRole(player)==2 && player->getSkillPointsLevelUp()==250 &&
                operationSalvageAmmoSeconds(player,15)==-1 && !operationSalvageAmmoActive(hero,15) &&
                !operationSalvageSnipeUnlocked(hero);
            char details[256];
            snprintf(details,sizeof(details),"SALVAGE_SOLO_QA_INITIAL before=%d rank=%d next=%d snipe=%d contained=%d points=%d",
                before,player->getRankLevel(),player->getSkillPointsLevelUp(),operationSalvageSnipeUnlocked(hero),
                hero->isContained(),player->getSciencePurchasePoints());
            checkpointTrace(details);
            player->addSkillPoints(250);
            before=before && player->getRankLevel()==2 && player->getSkillPointsLevelUp()==750 &&
                !player->isCapableOfPurchasingScience(operationSalvageSkillId(12)) &&
                player->attemptToPurchaseScience(operationSalvageSkillId(5)) &&
                operationSalvageSnipeUnlocked(hero)==!hero->isContained();
            snprintf(details,sizeof(details),"SALVAGE_SOLO_QA_RANK2 before=%d rank=%d next=%d snipe=%d points=%d",
                before,player->getRankLevel(),player->getSkillPointsLevelUp(),operationSalvageSnipeUnlocked(hero),
                player->getSciencePurchasePoints());
            checkpointTrace(details);
            player->addSkillPoints(500);
            before=before && player->getRankLevel()==3 && player->getSkillPointsLevelUp()==1500 &&
                player->isCapableOfPurchasingScience(operationSalvageSkillId(12)) &&
                player->attemptToPurchaseScience(operationSalvageSkillId(6)) && operationSalvageSnipeUnlocked(hero);
            snprintf(details,sizeof(details),"SALVAGE_SOLO_QA_RANK3 before=%d rank=%d next=%d frenzy=%d points=%d",
                before,player->getRankLevel(),player->getSkillPointsLevelUp(),
                player->isCapableOfPurchasingScience(operationSalvageSkillId(12)),player->getSciencePurchasePoints());
            checkpointTrace(details);
            player->addSkillPoints(750);
            const bool after=player->getRankLevel()==4 && player->getSkillPointsLevelUp()==3000 &&
                player->attemptToPurchaseScience(operationSalvageSkillId(15)) &&
                operationSalvageAmmoSeconds(player,15)==-2 && operationSalvageAmmoActive(hero,15);
            snprintf(details,sizeof(details),"SALVAGE_SOLO_QA_UPGRADES before=%d after=%d role=%d next=%d ammo=%d active=%d hero=%s",
                before,after,
                operationSalvageSkillRole(player),player->getSkillPointsLevelUp(),operationSalvageAmmoSeconds(player,15),
                operationSalvageAmmoActive(hero,15),hero->getName().str());
            checkpointTrace(details);
            checkpointTrace(before && after?"SALVAGE_SOLO_QA_UPGRADES_PASS":"SALVAGE_SOLO_QA_FAIL upgrades");
        }
        if(hero->isContained()){stage=-1;return;}
    }
    if(!hero){checkpointTrace("SALVAGE_SOLO_QA_FAIL hero lost");stage=doneStage;return;}
    if(stage==-1)
    {
        if(hero->isContained())return;
        if(solo)
        {
            Player *enemy=nullptr;
            for(Int i=0;i<ThePlayerList->getPlayerCount();++i)
            {
                Player *candidate=ThePlayerList->getNthPlayer(i);
                if(candidate && candidate->getPlayerType()==PLAYER_COMPUTER &&
                   hero->getControllingPlayer()->getRelationship(candidate->getDefaultTeam())==ENEMIES){enemy=candidate;break;}
            }
            const ThingTemplate *templ=TheThingFactory->findTemplate("AmericaVehicleHumvee");
            Object *vehicle=enemy && templ?TheThingFactory->newObject(templ,enemy->getDefaultTeam()):nullptr;
            if(!vehicle){checkpointTrace("SALVAGE_SOLO_QA_FAIL snipe target");stage=doneStage;return;}
            Coord3D pos=*hero->getPosition();pos.x+=70;pos.z=TheTerrainLogic->getGroundHeight(pos.x,pos.y);
            vehicle->setPosition(&pos);
            const bool eligible=TheActionManager->canSnipeVehicle(hero,vehicle,CMD_FROM_SCRIPT);
            hero->chooseBestWeaponForTarget(vehicle,PREFER_MOST_DAMAGE,CMD_FROM_SCRIPT);
            const Weapon *weapon=hero->getCurrentWeapon();
            const bool selected=weapon && weapon->getDamageType()==DAMAGE_SNIPER;
            const CommandSet *commands=TheControlBar->findCommandSet(hero->getCommandSetString());
            const CommandButton *snipeButton=nullptr;
            for(Int i=0;commands && i<MAX_COMMANDS_PER_SET;++i)
            {
                const CommandButton *button=commands->getCommandButton(i);
                Weapon *buttonWeapon=button && button->getCommandType()==GUI_COMMAND_FIRE_WEAPON?
                    hero->getWeaponInWeaponSlot(button->getWeaponSlot()):nullptr;
                if(buttonWeapon && buttonWeapon->getDamageType()==DAMAGE_KILLPILOT){snipeButton=button;break;}
            }
            const bool available=snipeButton && TheActionManager->canFireWeaponAtObject(
                hero,vehicle,CMD_FROM_SCRIPT,snipeButton->getWeaponSlot());
            Coord3D distant=pos;distant.x+=1200.0f;vehicle->setPosition(&distant);
            const bool moving=snipeButton && hero->getAbleToAttackSpecificObject(
                ATTACK_NEW_TARGET,vehicle,CMD_FROM_SCRIPT,snipeButton->getWeaponSlot())==ATTACKRESULT_POSSIBLE_AFTER_MOVING;
            vehicle->setPosition(&pos);
            hero->setWeaponLock(PRIMARY_WEAPON,LOCKED_PERMANENTLY);
            hero->chooseBestWeaponForTarget(vehicle,PREFER_MOST_DAMAGE,CMD_FROM_SCRIPT);
            const bool locked=hero->getCurrentWeapon() && hero->getCurrentWeapon()->getDamageType()==DAMAGE_SNIPER;
            const bool availableLocked=snipeButton && TheActionManager->canFireWeaponAtObject(
                hero,vehicle,CMD_FROM_SCRIPT,snipeButton->getWeaponSlot());
            hero->releaseWeaponLock(LOCKED_PERMANENTLY);
            vehicle->setDisabled(DISABLED_UNMANNED);
            hero->chooseBestWeaponForTarget(vehicle,PREFER_MOST_DAMAGE,CMD_FROM_SCRIPT);
            const bool fallback=hero->getCurrentWeapon() && hero->getCurrentWeapon()->getDamageType()==DAMAGE_SNIPER;
            vehicle->clearDisabled(DISABLED_UNMANNED);
            char details[160];
            snprintf(details,sizeof(details),"SALVAGE_SOLO_QA_SNIPE eligible=%d rifle=%d button=%d available=%d moving=%d locked=%d availableLocked=%d fallback=%d",
                eligible,selected,snipeButton!=nullptr,available,moving,locked,availableLocked,fallback);
            checkpointTrace(details);
            if(!eligible || !selected || !available || !moving || !locked || !availableLocked || !fallback)
            {
                checkpointTrace("SALVAGE_SOLO_QA_FAIL snipe priority");
                TheGameLogic->destroyObject(vehicle);stage=doneStage;return;
            }
            vehicle->getAI()->aiIdle(CMD_FROM_SCRIPT);
            vehicle->setDisabled(DISABLED_SCRIPT_DISABLED);
            snipeTargetID=vehicle->getID();snipeDeadline=frame+30*LOGICFRAMES_PER_SECOND;
            hero->doCommandButtonAtObject(snipeButton,vehicle,CMD_FROM_SCRIPT);
            hero->chooseBestWeaponForTarget(vehicle,PREFER_MOST_DAMAGE,CMD_FROM_SCRIPT);
            if(!hero->getCurrentWeapon() || hero->getCurrentWeapon()->getDamageType()!=DAMAGE_KILLPILOT ||
               hero->getAbleToAttackSpecificObject(ATTACK_NEW_TARGET,vehicle,CMD_FROM_SCRIPT)!=ATTACKRESULT_POSSIBLE)
            {
                checkpointTrace("SALVAGE_SOLO_QA_FAIL manual lock");
                TheGameLogic->destroyObject(vehicle);stage=doneStage;return;
            }
            stage=-2;
            return;
        }
        stage=0;
    }
    if(stage==-2)
    {
        Object *vehicle=TheGameLogic->findObjectByID(snipeTargetID);
        if(vehicle && vehicle->isDisabledByType(DISABLED_UNMANNED))
        {
            Weapon *snipe=nullptr;
            for(Int i=0;i<WEAPONSLOT_COUNT;++i)
            {
                Weapon *candidate=hero->getWeaponInWeaponSlot((WeaponSlotType)i);
                if(candidate && candidate->getDamageType()==DAMAGE_KILLPILOT){snipe=candidate;break;}
            }
            checkpointTrace(snipe && snipe->getPercentReadyToFire()<1.0f?
                "SALVAGE_SOLO_QA_MANUAL_SNIPE_PASS":"SALVAGE_SOLO_QA_FAIL snipe cooldown");
            hero->getAI()->aiIdle(CMD_FROM_SCRIPT);
            TheGameLogic->destroyObject(vehicle);
            stage=0;
        }
        else if(!vehicle || frame>=snipeDeadline)
        {
            checkpointTrace("SALVAGE_SOLO_QA_FAIL snipe execution");
            if(vehicle)TheGameLogic->destroyObject(vehicle);
            stage=doneStage;return;
        }
        else return;
    }
    extern bool operationSalvageHeroDowned(const Object *);
    extern bool operationSalvageFreeRevivePending();
    if(stage>0)
    {
        if(operationSalvageHeroDowned(hero))
        {
            if(stage==(solo?4:3) && !operationSalvageFreeRevivePending())
            {checkpointTrace("SALVAGE_SOLO_QA_LIMIT_PASS");stage=doneStage;}
            return;
        }
        extern bool operationSalvageRescueDestination(const Player *,Coord3D &);
        Coord3D destination;
        if(!operationSalvageRescueDestination(hero->getControllingPlayer(),destination))
        {checkpointTrace("SALVAGE_SOLO_QA_FAIL start");stage=doneStage;return;}
        const Real dx=hero->getPosition()->x-destination.x;
        const Real dy=hero->getPosition()->y-destination.y;
        if(dx*dx+dy*dy>120.0f*120.0f || hero->getBodyModule()->getHealth()<=1.0f)
        {
            char details[256];
            snprintf(details,sizeof(details),"SALVAGE_SOLO_QA_FAIL destination stage=%d distance=%.1f health=%.1f",
                stage,(double)(dx*dx+dy*dy),(double)hero->getBodyModule()->getHealth());
            checkpointTrace(details);stage=doneStage;return;
        }
        if(solo && stage==3 && hero->getControllingPlayer()->getMoney()->countMoney()!=0)
        {checkpointTrace("SALVAGE_SOLO_QA_FAIL paid cost");stage=doneStage;return;}
        checkpointTrace(stage==1?"SALVAGE_SOLO_QA_FIRST_PASS":stage==2?"SALVAGE_SOLO_QA_SECOND_PASS":"SALVAGE_SOLO_QA_PAID_PASS");
    }
    if(solo && stage==2)hero->getControllingPlayer()->getMoney()->setStartingCash(5000);
    DamageInfo dmg;dmg.in.m_damageType=DAMAGE_UNRESISTABLE;dmg.in.m_deathType=DEATH_NORMAL;
    dmg.in.m_sourceID=INVALID_ID;dmg.in.m_amount=1000000;dmg.in.m_kill=TRUE;hero->attemptDamage(&dmg);
    ++stage;next=frame+5;
}

static void privateSalvageMultiRescueProof()
{
    if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) ||
       !GetEnvironmentVariableA("GENERALS_SALVAGE_MULTI_RESCUE_QA",nullptr,0) ||
       !operationSalvageOpeningEnabled())return;
    const UnsignedInt frame=TheGameLogic->getFrame();
    if(frame!=50 && frame!=53)return;
    static ObjectID first=INVALID_ID,second=INVALID_ID;
    if(frame==50)
    {
        Object *a=nullptr,*b=nullptr;
        for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
            if(o->isKindOf(KINDOF_HERO) && operationSalvageParticipant(o->getControllingPlayer()))
            {
                if(!a)a=o;
                else if(o->getControllingPlayer()!=a->getControllingPlayer()){b=o;break;}
            }
        if(!a || !b){checkpointTrace("SALVAGE_MULTI_QA_FAIL missing heroes");return;}
        first=a->getID();second=b->getID();
        DamageInfo dmg;dmg.in.m_damageType=DAMAGE_UNRESISTABLE;dmg.in.m_deathType=DEATH_NORMAL;
        dmg.in.m_sourceID=INVALID_ID;dmg.in.m_amount=1000000;dmg.in.m_kill=TRUE;
        a->attemptDamage(&dmg);b->attemptDamage(&dmg);
    }
    else
    {
        Object *a=TheGameLogic->findObjectByID(first),*b=TheGameLogic->findObjectByID(second);
        bool rescueA=false,rescueB=false;
        for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
            if(o->getName().startsWithNoCase("salvage_rescue_"))
            {
                if(a && o->getControllingPlayer()==a->getControllingPlayer())rescueA=true;
                if(b && o->getControllingPlayer()==b->getControllingPlayer())rescueB=true;
            }
        checkpointTrace(rescueA && rescueB?"SALVAGE_MULTI_QA_RESCUES_PASS":"SALVAGE_MULTI_QA_FAIL rescues");
    }
}

// Isolated solo fixture. Use the actual ability, timer, damage path and
// stock victory transitions, not a counterfeit result in the test code.
// TheSuperHackers @feature Copilot 13/12/2026 Exercise native and stacked vehicle crate bonuses with real objects.
static void privateSalvageVehicleCrateProof()
{
    if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) ||
       !GetEnvironmentVariableA("GENERALS_SALVAGE_CRATE_QA",nullptr,0) ||
       !operationSalvageOpeningEnabled() || TheGameLogic->getFrame()!=50)
        return;
    Player *owner=nullptr;
    for(Int i=0;i<ThePlayerList->getPlayerCount();++i)
        if(operationSalvageParticipant(ThePlayerList->getNthPlayer(i))){owner=ThePlayerList->getNthPlayer(i);break;}
    if(!owner){checkpointTrace("SALVAGE_CRATE_QA_FAIL owner");return;}
    Object *humvee=nullptr,*paladin=nullptr;
    const ThingTemplate *h=TheThingFactory->findTemplate("AmericaVehicleHumvee");
    const ThingTemplate *p=TheThingFactory->findTemplate("AmericaTankPaladin");
    if(!h || !p){checkpointTrace("SALVAGE_CRATE_QA_FAIL templates");return;}
    humvee=TheThingFactory->newObject(h,owner->getDefaultTeam());
    paladin=TheThingFactory->newObject(p,owner->getDefaultTeam());
    if(!humvee || !paladin){checkpointTrace("SALVAGE_CRATE_QA_FAIL spawn");return;}
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
        if(o->isKindOf(KINDOF_HERO)&&operationSalvageParticipant(o->getControllingPlayer()))
        {humvee->setPosition(o->getPosition());break;}
    const Real before=humvee->getAIUpdateInterface()?humvee->getAIUpdateInterface()->getCurLocomotorSpeed():0;
    const ThingTemplate *crateTemplate=TheThingFactory->findTemplate("SalvageCrate");
    Int appliedPickups=0;
    if(crateTemplate)
        for(Int i=0;i<3;++i)
        {
            Object *crate=TheThingFactory->newObject(crateTemplate,ThePlayerList->getNeutralPlayer()->getDefaultTeam());
            if(!crate)continue;
            crate->setPosition(humvee->getPosition());
            for(BehaviorModule **module=crate->getBehaviorModules();module && *module;++module)
            {
                if(CollideModuleInterface *collide=(*module)->getCollide())
                {
                    collide->onCollide(humvee,nullptr,nullptr);
                    ++appliedPickups;
                    break;
                }
            }
        }
    if(crateTemplate)
    {
        Object *crate=TheThingFactory->newObject(crateTemplate,ThePlayerList->getNeutralPlayer()->getDefaultTeam());
        if(crate)
        {
            crate->setPosition(paladin->getPosition());
            for(BehaviorModule **module=crate->getBehaviorModules();module && *module;++module)
                if(CollideModuleInterface *collide=(*module)->getCollide())
                {collide->onCollide(paladin,nullptr,nullptr);break;}
        }
    }
    const Real after=humvee->getAIUpdateInterface()?humvee->getAIUpdateInterface()->getCurLocomotorSpeed():0;
    const UpgradeTemplate *tow=TheUpgradeCenter->findUpgrade("Upgrade_AmericaTOWMissile");
    const UpgradeTemplate *armor=TheUpgradeCenter->findUpgrade("Upgrade_AmericaCompositeArmor");
    const UpgradeTemplate *drone=TheUpgradeCenter->findUpgrade("Upgrade_AmericaBattleDrone");
    if(tow)humvee->giveUpgrade(tow);
    if(armor)paladin->giveUpgrade(armor);
    if(drone)humvee->giveUpgrade(drone);
    const bool pass=appliedPickups==3 && humvee->getSalvageCrateBonusCount()==3 &&
        paladin->getSalvageCrateBonusCount()==1 && after>before &&
        (!tow || humvee->hasUpgrade(tow)) && (!armor || paladin->hasUpgrade(armor)) &&
        (!drone || humvee->hasUpgrade(drone));
    SaveCode saveLoad=SC_ERROR;
    SaveResult saved=TheGameState->saveGame("crate-normal-save.sav",UnicodeString(L"Operation Salvage crate proof"),SAVE_FILE_TYPE_NORMAL);
    if(saved.saveCode==SC_OK && !saved.filename.isEmpty())
    {
        AvailableGameInfo info;info.filename=saved.filename.str();info.next=nullptr;info.prev=nullptr;
        try
        {
            TheGameState->getSaveGameInfoFromFile(info.filename,&info.saveGameInfo);
            saveLoad=TheGameState->loadGame(info);
        }
        catch(...)
        {
            saveLoad=SC_ERROR;
        }
    }
    char saveLine[220];snprintf(saveLine,sizeof(saveLine),"SALVAGE_CRATE_SAVE_LOAD save=%d load=%d count=%u",
        saved.saveCode,(int)saveLoad,humvee->getSalvageCrateBonusCount());
    checkpointTrace(saveLine);
    char line[220];snprintf(line,sizeof(line),"SALVAGE_CRATE_QA_%s pickups=%d humveeCount=%u paladinCount=%u speed=%.3f/%.3f tow=%d armor=%d drone=%d",
        pass?"PASS":"FAIL",appliedPickups,humvee->getSalvageCrateBonusCount(),paladin->getSalvageCrateBonusCount(),before,after,
        tow?humvee->hasUpgrade(tow):-1,armor?paladin->hasUpgrade(armor):-1,drone?humvee->hasUpgrade(drone):-1);
    checkpointTrace(line);
    TheGameLogic->destroyObject(humvee);TheGameLogic->destroyObject(paladin);
}

// TheSuperHackers @feature Copilot 11/12/2026 Exercise borrowed vehicle veterancy through real containment.
static void privateSalvageVehicleRankProof()
{
    if (!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA", nullptr, 0) ||
        !GetEnvironmentVariableA("GENERALS_SALVAGE_RANK_TEST", nullptr, 0) ||
        !operationSalvageOpeningEnabled() || TheGameLogic->getFrame() != 50)
        return;
    Object *source = nullptr;
    for (Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject())
        if (obj->getName().startsWithNoCase("salvage_hero_") &&
            operationSalvageParticipant(obj->getControllingPlayer())) { source = obj; break; }
    const ThingTemplate *humvee = TheThingFactory->findTemplate("AmericaVehicleHumvee");
    if (!source || !humvee) { checkpointTrace("SALVAGE_RANK_FAIL fixture"); return; }
    Team *team = source->getControllingPlayer()->getDefaultTeam();
    Object *vehicle = TheThingFactory->newObject(humvee, team);
    Object *first = TheThingFactory->newObject(source->getTemplate(), team);
    Object *second = TheThingFactory->newObject(source->getTemplate(), team);
    if (!vehicle || !first || !second || !vehicle->getContain())
    {
        checkpointTrace("SALVAGE_RANK_FAIL spawn");
        if (vehicle) TheGameLogic->destroyObject(vehicle);
        if (first) TheGameLogic->destroyObject(first);
        if (second) TheGameLogic->destroyObject(second);
        return;
    }
    vehicle->setPosition(source->getPosition());
    first->setPosition(source->getPosition());
    second->setPosition(source->getPosition());
    first->setName(AsciiString("salvage_hero_rank_test_first"));
    second->setName(AsciiString("salvage_hero_rank_test_second"));
    vehicle->getExperienceTracker()->setVeterancyLevel(LEVEL_VETERAN, FALSE);
    first->getExperienceTracker()->setVeterancyLevel(LEVEL_ELITE, FALSE);
    second->getExperienceTracker()->setVeterancyLevel(LEVEL_HEROIC, FALSE);
    const Int originalXP = vehicle->getExperienceTracker()->getCurrentExperience();
    const Real originalHealth = vehicle->getBodyModule()->getMaxHealth();
    ContainModuleInterface *contain = vehicle->getContain();
    contain->addToContain(first);
    bool pass = first->getContainedBy() == vehicle && vehicle->getVeterancyLevel() == LEVEL_ELITE &&
        vehicle->getExperienceTracker()->getCurrentExperience() == originalXP &&
        vehicle->testWeaponSetFlag(WEAPONSET_ELITE);
    contain->addToContain(second);
    pass = pass && second->getContainedBy() == vehicle && vehicle->getVeterancyLevel() == LEVEL_HEROIC &&
        vehicle->testWeaponSetFlag(WEAPONSET_HERO);
    second->getExperienceTracker()->setVeterancyLevel(LEVEL_REGULAR, FALSE);
    pass = pass && vehicle->getVeterancyLevel() == LEVEL_ELITE && vehicle->testWeaponSetFlag(WEAPONSET_ELITE);
    contain->removeFromContain(first);
    pass = pass && vehicle->getVeterancyLevel() == LEVEL_REGULAR && !vehicle->testWeaponSetFlag(WEAPONSET_ELITE);
    contain->removeFromContain(second);
    pass = pass && vehicle->getVeterancyLevel() == LEVEL_VETERAN &&
        vehicle->testWeaponSetFlag(WEAPONSET_VETERAN) &&
        vehicle->getExperienceTracker()->getCurrentExperience() == originalXP &&
        std::fabs(vehicle->getBodyModule()->getMaxHealth() - originalHealth) < 0.01f;
    checkpointTrace(pass ? "SALVAGE_RANK_PASS" : "SALVAGE_RANK_FAIL transition");
    TheGameLogic->destroyObject(first);
    TheGameLogic->destroyObject(second);
    TheGameLogic->destroyObject(vehicle);
}

static void privateSalvageVehicleProof()
{
    if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) ||
       !GetEnvironmentVariableA("GENERALS_SALVAGE_VEHICLE_QA",nullptr,0) ||
       !operationSalvageOpeningEnabled())return;
    const UnsignedInt frame=TheGameLogic->getFrame();
    static ObjectID targetID=INVALID_ID,crusherID=INVALID_ID;
    static Coord3D origin={};
    static UnsignedInt fuse=0;
    Object *burton=nullptr,*crusher=nullptr;
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
    {
        if(o->getName().startsWithNoCase("salvage_hero_burton"))burton=o;
        if(!crusher && o->getTemplate()->getName().compareNoCase("AmericaTankCrusader")==0 &&
           o->getControllingPlayer()->getPlayerType()==PLAYER_COMPUTER && o->getAI())crusher=o;
    }
    if(frame==20)
    {
        if(!burton || !crusher){checkpointTrace("SALVAGE_VEHICLE_QA_FAIL missing");return;}
        crusherID=crusher->getID();
        auto *owner=crusher->getControllingPlayer();
        auto *truck=TheThingFactory->newObject(TheThingFactory->findTemplate("AmericaVehicleHumvee"),owner->getDefaultTeam());
        auto *rider=TheThingFactory->newObject(TheThingFactory->findTemplate("AmericaInfantryRanger"),owner->getDefaultTeam());
        if(!truck || !rider){checkpointTrace("SALVAGE_VEHICLE_QA_FAIL spawn");return;}
        origin=*burton->getPosition();
        Coord3D pos=origin;pos.x+=25;pos.z=TheTerrainLogic->getGroundHeight(pos.x,pos.y);
        truck->setPosition(&pos);rider->setPosition(&pos);truck->getContain()->addToContain(rider);
        truck->getAI()->aiIdle(CMD_FROM_SCRIPT);truck->setDisabled(DISABLED_SCRIPT_DISABLED);
        targetID=truck->getID();
        auto *power=burton->findSpecialPowerModuleInterface(SPECIAL_TIMED_CHARGES);
        if(!power){checkpointTrace("SALVAGE_VEHICLE_QA_FAIL no_power");return;}
        burton->doSpecialPowerAtObject(power->getSpecialPowerTemplate(),truck,0);
    }
    if(frame>=21 && frame<=45 && !fuse)
    {
        Object *truck=TheGameLogic->findObjectByID(targetID);
        for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
            if(truck && o->getProducerID()==targetID)
                if(auto *bomb=static_cast<StickyBombUpdate*>(o->findUpdateModule(NAMEKEY("StickyBombUpdate"))))
                {
                    fuse=bomb->getDetonationFrame();
                    char line[160];snprintf(line,sizeof(line),"SALVAGE_VEHICLE_QA_FUSE frame=%u detonation=%u remaining=%u",frame,fuse,fuse-frame);checkpointTrace(line);
                    if(burton){Coord3D retreat=origin;retreat.x-=125;retreat.z=TheTerrainLogic->getGroundHeight(retreat.x,retreat.y);burton->setPosition(&retreat);}
                    break;
                }
        if(frame==45 && !fuse)checkpointTrace("SALVAGE_VEHICLE_QA_FAIL no_charge");
    }
    if(fuse && frame==fuse+3)
    {
        Object *truck=TheGameLogic->findObjectByID(targetID);
        bool pass=truck && !truck->isEffectivelyDead() && !truck->isDestroyed() &&
            truck->getControllingPlayer()==ThePlayerList->getNeutralPlayer() &&
            truck->isDisabledByType(DISABLED_UNMANNED) && truck->getContain()->getContainCount()==0 &&
            truck->getBodyModule()->getHealth()>0.0f &&
            truck->getBodyModule()->getHealth()<=truck->getBodyModule()->getMaxHealth()*0.101f;
        char line[200];snprintf(line,sizeof(line),"SALVAGE_VEHICLE_QA_CHARGE_%s hull=%.2f max=%.2f",pass?"PASS":"FAIL",
            truck?(double)truck->getBodyModule()->getHealth():-1.0,truck?(double)truck->getBodyModule()->getMaxHealth():-1.0);checkpointTrace(line);
    }
    if(frame==400)
    {
        crusher=TheGameLogic->findObjectByID(crusherID);
        bool pass=crusher!=nullptr;int n=0;
        for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
            if(o->isKindOf(KINDOF_HERO) && operationSalvageParticipant(o->getControllingPlayer()))
            {
                ++n;pass=pass && crusher && crusher->canCrushOrSquish(o);
                DamageInfo dmg;dmg.in.m_damageType=DAMAGE_CRUSH;dmg.in.m_deathType=DEATH_CRUSHED;
                dmg.in.m_sourceID=crusherID;dmg.in.m_amount=1000000.0f;
                o->attemptDamage(&dmg);
                pass=pass && o->isDisabledByType(DISABLED_SCRIPT_DISABLED) && !o->isEffectivelyDead();
            }
        checkpointTrace(pass && n?"SALVAGE_VEHICLE_QA_CRUSH_PASS":"SALVAGE_VEHICLE_QA_CRUSH_FAIL");
    }
    if(frame==402)checkpointTrace(TheScriptEngine->isGameEnding()?"SALVAGE_VEHICLE_QA_DEFEAT_PASS":"SALVAGE_VEHICLE_QA_DEFEAT_FAIL");
}

static void privateSalvageGarrisonDefenseProof()
{
    char scenario[32]={};
    if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) ||
       !GetEnvironmentVariableA("GENERALS_SALVAGE_GARRISON_QA",scenario,sizeof(scenario)) ||
       !TheGameLogic->isInSinglePlayerGame() || !operationSalvageOpeningEnabled())return;
    const bool kell=AsciiString(scenario).startsWithNoCase("kell");
    const bool infantry=AsciiString(scenario).startsWithNoCase("infantry");
    const int direction=infantry && scenario[8]>='0' && scenario[8]<='3'?scenario[8]-'0':0;
    const int location=infantry && scenario[9]>='0' && scenario[9]<='8'?scenario[9]-'0':4;
    const Real distance=infantry && scenario[11]=='1'?150.0f:infantry && scenario[11]=='2'?190.0f:90.0f;
    const unsigned frame=TheGameLogic->getFrame();
    if(frame<120 || frame>450)return;
    static ObjectID heroID=INVALID_ID,buildingID=INVALID_ID,rocketID=INVALID_ID;
    static bool acquired=false,heroHit=false;
    Object *hero=TheGameLogic->findObjectByID(heroID),*building=TheGameLogic->findObjectByID(buildingID),
        *rocket=TheGameLogic->findObjectByID(rocketID);
    Player *enemy=nullptr;
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
        if(o->getName().compareNoCase("salvage_enemy_hq")==0)enemy=o->getControllingPlayer();
    if(!enemy)return;
    if(frame==120)
    {
        for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
            if(o->getName().startsWithNoCase(kell?"salvage_hero_kell":"salvage_hero_burton"))hero=o;
        if(!hero){checkpointTrace("SALVAGE_DEFENSE_FAIL no_hero");return;}
        if(infantry)
        {
            const char *type=scenario[10]=='t'?"ChinaInfantryTankHunter":
                scenario[10]=='g'?"GLAInfantryRebel":"AmericaInfantryRanger";
            hero=TheThingFactory->newObject(TheThingFactory->findTemplate(type),hero->getControllingPlayer()->getDefaultTeam());
            if(!hero){checkpointTrace("SALVAGE_DEFENSE_FAIL no_infantry");return;}
        }
        if(hero->isContained())
        {
            Object *container=hero->getContainedBy();
            if(!container || !container->getContain()){checkpointTrace("SALVAGE_DEFENSE_FAIL no_container");return;}
            container->getContain()->removeFromContain(hero,TRUE);
            hero->setLayer(LAYER_GROUND);
        }
        Real best=1e20f;
        for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
        {
            if(o->isDestroyed()||o->isEffectivelyDead()||!o->getContain()||
               !o->getContain()->isGarrisonable()||o->getContain()->getContainCount()||
               !o->isKindOf(KINDOF_STRUCTURE)||hero->getRelationship(o)==ENEMIES)continue;
            Real dx=o->getPosition()->x-(infantry?1690.0f+(location%3-1)*180.0f:hero->getPosition()->x),
                 dy=o->getPosition()->y-(infantry?1210.0f+(location/3-1)*180.0f:hero->getPosition()->y),d=dx*dx+dy*dy;
            if(d<best){best=d;building=o;}
        }
        if(!building){checkpointTrace("SALVAGE_DEFENSE_FAIL no_building");return;}
        heroID=hero->getID();buildingID=building->getID();
        if(infantry)
        {
            char line[256];
            snprintf(line,sizeof(line),"SALVAGE_DEFENSE_BUILDING type=%s x=%.1f y=%.1f direction=%d",
                building->getTemplate()->getName().str(),(double)building->getPosition()->x,(double)building->getPosition()->y,direction);
            checkpointTrace(line);
            building->getBodyModule()->setMaxHealth(100000.0f,FULLY_HEAL);
            for(Object *o=TheGameLogic->getFirstObject();o;)
            {
                Object *next=o->getNextObject();
                const Real dx=o->getPosition()->x-building->getPosition()->x,dy=o->getPosition()->y-building->getPosition()->y;
                if(o->getControllingPlayer()==enemy && (o->isKindOf(KINDOF_INFANTRY)||o->isKindOf(KINDOF_VEHICLE)) &&
                   dx*dx+dy*dy<500.0f*500.0f)TheGameLogic->destroyObject(o);
                o=next;
            }
        }
        Coord3D p=*building->getPosition();p.x+=18;
        hero->setPosition(&p);building->getContain()->addToContain(hero);
    }
    else if(frame==180)
    {
        if(!hero || !building || hero->getContainedBy()!=building){checkpointTrace("SALVAGE_DEFENSE_FAIL no_garrison");return;}
        rocket=TheThingFactory->newObject(TheThingFactory->findTemplate("AmericaInfantryMissileDefender"),enemy->getDefaultTeam());
        if(!rocket){checkpointTrace("SALVAGE_DEFENSE_FAIL no_rocket");return;}
        Coord3D p=*building->getPosition();
        if(direction==0)p.x+=distance;
        if(direction==1)p.y+=distance;
        if(direction==2)p.x-=distance;
        if(direction==3)p.y-=distance;
        p.z=TheTerrainLogic->getGroundHeight(p.x,p.y);
        rocket->setPosition(&p);rocketID=rocket->getID();
        rocket->getBodyModule()->setMaxHealth(100000.0f,FULLY_HEAL);
        if(!kell && !infantry)hero->setWeaponLock(SECONDARY_WEAPON,LOCKED_PERMANENTLY);
        rocket->getAI()->aiAttackObject(building,NO_MAX_SHOTS_LIMIT,CMD_FROM_SCRIPT);
        checkpointTrace("SALVAGE_DEFENSE_ROCKET_ORDER");
    }
    else if(hero && building && rocketID!=INVALID_ID)
    {
        const DamageInfo *lastHit=rocket && rocket->getBodyModule()?rocket->getBodyModule()->getLastDamageInfo():nullptr;
        if(lastHit && lastHit->in.m_sourceID==heroID && lastHit->out.m_actualDamageDealt>0)heroHit=true;
        if(rocket && hero->getAI()->getCurrentVictim()==rocket)acquired=true;
        if(frame!=210 && frame!=240 && frame!=270 && frame!=330 && frame!=450)return;
        char line[400];
        snprintf(line,sizeof(line),"SALVAGE_DEFENSE frame=%u acquired=%d hit=%d hp=%.1f shroud=%d canattack=%d weapon=%s garrison=%d building_hp=%.1f enemy_attacking=%d blocked=%d",
          frame,(int)acquired,(int)heroHit,rocket?(double)rocket->getBodyModule()->getHealth():0.0,
          rocket?(int)rocket->getShroudedStatus(hero->getControllingPlayer()->getPlayerIndex()):-1,
          rocket?(int)hero->getAbleToAttackSpecificObject(ATTACK_NEW_TARGET,rocket,CMD_FROM_AI):-1,
          hero->getCurrentWeapon()?hero->getCurrentWeapon()->getName().str():"none",hero->getContainedBy()==building,
          (double)building->getBodyModule()->getHealth(),rocket && rocket->getAI()->isAttacking(),
          rocket?TheAI->pathfinder()->isAttackViewBlockedByObstacle(hero,*hero->getPosition(),rocket,*rocket->getPosition()):-1);
        checkpointTrace(line);
        if(frame==450)
        {
            bool pass=heroHit && hero->getContainedBy()==building;
            if(infantry)
            {
                const bool underAttack=rocket && building->getBodyModule()->getHealth()<100000.0f;
                pass=underAttack && hero->getContainedBy()==building &&
                    (scenario[11]=='2' ? !acquired && !heroHit &&
                        hero->getAbleToAttackSpecificObject(ATTACK_NEW_TARGET,rocket,CMD_FROM_AI)!=ATTACKRESULT_POSSIBLE :
                        acquired && heroHit);
            }
            checkpointTrace(pass?"SALVAGE_DEFENSE_AUTO_PASS":"SALVAGE_DEFENSE_AUTO_FAIL");
        }
        if(frame==450 && !infantry && !hero->isEffectivelyDead())
        {
            Player *owner=hero->getControllingPlayer();
            Object *target=TheThingFactory->newObject(TheThingFactory->findTemplate("AmericaVehicleHumvee"),enemy->getDefaultTeam());
            if(!target)return;
            Coord3D p=*building->getPosition();p.y+=170;target->setPosition(&p);
            const unsigned price=target->getTemplate()->calcCostToBuild(enemy),before=owner->getMoney()->countMoney();
            DamageInfo damage;damage.in.m_damageType=DAMAGE_UNRESISTABLE;damage.in.m_deathType=DEATH_NORMAL;
            damage.in.m_sourceID=heroID;damage.in.m_amount=1000000.0f;damage.in.m_kill=TRUE;
            target->attemptDamage(&damage);
            unsigned after=owner->getMoney()->countMoney();
            snprintf(line,sizeof(line),"SALVAGE_UNIT_BOUNTY_%s before=%u after=%u price=%u",
              after==before+(price*75+99)/100?"PASS":"FAIL",before,after,price);checkpointTrace(line);
        }
    }
}

static void privateSalvagePassengerExitProof()
{
    if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) ||
       !GetEnvironmentVariableA("GENERALS_SALVAGE_PASSENGER_QA",nullptr,0) ||
       !TheGameLogic->isInLanGame() || !operationSalvageOpeningEnabled())return;
    const unsigned currentFrame=TheGameLogic->getFrame();
    static unsigned step=0;
    static const unsigned steps[]={45,65,90,110,160,200,240,260,310,360};
    if(step>=ARRAY_SIZE(steps) || currentFrame<steps[step])return;
    const unsigned frame=steps[step++];
    if(frame!=45 && frame!=65 && frame!=90 && frame!=110 && frame!=160 && frame!=200 &&
       frame!=240 && frame!=260 && frame!=310 && frame!=360)return;
    Player *owner=ThePlayerList->getPlayerFromSlotIndex(0),*guest=ThePlayerList->getPlayerFromSlotIndex(1);
    if(!owner || !guest)return;
    static ObjectID tankID=INVALID_ID,buildingID=INVALID_ID,heroID[2]={INVALID_ID,INVALID_ID};
    Object *tank=TheGameLogic->findObjectByID(tankID),*building=TheGameLogic->findObjectByID(buildingID);
    Object *hero[2]={TheGameLogic->findObjectByID(heroID[0]),TheGameLogic->findObjectByID(heroID[1])};
    const Int slot=ThePlayerList->getSlotIndex(ThePlayerList->getLocalPlayer()->getPlayerIndex());
    auto select=[&](Object *o){if(o){auto *m=TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);m->appendBooleanArgument(TRUE);m->appendObjectIDArgument(o->getID());}};
    auto leave=[&](Object *o){if(o){auto *m=TheMessageStream->appendMessage(GameMessage::MSG_EXIT);m->appendObjectIDArgument(o->getID());}};
    if(frame==45){
        for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject()){
            if(o->isKindOf(KINDOF_HERO) && o->getControllingPlayer()==owner)hero[0]=o;
            if(o->isKindOf(KINDOF_HERO) && o->getControllingPlayer()==guest)hero[1]=o;
        }
        if(!hero[0] || !hero[1]){checkpointTrace("SALVAGE_PASSENGER_FAIL heroes");return;}
        heroID[0]=hero[0]->getID();heroID[1]=hero[1]->getID();
        const ThingTemplate *type=TheThingFactory->findTemplate("AmericaVehicleHumvee");
        if(!type)return;
        tank=TheThingFactory->newObject(type,owner->getDefaultTeam());
        Coord3D pos=*hero[0]->getPosition();pos.x+=45;tank->setPosition(&pos);
        tank->setCaptured(TRUE);tankID=tank->getID();
        tank->getContain()->addToContain(hero[0]);tank->getContain()->addToContain(hero[1]);
        checkpointTrace(operationSalvageHasOwnPassenger(tank,owner)&&operationSalvageHasOwnPassenger(tank,guest)?"SALVAGE_PASSENGER_BOTH_BOARD_PASS":"SALVAGE_PASSENGER_FAIL board");
    }else if(!hero[0] || !hero[1] || !tank)return;
    else if(frame==65 && slot==0)select(tank);
    else if(frame==90 && slot==1)select(tank);
    else if(frame==110){
        checkpointTrace(operationSalvageCanIssue(tank,owner)&&!operationSalvageCanIssue(tank,guest)&&operationSalvageHasOwnPassenger(tank,guest)&&operationSalvageCanExitPassenger(tank,hero[0],guest)?"SALVAGE_PASSENGER_RESERVATION_PASS":"SALVAGE_PASSENGER_FAIL reservation");
        if(slot==1){leave(hero[0]);leave(hero[1]);}
    }else if(frame==160){
        checkpointTrace(!hero[0]->isContained() && !hero[1]->isContained()?"SALVAGE_PASSENGER_GUEST_EXIT_PASS":"SALVAGE_PASSENGER_FAIL guest_exit");
        if(slot==0 && hero[0]->getContainedBy()==tank)leave(hero[0]);
    }else if(frame==200){
        checkpointTrace(!hero[0]->isContained()&&!hero[1]->isContained()&&tank->getContain()->getContainCount()==0?"SALVAGE_PASSENGER_OWNER_EXIT_PASS":"SALVAGE_PASSENGER_FAIL owner_exit");
        Real best=1.0e20f;
        for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
            if(o->getContain() && o->getContain()->isGarrisonable() && o->getContain()->getContainMax()>=2 &&
               o->getContain()->getContainCount()==0 && o->getControllingPlayer()==ThePlayerList->getNeutralPlayer() && !o->isEffectivelyDead()){
                const Real dx=o->getPosition()->x-hero[0]->getPosition()->x,dy=o->getPosition()->y-hero[0]->getPosition()->y;
                const Real dist=dx*dx+dy*dy;
                if(dist<best){best=dist;building=o;}
            }
        if(!building){checkpointTrace("SALVAGE_PASSENGER_FAIL building");return;}
        buildingID=building->getID();
        building->getContain()->addToContain(hero[0]);building->getContain()->addToContain(hero[1]);
    }else if(frame==240){
        checkpointTrace(building&&operationSalvageHasOwnPassenger(building,owner)&&operationSalvageHasOwnPassenger(building,guest)?"SALVAGE_PASSENGER_GARRISON_BOARD_PASS":"SALVAGE_PASSENGER_FAIL garrison_board");
        if(slot==0)select(building);
    }else if(frame==260 && slot==1)leave(hero[1]);
    else if(frame==310){
        checkpointTrace(building&&hero[0]->getContainedBy()==building&&!hero[1]->isContained()?"SALVAGE_PASSENGER_GARRISON_GUEST_PASS":"SALVAGE_PASSENGER_FAIL garrison_guest");
        if(slot==0)leave(hero[0]);
    }else if(frame==360){
        checkpointTrace(building&&!hero[0]->isContained()&&!hero[1]->isContained()&&building->getContain()->getContainCount()==0?"SALVAGE_PASSENGER_GARRISON_OWNER_PASS":"SALVAGE_PASSENGER_FAIL garrison_owner");
    }
}

static void privateSalvageCrewProof()
{
    if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) ||
       !GetEnvironmentVariableA("GENERALS_SALVAGE_CREW_TEST",nullptr,0) ||
       !TheGameLogic->isInLanGame() || !operationSalvageOpeningEnabled())return;
    const unsigned frame=TheGameLogic->getFrame();
    if(frame!=180 && frame!=245 && frame!=300 && frame!=750 && frame!=850 &&
       frame!=855 && frame!=860 && frame!=930 && frame!=950 && frame!=960 && frame!=1010 && frame!=1040 && frame!=1060 && frame!=1100 && frame!=1145 && frame!=1210 && frame!=1240 && frame!=1280 && frame!=1730 && frame!=1760)return;
    static ObjectID tankID=INVALID_ID, buildingID=INVALID_ID, tranqID=INVALID_ID;
    static unsigned oilBefore=0;
    static Real tranqHealth=0;
    static Player *tranqOwner=nullptr;
    static Coord3D reboardStart={};
    Object *heroes[3]={};int count=0;
    Object *tank=TheGameLogic->findObjectByID(tankID),*building=TheGameLogic->findObjectByID(buildingID);
    Object *lotus=nullptr,*oil=nullptr,*troop=nullptr,*burton=nullptr;
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject()){
        if(o->isDestroyed() || o->isEffectivelyDead())continue;
        if(o->isKindOf(KINDOF_HERO) && operationSalvageParticipant(o->getControllingPlayer()) && count<3){
            heroes[count++]=o;
            if(o->getName().startsWithNoCase("salvage_hero_lotus"))lotus=o;
            if(o->getTemplate()->getName().compareNoCase("AmericaInfantryColonelBurton")==0)burton=o;
        }
        if(frame==180 && !tank && o->getTemplate()->getName().compareNoCase("AmericaVehicleHumvee")==0 &&
           o->getContain() && o->getAI())tank=o;
        if(frame==960 && !building && o->getContain() && o->getContain()->isGarrisonable() &&
           o->getContain()->getContainMax()>=3 && o->getContain()->getContainCount()==0)building=o;
        if(o->getTemplate()->getName().compareNoCase("TechOilDerrick")==0)oil=o;
        if(!troop && o->isKindOf(KINDOF_INFANTRY) && !o->isKindOf(KINDOF_HERO) &&
           !o->isKindOf(KINDOF_IMMUNE_TO_CAPTURE) && o->getControllingPlayer()->getPlayerType()==PLAYER_COMPUTER)troop=o;
    }
    if(count<2){checkpointTrace("SALVAGE_CREW_FAIL no_heroes");return;}
    if(frame==180){
        if(!tank){checkpointTrace("SALVAGE_CREW_FAIL no_tank");return;}
        tankID=tank->getID();
        Coord3D pos=*heroes[0]->getPosition();pos.x+=45; tank->setPosition(&pos);
        tank->getAI()->aiIdle(CMD_FROM_SCRIPT);tank->setDisabled(DISABLED_UNMANNED);
        for(int i=0;i<count;++i){pos.x-=10;heroes[i]->setPosition(&pos);heroes[i]->getAI()->aiEnter(tank,CMD_FROM_SCRIPT);}
        if(lotus && lotus->getCurrentWeapon()){
            char line[200];snprintf(line,sizeof(line),"SALVAGE_LOTUS_WEAPON %s",lotus->getCurrentWeapon()->getName().str());checkpointTrace(line);
        }
    }else if(frame==245 || frame==750){
        bool pass=tank && tank->getContain() && tank->getContain()->getContainCount()==count &&
            tank->isCaptured() && !tank->isDisabledByType(DISABLED_UNMANNED);
        for(int i=0;i<count;++i)pass=pass && heroes[i]->getContainedBy()==tank;
        checkpointTrace(pass?(frame==245?"SALVAGE_CREW_BOARD_PASS":"SALVAGE_CREW_RESTORE_PASS"):"SALVAGE_CREW_FAIL passenger_state");
    }else if(frame==300){
        if(!oil){checkpointTrace("SALVAGE_CREW_FAIL no_oil");return;}
        auto *owner=heroes[0]->getControllingPlayer();oilBefore=owner->getMoney()->countMoney();
        oil->setTeam(owner->getDefaultTeam());
        oil->setCaptured(true);
    }else if(frame==850){
        char line[200];snprintf(line,sizeof(line),"SALVAGE_OIL_CAPTURE before=%u after=%u",oilBefore,heroes[0]->getControllingPlayer()->getMoney()->countMoney());checkpointTrace(line);
        if(tank && tank->getContain())tank->getContain()->removeAllContained();
        checkpointTrace(tank && tank->isDisabledByType(DISABLED_UNMANNED)?"SALVAGE_CREW_EXIT_PASS":"SALVAGE_CREW_FAIL exit");
    }else if(frame==855){
        if(!tank){checkpointTrace("SALVAGE_CREW_FAIL no_humvee_reentry");return;}
        // Exercise the native collision method directly, before the custom
        // enter-state tick can clear the disable, as happens during real play.
        Coord3D pos=*tank->getPosition();pos.x+=55;
        heroes[0]->setPosition(&pos);
        heroes[0]->getAI()->aiEnter(tank,CMD_FROM_PLAYER);
        if(heroes[0]->getAI()->getEnterTarget()!=tank){checkpointTrace("SALVAGE_CREW_FAIL no_native_entry");return;}
        static_cast<OpenContain*>(tank->getContain())->onCollide(heroes[0],nullptr,nullptr);
        const bool boarded=heroes[0]->getContainedBy()==tank && tank->getContain()->getContainCount()==1;
        checkpointTrace(boarded && !tank->isDisabledByType(DISABLED_UNMANNED)?"SALVAGE_CREW_REBOARD_PASS":"SALVAGE_CREW_FAIL native_reboard");
    }else if(frame==860){
        if(!tank || tank->isDisabled()){checkpointTrace("SALVAGE_CREW_FAIL disabled_after_reboard");return;}
        reboardStart=*tank->getPosition();
        Coord3D dest=reboardStart;dest.y+=65;dest.z=TheTerrainLogic->getGroundHeight(dest.x,dest.y);
        for(int i=1;i<count;++i){Coord3D clear=reboardStart;clear.y-=80+20*i;clear.z=TheTerrainLogic->getGroundHeight(clear.x,clear.y);heroes[i]->setPosition(&clear);}
        tank->getAI()->aiMoveToPosition(&dest,CMD_FROM_PLAYER);
        char line[208];snprintf(line,sizeof(line),"SALVAGE_DRIVE_START x=%.1f y=%.1f destX=%.1f destY=%.1f ai=%d disabled=%d",reboardStart.x,reboardStart.y,dest.x,dest.y,(int)tank->getAI()->getCurrentStateID(),(int)tank->isDisabled());checkpointTrace(line);
    }else if(frame==930){
        if(!tank){checkpointTrace("SALVAGE_CREW_FAIL no_humvee_move");return;}
        const Real dx=tank->getPosition()->x-reboardStart.x,dy=tank->getPosition()->y-reboardStart.y;
        char line[208];snprintf(line,sizeof(line),"SALVAGE_DRIVE_END dx=%.1f dy=%.1f ai=%d disabled=%d moving=%d",dx,dy,(int)tank->getAI()->getCurrentStateID(),(int)tank->isDisabled(),(int)tank->getAI()->isMoving());checkpointTrace(line);
        checkpointTrace(dx*dx+dy*dy>64.0f?"SALVAGE_CREW_DRIVE_PASS":"SALVAGE_CREW_FAIL no_movement_after_reboard");
        tank->getAI()->aiIdle(CMD_FROM_PLAYER);
        tank->getContain()->orderAllPassengersToExit(CMD_FROM_PLAYER,FALSE);
    }else if(frame==950){
        checkpointTrace(tank && tank->getContain()->getContainCount()==0 &&
            !heroes[0]->isContained() && tank->isDisabledByType(DISABLED_UNMANNED)?
            "SALVAGE_CREW_EVACUATE_PASS":"SALVAGE_CREW_FAIL evacuate_after_reboard");
    }else if(frame==960){
        if(!building){checkpointTrace("SALVAGE_GARRISON_FAIL no_building");return;}
        buildingID=building->getID();
        Coord3D pos=*building->getPosition();pos.x+=18;
        for(int i=0;i<count;++i){heroes[i]->setPosition(&pos);heroes[i]->getAI()->aiEnter(building,CMD_FROM_SCRIPT);}

    }else if(frame==1010){
        bool pass=building && building->getContain() && building->getContain()->getContainCount()==count;
        for(int i=0;i<count;++i)pass=pass && heroes[i]->getContainedBy()==building;
        checkpointTrace(pass?"SALVAGE_GARRISON_PASS":"SALVAGE_GARRISON_FAIL shared");
        if(burton)
        {
            Weapon *rifle=burton->getWeaponInWeaponSlot(PRIMARY_WEAPON);
            Coord3D targetNear=*burton->getPosition(),targetFar=targetNear; targetNear.x+=190;targetFar.x+=400;
            const bool rangeOK=burton->getContainedBy()==building && rifle &&
                rifle->getName().compareNoCase("ColonelBurtonSniperRifleWeapon")==0 &&
                rifle->getAttackRange(burton)>=200.0f &&
                rifle->isWithinAttackRange(burton,&targetNear) && !rifle->isWithinAttackRange(burton,&targetFar);
            checkpointTrace(rangeOK?"SALVAGE_BURTON_GARRISON_RANGE_PASS":"SALVAGE_GARRISON_FAIL burton_range");
            if(rangeOK && troop)
            {
                Object *target=TheThingFactory->newObject(TheThingFactory->findTemplate("AmericaInfantryRanger"),troop->getControllingPlayer()->getDefaultTeam());
                if(target)
                {
                    Coord3D pos=*burton->getPosition();pos.x+=205;pos.z=TheTerrainLogic->getGroundHeight(pos.x,pos.y);
                    target->setPosition(&pos);target->getAI()->aiIdle(CMD_FROM_SCRIPT);
                    const Real hp=target->getBodyModule()->getHealth();
                    rifle->loadAmmoNow(burton);
                    rifle->fireWeapon(burton,target);
                    const bool hit=target->isEffectivelyDead() || target->isDestroyed() || target->getBodyModule()->getHealth()<hp;
                    checkpointTrace(hit?"SALVAGE_BURTON_GARRISON_DAMAGE_PASS":"SALVAGE_GARRISON_FAIL no_damage");
                }
            }
        }
    }else if(frame==1040){
        if(building && building->getContain())building->getContain()->removeAllContained();
    }else if(frame==1060){
        if(burton)
        {
            Weapon *rifle=burton->getWeaponInWeaponSlot(PRIMARY_WEAPON);
            Coord3D targetNear=*burton->getPosition();targetNear.x+=190;
            checkpointTrace(!burton->isContained() && rifle && rifle->getAttackRange(burton)<200.0f &&
                !rifle->isWithinAttackRange(burton,&targetNear)?"SALVAGE_BURTON_EXIT_RANGE_PASS":"SALVAGE_GARRISON_FAIL burton_exit_range");
        }
        if(lotus && troop && tank){
            Coord3D pos=*tank->getPosition();pos.x+=15;lotus->setPosition(&pos);
            pos.x+=25;troop->setPosition(&pos);troop->getAI()->aiIdle(CMD_FROM_SCRIPT);
            tranqID=troop->getID();
            tranqHealth=troop->getBodyModule()->getHealth();
            tranqOwner=troop->getControllingPlayer();
            // Test only: isolate target from unrelated combat.
            troop->getBodyModule()->setIndestructible(TRUE);
            auto *power=lotus->findSpecialPowerModuleInterface(SPECIAL_BLACKLOTUS_CAPTURE_BUILDING);
            if(power && TheActionManager->canCaptureBuilding(lotus,troop,CMD_FROM_SCRIPT) &&
               !TheActionManager->canCaptureBuilding(lotus,troop,CMD_FROM_AI))
                lotus->doSpecialPowerAtObject(power->getSpecialPowerTemplate(),troop,0);
            else checkpointTrace("SALVAGE_LOTUS_TRANQ_FAIL target");
            for(Int rank=1;rank<=TheRankInfoStore->getRankLevelCount();++rank){
                char line[120];snprintf(line,sizeof(line),"SALVAGE_XP_RANK rank=%d threshold=%d",rank,TheRankInfoStore->getRankInfo(rank)->m_skillPointsNeeded);checkpointTrace(line);
            }
        }
    }else if(frame==1100){
        Object *target=TheGameLogic->findObjectByID(tranqID);
        auto *power=lotus?lotus->findSpecialPowerModuleInterface(SPECIAL_BLACKLOTUS_CAPTURE_BUILDING):nullptr;
        extern bool operationSalvageCanRecruit(const Object *,const Object *);
        const bool hit=target && target->getControllingPlayer()==ThePlayerList->getNeutralPlayer() &&
            target->getBodyModule()->getHealth()==tranqHealth && target->isDisabledByType(DISABLED_EMP) &&
            power && !power->isReady() && !TheActionManager->canCaptureBuilding(lotus,target,CMD_FROM_SCRIPT) &&
            operationSalvageCanRecruit(lotus,target) &&
            (!target->getDrawable() || target->getDrawable()->getModelConditionFlags().test(MODELCONDITION_DYING));
        checkpointTrace(hit?"SALVAGE_LOTUS_TRANQ_HIT_PASS":"SALVAGE_LOTUS_TRANQ_FAIL hit_or_cooldown");
        if(hit){
            Coord3D pos=*target->getPosition();pos.x+=10;lotus->setPosition(&pos);
            lotus->getAI()->aiEnter(target,CMD_FROM_PLAYER);
        }
    }else if(frame==1145){
        Object *target=TheGameLogic->findObjectByID(tranqID);
        checkpointTrace(target && target->getControllingPlayer()==ThePlayerList->getNeutralPlayer() &&
            target->getDisabledUntil(DISABLED_PARALYZED)>frame?
            "SALVAGE_LOTUS_RECRUIT_PROGRESS_PASS":"SALVAGE_LOTUS_TRANQ_FAIL recruit_progress");
    }else if(frame==1210){
        Object *target=TheGameLogic->findObjectByID(tranqID);
        checkpointTrace(target && lotus && target->getControllingPlayer()==lotus->getControllingPlayer() &&
            !target->isDisabledByType(DISABLED_EMP) && target->getBodyModule()->getHealth()==tranqHealth?
            "SALVAGE_LOTUS_RECRUIT_PASS":"SALVAGE_LOTUS_TRANQ_FAIL recruit_complete");
        if(target)target->getBodyModule()->setIndestructible(FALSE);
    }else if(frame==1240){
        if(lotus && troop && tank){
            Coord3D pos=*tank->getPosition();pos.x+=15;lotus->setPosition(&pos);
            pos.x+=25;troop->setPosition(&pos);troop->getAI()->aiIdle(CMD_FROM_SCRIPT);
            tranqID=troop->getID();tranqOwner=troop->getControllingPlayer();
            troop->getBodyModule()->setIndestructible(TRUE);
            auto *power=lotus->findSpecialPowerModuleInterface(SPECIAL_BLACKLOTUS_CAPTURE_BUILDING);
            if(power && TheActionManager->canCaptureBuilding(lotus,troop,CMD_FROM_SCRIPT))
                lotus->doSpecialPowerAtObject(power->getSpecialPowerTemplate(),troop,0);
            else checkpointTrace("SALVAGE_LOTUS_TRANQ_FAIL second_target");
        }
    }else if(frame==1280){
        Object *target=TheGameLogic->findObjectByID(tranqID);
        checkpointTrace(target && target->getControllingPlayer()==ThePlayerList->getNeutralPlayer() && target->isDisabledByType(DISABLED_EMP)?
            "SALVAGE_LOTUS_TRANQ_SECOND_PASS":"SALVAGE_LOTUS_TRANQ_FAIL second_hit");
    }else if(frame==1730){
        Object *target=TheGameLogic->findObjectByID(tranqID);
        auto *power=lotus?lotus->findSpecialPowerModuleInterface(SPECIAL_BLACKLOTUS_CAPTURE_BUILDING):nullptr;
        if(target){char line[240];snprintf(line,sizeof(line),"SALVAGE_TRANQ_RECOVERY_DETAIL owner=%d original=%d emp=%d marker=%d expiry=%u power=%d", target->getControllingPlayer()->getPlayerIndex(),tranqOwner->getPlayerIndex(),target->isDisabledByType(DISABLED_EMP),target->isDisabledByType(DISABLED_SCRIPT_DISABLED),target->getDisabledUntil(DISABLED_EMP),power && power->isReady());checkpointTrace(line);}
        checkpointTrace(target && target->getControllingPlayer()==tranqOwner &&
            !target->isDisabledByType(DISABLED_EMP) && !target->isDisabledByType(DISABLED_SCRIPT_DISABLED) && power && power->isReady()?
            "SALVAGE_LOTUS_TRANQ_PASS":"SALVAGE_LOTUS_TRANQ_FAIL recovery");
        if(target)target->getBodyModule()->setIndestructible(FALSE);
    }else if(frame==1760){
        for(int i=0;i<count;++i){
            DamageInfo dmg;dmg.in.m_damageType=DAMAGE_UNRESISTABLE;dmg.in.m_deathType=DEATH_NORMAL;
            dmg.in.m_sourceID=INVALID_ID;dmg.in.m_amount=1000000.0f;dmg.in.m_kill=TRUE;
            heroes[i]->attemptDamage(&dmg);
        }
        bool pass=true;for(int i=0;i<count;++i)pass=pass && heroes[i]->isDisabledByType(DISABLED_SCRIPT_DISABLED);
        checkpointTrace(pass?"SALVAGE_TEAM_DOWNED_PASS":"SALVAGE_TEAM_DOWNED_FAIL");
    }
}

static void privateSalvageBaseTrace()
{
    // Isolated QA profiles only. Report building progress without changing the simulation.
    if (!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) ||
        !operationSalvageOpeningEnabled() || !TheGameLogic->getFrame() ||
        TheGameLogic->getFrame()%300 != 0)
        return;
    int dozer=0, power=0, supply=0, barracks=0, factory=0, chinook=0, rangers=0, tanks=0, building=0;
    unsigned cash=0;
    int heroes=0, salvage=0, scouts=0, guards=0, snipers=0, escorts=0, convoy=0, convoyMoving=0, forward=0, neutralBuildings=0;
    int burton=0, lotus=0, kell=0;
    for (Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
    {
        Player *owner=o->getControllingPlayer();
        if (!o->isEffectivelyDead() && !o->isDestroyed()) {
            if (o->isKindOf(KINDOF_HERO) && operationSalvageParticipant(owner)) {
                ++heroes;
                if(o->getName().startsWithNoCase("salvage_hero_burton"))++burton;
                if(o->getName().startsWithNoCase("salvage_hero_lotus"))++lotus;
                if(o->getName().startsWithNoCase("salvage_hero_kell"))++kell;
            }
            if(o->getName().startsWithNoCase("salvage_guard_sniper_"))++snipers;
            if(o->getName().startsWithNoCase("salvage_escort_dozer_"))++escorts;
            if(o->getName().startsWithNoCase("salvage_scout_dozer_")){++convoy;if(o->getAI() && o->getAI()->isMoving())++convoyMoving;}
            if(o->getName().startsWithNoCase("salvage_enemy_forward_") && !o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))++forward;
            if(owner==ThePlayerList->getNeutralPlayer() && o->isKindOf(KINDOF_CAPTURABLE) && o->isKindOf(KINDOF_STRUCTURE))++neutralBuildings;
            if (o->getName().startsWithNoCase("salvage_capture_")) ++salvage;
            if (o->getName().startsWithNoCase("salvage_scout_")) ++scouts;
            if (o->getName().startsWithNoCase("salvage_guard_")) ++guards;
        }
        if(!owner || owner->getPlayerType()!=PLAYER_COMPUTER || !owner->isPlayableSide() || o->isEffectivelyDead() || o->isDestroyed()) continue;
        cash=owner->getMoney()->countMoney();
        const AsciiString &n=o->getTemplate()->getName();
        if(n.compareNoCase("AmericaVehicleDozer")==0) ++dozer;
        if(n.compareNoCase("AmericaVehicleChinook")==0) ++chinook;
        if(n.compareNoCase("AmericaInfantryRanger")==0) ++rangers;
        if(n.compareNoCase("AmericaTankCrusader")==0) ++tanks;
        if(o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION)) { ++building;continue; }
        if(n.compareNoCase("AmericaPowerPlant")==0) ++power;
        if(n.compareNoCase("AmericaSupplyCenter")==0) ++supply;
        if(n.compareNoCase("AmericaBarracks")==0) ++barracks;
        if(n.compareNoCase("AmericaWarFactory")==0) ++factory;
        // Extended construction/production QA only. Diagnose native prerequisites
        // without forcing units or changing the production decision.
        if (GetEnvironmentVariableA("GENERALS_SALVAGE_BASE_QA",nullptr,0))
        {
            const char *unit = n.compareNoCase("AmericaBarracks")==0 ? "AmericaInfantryRanger" :
                n.compareNoCase("AmericaWarFactory")==0 ? "AmericaTankCrusader" :
                n.compareNoCase("AmericaSupplyCenter")==0 ? "AmericaVehicleChinook" : nullptr;
            if (unit)
            {
                const ThingTemplate *plan=TheThingFactory->findTemplate(AsciiString(unit));
                ProductionUpdateInterface *production=o->getProductionUpdateInterface();
                char detail[320];
                snprintf(detail,sizeof(detail),"SALVAGE_PRODUCTION frame=%u factory=%s unit=%s disabled=%d queue=%d make=%d playerCanBuild=%d",
                    TheGameLogic->getFrame(),n.str(),unit,o->isDisabled(),
                    production ? (int)production->getProductionCount() : -1,
                    plan ? (int)TheBuildAssistant->canMakeUnit(o,plan) : -1,
                    plan ? (int)owner->canBuild(plan) : -1);
                checkpointTrace(detail);
            }
        }
    }
    char line[320];
    snprintf(line,sizeof(line),"SALVAGE_USA05 frame=%u burton=%d lotus=%d kell=%d convoy=%d convoyMoving=%d escorts=%d snipers=%d forward=%d neutralBuildings=%d",
        TheGameLogic->getFrame(),burton,lotus,kell,convoy,convoyMoving,escorts,snipers,forward,neutralBuildings);
    checkpointTrace(line);
    snprintf(line,sizeof(line),"SALVAGE_BASE frame=%u cash=%u dozer=%d power=%d supply=%d barracks=%d factory=%d chinook=%d rangers=%d tanks=%d constructing=%d heroes=%d salvage=%d scouts=%d guards=%d",
        TheGameLogic->getFrame(),cash,dozer,power,supply,barracks,factory,chinook,rangers,tanks,building,heroes,salvage,scouts,guards);
    checkpointTrace(line);
}

static void privateSalvageEconomyProof()
{
    if(!privateSalvageFixtureEnabled()) return;
    static bool done=false;
    if(done || TheGameLogic->getFrame()<60) return;
    done=true;
    Player *players[3]={};
    for(int i=0;i<3;++i)players[i]=ThePlayerList->getPlayerFromSlotIndex(i);
    auto report=[](const char *phase,bool ok,UnsignedInt cash){
        char line[160];
        snprintf(line,sizeof(line),"SALVAGE_ECONOMY_%s_%s cash=%u",phase,ok?"PASS":"FAIL",cash);
        checkpointTrace(line);
    };
    if(!players[0]||!players[1]||!players[2]){report("ROSTER",false,0);return;}
    Money *wallet=players[0]->getMoney();
    auto agreed=[&](UnsignedInt cash){return players[0]->getMoney()==wallet &&
        players[1]->getMoney()==wallet && players[2]->getMoney()==wallet &&
        wallet->countMoney()==cash;};
    report("ZERO",agreed(0),wallet->countMoney());
    wallet->deposit(5000,FALSE,FALSE);
    report("PASSIVE_BLOCK",agreed(0),wallet->countMoney());
    Object *killer=nullptr,*victim=nullptr,*friendly=nullptr;
    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
    {
        if(o->isEffectivelyDead()||o->isDestroyed()||o->isContained())continue;
        if(o->getControllingPlayer()==players[0] && o->isKindOf(KINDOF_HERO))killer=o;
        if(!killer && o->getControllingPlayer()==players[0] && operationSalvageIsSharedUnit(o))killer=o;
        if(o->getControllingPlayer()==players[1] && (o->isKindOf(KINDOF_HERO)||operationSalvageIsSharedUnit(o)))friendly=o;
        const Player *owner=o->getControllingPlayer();
        if(o->getName().compareNoCase("salvage_test_enemy")==0)
        {
            char line[200];
            snprintf(line,sizeof(line),"SALVAGE_ECONOMY_DIAG target=%s slot=%d rel=%d cost=%d owner=%d active=%d",
                o->getTemplate()->getName().str(),owner?ThePlayerList->getSlotIndex(owner->getPlayerIndex()):-1,
                (int)players[0]->getRelationship(o->getTeam()),o->getTemplate()->calcCostToBuild(owner),
                owner?owner->getPlayerIndex():-1,owner&&owner->isPlayerActive());
            checkpointTrace(line);
            victim=o;
        }
    }
    if(!killer||!victim||!friendly)
    {
        char line[200];snprintf(line,sizeof(line),"SALVAGE_ECONOMY_DIAG killer=%d victim=%d friendly=%d rate=%.2f",
            killer!=nullptr,victim!=nullptr,friendly!=nullptr,(double)players[0]->getCashBounty());
        checkpointTrace(line);
        report("KILL_TARGET",false,wallet->countMoney());return;
    }
    players[0]->doBountyForKill(killer,friendly);
    report("FRIENDLY_BLOCK",agreed(0),wallet->countMoney());
    // Only a confirmed hostile, live target can exercise the real kill path.
    if(players[0]->getRelationship(victim->getTeam())!=ENEMIES)
    {
        Player *enemy=ThePlayerList->getPlayerFromSlotIndex(3);
        char line[160];snprintf(line,sizeof(line),"SALVAGE_ECONOMY_ENEMY slot3=%d active=%d playable=%d rel=%d",
            enemy?enemy->getPlayerIndex():-1,enemy&&enemy->isPlayerActive(),enemy&&enemy->isPlayableSide(),
            enemy?(int)players[0]->getRelationship(enemy->getDefaultTeam()):-1);
        checkpointTrace(line);
        report("HOSTILITY",false,wallet->countMoney());return;
    }
    Player *enemy=victim->getControllingPlayer();
    const Coord3D position=*victim->getPosition();
    DamageInfo damage;
    damage.in.m_damageType=DAMAGE_UNRESISTABLE;
    damage.in.m_deathType=DEATH_NORMAL;
    damage.in.m_sourceID=killer->getID();
    damage.in.m_amount=1000000.0f;
    damage.in.m_kill=TRUE;
    victim->attemptDamage(&damage);
    report("INFANTRY_NO_BOUNTY",victim->isKindOf(KINDOF_INFANTRY) &&
        victim->isEffectivelyDead() && agreed(0),wallet->countMoney());
    const ThingTemplate *vehicleTemplate=TheThingFactory->findTemplate("AmericaVehicleHumvee");
    Object *vehicle=vehicleTemplate?TheThingFactory->newObject(vehicleTemplate,enemy->getDefaultTeam()):nullptr;
    if(!vehicle){report("KILL_TARGET",false,wallet->countMoney());return;}
    vehicle->setPosition(&position);
    const UnsignedInt price=vehicleTemplate->calcCostToBuild(enemy);
    const UnsignedInt expected=(price*75+99)/100;
    vehicle->attemptDamage(&damage);
    report("KILL",vehicle->isEffectivelyDead() && expected>0 && agreed(expected),wallet->countMoney());
    const UnsignedInt cost=expected/2;
    const UnsignedInt spent=players[1]->getMoney()->withdraw(cost,FALSE);
    report("SPEND",spent==cost && agreed(expected-cost),wallet->countMoney());
    players[2]->getMoney()->deposit(cost,FALSE,FALSE,TRUE);
    report("REFUND",agreed(expected),wallet->countMoney());
}

static void privateSalvageOpeningProof()
{
    if(!privateSalvageFixtureEnabled() || !operationSalvageOpeningEnabled())return;
    static int step=0;
    static ObjectID builderID=INVALID_ID;
    static UnsignedInt captureDeadline=0, captureStart=0;
    const unsigned frame=TheGameLogic->getFrame();
    const Player *local=ThePlayerList->getLocalPlayer();
    if(!local)return;
    const int localSlot=ThePlayerList->getSlotIndex(local->getPlayerIndex());
    if(step==0 && frame>=25)
    {
        static const char *const names[]={"AmericaInfantryColonelBurton","ChinaInfantryBlackLotus","Demo_GLAInfantryJarmenKell"};
        int count[3]={}, heroes[3]={};
        Object *personalHero[3]={};
        Object *hostHero=nullptr,*builder=nullptr;
        for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
        {
            if(o->isEffectivelyDead())continue;
            const auto owner=o->getControllingPlayer();
            if(owner && operationSalvageParticipant(owner))
            {
                const int slot=ThePlayerList->getSlotIndex(owner->getPlayerIndex());
                if(o->isKindOf(KINDOF_STRUCTURE)||o->isKindOf(KINDOF_INFANTRY)||o->isKindOf(KINDOF_VEHICLE)||o->isKindOf(KINDOF_DOZER))++count[slot];
                if(o->isKindOf(KINDOF_HERO) && o->getTemplate()->getName().compareNoCase(names[slot])==0)
                {++heroes[slot];personalHero[slot]=o;if(slot==0)hostHero=o;}
            }
            if(o->getName().compareNoCase(GetEnvironmentVariableA("GENERALS_SALVAGE_MAP_TEST", nullptr, 0) ? "salvage_capture_west_dozer" : "salvage_capture_proof")==0)builder=o;
        }
        bool valid=hostHero && builder && builder->getControllingPlayer()==ThePlayerList->getNeutralPlayer();
        for(int i=0;i<3;++i)valid=valid && count[i]==1 && heroes[i]==1;
        char line[180];
        snprintf(line,sizeof(line),"SALVAGE_OPENING_HEROES_%s counts=%d,%d,%d heroes=%d,%d,%d",
            valid?"PASS":"FAIL",count[0],count[1],count[2],heroes[0],heroes[1],heroes[2]);
        checkpointTrace(line);
        if(!valid){step=4;return;}
        bool exclusive=true;
        for(int owner=0;owner<3;++owner)
            for(int contender=0;contender<3;++contender)
            {
                const Player *p=ThePlayerList->getPlayerFromSlotIndex(contender);
                exclusive=exclusive && !operationSalvageIsSharedUnit(personalHero[owner]) &&
                    operationSalvageCanSelect(personalHero[owner],p)==(owner==contender) &&
                    operationSalvageCanIssue(personalHero[owner],p)==(owner==contender);
            }
        checkpointTrace(exclusive?"SALVAGE_OPENING_PERSONAL_HEROES_PASS":"SALVAGE_OPENING_PERSONAL_HEROES_FAIL");
        if(localSlot==1 || localSlot==2)
        {
            auto *m=TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
            m->appendBooleanArgument(TRUE);m->appendObjectIDArgument(hostHero->getID());
        }
        builderID=builder->getID();
        if(localSlot==0)
        {
            auto *m=TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
            m->appendBooleanArgument(TRUE);m->appendObjectIDArgument(hostHero->getID());
            auto *move=TheMessageStream->appendMessage(GameMessage::MSG_DO_MOVETO);
            move->appendLocationArgument(*builder->getPosition());
        }
        step=1;
    }
    else if(step==1 && frame>=140)
    {
        Object *builder=TheGameLogic->findObjectByID(builderID);
        bool untouched=builder && builder->getControllingPlayer()==ThePlayerList->getNeutralPlayer() &&
            !builder->getDisabledUntil(DISABLED_SCRIPT_DISABLED);
        checkpointTrace(untouched?"SALVAGE_OPENING_NO_AUTO_CAPTURE_PASS":"SALVAGE_OPENING_NO_AUTO_CAPTURE_FAIL");
        if(localSlot==0 && builder)
        {
            auto *enter=TheMessageStream->appendMessage(GameMessage::MSG_ENTER);
            enter->appendObjectIDArgument(INVALID_ID);
            enter->appendObjectIDArgument(builderID);
        }
        step=2;
    }
    else if(step==2 && frame>=141)
    {
        Object *builder=TheGameLogic->findObjectByID(builderID);
        if(builder && builder->getControllingPlayer()==ThePlayerList->getNeutralPlayer())
        {
            const UnsignedInt deadline=builder->getDisabledUntil(DISABLED_SCRIPT_DISABLED);
            if(deadline && deadline!=captureDeadline){captureDeadline=deadline;captureStart=frame;}
            if(frame<950)return;
        }
        bool countdown=captureDeadline && frame >= captureDeadline-1 && captureDeadline-1-captureStart >= 20*LOGICFRAMES_PER_SECOND-1;
        char timerTrace[128];snprintf(timerTrace,sizeof(timerTrace),"SALVAGE_OPENING_COUNTDOWN_%s elapsed=%u start=%u deadline=%u",countdown?"PASS":"FAIL",frame-captureStart,captureStart,captureDeadline);checkpointTrace(timerTrace);
        bool blocked=true;
        for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject())
            if(o->isKindOf(KINDOF_HERO) && operationSalvageParticipant(o->getControllingPlayer()))
                for(int i=0;i<3;++i)
                {
                    const Player *p=ThePlayerList->getPlayerFromSlotIndex(i);
                    if(p!=o->getControllingPlayer() && p->operationSalvageHasSelected(o))blocked=false;
                }
        checkpointTrace(blocked?"SALVAGE_OPENING_FOREIGN_SELECTION_PASS":"SALVAGE_OPENING_FOREIGN_SELECTION_FAIL");
        bool captured=builder && builder->getControllingPlayer()==ThePlayerList->getPlayerFromSlotIndex(0)
            && operationSalvageIsSharedUnit(builder);
        checkpointTrace(captured?"SALVAGE_OPENING_CAPTURE_PASS":"SALVAGE_OPENING_CAPTURE_FAIL");
        if(captured && localSlot==1)
        {
            auto *m=TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
            m->appendBooleanArgument(TRUE);m->appendObjectIDArgument(builderID);
        }
        step=3;
    }
    else if(step==3 && frame>=1025)
    {
        Object *builder=TheGameLogic->findObjectByID(builderID);
        bool shared=builder && operationSalvageReservation(builder)==ThePlayerList->getPlayerFromSlotIndex(1);
        checkpointTrace(shared?"SALVAGE_OPENING_SHARED_PASS":"SALVAGE_OPENING_SHARED_FAIL");
        step=4;
    }
}

static void privateSalvageProof()
{
    if (!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA", nullptr, 0) ||
        !GetEnvironmentVariableA("GENERALS_SALVAGE_TEST", nullptr, 0) ||
        !operationSalvageActive() || !TheNetwork || !ThePlayerList || operationSalvageOpeningEnabled())
        return;
    static int step = 0;
    static ObjectID unitID = INVALID_ID;
    static Coord3D origin = {};
    const unsigned frame = TheGameLogic->getFrame();
    const auto local = ThePlayerList->getLocalPlayer();
    if (!local) return;
    const int slot = ThePlayerList->getSlotIndex(local->getPlayerIndex());
    auto select = [](ObjectID id){
        GameMessage *m = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
        m->appendBooleanArgument(TRUE);
        m->appendObjectIDArgument(id);
    };
    auto verify = [&](const char *phase, int expected) {
        Object *unit = TheGameLogic->findObjectByID(unitID);
        const Player *controller = unit ? operationSalvageReservation(unit) : nullptr;
        const int actual = controller ? ThePlayerList->getSlotIndex(controller->getPlayerIndex()) : -1;
        char trace[160];
        snprintf(trace, sizeof(trace), "SALVAGE_%s_%s frame=%u unit=%u controller=%d expected=%d",
            phase, actual == expected && unit ? "PASS" : "FAIL", frame, (unsigned)unitID, actual, expected);
        checkpointTrace(trace);
        if (unit)
        {
            const Player *owner=unit->getControllingPlayer();
            for(Int i=0;i<ThePlayerList->getPlayerCount();++i)
            {
                const Player *p=ThePlayerList->getNthPlayer(i);
                if(!p || p->getPlayerType()!=PLAYER_HUMAN)continue;
                snprintf(trace,sizeof(trace),"SALVAGE_DIAG slot=%d active=%d rel=%d reverse=%d canSelect=%d selected=%d",
                    ThePlayerList->getSlotIndex(p->getPlayerIndex()),p->isPlayerActive(),
                    (int)p->getRelationship(owner->getDefaultTeam()),(int)owner->getRelationship(p->getDefaultTeam()),
                    operationSalvageCanSelect(unit,p),p->operationSalvageHasSelected(unit));
                checkpointTrace(trace);
            }
        }
    };
    if (step == 0 && frame >= 45)
    {
        for (Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject())
        {
            const Player *owner = obj->getControllingPlayer();
            if (owner && ThePlayerList->getSlotIndex(owner->getPlayerIndex()) == 0 &&
                operationSalvageIsSharedUnit(obj) && !operationSalvageReservation(obj))
            {
                unitID = obj->getID(); break;
            }
        }
        if (unitID == INVALID_ID) { checkpointTrace("SALVAGE_NO_UNIT_FAIL"); step = 8; return; }
        if (slot == 1) select(unitID);
        step=1;
    }
    else if (step == 1 && frame >= 110)
    {
        verify("CLAIM",1);
        Object *unit=TheGameLogic->findObjectByID(unitID);
        if(unit)
        {
            origin=*unit->getPosition();
            if(slot==1)
            {
                Coord3D destination=origin; destination.x+=45.0f;
                GameMessage *move=TheMessageStream->appendMessage(GameMessage::MSG_DO_MOVETO);
                move->appendLocationArgument(destination);
            }
        }
        if(slot==2)select(unitID);
        step=2;
    }
    else if (step == 2 && frame >= 175)
    {
        verify("CONTEST",1);
        Object *unit=TheGameLogic->findObjectByID(unitID);
        const Real dx=unit?unit->getPosition()->x-origin.x:0.0f;
        const Real dy=unit?unit->getPosition()->y-origin.y:0.0f;
        char trace[160];
        snprintf(trace,sizeof(trace),"SALVAGE_MOVE_%s frame=%u dx=%.2f dy=%.2f",unit && dx*dx+dy*dy>1.0f?"PASS":"FAIL",frame,(double)dx,(double)dy);
        checkpointTrace(trace);
        if(slot==0)select(unitID);step=3;
    }
    else if (step == 3 && frame >= 240) {
        verify("OWNER_BLOCKED",1);
        if(slot==1)TheMessageStream->appendMessage(GameMessage::MSG_DESTROY_SELECTED_GROUP);
        step=4;
    }
    else if (step == 4 && frame >= 305) { verify("RELEASE",-1); if(slot==2)select(unitID);step=5; }
    else if (step == 5 && frame >= 370) { verify("RECLAIM",2);step=6; }
}
static void privateIntegratedRejoinMove(){
    if(!privateRejoinReleaseFrame || !privateRejoinWasReplacement ||
        !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_REJOIN_MOVE",nullptr,0))return;
    static bool sent=false,verified=false;
    static ObjectID unitID=INVALID_ID;
    static Coord3D origin={};
    static unsigned movementReleaseFrame=0;
    if(movementReleaseFrame!=privateRejoinReleaseFrame){
        movementReleaseFrame=privateRejoinReleaseFrame;sent=false;verified=false;unitID=INVALID_ID;
    }
    unsigned frame=TheGameLogic->getFrame();
    if(frame<privateRejoinReleaseFrame+40 || verified)return;
    if(!sent){
        sent=true;
        auto player=ThePlayerList->getLocalPlayer();
        Object *unit=nullptr;
        if(player && ThePlayerList->getSlotIndex(player->getPlayerIndex())==(int)privateReconnectBootstrap.slot){
            for(Object *obj=TheGameLogic->getFirstObject();obj;obj=obj->getNextObject()){
                if(obj->getControllingPlayer()==player && obj->getAIUpdateInterface() && !obj->isEffectivelyDead() &&
                    (obj->isKindOf(KINDOF_VEHICLE)||obj->isKindOf(KINDOF_INFANTRY))){unit=obj;break;}
            }
        }
        if(!unit){checkpointTrace("REJOIN_MOVE_FAILED no local controllable unit");TheGameEngine->setQuitting(TRUE);return;}
        unitID=unit->getID();origin=*unit->getPosition();Coord3D destination=origin;destination.x+=45.0f;
        GameMessage *select=TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
        select->appendBooleanArgument(TRUE);select->appendObjectIDArgument(unitID);
        GameMessage *move=TheMessageStream->appendMessage(GameMessage::MSG_DO_MOVETO);move->appendLocationArgument(destination);
        char audit[160];snprintf(audit,sizeof(audit),"REJOIN_MOVE_SENT frame=%u unit=%u player=%d",frame,(unsigned)unitID,move->getPlayerIndex());checkpointTrace(audit);
    }else if(frame>=privateRejoinReleaseFrame+180){
        verified=true;Object *unit=nullptr;
        for(Object *obj=TheGameLogic->getFirstObject();obj;obj=obj->getNextObject())if(obj->getID()==unitID){unit=obj;break;}
        Real dx=unit?unit->getPosition()->x-origin.x:0.0f,dy=unit?unit->getPosition()->y-origin.y:0.0f;
        bool moved=unit && dx*dx+dy*dy>1.0f;
        char audit[160];snprintf(audit,sizeof(audit),"REJOIN_MOVE_%s frame=%u unit=%u dx=%.2f dy=%.2f",moved?"PASS":"FAILED",frame,(unsigned)unitID,dx,dy);checkpointTrace(audit);
        if(!moved)TheGameEngine->setQuitting(TRUE);
    }
}
static void privateIntegratedRejoinTrace(){
    if(!privateRejoinReleaseFrame)return;
    unsigned frame=TheGameLogic->getFrame();
    if(frame<privateRejoinReleaseFrame || frame>privateRejoinReleaseFrame+300 || frame==privateRejoinLastTrace)return;
    AsciiString path=privateRejoinLogPath("private-rejoin-continuation",privateRejoinGeneration);
    if(FILE *out=fopen(path.str(),privateRejoinLastTrace?"a":"w")){
        fprintf(out,"%u %08X %08X %u\n",frame,TheGameLogic->getCRC(CRC_RECALC),GetGameLogicRandomSeedCRC(),(unsigned)TheGameLogic->getObjectIDCounter());
        fclose(out);privateRejoinLastTrace=frame;
    }
}
// Automatic orchestration uses the signed epoch; manual scheduling is fixture-only.
static bool privateIntegratedRejoinProbe(){
    extern bool privateLanReconnectPreviewEnabled();
    const bool automatic=privateLanReconnectPreviewEnabled();
    if((!automatic && !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0)) ||
        !TheGameLogic->isInGame() || TheGameLogic->isInShellGame() || !TheNetwork || !TheLAN)return false;
    static bool attempted=false;
    if(!automatic && attempted)return false;
    unsigned state[6]={},digest[8]={},sidecar[8]={},missing=0,generation=1;char key[33]={};
    struct WipeKey{char *key;~WipeKey(){SecureZeroMemory(key,33);}} wipe{key};
    if(automatic){
        extern bool privateLanGetAutoRejoinEpoch(unsigned[6],unsigned[8],unsigned[8],char[33],unsigned &,unsigned &);
        if(!privateLanGetAutoRejoinEpoch(state,digest,sidecar,key,missing,generation))return false;
    }else{
        char control[32768]={};DWORD len=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_REJOIN_CONTROL",control,sizeof(control));
        if(!len || len>=sizeof(control) || GetEnvironmentVariableA("GENERALS_RESYNC_TEST_REJOIN_EPOCH_KEY",key,sizeof(key))!=32)return false;
        FILE *in=fopen(control,"r");if(!in)return false;
        char sha[65]={};
        int fields=fscanf(in,"%u %x %x %u %x %u %64s",&state[0],&state[1],&state[2],&state[3],&state[4],&state[5],sha);fclose(in);
        if(fields!=7 || strlen(sha)!=64)return false;
        for(int i=0;i<32;++i){
            char two[3]={sha[i*2],sha[i*2+1],0};char *end=nullptr;
            unsigned long value=strtoul(two,&end,16);if(*end || value>255)return false;
            reinterpret_cast<unsigned char*>(digest)[i]=(unsigned char)value;
        }
    }
    const unsigned frame=TheGameLogic->getFrame();if(frame<state[0])return false;
    if(!automatic)attempted=true;
    auto &job=privateReconnectBootstrap;
    const bool replacement=job.held;
    if(automatic && (TheNetwork->getLocalPlayerID()==missing)!=replacement){
        TheGameEngine->setQuitting(TRUE);return true;
    }
    // The fixture generates an independent, random epoch key; the previous
    // lobby key is neither persisted in tickets nor sent to the replacement.
    if(replacement)SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_TOKEN",key);
    PrivateLanRecoveryConfig cfg;bool config=privateLanConfig(cfg);
    if(config)memcpy(cfg.token,key,sizeof(cfg.token));
    const bool portMatches=config && generation>=1 && generation<=32 &&
        state[5]==(unsigned)cfg.port+2u+4u*(generation-1u) && state[5]<65535u;
    const bool matches=portMatches &&
        frame==state[0] && TheGameLogic->getCRC(CRC_RECALC)==state[1] &&
        GetGameLogicRandomSeedCRC()==state[2] && (unsigned)TheGameLogic->getObjectIDCounter()==state[3] &&
        privateRosterMask(cfg)==state[4] && !TheNetwork->sawCRCMismatch() &&
        (!replacement || (job.ready && job.newPort==state[5] && !memcmp(job.state,state,5*sizeof(unsigned)) && !memcmp(job.digest,digest,32)));
    if(portMatches)cfg.port=(unsigned short)(state[5]-2u); // fresh per-generation barrier port
    AsciiString path=privateRejoinLogPath("private-rejoin-release",generation);
    FILE *log=fopen(path.str(),"w");
    if(log){fprintf(log,"REJOIN_RELEASE_PREPARE slot=%d frame=%u replacement=%d state=%d automatic=%d generation=%u udp_port=%u\n",cfg.localSlot,frame,replacement,matches,automatic,generation,state[5]);fflush(log);}
    Transport *transport=nullptr;
    bool bound=matches;
    if(matches && !replacement){transport=new Transport;bound=transport && transport->init(cfg.localIP,(UnsignedShort)state[5]);}
    PrivateFreshResumeBarrier barrier(cfg,log,0x524a5231u);
    bool prepared=config && barrier.prepare(state,digest,sidecar,bound);
    bool ready=prepared && replacement && job.ready;
    if(prepared && !replacement){
        try{
            auto game=TheLAN->GetMyGame();
            for(int i=0;i<MAX_SLOTS;++i)if(cfg.peerIPs[i])game->getLANSlot(i)->setPort((UnsignedShort)state[5]);
            delete TheNetwork;TheNetwork=nullptr;
            TheNetwork=NetworkInterface::createNetwork();TheNetwork->init();
            TheNetwork->setLocalAddress(cfg.localIP,state[5]);
            TheNetwork->attachTransport(transport);transport=nullptr;
            TheNetwork->parseUserList(game);
            ready=TheNetwork->getLocalPlayerID()==(unsigned)cfg.localSlot && privateLanFreshResumeNetwork(frame) &&
                privateCheckRoster(state[4]) && TheGameLogic->getFrame()==frame &&
                TheGameLogic->getCRC(CRC_RECALC)==state[1] && GetGameLogicRandomSeedCRC()==state[2] &&
                (unsigned)TheGameLogic->getObjectIDCounter()==state[3];
        }catch(...){ready=false;}
    }
    delete transport;
    if(ready){
        unsigned stream=privateDiscardEpochCommands(TheMessageStream),commands=privateDiscardEpochCommands(TheCommandList);
        if(log){fprintf(log,"REJOIN_OLD_EPOCH_DISCARDED stream=%u commands=%u\n",stream,commands);fflush(log);}
    }
    if(ready && automatic){extern bool privateLanAutoRejoinPrepareNext();ready=privateLanAutoRejoinPrepareNext();}
    bool released=prepared && barrier.finish(ready);
    if(log){fprintf(log,"REJOIN_RELEASE_%s slot=%d frame=%u prepared=%d ready=%d released=%d replacement=%d\n",
        released?"PASS":"FAILED",cfg.localSlot,frame,prepared,ready,released,replacement);fclose(log);}
    if(!released){TheGameEngine->setQuitting(TRUE);return true;}
    SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_TOKEN",key);
    if(automatic){extern void privateLanAutoRejoinComplete();privateLanAutoRejoinComplete();}
    SecureZeroMemory(key,sizeof(key));
    privateResetPeriodicHistory();resetPrivateCRCSamples(frame);
    job.held=false;privateRejoinWasReplacement=replacement;privateRejoinGeneration=generation;privateRejoinReleaseFrame=frame;privateRejoinLastTrace=0;privateIntegratedRejoinTrace();
    return true;
}
static bool privateFreshResumeProbe()
{
    static bool restored=false,failed=false;
    static UnsignedInt first=0,last=0;
    const bool synthetic=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0) &&
        GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LAN",nullptr,0) &&
        GetEnvironmentVariableA("GENERALS_RESYNC_TEST_RESUME_FILE",nullptr,0);
    static unsigned generation=0;
    const unsigned active=privateLanResumeGeneration();
    const bool lobby=active!=0;
    if(active!=generation){generation=active;restored=false;failed=false;first=last=0;}
    if(failed || (!synthetic && !lobby) || !privateDiagnosticsMatch())return false;
    AsciiString resultPath=TheGlobalData->getPath_UserData();resultPath.concat("private-fresh-resume.txt");
    AsciiString framesPath=TheGlobalData->getPath_UserData();framesPath.concat("private-fresh-resume-frames.txt");
    if(!restored){
        if(TheGameLogic->getFrame()==0)return false;
        std::string checkpoint,metadata;
        UnsignedInt state[6]={},digest[8]={},sidecar[8]={};
        bool valid=TheGameLogic->getFrame()==1;
        if(lobby){
            valid=valid && privateLanGetResumeSelection(checkpoint,state,digest,sidecar);
        }else{
            char path[32768]={},sha[65]={},type[48]={};
            const DWORD len=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_RESUME_FILE",path,sizeof(path));
            valid=valid && len && len<sizeof(path);checkpoint=path;
            if(valid){
                FILE *meta=fopen((checkpoint+".txt").c_str(),"r");
                unsigned long long bytes=0;
                valid=meta && fscanf(meta,"type=%47s\nframe=%u\ncrc=%x\nrng=%x\nobject_counter=%u\nroster_mask=%x\nbytes=%llu\nsha256=%64s",
                    type,&state[0],&state[1],&state[2],&state[3],&state[4],&bytes,sha)==8 &&
                    !strcmp(type,"LOCAL_PEER_CHECKPOINT_ONLY") && bytes>0 && bytes<=RECOVERY_LIMIT;
                if(meta)fclose(meta);
                if(valid)state[5]=(UnsignedInt)bytes;
                if(valid)valid=privateHistoryDigest(AsciiString(checkpoint.c_str()),digest,RECOVERY_LIMIT) &&
                    privateHistoryDigest(AsciiString((checkpoint+".txt").c_str()),sidecar,2048);
                char computed[65]={};const unsigned char *hash=reinterpret_cast<const unsigned char*>(digest);
                for(int i=0;i<32;++i)snprintf(computed+i*2,3,"%02x",hash[i]);
                valid=valid && !strcmp(sha,computed);
            }
        }
        metadata=checkpoint+".txt";
        const UnsignedInt frame=state[0],crc=state[1],rng=state[2],counter=state[3],roster=state[4];
        PrivateResumeReadLock saveLock,metaLock;
        UnsignedInt actualDigest[8]={},actualMeta[8]={};
        WIN32_FILE_ATTRIBUTE_DATA attr={};
        PrivateLanRecoveryConfig cfg;
        const bool configOK=privateLanConfig(cfg);
        valid=valid && configOK && frame>1 && frame<0x7fffffffu-MAX_FRAMES_AHEAD && state[5]>0 &&
            state[5]<=RECOVERY_LIMIT && privateRosterMask(cfg)==roster &&
            saveLock.open(checkpoint.c_str()) && metaLock.open(metadata.c_str()) &&
            GetFileAttributesExA(checkpoint.c_str(),GetFileExInfoStandard,&attr) &&
            !attr.nFileSizeHigh && attr.nFileSizeLow==state[5] &&
            privateHistoryDigest(AsciiString(checkpoint.c_str()),actualDigest,RECOVERY_LIMIT) &&
            privateHistoryDigest(AsciiString(metadata.c_str()),actualMeta,2048) &&
            !memcmp(actualDigest,digest,32) && !memcmp(actualMeta,sidecar,32);
        FILE *out=fopen(resultPath.str(),"w");
        if(out){fprintf(out,"RESUME_PREFLIGHT verified=%d lobby=%d slot=%d\n",valid,lobby,cfg.localSlot);fflush(out);}
        PrivateFreshResumeBarrier barrier(cfg,out);
        const bool prepared=configOK && barrier.prepare(state,digest,sidecar,valid);
        SaveCode loaded=SC_ERROR;
        NetworkInterface *originalNetwork=TheNetwork;
        const UnsignedInt local=TheNetwork->getLocalPlayerID();
        if(prepared){
            char delay[16]={};
            if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_RESUME_DELAY_MS",delay,sizeof(delay))){
                const unsigned ms=(unsigned)atoi(delay);if(ms<=60000u)Sleep(ms);
            }
            if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_RESUME_FAIL_LOAD",nullptr,0)){
                struct LoadScope {
                    LoadScope(){SetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE","1");SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER","1");}
                    ~LoadScope(){SetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE",nullptr);SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER",nullptr);}
                } scope;
                try{
                    AvailableGameInfo info;info.filename=checkpoint.c_str();info.next=nullptr;info.prev=nullptr;
                    TheGameState->getSaveGameInfoFromFile(info.filename,&info.saveGameInfo);
                    loaded=TheGameState->loadGame(info);
                }catch(...){loaded=SC_ERROR;}
            }
        }
        const bool stateOK=loaded==SC_OK && originalNetwork==TheNetwork &&
            local==TheNetwork->getLocalPlayerID() && privateCheckRoster(roster) &&
            TheGameLogic->getFrame()==frame && TheGameLogic->getCRC(CRC_RECALC)==crc &&
            GetGameLogicRandomSeedCRC()==rng && (UnsignedInt)TheGameLogic->getObjectIDCounter()==counter;
        const bool networkOK=stateOK && privateLanFreshResumeNetwork(frame);
        const bool released=prepared && barrier.finish(networkOK);
        const bool resumed=released && privateLanRecoveryNetworkResume(-1);
        if(out){
            fprintf(out,"FRESH_RESUME_%s preflight=%d load=%d state=%d network=%d barrier=%d frame=%u crc=%08X rng=%08X counter=%u slot=%u\n",
                resumed?"PASS":"FAILED",valid,(int)loaded,stateOK,networkOK,released,TheGameLogic->getFrame(),
                TheGameLogic->getCRC(CRC_RECALC),GetGameLogicRandomSeedCRC(),
                (UnsignedInt)TheGameLogic->getObjectIDCounter(),local);
            fclose(out);
        }
        if(!resumed){failed=true;TheGameEngine->setQuitting(TRUE);return true;}
        restored=true;first=frame;last=0;resetPrivateCRCSamples(frame);
    }
    const UnsignedInt frame=TheGameLogic->getFrame();
    if((synthetic || privateGuiLiveTrial()) && frame>=first && frame<=first+300 && frame!=last){
        if(frame==first || frame==first+1)checkpointCRC(frame==first?"fresh-resume-first":"fresh-resume-next");
        if(FILE *out=fopen(framesPath.str(),"a")){
            fprintf(out,"%u %08X %08X %u\n",frame,TheGameLogic->getCRC(CRC_RECALC),
                GetGameLogicRandomSeedCRC(),(UnsignedInt)TheGameLogic->getObjectIDCounter());
            fclose(out);
        }
        last=frame;
    }
    return frame==first;
}
// Store the clean opening locally on every peer, then restart the complete
// match at a synchronized command boundary. Rebase to a fresh UDP epoch so
// datagrams and inputs from the old match cannot leak into the new opening.
static bool salvageRestartRequested=false;
static bool salvageRestartOpeningReady=false;
static bool salvageRestartOpeningTried=false;
static bool salvageRestartFixtureSent=false;
static UnsignedInt salvageRestartOpening[5]={};
static AsciiString salvageRestartPath;
static UnsignedInt salvageRestartGeneration=0;
void queueSalvageRestartAtBoundary(){salvageRestartRequested=true;}
bool canSalvageRestart()
{
    PrivateLanRecoveryConfig cfg;
    return operationSalvageOpeningEnabled() && salvageRestartOpeningReady &&
        !salvageRestartRequested && privateLanConfig(cfg,true) && cfg.localSlot==0 &&
        privateRosterMask(cfg)==salvageRestartOpening[4] && !TheNetwork->sawCRCMismatch();
}
extern void privateResetRecentCommands();
void privateResetSalvageScoreHistory()
{
    salvageRestartRequested=false;salvageRestartOpeningReady=false;salvageRestartOpeningTried=false;
    salvageRestartFixtureSent=false;salvageRestartGeneration=0;salvageRestartPath.clear();
    privateResetPeriodicHistory();resetPrivateCRCSamples(0);privateLastSuccessfulRecovery=0;privateResetRecentCommands();
}
static bool privateSalvageRestartTick()
{
    if(!TheGameLogic->isInGame() || TheGameLogic->isInShellGame() ||
       !TheGameLogic->isInLanGame() || !operationSalvageOpeningEnabled())
    {
        salvageRestartOpeningReady=false;salvageRestartOpeningTried=false;
        salvageRestartRequested=false;salvageRestartFixtureSent=false;salvageRestartGeneration=0;
        salvageRestartPath.clear();return false;
    }
    const UnsignedInt frame=TheGameLogic->getFrame();
    PrivateLanRecoveryConfig cfg;
    const bool configOK=privateLanConfig(cfg,true);
    if(!salvageRestartOpeningTried && frame==5 && configOK)
    {
        salvageRestartOpeningTried=true;
        AsciiString logPath=TheGlobalData->getPath_UserData();logPath.concat("salvage-restart-opening.txt");
        if(FILE *log=fopen(logPath.str(),"w"))
        {
            CreateDirectoryA(TheGameState->getSaveDirectory().str(),nullptr);
            const UnsignedInt crc=TheGameLogic->getCRC(CRC_RECALC),rng=GetGameLogicRandomSeedCRC(),
                counter=(UnsignedInt)TheGameLogic->getObjectIDCounter();
            std::vector<unsigned char> bytes;UnsignedInt header[7]={};
            SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER","1");
            try{
                salvageRestartOpeningReady=privateCreateSnapshot(log,"salvage-opening-restart.sav",frame,crc,rng,counter,
                    salvageRestartPath,bytes,header);
            }catch(...){salvageRestartOpeningReady=false;}
            SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER",nullptr);
            const UnsignedInt state[5]={frame,crc,rng,counter,privateRosterMask(cfg)};
            memcpy(salvageRestartOpening,state,sizeof(state));
            fprintf(log,"SALVAGE_RESTART_OPENING_%s slot=%d frame=%u crc=%08X rng=%08X counter=%u roster=%x\n",
                salvageRestartOpeningReady?"PASS":"FAIL",cfg.localSlot,frame,crc,rng,counter,state[4]);
            fclose(log);
        }
    }
    // Exercise the same actual network command as the menu in isolated QA.
    if(!salvageRestartFixtureSent && canSalvageRestart() &&
       GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0))
    {
        char when[16]={};
        if(GetEnvironmentVariableA("GENERALS_SALVAGE_RESTART_TEST_FRAME",when,sizeof(when)) && frame==(UnsignedInt)atoi(when))
        {salvageRestartFixtureSent=true;TheMessageStream->appendMessage(GameMessage::MSG_SALVAGE_RESTART);}
    }
    if(!salvageRestartRequested)return false;
    salvageRestartRequested=false;
    bool valid=configOK && salvageRestartOpeningReady &&
        privateRosterMask(cfg)==salvageRestartOpening[4] && !TheNetwork->sawCRCMismatch();
    if(!configOK)return false;
    const unsigned newPort=(unsigned)cfg.port+100u+2u*salvageRestartGeneration;
    valid=valid && newPort<65535u;
    UnsignedInt state[6]={};memcpy(state,salvageRestartOpening,sizeof(salvageRestartOpening));state[5]=newPort;
    const UnsignedInt digest[8]={},sidecar[8]={frame,salvageRestartGeneration};
    AsciiString logPath=TheGlobalData->getPath_UserData();logPath.concat("salvage-restart-result.txt");
    FILE *log=fopen(logPath.str(),"a");
    if(log){fprintf(log,"RESTART_PREPARE old_frame=%u slot=%d valid=%d port=%u\n",frame,cfg.localSlot,valid,newPort);fflush(log);}
    if(TheInGameUI)TheInGameUI->message(UnicodeString(L"Restarting Operation Salvage - please wait..."));
    Transport *transport=valid?new Transport:nullptr;
    const bool bound=transport && transport->init(cfg.localIP,(UnsignedShort)newPort);
    PrivateFreshResumeBarrier barrier(cfg,log,0x53525652u);
    const bool prepared=cfg.humanCount==1?bound:barrier.prepare(state,digest,sidecar,bound);
    bool ready=false;
    if(prepared)
    {
        try{
            NetworkInterface *oldNetwork=TheNetwork;
            AvailableGameInfo info;info.filename=salvageRestartPath;info.next=nullptr;info.prev=nullptr;
            TheGameState->getSaveGameInfoFromFile(info.filename,&info.saveGameInfo);
            struct RestoreScope{
                RestoreScope(){SetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE","1");SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER","1");}
                ~RestoreScope(){SetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE",nullptr);SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER",nullptr);}
            }scope;
            const bool restored=TheGameState->loadGame(info)==SC_OK && TheNetwork==oldNetwork &&
                TheGameLogic->getFrame()==state[0] && TheGameLogic->getCRC(CRC_RECALC)==state[1] &&
                GetGameLogicRandomSeedCRC()==state[2] && (UnsignedInt)TheGameLogic->getObjectIDCounter()==state[3];
            if(restored)
            {
                auto game=TheLAN->GetMyGame();
                for(int i=0;i<MAX_SLOTS;++i)if(cfg.peerIPs[i])game->getLANSlot(i)->setPort((UnsignedShort)newPort);
                delete TheNetwork;TheNetwork=nullptr;
                TheNetwork=NetworkInterface::createNetwork();TheNetwork->init();
                TheNetwork->setLocalAddress(cfg.localIP,newPort);
                TheNetwork->attachTransport(transport);transport=nullptr;
                TheNetwork->parseUserList(game);
                ready=TheNetwork->getLocalPlayerID()==(UnsignedInt)cfg.localSlot && privateLanFreshResumeNetwork(state[0]);
            }
        }catch(...){ready=false;}
    }
    delete transport;
    if(ready){privateDiscardEpochCommands(TheMessageStream);privateDiscardEpochCommands(TheCommandList);}
    const bool released=prepared && (cfg.humanCount==1?ready:barrier.finish(ready));
    if(log){fprintf(log,"SALVAGE_RESTART_%s frame=%u slot=%d prepared=%d ready=%d released=%d\n",
        released?"PASS":"FAIL",TheGameLogic->getFrame(),cfg.localSlot,prepared,ready,released);fclose(log);}
    if(!released)
    {
        if(prepared){SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_FAILED","1");TheGameEngine->setQuitting(TRUE);return true;}
        if(TheInGameUI)TheInGameUI->message(UnicodeString(L"Restart unavailable: the players could not agree on the opening state."));
        return false;
    }
    ++salvageRestartGeneration;
    if(TheTacticalView && ThePlayerList)
        for(Object *hero=TheGameLogic->getFirstObject();hero;hero=hero->getNextObject())
            if(hero->isKindOf(KINDOF_HERO) && hero->getControllingPlayer()==ThePlayerList->getLocalPlayer())
            {TheTacticalView->lookAt(hero->getPosition());break;}
    privateResetPeriodicHistory();resetPrivateCRCSamples(state[0]);privateLastSuccessfulRecovery=0;privateResetRecentCommands();
    if(TheInGameUI)TheInGameUI->message(UnicodeString(L"Operation Salvage restarted."));
    return true;
}

// Isolated proof of a coordinated fresh UDP epoch without ending the game.
// All participants must be at the identical committed frame and state.
static bool privateLiveRebaseProbe(){
    if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) || !privateGuiLiveTrial() || !privateDiagnosticsMatch())return false;
    char when[16]={};if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LIVE_REBASE_FRAME",when,sizeof(when)))return false;
    static bool attempted=false;
    const unsigned frame=TheGameLogic->getFrame();
    if(attempted || !frame || frame!=(unsigned)atoi(when))return false;
    attempted=true;PrivateLanRecoveryConfig cfg;
    if(!privateLanConfig(cfg) || !cfg.host && cfg.localSlot<0 || cfg.port>65533u){TheGameEngine->setQuitting(TRUE);return true;}
    const unsigned newPort=cfg.port+2u;
    auto game=TheLAN->GetMyGame();const unsigned crc=TheGameLogic->getCRC(CRC_RECALC);
    const unsigned rng=GetGameLogicRandomSeedCRC(),counter=(unsigned)TheGameLogic->getObjectIDCounter(),roster=privateRosterMask(cfg);
    const unsigned state[6]={frame,crc,rng,counter,roster,newPort},digest[8]={},sidecar[8]={};
    AsciiString path=TheGlobalData->getPath_UserData();path.concat("private-live-rebase.txt");
    FILE *log=fopen(path.str(),"w");
    if(log){fprintf(log,"REBASE_PREPARE frame=%u port=%u crc=%08X rng=%08X counter=%u slot=%d\n",frame,newPort,crc,rng,counter,cfg.localSlot);fflush(log);}
    // Reserve the new, distinct UDP endpoint before touching old queues.
    // Network::init creates global disconnect UI; two live Network objects
    // cannot safely coexist, so stage only a Transport before PREPARE.
    Transport *transport=new Transport;
    bool bound=transport && transport->init(cfg.localIP,(UnsignedShort)newPort);
    PrivateFreshResumeBarrier barrier(cfg,log,0x524a4550u); // separate transcript magic
    const bool prepared=barrier.prepare(state,digest,sidecar,bound && game && !TheNetwork->sawCRCMismatch());
    bool localReady=false;
    if(prepared){
        try{
            // The authenticated barrier agreed on frame/state/roster/port.
            // Unexecuted old-run-ahead commands are intentionally discarded.
            for(int i=0;i<MAX_SLOTS;++i)if(cfg.peerIPs[i])game->getLANSlot(i)->setPort((UnsignedShort)newPort);
            delete TheNetwork;TheNetwork=nullptr;
            TheNetwork=NetworkInterface::createNetwork();TheNetwork->init();
            TheNetwork->setLocalAddress(cfg.localIP,newPort);
            TheNetwork->attachTransport(transport);transport=nullptr;
            TheNetwork->parseUserList(game);
            localReady=TheGameLogic->getFrame()==frame && TheGameLogic->getCRC(CRC_RECALC)==crc &&
                GetGameLogicRandomSeedCRC()==rng && (unsigned)TheGameLogic->getObjectIDCounter()==counter &&
                TheNetwork->getLocalPlayerID()==(unsigned)cfg.localSlot && privateLanFreshResumeNetwork(frame) &&
                privateCheckRoster(roster);
        }catch(...){localReady=false;}
    }
    delete transport;
    const bool released=prepared && barrier.finish(localReady);
    if(log){fprintf(log,"LIVE_REBASE_%s frame=%u port=%u prepared=%d ready=%d released=%d slot=%d\n",
        released?"PASS":"FAILED",frame,newPort,prepared,localReady,released,cfg.localSlot);fclose(log);}
    if(!released){TheGameEngine->setQuitting(TRUE);return true;}
    resetPrivateCRCSamples(frame);
    return false;
}
static void privateExportContinuationProbe()
{
    if((!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0) && !privateGuiLiveTrial()) || !privateDiagnosticsMatch())return;
    static UnsignedInt last=0;
    char target[16]={};DWORD len=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_EXPORT_FRAME",target,sizeof(target));if(!len)len=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTOSAVE_TRACE_FRAME",target,sizeof(target));
    if(!len || len>=sizeof(target))return;
    const UnsignedInt first=(UnsignedInt)atoi(target),frame=TheGameLogic->getFrame();
    if(!first || frame<first || frame>first+300 || frame==last)return;
    if(frame==first || frame==first+1)checkpointCRC(frame==first?"export-continuation-first":"export-continuation-next");
    AsciiString path=TheGlobalData->getPath_UserData();path.concat("private-export-continuation.txt");
    if(FILE *out=fopen(path.str(),"a")){
        fprintf(out,"%u %08X %08X %u\n",frame,TheGameLogic->getCRC(CRC_RECALC),
            GetGameLogicRandomSeedCRC(),(UnsignedInt)TheGameLogic->getObjectIDCounter());
        fclose(out);
    }
    last=frame;
}
static bool privateGuiLiveTrial();
static void runPrivateLanFaultProbe()
{
    const bool regression=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0)!=0;
    const bool keyTest=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_KEYFAULT",nullptr,0)!=0;
    if(regression && privateLastKickFrame && privateLastKickedSlot>0){
        static bool audited=false,postKickInjected=false;
        if(!audited && TheGameLogic->getFrame()>=privateLastKickFrame+150){
            audited=true;
            auto player=ThePlayerList->getPlayerFromSlotIndex(privateLastKickedSlot);
            char line[200];snprintf(line,sizeof(line),"NATIVE_KICK_AUDIT frame=%u slot=%d dead=%d connected=%d",
                 TheGameLogic->getFrame(),privateLastKickedSlot,player?player->isPlayerDead():0,
                 TheNetwork->isPlayerConnected(privateLastKickedSlot));checkpointTrace(line);
        }
        char postSlot[16]={};
        if(!postKickInjected && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_POST_KICK_FAULT",postSlot,sizeof(postSlot)) &&
           TheGameLogic->getFrame()>=privateLastKickFrame+350){
            PrivateLanRecoveryConfig cfg;
            if(privateLanConfig(cfg) && cfg.localSlot==atoi(postSlot)){
                postKickInjected=true;
                GameLogicRandomState damaged=GetGameLogicRandomState();
                damaged.seed[0]^=0x80000001u;RestoreGameLogicRandomState(damaged);
                char line[120];snprintf(line,sizeof(line),"NATIVE_POST_KICK_FAULT_INJECTED frame=%u",TheGameLogic->getFrame());checkpointTrace(line);
            }
        }
    }
    if(regression && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_REPEAT",nullptr,0) && privateLastSuccessfulRecovery){
        static bool repeated=false;
        char slotText[16]={};
        if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_SECOND_FAULT_SLOT",slotText,sizeof(slotText)))
            GetEnvironmentVariableA("GENERALS_RESYNC_TEST_FAULT_SLOT",slotText,sizeof(slotText));
        PrivateLanRecoveryConfig cfg;
        if(!repeated && privateLanConfig(cfg) && cfg.localSlot==atoi(slotText) &&
           TheGameLogic->getFrame()>=privateLastSuccessfulRecovery+30){
            repeated=true;
            const UnsignedInt prior=TheGameLogic->getCRC(CRC_RECALC);
            if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_FAULT_PLAYER",nullptr,0))
                ThePlayerList->getLocalPlayer()->addSciencePurchasePoints(1);
            else{
                GameLogicRandomState damaged=GetGameLogicRandomState();
                damaged.seed[0]^=0x80000001u;RestoreGameLogicRandomState(damaged);
            }
            char line[160];snprintf(line,sizeof(line),"NATIVE_REPEAT_FAULT_INJECTED frame=%u before=%08X after=%08X",TheGameLogic->getFrame(),prior,TheGameLogic->getCRC(CRC_RECALC));
            checkpointTrace(line);
        }
    }
    if(regression && !keyTest) return;
    char text[16]={};
    DWORD len=GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_FAULT_FRAME",text,sizeof(text));
    if(!privateFaultQueued && (!len || len>=sizeof(text))) return;
    PrivateLanRecoveryConfig cfg;
    if(!privateLanConfig(cfg) || (cfg.host && cfg.humanCount<3)) {privateFaultQueued=false;return;}
    char *end=nullptr; unsigned long target=strtoul(text,&end,10);
    if(!privateFaultQueued && (*end || !target || TheGameLogic->getFrame()<target)) return;
    privateFaultQueued=false;
    SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_FAULT_FRAME",nullptr);
    const UnsignedInt prior=TheGameLogic->getCRC(CRC_RECALC);
    GameLogicRandomState damaged=GetGameLogicRandomState();
    damaged.seed[0]^=0x80000001u;
    RestoreGameLogicRandomState(damaged);
    char line[160];
    snprintf(line,sizeof(line),"NATIVE_FAULT_INJECTED frame=%u before=%08X after=%08X source=F8",TheGameLogic->getFrame(),prior,TheGameLogic->getCRC(CRC_RECALC));
    if(regression || privateGuiLiveTrial()) checkpointTrace(line);
    if(TheInGameUI) TheInGameUI->message(UnicodeString(L"Experimental re-sync test mismatch injected."));
}


extern bool privateDumpRecentCommands(const char *path);
extern void privateResetRecentCommands();

// A local, uniquely named incident archive, independent of the rotating
// recovery snapshots. Never transmit the original divergent state.
static std::string privateCreateIncidentDirectory(FILE *log,const PrivateLanRecoveryConfig &cfg,UnsignedInt frame)
{
    std::string root=TheGlobalData->getPath_UserData().str();
    root+="MismatchReports";
    if(!CreateDirectoryA(root.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS)return {};
    DWORD attr=GetFileAttributesA(root.c_str());
    if(attr==INVALID_FILE_ATTRIBUTES || !(attr&FILE_ATTRIBUTE_DIRECTORY) || (attr&FILE_ATTRIBUTE_REPARSE_POINT))return {};
    ULARGE_INTEGER freeBytes={};
    if(!GetDiskFreeSpaceExA(root.c_str(),&freeBytes,nullptr,nullptr) || freeBytes.QuadPart<2ull*RECOVERY_LIMIT)return {};
    SYSTEMTIME utc={};GetSystemTime(&utc);
    for(unsigned n=0;n<16;++n){
        char leaf[128]={};
        snprintf(leaf,sizeof(leaf),"%04u%02u%02uT%02u%02u%02u%03uZ-frame%u-slot%d-pid%lu-%u",
            (unsigned)utc.wYear,(unsigned)utc.wMonth,(unsigned)utc.wDay,(unsigned)utc.wHour,(unsigned)utc.wMinute,
            (unsigned)utc.wSecond,(unsigned)utc.wMilliseconds,frame,cfg.localSlot+1,(unsigned long)GetCurrentProcessId(),n);
        std::string dir=root+"\\"+leaf;
        if(CreateDirectoryA(dir.c_str(),nullptr)){fprintf(log,"PRIVATE_LAN_ARCHIVE_DIR %s\n",leaf);return dir;}
        if(GetLastError()!=ERROR_ALREADY_EXISTS)break;
    }
    return {};
}
static std::string privateArchiveMismatch(FILE *log,const std::string &dir,const PrivateLanRecoveryConfig &cfg,
                                  UnsignedInt frame,UnsignedInt crc,UnsignedInt rng,UnsignedInt counter)
{
    if(dir.empty()){fprintf(log,"PRIVATE_LAN_ARCHIVE_FAILED reason=directory-or-disk-space\n");return {};}
    const std::string reportPath=dir+"\\state.txt";
    FILE *report=fopen(reportPath.c_str(),"wb");
    if(!report){fprintf(log,"PRIVATE_LAN_ARCHIVE_FAILED reason=report\n");return {};}
    fprintf(report,"format=1\nframe=%u\nslot=%d\nhumans=%d\ncrc=%08X\nrng=%08X\nnext_object_id=%u\n",
        frame,cfg.localSlot+1,cfg.humanCount,crc,rng,counter);
    writePrivateCRCTrace(report);
    try{
        PrivateStateDiagnostic d;d.collect();
        fprintf(report,"object_crc=%08X\nplayer_crc=%08X\npartition_crc=%08X\nai_crc=%08X\nobject_count=%u\n",
            d.parts[0],d.parts[1],d.parts[2],d.parts[3],(unsigned)(d.objects.size()/2));
        for(size_t i=0;i+1<d.objects.size();i+=2){
            const Object *object=TheGameLogic->findObjectByID((ObjectID)d.objects[i]);
            fprintf(report,"object_id=%u crc=%08X template=%s\n",d.objects[i],d.objects[i+1],object?object->getTemplate()->getName().str():"unknown");
        }
        // Keep the automatically transferred report under its 4 MiB limit.
        // All headline object checksums precede details so they are never displaced.
        extern void privateWriteObjectCRCFields(FILE *,Object *);
        for(size_t i=0;i+1<d.objects.size();i+=2){
            if(ftell(report)>=3*1024*1024){
                fprintf(report,"object_fields=truncated\n");break;
            }
            privateWriteObjectCRCFields(report,TheGameLogic->findObjectByID((ObjectID)d.objects[i]));
        }
    }catch(...){fprintf(report,"object_diagnostics=failed\n");}
    extern void privateWriteTransformTrace(FILE *);
    privateWriteTransformTrace(report);
    fprintf(report,"recent_commands=%s\n",privateDumpRecentCommands((dir+"\\recent-commands.bin").c_str())?"saved":"unavailable");
    fclose(report);
    // Save through the normal engine API, preserve the prior save metadata,
    // then move the unique file out of the visible save list.
    const std::string name="incident-"+dir.substr(dir.find_last_of('\\')+1)+".sav";
    const AsciiString temp=TheGameState->getSaveGamePathForRead(AsciiString(name.c_str()));
    if(GetFileAttributesA(temp.str())!=INVALID_FILE_ATTRIBUTES){fprintf(log,"PRIVATE_LAN_ARCHIVE_FAILED reason=temp-exists\n");return {};}
    SaveGameInfo original=*TheGameState->getSaveGameInfo();
    bool saved=false;
    try{
        const SaveResult result=TheGameState->saveGame(AsciiString(name.c_str()),UnicodeString(L"Pre-re-sync mismatch state"),SAVE_FILE_TYPE_NORMAL);
        saved=result.saveCode==SC_OK;
    }catch(...){}
    *TheGameState->getSaveGameInfo()=original;
    WIN32_FILE_ATTRIBUTE_DATA info={};
    const std::string dest=dir+"\\pre-recovery.sav";
    if(saved && GetFileAttributesExA(temp.str(),GetFileExInfoStandard,&info) &&
       !(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) && !info.nFileSizeHigh &&
       info.nFileSizeLow>0 && info.nFileSizeLow<=RECOVERY_LIMIT &&
       MoveFileExA(temp.str(),dest.c_str(),MOVEFILE_COPY_ALLOWED|MOVEFILE_WRITE_THROUGH)){
        fprintf(log,"PRIVATE_LAN_ARCHIVE_SNAPSHOT_SAVED frame=%u slot=%d bytes=%lu\n",frame,cfg.localSlot+1,(unsigned long)info.nFileSizeLow);
        fflush(log);return dest;
    }else{DeleteFileA(temp.str());fprintf(log,"PRIVATE_LAN_ARCHIVE_FAILED reason=snapshot-write\n");}
    fflush(log);return {};
}
static void privateFinishIncidentArchive(const std::string &dir,const char *logPath,long offset,const char *logName)
{
    if(dir.empty() || offset<0)return;
    FILE *src=fopen(logPath,"rb");if(!src)return;
    if(fseek(src,offset,SEEK_SET)){fclose(src);return;}
    FILE *dst=fopen((dir+"\\"+logName).c_str(),"wb");
    if(dst){
        unsigned char bytes[4096];size_t n=0,total=0;
        while(total<1024*1024 && (n=fread(bytes,1,sizeof(bytes),src))!=0){
            if(fwrite(bytes,1,n,dst)!=n)break;
            total+=n;
        }
        fclose(dst);
    }
    fclose(src);
}

static void runPrivateLanRecovery()
{
    if(!GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_REQUESTED",nullptr,0)) return;
    SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_REQUESTED",nullptr);
    PrivateLanRecoveryConfig cfg;
    if(!privateLanConfig(cfg))
    {
        // The lobby/session changed after the mismatch was queued. Never silently ignore it.
        SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_FAILED","1");
        TheGameEngine->setQuitting(TRUE);
        return;
    }
    AsciiString logPath=TheGlobalData->getPath_UserData();
    const bool regression=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0)!=0;
    SYSTEMTIME utc={};GetSystemTime(&utc);
    char logName[160]={};
    snprintf(logName,sizeof(logName),"private-resync-%04u-%02u-%02u_%02u-%02u-%02u-%03uZ-frame%u-slot%d-pid%lu.txt",
        (unsigned)utc.wYear,(unsigned)utc.wMonth,(unsigned)utc.wDay,(unsigned)utc.wHour,(unsigned)utc.wMinute,
        (unsigned)utc.wSecond,(unsigned)utc.wMilliseconds,TheGameLogic->getFrame(),cfg.localSlot+1,(unsigned long)GetCurrentProcessId());
    logPath.concat(regression?"checkpoint-result.txt":logName);
    FILE *log=fopen(logPath.str(),regression?"ab":"wb");
    const bool logOpened=log!=nullptr;
    const UnsignedInt incidentFrame=TheGameLogic->getFrame();
    const UnsignedInt previousIncidentFrame=privateLastSuccessfulRecovery;
    // Stop any unfinished upload before a new incident uses the same LAN
    // port. The worker contains no simulation or game object references.
    static PrivateIncident::Worker incidentWorker;
    incidentWorker.stop();
    std::string incidentDir;
    long incidentOffset=-1;
    if(log && fseek(log,0,SEEK_END)==0)incidentOffset=ftell(log);
    bool pass=false;
    if(regression && privateTestRecoveryDone && !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_REPEAT",nullptr,0))
    {
        if(log) { fprintf(log,"NATIVE_CRC_MISMATCH_AFTER_RESUME frame=%u\n",TheGameLogic->getFrame()); writePrivateCRCTrace(log); fclose(log); }
        TheGameEngine->setQuitting(TRUE);
        return;
    }
    PrivateRecoveryProgressScope progressScope(TheGlobalData->m_headless?nullptr:ApplicationHWnd);
    if(log)
    {
        const UnsignedInt frame=TheGameLogic->getFrame();
        if(regression) fprintf(log,"NATIVE_CRC_MISMATCH_DETECTED frame=%u\nbefore frame=%u crc=%08X rng=%08X\n",frame,frame,checkpointCRC("before-recovery"),GetGameLogicRandomSeedCRC());
        fprintf(log,"RE_SYNC_STARTED_UTC=%04u-%02u-%02uT%02u:%02u:%02u.%03uZ\n",
            (unsigned)utc.wYear,(unsigned)utc.wMonth,(unsigned)utc.wDay,(unsigned)utc.wHour,(unsigned)utc.wMinute,
            (unsigned)utc.wSecond,(unsigned)utc.wMilliseconds);
        fprintf(log,"PRIVATE_LAN_CRC_MISMATCH frame=%u role=%s\n",frame,cfg.host?"host":"client"); fflush(log);
        writePrivateCRCTrace(log);
        const DWORD recoveryStarted=GetTickCount();
        if(!TheGlobalData->m_headless && TheInGameUI)
        {
            TheInGameUI->message(UnicodeString(L"Multiplayer mismatch detected. Re-syncing - please wait..."));
            if(TheDisplay) TheDisplay->draw();
        }
        try
        {
            CreateDirectoryA(TheGameState->getSaveDirectory().str(),nullptr);
            struct PrivateSnapshotScope
            {
                PrivateSnapshotScope(){SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER","1");}
                ~PrivateSnapshotScope(){SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER",nullptr);}
            } snapshotScope;
            const UnsignedInt crc=TheGameLogic->getCRC(CRC_RECALC),rng=GetGameLogicRandomSeedCRC();
            const UnsignedInt counter=(UnsignedInt)TheGameLogic->getObjectIDCounter();
            std::string archivePath;
            try{
                incidentDir=privateCreateIncidentDirectory(log,cfg,frame);
                const DWORD archiveStarted=GetTickCount();
                archivePath=privateArchiveMismatch(log,incidentDir,cfg,frame,crc,rng,counter);
                fprintf(log,"PRIVATE_LAN_STAGE_TIMING stage=archive elapsed_ms=%lu\n",(unsigned long)(GetTickCount()-archiveStarted));fflush(log);
            }catch(...){fprintf(log,"PRIVATE_LAN_ARCHIVE_FAILED reason=exception\n");}
            if(TheGameLogic->getFrame()==frame && TheGameLogic->getCRC(CRC_RECALC)==crc &&
               GetGameLogicRandomSeedCRC()==rng && (UnsignedInt)TheGameLogic->getObjectIDCounter()==counter)
                pass=checkpointPeerRecovery(log,cfg.host?"host":"client",frame,crc,rng,archivePath);
            else fprintf(log,"PRIVATE_LAN_ARCHIVE_STATE_CHANGED failing safely\n");
        }
        catch(...) { pass=false; }
        const DWORD recoveryElapsed=GetTickCount()-recoveryStarted;
        // TheSuperHackers @feature Copilot 12/12/2026 Report the existing recovery outcome to local diagnostics.
        if(operationSalvageOpeningEnabled() && salvageTelemetryEnabled()){
            char json[192];
            snprintf(json,sizeof(json),"{\"event\":\"complete\",\"result\":\"%s\",\"local_slot\":%d,\"duration_ms\":%lu}",
                     privateKickLocal?"removed":pass?"pass":"failed",cfg.localSlot,(unsigned long)recoveryElapsed);
            salvageTelemetryEmit("recovery",frame,json);
        }
        fprintf(log,"PRIVATE_LAN_RECOVERY_ELAPSED_MS=%lu players=%d\n",(unsigned long)recoveryElapsed,cfg.humanCount);
        fprintf(log,"%s\n",privateKickLocal?"PRIVATE_LAN_REMOVED_BY_HOST":pass?"PRIVATE_LAN_RECOVERY_PASS":"PRIVATE_LAN_RECOVERY_FAILED");
        if(regression) fprintf(log,"%s\n",pass?"LIVE_RECOVERY_PASS":"LIVE_RECOVERY_FAILED");
        fclose(log);
        try{privateFinishIncidentArchive(incidentDir,logPath.str(),incidentOffset,logName);}catch(...){}
        // Collect only the incident's text diagnostics (not the private
        // divergent snapshot, command journal, save directory or other files).
        // The successful path is asynchronous; the failed path waits briefly
        // before showing the quit dialog so available peers can finish sending.
        if(cfg.port<=65532 && cfg.humanCount>1 && MAX_SLOTS<=PrivateIncident::maxSlots)
        {
            PrivateIncident::Job job;
            job.localIP=cfg.localIP;job.hostIP=cfg.remoteIP;
            for(int n=0;n<MAX_SLOTS;++n)job.ips[n]=cfg.peerIPs[n];
            job.slot=cfg.localSlot;job.hostSlot=cfg.coordinatorSlot;
            job.roster=privateRosterMask(cfg);job.frame=incidentFrame;job.previousFrame=previousIncidentFrame;
            job.outcome=privateKickLocal?2:pass?1:0;
            job.port=(unsigned short)(cfg.port+3u);
            memcpy(job.token,cfg.token,sizeof(job.token));
            job.dir=incidentDir;job.logPath=logPath.str();job.logOffset=incidentOffset;
            if(!pass)recoveryProgress(RecoveryStage::CollectLogs);
            incidentWorker.start(job,!pass);
        }
        privateResetRecentCommands();
    }
    if(pass)recoveryProgress(RecoveryStage::Complete);
    progressScope.close();
    if(privateKickLocal){
        SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_FAILED","1");
        if(!regression && !TheGlobalData->m_headless)MessageBoxW(nullptr,L"The host removed you following repeated multiplayer divergence. The remaining players can continue.",L"Private LAN - removed",MB_OK|MB_ICONINFORMATION|MB_TOPMOST);
        TheGameEngine->setQuitting(TRUE);
        return;
    }
    if(privatePeriodicEnabled())privateResetPeriodicHistory();
    if(pass){privateLastSuccessfulRecovery=TheGameLogic->getFrame();resetPrivateCRCSamples(privateLastSuccessfulRecovery);}
    if(regression)
    {
        privateTestRecoveryDone=true;
        privateTestRecoveryPassed=pass;
        if(!pass && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_REPEAT",nullptr,0))TheGameEngine->setQuitting(TRUE);
        if(pass && !TheGlobalData->m_headless && TheInGameUI)
            TheInGameUI->message(UnicodeString(L"Re-sync successful. Match resumed."));
        return;
    }
    if(pass)
        TheInGameUI->message(UnicodeString(L"Re-sync successful. Match resumed."));
    else
    {
        // A failed restore may have partially changed client state. Do not resume.
        SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_FAILED","1");
        std::string prompt="Re-sync failed. The match will close to avoid continuing with inconsistent game state.";
        if(logOpened)prompt+=std::string("\n\nRe-sync log: ")+logName+"\nIn your Zero Hour user-data folder.";
        else prompt+="\n\nThe re-sync log could not be created.";
        if(!incidentDir.empty() && cfg.host)
            prompt+="\n\nOther players' available diagnostics: MismatchReports\\"+incidentDir.substr(incidentDir.find_last_of('\\')+1)+"\\peer-log-collection.txt";
        MessageBoxA(nullptr,prompt.c_str(),"Zero Hour - Re-sync failed",MB_OK|MB_ICONERROR);
        TheGameEngine->setQuitting(TRUE);
    }
}

static void privateUnlimitedAIMoneyTick()
{
    if(!TheGameInfo || !TheGameLogic || !ThePlayerList ||
       !TheGameLogic->isInLanGame() || TheGameLogic->isInShellGame())
        return;
    if(TheGameLogic->getFrame()%30!=0)
        return;
    LANGameInfo *lan=static_cast<LANGameInfo*>(TheGameInfo);
    if(!lan || !lan->getUnlimitedAIMoney())
        return;
    for(Int i=0;i<MAX_SLOTS;++i)
    {
        Player *player=ThePlayerList->getPlayerFromSlotIndex(i);
        if(!player || player->getPlayerType()!=PLAYER_COMPUTER || player==ThePlayerList->getNeutralPlayer())
            continue;
        Money *money=player->getMoney();
        if(money && money->countMoney()!=0x7FFFFFFFu)
            money->setStartingCash(0x7FFFFFFFu);
    }
}

// Ordinary opted-in private LAN matches acquire snapshots at deterministic
// outside-update frame boundaries. Two fixed slots bound disk and journal size.
// No candidate is trusted until unanimous recovery-time attestation.
static void privatePeriodicCheckpoint()
{
    if(!privatePeriodicEnabled())return;
    PrivateLanRecoveryConfig cfg;
    if(!TheGameLogic || !TheNetwork || !TheGameLogic->isInGame() || TheGameLogic->isInShellGame() ||
       TheGameLogic->isInReplayGame() || !privateLanConfig(cfg) || cfg.humanCount<3 ||
       GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_FAILED",nullptr,0)){
        if(privatePeriodicNetwork)privateResetPeriodicHistory();
        return;
    }
    const UnsignedInt frame=TheGameLogic->getFrame(),roster=privateRosterMask(cfg);
    if(privatePeriodicNetwork!=TheNetwork || privatePeriodicRoster!=roster || frame<privatePeriodicFrame){
        privateResetPeriodicHistory();privatePeriodicNetwork=TheNetwork;privatePeriodicRoster=roster;
    }
    for(int i=0;i<PRIVATE_HISTORY_SLOTS;++i)privateFinishCheckpoint(i,false,true);
    if(frame==privatePeriodicFrame)return;
    privatePeriodicFrame=frame;
    if(GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_REQUESTED",nullptr,0))return;
    const bool trial=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PERIODIC",nullptr,0)!=0 &&
                     GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0)!=0;
    if(trial && privateTestRecoveryDone)return; // preserve finalized evidence for the fixture
    char schedule[16]={};
    GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PERIODIC",schedule,sizeof(schedule));
    const bool accelerated=trial && strcmp(schedule,"real")!=0;
    const UnsignedInt first=accelerated?120:300,interval=accelerated?120:1800;
    if(frame<first || (frame-first)%interval)return;
    const int index=((frame-first)/interval)%PRIVATE_HISTORY_SLOTS;
    if(privatePending[index].thread)return; // bounded: never queue a second job for this slot
    memset(privateCheckpointMetadata[index],0,sizeof(privateCheckpointMetadata[index]));
    memset(privateCheckpointIntegrity[index],0,sizeof(privateCheckpointIntegrity[index]));
    privateDiscardPeriodicJournal(index);
    AsciiString logPath=TheGlobalData->getPath_UserData();logPath.concat("private-periodic-checkpoint.txt");
    FILE *log=fopen(logPath.str(),"a");
    if(!log)return;
    const DWORD start=GetTickCount();
    const UnsignedInt crc=TheGameLogic->getCRC(CRC_RECALC),rng=GetGameLogicRandomSeedCRC();
    const UnsignedInt counter=(UnsignedInt)TheGameLogic->getObjectIDCounter();
    bool pass=false;
    auto &job=privatePending[index];
    try{
        struct CaptureScope {
            CaptureScope(){SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER","1");}
            ~CaptureScope(){SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER",nullptr);}
        } scope;
        CreateDirectoryA(TheGameState->getSaveDirectory().str(),nullptr);
        AsciiString name(privateHistorySaveName(index));
        pass=TheGameState->capturePrivateCheckpoint(name,job.bytes,RECOVERY_LIMIT);
        const UnsignedInt savedCRC=TheGameLogic->getCRC(CRC_RECALC),savedRNG=GetGameLogicRandomSeedCRC();
        fprintf(log,"PRIVATE_LAN_SAVE_RESULT code=%d frame=%u crc=%08X rng=%08X\n",
                pass?0:1,TheGameLogic->getFrame(),savedCRC,savedRNG);
        pass=pass && TheGameLogic->getFrame()==frame && savedCRC==crc && savedRNG==rng &&
            (UnsignedInt)TheGameLogic->getObjectIDCounter()==counter;
        if(pass)pass=privateStartPeriodicJournal(index,frame);
        if(pass){
            job.path=TheGameState->getFilePathInSaveDirectory(name).str();
            job.tempPath=job.path+".pending";
            job.logPath=logPath.str();
            const UnsignedInt metadata[5]={frame,crc,rng,counter,roster};
            memcpy(job.metadata,metadata,sizeof(metadata));
            job.started=start;job.captureMs=GetTickCount()-start;
            if(cfg.host && !TheNetwork->sawCRCMismatch() && privateLanGetCheckpointBinding(roster,job.matchRules,job.matchSetup,job.matchSeed,job.matchId,job.matchIdentities)){
                salvageTelemetryBinding(frame,roster,false,job);
                const std::string prefix=std::string("private-autosave-")+job.matchId;
                const std::string autosave=privateTimestampedName(prefix.c_str(),frame,".sav");
                job.autoPath=TheGameState->getFilePathInSaveDirectory(AsciiString(autosave.c_str())).str();
            }else if(cfg.host && !TheNetwork->sawCRCMismatch()){
                privateFallbackCheckpointBinding(cfg,roster,job.matchRules,job.matchSetup,job.matchSeed,job.matchId,job.matchIdentities);
                salvageTelemetryBinding(frame,roster,true,job);
                const std::string prefix=std::string("private-autosave-")+job.matchId;
                const std::string autosave=privateTimestampedName(prefix.c_str(),frame,".sav");
                job.autoPath=TheGameState->getFilePathInSaveDirectory(AsciiString(autosave.c_str())).str();
            }
            char corrupt[16]={};
            job.corrupt=accelerated && frame==240 && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_CORRUPT_CHECKPOINT_SLOT",corrupt,sizeof(corrupt)) &&
                atoi(corrupt)==cfg.localSlot;
            job.thread=CreateThread(nullptr,0,privateCheckpointWorker,&job,0,nullptr);
            pass=job.thread!=nullptr;
        }
    }catch(...){pass=false;}
    if(!pass){
        privateDiscardPeriodicJournal(index);
        job=PrivatePendingCheckpoint();
        fprintf(log,"PERIODIC_CHECKPOINT_FAILED slot=%d frame=%u crc=%08X rng=%08X counter=%u roster=%02X elapsed_ms=%lu\n",
                index,frame,crc,rng,counter,roster,(unsigned long)(GetTickCount()-start));
        PrivateLanRecoveryConfig diagCfg;
        privateLanConfig(diagCfg);
        char detail[512]={};
        snprintf(detail,sizeof(detail),
                     "checkpoint_type=PERIODIC_RECOVERY_CHECKPOINT identifier=none result=CAPTURE_FAILED slot=%d frame=%u crc_before=%08X rng_before=%08X counter_before=%u roster=%02X elapsed_ms=%lu",
                     index,frame,crc,rng,counter,roster,(unsigned long)(GetTickCount()-start));
        privateCheckpointDiagnostic("PERIODIC_RECOVERY_CHECKPOINT","none",diagCfg,frame,detail);
    }
    fclose(log);

}

// Regression-only milestone for historical recovery. Capture an outside-update
// state but never promote it into production consensus or rewind the network.
static void privateCheckpointCaptureProbe()
{
    static bool attempted=false;
    if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PERIODIC",nullptr,0))return;
    if(attempted || !TheNetwork || !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0) ||
       !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LAN",nullptr,0) ||
       !TheGameLogic->isInGame() || TheGameLogic->isInShellGame() || TheGameLogic->isInReplayGame())return;
    char value[16]={};
    DWORD len=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_CHECKPOINT_CAPTURE_FRAME",value,sizeof(value));
    if(!len || len>=sizeof(value))return;
    char *end=nullptr;
    unsigned long target=strtoul(value,&end,10);
    const UnsignedInt frame=TheGameLogic->getFrame();
    if(*end || target<20 || target>100000 || frame<target)return;
    attempted=true;
    AsciiString logPath=TheGlobalData->getPath_UserData();logPath.concat("checkpoint-capture.txt");
    FILE *log=fopen(logPath.str(),"w");
    if(!log){TheGameEngine->setQuitting(TRUE);return;}
    bool pass=false;
    const UnsignedInt crc=TheGameLogic->getCRC(CRC_RECALC),rng=GetGameLogicRandomSeedCRC();
    const UnsignedInt counter=(UnsignedInt)TheGameLogic->getObjectIDCounter();
    const DWORD start=GetTickCount();
    if(frame==target){
        struct CaptureTransferScope {
            CaptureTransferScope(){SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER","1");}
            ~CaptureTransferScope(){SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER",nullptr);}
        } scope;
        try{
            CreateDirectoryA(TheGameState->getSaveDirectory().str(),nullptr);
            AsciiString path;
            std::vector<unsigned char> data;
            UnsignedInt header[7]={};
            pass=privateCreateSnapshot(log,"resync-periodic.sav",frame,crc,rng,counter,path,data,header);
            if(pass && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LIVE_ROLLBACK",nullptr,0))
                pass=privateHistoryDigest(path,privateCheckpointIntegrity[0],RECOVERY_LIMIT);
        }catch(...){pass=false;}
    }
    if(pass && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LIVE_ROLLBACK",nullptr,0)){
        UnsignedInt roster=0;
        for(int i=0;i<MAX_SLOTS;++i)if(TheNetwork->isPlayerConnected(i))roster|=1u<<i;
        const UnsignedInt metadata[5]={frame,crc,rng,counter,roster};
        memcpy(privateCheckpointMetadata[0],metadata,sizeof(metadata));
    }
    fprintf(log,"CHECKPOINT_CAPTURE_%s frame=%u crc=%08X rng=%08X counter=%u elapsed_ms=%lu\n",
        pass?"PASS":"FAILED",frame,crc,rng,counter,(unsigned long)(GetTickCount()-start));
    fclose(log);
    if(!pass)TheGameEngine->setQuitting(TRUE);
}

// Generate an actual player command through the existing message stream,
// rather than mutating the simulation directly. Used only by journal tests.
static void privateJournalMoveProbe()
{
    static bool sent=false;
    if(sent || !TheNetwork || (!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0) && !privateGuiLiveTrial()) ||
       !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_JOURNAL",nullptr,0) ||
       !TheGameLogic->isInGame())return;
    char capture[16]={},slot[16]={};
    GetEnvironmentVariableA("GENERALS_RESYNC_TEST_CHECKPOINT_CAPTURE_FRAME",capture,sizeof(capture));
    GetEnvironmentVariableA("GENERALS_RESYNC_TEST_SLOT",slot,sizeof(slot));
    if(strcmp(slot,"1"))return;
    const UnsignedInt frame=TheGameLogic->getFrame();
    UnsignedInt target=(UnsignedInt)strtoul(capture,nullptr,10)+30;
    // Fresh connections start at a different network run-ahead. Compare the
    // same command execution frame, not the same local input submission frame.
    char execution[16]={};
    if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_RESUME_MOVE_EXECUTION_FRAME",execution,sizeof(execution))){
        const UnsignedInt requested=(UnsignedInt)strtoul(execution,nullptr,10);
        const UnsignedInt ahead=TheNetwork->getRunAhead()+1;
        if(requested<=ahead){checkpointTrace("PRIVATE_JOURNAL_MOVE_FAILED");TheGameEngine->setQuitting(TRUE);return;}
        target=requested-ahead;
    }
    if(frame<target)return;
    sent=true;
    Object *unit=nullptr;
    for(Object *obj=TheGameLogic->getFirstObject();obj;obj=obj->getNextObject()){
        if(obj->getControllingPlayer()==ThePlayerList->getLocalPlayer() &&
           obj->getAIUpdateInterface() && !obj->isEffectivelyDead() &&
           (obj->isKindOf(KINDOF_VEHICLE)||obj->isKindOf(KINDOF_INFANTRY))){unit=obj;break;}
    }
    if(frame!=target || !unit){checkpointTrace("PRIVATE_JOURNAL_MOVE_FAILED");TheGameEngine->setQuitting(TRUE);return;}
    Coord3D destination=*unit->getPosition();
    destination.x+=45.0f;
    GameMessage *select=TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
    select->appendBooleanArgument(TRUE);select->appendObjectIDArgument(unit->getID());
    GameMessage *move=TheMessageStream->appendMessage(GameMessage::MSG_DO_MOVETO);
    move->appendLocationArgument(destination);
    char trace[200];
    snprintf(trace,sizeof(trace),"PRIVATE_JOURNAL_MOVE_SENT frame=%u object=%u player=%d selection_type=%d move_type=%d",
             frame,(UnsignedInt)unit->getID(),move->getPlayerIndex(),(int)select->getType(),(int)move->getType());
    checkpointTrace(trace);
}

// Regression-only rollback: independently rewind each process to its own
// saved state, replay the already executed commands and compare every frame.
// Do NOT resume or mutate the network transport after this destructive probe.
static bool privateHistoricalReplay=false;
bool privateHistoricalReplayActive(){return privateHistoricalReplay;}
struct PrivateHistoricalReference {
    UnsignedInt frame,crc,rng,counter;
};
static PrivateHistoricalReference privateHistoricalState()
{
    return {TheGameLogic->getFrame(),TheGameLogic->getCRC(CRC_RECALC),GetGameLogicRandomSeedCRC(),
            (UnsignedInt)TheGameLogic->getObjectIDCounter()};
}
static bool privateHistoricalEqual(const PrivateHistoricalReference &a,const PrivateHistoricalReference &b)
{
    return a.frame==b.frame && a.crc==b.crc && a.rng==b.rng && a.counter==b.counter;
}
static Real privateReplayReal(UnsignedInt bits)
{
    Real value=0;static_assert(sizeof(value)==sizeof(bits),"journal real");memcpy(&value,&bits,sizeof(value));return value;
}
static bool privateReplayArguments(GameMessage *msg,const std::vector<UnsignedInt>& words,size_t &pos,UnsignedInt count)
{
    if(count>255)return false;
    const auto take=[&](UnsignedInt &value)->bool{
        if(pos>=words.size())return false;
        value=words[pos++];return true;
    };
    for(UnsignedInt i=0;i<count;++i){
        UnsignedInt type=0,a=0,b=0,c=0,d=0;
        if(!take(type)||!take(a))return false;
        switch(type){
        case ARGUMENTDATATYPE_INTEGER:if(msg)msg->appendIntegerArgument((Int)a);break;
        case ARGUMENTDATATYPE_REAL:if(msg)msg->appendRealArgument(privateReplayReal(a));break;
        case ARGUMENTDATATYPE_BOOLEAN:if(a>1)return false;if(msg)msg->appendBooleanArgument(a!=0);break;
        case ARGUMENTDATATYPE_OBJECTID:if(msg)msg->appendObjectIDArgument((ObjectID)a);break;
        case ARGUMENTDATATYPE_DRAWABLEID:if(msg)msg->appendDrawableIDArgument((DrawableID)a);break;
        case ARGUMENTDATATYPE_TEAMID:if(msg)msg->appendTeamIDArgument(a);break;
        case ARGUMENTDATATYPE_LOCATION:{
            if(!take(b)||!take(c))return false;
            Coord3D value;value.x=privateReplayReal(a);value.y=privateReplayReal(b);value.z=privateReplayReal(c);
            if(msg)msg->appendLocationArgument(value);break;}
        case ARGUMENTDATATYPE_PIXEL:{
            if(!take(b))return false;
            ICoord2D value;value.x=(Int)a;value.y=(Int)b;if(msg)msg->appendPixelArgument(value);break;}
        case ARGUMENTDATATYPE_PIXELREGION:{
            if(!take(b)||!take(c)||!take(d))return false;
            IRegion2D value;value.lo.x=(Int)a;value.lo.y=(Int)b;value.hi.x=(Int)c;value.hi.y=(Int)d;
            if(msg)msg->appendPixelRegionArgument(value);break;}
        case ARGUMENTDATATYPE_TIMESTAMP:if(msg)msg->appendTimestampArgument(a);break;
        case ARGUMENTDATATYPE_WIDECHAR:if(msg)msg->appendWideCharArgument((WideChar)a);break;
        default:return false;
        }
    }
    return true;
}
static bool privateReplayAppendFrame(FILE *journal,UnsignedInt frame,UnsignedInt &totalWords,UnsignedInt &commands,bool append=true)
{
    UnsignedInt header[3]={};
    if(fread(header,sizeof(UnsignedInt),3,journal)!=3 || header[0]!=frame ||
       header[2]>16384 || header[1]>header[2]/3 || totalWords+3+header[2]>1048576)return false;
    totalWords+=3+header[2];
    std::vector<UnsignedInt> words(header[2]);
    if(!words.empty() && fread(words.data(),sizeof(UnsignedInt),words.size(),journal)!=words.size())return false;
    if(append)TheCommandList->reset();
    size_t pos=0;
    for(UnsignedInt i=0;i<header[1];++i){
        if(words.size()-pos<3)return false;
        const UnsignedInt type=words[pos++],player=words[pos++],argc=words[pos++];
        if(type<=GameMessage::MSG_BEGIN_NETWORK_MESSAGES || type>=GameMessage::MSG_END_NETWORK_MESSAGES ||
           type==GameMessage::MSG_LOGIC_CRC || type==GameMessage::MSG_SET_REPLAY_CAMERA || player>=32)return false;
        GameMessage *msg=append?newInstance(GameMessage)((GameMessage::Type)type):nullptr;
        if(msg)msg->friend_setPlayerIndex((Int)player);
        if(!privateReplayArguments(msg,words,pos,argc)){if(msg)deleteInstance(msg);return false;}
        if(msg)TheCommandList->appendMessage(msg);++commands;
    }
    return pos==words.size();
}
// The regression-only live fixture preserves the transport and original
// pending local messages. It never propagates any message generated by replay.
namespace {
static bool privateValidateJournalStream(FILE *journal,UnsignedInt first,UnsignedInt target)
{
    if(!journal || !first || target<=first || target-first>10000 || fseek(journal,0,SEEK_SET))return false;
    UnsignedInt head[4]={},words=0,commands=0;
    if(fread(head,sizeof(UnsignedInt),4,journal)!=4 ||
       head[0]!=0x4a524e31 || head[1]!=1 || head[2]!=first || head[3]!=target)return false;
    for(UnsignedInt frame=first;frame<target;++frame)
        if(!privateReplayAppendFrame(journal,frame,words,commands,false))return false;
    if(fgetc(journal)!=EOF || !feof(journal) || ferror(journal))return false;
    return fseek(journal,4*sizeof(UnsignedInt),SEEK_SET)==0;
}
static bool privateValidateJournalFile(const AsciiString &path,UnsignedInt first,UnsignedInt target)
{
    FILE *journal=fopen(path.str(),"rb");
    if(!journal)return false;
    bool ok=false;
    try{ok=privateValidateJournalStream(journal,first,target);}catch(...){ok=false;}
    return fclose(journal)==0 && ok;
}
static bool privateReplayLiveCheckpoint(FILE *log,const PrivateLanRecoveryConfig &cfg,UnsignedInt target,int index,const UnsignedInt *row,UnsignedInt *result)
{
    if(index<0 || index>=PRIVATE_HISTORY_SLOTS || !row[0] || row[0]>=target || target-row[0]>10000 ||
       row[4]!=privateRosterMask(cfg) || memcmp(row,privateCheckpointMetadata[index],sizeof(privateCheckpointMetadata[index])) ||
       !privateCheckpointIntact(index))return false;
    AsciiString journalPath=TheGlobalData->getPath_UserData();journalPath.concat(privateHistoryJournalName(index));
    UnsignedInt digest[8]={};
    if(!privateHistoryDigest(journalPath,digest) || memcmp(digest,row+5,sizeof(digest)))return false;
    FILE *journal=fopen(journalPath.str(),"rb");
    bool ok=false;
    try{ok=privateValidateJournalStream(journal,row[0],target);}catch(...){ok=false;}
    if(!ok){if(journal)fclose(journal);return false;}
    NetworkInterface *originalNetwork=TheNetwork;
    MessageStream *originalStream=TheMessageStream;
    const auto originalSlot=TheNetwork->getLocalPlayerID();
    const int originalPlayer=ThePlayerList->getLocalPlayer()->getPlayerIndex();
    // Replay can execute historical camera events. Keep the live player's view.
    ViewLocation liveView;
    if(!TheGlobalData->m_headless && TheTacticalView)
        TheTacticalView->getLocation(&liveView);
    const DWORD began=GetTickCount();
    recoveryHistoricalProgress();
    recoveryProgress(RecoveryStage::Restore);
    fprintf(log,"PRIVATE_LAN_ROLLBACK_BEGIN checkpoint=%u target=%u roster=%02X\n",row[0],target,row[4]);fflush(log);
    if(!TheGlobalData->m_headless && TheInGameUI){
        TheInGameUI->message(UnicodeString(L"Restoring agreed checkpoint and replaying match commands..."));
        if(TheDisplay)TheDisplay->draw();
    }
    // Detach unprocessed local events, keeping ordinary player input intact.
    // Old CRCs are deliberately discarded; they describe the divergent world.
    std::vector<GameMessage*> pending;
    while(auto *msg=originalStream->getFirstMessage()){
        originalStream->removeMessage(msg);msg->friend_setNext(nullptr);msg->friend_setPrev(nullptr);
        if(msg->getType()==GameMessage::MSG_LOGIC_CRC)deleteInstance(msg);
        else pending.push_back(msg);
    }
    UnsignedInt words=0,commands=0,frames=0;
    {
        struct ReplayScope { ReplayScope(){privateHistoricalReplay=true;} ~ReplayScope(){privateHistoricalReplay=false;} } replayScope;
        try{
            AsciiString name(privateHistorySaveName(index));
            AsciiString path=TheGameState->getSaveGamePathForRead(name);
            AvailableGameInfo info;info.filename=path;info.next=nullptr;info.prev=nullptr;
            TheGameState->getSaveGameInfoFromFile(path,&info.saveGameInfo);
            SaveCode loaded;
            {
                struct LoadScope {
                    LoadScope(){SetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE","1");SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER","1");}
                    ~LoadScope(){SetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE",nullptr);SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER",nullptr);}
                } loadScope;
                loaded=TheGameState->loadGame(info);
            }
            ok=loaded==SC_OK && TheNetwork && TheNetwork==originalNetwork && TheMessageStream==originalStream &&
               TheNetwork->getLocalPlayerID()==originalSlot && ThePlayerList && ThePlayerList->getLocalPlayer() &&
               ThePlayerList->getLocalPlayer()->getPlayerIndex()==originalPlayer;
            if(ok){
                auto state=privateHistoricalState();
                ok=state.frame==row[0] && state.crc==row[1] && state.rng==row[2] && state.counter==row[3];
                if(!ok)fprintf(log,"PRIVATE_LAN_ROLLBACK_STATE_MISMATCH expected frame=%u crc=%08X rng=%08X counter=%u actual frame=%u crc=%08X rng=%08X counter=%u\n",
                    row[0],row[1],row[2],row[3],state.frame,state.crc,state.rng,state.counter);
            }else{
                fprintf(log,"PRIVATE_LAN_ROLLBACK_IDENTITY_CHECK network=%d stream=%d slot=%d player=%d\n",
                    TheNetwork && TheNetwork==originalNetwork,TheMessageStream==originalStream,
                    TheNetwork && TheNetwork->getLocalPlayerID()==originalSlot,
                    ThePlayerList && ThePlayerList->getLocalPlayer() && ThePlayerList->getLocalPlayer()->getPlayerIndex()==originalPlayer);
            }
            if(!ok){fprintf(log,"PRIVATE_LAN_ROLLBACK_LOAD_FAILED code=%d\n",(int)loaded);fflush(log);}
            if(ok)recoveryProgress(RecoveryStage::Replay,0,target-row[0]);
            for(UnsignedInt f=row[0];ok && f<target;++f){
                if(TheNetwork!=originalNetwork || TheMessageStream!=originalStream || TheGameLogic->getFrame()!=f ||
                   !privateReplayAppendFrame(journal,f,words,commands)){ok=false;break;}
                TheGameLogic->preUpdate();
                TheFramePacer->setTimeFrozen(TheGameEngine->isTimeFrozen());
                TheFramePacer->setGameHalted(TheGameEngine->isGameHalted());
                TheGameLogic->UPDATE();
                if(!TheFramePacer->isTimeFrozen())TheGameClient->step();
                ok=TheGameLogic->getFrame()==f+1;
                if(ok){++frames; recoveryProgress(RecoveryStage::Replay,frames,target-row[0]);}
                // Prevent large replay-generated client queues. No message is sent.
                if(TheMessageStream==originalStream)while(auto *msg=originalStream->getFirstMessage()){
                    originalStream->removeMessage(msg);msg->friend_setNext(nullptr);msg->friend_setPrev(nullptr);deleteInstance(msg);
                }
            }
            ok=ok && fgetc(journal)==EOF && feof(journal) && TheNetwork==originalNetwork &&
               TheMessageStream==originalStream && TheNetwork->getLocalPlayerID()==originalSlot &&
               ThePlayerList->getLocalPlayer()->getPlayerIndex()==originalPlayer &&
               frames==target-row[0] && privateCheckRoster(row[4]);
        }catch(...){ok=false;fprintf(log,"PRIVATE_LAN_ROLLBACK_EXCEPTION\n");}
    }
    if(fclose(journal)!=0)ok=false;
    if(TheMessageStream==originalStream){
        while(auto *msg=originalStream->getFirstMessage()){
            originalStream->removeMessage(msg);msg->friend_setNext(nullptr);msg->friend_setPrev(nullptr);deleteInstance(msg);
        }
        for(auto *msg:pending){
            if(ok)static_cast<GameMessageList*>(originalStream)->appendMessage(msg);
            else deleteInstance(msg);
        }
    }else for(auto *msg:pending)deleteInstance(msg);
    if(!ok){
        fprintf(log,"PRIVATE_LAN_ROLLBACK_LOCAL_FAILED frames=%u commands=%u\n",frames,commands);fflush(log);return false;
    }
    if(liveView.isValid() && TheTacticalView)
        TheTacticalView->setLocation(&liveView);
    recoveryProgress(RecoveryStage::Verify);
    auto state=privateHistoricalState();
    const UnsignedInt values[7]={RECOVERY_MAGIC,RECOVERY_PROTOCOL,target,state.crc,state.rng,state.counter,row[4]};
    memcpy(result,values,sizeof(values));
    fprintf(log,"PRIVATE_LAN_ROLLBACK_LOCAL_READY checkpoint=%u target=%u frames=%u commands=%u crc=%08X rng=%08X counter=%u elapsed_ms=%lu\n",
            row[0],target,frames,commands,state.crc,state.rng,state.counter,(unsigned long)(GetTickCount()-began));fflush(log);
    return true;
}

} // anonymous recovery namespace

static bool privateHistoricalReplayProbe()
{
    static const bool enabled=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_REPLAY_PROBE",nullptr,0)!=0 &&
                              GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0)!=0;
    if(!enabled || !TheNetwork || !TheGameLogic->isInGame() || TheGameLogic->isInShellGame() ||
       TheGameLogic->isInReplayGame())return false;
    static std::vector<PrivateHistoricalReference> reference;
    static UnsignedInt start=0,end=0;
    if(!start){
        char capture[16]={},fault[16]={};
        GetEnvironmentVariableA("GENERALS_RESYNC_TEST_CHECKPOINT_CAPTURE_FRAME",capture,sizeof(capture));
        GetEnvironmentVariableA("GENERALS_RESYNC_TEST_FRAME",fault,sizeof(fault));
        start=(UnsignedInt)strtoul(capture,nullptr,10);end=(UnsignedInt)strtoul(fault,nullptr,10);
        if(start<20 || end<=start || end-start>10000){TheGameEngine->setQuitting(TRUE);return true;}
    }
    const UnsignedInt frame=TheGameLogic->getFrame();
    if(frame<start)return false;
    if(frame==start+reference.size() && frame<=end)reference.push_back(privateHistoricalState());
    else if(!reference.empty() && frame==reference.back().frame)return false;
    else{
        checkpointTrace("HISTORICAL_REPLAY_REFERENCE_GAP");TheGameEngine->setQuitting(TRUE);return true;
    }
    if(frame!=end)return false;
    AsciiString logPath=TheGlobalData->getPath_UserData();logPath.concat("checkpoint-result.txt");
    FILE *log=fopen(logPath.str(),"w");
    if(!log){TheGameEngine->setQuitting(TRUE);return true;}
    AsciiString tracePath=TheGlobalData->getPath_UserData();tracePath.concat("historical-reference.bin");
    FILE *trace=fopen(tracePath.str(),"wb");
    bool ok=trace!=nullptr;
    if(trace){
        for(const auto &r:reference){
            const UnsignedInt record[4]={r.frame,r.crc,r.rng,r.counter};
            if(fwrite(record,sizeof(UnsignedInt),4,trace)!=4){ok=false;break;}
        }
        if(fclose(trace)!=0)ok=false;
    }
    const auto orig=reference.back();
    fprintf(log,"HISTORICAL_REPLAY_REFERENCE first=%u target=%u crc=%08X rng=%08X counter=%u\n",start,end,orig.crc,orig.rng,orig.counter);fflush(log);
    AsciiString journalPath=TheGlobalData->getPath_UserData();journalPath.concat("private-command-journal.bin");
    FILE *journal=fopen(journalPath.str(),"rb");
    UnsignedInt head[4]={};
    ok=ok && journal && fread(head,sizeof(UnsignedInt),4,journal)==4 &&
       head[0]==0x4a524e31 && head[1]==1 && head[2]==start && head[3]==end;
    NetworkInterface *originalNetwork=TheNetwork;
    const auto originalSlot=TheNetwork->getLocalPlayerID();
    const int originalPlayer=ThePlayerList->getLocalPlayer()->getPlayerIndex();
    UnsignedInt matched=0,words=0,commands=0;
    const DWORD began=GetTickCount();
    if(ok){
        struct ReplayScope {
            ReplayScope(){privateHistoricalReplay=true;}
            ~ReplayScope(){privateHistoricalReplay=false;}
        } replayScope;
        try{
            AsciiString name("resync-periodic.sav");
            AsciiString savePath=TheGameState->getSaveGamePathForRead(name);
            AvailableGameInfo info;info.filename=savePath;info.next=nullptr;info.prev=nullptr;
            TheGameState->getSaveGameInfoFromFile(savePath,&info.saveGameInfo);
            SaveCode loaded;
            {
                struct LoadScope {
                    LoadScope(){SetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE","1");SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER","1");}
                    ~LoadScope(){SetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE",nullptr);SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER",nullptr);}
                } loadScope;
                loaded=TheGameState->loadGame(info);
            }
            ok=loaded==SC_OK && TheNetwork==originalNetwork &&
               TheNetwork->getLocalPlayerID()==originalSlot &&
               ThePlayerList->getLocalPlayer()->getPlayerIndex()==originalPlayer;
            if(!ok)fprintf(log,"HISTORICAL_REPLAY_LOAD_FAILED code=%d\n",(int)loaded);
            if(ok){
                auto state=privateHistoricalState();
                ok=privateHistoricalEqual(state,reference[0]);
                if(ok)++matched;
                else fprintf(log,"HISTORICAL_REPLAY_RESTORE_DIVERGED frame=%u crc=%08X rng=%08X id=%u expected=%08X/%08X/%u\n",
                    state.frame,state.crc,state.rng,state.counter,reference[0].crc,reference[0].rng,reference[0].counter);
            }
            for(UnsignedInt f=start;ok && f<end;++f){
                if(TheNetwork!=originalNetwork || TheGameLogic->getFrame()!=f || !privateReplayAppendFrame(journal,f,words,commands)){ok=false;break;}
                TheGameLogic->preUpdate();
                TheFramePacer->setTimeFrozen(TheGameEngine->isTimeFrozen());
                TheFramePacer->setGameHalted(TheGameEngine->isGameHalted());
                TheGameLogic->UPDATE();
                if(!TheFramePacer->isTimeFrozen())TheGameClient->step();
                const auto actual=privateHistoricalState();
                const auto &expected=reference[f-start+1];
                ok=privateHistoricalEqual(actual,expected);
                if(ok)++matched;
                else fprintf(log,"HISTORICAL_REPLAY_DIVERGED after=%u actual_frame=%u crc=%08X rng=%08X id=%u expected_frame=%u crc=%08X rng=%08X id=%u\n",
                    f,actual.frame,actual.crc,actual.rng,actual.counter,expected.frame,expected.crc,expected.rng,expected.counter);
            }
            ok=ok && fgetc(journal)==EOF && feof(journal) && TheNetwork==originalNetwork &&
               TheNetwork->getLocalPlayerID()==originalSlot && matched==reference.size();
        }catch(...){ok=false;fprintf(log,"HISTORICAL_REPLAY_EXCEPTION\n");}
    }
    if(journal)fclose(journal);
    fprintf(log,"HISTORICAL_REPLAY_%s first=%u target=%u matched=%u commands=%u elapsed_ms=%lu network_preserved=%d\n",
        ok?"PASS":"FAILED",start,end,matched,commands,(unsigned long)(GetTickCount()-began),(int)(TheNetwork==originalNetwork));
    fclose(log);
    // No actual network resume is permitted in this probe.
    TheGameEngine->setQuitting(TRUE);
    return true;
}

static bool privateFixtureWaitingForFinish=false;
static void privateFixtureFinishPoll()
{
    static DWORD lastPoll=0;
    if(!privateFixtureWaitingForFinish)return;
    const DWORD now=GetTickCount();
    if(now-lastPoll<100)return;
    lastPoll=now;
    char signal[1024]={};
    const DWORD len=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_FINISH_SIGNAL",signal,sizeof(signal));
    if(!len || len>=sizeof(signal) || GetFileAttributesA(signal)!=INVALID_FILE_ATTRIBUTES)
        TheGameEngine->setQuitting(TRUE);
}

static void runCheckpointRoundTripProbe()
{
    static bool attempted = false;
    static bool following = false;
    if(privateFixtureWaitingForFinish){privateFixtureFinishPoll();return;}
    static UnsignedInt lastFrame = 0;
    static UnsignedInt finalFrame = 0;
    static bool baseline = false;
    static bool injected = false;
    const bool native = TheNetwork && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0);
    char frameText[32], userData[1024], followText[32];
    const DWORD frameLen = GetEnvironmentVariableA("GENERALS_RESYNC_TEST_FRAME", frameText, sizeof(frameText));
    const DWORD userLen = GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA", userData, sizeof(userData));
    if (frameLen == 0 || frameLen >= sizeof(frameText) || userLen == 0 || userLen >= sizeof(userData) ||
        (TheNetwork != nullptr && !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LAN", nullptr, 0)) || !TheGameLogic->isInGame() || TheGameLogic->isInShellGame() ||
        TheGameLogic->isInReplayGame())
        return;

    const UnsignedInt currentFrame = TheGameLogic->getFrame();
    if (attempted && !following) return;
    AsciiString resultPath = TheGlobalData->getPath_UserData();
    resultPath.concat("checkpoint-result.txt");
    AsciiString framesPath = TheGlobalData->getPath_UserData();
    framesPath.concat("checkpoint-frames.txt");

    if(native && !attempted){
        char exitText[16]={},slotText[16]={};
        const DWORD exitLen=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_HOST_EXIT_FRAME",exitText,sizeof(exitText));
        GetEnvironmentVariableA("GENERALS_RESYNC_TEST_SLOT",slotText,sizeof(slotText));
        if(exitLen && exitLen<sizeof(exitText) && slotText[0] && atoi(slotText)==0){
            char *end=nullptr;unsigned long exitFrame=strtoul(exitText,&end,10);
            if(!*end && exitFrame && currentFrame>=exitFrame){
                attempted=true;
                FILE *result=fopen(resultPath.str(),"w");
                if(result){fprintf(result,"NATIVE_HOST_EXIT_SENT frame=%u\n",currentFrame);fclose(result);}
                TheNetwork->quitGame();
                TheGameEngine->setQuitting(TRUE);
                return;
            }
        }
    }

    if (native && following && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_REQUESTED",nullptr,0))
    {
        FILE *result=fopen(resultPath.str(),"a");
        if(result) { fprintf(result,"NATIVE_CRC_MISMATCH_AFTER_RESUME frame=%u\n",currentFrame); fclose(result); }
        following=false;
        TheGameEngine->setQuitting(TRUE);
        return;
    }
    if (!attempted)
    {
        // Test-only: replay an existing authoritative snapshot immediately,
        // without waiting for a long match to reach the fault frame again.
        char loadOnly[1024]={};
        DWORD loadOnlyLen=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LOAD_ONLY",loadOnly,sizeof(loadOnly));
        if(native && loadOnlyLen && loadOnlyLen<sizeof(loadOnly) && currentFrame>=20){
            attempted=true;
            FILE *result=fopen(resultPath.str(),"w");
            if(result){
                SaveCode loaded=SC_ERROR;
                NetworkInterface *originalNetwork=TheNetwork;
                SetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE","1");
                SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER","1");
                try{
                    AvailableGameInfo info;
                    info.filename=loadOnly; info.next=nullptr; info.prev=nullptr;
                    TheGameState->getSaveGameInfoFromFile(info.filename,&info.saveGameInfo);
                    loaded=TheGameState->loadGame(info);
                }catch(...){loaded=SC_ERROR;}
                SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER",nullptr);
                SetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_ACTIVE",nullptr);
                if(loaded==SC_OK && originalNetwork==TheNetwork){
                    fprintf(result,"LOAD_ONLY_PASS frame=%u crc=%08X rng=%08X\n",TheGameLogic->getFrame(),checkpointCRC("after-live-load"),GetGameLogicRandomSeedCRC());
                    // Load-only victory audit: inspect the frozen world without
                    // changing the live match or running another simulation tick.
                    for(Int i=0;i<ThePlayerList->getPlayerCount();++i){
                        Player *p=ThePlayerList->getNthPlayer(i);
                        if(!p || !p->isPlayableSide())continue;
                        fprintf(result,"VICTORY_AUDIT player=%d type=%d dead=%d objects=%d victory=%d ending=%d\n",
                            i,(int)p->getPlayerType(),(int)p->isPlayerDead(),(int)p->hasAnyObjects(),
                            (int)TheVictoryConditions->hasAchievedVictory(p),(int)TheScriptEngine->isGameEnding());
                    }
                    Region3D extent;TheTerrainLogic->getExtent(&extent);
                    fprintf(result,"VICTORY_MAP extent=%.1f,%.1f,%.1f,%.1f\n",extent.lo.x,extent.lo.y,extent.hi.x,extent.hi.y);
                    for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject()){
                        const Player *p=o->getControllingPlayer();
                        if(!p || !p->isPlayableSide() || p->getPlayerType()!=PLAYER_COMPUTER ||
                           o->isEffectivelyDead() || o->isDestroyed())continue;
                        fprintf(result,"VICTORY_AI_OBJECT id=%u player=%d type=%s structure=%d infantry=%d vehicle=%d aircraft=%d projectile=%d inert=%d mine=%d unatt=%d drone=%d\n",
                            (unsigned)o->getID(),p->getPlayerIndex(),o->getTemplate()->getName().str(),
                            (int)o->isKindOf(KINDOF_STRUCTURE),(int)o->isKindOf(KINDOF_INFANTRY),(int)o->isKindOf(KINDOF_VEHICLE),
                            (int)o->isKindOf(KINDOF_AIRCRAFT),(int)o->isKindOf(KINDOF_PROJECTILE),(int)o->isKindOf(KINDOF_INERT),
                            (int)o->isKindOf(KINDOF_MINE),(int)o->isKindOf(KINDOF_UNATTACKABLE),(int)o->isKindOf(KINDOF_DRONE));
                        const Coord3D *pos=o->getPosition();
                        const Object *container=o->getContainedBy();
                        fprintf(result,"VICTORY_AI_LOCATION id=%u x=%.1f y=%.1f z=%.1f container=%s container_id=%u name=%s\n",
                            (unsigned)o->getID(),pos->x,pos->y,pos->z,
                            container?container->getTemplate()->getName().str():"none",container?(unsigned)container->getID():0,o->getName().str());
                    }
                    UnsignedInt parts[4]={}; std::vector<UnsignedInt> objects;
                    privateLanDescribeState(parts,objects);
                    char dir[1024]={};
                    if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",dir,sizeof(dir))){
                        std::string path=std::string(dir)+"\\loaded-state.txt";
                        FILE *f=fopen(path.c_str(),"w");
                        if(f){fprintf(f,"object_crc=%08X\nplayer_crc=%08X\npartition_crc=%08X\nai_crc=%08X\n",parts[0],parts[1],parts[2],parts[3]);
                            for(size_t i=0;i+1<objects.size();i+=2)fprintf(f,"object_id=%u crc=%08X\n",objects[i],objects[i+1]);
                            fclose(f);}
                    }
                    if(GetEnvironmentVariableA("GENERALS_SALVAGE_VICTORY_TEST",nullptr,0)){
                        // Only a disposable load-only test world is modified.
                        extern void operationSalvageTriggerVictory();
                        TheVictoryConditions->UPDATE();operationSalvageTriggerVictory();
                        const bool premature=TheScriptEngine->isGameEnding();
                        unsigned destroyed=0;
                        for(Object *o=TheGameLogic->getFirstObject();o;){
                            Object *next=o->getNextObject();
                            const Player *p=o->getControllingPlayer();
                            if(p && p->isPlayableSide() && p->getPlayerType()==PLAYER_COMPUTER &&
                               !o->isEffectivelyDead() && !o->isDestroyed()){
                                TheGameLogic->destroyObject(o);++destroyed;
                            }
                            o=next;
                        }
                        TheVictoryConditions->UPDATE();operationSalvageTriggerVictory();
                        bool victorious=false;
                        for(Int i=0;i<ThePlayerList->getPlayerCount();++i){
                            Player *p=ThePlayerList->getNthPlayer(i);
                            if(operationSalvageParticipant(p) && TheVictoryConditions->hasAchievedVictory(p))victorious=true;
                        }
                        fprintf(result,"SALVAGE_VICTORY_QA %s premature=%d final_enemy_objects=%u victorious=%d ending=%d\n",
                            !premature && destroyed && victorious && TheScriptEngine->isGameEnding()?"PASS":"FAIL",
                            (int)premature,destroyed,(int)victorious,(int)TheScriptEngine->isGameEnding());
                    }
                    if(GetEnvironmentVariableA("GENERALS_SALVAGE_SAVE_ANGLE_TEST",nullptr,0)){
                        // Isolated regression: construct a heading whose matrix round-trip is
                        // not exact, then use the real host checkpoint serialization path.
                        Object *probe=nullptr;
                        for(Object *o=TheGameLogic->getFirstObject();o;o=o->getNextObject()){
                            if(o->isContained() && o->isKindOf(KINDOF_INFANTRY) && !o->isEffectivelyDead()){
                                probe=o;break;
                            }
                        }
                        if(probe){
                            const Real original=probe->getOrientation();
                            bool roundTripDiff=false;
                            for(unsigned i=1;i<=512;++i){
                                probe->setOrientation(original+(Real)i*0.000013f);
                                const Real angle=probe->getOrientation(),derived=probe->getTransformMatrix()->Get_Z_Rotation();
                                if(memcmp(&angle,&derived,sizeof(angle))!=0){roundTripDiff=true;break;}
                            }
                            const unsigned id=(unsigned)probe->getID();
                            const Real angle=probe->getOrientation();
                            const Matrix3D matrix=*probe->getTransformMatrix();
                            const unsigned crc=TheGameLogic->getCRC(CRC_RECALC),rng=GetGameLogicRandomSeedCRC();
                            const unsigned counter=(unsigned)TheGameLogic->getObjectIDCounter();
                            std::vector<unsigned char> bytes;
                            SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER","1");
                            const AsciiString name("orientation-regression.sav");
                            const bool captured=TheGameState->capturePrivateCheckpoint(name,bytes,RECOVERY_LIMIT);
                            SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER",nullptr);
                            const Real after=probe->getOrientation();
                            bool unchanged=memcmp(&angle,&after,sizeof(angle))==0 &&
                                memcmp(&matrix,probe->getTransformMatrix(),sizeof(matrix))==0 &&
                                crc==TheGameLogic->getCRC(CRC_RECALC) && rng==GetGameLogicRandomSeedCRC() &&
                                counter==(unsigned)TheGameLogic->getObjectIDCounter();
                            unsigned bits=0,afterBits=0;
                            memcpy(&bits,&angle,sizeof(bits));memcpy(&afterBits,&after,sizeof(afterBits));
                            bool written=false;
                            if(captured){
                                FILE *out=fopen(TheGameState->getFilePathInSaveDirectory(name).str(),"wb");
                                if(out){written=fwrite(bytes.data(),1,bytes.size(),out)==bytes.size();written=fclose(out)==0 && written;}
                            }
                            fprintf(result,"SAVE_ANGLE_QA %s id=%u original=%08X after=%08X crc=%08X rng=%08X roundtrip_diff=%d unchanged=%d captured=%d\n",
                                roundTripDiff && unchanged && written?"PASS":"FAIL",id,bits,afterBits,crc,rng,
                                (int)roundTripDiff,(int)unchanged,(int)written);
                        }else fprintf(result,"SAVE_ANGLE_QA FAIL no_contained_infantry\n");
                    }
                    if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LOAD_RESAVE",nullptr,0)){
                        SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER","1");
                        const SaveResult saved=TheGameState->saveGame(AsciiString("probe-restored.sav"),UnicodeString(L"Restored probe"),SAVE_FILE_TYPE_NORMAL);
                        SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER",nullptr);
                        fprintf(result,"LOAD_RESAVE code=%d\n",(int)saved.saveCode);
                    }
                }else fprintf(result,"LOAD_ONLY_FAILED code=%d\n",(int)loaded);
                fclose(result);
            }
            TheGameEngine->setQuitting(TRUE);
            return;
        }
        char *end = nullptr;
        const unsigned long targetFrame = strtoul(frameText, &end, 10);
        if (*end != 0 || targetFrame == 0 || currentFrame < targetFrame) return;

        if (native)
        {
            if (!injected && currentFrame==targetFrame && !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_KEYFAULT",nullptr,0))
            {
                injected=true;
                // Test an ID high-water mark larger than the highest live object.
                // Every independent peer advances the counter before injecting the fault.
                char gapText[16]={};
                if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_OBJECT_ID_GAP",gapText,sizeof(gapText))){
                    char *gapEnd=nullptr;unsigned long gap=strtoul(gapText,&gapEnd,10);
                    const ObjectID oldCounter=TheGameLogic->getObjectIDCounter();
                    if(*gapEnd || gap>100000 || oldCounter<=INVALID_ID || (unsigned)oldCounter>0x7fffffffu-gap) throw 1;
                    if(gap){
                        const ObjectID next=(ObjectID)((unsigned)oldCounter+gap);
                        TheGameLogic->setObjectIDCounter(next);
                        char trace[128];snprintf(trace,sizeof(trace),"TEST_OBJECT_ID_GAP old=%u next=%u",(unsigned)oldCounter,(unsigned)next);
                        checkpointTrace(trace);
                    }
                }
                char role[16]={};
                GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PEER_ROLE",role,sizeof(role));
                char slotText[16]={}, faultText[16]={};
                GetEnvironmentVariableA("GENERALS_RESYNC_TEST_SLOT",slotText,sizeof(slotText));
                GetEnvironmentVariableA("GENERALS_RESYNC_TEST_FAULT_SLOT",faultText,sizeof(faultText));
                char maskText[16]={};
                const DWORD maskLen=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_FAULT_MASK",maskText,sizeof(maskText));
                const int slot=atoi(slotText);
                bool selected=!faultText[0] || atoi(faultText)==slot;
                if(maskLen && maskLen<sizeof(maskText)){
                    char *end=nullptr;unsigned long mask=strtoul(maskText,&end,10);
                    selected=!*end && mask>0 && mask<256 && slot>=0 && slot<MAX_SLOTS && (mask&(1u<<slot));
                }
                if ((strcmp(role,"client")==0 || (strcmp(role,"host")==0 && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_ALLOW_HOST_FAULT",nullptr,0))) && selected)
                {
                    unsigned objectCount=0;
                    for(Object *obj=TheGameLogic->getFirstObject();obj;obj=obj->getNextObject())++objectCount;
                    char audit[128];
                    snprintf(audit,sizeof(audit),"NATIVE_LATE_GAME_AUDIT frame=%u objects=%u",currentFrame,objectCount);
                    checkpointTrace(audit);
                    const UnsignedInt prior=TheGameLogic->getCRC(CRC_RECALC);
                    if (GetEnvironmentVariableA("GENERALS_RESYNC_TEST_FAULT_PLAYER",nullptr,0))
                        ThePlayerList->getLocalPlayer()->addSciencePurchasePoints(1);
                    else
                    {
                        GameLogicRandomState damaged=GetGameLogicRandomState();
                        damaged.seed[0]^=0x80000001u;
                        RestoreGameLogicRandomState(damaged);
                    }
                    char line[128];
                    snprintf(line,sizeof(line),"NATIVE_FAULT_INJECTED frame=%u before=%08X after=%08X",currentFrame,prior,TheGameLogic->getCRC(CRC_RECALC));
                    checkpointTrace(line);
                }
            }
            if (!privateTestRecoveryDone && !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_REQUESTED",nullptr,0)) return;
            SetEnvironmentVariableA("GENERALS_RESYNC_TEST_RECOVERY_REQUESTED",nullptr);
        }
        unsigned long followFrames = 0;
        const DWORD followLen = GetEnvironmentVariableA("GENERALS_RESYNC_TEST_FOLLOW", followText, sizeof(followText));
        if (followLen && followLen < sizeof(followText))
        {
            followFrames = strtoul(followText, &end, 10);
            if (*end != 0 || followFrames > 10000) followFrames = 0;
        }
        baseline = GetEnvironmentVariableA("GENERALS_RESYNC_TEST_BASELINE", nullptr, 0) != 0;
        attempted = true;
        FILE *result = fopen(resultPath.str(), privateTestRecoveryDone?"a":"w");
        if (!result) { TheGameEngine->setQuitting(TRUE); return; }
        if (!native && currentFrame != targetFrame)
        {
            fprintf(result,"CHECKPOINT_FRAME_SKIPPED target=%lu actual=%u\n",targetFrame,(unsigned int)currentFrame);
            fclose(result);
            TheGameEngine->setQuitting(TRUE);
            return;
        }
        if (native && !privateTestRecoveryDone) fprintf(result,"NATIVE_CRC_MISMATCH_DETECTED frame=%u\n",currentFrame);
        const UnsignedInt before = checkpointCRC("before");
        const UnsignedInt rngBefore = GetGameLogicRandomSeedCRC();
        fprintf(result, "before frame=%u crc=%08X rng=%08X\n",
            (unsigned int)currentFrame, (unsigned int)before, (unsigned int)rngBefore);
        fflush(result);

        char peerRole[16];
        const DWORD peerLen = GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PEER_ROLE",peerRole,sizeof(peerRole));
        bool pass = baseline;
        if (privateTestRecoveryDone) pass=privateTestRecoveryPassed;
        else
        if (!baseline && peerLen && peerLen < sizeof(peerRole))
        {
            try { pass = checkpointPeerRecovery(result,peerRole,currentFrame,before,rngBefore); }
            catch (...) { pass = false; fprintf(result,"LIVE_RECOVERY_EXCEPTION\n"); }
            fprintf(result,"%s\n",pass ? "LIVE_RECOVERY_PASS" : "LIVE_RECOVERY_FAILED");
        }
        else
        if (baseline)
            fprintf(result, "BASELINE_READY\n");
        else try
        {
            const SaveResult saved = TheGameState->saveGame("resync-checkpoint.sav",
                UnicodeString(L"Resync checkpoint probe"), SAVE_FILE_TYPE_NORMAL);
            if (saved.saveCode != SC_OK)
                fprintf(result, "SAVE_FAILED code=%d\n", (int)saved.saveCode);
            else
            {
                const UnsignedInt afterSave = checkpointCRC("after-save");
                fprintf(result, "after_save crc=%08X\n", (unsigned int)afterSave);
                fflush(result);
                AvailableGameInfo loadInfo;
                loadInfo.filename = saved.filename;
                loadInfo.saveGameInfo = *TheGameState->getSaveGameInfo();
                loadInfo.next = nullptr;
                loadInfo.prev = nullptr;
                const SaveCode loaded = TheGameState->loadGame(loadInfo);
                if (loaded != SC_OK)
                    fprintf(result, "LOAD_FAILED code=%d\n", (int)loaded);
                else
                {
                    const UnsignedInt restoredFrame = TheGameLogic->getFrame();
                    const UnsignedInt afterLoad = checkpointCRC("after-load");
                    const UnsignedInt rngAfter = GetGameLogicRandomSeedCRC();
                    fprintf(result,"after_load frame=%u crc=%08X rng=%08X\n",
                        (unsigned int)restoredFrame,(unsigned int)afterLoad,(unsigned int)rngAfter);
                    // There is no fallback RNG restore here. The transferred save itself must restore it.
                    pass = currentFrame == restoredFrame && before == afterSave &&
                           before == afterLoad && rngBefore == rngAfter;
                    fprintf(result,"%s\n",pass ? "ROUNDTRIP_PASS" : "ROUNDTRIP_DIVERGED");
                }
            }
        }
        catch (...)
        {
            fprintf(result, "ROUNDTRIP_EXCEPTION\n");
        }
        fclose(result);
        if (!pass || followFrames == 0)
        {
            TheGameEngine->setQuitting(TRUE);
            return;
        }
        finalFrame = currentFrame + (UnsignedInt)followFrames;
        lastFrame = currentFrame - 1;
        following = true;
    }

    if (following && currentFrame > lastFrame)
    {
        FILE *frames = fopen(framesPath.str(), "a");
        if (!frames || currentFrame != lastFrame + 1 || currentFrame > finalFrame)
        {
            if (frames) fclose(frames);
            FILE *result = fopen(resultPath.str(),"a");
            if (result) { fprintf(result,"FOLLOWUP_FRAME_ERROR last=%u current=%u\n",
                (unsigned int)lastFrame,(unsigned int)currentFrame); fclose(result); }
            following = false;
            TheGameEngine->setQuitting(TRUE);
            return;
        }
        char traceFrame[32];
        const DWORD traceLen = GetEnvironmentVariableA("GENERALS_RESYNC_TEST_TRACE_FRAME", traceFrame, sizeof(traceFrame));
        const bool traceNow = traceLen && traceLen < sizeof(traceFrame) &&
            strtoul(traceFrame, nullptr, 10) == currentFrame;
        const UnsignedInt crc = traceNow ? checkpointCRC("follow-frame") : TheGameLogic->getCRC(CRC_RECALC);
        fprintf(frames,"%u %08X %08X\n",(unsigned int)currentFrame,
            (unsigned int)crc,(unsigned int)GetGameLogicRandomSeedCRC());
        fclose(frames);
        lastFrame = currentFrame;
        if (lastFrame == finalFrame)
        {
            FILE *result = fopen(resultPath.str(),"a");
            if (result) {
                if(!TheGlobalData->m_headless && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_TINT_RESTORE",nullptr,0)){
                    const RGBColor grey={-0.5f,-0.5f,-0.5f};
                    for(Drawable *d=TheGameClient->firstDrawable();d;d=d->getNextDrawable()){
                        Object *o=d->getObject();TintEnvelope *env=d->getColorTintEnvelope();
                        if(!o || !o->isKindOf(KINDOF_VEHICLE) || !env)continue;
                        const Vector3 *tint=d->getTintColor();
                        fprintf(result,"TINT_FOLLOWUP object=%u disabled=%d flag=%d pending=%d effective=%d color=%.3f,%.3f,%.3f\n",
                            (unsigned)o->getID(),o->isDisabled(),d->testTintStatus(TINT_STATUS_DISABLED),
                            env->hasPendingStatusTint(grey),tint!=nullptr,tint?tint->X:0.0f,tint?tint->Y:0.0f,tint?tint->Z:0.0f);
                    }
                }
                fprintf(result,"FOLLOWUP_COMPLETE frame=%u\n",(unsigned int)lastFrame); fclose(result);
            }
            following = false;
            if(native && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_FINISH_SIGNAL",nullptr,0))
                privateFixtureWaitingForFinish=true;
            else
                TheGameEngine->setQuitting(TRUE);
        }
    }
}

static bool privateGuiLiveTrial()
{
    return GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) &&
           GetEnvironmentVariableA("GENERALS_RESYNC_TEST_GUI_PLAY",nullptr,0) &&
           GetEnvironmentVariableA("GENERALS_RESYNC_TEST_COMPAT_LOBBY",nullptr,0) &&
           !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0);
}

// Record independent per-frame signatures only after ordinary recovery succeeds.
static void privateGuiRecoveryObserver()
{
    if(!privateGuiLiveTrial() || !privateLastSuccessfulRecovery ||
       !TheNetwork || !TheGameLogic->isInGame() || TheGameLogic->isInShellGame())return;
    static UnsignedInt start=0,last=0,count=0;
    if(start!=privateLastSuccessfulRecovery){start=privateLastSuccessfulRecovery;last=0;count=0;}
    const UnsignedInt frame=TheGameLogic->getFrame();
    if(count>=301 || frame==last)return;
    AsciiString path=TheGlobalData->getPath_UserData();path.concat("gui-recovery-frames.txt");
    FILE *f=fopen(path.str(),count?"a":"w");if(!f)return;
    if((count==0 && frame!=start) || (count!=0 && frame!=last+1)){
        fprintf(f,"GUI_RECOVERY_FRAME_GAP start=%u previous=%u next=%u\n",start,last,frame);
        fclose(f);TheGameEngine->setQuitting(TRUE);return;
    }
    fprintf(f,"frame=%u crc=%08X rng=%08X counter=%u\n",frame,
        TheGameLogic->getCRC(CRC_RECALC),GetGameLogicRandomSeedCRC(),
        (unsigned)TheGameLogic->getObjectIDCounter());
    last=frame;++count;
    if(count==301)fprintf(f,"GUI_RECOVERY_301_FRAMES_COMPLETE\n");
    fclose(f);
}

static void runPrivateLanGuiSmoke()
{
    if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_REJOIN_MATCH",nullptr,0) ||
        GetEnvironmentVariableA("GENERALS_RESYNC_TEST_REJOIN_MENU_CLICK",nullptr,0))return;
    const bool compatTest=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_COMPAT_LOBBY",nullptr,0)!=0;
    const bool guiPlay=privateGuiLiveTrial();
    const bool cameraOptionsTest=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_CAMERA_OPTIONS",nullptr,0)!=0;
    if(!compatTest && !cameraOptionsTest && !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_GUI_LOBBY",nullptr,0)) return;
    if(
       TheGlobalData->m_headless || !TheShell || !TheWindowManager) return;
    static int stage=0;
    static DWORD last=0;
    char slotText[16]={},countText[16]={};
    if(compatTest){GetEnvironmentVariableA("GENERALS_RESYNC_TEST_SLOT",slotText,sizeof(slotText));GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PLAYERS",countText,sizeof(countText));}
    int testSlot=atoi(slotText),testCount=atoi(countText);
    auto testWrite=[](const char *name,const char *line){
        AsciiString path=TheGlobalData->getPath_UserData();path.concat(name);
        FILE *f=fopen(path.str(),"w");if(f){fprintf(f,"%s\n",line);fclose(f);}
    };
    if(GetTickCount()-last<700) return;
    GameWindow *main=TheWindowManager->winGetWindowFromId(nullptr,TheNameKeyGenerator->nameToKey("MainMenu.wnd:MainMenuParent"));
    GameWindow *lobby=TheWindowManager->winGetWindowFromId(nullptr,TheNameKeyGenerator->nameToKey("LanLobbyMenu.wnd:LanLobbyMenuParent"));
    GameWindow *options=TheWindowManager->winGetWindowFromId(nullptr,TheNameKeyGenerator->nameToKey("LanGameOptionsMenu.wnd:LanGameOptionsMenuParent"));
    static DWORD lastTrace=0;
    if(GetTickCount()-lastTrace>2000)
    {
        lastTrace=GetTickCount();
        AsciiString path=TheGlobalData->getPath_UserData(); path.concat("gui-lobby-trace.txt");
        FILE *file=fopen(path.str(),"a");
        if(file){fprintf(file,"stage=%d main=%d lobby=%d options=%d lan=%d\n",stage,main!=nullptr,lobby!=nullptr,options!=nullptr,TheLAN!=nullptr);fclose(file);}
    }
    if(cameraOptionsTest)
    {
        if(stage==0 && main && !TheWindowManager->isHidden(main))
        {
            GameWindow *button=TheWindowManager->winGetWindowFromId(main,NAMEKEY("MainMenu.wnd:ButtonOptions"));
            if(!button)return;
            TheWindowManager->winSendSystemMsg(main,GBM_SELECTED,(WindowMsgData)button,button->winGetWindowId());
            stage=1;last=GetTickCount();return;
        }
        GameWindow *menu=TheWindowManager->winGetWindowFromId(nullptr,NAMEKEY("OptionsMenu.wnd:OptionsMenuParent"));
        if(stage==1 && menu && !TheWindowManager->isHidden(menu))
        {
            GameWindow *combo=TheWindowManager->winGetWindowFromId(menu,NAMEKEY("OptionsMenu.wnd:CameraHeightDropdown"));
            GameWindow *accept=TheWindowManager->winGetWindowFromId(menu,NAMEKEY("OptionsMenu.wnd:ButtonAccept"));
            if(!combo || !accept){testWrite("camera-options-test.txt","CAMERA_OPTIONS_CONTROL_MISSING");stage=3;return;}
            Int selected=-1;GadgetComboBoxGetSelectedPos(combo,&selected);
            char cameraMode[16]={}; GetEnvironmentVariableA("GENERALS_RESYNC_TEST_CAMERA_OPTIONS",cameraMode,sizeof(cameraMode)); const bool verifyOnly=strcmp(cameraMode,"verify")==0; if(selected!=(verifyOnly?6:0) || GadgetComboBoxGetLength(combo)!=7){testWrite("camera-options-test.txt","CAMERA_OPTIONS_DEFAULT_FAILED");stage=3;return;}
            if(verifyOnly){testWrite("camera-options-test.txt","CAMERA_OPTIONS_RESTART_PASS");stage=5;return;}
            GadgetComboBoxSetSelectedPos(combo,6);
            stage=2; last=GetTickCount();return;
        }
        if(stage==2 && menu && GetTickCount()-last>3000)
        {
            GameWindow *accept=TheWindowManager->winGetWindowFromId(menu,NAMEKEY("OptionsMenu.wnd:ButtonAccept"));
            if(!accept)return;
            TheWindowManager->winSendSystemMsg(menu,GBM_SELECTED,(WindowMsgData)accept,accept->winGetWindowId());
            if(getLocalCameraHeight()!=800){testWrite("camera-options-test.txt","CAMERA_OPTIONS_SAVE_FAILED");stage=5;return;}
            stage=3;last=GetTickCount();return;
        }
        if(stage==3 && main && !TheWindowManager->isHidden(main))
        {
            GameWindow *button=TheWindowManager->winGetWindowFromId(main,NAMEKEY("MainMenu.wnd:ButtonOptions"));
            if(!button)return;
            TheWindowManager->winSendSystemMsg(main,GBM_SELECTED,(WindowMsgData)button,button->winGetWindowId());
            stage=4;last=GetTickCount();return;
        }
        if(stage==4 && menu && !TheWindowManager->isHidden(menu))
        {
            GameWindow *combo=TheWindowManager->winGetWindowFromId(menu,NAMEKEY("OptionsMenu.wnd:CameraHeightDropdown"));
            Int selected=-1;if(combo)GadgetComboBoxGetSelectedPos(combo,&selected);
            testWrite("camera-options-test.txt",selected==6?"CAMERA_OPTIONS_PASS":"CAMERA_OPTIONS_REOPEN_FAILED");stage=5;
        }
        return;
    }
    if(stage==0 && main && !TheWindowManager->isHidden(main))
    {
        if(compatTest){
            TheWritableGlobalData->m_defaultIP=0x7f000001u+testSlot;
            char cameraHeight[40];
            snprintf(cameraHeight,sizeof(cameraHeight),"%.1f",(double)getEffectiveCameraHeight());
            testWrite("compat-camera-height.txt",cameraHeight);
        }
        GameWindow *button=TheWindowManager->winGetWindowFromId(main,TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonMultiplayer"));
        if(!button) return;
        TheWindowManager->winSendSystemMsg(main,GBM_SELECTED,(WindowMsgData)button,button->winGetWindowId());
        stage=1; last=GetTickCount();
    }
    else if(stage==1 && main && !lobby && GetTickCount()-last>2500)
    {
        GameWindow *button=TheWindowManager->winGetWindowFromId(main,TheNameKeyGenerator->nameToKey("MainMenu.wnd:ButtonNetwork"));
        if(button) TheWindowManager->winSendSystemMsg(main,GBM_SELECTED,(WindowMsgData)button,button->winGetWindowId());
        last=GetTickCount();
    }
    else if(stage==1 && lobby && TheLAN && !TheWindowManager->isHidden(lobby))
    {
        if(compatTest){
            UnicodeString name;name.format(L"Compat%d",testSlot);TheLAN->RequestSetName(name);
            if(testSlot==0)TheLAN->RequestGameCreate(L"CompatHost",TRUE);
            else TheLAN->RequestGameJoinDirectConnect(0x7f000001u);
        }else TheLAN->RequestGameCreate(L"",FALSE);
        stage=2; last=GetTickCount();
    }
    else if(stage==2 && options && !TheWindowManager->isHidden(options))
    {
        if(compatTest){
            auto game=TheLAN->GetMyGame();
            if(!game)return;
            if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO_LOBBY_KEY",nullptr,0)){
                extern bool privateLanLobbyOptedIn();
                char skip[16]={};
                bool optOut=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO_LOBBY_OPTOUT_SLOT",skip,sizeof(skip)) && atoi(skip)==testSlot;
                if(!optOut && !privateLanLobbyOptedIn()){
                    GameWindow *toggle=TheWindowManager->winGetWindowFromId(options,TheNameKeyGenerator->nameToKey("LanGameOptionsMenu.wnd:PrivateResyncToggle"));
                    if(!toggle)return;
                    GadgetCheckBoxToggle(toggle);
                    if(!GadgetCheckBoxIsChecked(toggle)){testWrite("gui-live-setup-error.txt","AUTO_KEY_CHECKBOX_NOT_CHECKED");stage=7;return;}
                }
                if(privateLanLobbyOptedIn()==optOut||GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_TOKEN",nullptr,0)){
                    testWrite("gui-live-setup-error.txt","AUTO_KEY_OPT_IN_FAILED");stage=7;return;
                }
                testWrite("gui-auto-key-opt-in.txt",optOut?"OPTED_OUT":"OPTED_IN_NO_KEY");
            }
            if(testSlot==0){
                if(GetEnvironmentVariableA("GENERALS_SALVAGE_SOLO_LAN_QA",nullptr,0))
                {
                    GameWindow *soloToggle=TheWindowManager->winGetWindowFromId(options,NAMEKEY("LanGameOptionsMenu.wnd:SalvageSoloToggle"));
                    if(!soloToggle || !soloToggle->winGetEnabled())
                    {testWrite("gui-live-setup-error.txt","SALVAGE_SOLO_CHECKBOX_MISSING");stage=7;return;}
                    GameWindow *fog=TheWindowManager->winGetWindowFromId(options,NAMEKEY("LanGameOptionsMenu.wnd:CheckboxLimitSuperweapons"));
                    GameWindow *aiMoney=TheWindowManager->winGetWindowFromId(options,NAMEKEY("LanGameOptionsMenu.wnd:UnlimitedAIMoneyToggle"));
                    Int sx=0,sy=0,sw=0,sh=0,fx=0,fy=0,fw=0,fh=0,ax=0,ay=0;
                    if(!fog || !aiMoney)
                    {testWrite("gui-live-setup-error.txt","SALVAGE_OPTION_CHECKBOX_MISSING");stage=7;return;}
                    soloToggle->winGetPosition(&sx,&sy);soloToggle->winGetSize(&sw,&sh);
                    fog->winGetPosition(&fx,&fy);fog->winGetSize(&fw,&fh);
                    aiMoney->winGetPosition(&ax,&ay);
                    if(sy!=fy || fy!=ay || sx+sw>fx || fx+fw>ax)
                    {testWrite("gui-live-setup-error.txt","SALVAGE_OPTION_ALIGNMENT_FAILED");stage=7;return;}
                    testWrite("salvage-option-alignment.txt","SALVAGE_OPTION_ALIGNMENT_PASS");
                    if(!GadgetCheckBoxIsChecked(soloToggle))GadgetCheckBoxToggle(soloToggle);
                    if(!game->getSalvageSoloMode())
                    {testWrite("gui-live-setup-error.txt","SALVAGE_SOLO_CHECKBOX_FAILED");stage=7;return;}
                }
                if(GetEnvironmentVariableA("GENERALS_SALVAGE_USA05_LAN_TEST",nullptr,0)){
                    extern bool privateLanLobbyOptedIn();
                    char mapPath[128] = {};
                    if (GetEnvironmentVariableA("GENERALS_SALVAGE_TEST_BATTLEFIELD", mapPath, sizeof(mapPath)))
                    {
                        AsciiString key(mapPath);
                        key.toLower();
                        const auto entry = TheMapCache->find(key);
                        if (!findSalvageBattlefield(key) || entry == TheMapCache->end())
                        {
                            testWrite("gui-live-setup-error.txt", "SALVAGE_BATTLEFIELD_MISSING");
                            stage = 7;
                            return;
                        }
                        game->setMap(AsciiString(mapPath));
                        game->setMapCRC(entry->second.m_CRC);
                        game->setMapSize(entry->second.m_filesize);
                        game->getSlot(0)->setMapAvailability(true);
                    }
                    auto *ai=game->getLANSlot(3);
                    // Test the actual host-only army dropdown, not a direct slot mutation.
                    char requested[32]={};
                    if(GetEnvironmentVariableA("GENERALS_SALVAGE_TEST_ENEMY_FACTION",requested,sizeof(requested)))
                    {
                        const Int choice=strcmp(requested,"USA")==0?0:strcmp(requested,"China")==0?1:strcmp(requested,"GLA")==0?2:-1;
                        GameWindow *combo=TheWindowManager->winGetWindowFromId(options,NAMEKEY("LanGameOptionsMenu.wnd:ComboBoxPlayerTemplate3"));
                        if(choice<0 || !combo || !combo->winGetEnabled() || GadgetComboBoxGetLength(combo)!=3)
                        {testWrite("gui-live-setup-error.txt","SALVAGE_ARMY_SELECTOR_MISSING");stage=7;return;}
                        GadgetComboBoxSetSelectedPos(combo,choice);
                        TheWindowManager->winSendSystemMsg(options,GCM_SELECTED,(WindowMsgData)combo,combo->winGetWindowId());
                        const Int expected=(Int)GadgetComboBoxGetItemData(combo,choice);
                        if(ai->getPlayerTemplate()!=expected)
                        {testWrite("gui-live-setup-error.txt","SALVAGE_ARMY_SELECTION_FAILED");stage=7;return;}
                        testWrite("salvage-army-selection.txt",requested);
                    }
                    int factionIndex=ai->getPlayerTemplate();
                    const PlayerTemplate *pt=factionIndex>=0?ThePlayerTemplateStore->getNthPlayerTemplate(factionIndex):nullptr;
                    bool valid=(mapPath[0] ? game->getMap().compareNoCase(mapPath)==0 :
                        game->getMap().compareNoCase(salvageBattlefields[0].path)==0) &&
                        game->getStartingCash().countMoney()==0 &&
                        game->getSuperweaponRestriction()==SUPERWEAPON_RESTRICTION_NONE &&
                        game->getCameraHeight()==700 && privateLanLobbyOptedIn() &&
                        ai->getState()==SLOT_BRUTAL_AI && ai->getTeamNumber()==1 &&
                        pt && (pt->getName().compareNoCase("FactionAmerica")==0 ||
                            pt->getName().compareNoCase("FactionChina")==0 || pt->getName().compareNoCase("FactionGLA")==0);
                    for(int n=0;n<3;++n){
                        auto *slot=game->getLANSlot(n);
                        valid=valid && (slot->isHuman()?slot->getTeamNumber()==0:slot->getState()==SLOT_OPEN);
                    }
                    for(int n=4;n<MAX_SLOTS;++n)valid=valid && game->getLANSlot(n)->getState()==SLOT_CLOSED;
                    if(!valid){testWrite("gui-live-setup-error.txt","SALVAGE_FIXED_LOBBY_INVALID");stage=7;return;}
                    testWrite("salvage-fixed-lobby.txt","SALVAGE_FIXED_LOBBY_PASS");
                }else{
                for(int n=1;n<testCount;++n)if(!game->getLANSlot(n)->isHuman())game->getLANSlot(n)->setState(SLOT_OPEN);
                char aiText[16]={};GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LOBBY_AI_PLAYERS",aiText,sizeof(aiText));
                const int aiCount=atoi(aiText);
                if(aiCount<0 || testCount+aiCount>MAX_SLOTS){testWrite("gui-live-setup-error.txt","INVALID_TEST_AI_COUNT");stage=7;return;}
                for(int n=testCount;n<testCount+aiCount;++n)game->getLANSlot(n)->setState(SLOT_BRUTAL_AI);
                if (GetEnvironmentVariableA("GENERALS_SALVAGE_MAP_TEST", nullptr, 0))
                {
                    AsciiString path=TheMapCache->getUserMapDir();
                    path.concat("\\operation_salvage\\operation_salvage.map");
                    game->setMap(path);
                }
                else game->setMap(AsciiString("Maps\\Twilight Flame\\Twilight Flame.map"));
                if (GetEnvironmentVariableA("GENERALS_SALVAGE_TEST", nullptr, 0) || GetEnvironmentVariableA("GENERALS_SALVAGE_USA05_LAN_TEST",nullptr,0))
                {
                    for (int n=0; n<testCount; ++n) game->getLANSlot(n)->setTeamNumber(0);
                    for (int n=testCount; n<testCount+aiCount; ++n) game->getLANSlot(n)->setTeamNumber(1);
                }
                }
                if(guiPlay){
                    AsciiString mapKey=game->getMap();
                    mapKey.toLower();
                    if(!TheMapCache){testWrite("gui-live-setup-error.txt","MAP_CACHE_MISSING");stage=7;return;}
                    const auto it=TheMapCache->find(mapKey);
                    if(it==TheMapCache->end()){testWrite("gui-live-setup-error.txt","MAP_METADATA_MISSING");stage=7;return;}
                    game->getSlot(0)->setMapAvailability(true);
                    game->setMapCRC(it->second.m_CRC);
                    game->setMapSize(it->second.m_filesize);
                    game->resetStartSpots();
                }
                if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PICK_CHECKPOINT",nullptr,0) || GetEnvironmentVariableA("GENERALS_RESYNC_TEST_NATIVE_PICKER",nullptr,0)){
                    GameWindow *pick=TheWindowManager->winGetWindowFromId(options,TheNameKeyGenerator->nameToKey("LanGameOptionsMenu.wnd:PrivateCheckpointSelect"));
                    if(!pick || !pick->winGetEnabled()){testWrite("gui-live-setup-error.txt","CHECKPOINT_PICKER_MISSING");stage=7;return;}
                    TheWindowManager->winSendSystemMsg(options,GBM_SELECTED,(WindowMsgData)pick,pick->winGetWindowId());
                    extern bool privateLanLobbyCheckpointSelected();
                    if(!privateLanLobbyCheckpointSelected()){testWrite("gui-live-setup-error.txt","CHECKPOINT_PICKER_FAILED");stage=7;return;}
                    testWrite("gui-checkpoint-picker.txt","PICKER_SELECTED");
                }
                TheLAN->RequestGameOptions(GenerateGameOptionsString(),true);
                testWrite("compat-lobby-ready.txt","HOST_READY");
            }else testWrite("compat-lobby-ready.txt","GUEST_READY");
            stage=4;last=GetTickCount();return;
        }
        extern bool exercisePrivateLanLobbyControls();
        const bool ok=exercisePrivateLanLobbyControls();
        AsciiString path=TheGlobalData->getPath_UserData(); path.concat("gui-recovery-test.txt");
        FILE *file=fopen(path.str(),"w");
        if(file){fprintf(file,"%s\n",ok?"GUI_RECOVERY_TOGGLE_PASS":"GUI_RECOVERY_TOGGLE_FAILED");fclose(file);}
        stage=3;
    }
    else if(compatTest && stage==4 && TheLAN && TheLAN->GetMyGame()){
        auto game=TheLAN->GetMyGame();
        if(testSlot!=0){
            char optOutText[16]={};
            const bool autoKey=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO_LOBBY_KEY",nullptr,0)!=0;
            const bool optOut=autoKey && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO_LOBBY_OPTOUT_SLOT",optOutText,sizeof(optOutText)) && atoi(optOutText)==testSlot;
            extern bool privateLanLobbyHostRequiresOptIn();
            if(autoKey && !privateLanLobbyHostRequiresOptIn())return; // Wait for the host's advertised recovery requirement.
            if(optOut && guiPlay && options && !TheWindowManager->isHidden(options)){
                const int local=game->getLocalSlotNum();
                if(local<0 || game->getMap().isEmpty())return;
                GameWindow *button=TheWindowManager->winGetWindowFromId(options,TheNameKeyGenerator->nameToKey("LanGameOptionsMenu.wnd:ButtonStart"));
                if(!button)return;
                if((button->winGetStatus()&WIN_STATUS_ENABLED) || game->getSlot(local)->isAccepted()){
                    testWrite("gui-live-setup-error.txt","OPTOUT_ACCEPT_NOT_DISABLED");stage=7;return;
                }
                // Exercise all local entry points, including a direct system selection.
                TheWindowManager->winSendSystemMsg(options,GBM_SELECTED,(WindowMsgData)button,button->winGetWindowId());
                TheLAN->RequestAccept();
                extern bool privateLanLobbyOptedIn();
                extern bool privateLanLobbySetOptIn(bool);
                if(!privateLanLobbySetOptIn(true) || !privateLanLobbySetOptIn(false) || privateLanLobbyOptedIn()){
                    testWrite("gui-live-setup-error.txt","OPTOUT_ACCEPT_LOCKED_CONSENT");stage=7;return;
                }
                testWrite("gui-auto-key-accept-blocked.txt","ACCEPT_DISABLED_AND_REJECTED");
                stage=6;return;
            }
            if(!game->getMap().isEmpty()){
                if(!guiPlay)TheLAN->RequestAccept();
                else if(options && !TheWindowManager->isHidden(options)){
                    const int local=game->getLocalSlotNum();
                    if(local>=0 && !game->getSlot(local)->isAccepted()){
                        GameWindow *button=TheWindowManager->winGetWindowFromId(options,TheNameKeyGenerator->nameToKey("LanGameOptionsMenu.wnd:ButtonStart"));
                        if(button){
                            TheWindowManager->winSendSystemMsg(options,GBM_SELECTED,(WindowMsgData)button,button->winGetWindowId());
                            static bool consentTested=false;
                            if(!consentTested&&GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO_LOBBY_KEY",nullptr,0)){
                                extern bool privateLanLobbyOptedIn();
                                extern bool privateLanLobbySetOptIn(bool);
                                const bool before=privateLanLobbyOptedIn();
                                if(privateLanLobbySetOptIn(!before)||privateLanLobbyOptedIn()!=before){
                                    testWrite("gui-live-setup-error.txt","AUTO_KEY_CONSENT_CHANGED_AFTER_ACCEPT");stage=7;return;
                                }
                                testWrite("gui-auto-key-consent-locked.txt","LOCKED_AFTER_ACCEPT");
                                consentTested=true;
                            }
                        }
                    }
                }
            }
            last=GetTickCount();
        }else{
            int humans=0,ready=0,mapped=0;
            for(int n=0;n<MAX_SLOTS;++n)if(game->getSlot(n)->isHuman()){
                ++humans;if(n==0 || game->getSlot(n)->isAccepted())++ready;
                if(game->getSlot(n)->hasMap())++mapped;
            }
            char optOutText[16]={};
            const int optOut=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO_LOBBY_OPTOUT_SLOT",optOutText,sizeof(optOutText))?atoi(optOutText):-1;
            static DWORD blockedSince=0;
            if(guiPlay && optOut>0 && optOut<MAX_SLOTS && humans==testCount && ready==testCount-1 && !game->getSlot(optOut)->isAccepted()){
                if(!blockedSince)blockedSince=GetTickCount();
                if(GetTickCount()-blockedSince>=5000){
                    testWrite("compat-lobby-result.txt","ACCEPT_BLOCKED");stage=6;return;
                }
            }else blockedSince=0;
            if (humans==testCount && (GetEnvironmentVariableA("GENERALS_SALVAGE_TEST", nullptr, 0) || GetEnvironmentVariableA("GENERALS_SALVAGE_USA05_LAN_TEST",nullptr,0)))
            {
                bool changed=false;
                for(int n=0;n<MAX_SLOTS;++n)
                {
                    auto *slot=game->getLANSlot(n);
                    if (!slot->isOccupied()) continue;
                    const int team=slot->isHuman()?0:1;
                    if(slot->getTeamNumber()!=team){
                        if(GetEnvironmentVariableA("GENERALS_SALVAGE_USA05_LAN_TEST",nullptr,0)){
                            testWrite("gui-live-setup-error.txt","SALVAGE_TEAM_ASSIGNMENT_FAILED");stage=7;return;
                        }
                        slot->setTeamNumber(team);changed=true;
                    }
                    if ((GetEnvironmentVariableA("GENERALS_SALVAGE_MAP_TEST", nullptr, 0) || GetEnvironmentVariableA("GENERALS_SALVAGE_USA05_LAN_TEST",nullptr,0)) && slot->getStartPos()!=n)
                    {slot->setStartPos(n);changed=true;}
                    // Fixed USA05 lobby already contains the host's selected enemy faction.
                    if(slot->isAI() && GetEnvironmentVariableA("GENERALS_SALVAGE_USA05_LAN_TEST",nullptr,0))continue;
                    const char *faction = slot->isHuman()
                        ? (GetEnvironmentVariableA("GENERALS_SALVAGE_SOLO_LAN_QA",nullptr,0) ? "FactionGLA" : GetEnvironmentVariableA("GENERALS_SALVAGE_USA05_LAN_TEST",nullptr,0) && testCount==2 ?
                            (n==0?"FactionChina":"FactionGLA") : (n==0?"FactionAmerica":n==1?"FactionChina":"FactionGLA"))
                        : "FactionAmerica";
                    Int factionIndex=-1;
                    for(Int j=0;j<ThePlayerTemplateStore->getPlayerTemplateCount();++j)
                    {
                        const PlayerTemplate *pt=ThePlayerTemplateStore->getNthPlayerTemplate(j);
                        if(pt && pt->getName().compareNoCase(faction)==0){factionIndex=j;break;}
                    }
                    if(factionIndex>=0 && slot->getPlayerTemplate()!=factionIndex)
                    {slot->setPlayerTemplate(factionIndex);changed=true;}
                }
                if(changed){checkpointTrace("SALVAGE_TEST_TEAMS_ASSIGNED");TheLAN->RequestGameOptions(GenerateGameOptionsString(),true);last=GetTickCount();return;}
            }
            if(humans==testCount && ready==testCount){
                if(guiPlay && mapped!=testCount){testWrite("gui-live-map-ready.txt","WAITING_FOR_MAPS");return;}
                if(guiPlay)testWrite("gui-live-map-ready.txt","ALL_MAPS_AVAILABLE");
                extern bool privateLanLobbyStartCheck();
                if(!guiPlay){privateLanLobbyStartCheck();stage=5;}
                else if(options && !TheWindowManager->isHidden(options)){
                    GameWindow *button=TheWindowManager->winGetWindowFromId(options,TheNameKeyGenerator->nameToKey("LanGameOptionsMenu.wnd:ButtonStart"));
                    if(button){
                        TheWindowManager->winSendSystemMsg(options,GBM_SELECTED,(WindowMsgData)button,button->winGetWindowId());
                        stage=5;last=GetTickCount();
                    }
                }
            }
        }
    }
    else if(compatTest && stage==5){
        extern int privateLanLobbyCompatibilityStatus();
        extern bool privateLanLobbyFinalCheck();
        int result=privateLanLobbyCompatibilityStatus();
        if(result>=2){
            const bool passed=result==2 && privateLanLobbyFinalCheck();
            testWrite("compat-lobby-result.txt",passed?"COMPAT_PASS":"COMPAT_BLOCKED");
            if(guiPlay && passed){
                if(!options || TheWindowManager->isHidden(options))return;
                GameWindow *button=TheWindowManager->winGetWindowFromId(options,TheNameKeyGenerator->nameToKey("LanGameOptionsMenu.wnd:ButtonStart"));
                if(!button)return;
                TheWindowManager->winSendSystemMsg(options,GBM_SELECTED,(WindowMsgData)button,button->winGetWindowId());
                testWrite("gui-live-start-requested.txt","START_BUTTON_SELECTED");
            }
            stage=6;
        }
    }
}

static void privateReconnectSnapshotProbe(){
    extern unsigned privateLanTakeReconnectSnapshotRequest(bool);
    extern void privateLanPublishReconnectSnapshot(std::vector<unsigned char> &,unsigned,unsigned,unsigned,unsigned,bool);
    static unsigned lastFrame=0;static DWORD unchangedSince=0;
    const unsigned nowFrame=TheGameLogic?TheGameLogic->getFrame():0;
    if(lastFrame!=nowFrame || !unchangedSince){lastFrame=nowFrame;unchangedSince=GetTickCount();}
    const bool stalled=TheNetwork && nowFrame && !TheNetwork->isFrameDataReady() && GetTickCount()-unchangedSince>=750u;
    const unsigned slot=privateLanTakeReconnectSnapshotRequest(stalled);if(!slot)return;
    std::vector<unsigned char> bytes;unsigned frame=0,crc=0,rng=0,counter=0;bool ok=false;
    if(TheGameLogic && TheNetwork && TheGameState && privateDiagnosticsMatch() && !TheNetwork->sawCRCMismatch()){
        frame=TheGameLogic->getFrame();crc=TheGameLogic->getCRC(CRC_RECALC);
        rng=GetGameLogicRandomSeedCRC();counter=(unsigned)TheGameLogic->getObjectIDCounter();
        try{
            struct CaptureScope{
                CaptureScope(){SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER","1");}
                ~CaptureScope(){SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_XFER",nullptr);}
            } scope;
            CreateDirectoryA(TheGameState->getSaveDirectory().str(),nullptr);
            AsciiString name("private-live-rejoin-probe.sav");
            ok=frame && TheGameState->capturePrivateCheckpoint(name,bytes,RECOVERY_LIMIT) &&
                TheGameLogic->getFrame()==frame && TheGameLogic->getCRC(CRC_RECALC)==crc &&
                GetGameLogicRandomSeedCRC()==rng && (unsigned)TheGameLogic->getObjectIDCounter()==counter;
        }catch(...){ok=false;}
    }
    privateLanPublishReconnectSnapshot(bytes,frame,crc,rng,counter,ok);
}
// The custom menu music is entirely local, and never part of the simulation.
// Keep one stream alive over title, multiplayer lobby and menu transitions.
static void operationSalvageMenuMusic()
{
    static const bool enabled=std::getenv("GENERALS_SALVAGE_LAN_PREVIEW")!=nullptr;
    if(!enabled || !TheAudio || !TheGameLogic || !TheShell)return;
    static AudioHandle handle=0;
    static DWORD nextCheck=0;
    const auto *layout=TheShell->top();
    const bool menu=TheShell->isShellActive() && layout &&
        (!TheGameLogic->isInGame() || TheGameLogic->isInShellGame()) &&
        !std::strstr(layout->getFilename().str(),"ScoreScreen.wnd");
    if(!menu || !TheAudio->isOn(AudioAffect_Music))
    {
        if(handle>=AHSV_FirstHandle)TheAudio->removeAudioEvent(handle);
        handle=0;
        nextCheck=0;
        return;
    }
    const DWORD now=GetTickCount();
    if(nextCheck && (LONG)(now-nextCheck)<0)return;
    nextCheck=now+1000;
    if(handle>=AHSV_FirstHandle && TheAudio->isCurrentlyPlaying(handle))return;
    handle=0;
    AsciiString path=TheGlobalData->getPath_UserData();
    path.concat("SalvageMenuTheme.mp3");
    const DWORD attrs=GetFileAttributesA(path.str());
    if(attrs==INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY))return;
    const AsciiString name("SalvageMenuTheme");
    if(!TheAudio->findAudioEventInfo(name))
    {
        const AudioEventInfo *defaults=TheAudio->findAudioEventInfo("DefaultMusicTrack");
        if(!defaults)return;
        AudioEventInfo *info=TheAudio->newAudioEventInfo(name);
        *info=*defaults;
        info->m_audioName=name;
        info->m_filename="SalvageMenuTheme.mp3";
        info->m_soundType=AT_Music;
        info->m_control=AC_LOOP;
        info->m_loopCount=0;
    }
    TheAudio->removeAudioEvent(AHSV_StopTheMusic);
    AudioEventRTS event(name);
    handle=TheAudio->addAudioEvent(&event);
}

void GameEngine::update()
{
	static unsigned int traceUpdates = 0; if (++traceUpdates == 1 || traceUpdates % 300 == 0) { char line[256]; snprintf(line, sizeof(line), "update=%u frame=%u inGame=%d shell=%d replay=%d network=%d cameraPreference=%d cameraHeight=%.1f cameraX=%.1f cameraY=%.1f", traceUpdates, (unsigned int)TheGameLogic->getFrame(), (int)TheGameLogic->isInGame(), (int)TheGameLogic->isInShellGame(), (int)TheGameLogic->isInReplayGame(), TheNetwork != nullptr, getEffectiveCameraHeight(), TheTacticalView ? (double)TheTacticalView->getHeightAboveGround() : 0.0, TheTacticalView ? (double)TheTacticalView->getPosition().x : 0.0, TheTacticalView ? (double)TheTacticalView->getPosition().y : 0.0); checkpointTrace(line); }
    USE_PERF_TIMER(GameEngine_update)
	{
		{
			// VERIFY CRC needs to be in this code block.  Please to not pull TheGameLogic->update() inside this block.
			VERIFY_CRC

			TheRadar->UPDATE();

			/// @todo Move audio init, update, etc, into GameClient update

			operationSalvageMenuMusic();
			TheAudio->UPDATE();
			const auto clientStamp=operationSalvagePerfStamp();
			TheGameClient->UPDATE();
			operationSalvagePerfRecord(0,clientStamp);
			extern bool privateLanTestReconnectProof();
            privateLanTestReconnectProof(); // queue reconnect MSG_NEW_GAME before propagation
            extern void privateLanMenuReconnectPoll();
            privateLanMenuReconnectPoll();
            TheMessageStream->propagateMessages();
            runPrivateLanGuiSmoke();
            privateCompleteManualExport();
            privateFixtureFinishPoll();
            salvageTelemetryUpdate();
            privateLanDiagnostics();
            if(privateIntegratedRejoinProbe())return; extern bool privateLanAutoRejoinHold(); if(privateReconnectBootstrap.held || privateLanAutoRejoinHold())return; if(privateReconnectBootstrap.pending)checkpointTrace("REJOIN_BOOTSTRAP before network update");

			if (TheNetwork != nullptr)
			{
				const auto networkStamp=operationSalvagePerfStamp();
				TheNetwork->UPDATE();
				operationSalvagePerfRecord(1,networkStamp);
			}
            if(privateReconnectBootstrap.pending)checkpointTrace("REJOIN_BOOTSTRAP after network update"); privateReconnectSnapshotProbe();
		}

		// TheSuperHackers @info Ignores frozen time because the script engine needs updating in the logic update regardless.
		if (canUpdateGameLogic(FramePacer::IgnoreFrozenTime))
		{
			const auto logicStamp=operationSalvagePerfStamp();
			TheGameLogic->UPDATE();
			operationSalvagePerfRecord(2,logicStamp);
			const auto postStamp=operationSalvagePerfStamp();

			if (!TheFramePacer->isTimeFrozen())
			{
				TheGameClient->step();
			}
            if(privateReconnectBootstrapProbe())return; privateIntegratedRejoinTrace(); privateIntegratedRejoinMove(); privateSalvageObservation(); privateSalvageArtilleryProof(); privateSalvageSharedProductionProof(); privateSalvagePassengerExitProof(); privateSalvageCrewProof(); privateSalvageGarrisonDefenseProof();             privateSalvageVehicleCrateProof(); privateSalvageVehicleRankProof(); privateSalvageVehicleProof(); privateSalvageRadarProof(); privateSalvageInterruptProof(); privateSalvageSoloRescueProof(); privateSalvageMultiRescueProof(); privateSalvageBaseTrace(); privateSalvageEconomyProof(); privateSalvageOpeningProof(); privateSalvageProof(); if(privateFreshResumeProbe())return;
            if(privateSalvageRestartTick())return;
            if(privateLiveRebaseProbe())return;
            extern void privateSalvageTrainTick();
            privateUnlimitedAIMoneyTick();
            privateSalvageTrainTick();
            privatePeriodicCheckpoint();
            privateExportCheckpointAtBoundary();
            privateExportContinuationProbe();
            privateCheckpointCaptureProbe();
            privateJournalMoveProbe();
            if(privateHistoricalReplayProbe())return;
			runPrivateLanFaultProbe();
            runPrivateLanRecovery();
            privateGuiRecoveryObserver();
            runCheckpointRoundTripProbe();
			operationSalvagePerfRecord(3,postStamp);
		}
	}
}

// Horrible reference, but we really, really need to know if we are windowed.
extern bool DX8Wrapper_IsWindowed;
extern HWND ApplicationHWnd;

/** -----------------------------------------------------------------------------------------------
 * The "main loop" of the game engine. It will not return until the game exits.
 */
void GameEngine::execute()
{
#if defined(RTS_DEBUG)
	DWORD startTime = timeGetTime() / 1000;
#endif

	// pretty basic for now
	while( !m_quitting )
	{

		//if (TheGlobalData->m_vTune)
		{
#ifdef PERF_TIMERS
			PerfGather::resetAll();
#endif
		}

		{

#if defined(RTS_DEBUG)
			{
				// enter only if in benchmark mode
				if (TheGlobalData->m_benchmarkTimer > 0)
				{
					DWORD currentTime = timeGetTime() / 1000;
					if (TheGlobalData->m_benchmarkTimer < currentTime - startTime)
					{
						if (TheGameLogic->isInGame())
						{
							if (TheRecorder->getMode() == RECORDERMODETYPE_RECORD)
							{
								TheRecorder->stopRecording();
							}
							TheGameLogic->clearGameData();
						}
						TheGameEngine->setQuitting(TRUE);
					}
				}
			}
#endif

			{
				try
				{
					// compute a frame
					update();
				}
				catch (INIException e)
				{
					// Release CRASH doesn't return, so don't worry about executing additional code.
					if (e.mFailureMessage)
						RELEASE_CRASH((e.mFailureMessage));
					else
						RELEASE_CRASH(("Uncaught Exception in GameEngine::update"));
				}
				catch (...)
				{
					// try to save info off
					try
					{
						if (TheRecorder && TheRecorder->getMode() == RECORDERMODETYPE_RECORD && TheRecorder->isMultiplayer())
							TheRecorder->cleanUpReplayFile();
					}
					catch (...)
					{
					}
					RELEASE_CRASH(("Uncaught Exception in GameEngine::update"));
				}
			}

			const auto pacerStamp=operationSalvagePerfStamp();
			TheFramePacer->update();
			operationSalvagePerfRecord(4,pacerStamp);
		}

#ifdef PERF_TIMERS
		if (!m_quitting && TheGameLogic->isInGame() && !TheGameLogic->isInShellGame() && !TheGameLogic->isGamePaused())
		{
			PerfGather::dumpAll(TheGameLogic->getFrame());
			PerfGather::displayGraph(TheGameLogic->getFrame());
			PerfGather::resetAll();
		}
#endif

	}
}

/** -----------------------------------------------------------------------------------------------
	* Factory for the message stream
	*/
MessageStream *GameEngine::createMessageStream()
{
	// if you change this update the tools that use the engine systems
	// like GUIEdit, it creates a message stream to run in "test" mode
	return MSGNEW("GameEngineSubsystem") MessageStream;
}

//-------------------------------------------------------------------------------------------------
FileSystem *GameEngine::createFileSystem()
{
	return MSGNEW("GameEngineSubsystem") FileSystem;
}

//-------------------------------------------------------------------------------------------------
Bool GameEngine::isMultiplayerSession()
{
	return TheRecorder->isMultiplayer();
}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
#define CONVERT_EXEC1	"..\\Build\\nvdxt -list buildDDS.txt -dxt5 -full -outdir Art\\Textures > buildDDS.out"

void updateTGAtoDDS()
{
	// Here's the scoop. We're going to traverse through all of the files in the Art\Textures folder
	// and determine if there are any .tga files that are newer than associated .dds files. If there
	// are, then we will re-run the compression tool on them.

	File *fp = TheLocalFileSystem->openFile("buildDDS.txt", File::WRITE | File::CREATE | File::TRUNCATE | File::TEXT);
	if (!fp) {
		return;
	}

	FilenameList files;
	TheLocalFileSystem->getFileListInDirectory("Art\\Textures\\", "", "*.tga", files, TRUE);
	FilenameList::iterator it;
	for (it = files.begin(); it != files.end(); ++it) {
		AsciiString filenameTGA = *it;
		AsciiString filenameDDS = *it;
		FileInfo infoTGA;
		TheLocalFileSystem->getFileInfo(filenameTGA, &infoTGA);

		// skip the water textures, since they need to be NOT compressed
		filenameTGA.toLower();
		if (strstr(filenameTGA.str(), "caust"))
		{
			continue;
		}
		// and the recolored stuff.
		if (strstr(filenameTGA.str(), "zhca"))
		{
			continue;
		}

		// replace tga with dds
		filenameDDS.truncateBy(3); // tga
		filenameDDS.concat("dds");

		Bool needsToBeUpdated = FALSE;
		FileInfo infoDDS;
		if (TheFileSystem->doesFileExist(filenameDDS.str())) {
			TheFileSystem->getFileInfo(filenameDDS, &infoDDS);
			if (infoTGA.timestampHigh > infoDDS.timestampHigh ||
					(infoTGA.timestampHigh == infoDDS.timestampHigh &&
					 infoTGA.timestampLow > infoDDS.timestampLow)) {
				needsToBeUpdated = TRUE;
			}
		} else {
			needsToBeUpdated = TRUE;
		}

		if (!needsToBeUpdated) {
			continue;
		}

		filenameTGA.concat("\n");
		fp->write(filenameTGA.str(), filenameTGA.getLength());
	}

	fp->close();

	system(CONVERT_EXEC1);
}

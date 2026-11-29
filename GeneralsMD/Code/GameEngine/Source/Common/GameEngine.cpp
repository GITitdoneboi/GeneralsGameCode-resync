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

#include "Common/ActionManager.h"
#include "Common/AudioAffect.h"
#include "Common/BuildAssistant.h"
#include "Common/CRCDebug.h"
#include "Common/FramePacer.h"
#include "Common/Radar.h"
#include "Common/PlayerTemplate.h"
#include "Common/Team.h"
#include "Common/PlayerList.h"
#include "Common/Player.h"
#include "Common/GameAudio.h"
#include "Common/GameEngine.h"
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
#include "GameLogic/CaveSystem.h"
#include "GameLogic/CrateSystem.h"
#include "GameLogic/Damage.h"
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
#include "GameClient/Keyboard.h"
#include "GameClient/Shell.h"
#include "GameClient/GameText.h"
#include "GameClient/ParticleSys.h"
#include "GameClient/Water.h"
#include "GameClient/TerrainRoads.h"
#include "GameClient/MetaEvent.h"
#include "GameClient/MapUtil.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GlobalLanguage.h"
#include "GameClient/Drawable.h"
#include "GameClient/GUICallbacks.h"

#include "GameNetwork/NetworkInterface.h"
#include "GameNetwork/LANAPI.h"
#include "GameNetwork/LANAPICallbacks.h"
#include "GameNetwork/GameSpy/GameResultsThread.h"

#include "Common/version.h"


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
	UnicodeString gameTitle = TheGameText->FETCH_OR_SUBSTITUTE("GUI:Command&ConquerGenerals", L"Command and Conquer Generals");
#elif RTS_ZEROHOUR
	UnicodeString gameTitle = TheGameText->FETCH_OR_SUBSTITUTE("GUI:Command&ConquerGenerals", L"Command and Conquer Generals Zero Hour");
#endif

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
	DEBUG_LOG(("----------------------------------------------------------------------------After TheNameKeyGenerator  = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		// not part of the subsystem list, because it should normally never be reset!
		TheCommandList = MSGNEW("GameEngineSubsystem") CommandList;
		TheCommandList->init();

    	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheCommandList  = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		XferCRC xferCRC;
		xferCRC.open("lightCRC");


		initSubsystem(TheLocalFileSystem, "TheLocalFileSystem", createLocalFileSystem(), nullptr);


    	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheLocalFileSystem  = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		initSubsystem(TheArchiveFileSystem, "TheArchiveFileSystem", createArchiveFileSystem(), nullptr); // this MUST come after TheLocalFileSystem creation

    	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheArchiveFileSystem  = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


		DEBUG_ASSERTCRASH(TheWritableGlobalData,("TheWritableGlobalData expected to be created"));
		initSubsystem(TheWritableGlobalData, "TheWritableGlobalData", TheWritableGlobalData, &xferCRC, "Data\\INI\\Default\\GameData", "Data\\INI\\GameData");
		TheWritableGlobalData->parseCustomDefinition();


	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After  TheWritableGlobalData = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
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
	DEBUG_LOG(("----------------------------------------------------------------------------After water INI's = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


#ifdef DEBUG_CRC
		initSubsystem(TheDeepCRCSanityCheck, "TheDeepCRCSanityCheck", MSGNEW("GameEngineSubystem") DeepCRCSanityCheck, nullptr);
#endif // DEBUG_CRC
		initSubsystem(TheGameText, "TheGameText", CreateGameTextInterface(), nullptr);
		updateWindowTitle();

	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheGameText = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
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
	DEBUG_LOG(("----------------------------------------------------------------------------After TheGlobalLanguageData = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////
		initSubsystem(TheAudio,"TheAudio", createAudioManager(TheGlobalData->m_headless), nullptr);

#if RTS_ZEROHOUR && RETAIL_COMPATIBLE_CRC
		TheNameKeyGenerator->syncNameKeyID();
#endif

	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheAudio = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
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
	DEBUG_LOG(("----------------------------------------------------------------------------After TheParticleSystemManager = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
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
	DEBUG_LOG(("----------------------------------------------------------------------------After TheBuildAssistant = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////



		initSubsystem(TheThingFactory,"TheThingFactory", createThingFactory(), &xferCRC, "Data\\INI\\Default\\Object", "Data\\INI\\Object");

	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheThingFactory = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
	#endif/////////////////////////////////////////////////////////////////////////////////////////////


#if RETAIL_COMPATIBLE_CRC
		if (xferCRC.getCRC() == 0x6209AF6E)
			TheNameKeyGenerator->verifyNameKeyID(2265);
#endif

		initSubsystem(TheUpgradeCenter,"TheUpgradeCenter", MSGNEW("GameEngineSubsystem") UpgradeCenter, &xferCRC, "Data\\INI\\Default\\Upgrade", "Data\\INI\\Upgrade");
		initSubsystem(TheGameClient,"TheGameClient", createGameClient(), nullptr);


	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheGameClient = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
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
	DEBUG_LOG(("----------------------------------------------------------------------------After TheVictoryConditions = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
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
		initSubsystem(TheGameStateMap,"TheGameStateMap", MSGNEW("GameEngineSubsystem") GameStateMap, nullptr );
		initSubsystem(TheGameState,"TheGameState", MSGNEW("GameEngineSubsystem") GameState, nullptr );

		// Create the interface for sending game results
		initSubsystem(TheGameResultsQueue,"TheGameResultsQueue", GameResultsInterface::createNewGameResultsInterface(), nullptr);


	#ifdef DUMP_PERF_STATS///////////////////////////////////////////////////////////////////////////
	GetPrecisionTimer(&endTime64);//////////////////////////////////////////////////////////////////
	DEBUG_LOG(("----------------------------------------------------------------------------After TheGameResultsQueue = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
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
	DEBUG_LOG(("----------------------------------------------------------------------------After TheMapCache->updateCache = %f seconds", ((double)(endTime64-startTime64)/(double)(freq64))));////////////////////////////////////////////////////////////////////////////
  startTime64 = endTime64;//Reset the clock ////////////////////////////////////////////////////////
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
                    char role[16]={}, portText[16]={};
                    GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PEER_ROLE", role, sizeof(role));
                    GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PEER_PORT", portText, sizeof(portText));
                    const bool host = strcmp(role,"host")==0;
                    const UnsignedInt ips[2] = {0x7F000001u,0x7F000002u};
                    const unsigned int port = strtoul(portText,nullptr,10);
                    if (!port || port>65535 || TheNetwork || TheLAN) throw 1;
                    CheckpointLAN *lan = new CheckpointLAN;
                    TheLAN = lan;
                    LANGameInfo *game = lan->setup(ips[host ? 0 : 1], UnicodeString(host ? L"RecoveryHost" : L"RecoveryClient"));
                    TheGameInfo = game; // Normal LAN setup performs this in FileTransfer.
                    game->setMap(TheGlobalData->m_initialFile);
                    game->setSeed(0);
                    for (int i=0; i<MAX_SLOTS; ++i)
                    {
                        LANGameSlot *slot = game->getLANSlot(i);
                        if (i>=2) { slot->setState(SLOT_CLOSED); continue; }
                        slot->setState(SLOT_PLAYER,UnicodeString(i==0 ? L"RecoveryHost" : L"RecoveryClient"),ips[i]);
                        slot->setPort(port);
                        slot->setColor(i);
                        slot->setPlayerTemplate(PLAYERTEMPLATE_RANDOM);
                        slot->setStartPos(i+1);
                        slot->setTeamNumber(-1);
                        slot->setMapAvailability(true);
                        slot->setAccept();
                    }
                    checkpointTrace("LAN test creating network");
                    TheNetwork = NetworkInterface::createNetwork();
                    TheNetwork->init();
                    TheNetwork->setLocalAddress(ips[host ? 0 : 1],port);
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
namespace {
const UnsignedInt RECOVERY_MAGIC = 0x5253594e; // RSYN
const UnsignedInt RECOVERY_PROTOCOL = 1;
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
static bool resyncTransfer(SOCKET sock, void *buffer, size_t count, bool sendData)
{
    char *p = static_cast<char*>(buffer);
    const DWORD start = GetTickCount();
    while (count)
    {
        if (GetTickCount() - start > 60000) return false;
        int part = count > 65536 ? 65536 : (int)count;
        int n = sendData ? send(sock, p, part, 0) : recv(sock, p, part, 0);
        if (n <= 0) return false;
        p += n; count -= n;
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
struct PrivateLanRecoveryConfig
{
    bool host = false;
    UnsignedInt localIP = 0;
    UnsignedInt remoteIP = 0;
    unsigned short port = 38088;
    char token[33] = {};
};

static bool privateAddress(UnsignedInt ip)
{
    return (ip >> 24) == 10 || (ip >> 24) == 127 ||
        (ip & 0xFFF00000u) == 0xAC100000u ||
        (ip & 0xFFFF0000u) == 0xC0A80000u ||
        (ip & 0xFFC00000u) == 0x64400000u ||
        (ip & 0xFFFF0000u) == 0xA9FE0000u;
}

static bool privateLanConfig(PrivateLanRecoveryConfig &cfg)
{
    if (!TheNetwork || !TheLAN || TheGameLogic->getGameMode()!=GAME_LAN ||
        GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_TOKEN",cfg.token,sizeof(cfg.token))!=32)
        return false;
    for (int n=0;n<32;++n)
        if (!((cfg.token[n]>='0'&&cfg.token[n]<='9') ||
              (cfg.token[n]>='a'&&cfg.token[n]<='f') ||
              (cfg.token[n]>='A'&&cfg.token[n]<='F'))) return false;
    LANGameInfo *game=TheLAN->GetMyGame();
    if (!game) return false;
    const int local=game->getLocalSlotNum();
    if (local<0 || !game->getConstLANSlot(0)->isHuman()) return false;
    int humans=0,remote=-1;
    for (int n=0;n<MAX_SLOTS;++n)
        if (game->getConstLANSlot(n)->isHuman())
        {
            ++humans;
            if (n!=local) remote=n;
        }
    if (humans!=2 || remote<0 || !TheNetwork->isPlayerConnected(remote)) return false;
    cfg.host=local==0;
    cfg.localIP=game->getConstLANSlot(local)->getIP();
    cfg.remoteIP=game->getConstLANSlot(remote)->getIP();
    if (!privateAddress(cfg.localIP) || !privateAddress(cfg.remoteIP) ||
        cfg.localIP==cfg.remoteIP) return false;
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
                          const PrivateLanRecoveryConfig *config)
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
                    fd_set writable; FD_ZERO(&writable); FD_SET(peer.value,&writable);
                    timeval wait={1,0};
                    int error=0, len=sizeof(error);
                    if(select(0,nullptr,&writable,nullptr,&wait)==1 &&
                       getsockopt(peer.value,SOL_SOCKET,SO_ERROR,(char*)&error,&len)==0 && !error) connected=0;
                }
                nonblocking=0; ioctlsocket(peer.value,FIONBIO,&nonblocking);
                if(!connected) break;
            }
            else if (!connect(peer.value, reinterpret_cast<sockaddr*>(&address), sizeof(address))) break;
            peer.close();
            Sleep(100);
        }
        while (GetTickCount() - start < (config ? 15000u : 60000u));
        if (peer.value == INVALID_SOCKET) return false;
    }
    DWORD timeout = 15000;
    return !setsockopt(peer.value, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout)) &&
           !setsockopt(peer.value, SOL_SOCKET, SO_SNDTIMEO, (const char*)&timeout, sizeof(timeout));
}

static bool checkpointPeerRecovery(FILE *log, const char *role, UnsignedInt frame, UnsignedInt crc, UnsignedInt rng)
{
    const bool host = strcmp(role,"host") == 0;
    if (!host && strcmp(role,"client") != 0) return false;
    const bool privateMode=GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_TOKEN",nullptr,0)!=0;
    const bool native = privateMode || GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0)!=0;
    PrivateLanRecoveryConfig cfg;
    if(privateMode && (!privateLanConfig(cfg) || cfg.host!=host)) return false;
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
    ResyncWinsock winsock;
    ResyncSocket peer;
    if (!winsock.ready || !resyncConnect(peer,host,(unsigned short)port,privateMode?&cfg:nullptr))
    {
        fprintf(log,"LIVE_TRANSPORT_CONNECTION_FAILED error=%d\n", WSAGetLastError());
        return false;
    }
    fprintf(log,"LIVE_PEER_CONNECTED role=%s frame=%u\n",role,frame); fflush(log);

    ResyncAuth auth;
    if(privateMode && !auth.begin(peer.value,host,cfg.token)) return false;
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
    UnsignedInt request[7] = {RECOVERY_MAGIC,RECOVERY_PROTOCOL,frame,crc,rng,badCRC,badRNG};
    if ((!privateMode && !resyncTransfer(peer.value,session,32,true)) || !resyncWords(peer.value,request,7,true) || (privateMode && !auth.tag(peer.value,1,request,7,nullptr,0,true))) return false;
    UnsignedInt header[7] = {};
    if (!resyncWords(peer.value,header,7,false) ||
        header[0]!=RECOVERY_MAGIC || header[1]!=RECOVERY_PROTOCOL ||
        header[2]!=frame || (!native && (header[3]!=crc || header[4]!=rng)) || (native && !privateMode && header[3]==crc) ||
        !header[5] || header[5]>RECOVERY_LIMIT) return false;
    std::vector<unsigned char> data(header[5]);
    if (!resyncTransfer(peer.value,data.data(),data.size(),false) || (privateMode && !auth.tag(peer.value,2,header,7,data.data(),data.size(),false))) return false;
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
    SaveCode loaded;
    { ScopedRecoveryLoad scope(originalNetwork!=nullptr); loaded=TheGameState->loadGame(info); }
    if (originalNetwork && originalNetwork != TheNetwork)
    { fprintf(log,"LIVE_NETWORK_NOT_PRESERVED\n"); return false; }
    if (originalNetwork) fprintf(log,"LIVE_NETWORK_PRESERVED local_slot=%u\n",TheNetwork->getLocalPlayerID());
    if (loaded!=SC_OK) { fprintf(log,"LIVE_LOAD_FAILED code=%d\n",(int)loaded); return false; }
    UnsignedInt restoredCRC=checkpointCRC("after-live-load"), restoredRNG=GetGameLogicRandomSeedCRC();
    if (TheGameLogic->getFrame()!=frame || restoredCRC!=header[3] || restoredRNG!=header[4])
    {
        fprintf(log,"LIVE_RESTORE_DIVERGED frame=%u crc=%08X rng=%08X\n",(unsigned int)TheGameLogic->getFrame(),restoredCRC,restoredRNG);
        return false;
    }
    UnsignedInt ack[5] = {RECOVERY_MAGIC,RECOVERY_PROTOCOL,frame,restoredCRC,restoredRNG};
    if (!resyncWords(peer.value,ack,5,true) || (privateMode && !auth.tag(peer.value,3,ack,5,nullptr,0,true))) return false;
    UnsignedInt resume[3] = {};
    if (!resyncWords(peer.value,resume,3,false) || (privateMode && !auth.tag(peer.value,4,resume,3,nullptr,0,false)) || resume[0]!=RECOVERY_MAGIC ||
        resume[1]!=RECOVERY_PROTOCOL || resume[2]!=frame) return false;
    fprintf(log,"LIVE_CLIENT_RESUME frame=%u crc=%08X rng=%08X\n",frame,restoredCRC,restoredRNG);
    return true;
}
} // namespace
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

static void runPrivateLanFaultProbe()
{
    // Deliberate fault is only a local test option, never part of an online game.
    if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO",nullptr,0)) return;
    char text[16]={};
    DWORD len=GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_FAULT_FRAME",text,sizeof(text));
    if(!len || len>=sizeof(text)) return;
    PrivateLanRecoveryConfig cfg;
    if(!privateLanConfig(cfg) || cfg.host) return;
    char *end=nullptr; unsigned long target=strtoul(text,&end,10);
    if(*end || !target || TheGameLogic->getFrame()<target) return;
    SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_FAULT_FRAME",nullptr);
    GameLogicRandomState damaged=GetGameLogicRandomState();
    damaged.seed[0]^=0x80000001u;
    RestoreGameLogicRandomState(damaged);
    TheInGameUI->message(UnicodeString(L"Experimental recovery test fault injected."));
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
    logPath.concat(regression?"checkpoint-result.txt":"private-recovery.txt");
    FILE *log=fopen(logPath.str(),"a");
    bool pass=false;
    if(regression && privateTestRecoveryDone)
    {
        if(log) { fprintf(log,"NATIVE_CRC_MISMATCH_AFTER_RESUME frame=%u\n",TheGameLogic->getFrame()); fclose(log); }
        TheGameEngine->setQuitting(TRUE);
        return;
    }
    if(log)
    {
        const UnsignedInt frame=TheGameLogic->getFrame();
        if(regression) fprintf(log,"NATIVE_CRC_MISMATCH_DETECTED frame=%u\nbefore frame=%u crc=%08X rng=%08X\n",frame,frame,TheGameLogic->getCRC(CRC_RECALC),GetGameLogicRandomSeedCRC());
        fprintf(log,"PRIVATE_LAN_CRC_MISMATCH frame=%u role=%s\n",frame,cfg.host?"host":"client"); fflush(log);
        try
        {
            CreateDirectoryA(TheGameState->getSaveDirectory().str(),nullptr);
            pass=checkpointPeerRecovery(log,cfg.host?"host":"client",frame,TheGameLogic->getCRC(CRC_RECALC),GetGameLogicRandomSeedCRC());
        }
        catch(...) { pass=false; }
        fprintf(log,"%s\n",pass?"PRIVATE_LAN_RECOVERY_PASS":"PRIVATE_LAN_RECOVERY_FAILED");
        if(regression) fprintf(log,"%s\n",pass?"LIVE_RECOVERY_PASS":"LIVE_RECOVERY_FAILED");
        fclose(log);
    }
    if(regression)
    {
        privateTestRecoveryDone=true;
        privateTestRecoveryPassed=pass;
        return;
    }
    if(pass)
        TheInGameUI->message(UnicodeString(L"Multiplayer mismatch recovered. Match resumed."));
    else
    {
        // A failed restore may have partially changed client state. Do not resume.
        SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_FAILED","1");
        MessageBoxA(nullptr,"Private LAN recovery failed. See private-recovery.txt in the test user-data folder. The game will close to avoid continuing corrupted state.","Zero Hour - private recovery",MB_OK|MB_ICONERROR);
        TheGameEngine->setQuitting(TRUE);
    }
}

static void runCheckpointRoundTripProbe()
{
    static bool attempted = false;
    static bool following = false;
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
        char *end = nullptr;
        const unsigned long targetFrame = strtoul(frameText, &end, 10);
        if (*end != 0 || targetFrame == 0 || currentFrame < targetFrame) return;

        if (native)
        {
            if (!injected && currentFrame==targetFrame)
            {
                injected=true;
                char role[16]={};
                GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PEER_ROLE",role,sizeof(role));
                if (strcmp(role,"client")==0)
                {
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
            if (result) { fprintf(result,"FOLLOWUP_COMPLETE frame=%u\n",(unsigned int)lastFrame); fclose(result); }
            following = false;
            TheGameEngine->setQuitting(TRUE);
        }
    }
}

void GameEngine::update()
{
	static unsigned int traceUpdates = 0; if (++traceUpdates == 1 || traceUpdates % 300 == 0) { char line[256]; snprintf(line, sizeof(line), "update=%u frame=%u inGame=%d shell=%d replay=%d network=%d", traceUpdates, (unsigned int)TheGameLogic->getFrame(), (int)TheGameLogic->isInGame(), (int)TheGameLogic->isInShellGame(), (int)TheGameLogic->isInReplayGame(), TheNetwork != nullptr); checkpointTrace(line); }
    USE_PERF_TIMER(GameEngine_update)
	{
		{
			// VERIFY CRC needs to be in this code block.  Please to not pull TheGameLogic->update() inside this block.
			VERIFY_CRC

			TheRadar->UPDATE();

			/// @todo Move audio init, update, etc, into GameClient update

			TheAudio->UPDATE();
			TheGameClient->UPDATE();
			TheMessageStream->propagateMessages();

			if (TheNetwork != nullptr)
			{
				TheNetwork->UPDATE();
			}
		}

		// TheSuperHackers @info Ignores frozen time because the script engine needs updating in the logic update regardless.
		if (canUpdateGameLogic(FramePacer::IgnoreFrozenTime))
		{
			TheGameLogic->UPDATE();

			if (!TheFramePacer->isTimeFrozen())
			{
				TheGameClient->step();
			}
			runPrivateLanFaultProbe();
            runPrivateLanRecovery();
            runCheckpointRoundTripProbe();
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

			TheFramePacer->update();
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

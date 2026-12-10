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

// FILE: VictoryConditions.cpp //////////////////////////////////////////////////////
// Generals multiplayer victory condition specifications
// Author: Matthew D. Campbell, February 2002

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/AudioEventRTS.h"
#include "Common/GameAudio.h"
#include "Common/GameCommon.h"
#include "Common/GameEngine.h"
#include "Common/GameUtility.h"
#include "Common/KindOf.h"
#include "Common/PlayerList.h"
#include "Common/Player.h"
#include "Common/PlayerTemplate.h"
#include "Common/Radar.h"
#include "Common/Recorder.h"

#include "GameClient/InGameUI.h"
#include "GameClient/Diplomacy.h"
#include "GameClient/GameText.h"
#include "GameClient/GUICallbacks.h"
#include "GameClient/MessageBox.h"
#include "GameClient/GameClient.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/PartitionManager.h"
#include "GameLogic/ScriptActions.h"
#include "GameLogic/VictoryConditions.h"
#include "GameNetwork/GameInfo.h"
#include "GameNetwork/NetworkDefs.h"


//-------------------------------------------------------------------------------------------------
#define ISSET(x) (m_victoryConditions & VICTORY_##x)

//-------------------------------------------------------------------------------------------------
VictoryConditionsInterface *TheVictoryConditions = nullptr;

//-------------------------------------------------------------------------------------------------
inline static Bool areAllies(const Player *p1, const Player *p2)
{
	if (p1 != p2 &&
		p1->getRelationship(p2->getDefaultTeam()) == ALLIES &&
		p2->getRelationship(p1->getDefaultTeam()) == ALLIES)
		return true;

	return false;
}

//-------------------------------------------------------------------------------------------------
class VictoryConditions : public VictoryConditionsInterface
{
public:
	VictoryConditions();

	virtual void init() override;
	virtual void reset() override;
	virtual void update() override;

	virtual Bool hasAchievedVictory(Player *player) override;					///< has a specific player and his allies won?
	virtual Bool hasBeenDefeated(Player *player) override;							///< has a specific player and his allies lost?
	virtual Bool hasSinglePlayerBeenDefeated(Player *player) override;	///< has a specific player lost?

	virtual void cachePlayerPtrs() override;											///< players have been created - cache the ones of interest

	virtual Bool isLocalAlliedVictory() override;								///< convenience function
	virtual Bool isLocalAlliedDefeat() override;									///< convenience function
	virtual Bool isLocalDefeat() override;												///< convenience function
	virtual Bool amIObserver() override { return m_isObserver;} 	///< Am I an observer?( need this for scripts )
	void capturePrivateCheckpoint(UnsignedInt *state);
    bool restorePrivateCheckpoint(const UnsignedInt *state);
    virtual UnsignedInt getEndFrame() override { return m_endFrame; }	///< on which frame was the game effectively over?
private:
	Player* findFirstUndefeatedPlayer(); ///< Find the first player that has not been defeated.
	void markAllianceVictorious(Player* victoriousPlayer); ///< Mark the victorious player and his allies as victorious.
	Bool multipleAlliancesExist(); ///< Are there multiple alliances still alive?

	Player*				m_players[MAX_PLAYER_COUNT];
	Int						m_localSlotNum;
	UnsignedInt		m_endFrame;
	Bool					m_isDefeated[MAX_PLAYER_COUNT];
	Bool					m_isVictorious[MAX_PLAYER_COUNT];
	Bool					m_localPlayerDefeated;												///< prevents condition from being signaled each frame
	Bool					m_singleAllianceRemaining;										///< prevents condition from being signaled each frame
	Bool					m_isObserver;
};

//-------------------------------------------------------------------------------------------------
VictoryConditionsInterface * createVictoryConditions()
{
	// only one created, so no MemoryPool usage
	return NEW VictoryConditions;
}

//-------------------------------------------------------------------------------------------------
VictoryConditions::VictoryConditions()
{
	reset();
}

//-------------------------------------------------------------------------------------------------
void VictoryConditions::init()
{
	reset();
}

//-------------------------------------------------------------------------------------------------
void VictoryConditions::reset()
{
	for (Int i=0; i<MAX_PLAYER_COUNT; ++i)
	{
		m_players[i] = nullptr;
		m_isDefeated[i] = false;
		m_isVictorious[i] = false;
	}
	m_localSlotNum = -1;

	m_localPlayerDefeated = false;
	m_singleAllianceRemaining = false;
	m_isObserver = false;
	m_endFrame = 0;

	m_victoryConditions = VICTORY_NOBUILDINGS | VICTORY_NOUNITS;
}

//-------------------------------------------------------------------------------------------------
Bool VictoryConditions::multipleAlliancesExist()
{
	Player* alive = nullptr;

	for (Int i = 0; i < MAX_PLAYER_COUNT; ++i)
	{
		Player* player = m_players[i];

		if (player && !hasSinglePlayerBeenDefeated(player))
		{
			if (alive)
			{
				// check to verify they are on the same team
				if (!areAllies(alive, player))
				{
					return true;
				}
			}
			else
			{
				alive = player; // save this pointer to check against
			}
		}
	}

	return false;
}

//-------------------------------------------------------------------------------------------------
void VictoryConditions::capturePrivateCheckpoint(UnsignedInt *state)
{
    static_assert(MAX_PLAYER_COUNT<=32,"Private checkpoint player masks");
    state[0]=state[1]=state[2]=0;
    for(Int i=0;i<MAX_PLAYER_COUNT;++i){
        if(!m_players[i])continue;
        const Int index=m_players[i]->getPlayerIndex();
        if(index<0 || index>=MAX_PLAYER_COUNT)continue;
        const UnsignedInt bit=1u<<index;
        state[0]|=bit;
        if(m_isDefeated[i])state[1]|=bit;
        if(m_isVictorious[i])state[2]|=bit;
    }
    state[3]=m_singleAllianceRemaining?1u:0u;
    state[4]=m_endFrame;
    state[5]=getVictoryConditions();
}

bool VictoryConditions::restorePrivateCheckpoint(const UnsignedInt *state)
{
    if(!TheRecorder || !TheRecorder->isMultiplayer())return false;
    // The stock save loader resets this subsystem and caches pointers before
    // loading the authoritative Player objects. Rebind to the receiver's local
    // identity, never to the snapshot donor's local player.
    m_localSlotNum=-1;m_isObserver=false;m_localPlayerDefeated=false;
    cachePlayerPtrs();
    UnsignedInt cached=0,defeated=0;
    for(Int i=0;i<MAX_PLAYER_COUNT;++i){
        if(!m_players[i])continue;
        const Int index=m_players[i]->getPlayerIndex();
        if(index<0 || index>=MAX_PLAYER_COUNT)return false;
        const UnsignedInt bit=1u<<index;cached|=bit;
        if(m_players[i]->isPlayerDead())defeated|=bit;
    }
    if(state && (state[0]!=cached || ((state[1]|state[2])&~cached) ||
        state[3]>1 || state[4]>TheGameLogic->getFrame() ||
        (!state[3] && state[4]) || (state[5]&~(VICTORY_NOUNITS|VICTORY_NOBUILDINGS)) || !state[5]))
        return false;
    // Legacy private saves lacked this block. Already killed players cannot
    // be eliminated a second time (that would add a whole-map shroud looker).
    // New checkpoints preserve the exact bookkeeping, including victory.
    const UnsignedInt eliminated=state?state[1]:defeated;
    for(Int i=0;i<MAX_PLAYER_COUNT;++i){
        const UnsignedInt bit=m_players[i]?(1u<<m_players[i]->getPlayerIndex()):0;
        m_isDefeated[i]=(eliminated&bit)!=0;
        m_isVictorious[i]=state && (state[2]&bit);
    }
    if(state){
        m_singleAllianceRemaining=state[3]!=0;
        m_endFrame=state[4];
        setVictoryConditions(state[5]);
    }
    if(m_localSlotNum>=0 && m_isDefeated[m_localSlotNum]){
        m_localPlayerDefeated=true;
        if(TheRadar)TheRadar->forceOn(m_players[m_localSlotNum]->getPlayerIndex(),TRUE);
        if(TheInGameUI)SetInGameChatType(INGAME_CHAT_EVERYONE);
    }
    if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0)){
        AsciiString path=TheGlobalData->getPath_UserData();path.concat("private-victory-restore.txt");
        if(FILE *log=fopen(path.str(),"a")){
            fprintf(log,"frame=%u cached=%08X saved=%d defeated=%08X dead=%08X victorious=%08X local=%d\n",
                TheGameLogic->getFrame(),cached,state!=nullptr,eliminated,defeated,state?state[2]:0,m_localSlotNum);
            fclose(log);
        }
    }
    return true;
}
void privateCaptureVictoryCheckpoint(UnsignedInt *state)
{
    static_cast<VictoryConditions*>(TheVictoryConditions)->capturePrivateCheckpoint(state);
}
bool privateRestoreVictoryCheckpoint(const UnsignedInt *state)
{
    return TheVictoryConditions && static_cast<VictoryConditions*>(TheVictoryConditions)->restorePrivateCheckpoint(state);
}

void VictoryConditions::update()
{
	if (!TheRecorder->isMultiplayer() || (m_localSlotNum < 0 && !m_isObserver))
		return;

	// Check for a single winning alliance
	if (!m_singleAllianceRemaining)
	{
		if (!multipleAlliancesExist())
		{
			m_singleAllianceRemaining = true; // don't check again
			m_endFrame = TheGameLogic->getFrame();

			Player* victoriousPlayer = findFirstUndefeatedPlayer();

			if (victoriousPlayer)
				markAllianceVictorious(victoriousPlayer);
		}
	}

	// check for player eliminations
	for (Int i=0; i<MAX_PLAYER_COUNT; ++i)
	{
		Player *p = m_players[i];
		if (p && !m_isDefeated[i] && hasSinglePlayerBeenDefeated(p))
		{
			m_isDefeated[i] = true;
			if (TheGameLogic->getFrame() > 1)
			{
				ThePartitionManager->revealMapForPlayerPermanently( p->getPlayerIndex() );
				TheGameClient->updateFakeDrawables();

				TheInGameUI->message("GUI:PlayerHasBeenDefeated", p->getPlayerDisplayName().str() );
				// People are boneheads. Also play a sound
				static AudioEventRTS leftGameSound("GUIMessageReceived");
				TheAudio->addAudioEvent(&leftGameSound);
			}

			if (TheGameInfo)
			{
				const Int slotIndex = ThePlayerList->getSlotIndex(p->getPlayerIndex());
				GameSlot *slot = slotIndex >= 0 ? TheGameInfo->getSlot(slotIndex) : nullptr;

				if (slot && slot->isAI())
				{
					DEBUG_LOG(("Marking AI player %s as defeated", TheNameKeyGenerator->keyToName(p->getPlayerNameKey()).str()));
					slot->setLastFrameInGame(TheGameLogic->getFrame());
				}
			}

			// destroy any remaining units (infantry if its a short game, for example)
			p->killPlayer();
			PopulateInGameDiplomacyPopup();
		}
	}

	// Check if the local player has been eliminated
	if (!m_localPlayerDefeated && !m_isObserver)
	{
		Player *localPlayer = m_players[m_localSlotNum];
		if (hasSinglePlayerBeenDefeated(localPlayer))
		{
			if (!m_singleAllianceRemaining)
			{
				//MessageBoxOk(TheGameText->fetch("GUI:Defeat"), TheGameText->fetch("GUI:LocalDefeat"), nullptr);
			}
			m_localPlayerDefeated = true;	// don't check again
			TheRadar->forceOn(localPlayer->getPlayerIndex(), TRUE);
			SetInGameChatType( INGAME_CHAT_EVERYONE ); // can't chat to allies after death.  Only to other observers.
		}
	}
}

//-------------------------------------------------------------------------------------------------
Player* VictoryConditions::findFirstUndefeatedPlayer()
{
	for (Int i = 0; i < MAX_PLAYER_COUNT; ++i)
	{
		Player* player = m_players[i];
		if (player && !hasSinglePlayerBeenDefeated(player))
			return player;
	}

	return nullptr;
}

// TheSuperHackers @bugfix Stubbjax 11/02/2026 This marks the player and any allies as victorious, including
// defeated allies. This also ensures players retain their victorious status if their assets are destroyed
// after the victory conditions are met (e.g. when quitting the game prior to the victory screen).
//-------------------------------------------------------------------------------------------------
void VictoryConditions::markAllianceVictorious(Player* victoriousPlayer)
{
	for (Int i = 0; i < MAX_PLAYER_COUNT; ++i)
	{
		Player* player = m_players[i];
		if (player == victoriousPlayer || (player && areAllies(player, victoriousPlayer)))
			m_isVictorious[i] = true;
	}
}

//-------------------------------------------------------------------------------------------------
Bool VictoryConditions::hasAchievedVictory(Player *player)
{
	if (!player)
		return false;

	if (!m_singleAllianceRemaining)
		return false;

	for (Int i = 0; i < MAX_PLAYER_COUNT; ++i)
	{
		if (player == m_players[i])
		{
			if (m_isVictorious[i])
				return true;

			break;
		}
	}

	return false;
}

//-------------------------------------------------------------------------------------------------
Bool VictoryConditions::hasBeenDefeated(Player *player)
{
	if (!player)
		return false;

	if (!m_singleAllianceRemaining)
		return false;

	for (Int i = 0; i < MAX_PLAYER_COUNT; ++i)
	{
		if (player == m_players[i])
		{
			if (m_isDefeated[i])
				return true;

			break;
		}
	}

	return false;
}

//-------------------------------------------------------------------------------------------------
Bool VictoryConditions::hasSinglePlayerBeenDefeated(Player *player)
{
	if (!player)
		return false;

	if (operationSalvageOpeningEnabled() && operationSalvageParticipant(player))
	{
		// Downing one commander never eliminates that player: any surviving
		// personal hero can rescue the others. A total incapacitation ends the run.
		Bool hasHero = FALSE;
		Bool activeHero = FALSE;
		for (Object *hero = TheGameLogic->getFirstObject(); hero; hero = hero->getNextObject())
		{
			Player *owner = hero->getControllingPlayer();
			if (!hero->isKindOf(KINDOF_HERO) || !operationSalvageParticipant(owner) ||
				!owner->isPlayerActive() || (owner != player && player->getRelationship(hero->getTeam()) != ALLIES))
				continue;
			hasHero = TRUE;
			if (!hero->isEffectivelyDead() && !hero->isDestroyed() &&
				!hero->isDisabledByType(DISABLED_SCRIPT_DISABLED))
				activeHero = TRUE;
		}
		extern bool operationSalvageCampaignPreview();
        extern bool operationSalvageSoloRevivePending();
        if (!activeHero && !operationSalvageSoloRevivePending() && (hasHero || (operationSalvageCampaignPreview() && TheGameLogic->getFrame()>10)))
			return true;
		// Cooperating commanders have one army. A hero-only opening and loss
		// of a personal hero must not trigger the standard no-buildings rule.
		// An explicit surrender still defeats that particular commander.
		if (player->isPlayerDead())
			return true;
		for (Int i=0; i<ThePlayerList->getPlayerCount(); ++i)
		{
			Player *ally=ThePlayerList->getNthPlayer(i);
			if (operationSalvageParticipant(ally) && ally->isPlayerActive() &&
				(player==ally || player->getRelationship(ally->getDefaultTeam())==ALLIES) &&
				ally->hasAnyObjects())
				return false;
		}
		return true;
	}

	// Salvage enemy patrols can exist without a traditional base.
	if (operationSalvageActive() && player->isPlayableSide() && player->getPlayerType() == PLAYER_COMPUTER)
		return player->isPlayerDead() || !player->hasAnyObjects();

	KindOfMaskType mask;
	mask.set(KINDOF_MP_COUNT_FOR_VICTORY);

	if ( ISSET(NOUNITS) && ISSET(NOBUILDINGS) )
	{
		if ( !player->hasAnyObjects() )
		{
			return true;
		}
	}
	else if ( ISSET(NOUNITS) )
	{
		if ( !player->hasAnyUnits() )
		{
			return true;
		}
	}
	else if ( ISSET(NOBUILDINGS) )
	{
		if ( !player->hasAnyBuildings(mask) )
		{
			return true;
		}
	}

	return false;
}

//-------------------------------------------------------------------------------------------------
void VictoryConditions::cachePlayerPtrs()
{
	if (!TheRecorder->isMultiplayer())
		return;

	Int playerCount = 0;
	const PlayerTemplate *civTemplate = ThePlayerTemplateStore->findPlayerTemplate( NAMEKEY("FactionCivilian") );
	for (Int i=0; i<MAX_PLAYER_COUNT; ++i)
	{
		Player *player = ThePlayerList->getNthPlayer(i);
		DEBUG_LOG(("Checking whether to cache player %d - [%ls], house [%ls]", i, player?player->getPlayerDisplayName().str():L"<NOBODY>", (player&&player->getPlayerTemplate())?player->getPlayerTemplate()->getDisplayName().str():L"<NONE>"));
		if (player && player != ThePlayerList->getNeutralPlayer() && player->getPlayerTemplate() && player->getPlayerTemplate() != civTemplate && !player->isPlayerObserver())
		{
			DEBUG_LOG(("Caching player"));
			m_players[playerCount] = player;
			if (m_players[playerCount]->isLocalPlayer())
				m_localSlotNum = playerCount;
			++playerCount;
		}
	}
	while (playerCount < MAX_PLAYER_COUNT)
	{
		m_players[playerCount++] = nullptr;
	}

	if (m_localSlotNum < 0)
	{
		m_localPlayerDefeated = true;	// if we have no local player, don't check for defeat
		m_isObserver = true;
	}
}

//-------------------------------------------------------------------------------------------------
Bool VictoryConditions::isLocalAlliedVictory()
{
	if (m_isObserver)
		return false;

	return (hasAchievedVictory(m_players[m_localSlotNum]));
}

//-------------------------------------------------------------------------------------------------
Bool VictoryConditions::isLocalAlliedDefeat()
{
	if (m_isObserver)
		return m_singleAllianceRemaining;

	return (hasBeenDefeated(m_players[m_localSlotNum]));
}

//-------------------------------------------------------------------------------------------------
Bool VictoryConditions::isLocalDefeat()
{
	if (m_isObserver)
		return FALSE;

	return (m_localPlayerDefeated);
}




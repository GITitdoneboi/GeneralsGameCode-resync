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

// FILE: SalvageCrateCollide.cpp ///////////////////////////////////////////////////////////////////////
// Author: Graham Smallwood, March 2002
// Desc:   The Savlage system can give a Weaponset bonus, a level, or money.  Salvagers create them
//					by killing marked units, and only WeaponSalvagers can get the WeaponSet bonus
///////////////////////////////////////////////////////////////////////////////////////////////////

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "GameLogic/Module/SalvageCrateCollide.h"

#include "Common/AudioEventRTS.h"
#include "Common/MiscAudio.h"
#include "Common/KindOf.h"
#include "Common/RandomValue.h"
#include "Common/Player.h"
#include "Common/ThingTemplate.h"
#include "Common/Xfer.h"
#include "Common/Upgrade.h"
#include "GameClient/GameText.h"
#include "GameClient/InGameUI.h"
#include "GameLogic/ExperienceTracker.h"
#include "GameLogic/Object.h"

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
SalvageCrateCollide::SalvageCrateCollide( Thing *thing, const ModuleData* moduleData ) : CrateCollide( thing, moduleData )
{

}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
SalvageCrateCollide::~SalvageCrateCollide()
{

}

// TheSuperHackers @feature Copilot 13/12/2026 Grant a random applicable native upgrade to matching Salvage crate vehicles.
static Bool operationSalvageDroneUpgradeCompatible(Object *vehicle,const char *name)
{
	if(!vehicle || !name)return FALSE;
	static const char *const droneNames[]={
		"Upgrade_AmericaBattleDrone",
		"Upgrade_AmericaScoutDrone",
		"Upgrade_AmericaHellfireDrone"};
	for(Int i=0;i<ARRAY_SIZE(droneNames);++i)
	{
		if(strcmp(name,droneNames[i])==0)
		{
			for(Int j=0;j<ARRAY_SIZE(droneNames);++j)
			{
				if(j==i)continue;
				const UpgradeTemplate *conflict=TheUpgradeCenter->findUpgrade(droneNames[j]);
				if(conflict && vehicle->hasUpgrade(conflict))
					return FALSE;
			}
		}
	}
	return TRUE;
}

bool operationSalvageApplyVehicleUpgradeCrate(Object *vehicle)
{
	if(!vehicle || !vehicle->isKindOf(KINDOF_VEHICLE) ||
		vehicle->isKindOf(KINDOF_STRUCTURE) || vehicle->isDestroyed() || vehicle->isEffectivelyDead() ||
		!operationSalvageParticipant(vehicle->getControllingPlayer()))
		return false;

	const AsciiString &name=vehicle->getTemplate()->getName();
	const char *candidateNames[16]={};
	Int candidateCount=0;
	if(name.startsWithNoCase("AmericaVehicleHumvee") ||
		name.startsWithNoCase("CINE_U05_AmericaVehicleHumvee"))
	{
		candidateNames[candidateCount++]="Upgrade_AmericaTOWMissile";
		candidateNames[candidateCount++]="Upgrade_AmericaBattleDrone";
		candidateNames[candidateCount++]="Upgrade_AmericaScoutDrone";
		candidateNames[candidateCount++]="Upgrade_AmericaHellfireDrone";
	}
	else if(name.startsWithNoCase("AmericaTankPaladin") ||
		name.startsWithNoCase("Lazr_AmericaTankPaladin") ||
		name.startsWithNoCase("SupW_AmericaTankPaladin"))
	{
		candidateNames[candidateCount++]="Upgrade_AmericaCompositeArmor";
		candidateNames[candidateCount++]="Upgrade_AmericaBattleDrone";
		candidateNames[candidateCount++]="Upgrade_AmericaScoutDrone";
		candidateNames[candidateCount++]="Upgrade_AmericaHellfireDrone";
	}
	else if(name.startsWithNoCase("AmericaVehicleTomahawk") ||
		name.startsWithNoCase("AmericaVehicleMedic") ||
		name.startsWithNoCase("AmericaTankCrusader") ||
		name.startsWithNoCase("AmericaTankAvenger"))
	{
		candidateNames[candidateCount++]="Upgrade_AmericaBattleDrone";
		candidateNames[candidateCount++]="Upgrade_AmericaScoutDrone";
		candidateNames[candidateCount++]="Upgrade_AmericaHellfireDrone";
		if(name.startsWithNoCase("AmericaTankAvenger"))
			candidateNames[candidateCount++]="Upgrade_AmericaCountermeasures";
	}
	else if(name.startsWithNoCase("AmericaVehicleBattleDrone") ||
		name.startsWithNoCase("AmericaVehicleScoutDrone") ||
		name.startsWithNoCase("AmericaVehicleHellfireDrone") ||
		name.startsWithNoCase("AmericaVehicleSpyDrone"))
		candidateNames[candidateCount++]="Upgrade_AmericaDroneArmor";
	else if(name.startsWithNoCase("AmericaVehicleSentryDrone"))
		candidateNames[candidateCount++]="Upgrade_AmericaSentryDroneGun";
	else if(name.startsWithNoCase("GLATankScorpion") ||
		name.startsWithNoCase("Chem_GLATankScorpion") ||
		name.startsWithNoCase("Demo_GLATankScorpion") ||
		name.startsWithNoCase("Slth_GLATankScorpion"))
		candidateNames[candidateCount++]="Upgrade_GLAScorpionRocket";
	else if(name.startsWithNoCase("GLAVehicleRocketBuggy") ||
		name.startsWithNoCase("GLAVehicleCombatBike"))
		candidateNames[candidateCount++]="Upgrade_GLABuggyAmmo";
	else if(name.startsWithNoCase("GLAVehicleQuadCannon") ||
		name.startsWithNoCase("GLAVehicleTechnical") ||
		name.startsWithNoCase("CINE_CarLuxury03") ||
		name.startsWithNoCase("CINE_U05_Technical"))
		candidateNames[candidateCount++]="Upgrade_GLAAPBullets";
	else if(name.startsWithNoCase("GLAVehicleBombTruck"))
		candidateNames[candidateCount++]=name.startsWithNoCase("Chem_GLAVehicleBombTruck") ||
			name.startsWithNoCase("GC_Chem_GLAVehicleBombTruck") ?
			"Upgrade_GLABombTruckBioBomb" : "Upgrade_GLABombTruckHighExplosiveBomb";
	else if(name.startsWithNoCase("GLAVehicleScudLauncher"))
		candidateNames[candidateCount++]=name.startsWithNoCase("Chem_GLAVehicleScudLauncher") ||
			name.startsWithNoCase("GLAVehicleScudLauncherHiDef") ?
			"Chem_Upgrade_GLAAnthraxGamma" : "Upgrade_GLAAnthraxBeta";
	else if(name.startsWithNoCase("GLATankMarauder"))
		candidateNames[candidateCount++]="Upgrade_GLAJunkRepair";
	else if(name.startsWithNoCase("GLAVehicleRadarVan"))
		candidateNames[candidateCount++]="Upgrade_GLARadarVanScan";
	else if(name.startsWithNoCase("ChinaTankDragon") ||
		name.startsWithNoCase("Nuke_ChinaTankDragon"))
		candidateNames[candidateCount++]="Upgrade_ChinaBlackNapalm";
	else if(name.startsWithNoCase("ChinaTankBattleMaster") ||
		name.startsWithNoCase("Tank_ChinaTankBattleMaster"))
		candidateNames[candidateCount++]="Upgrade_ChinaNuclearTanks";
	else if(name.startsWithNoCase("ChinaTankOverlord") ||
		name.startsWithNoCase("ChinaTankEmperor") ||
		name.startsWithNoCase("Boss_TankOverlord"))
	{
		candidateNames[candidateCount++]="Upgrade_ChinaOverlordGattlingCannon";
		candidateNames[candidateCount++]="Upgrade_ChinaOverlordPropagandaTower";
		candidateNames[candidateCount++]="Upgrade_ChinaOverlordBattleBunker";
	}
	else if(name.startsWithNoCase("ChinaVehicleHelix") ||
		name.startsWithNoCase("Infa_ChinaHelix") ||
		name.startsWithNoCase("Nuke_Helix"))
	{
		candidateNames[candidateCount++]=name.startsWithNoCase("Nuke_Helix") ?
			"Nuke_Upgrade_HelixNukeBomb" : "Upgrade_ChinaHelixGattlingCannon";
		candidateNames[candidateCount++]="Upgrade_ChinaHelixPropagandaTower";
		candidateNames[candidateCount++]="Upgrade_ChinaHelixBattleBunker";
	}

	const UpgradeTemplate *available[16]={};
	Int availableCount=0;
	for(Int i=0;i<candidateCount;++i)
	{
		const UpgradeTemplate *upgrade=TheUpgradeCenter->findUpgrade(candidateNames[i]);
		if(upgrade && !vehicle->hasUpgrade(upgrade) &&
			operationSalvageDroneUpgradeCompatible(vehicle,candidateNames[i]))
			available[availableCount++]=upgrade;
	}
	if(availableCount>0)
	{
		const Int chosen=GameLogicRandomValue(0,availableCount-1);
		vehicle->giveUpgrade(available[chosen]);
		return true;
	}
	return false;
}

//-------------------------------------------------------------------------------------------------
Bool SalvageCrateCollide::isValidToExecute( const Object *other ) const
{
	if( ! CrateCollide::isValidToExecute( other ) )
		return FALSE;

	// Only salvage units can pick up a Salvage crate
	if( !operationSalvageParticipant(other->getControllingPlayer()) && ! other->getTemplate()->isKindOf( KINDOF_SALVAGER ) )
		return FALSE;

	return TRUE;
}

//-------------------------------------------------------------------------------------------------
Bool SalvageCrateCollide::executeCrateBehavior( Object *other )
{
	if(operationSalvageParticipant(other->getControllingPlayer()))
	{
		Bool vehicle=other->isKindOf(KINDOF_VEHICLE) &&
			!other->isKindOf(KINDOF_STRUCTURE);
		if(vehicle)
			other->addSalvageCrateBonus();
		if(operationSalvageApplyVehicleUpgradeCrate(other))
		{
			AudioEventRTS soundToPlay = TheAudio->getMiscAudio()->m_crateSalvage;
			soundToPlay.setObjectID(other->getID());
			TheAudio->addAudioEvent(&soundToPlay);
		}
		else
			doMoney(other);
		return TRUE;
	}
	else if( eligibleForArmorSet(other) )// No percent chance on this one, if you can get it, you get it.
	{
		doArmorSet(other);

		//Play the salvage installation crate pickup sound.
		AudioEventRTS soundToPlay = TheAudio->getMiscAudio()->m_crateSalvage;
		soundToPlay.setObjectID( other->getID() );
		TheAudio->addAudioEvent( &soundToPlay );
	}
	else if( eligibleForWeaponSet( other ) && testWeaponChance() )
	{
		doWeaponSet( other );

		//Play the salvage installation crate pickup sound.
		AudioEventRTS soundToPlay = TheAudio->getMiscAudio()->m_crateSalvage;
		soundToPlay.setObjectID( other->getID() );
		TheAudio->addAudioEvent( &soundToPlay );

		//Play the unit voice acknowledgement for upgrading weapons.
		//Already handled by the "move order"
		//const AudioEventRTS *soundToPlayPtr = other->getTemplate()->getPerUnitSound( "VoiceSalvage" );
		//soundToPlay = *soundToPlayPtr;
		//soundToPlay.setObjectID( other->getID() );
		//TheAudio->addAudioEvent( &soundToPlay );
	}
	else if( eligibleForLevel( other ) && testLevelChance() )
	{
		doLevelGain( other );

		//Sound will play in
		//soundToPlay = TheAudio->getMiscAudio()->m_unitPromoted;
	}
	else // just assume the testMoneyChance
	{
		doMoney( other );
		AudioEventRTS soundToPlay = TheAudio->getMiscAudio()->m_crateMoney;
		soundToPlay.setObjectID( other->getID() );
		TheAudio->addAudioEvent(&soundToPlay);
	}

	other->getControllingPlayer()->getAcademyStats()->recordSalvageCollected();

	return TRUE;
}

// ------------------------------------------------------------------------------------------------
Bool SalvageCrateCollide::eligibleForWeaponSet( Object *other )
{
	if( other == nullptr )
		return FALSE;

	// A kindof marks eligibility, and you must not be fully upgraded
	if( !other->isKindOf(KINDOF_WEAPON_SALVAGER) )
		return FALSE;
	if( other->testWeaponSetFlag(WEAPONSET_CRATEUPGRADE_TWO) )
		return FALSE;

	return TRUE;
}

// ------------------------------------------------------------------------------------------------
Bool SalvageCrateCollide::eligibleForArmorSet( Object *other )
{
	if( other == nullptr )
		return FALSE;

	// A kindof marks eligibility, and you must not be fully upgraded
	if( !other->isKindOf(KINDOF_ARMOR_SALVAGER) )
		return FALSE;
	if( other->testArmorSetFlag(ARMORSET_CRATE_UPGRADE_TWO) )
		return FALSE;

	return TRUE;
}

// ------------------------------------------------------------------------------------------------
Bool SalvageCrateCollide::eligibleForLevel( Object *other )
{
	if( other == nullptr )
		return FALSE;

	// Sorry, you are max level
	if( other->getExperienceTracker()->getVeterancyLevel() == LEVEL_HEROIC )
		return FALSE;

	// Sorry, you can't gain levels
	if( !other->getExperienceTracker()->isTrainable() )
		return FALSE;

	return TRUE;
}

// ------------------------------------------------------------------------------------------------
Bool SalvageCrateCollide::testWeaponChance()
{
	const SalvageCrateCollideModuleData *md = getSalvageCrateCollideModuleData();
	if( md->m_weaponChance == 1.0f )
		return TRUE; // don't waste a random number for a 100%

	Real randomNumber = GameLogicRandomValueReal( 0, 1 );
	if( randomNumber < md->m_weaponChance )
		return TRUE;

	return FALSE;
}

// ------------------------------------------------------------------------------------------------
Bool SalvageCrateCollide::testLevelChance()
{
	const SalvageCrateCollideModuleData *md = getSalvageCrateCollideModuleData();
	if( md->m_levelChance == 1.0f )
		return TRUE; // don't waste a random number for a 100%

	Real randomNumber = GameLogicRandomValueReal( 0, 1 );
	if( randomNumber < md->m_levelChance )
		return TRUE;

	return FALSE;
}

// ------------------------------------------------------------------------------------------------
void SalvageCrateCollide::doWeaponSet( Object *other )
{
	if( other->testWeaponSetFlag( WEAPONSET_CRATEUPGRADE_ONE ) )
	{
		other->clearWeaponSetFlag( WEAPONSET_CRATEUPGRADE_ONE );
		other->setWeaponSetFlag( WEAPONSET_CRATEUPGRADE_TWO );
	}
	else
	{
		other->setWeaponSetFlag( WEAPONSET_CRATEUPGRADE_ONE );
	}
}

// ------------------------------------------------------------------------------------------------
void SalvageCrateCollide::doArmorSet( Object *other )
{
	if( other->testArmorSetFlag( ARMORSET_CRATE_UPGRADE_ONE ) )
	{
		other->clearArmorSetFlag( ARMORSET_CRATE_UPGRADE_ONE );
		other->setArmorSetFlag( ARMORSET_CRATE_UPGRADE_TWO );

		other->clearAndSetModelConditionState(MODELCONDITION_ARMORSET_CRATEUPGRADE_ONE, MODELCONDITION_ARMORSET_CRATEUPGRADE_TWO);
	}
	else
	{
		other->setArmorSetFlag( ARMORSET_CRATE_UPGRADE_ONE );

		other->setModelConditionState(MODELCONDITION_ARMORSET_CRATEUPGRADE_ONE);
	}
}

// ------------------------------------------------------------------------------------------------
void SalvageCrateCollide::doLevelGain( Object *other )
{
	other->getExperienceTracker()->gainExpForLevel( 1 );
}

// ------------------------------------------------------------------------------------------------
void SalvageCrateCollide::doMoney( Object *other )
{
	const SalvageCrateCollideModuleData *md = getSalvageCrateCollideModuleData();

	Int money;
	if( md->m_minimumMoney != md->m_maximumMoney )// Random value doesn't like to get a constant range
		money = GameLogicRandomValue( md->m_minimumMoney, md->m_maximumMoney );
	else
		money = md->m_minimumMoney;

	if( money > 0 )
	{
		// Native salvage pickups are earned credits, not passive income.
        // Preserve stock crate creation, eligibility, upgrade and cash amounts.
        other->getControllingPlayer()->getMoney()->deposit( money, TRUE, TRUE, TRUE );
		other->getControllingPlayer()->getScoreKeeper()->addMoneyEarned( money );

		//Display cash income floating over the crate.  Position is me, everything else is them.
		UnicodeString moneyString;
		moneyString.format( TheGameText->fetch( "GUI:AddCash" ), money );
		Coord3D pos;
		pos.set( *getObject()->getPosition() );
		pos.z += 10.0f; //add a little z to make it show up above the unit.
		Color color = other->getControllingPlayer()->getPlayerColor() | GameMakeColor( 0, 0, 0, 230 );
		TheInGameUI->addFloatingText( moneyString, &pos, color );
	}
}

// ------------------------------------------------------------------------------------------------
/** CRC */
// ------------------------------------------------------------------------------------------------
void SalvageCrateCollide::crc( Xfer *xfer )
{

	// extend base class
	CrateCollide::crc( xfer );

}

// ------------------------------------------------------------------------------------------------
/** Xfer method
	* Version Info:
	* 1: Initial version */
// ------------------------------------------------------------------------------------------------
void SalvageCrateCollide::xfer( Xfer *xfer )
{

	// version
	XferVersion currentVersion = 1;
	XferVersion version = currentVersion;
	xfer->xferVersion( &version, currentVersion );

	// extend base class
	CrateCollide::xfer( xfer );

}

// ------------------------------------------------------------------------------------------------
/** Load post process */
// ------------------------------------------------------------------------------------------------
void SalvageCrateCollide::loadPostProcess()
{

	// extend base class
	CrateCollide::loadPostProcess();

}

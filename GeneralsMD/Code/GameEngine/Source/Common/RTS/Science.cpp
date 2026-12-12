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

// FILE: Science.cpp /////////////////////////////////////////////////////////
// Created:   Steven Johnson, October 2001
// Desc:      @todo
//-----------------------------------------------------------------------------

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/INI.h"
#include "Common/Player.h"
#include "Common/Science.h"
#include "Common/PlayerTemplate.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"

ScienceStore* TheScienceStore = nullptr;

// The promotion buttons unlock existing abilities only. These identifiers are
// registered in a fixed order on every peer; purchases use MSG_PURCHASE_SCIENCE.
namespace {
struct SalvageSkill { const char *key; const wchar_t *name, *description; Int role, rank, prerequisite; };
const SalvageSkill salvageSkills[] = {
    {"SCIENCE_SalvageRepair", L"Expert Pilot", L"Retain standard field repair: repair the allied vehicle you occupy by 5% of its maximum health per second, or the building you occupy by 1% per second. Vehicles piloted by this hero also gain 25% more weapon range, damage and firing rate. Rank 1.", -1,1,-1},
    {"SCIENCE_SalvageCrew", L"Crew Fire Rate", L"Increases an allied vehicle's firing rate by 50% while this hero is aboard. Rank 2 for Lotus; rank 1 for Burton and Kell.", -1,1,-1},
    {"SCIENCE_SalvageBuildingCharge", L"Remote Demolition", L"Unlock remotely detonated charges. Five-second timed charges are available from the start. Rank 4.", 0,4,-1},
    {"SCIENCE_SalvageVehicleCharge", L"Vehicle Demolition", L"Demolition charges clear enemy crews and leave vehicles at 10% health or less, ready to capture. Rank 3.", 0,3,-1},
    {"SCIENCE_SalvageAircraftRifle", L"Aircraft Targeting", L"Engage enemy aircraft with Colonel Burton's rifle. Rank 4.", 0,4,-1},
    {"SCIENCE_SalvageDriverSnipe", L"Driver Sniping", L"Snipe an enemy vehicle's driver to leave the vehicle available for capture. Rank 2.", 2,2,-1},
    {"SCIENCE_SalvageGarrisonSnipe", L"Garrison Sniping", L"Snipe enemy vehicle drivers from garrisoned buildings or allied vehicles. Requires Driver Sniping. Rank 3.", 2,3,5},
    {"SCIENCE_SalvageVehicleSnipe", L"Vehicle Sniping (retired)", L"Merged into Garrison Sniping.", -2,4,5},
    {"SCIENCE_SalvageBuildingCapture", L"Building Capture", L"Capture enemy-owned buildings with Black Lotus. Neutral building capture and the manual tranquilliser attack are available from the start. Rank 3.", 1,3,-1},
    {"SCIENCE_SalvageStealthHeal", L"Stealth Healing", L"Recover 5% of maximum health per second while undetected and concealed. Rank 1.", 1,1,-1},
    {"SCIENCE_SalvageAirHack", L"Aircraft Hacking", L"Hack enemy aircraft to disable their flight controls and bring them down. Rank 4.", 1,4,-1},
    {"SCIENCE_SalvageVehicleHack", L"Vehicle Hacking", L"Hack ground vehicles to eject enemy drivers and leave them available for infantry boarding. Rank 2.", 1,2,-1},
    // TheSuperHackers @tweak Copilot 11/12/2026 Make Sniper Frenzy available at rank 3.
    {"SCIENCE_SalvageSniperFrenzy", L"Sniper Frenzy", L"Each consecutive sniper or anti-tank shot increases firing speed and range by 10 percentage points, up to 400% speed and 200% range. Resets when no eligible targets remain in range. Rank 3.", 2,3,-1},
    {"SCIENCE_SalvageIncendiary", L"Overdrive", L"Each consecutive rifle shot increases firing speed by 10 percentage points, up to 150% of normal. Resets when no eligible targets remain in range. Rank 5.",0,5,-1},
    {"SCIENCE_SalvageEMP", L"Conversion Bolts", L"Activate for 20 seconds: shoot nearby enemy infantry every 0.5 seconds and immediately recruit them. No contact required. Recharge 120 seconds. Rank 4.",1,4,-1},
    {"SCIENCE_SalvageAntiTank", L"Anti-Tank Rounds", L"Rifle hits ground vehicles for 120 damage per shot. When active, use Driver Sniping manually to capture vehicles. Activate for 20 seconds with a 120 second recharge; permanent once unlocked in Solo Mode. Rank 4.",2,4,-1},
    {"SCIENCE_SalvageLotusAutoAttack", L"Crossbow Auto-Attack", L"Automatically tranquilize nearby enemy infantry while idle. Rank 3.",1,3,-1},
    {"SCIENCE_SalvageExtraction", L"Emergency Extraction", L"Call a double-health Combat Chinook to airlift the closest fallen ally to an allied Command Center. Revive at 50% health. Recharge 180 seconds. Rank 5.", -1,5,-1}
};
ScienceType salvageSkillIds[ARRAY_SIZE(salvageSkills)];
}
Int operationSalvageSkillRole(const Player *player)
{
    if (!TheGameLogic || !TheGameLogic->isInLanGame() || !operationSalvageOpeningEnabled() ||
        !operationSalvageParticipant(player) || !player->getPlayerTemplate()) return -1;
    const AsciiString &faction=player->getPlayerTemplate()->getName();
    return faction.compareNoCase("FactionAmerica")==0?0:
           faction.compareNoCase("FactionChina")==0?1:
           faction.compareNoCase("FactionGLA")==0?2:-1;
}
Int operationSalvageSkillIndex(ScienceType science)
{
    for(Int i=0;i<ARRAY_SIZE(salvageSkills);++i)
        if(salvageSkillIds[i]==science)return i;
    return -1;
}
ScienceType operationSalvageSkillId(Int index)
{
    return index>=0 && index<ARRAY_SIZE(salvageSkills)?salvageSkillIds[index]:SCIENCE_INVALID;
}
bool operationSalvageSkillUnlocked(const Object *hero,Int index)
{
    if(!hero || !hero->isKindOf(KINDOF_HERO) || !hero->getName().startsWithNoCase("salvage_hero_"))return true;
    const Player *owner=hero->getControllingPlayer();
    if(operationSalvageSkillRole(owner)<0)return true;
    return owner->hasScience(operationSalvageSkillId(index));
}
bool operationSalvageSnipeUnlocked(const Object *hero)
{
    // Driver Snipe is required for Kell to snipe at all. Garrison Sniping is
    // the separate rank-3 upgrade that enables the same weapon while Kell is
    // contained in a firing building or allied vehicle.
    if(!operationSalvageSkillUnlocked(hero,5))return false;
    return !hero || !hero->isContained() || operationSalvageSkillUnlocked(hero,6);
}
bool operationSalvageSkillMatches(const Player *player,Int index)
{
    const Int role=operationSalvageSkillRole(player);
    return role>=0 && index>=0 && index<ARRAY_SIZE(salvageSkills) &&
        (salvageSkills[index].role==-1 || salvageSkills[index].role==role);
}
// The UI and purchase validation use the same role-specific unlock rank.
Int operationSalvageSkillRank(const Player *player,Int index)
{
    if(!operationSalvageSkillMatches(player,index))return -1;
    return index==1 && operationSalvageSkillRole(player)==1?2:salvageSkills[index].rank;
}



//-----------------------------------------------------------------------------
void ScienceStore::init()
{
	DEBUG_ASSERTCRASH(m_sciences.empty(), ("Hmm"));
	m_sciences.clear();
    for(Int i=0;i<ARRAY_SIZE(salvageSkills);++i)
    {
        ScienceInfo *info=newInstance(ScienceInfo);
        info->m_science=(ScienceType)NAMEKEY(salvageSkills[i].key);
        salvageSkillIds[i]=info->m_science;
        info->m_name.set(salvageSkills[i].name);
        info->m_description.set(salvageSkills[i].description);
        info->m_sciencePurchasePointCost=1;
        info->m_grantable=false;
        m_sciences.push_back(info);
    }
}

//-----------------------------------------------------------------------------
ScienceStore::~ScienceStore()
{
	// nope.
	//m_sciences.clear();

	// go through all sciences and delete any overrides
	for (ScienceInfoVec::iterator it = m_sciences.begin(); it != m_sciences.end(); /*++it*/)
	{
		ScienceInfo* si = *it;
		++it;
		deleteInstance(si);
	}
}

//-----------------------------------------------------------------------------
void ScienceStore::reset()
{
	// nope.
	//m_sciences.clear();

	// go through all sciences and delete any overrides
	for (ScienceInfoVec::iterator it = m_sciences.begin(); it != m_sciences.end(); /*++it*/)
	{
		ScienceInfo* si = *it;
		Overridable* temp = si->deleteOverrides();
		if (!temp)
		{
			it = m_sciences.erase(it);
		}
		else
		{
			++it;
		}
	}
}

//-----------------------------------------------------------------------------
ScienceType ScienceStore::getScienceFromInternalName(const AsciiString& name) const
{
	if (name.isEmpty())
		return SCIENCE_INVALID;
	NameKeyType nkt = TheNameKeyGenerator->nameToKey(name);
	ScienceType st = (ScienceType)nkt;
	return st;
}

//-----------------------------------------------------------------------------
AsciiString ScienceStore::getInternalNameForScience(ScienceType science) const
{
	if (science == SCIENCE_INVALID)
		return AsciiString::TheEmptyString;
	NameKeyType nk = (NameKeyType)(science);
	return TheNameKeyGenerator->keyToName(nk);
}

//-----------------------------------------------------------------------------
// return a vector of all the currently-known science names
// NOTE: this is really only for use by WorldBuilder! Please
// do not use it in RTS!
std::vector<AsciiString> ScienceStore::friend_getScienceNames() const
{
	std::vector<AsciiString> v;
	for (ScienceInfoVec::const_iterator it = m_sciences.begin(); it != m_sciences.end(); ++it)
	{
		const ScienceInfo* si = (const ScienceInfo*)(*it)->getFinalOverride();
		NameKeyType nk = (NameKeyType)(si->m_science);
		v.push_back(TheNameKeyGenerator->keyToName(nk));
	}
	return v;
}

//-----------------------------------------------------------------------------
void ScienceInfo::addRootSciences(ScienceVec& v) const
{
	if (m_prereqSciences.empty())
	{
		// we're a root. add ourselves.
		if (std::find(v.begin(), v.end(), m_science) == v.end())
			v.push_back(m_science);
	}
	else
	{
		// we're not a root. add the roots of all our prereqs.
		for (ScienceVec::const_iterator it = m_prereqSciences.begin(); it != m_prereqSciences.end(); ++it)
		{
			const ScienceInfo* si = TheScienceStore->findScienceInfo(*it);
			if (si)
				si->addRootSciences(v);
		}
	}
}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
const ScienceInfo* ScienceStore::findScienceInfo(ScienceType st) const
{
	for (ScienceInfoVec::const_iterator it = m_sciences.begin(); it != m_sciences.end(); ++it)
	{
		const ScienceInfo* si = (const ScienceInfo*)(*it)->getFinalOverride();
		if (si->m_science == st)
		{
			return si;
		}
	}
	return nullptr;
}

//-----------------------------------------------------------------------------
/*static*/ void ScienceStore::friend_parseScienceDefinition( INI* ini )
{
	const char* c = ini->getNextToken();
	NameKeyType nkt = NAMEKEY(c);
	ScienceType st = (ScienceType)nkt;

	if (TheScienceStore)
	{

		static const FieldParse myFieldParse[] =
		{
			{ "PrerequisiteSciences", INI::parseScienceVector, nullptr, offsetof( ScienceInfo, m_prereqSciences ) },
			{ "SciencePurchasePointCost", INI::parseInt, nullptr, offsetof( ScienceInfo, m_sciencePurchasePointCost ) },
			{ "IsGrantable", INI::parseBool, nullptr, offsetof( ScienceInfo, m_grantable ) },
			{ "DisplayName", INI::parseAndTranslateLabel, nullptr, offsetof( ScienceInfo, m_name) },
			{ "Description", INI::parseAndTranslateLabel, nullptr, offsetof( ScienceInfo, m_description) },
			{ nullptr, nullptr, nullptr, 0 }
		};

		ScienceInfo* info = nullptr;

		// see if the science already exists. (can't use findScienceInfo() since it is const and should remain so.)
		for (ScienceInfoVec::iterator it = TheScienceStore->m_sciences.begin(); it != TheScienceStore->m_sciences.end(); ++it)
		{
			// note that we don't use getFinalOverride here. this is correct and as-desired.
			if ((*it)->m_science == st)
			{
				info = *it;
				break;
			}
		}

		if (ini->getLoadType() == INI_LOAD_CREATE_OVERRIDES)
		{
			ScienceInfo* newInfo = newInstance(ScienceInfo);

			if (info == nullptr)
			{
				// only add if it's not overriding an existing one.
				info = newInfo;
				info->markAsOverride();	// yep, so we will get cleared on reset()
				TheScienceStore->m_sciences.push_back(info);
			}
			else
			{
				// copy data from final override to 'newInfo' as a set of initial default values
				info = (ScienceInfo*)(info->friend_getFinalOverride());

				*newInfo = *info;
				info->setNextOverride(newInfo);
				newInfo->markAsOverride();	// must do AFTER the copy

				// use the newly created override for us to set values with etc
				info = newInfo;
				//TheScienceStore->m_sciences.push_back(info);	// NO, BAD, WRONG -- don't add in this case.
			}
		}
		else
		{
			if (info != nullptr)
			{
				DEBUG_CRASH(("duplicate science %s!",c));
				throw INI_INVALID_DATA;
			}
			info = newInstance(ScienceInfo);
			TheScienceStore->m_sciences.push_back(info);
		}

		ini->initFromINI(info, myFieldParse);
		info->m_science = st;
		info->addRootSciences(info->m_rootSciences);
	}
}

//-----------------------------------------------------------------------------
Int ScienceStore::getSciencePurchaseCost(ScienceType st) const
{
	const ScienceInfo* si = findScienceInfo(st);
	if (si)
	{
		return si->m_sciencePurchasePointCost;
	}
	else
	{
		return 0;
	}
}

//-----------------------------------------------------------------------------
Bool ScienceStore::isScienceGrantable(ScienceType st) const
{
	const ScienceInfo* si = findScienceInfo(st);
	if (si)
	{
		return si->m_grantable;
	}
	else
	{
		return false;
	}
}

//-----------------------------------------------------------------------------
Bool ScienceStore::getNameAndDescription(ScienceType st, UnicodeString& name, UnicodeString& description) const
{
	const ScienceInfo* si = findScienceInfo(st);
	if (si)
	{
		name = si->m_name;
		description = si->m_description;
		return true;
	}
	else
	{
		return false;
	}
}

//-----------------------------------------------------------------------------
Bool ScienceStore::playerHasPrereqsForScience(const Player* player, ScienceType st) const
{
    const Int skill=operationSalvageSkillIndex(st);
    if(skill>=0)
        return operationSalvageSkillMatches(player,skill) &&
            player->getRankLevel()>=operationSalvageSkillRank(player,skill) &&
            (salvageSkills[skill].prerequisite<0 || player->hasScience(salvageSkillIds[salvageSkills[skill].prerequisite]));

	const ScienceInfo* si = findScienceInfo(st);
	if (si)
	{
		for (ScienceVec::const_iterator it2 = si->m_prereqSciences.begin(); it2 != si->m_prereqSciences.end(); ++it2)
		{
			if (!player->hasScience(*it2))
			{
				return false;
			}
		}
		return true;
	}
	else
	{
		return false;
	}
}

//-----------------------------------------------------------------------------
Bool ScienceStore::playerHasRootPrereqsForScience(const Player* player, ScienceType st) const
{
    const Int skill=operationSalvageSkillIndex(st);
    if(skill>=0)return operationSalvageSkillMatches(player,skill);

	const ScienceInfo* si = findScienceInfo(st);
	if (si)
	{
		for (ScienceVec::const_iterator it2 = si->m_rootSciences.begin(); it2 != si->m_rootSciences.end(); ++it2)
		{
			if (!player->hasScience(*it2))
			{
				return false;
			}
		}
		return true;
	}
	else
	{
		return false;
	}
}

//-----------------------------------------------------------------------------
/** return a list of the sciences the given player can purchase now, and a list he might be able to purchase in the future,
	but currently lacks prereqs or points for. (either might be an empty list) */
void ScienceStore::getPurchasableSciences(const Player* player, ScienceVec& purchasable, ScienceVec& potentiallyPurchasable) const
{
	purchasable.clear();
	potentiallyPurchasable.clear();
	for (ScienceInfoVec::const_iterator it = m_sciences.begin(); it != m_sciences.end(); ++it)
	{
		const ScienceInfo* si = (const ScienceInfo*)(*it)->getFinalOverride();

		if (si->m_sciencePurchasePointCost == 0)
		{
			// 0 means "cannot be purchased"
			continue;
		}

		if (player->hasScience(si->m_science))
		{
			continue;
		}

		if (playerHasPrereqsForScience(player, si->m_science))
		{
			purchasable.push_back(si->m_science);
		}
		else if (playerHasRootPrereqsForScience(player, si->m_science))
		{
			potentiallyPurchasable.push_back(si->m_science);
		}
	}
}

//-----------------------------------------------------------------------------
// this is intended ONLY for use by INI::scanScience.
// Don't use it anywhere else. In particular, never, ever, ever
// call this with a hardcoded science name. (srj)
ScienceType ScienceStore::friend_lookupScience(const char* scienceName) const
{
	NameKeyType nkt = NAMEKEY(scienceName);
	ScienceType st = (ScienceType)nkt;
	if (!isValidScience(st))
	{
		DEBUG_CRASH(("Science name %s not known! (Did you define it in Science.ini?)",scienceName));
		throw INI_INVALID_DATA;
	}
	return st;
}

//-----------------------------------------------------------------------------
Bool ScienceStore::isValidScience(ScienceType st) const
{
	const ScienceInfo* si = findScienceInfo(st);
	return si != nullptr;
}

//-----------------------------------------------------------------------------
void INI::parseScienceDefinition( INI* ini )
{
	ScienceStore::friend_parseScienceDefinition(ini);
}


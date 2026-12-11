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

///////////////////////////////////////////////////////////////////////////////////////
// FILE: LanGameOptionsMenu.cpp
// Author: Chris Huybregts, October 2001
// Description: Lan Game Options Menu
///////////////////////////////////////////////////////////////////////////////////////
#include <cstdlib>
#include "GameClient/SalvageMenuTheme.h"
#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine


#include "Common/PlayerTemplate.h"
#include "Common/GameEngine.h"
#include "Common/UserPreferences.h"
#include "Common/QuotedPrintable.h"
#include "GameClient/AnimateWindowManager.h"
#include "GameClient/WindowLayout.h"
#include "GameClient/Gadget.h"
#include "GameClient/Shell.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GadgetComboBox.h"
#include "GameClient/GadgetTextEntry.h"
#include "GameClient/GadgetStaticText.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/GadgetCheckBox.h"
#include "GameClient/MessageBox.h"
#include "GameClient/MapUtil.h"
#include "Common/SalvageBattlefield.h"
#include "GameClient/Mouse.h"
#include "GameClient/GameWindowTransitions.h"
#include "GameClient/ChallengeGenerals.h"
#include "GameNetwork/GameSpy/LobbyUtils.h"

#include "GameNetwork/FirewallHelper.h"
#include "GameNetwork/LANAPI.h"
#include "GameNetwork/IPEnumeration.h"
#include "GameNetwork/LANAPICallbacks.h"
#include "Common/MultiplayerSettings.h"
#include "GameClient/GameText.h"
#include "GameNetwork/GUIUtil.h"


extern char *LANnextScreen;
extern Bool LANisShuttingDown;
extern Bool LANbuttonPushed;
extern void MapSelectorTooltip(GameWindow *window, WinInstanceData *instData,	UnsignedInt mouse);
extern void gameAcceptTooltip(GameWindow *window, WinInstanceData *instData, UnsignedInt mouse);
Color white = GameMakeColor( 255, 255, 255, 255 );
static bool s_isIniting = FALSE;
// window ids ------------------------------------------------------------------------------
static NameKeyType parentLanGameOptionsID = NAMEKEY_INVALID;

static NameKeyType comboBoxPlayerID[MAX_SLOTS] = { NAMEKEY_INVALID,NAMEKEY_INVALID,
																											NAMEKEY_INVALID,NAMEKEY_INVALID,
																											NAMEKEY_INVALID,NAMEKEY_INVALID,
																											NAMEKEY_INVALID,NAMEKEY_INVALID };

static NameKeyType buttonAcceptID[MAX_SLOTS] = { NAMEKEY_INVALID,NAMEKEY_INVALID,
																									NAMEKEY_INVALID,NAMEKEY_INVALID,
																									NAMEKEY_INVALID,NAMEKEY_INVALID,
																									NAMEKEY_INVALID,NAMEKEY_INVALID };

static NameKeyType comboBoxColorID[MAX_SLOTS] = { NAMEKEY_INVALID,NAMEKEY_INVALID,
																										NAMEKEY_INVALID,NAMEKEY_INVALID,
																										NAMEKEY_INVALID,NAMEKEY_INVALID,
																										NAMEKEY_INVALID,NAMEKEY_INVALID };

static NameKeyType comboBoxPlayerTemplateID[MAX_SLOTS] = { NAMEKEY_INVALID,NAMEKEY_INVALID,
																										NAMEKEY_INVALID,NAMEKEY_INVALID,
																										NAMEKEY_INVALID,NAMEKEY_INVALID,
																										NAMEKEY_INVALID,NAMEKEY_INVALID };

static NameKeyType comboBoxTeamID[MAX_SLOTS] = { NAMEKEY_INVALID,NAMEKEY_INVALID,
																										NAMEKEY_INVALID,NAMEKEY_INVALID,
																										NAMEKEY_INVALID,NAMEKEY_INVALID,
																										NAMEKEY_INVALID,NAMEKEY_INVALID };

//static NameKeyType buttonStartPositionID[MAX_SLOTS] = { NAMEKEY_INVALID,NAMEKEY_INVALID,
//																										NAMEKEY_INVALID,NAMEKEY_INVALID,
//																										NAMEKEY_INVALID,NAMEKEY_INVALID,
//																										NAMEKEY_INVALID,NAMEKEY_INVALID };

static NameKeyType buttonMapStartPositionID[MAX_SLOTS] = { NAMEKEY_INVALID,NAMEKEY_INVALID,
																										NAMEKEY_INVALID,NAMEKEY_INVALID,
																										NAMEKEY_INVALID,NAMEKEY_INVALID,
																										NAMEKEY_INVALID,NAMEKEY_INVALID };

static NameKeyType textEntryChatID = NAMEKEY_INVALID;
static NameKeyType textEntryMapDisplayID = NAMEKEY_INVALID;
static NameKeyType buttonBackID = NAMEKEY_INVALID;
static NameKeyType buttonStartID = NAMEKEY_INVALID;
static NameKeyType buttonChatID = NAMEKEY_INVALID;
static NameKeyType buttonSelectMapID = NAMEKEY_INVALID;
static NameKeyType checkboxLimitSuperweaponsID = NAMEKEY_INVALID;
static NameKeyType comboBoxStartingCashID = NAMEKEY_INVALID;
static NameKeyType windowMapID = NAMEKEY_INVALID;
// Window Pointers ------------------------------------------------------------------------
static GameWindow *parentLanGameOptions = nullptr;
static GameWindow *buttonBack = nullptr;
static GameWindow *buttonStart = nullptr;
static GameWindow *buttonSelectMap = nullptr;
static GameWindow *buttonChat = nullptr;
static GameWindow *textEntryChat = nullptr;
static GameWindow *textEntryMapDisplay = nullptr;
static GameWindow *checkboxLimitSuperweapons = nullptr;
static GameWindow *comboBoxStartingCash = nullptr;
static GameWindow *windowMap = nullptr;
static GameWindow *checkboxResync = nullptr;
static GameWindow *buttonCheckpoint=nullptr;
static NameKeyType buttonCheckpointID=NAMEKEY_INVALID;
#include "Common/GameState.h"
#include <commdlg.h>
#pragma comment(lib,"comdlg32.lib")
extern HWND ApplicationHWnd;
extern bool privateLanLobbyCheckpointSelected();
extern bool privateLanLobbySelectCheckpoint(const char *path);
#include "CameraHeightDropdown.h"
static GameWindow *cameraHeightDropdown = nullptr;
static NameKeyType cameraHeightDropdownID = NAMEKEY_INVALID;
static bool updatingCameraHeightDropdown = false;
static GameWindow *superweaponDropdown = nullptr;
static NameKeyType superweaponDropdownID = NAMEKEY_INVALID;
static bool updatingSuperweaponDropdown = false;
static NameKeyType checkboxResyncID = NAMEKEY_INVALID;
static bool resyncEnabled=false;
static bool updatingResyncCheckbox=false;
static bool updatingSalvageFogCheckbox=false;
static GameWindow *checkboxUnlimitedAIMoney = nullptr;
static NameKeyType checkboxUnlimitedAIMoneyID = NAMEKEY_INVALID;
static bool updatingUnlimitedAIMoney=false;
static GameWindow *checkboxSalvageSolo=nullptr;
static NameKeyType checkboxSalvageSoloID=NAMEKEY_INVALID;
static bool updatingSalvageSolo=false;
static Int salvageHumanCount(const GameInfo *game)
{
    Int count=0;
    for(Int i=0;game && i<MAX_SLOTS;++i)
        if(game->getConstSlot(i) && game->getConstSlot(i)->isHuman())++count;
    return count;
}
extern bool privateLanLobbyBegin();
extern bool privateLanLobbyOptedIn();
extern bool privateLanLobbySetOptIn(bool enabled);
static void handleUnlimitedAIMoneyClick()
{
    if(updatingUnlimitedAIMoney || s_isIniting || !TheLAN) return;
    LANGameInfo *game=TheLAN->GetMyGame();
    if(!game || !game->amIHost() || !checkboxUnlimitedAIMoney) return;
    const Bool enabled=GadgetCheckBoxIsChecked(checkboxUnlimitedAIMoney);
    if(enabled != game->getUnlimitedAIMoney())
    {
        game->setUnlimitedAIMoney(enabled);
        game->resetAccepted();
        TheLAN->RequestGameOptions(GenerateGameOptionsString(),true);
        lanUpdateSlotList();
    }
}
extern bool privateLanLobbyCanAccept();
extern bool privateLanLobbyHostRequiresOptIn();
extern bool applyPrivateLanSessionCode(const char *code);
extern void privateLanLobbyCompatibilityReset();

static bool fixedSalvageLobby()
{
    const LANGameInfo *game=TheLAN?TheLAN->GetMyGame():nullptr;
    return GetEnvironmentVariableA("GENERALS_SALVAGE_LAN_PREVIEW",nullptr,0) &&
        game && findSalvageBattlefield(game->getMap());
}
static bool salvageLobbyStarting=false;
static bool applyingSalvageLobby=false;

static void updateCheckpointControl(){
    if(!buttonCheckpoint || !TheLAN)return;
    const bool host=TheLAN->AmIHost();
    buttonCheckpoint->winHide(!host);
    buttonCheckpoint->winEnable(host && privateLanLobbyOptedIn());
    buttonCheckpoint->winSetText(UnicodeString(privateLanLobbyCheckpointSelected()?L"NEW MISSION":L"LOAD CHECKPOINT"));
}
static void createCheckpointControl(){
    if(!buttonStart || !buttonBack || !parentLanGameOptions || !TheLAN->AmIHost())return;
    GameWindow *parent=buttonStart->winGetParent();
    if(!parent || parent!=buttonBack->winGetParent())return;
    Int x,y,w,h,bx,by,bw,bh;buttonStart->winGetPosition(&x,&y);buttonStart->winGetSize(&w,&h);
    buttonBack->winGetPosition(&bx,&by);buttonBack->winGetSize(&bw,&bh);
    const Int gap=max(4,w/15),available=bx-x-w-gap*2;
    if(available<80 || abs(by-y)>h/2)return;
    const Int width=min(available,w+gap*2),left=x+w+gap+(available-width)/2;
    buttonCheckpointID=TheNameKeyGenerator->nameToKey("LanGameOptionsMenu.wnd:PrivateCheckpointSelect");
    buttonCheckpoint=TheWindowManager->winGetWindowFromId(parentLanGameOptions,buttonCheckpointID);
    if(!buttonCheckpoint){
        buttonCheckpoint=TheWindowManager->gogoGadgetPushButton(parent,
            WIN_STATUS_ENABLED|WIN_STATUS_IMAGE,left,y,width,h,
            buttonStart->winGetInstanceData(),buttonStart->winGetFont(),FALSE);
        if(buttonCheckpoint){
            buttonCheckpoint->winSetWindowId(buttonCheckpointID);
            buttonCheckpoint->winSetOwner(parentLanGameOptions);
            buttonCheckpoint->winSetTooltip(UnicodeString(L"Resume an exported private match. Original players, map and settings must match. Save and metadata transfer automatically."));
        }
    }
    updateCheckpointControl();
}
static void updateResyncControls()
{
    if(!checkboxResync)return;
    resyncEnabled=privateLanLobbyOptedIn();updateCheckpointControl();
    if(GadgetCheckBoxIsChecked(checkboxResync)!=resyncEnabled)
    {
        // GadgetCheckBoxSetChecked sends GBM_SELECTED synchronously.
        updatingResyncCheckbox=true;
        GadgetCheckBoxSetChecked(checkboxResync,resyncEnabled);
        updatingResyncCheckbox=false;
    }
}
static void createResyncControls()
{
    if(!parentLanGameOptions || !checkboxLimitSuperweapons) return;
    resyncEnabled=privateLanLobbyBegin();
    checkboxResyncID=TheNameKeyGenerator->nameToKey("LanGameOptionsMenu.wnd:PrivateResyncToggle");
    checkboxResync=TheWindowManager->winGetWindowFromId(parentLanGameOptions,checkboxResyncID);
    Int w=0,h=0; parentLanGameOptions->winGetSize(&w,&h);
    if(w<=0 || h<=0)return;
    if(!checkboxResync)
    {
        // Derive coordinates from the actual menu, including scaled stock or modded layouts.
        GameWindow *rowParent=checkboxLimitSuperweapons->winGetParent();
        GameWindow *controlParent=parentLanGameOptions;
        Int x=w*326/800,y=h*48/600,cw=w*240/800,ch=h*34/600;
        Int limitX=0,limitY=0,limitW=0,limitH=0,rowW=0,rowH=0;
        checkboxLimitSuperweapons->winGetPosition(&limitX,&limitY);
        checkboxLimitSuperweapons->winGetSize(&limitW,&limitH);
        if(rowParent && comboBoxStartingCash && comboBoxStartingCash->winGetParent()==rowParent)
        {
            rowParent->winGetSize(&rowW,&rowH);
            Int cashX=0,cashY=0,cashW=0,cashH=0;
            comboBoxStartingCash->winGetPosition(&cashX,&cashY);
            comboBoxStartingCash->winGetSize(&cashW,&cashH);
            const Int gap=w*10/800, desiredW=w*205/800;
            const Int farthestLeft=rowW-gap-limitW-gap-desiredW;
            const Int left=limitX<farthestLeft?limitX:farthestLeft;
            // Avoid starting-cash controls, the player list and chat. If a mod's
            // layout has no usable space, retain a checkbox in the old header area.
            if(limitY<cashY+cashH && cashY<limitY+limitH &&
               left>=cashX+cashW+gap && limitY>=0 && limitY+limitH<=rowH &&
               desiredW>0 && limitW>0 && limitH>0)
            {
                checkboxLimitSuperweapons->winSetPosition(left,limitY);
                controlParent=rowParent;
                x=left+limitW+gap;y=limitY;cw=desiredW;ch=limitH;
            }
        }
        checkboxResync=TheWindowManager->gogoGadgetCheckbox(controlParent,
            WIN_STATUS_ENABLED|(checkboxLimitSuperweapons->winGetStatus()&WIN_STATUS_IMAGE),
            x,y,cw,ch,checkboxLimitSuperweapons->winGetInstanceData(),checkboxLimitSuperweapons->winGetFont(),FALSE);
        if(checkboxResync)
        {
            checkboxResync->winSetWindowId(checkboxResyncID);
            checkboxResync->winSetOwner(parentLanGameOptions);
            checkboxResync->winSetFont(checkboxLimitSuperweapons->winGetFont());
            GadgetCheckBoxSetText(checkboxResync,UnicodeString(L"Re-sync on mismatch"));
            checkboxResync->winSetTooltip(UnicodeString(L"Trusted matches only. Everyone must tick before Accept. Session key is automatic. F8 tests re-sync."));
        }
        else if(controlParent==rowParent)
            checkboxLimitSuperweapons->winSetPosition(limitX,limitY);
    }
    updateResyncControls();
}
// Create the dropdown at the old checkbox position, after re-sync layout is computed.
// Borrow the existing cash combo's visual data, not its owned child pointers.
static void copySuperweaponComboVisuals(GameWindow *dst, GameWindow *src)
{
    if (!dst || !src) return;
    WinInstanceData *out=dst->winGetInstanceData(), *in=src->winGetInstanceData();
    for (Int i=0;i<MAX_DRAW_DATA;++i)
    {
        out->m_enabledDrawData[i]=in->m_enabledDrawData[i];
        out->m_disabledDrawData[i]=in->m_disabledDrawData[i];
        out->m_hiliteDrawData[i]=in->m_hiliteDrawData[i];
    }
    dst->winSetFont(src->winGetFont());
    dst->winSetEnabledTextColors(src->winGetEnabledTextColor(),src->winGetEnabledTextBorderColor());
    dst->winSetDisabledTextColors(src->winGetDisabledTextColor(),src->winGetDisabledTextBorderColor());
    dst->winSetHiliteTextColors(src->winGetHiliteTextColor(),src->winGetHiliteTextBorderColor());
}

static void createSuperweaponDropdown()
{
    if (!checkboxLimitSuperweapons || !comboBoxStartingCash) return;
    // Reuse the vacated superweapon checkbox for the host's fog rule.
    // Normal LAN games retain the superweapon dropdown.
    if(GetEnvironmentVariableA("GENERALS_SALVAGE_LAN_PREVIEW",nullptr,0))
    {
        GadgetCheckBoxSetText(checkboxLimitSuperweapons,UnicodeString(L"Fog of War"));
        checkboxLimitSuperweapons->winSetTooltip(UnicodeString(L"Checked: normal exploration and enemy visibility. Unchecked: reveal the whole map for the heroes. The radar station still enables the minimap."));
        checkboxLimitSuperweapons->winHide(FALSE);
        checkboxLimitSuperweapons->winEnable(TheLAN->AmIHost());
        if(!checkboxUnlimitedAIMoney)
        {
            checkboxUnlimitedAIMoneyID=TheNameKeyGenerator->nameToKey("LanGameOptionsMenu.wnd:UnlimitedAIMoneyToggle");
            checkboxUnlimitedAIMoney=TheWindowManager->winGetWindowFromId(parentLanGameOptions,checkboxUnlimitedAIMoneyID);
            if(!checkboxUnlimitedAIMoney)
            {
                Int x=0,y=0,w=0,h=0;
                checkboxLimitSuperweapons->winGetPosition(&x,&y);
                checkboxLimitSuperweapons->winGetSize(&w,&h);
                checkboxUnlimitedAIMoney=TheWindowManager->gogoGadgetCheckbox(
                    checkboxLimitSuperweapons->winGetParent(),
                    WIN_STATUS_ENABLED|WIN_STATUS_IMAGE,
                    x+w+12,y,w,h,
                    checkboxLimitSuperweapons->winGetInstanceData(),
                    checkboxLimitSuperweapons->winGetFont(),FALSE);
                if(checkboxUnlimitedAIMoney)
                {
                    checkboxUnlimitedAIMoney->winSetWindowId(checkboxUnlimitedAIMoneyID);
                    checkboxUnlimitedAIMoney->winSetOwner(parentLanGameOptions);
                    GadgetCheckBoxSetText(checkboxUnlimitedAIMoney,UnicodeString(L"Unlimited AI Money"));
                    checkboxUnlimitedAIMoney->winSetTooltip(UnicodeString(L"Challenge mode: keep AI players at unlimited funds while they build and reinforce."));
                }
            }
        }
        if(checkboxUnlimitedAIMoney)
        {
            LANGameInfo *game=TheLAN?TheLAN->GetMyGame():nullptr;
            checkboxUnlimitedAIMoney->winHide(FALSE);
            checkboxUnlimitedAIMoney->winEnable(TheLAN->AmIHost());
            if(game)
            {
                updatingUnlimitedAIMoney=true;
                if(GadgetCheckBoxIsChecked(checkboxUnlimitedAIMoney)!=game->getUnlimitedAIMoney())
                    GadgetCheckBoxSetChecked(checkboxUnlimitedAIMoney,game->getUnlimitedAIMoney());
                updatingUnlimitedAIMoney=false;
            }
        }
        // TheSuperHackers @feature Copilot 11/12/2026 Let the host opt one human into Solo Mode.
        if(!checkboxSalvageSolo)
        {
            checkboxSalvageSoloID=TheNameKeyGenerator->nameToKey("LanGameOptionsMenu.wnd:SalvageSoloToggle");
            Int x=0,y=0,w=0,h=0;
            checkboxLimitSuperweapons->winGetPosition(&x,&y);
            checkboxLimitSuperweapons->winGetSize(&w,&h);
            checkboxSalvageSolo=TheWindowManager->gogoGadgetCheckbox(
                checkboxLimitSuperweapons->winGetParent(),WIN_STATUS_ENABLED|WIN_STATUS_IMAGE,
                x-w-12,y,w,h,checkboxLimitSuperweapons->winGetInstanceData(),
                checkboxLimitSuperweapons->winGetFont(),FALSE);
            if(checkboxSalvageSolo)
            {
                checkboxSalvageSolo->winSetWindowId(checkboxSalvageSoloID);
                checkboxSalvageSolo->winSetOwner(parentLanGameOptions);
                GadgetCheckBoxSetText(checkboxSalvageSolo,UnicodeString(L"Solo Mode"));
                checkboxSalvageSolo->winSetTooltip(UnicodeString(L"One human only: half promotion XP, double hero health, paid recoveries and permanent unlocked anti-tank rounds."));
            }
        }
        return;
    }
    superweaponDropdownID=TheNameKeyGenerator->nameToKey("LanGameOptionsMenu.wnd:SuperweaponDropdown");
    superweaponDropdown=TheWindowManager->winGetWindowFromId(parentLanGameOptions,superweaponDropdownID);
    if (!superweaponDropdown)
    {
        Int x,y,w,h;
        checkboxLimitSuperweapons->winGetPosition(&x,&y);
        checkboxLimitSuperweapons->winGetSize(&w,&h);
        WinInstanceData inst;
        inst.m_style=GWS_COMBO_BOX;
        inst.m_font=comboBoxStartingCash->winGetFont();
        ComboBoxData data={};
        data.maxChars=32;
        data.maxDisplay=3;
        data.entryData=NEW EntryData;
        memset(data.entryData,0,sizeof(EntryData));
        data.entryData->maxTextLen=data.maxChars;
        data.listboxData=NEW ListboxData;
        memset(data.listboxData,0,sizeof(ListboxData));
        data.listboxData->listLength=10;
        data.listboxData->forceSelect=TRUE;
        data.listboxData->columns=1;
        superweaponDropdown=TheWindowManager->gogoGadgetComboBox(
            checkboxLimitSuperweapons->winGetParent(),
            WIN_STATUS_ENABLED|WIN_STATUS_ACTIVE|(comboBoxStartingCash->winGetStatus()&WIN_STATUS_IMAGE),
            x,y,w,h,&inst,&data,inst.m_font,FALSE);
        if (!superweaponDropdown)
        {
            delete data.entryData;
            delete data.listboxData;
            return;
        }
        superweaponDropdown->winSetWindowId(superweaponDropdownID);
        superweaponDropdown->winSetOwner(parentLanGameOptions);
        copySuperweaponComboVisuals(superweaponDropdown,comboBoxStartingCash);
        copySuperweaponComboVisuals(GadgetComboBoxGetDropDownButton(superweaponDropdown),GadgetComboBoxGetDropDownButton(comboBoxStartingCash));
        copySuperweaponComboVisuals(GadgetComboBoxGetEditBox(superweaponDropdown),GadgetComboBoxGetEditBox(comboBoxStartingCash));
        copySuperweaponComboVisuals(GadgetComboBoxGetListBox(superweaponDropdown),GadgetComboBoxGetListBox(comboBoxStartingCash));
        GadgetComboBoxSetFont(superweaponDropdown,comboBoxStartingCash->winGetFont());
        GadgetComboBoxAddEntry(superweaponDropdown,UnicodeString(L"SW: None"),white);
        GadgetComboBoxAddEntry(superweaponDropdown,UnicodeString(L"SW: One"),white);
        GadgetComboBoxAddEntry(superweaponDropdown,UnicodeString(L"SW: Unrestricted"),white);
        superweaponDropdown->winSetTooltip(UnicodeString(L"Superweapon limit per player. None disables construction, One permits one, Unrestricted imposes no limit."));
    }
    checkboxLimitSuperweapons->winHide(TRUE);
    superweaponDropdown->winEnable(TheLAN->AmIHost());
    if(!checkboxUnlimitedAIMoney)
    {
        checkboxUnlimitedAIMoneyID=TheNameKeyGenerator->nameToKey("LanGameOptionsMenu.wnd:UnlimitedAIMoneyToggle");
        checkboxUnlimitedAIMoney=TheWindowManager->winGetWindowFromId(parentLanGameOptions,checkboxUnlimitedAIMoneyID);
        if(!checkboxUnlimitedAIMoney)
        {
            Int x=0,y=0,w=0,h=0;
            checkboxLimitSuperweapons->winGetPosition(&x,&y);
            checkboxLimitSuperweapons->winGetSize(&w,&h);
            checkboxUnlimitedAIMoney=TheWindowManager->gogoGadgetCheckbox(
                checkboxLimitSuperweapons->winGetParent(),
                WIN_STATUS_ENABLED|WIN_STATUS_IMAGE,
                x+w+12,y,w,h,
                checkboxLimitSuperweapons->winGetInstanceData(),
                checkboxLimitSuperweapons->winGetFont(),FALSE);
            if(checkboxUnlimitedAIMoney)
            {
                checkboxUnlimitedAIMoney->winSetWindowId(checkboxUnlimitedAIMoneyID);
                checkboxUnlimitedAIMoney->winSetOwner(parentLanGameOptions);
                GadgetCheckBoxSetText(checkboxUnlimitedAIMoney,UnicodeString(L"Unlimited AI Money"));
                checkboxUnlimitedAIMoney->winSetTooltip(UnicodeString(L"Challenge mode: keep AI players supplied with unlimited funds."));
            }
        }
    }
    if(checkboxUnlimitedAIMoney)
    {
        LANGameInfo *game=TheLAN?TheLAN->GetMyGame():nullptr;
        checkboxUnlimitedAIMoney->winHide(FALSE);
        checkboxUnlimitedAIMoney->winEnable(TheLAN->AmIHost());
        if(game)
        {
            updatingUnlimitedAIMoney=true;
            if(GadgetCheckBoxIsChecked(checkboxUnlimitedAIMoney)!=game->getUnlimitedAIMoney())
                GadgetCheckBoxSetChecked(checkboxUnlimitedAIMoney,game->getUnlimitedAIMoney());
            updatingUnlimitedAIMoney=false;
        }
    }
}

static void createCameraHeightDropdown()
{
    if (!parentLanGameOptions || !comboBoxStartingCash) return;
    Int w=0,h=0; parentLanGameOptions->winGetSize(&w,&h);
    cameraHeightDropdownID=TheNameKeyGenerator->nameToKey("LanGameOptionsMenu.wnd:CameraHeightDropdown");
    cameraHeightDropdown=createCameraCombo(parentLanGameOptions,parentLanGameOptions,comboBoxStartingCash,
        cameraHeightDropdownID,w*326/800,h*48/600,w*210/800,h*30/600);
    if (cameraHeightDropdown)
    {
        cameraHeightDropdown->winEnable(TheLAN->AmIHost());
        cameraHeightDropdown->winSetTooltip(UnicodeString(L"Host selects the maximum camera height for all players. Default 500."));
    }
}
static void toggleResyncControls()
{
    if(!checkboxResync||!TheLAN||updatingResyncCheckbox)return;
    if(fixedSalvageLobby()){updateResyncControls();return;}
    const bool before=privateLanLobbyOptedIn();
    const bool enabled=GadgetCheckBoxIsChecked(checkboxResync)!=FALSE;
    if(!privateLanLobbySetOptIn(enabled)){
        if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_GUI_LOBBY",nullptr,0) &&
           !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO_LOBBY_KEY",nullptr,0))
            MessageBoxOk(UnicodeString(L"Match re-sync"),
                UnicodeString(L"Enable re-sync before Accept. After Accept, leave and rejoin to change your choice. All players need a valid IPv4 endpoint and must opt in."),nullptr);
    }
    updateResyncControls();
    if(TheLAN->AmIHost() && before!=privateLanLobbyOptedIn() && TheLAN->GetMyGame()){
        TheLAN->GetMyGame()->resetAccepted();
        TheLAN->RequestGameOptions(GenerateGameOptionsString(),true);
    }
    lanUpdateSlotList();
}
static void selectCheckpointControl(){
    if(!buttonCheckpoint || !TheLAN || !TheLAN->AmIHost() || !privateLanLobbyOptedIn())return;
    char path[32760]={};
    bool selected=privateLanLobbyCheckpointSelected();
    if(!selected){
        bool fixture=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_COMPAT_LOBBY",nullptr,0) &&
            GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) &&
            GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PICK_CHECKPOINT",path,sizeof(path));
        if(!fixture){
            OPENFILENAMEA dialog={};dialog.lStructSize=sizeof(dialog);dialog.hwndOwner=ApplicationHWnd;
            dialog.lpstrFilter="Private match checkpoint (*.sav)\0*.sav\0All files\0*.*\0\0";
            dialog.lpstrFile=path;dialog.nMaxFile=sizeof(path);dialog.lpstrTitle="Select private match checkpoint";
            const AsciiString directory=TheGameState->getSaveDirectory();dialog.lpstrInitialDir=directory.str();
            dialog.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_EXPLORER|OFN_HIDEREADONLY;
            if(!GetOpenFileNameA(&dialog))return;
        }
    }
    if(!privateLanLobbySelectCheckpoint(selected?nullptr:path)){
        if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_PICK_CHECKPOINT",nullptr,0))
            MessageBoxOk(UnicodeString(L"Match checkpoint"),UnicodeString(L"Choose a .sav with its matching .sav.txt metadata file."),nullptr);
        return;
    }
    if(TheLAN->GetMyGame()){
        TheLAN->GetMyGame()->resetAccepted();
        TheLAN->RequestGameOptions(GenerateGameOptionsString(),true);
    }
    updateCheckpointControl();lanUpdateSlotList();
}
static bool commitResyncControls()
{
    if(fixedSalvageLobby() && !privateLanLobbyOptedIn())return false;
    return (!resyncEnabled || privateLanLobbyOptedIn()) && privateLanLobbyCanAccept();
}

bool exercisePrivateLanLobbyControls()
{
    if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_GUI_LOBBY",nullptr,0) ||
       !checkboxResync || !checkboxLimitSuperweapons || !TheLAN || !TheLAN->AmIHost() || resyncEnabled)return false;
    if(checkboxResync->winGetFont()!=checkboxLimitSuperweapons->winGetFont())return false;
    if(!superweaponDropdown || GadgetComboBoxGetLength(superweaponDropdown)!=3 ||
       !checkboxLimitSuperweapons->winIsHidden())return false;
    LANGameInfo *game=TheLAN->GetMyGame();
    if(!game)return false;
    if(!cameraHeightDropdown || !cameraHeightDropdown->winGetEnabled() || GadgetComboBoxGetLength(cameraHeightDropdown)!=7)return false;
    const Int originalHeight=game->getCameraHeight();
    for(Int i=0;i<7;++i){
        GadgetComboBoxSetSelectedPos(cameraHeightDropdown,i);
        if(game->getCameraHeight()!=500+50*i)return false;
    }
    if(!strstr(GenerateGameOptionsString().str(),"VH=800;"))return false;
    GadgetComboBoxSetSelectedPos(cameraHeightDropdown,(originalHeight-500)/50);
    const UnsignedShort original=game->getSuperweaponRestriction();
    const UnsignedShort limits[]={SUPERWEAPON_RESTRICTION_NONE,1,0};
    for(Int i=0;i<3;++i){
        GadgetComboBoxSetSelectedPos(superweaponDropdown,i);
        if(game->getSuperweaponRestriction()!=limits[i])return false;
    }
    GadgetComboBoxSetSelectedPos(superweaponDropdown,original==SUPERWEAPON_RESTRICTION_NONE ? 0 : original==1 ? 1 : 2);
    for(int i=0;i<3;++i){
        GadgetCheckBoxToggle(checkboxResync);
        if(resyncEnabled!=(i!=1)||GadgetCheckBoxIsChecked(checkboxResync)!=resyncEnabled||!commitResyncControls()||
           GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_TOKEN",nullptr,0))return false;
    }
    return true;
}

static GameWindow *comboBoxPlayer[MAX_SLOTS] = {0};
static GameWindow *buttonAccept[MAX_SLOTS] = {0};

static GameWindow *comboBoxColor[MAX_SLOTS] = {0};

static GameWindow *comboBoxPlayerTemplate[MAX_SLOTS] = {0};

static GameWindow *comboBoxTeam[MAX_SLOTS] = {0};

//static GameWindow *buttonStartPosition[MAX_SLOTS] = {0};
//
static GameWindow *buttonMapStartPosition[MAX_SLOTS] = {0};

// Host chooses the enemy army; difficulty, teams and scenario remain fixed.
static Int salvageLobbyFaction(Int index)
{
    if(index<0 || index>=ThePlayerTemplateStore->getPlayerTemplateCount())return -1;
    const PlayerTemplate *pt=ThePlayerTemplateStore->getNthPlayerTemplate(index);
    if(!pt)return -1;
    const AsciiString &name=pt->getName();
    return name.compareNoCase("FactionAmerica")==0?0:
           name.compareNoCase("FactionChina")==0?1:
           name.compareNoCase("FactionGLA")==0?2:-1;
}
static bool configureSalvageLobby()
{
    if(!fixedSalvageLobby() || salvageLobbyStarting || applyingSalvageLobby)return false;
    LANGameInfo *game=TheLAN->GetMyGame();
    if(!game || game->isGameInProgress())return false;
    applyingSalvageLobby=true;
    bool changed=false;
    if(!privateLanLobbyOptedIn() && privateLanLobbySetOptIn(true))
        changed=game->amIHost();
    if(game->amIHost())
    {
        Int usa=-1;
        for(Int i=0;i<ThePlayerTemplateStore->getPlayerTemplateCount();++i)
        {
            const PlayerTemplate *pt=ThePlayerTemplateStore->getNthPlayerTemplate(i);
            if(pt && pt->getName().compareNoCase("FactionAmerica")==0){usa=i;break;}
        }
        for(Int n=0;n<MAX_SLOTS;++n)
        {
            LANGameSlot *slot=game->getLANSlot(n);
            if(!slot)continue;
            if(slot->isHuman())
            {
                if(n<3 && slot->getTeamNumber()!=0){slot->setTeamNumber(0);changed=true;}
                if(n<3 && slot->getStartPos()!=n){slot->setStartPos(n);changed=true;}
                continue;
            }
            const SlotState desired=n<3?SLOT_OPEN:n==3?SLOT_BRUTAL_AI:SLOT_CLOSED;
            if(slot->getState()!=desired){slot->setState(desired);changed=true;}
            if(n==3)
            {
                if(usa>=0 && salvageLobbyFaction(slot->getPlayerTemplate())<0){slot->setPlayerTemplate(usa);changed=true;}
                if(slot->getTeamNumber()!=1){slot->setTeamNumber(1);changed=true;}
                if(slot->getStartPos()!=n){slot->setStartPos(n);changed=true;}
            }
        }
        if(game->getStartingCash().countMoney()!=0)
        {
            Money cash;cash.setStartingCash(0);game->setStartingCash(cash);changed=true;
        }
        if(game->getSuperweaponRestriction()!=SUPERWEAPON_RESTRICTION_NONE)
        {game->setSuperweaponRestriction(SUPERWEAPON_RESTRICTION_NONE);changed=true;}
        if(game->getCameraHeight()!=700){game->setCameraHeight(700);changed=true;}
        if(changed)game->resetAccepted();
    }
    updateResyncControls();
    applyingSalvageLobby=false;
    return changed;
}

static void hideSalvageFixedCombo(GameWindow *combo)
{
    if(!combo)return;
    // The combo owns other gadgets (including the drop-down list). Hide
    // all of them explicitly so the layout's show operation cannot leave
    // a visible cash label, arrow, or stale selection.
    if(!combo->winIsHidden())GadgetComboBoxHideList(combo);
    combo->winEnable(FALSE);
    if(!combo->winIsHidden())combo->winHide(TRUE);
    GameWindow *children[]={GadgetComboBoxGetEditBox(combo),
        GadgetComboBoxGetDropDownButton(combo),GadgetComboBoxGetListBox(combo)};
    for(GameWindow *child:children)
        if(child){child->winEnable(FALSE);if(!child->winIsHidden())child->winHide(TRUE);}
}

static void hideSalvageCashLabel(GameWindow *parent, const UnicodeString &label)
{
    for(GameWindow *child=parent ? parent->winGetChild() : nullptr; child; child=child->winGetNext())
    {
        if(BitIsSet(child->winGetStyle(),GWS_STATIC_TEXT) && GadgetStaticTextGetText(child).compare(label)==0)
        {
            child->winEnable(FALSE);
            if(!child->winIsHidden())child->winHide(TRUE);
        }
        hideSalvageCashLabel(child,label);
    }
}

static void lockSalvageLobbyControls()
{
    if(!fixedSalvageLobby())return;
    if(checkboxSalvageSolo)
    {
        const LANGameInfo *game=TheLAN->GetMyGame();
        if(game)
        {
            updatingSalvageSolo=true;
            if(GadgetCheckBoxIsChecked(checkboxSalvageSolo)!=game->getSalvageSoloMode())
                GadgetCheckBoxSetChecked(checkboxSalvageSolo,game->getSalvageSoloMode());
            updatingSalvageSolo=false;
            checkboxSalvageSolo->winEnable(game->amIHost() && !salvageLobbyStarting && !game->isGameInProgress() &&
                (salvageHumanCount(game)==1 || game->getSalvageSoloMode()));
        }
    }
    hideSalvageFixedCombo(comboBoxStartingCash);
    hideSalvageCashLabel(parentLanGameOptions,TheGameText->fetch("GUI:StartingMoney"));
    if(checkboxLimitSuperweapons)
    {
        const LANGameInfo *game=TheLAN->GetMyGame();
        if(checkboxLimitSuperweapons->winIsHidden())checkboxLimitSuperweapons->winHide(FALSE);
        checkboxLimitSuperweapons->winEnable(game->amIHost() && !salvageLobbyStarting && !game->isGameInProgress());
        updatingSalvageFogCheckbox=true;
        if(GadgetCheckBoxIsChecked(checkboxLimitSuperweapons)!=game->getSalvageFogOfWar())
            GadgetCheckBoxSetChecked(checkboxLimitSuperweapons,game->getSalvageFogOfWar());
        updatingSalvageFogCheckbox=false;
    }
    if(checkboxUnlimitedAIMoney)
    {
        const LANGameInfo *game=TheLAN->GetMyGame();
        if(game)
        {
            updatingUnlimitedAIMoney=true;
            if(GadgetCheckBoxIsChecked(checkboxUnlimitedAIMoney)!=game->getUnlimitedAIMoney())
                GadgetCheckBoxSetChecked(checkboxUnlimitedAIMoney,game->getUnlimitedAIMoney());
            updatingUnlimitedAIMoney=false;
        }
    }
    hideSalvageFixedCombo(superweaponDropdown);
    hideSalvageFixedCombo(cameraHeightDropdown);
    if(checkboxResync){checkboxResync->winEnable(FALSE);if(!checkboxResync->winIsHidden())checkboxResync->winHide(TRUE);}
    if (buttonSelectMap)
    {
        if (buttonSelectMap->winIsHidden())
            buttonSelectMap->winHide(FALSE);
        buttonSelectMap->winEnable(TheLAN->AmIHost() && !salvageLobbyStarting &&
            !TheLAN->GetMyGame()->isGameInProgress());
    }
    GameWindow *mapTitle = TheWindowManager->winGetWindowFromId(parentLanGameOptions,
        TheNameKeyGenerator->nameToKey("LanGameOptionsMenu.wnd:StaticTextMapPreview"));
    if (mapTitle)
    {
        const auto *map = findSalvageBattlefield(TheLAN->GetMyGame()->getMap());
        const UnicodeString name(map->displayName);
        if (GadgetStaticTextGetText(mapTitle).compare(name) != 0)
            GadgetStaticTextSetText(mapTitle, name);
    }
    hideSalvageCashLabel(parentLanGameOptions,TheGameText->fetch("GUI:Team"));
    GameWindow *faction=TheWindowManager->winGetWindowFromId(parentLanGameOptions,TheNameKeyGenerator->nameToKey("LanGameOptionsMenu.wnd:StaticTextFaction"));
    if(faction && GadgetStaticTextGetText(faction).compare(UnicodeString(L"HERO / ARMY"))!=0)
        GadgetStaticTextSetText(faction,UnicodeString(L"HERO / ARMY"));
    const UnicodeString action(TheLAN->AmIHost()?L"DEPLOY":L"READY");
    if(buttonStart && buttonStart->winGetText().compare(action)!=0)GadgetButtonSetText(buttonStart,action);
    if(buttonBack && buttonBack->winGetText().compare(UnicodeString(L"LEAVE LOBBY"))!=0)
        GadgetButtonSetText(buttonBack,UnicodeString(L"LEAVE LOBBY"));
    for(Int n=0;n<MAX_SLOTS;++n)
    {
        hideSalvageFixedCombo(comboBoxTeam[n]);
        if(comboBoxPlayer[n])comboBoxPlayer[n]->winEnable(FALSE);
        if(buttonMapStartPosition[n])buttonMapStartPosition[n]->winEnable(FALSE);
        if(n>=3)
        {
            if(comboBoxPlayerTemplate[n])
            {
                const LANGameInfo *game=TheLAN->GetMyGame();
                comboBoxPlayerTemplate[n]->winEnable(n==3 && game && game->amIHost() &&
                    !salvageLobbyStarting && !game->isGameInProgress());
            }
            if(comboBoxColor[n])comboBoxColor[n]->winEnable(FALSE);
        }
        if(n>=4)
        {
            hideSalvageFixedCombo(comboBoxPlayer[n]);
            hideSalvageFixedCombo(comboBoxPlayerTemplate[n]);
            hideSalvageFixedCombo(comboBoxColor[n]);
            if(buttonAccept[n])buttonAccept[n]->winHide(TRUE);
        }
    }
}

//external declarations of the Gadgets the callbacks can use
GameWindow *listboxChatWindowLanGame = nullptr;
NameKeyType listboxChatWindowLanGameID = NAMEKEY_INVALID;
WindowLayout *mapSelectLayout = nullptr;

static Int getNextSelectablePlayer(Int start)
{
	LANGameInfo *game = TheLAN->GetMyGame();
	if (!game->amIHost())
		return -1;
	for (Int j=start; j<MAX_SLOTS; ++j)
	{
		LANGameSlot *slot = game->getLANSlot(j);
		if (slot && slot->getStartPos() == -1 &&
			( (j==game->getLocalSlotNum() && game->getConstSlot(j)->getPlayerTemplate()!=PLAYERTEMPLATE_OBSERVER) ||
			slot->isAI()))
		{
			return j;
		}
	}
	return -1;
}

static Int getFirstSelectablePlayer(const GameInfo *game)
{
	const GameSlot *slot = game->getConstSlot(game->getLocalSlotNum());
	if (!game->amIHost() || (slot && slot->getPlayerTemplate() != PLAYERTEMPLATE_OBSERVER))
		return game->getLocalSlotNum();

	for (Int i=0; i<MAX_SLOTS; ++i)
	{
		slot = game->getConstSlot(i);
		if (slot && slot->isAI())
			return i;
	}

	return game->getLocalSlotNum();
}

void updateMapStartSpots( GameInfo *myGame, GameWindow *buttonMapStartPositions[], Bool onLoadScreen = FALSE );
void positionStartSpots( GameInfo *myGame, GameWindow *buttonMapStartPositions[], GameWindow *mapWindow);
void LanPositionStartSpots()
{

	positionStartSpots( TheLAN->GetMyGame(), buttonMapStartPosition, windowMap);
}
static void playerTooltip(GameWindow *window,
													WinInstanceData *instData,
													UnsignedInt mouse)
{
	Int idx = -1;
	Int i=0;
	for (; i<MAX_SLOTS; ++i)
	{
		if (window && window == GadgetComboBoxGetEditBox(comboBoxPlayer[i]))
		{
			idx = i;
			break;
		}
	}
	if (idx == -1)
		return;

	LANGameSlot *slot = TheLAN->GetMyGame()->getLANSlot(i);
	if (!slot)
		return;

	LANPlayer *player = slot->getUser();
	if (!player)
	{
		DEBUG_ASSERTCRASH(TheLAN->GetMyGame()->getIP(i) == 0, ("No player info in listbox!"));
		TheMouse->setCursorTooltip( UnicodeString::TheEmptyString );
		return;
	}

	setLANPlayerTooltip(player);
}

void StartPressed()
{
	LANGameInfo *myGame = TheLAN->GetMyGame();

	Bool isReady = true;
	Bool allHaveMap = true;
	Int playerCount = 0;
	if (!myGame)
	{
		return;
	}
    if(fixedSalvageLobby())
    {
        if(configureSalvageLobby())
        {
            TheLAN->RequestGameOptions(GenerateGameOptionsString(),true);
            lanUpdateSlotList();return;
        }
        if(!privateLanLobbyOptedIn())return;
    }
	myGame->getLANSlot(0)->setAccept(); // cause we are, of course!

	int i;

	int numUsers = 0;
	int numHumans = 0;
	for (i=0; i<MAX_SLOTS; ++i)
	{
		GameSlot *slot = myGame->getSlot(i);
		if (slot && slot->isOccupied() && slot->getPlayerTemplate() != PLAYERTEMPLATE_OBSERVER)
		{
			if (slot && slot->isHuman())
				numHumans++;
			numUsers++;
		}
    if(myGame->getSalvageSoloMode() && salvageHumanCount(myGame)!=1)
    {
        TheLAN->OnChat(L"SYSTEM",TheLAN->GetLocalIP(),UnicodeString(L"Solo Mode requires exactly one human player. Turn it off to start multiplayer."),LANAPI::LANCHAT_SYSTEM);
        return;
    }
	}

	// Check for too many players
	const MapMetaData *md = TheMapCache->findMap( myGame->getMap() );
	if (!md || md->m_numPlayers < numUsers)
	{
		if (TheLAN->AmIHost())
		{
			UnicodeString text;
			text.format(TheGameText->fetch("LAN:TooManyPlayers"), (md)?md->m_numPlayers:0);
			TheLAN->OnChat(L"SYSTEM", TheLAN->GetLocalIP(), text, LANAPI::LANCHAT_SYSTEM);
		}
		return;
	}

	// Check for observer + AI players
	if (TheGlobalData->m_netMinPlayers && !numHumans)
	{
		if (TheLAN->AmIHost())
		{
			UnicodeString text = TheGameText->fetch("GUI:NeedHumanPlayers");
			TheLAN->OnChat(L"SYSTEM", TheLAN->GetLocalIP(), text, LANAPI::LANCHAT_SYSTEM);
		}
		return;
	}

	// Check for too few players
	if (numUsers < TheGlobalData->m_netMinPlayers)
	{
		if (TheLAN->AmIHost())
		{
			UnicodeString text;
			text.format(TheGameText->fetch("LAN:NeedMorePlayers"),numUsers);
			TheLAN->OnChat(L"SYSTEM", TheLAN->GetLocalIP(), text, LANAPI::LANCHAT_SYSTEM);
		}
		return;
	}

	// Check for too few teams
	int numRandom = 0;
	std::set<Int> teams;
	for (i=0; i<MAX_SLOTS; ++i)
	{
		GameSlot *slot = myGame->getSlot(i);
		if (slot && slot->isOccupied() && slot->getPlayerTemplate() != PLAYERTEMPLATE_OBSERVER)
		{
			if (slot->getTeamNumber() >= 0)
			{
				teams.insert(slot->getTeamNumber());
			}
			else
			{
				++numRandom;
			}
		}
	}
	if (numRandom + teams.size() < TheGlobalData->m_netMinPlayers)
	{
		if (TheLAN->AmIHost())
		{
			UnicodeString text;
			text.format(TheGameText->fetch("LAN:NeedMoreTeams"));
			TheLAN->OnChat(L"SYSTEM", TheLAN->GetLocalIP(), text, LANAPI::LANCHAT_SYSTEM);
		}
		return;
	}

	if (numRandom + teams.size() < 2)
	{
		UnicodeString text;
		text.format(TheGameText->fetch("GUI:SandboxMode"));
			TheLAN->OnChat(L"SYSTEM", TheLAN->GetLocalIP(), text, LANAPI::LANCHAT_SYSTEM);
	}

	// see if everyone's accepted and count the number of players in the game
	UnicodeString mapDisplayName;
	const MapMetaData *mapData = TheMapCache->findMap( myGame->getMap() );
	Bool willTransfer = TRUE;
	if (mapData)
	{
		mapDisplayName.format(L"%ls", mapData->m_displayName.str());
		willTransfer = !mapData->m_isOfficial;
	}
	else
	{
		mapDisplayName.format(L"%hs", myGame->getMap().str());
		willTransfer = WouldMapTransfer(myGame->getMap());
	}
	for( i = 0; i < MAX_SLOTS; i++ )
	{
		LANGameSlot *slot = myGame->getLANSlot(i);
		if( slot->isHuman() && !slot->isAccepted())
		{
			isReady = false;
			if (!willTransfer)
			{
				if (!slot->hasMap())
				{
					UnicodeString msg;
					msg.format(TheGameText->fetch("GUI:PlayerNoMap"), slot->getName().str(), mapDisplayName.str());
					GadgetListBoxAddEntryText(listboxChatWindowLanGame, msg , chatSystemColor, -1, 0);
					allHaveMap = false;
				}
			}
		}
		if( slot->isHuman() && slot->getPlayerTemplate() != PLAYERTEMPLATE_OBSERVER )
			playerCount++;
	}

	if(isReady)
	{
		if(findSalvageBattlefield(myGame->getMap()))
		{
			Int humans=0,ais=0,humanTeam=-2,aiTeam=-2;bool heroes[3]={};bool valid=true;
			for(Int n=0;n<MAX_SLOTS;++n)
			{
				const GameSlot *slot=myGame->getSlot(n);
				if(!slot || !slot->isOccupied())continue;
				const Int hero=salvageLobbyFaction(slot->getPlayerTemplate());
				if(slot->isHuman())
				{
					++humans;if(humanTeam==-2)humanTeam=slot->getTeamNumber();
					if(hero<0 || heroes[hero] || humanTeam<0 || slot->getTeamNumber()!=humanTeam ||
                        (fixedSalvageLobby() && (n>=3 || slot->getTeamNumber()!=0)))valid=false;
					if(hero>=0)heroes[hero]=true;
				}
				else if(slot->isAI())
				{++ais;aiTeam=slot->getTeamNumber();if(hero<0 || slot->getState()!=SLOT_BRUTAL_AI ||
                    (fixedSalvageLobby() && (n!=3 || aiTeam!=1)))valid=false;}
			}
			if(!valid || humans<1 || humans>3 || ais!=1 || aiTeam<0 || humanTeam==aiTeam)
			{
				GadgetListBoxAddEntryText(listboxChatWindowLanGame,UnicodeString(L"Salvage: each player must choose a DIFFERENT hero. Choose USA, China or GLA for the Hard opponent. Teams are automatic."),chatSystemColor,-1,0);
				return;
			}
		}
        extern bool privateLanLobbyStartCheck();
        if(!privateLanLobbyStartCheck())return;
        if(fixedSalvageLobby())salvageLobbyStarting=true;
		for( i = 0; i < MAX_SLOTS; i++ )
		{
			LANGameSlot *slot = myGame->getLANSlot(i);
			if (slot && slot->isOpen())
			{
				slot->setState( SLOT_CLOSED );
				GadgetComboBoxSetSelectedPos(comboBoxPlayer[i], SLOT_CLOSED);
			}
		}
		Int seconds = TheMultiplayerSettings->getStartCountdownTimerSeconds();
		if (seconds)
			TheLAN->RequestGameStartTimer(seconds);
		else
			TheLAN->RequestGameStart();
		LANEnableStartButton(false);
	}
	else
	{
		// Does everyone have the map?
		if (allHaveMap)
		{
			GadgetListBoxAddEntryText(listboxChatWindowLanGame, TheGameText->fetch("GUI:NotifiedStartIntent") , chatSystemColor, -1, 0);
			TheLAN->RequestAccept();
		}
	}

}

void LANEnableStartButton(Bool enabled)
{
	buttonStart->winEnable(enabled);
	buttonSelectMap->winEnable(enabled);
    if(enabled)salvageLobbyStarting=false;
}

static void handleColorSelection(int index)
{
	GameWindow *combo = comboBoxColor[index];
	Int color, selIndex;
	GadgetComboBoxGetSelectedPos(combo, &selIndex);
	color = (Int)GadgetComboBoxGetItemData(combo, selIndex);

	LANGameInfo *myGame = TheLAN->GetMyGame();

	if (myGame)
	{
		LANGameSlot * slot = myGame->getLANSlot(index);
		if (color == slot->getColor())
			return;

		if (color >= -1 && color < TheMultiplayerSettings->getNumColors())
		{
			Bool colorAvailable = TRUE;
			if(color != -1 )
			{
				for(Int i=0; i <MAX_SLOTS; i++)
				{
					LANGameSlot *checkSlot = myGame->getLANSlot(i);
					if(color == checkSlot->getColor() && slot != checkSlot)
					{
						colorAvailable = FALSE;
						break;
					}
				}
			}
			if(!colorAvailable)
				return;
		}

		slot->setColor(color);

		if (myGame->amIHost())
		{
			if (!s_isIniting)
			{
				// send around a new slotlist
				TheLAN->RequestGameOptions(GenerateGameOptionsString(), true);
				lanUpdateSlotList();
			}
		}
		else
		{
			// request the color from the host
			if (!slot->isLocalPlayer() || !AreSlotListUpdatesEnabled())
				return;

			AsciiString options;
			options.format("Color=%d", color);
			TheLAN->RequestGameOptions(options, true);
		}
	}
}

static void handlePlayerTemplateSelection(int index)
{
    if(fixedSalvageLobby() && index>=3)
    {
        const LANGameInfo *game=TheLAN->GetMyGame();
        if(index!=3 || !game || !game->amIHost() || !game->getConstSlot(3)->isAI() ||
           salvageLobbyStarting || applyingSalvageLobby || s_isIniting || game->isGameInProgress())return;
    }
    GameWindow *combo = comboBoxPlayerTemplate[index];
	Int playerTemplate, selIndex;
	GadgetComboBoxGetSelectedPos(combo, &selIndex);
	if(selIndex<0 || selIndex>=GadgetComboBoxGetLength(combo))return;
    playerTemplate = (Int)GadgetComboBoxGetItemData(combo, selIndex);
    if(fixedSalvageLobby() && index==3 && salvageLobbyFaction(playerTemplate)<0)return;
	LANGameInfo *myGame = TheLAN->GetMyGame();

	if (myGame)
	{
		LANGameSlot * slot = myGame->getLANSlot(index);
		if (playerTemplate == slot->getPlayerTemplate())
			return;

		Int oldTemplate = slot->getPlayerTemplate();
		if(findSalvageBattlefield(myGame->getMap()) && slot->isHuman() && playerTemplate>=0)
		{
			for(Int n=0;n<MAX_SLOTS;++n)
			{
				const GameSlot *other=myGame->getSlot(n);
				if(n!=index && other && other->isHuman() && other->getPlayerTemplate()==playerTemplate)
				{
					GadgetListBoxAddEntryText(listboxChatWindowLanGame,UnicodeString(L"That hero is already taken. Choose a different one."),chatSystemColor,-1,0);
					lanUpdateSlotList();return;
				}
			}
		}
		slot->setPlayerTemplate(playerTemplate);

		if (oldTemplate == PLAYERTEMPLATE_OBSERVER)
		{
			// was observer, so populate color & team with all, and enable
			GadgetComboBoxSetSelectedPos(comboBoxColor[index], 0);
			GadgetComboBoxSetSelectedPos(comboBoxTeam[index], 0);
			slot->setStartPos(-1);
		}
		else if (playerTemplate == PLAYERTEMPLATE_OBSERVER)
		{
			// is becoming observer, so populate color & team with random only, and disable
			GadgetComboBoxSetSelectedPos(comboBoxColor[index], 0);
			GadgetComboBoxSetSelectedPos(comboBoxTeam[index], 0);
			slot->setStartPos(-1);
		}

		myGame->resetAccepted();

		if (myGame->amIHost())
		{
			if (!s_isIniting)
			{
				// send around a new slotlist
				TheLAN->RequestGameOptions(GenerateGameOptionsString(), true);
				lanUpdateSlotList();
			}
		}
		else
		{
			// request the playerTemplate from the host
			if (AreSlotListUpdatesEnabled())
			{
				AsciiString options;
				options.format("PlayerTemplate=%d", playerTemplate);
				TheLAN->RequestGameOptions(options, true);
			}
		}
	}
}

static void handleStartPositionSelection(Int player, int startPos)
{
	LANGameInfo *myGame = TheLAN->GetMyGame();

	if (myGame)
	{
		LANGameSlot * slot = myGame->getLANSlot(player);
		if (startPos == slot->getStartPos())
			return;
		Bool skip = FALSE;
		if (startPos < 0)
		{
			skip = TRUE;
		}

		if(!skip)
		{
			Bool isAvailable = TRUE;
			for(Int i = 0; i < MAX_SLOTS; ++i)
			{
				if(i != player && myGame->getSlot(i)->getStartPos() == startPos)
				{
					isAvailable = FALSE;
					break;
				}
			}
			if( !isAvailable )
				return;
		}
		slot->setStartPos(startPos);

		if (myGame->amIHost())
		{
			if (!s_isIniting)
			{
				// send around a new slotlist
				myGame->resetAccepted();
				TheLAN->RequestGameOptions(GenerateGameOptionsString(), true);
				lanUpdateSlotList();
			}
		}
		else
		{
			// request the color from the host
			if (AreSlotListUpdatesEnabled())
			{
				AsciiString options;
				options.format("StartPos=%d", slot->getStartPos());
				TheLAN->RequestGameOptions(options, true);
			}
		}
	}
}



static void handleTeamSelection(int index)
{
    if(fixedSalvageLobby())return;
	GameWindow *combo = comboBoxTeam[index];
	Int team, selIndex;
	GadgetComboBoxGetSelectedPos(combo, &selIndex);
	team = (Int)GadgetComboBoxGetItemData(combo, selIndex);
	LANGameInfo *myGame = TheLAN->GetMyGame();

	if (myGame)
	{
		LANGameSlot * slot = myGame->getLANSlot(index);
		if (team == slot->getTeamNumber())
			return;

		slot->setTeamNumber(team);
		myGame->resetAccepted();

		if (myGame->amIHost())
		{
			if (!s_isIniting)
			{
				// send around a new slotlist
				myGame->resetAccepted();
				TheLAN->RequestGameOptions(GenerateGameOptionsString(), true);
				lanUpdateSlotList();
			}
		}
		else
		{
			// request the team from the host
			if (AreSlotListUpdatesEnabled())
			{
				AsciiString options;
				options.format("Team=%d", team);
				TheLAN->RequestGameOptions(options, true);
			}
		}
	}
}

static void handleStartingCashSelection()
{
    if(fixedSalvageLobby())return;
  LANGameInfo *myGame = TheLAN->GetMyGame();

  if (myGame)
  {
    Int selIndex;
    GadgetComboBoxGetSelectedPos(comboBoxStartingCash, &selIndex);

    Money startingCash;
    startingCash.deposit( (UnsignedInt)GadgetComboBoxGetItemData( comboBoxStartingCash, selIndex ), FALSE, FALSE );
    myGame->setStartingCash( startingCash );
    myGame->resetAccepted();

    if (myGame->amIHost())
    {
      if (!s_isIniting)
      {
        // send around the new data
        TheLAN->RequestGameOptions(GenerateGameOptionsString(), true);
        lanUpdateSlotList(); // Update the accepted button UI
      }
    }
  }
}

static void handleLimitSuperweaponsClick()
{
    if(GetEnvironmentVariableA("GENERALS_SALVAGE_LAN_PREVIEW",nullptr,0))
    {
        LANGameInfo *game=TheLAN?TheLAN->GetMyGame():nullptr;
        if(!fixedSalvageLobby() || updatingSalvageFogCheckbox || s_isIniting ||
           !game || !game->amIHost() || salvageLobbyStarting || game->isGameInProgress())return;
        const Bool enabled=GadgetCheckBoxIsChecked(checkboxLimitSuperweapons);
        if(enabled!=game->getSalvageFogOfWar())
        {
            game->setSalvageFogOfWar(enabled);
            game->resetAccepted();
            TheLAN->RequestGameOptions(GenerateGameOptionsString(),true);
            lanUpdateSlotList();
        }
        return;
    }
  LANGameInfo *myGame = TheLAN->GetMyGame();

  if (myGame)
  {
    // At the moment, 1 and 0 are the only choices supported in the GUI, though the system could
    // support more.
    if ( GadgetCheckBoxIsChecked( checkboxLimitSuperweapons ) )
    {
      myGame->setSuperweaponRestriction( 1 );
    }
    else
    {
      myGame->setSuperweaponRestriction( 0 );
    }
    myGame->resetAccepted();

    if (myGame->amIHost())
    {
      if (!s_isIniting)
      {
        // send around a new slotlist
        TheLAN->RequestGameOptions(GenerateGameOptionsString(), true);
        lanUpdateSlotList(); // Update the accepted button UI
      }
    }

  }
}

void lanUpdateSlotList()
{
	if(!AreSlotListUpdatesEnabled() || s_isIniting || applyingSalvageLobby)
		return;
    const bool fixedChanged=configureSalvageLobby();
    if(fixedSalvageLobby() && TheLAN->GetMyGame()->getSlot(3)->isAI() && comboBoxPlayerTemplate[3])
    {
        if(GadgetComboBoxGetLength(comboBoxPlayerTemplate[3])!=3)
            PopulatePlayerTemplateComboBox(3,comboBoxPlayerTemplate,TheLAN->GetMyGame(),FALSE);
    }
	UpdateSlotList( TheLAN->GetMyGame(), comboBoxPlayer, comboBoxColor,
		comboBoxPlayerTemplate, comboBoxTeam, buttonAccept, buttonStart, buttonMapStartPosition);

	updateMapStartSpots(TheLAN->GetMyGame(), buttonMapStartPosition);
    lockSalvageLobbyControls();
    if(buttonStart && (!privateLanLobbyCanAccept() || (fixedSalvageLobby() && !privateLanLobbyOptedIn())))buttonStart->winEnable(FALSE);
    if(fixedChanged)TheLAN->RequestGameOptions(GenerateGameOptionsString(),true);
}

//-------------------------------------------------------------------------------------------------
/** Initialize the Gadgets Options Menu */
//-------------------------------------------------------------------------------------------------
void InitLanGameGadgets()
{
	//Initialize the gadget IDs
	parentLanGameOptionsID = TheNameKeyGenerator->nameToKey( "LanGameOptionsMenu.wnd:LanGameOptionsMenuParent" );
	buttonBackID = TheNameKeyGenerator->nameToKey( "LanGameOptionsMenu.wnd:ButtonBack" );
	buttonStartID = TheNameKeyGenerator->nameToKey( "LanGameOptionsMenu.wnd:ButtonStart" );
	textEntryChatID = TheNameKeyGenerator->nameToKey( "LanGameOptionsMenu.wnd:TextEntryChat" );
	textEntryMapDisplayID = TheNameKeyGenerator->nameToKey( "LanGameOptionsMenu.wnd:TextEntryMapDisplay" );
	listboxChatWindowLanGameID = TheNameKeyGenerator->nameToKey( "LanGameOptionsMenu.wnd:ListboxChatWindowLanGame" );
	buttonChatID = TheNameKeyGenerator->nameToKey( "LanGameOptionsMenu.wnd:ButtonEmote" ); // TODO Rename ButtonEmote to ButtonChat in .wnd file
	buttonSelectMapID = TheNameKeyGenerator->nameToKey( "LanGameOptionsMenu.wnd:ButtonSelectMap" );
  checkboxLimitSuperweaponsID = TheNameKeyGenerator->nameToKey( "LanGameOptionsMenu.wnd:CheckboxLimitSuperweapons" );
  comboBoxStartingCashID = TheNameKeyGenerator->nameToKey( "LanGameOptionsMenu.wnd:ComboBoxStartingCash" );
	windowMapID = TheNameKeyGenerator->nameToKey( "LanGameOptionsMenu.wnd:MapWindow" );

	// Initialize the pointers to our gadgets
	parentLanGameOptions = TheWindowManager->winGetWindowFromId( nullptr, parentLanGameOptionsID );
	DEBUG_ASSERTCRASH(parentLanGameOptions, ("Could not find the parentLanGameOptions"));
	buttonChat = TheWindowManager->winGetWindowFromId( parentLanGameOptions,buttonChatID  );
	DEBUG_ASSERTCRASH(buttonChat, ("Could not find the buttonChat"));
	buttonSelectMap = TheWindowManager->winGetWindowFromId( parentLanGameOptions,buttonSelectMapID  );
	DEBUG_ASSERTCRASH(buttonSelectMap, ("Could not find the buttonSelectMap"));
	buttonStart = TheWindowManager->winGetWindowFromId( parentLanGameOptions,buttonStartID  );
	DEBUG_ASSERTCRASH(buttonStart, ("Could not find the buttonStart"));
	buttonBack = TheWindowManager->winGetWindowFromId( parentLanGameOptions,  buttonBackID);
	DEBUG_ASSERTCRASH(buttonBack, ("Could not find the buttonBack"));
	listboxChatWindowLanGame = TheWindowManager->winGetWindowFromId( parentLanGameOptions, listboxChatWindowLanGameID );
	DEBUG_ASSERTCRASH(listboxChatWindowLanGame, ("Could not find the listboxChatWindowLanGame"));
	textEntryChat = TheWindowManager->winGetWindowFromId( parentLanGameOptions, textEntryChatID );
	DEBUG_ASSERTCRASH(textEntryChat, ("Could not find the textEntryChat"));
	textEntryMapDisplay = TheWindowManager->winGetWindowFromId( parentLanGameOptions, textEntryMapDisplayID );
	DEBUG_ASSERTCRASH(textEntryMapDisplay, ("Could not find the textEntryMapDisplay"));
  checkboxLimitSuperweapons = TheWindowManager->winGetWindowFromId( parentLanGameOptions, checkboxLimitSuperweaponsID );
  DEBUG_ASSERTCRASH(checkboxLimitSuperweapons, ("Could not find the checkboxLimitSuperweapons"));
  comboBoxStartingCash = TheWindowManager->winGetWindowFromId( parentLanGameOptions, comboBoxStartingCashID );
  DEBUG_ASSERTCRASH(comboBoxStartingCash, ("Could not find the comboBoxStartingCash"));
	PopulateStartingCashComboBox(comboBoxStartingCash, TheLAN->GetMyGame());

	windowMap = TheWindowManager->winGetWindowFromId( parentLanGameOptions,windowMapID  );
	DEBUG_ASSERTCRASH(windowMap, ("Could not find the LanGameOptionsMenu.wnd:MapWindow" ));

	Int localSlotNum = TheLAN->GetMyGame()->getLocalSlotNum();
	DEBUG_ASSERTCRASH(localSlotNum >= 0, ("Bad slot number!"));

	//Tooltip function is being set for techBuildings, and supplyDocks
	windowMap->winSetTooltipFunc(MapSelectorTooltip);

	for (Int i = 0; i < MAX_SLOTS; i++)
	{
		AsciiString tmpString;
		tmpString.format("LanGameOptionsMenu.wnd:ComboBoxPlayer%d", i);
		comboBoxPlayerID[i] = TheNameKeyGenerator->nameToKey( tmpString );
		comboBoxPlayer[i] = TheWindowManager->winGetWindowFromId( parentLanGameOptions, comboBoxPlayerID[i] );
		GadgetComboBoxReset(comboBoxPlayer[i]);
		GadgetComboBoxGetEditBox(comboBoxPlayer[i])->winSetTooltipFunc(playerTooltip);

		if(localSlotNum != i)
		{
			GadgetComboBoxAddEntry(comboBoxPlayer[i],TheGameText->fetch("GUI:Open"),white);
			GadgetComboBoxAddEntry(comboBoxPlayer[i],TheGameText->fetch("GUI:Closed"),white);
			GadgetComboBoxAddEntry(comboBoxPlayer[i],TheGameText->fetch("GUI:EasyAI"),white);
			GadgetComboBoxAddEntry(comboBoxPlayer[i],TheGameText->fetch("GUI:MediumAI"),white);
			GadgetComboBoxAddEntry(comboBoxPlayer[i],TheGameText->fetch("GUI:HardAI"),white);
			GadgetComboBoxSetSelectedPos(comboBoxPlayer[i],0);
		}
		/*
		if(i != 0)
		{
			TheLAN->GetMyGame()->getLANSlot(i)->setState(SLOT_OPEN);
		}
		*/

		tmpString.format("LanGameOptionsMenu.wnd:ComboBoxColor%d", i);
		comboBoxColorID[i] = TheNameKeyGenerator->nameToKey( tmpString );
		comboBoxColor[i] = TheWindowManager->winGetWindowFromId( parentLanGameOptions, comboBoxColorID[i] );
		DEBUG_ASSERTCRASH(comboBoxColor[i], ("Could not find the comboBoxColor[%d]",i ));
		PopulateColorComboBox(i, comboBoxColor, TheLAN->GetMyGame());
		GadgetComboBoxSetSelectedPos(comboBoxColor[i], 0);

		tmpString.format("LanGameOptionsMenu.wnd:ComboBoxPlayerTemplate%d", i);
		comboBoxPlayerTemplateID[i] = TheNameKeyGenerator->nameToKey( tmpString );
		comboBoxPlayerTemplate[i] = TheWindowManager->winGetWindowFromId( parentLanGameOptions, comboBoxPlayerTemplateID[i] );
		DEBUG_ASSERTCRASH(comboBoxPlayerTemplate[i], ("Could not find the comboBoxPlayerTemplate[%d]",i ));
		PopulatePlayerTemplateComboBox(i, comboBoxPlayerTemplate, TheLAN->GetMyGame(), TRUE);

		// add tooltips to the player template combobox and listbox
		comboBoxPlayerTemplate[i]->winSetTooltipFunc(playerTemplateComboBoxTooltip);
		GadgetComboBoxGetListBox(comboBoxPlayerTemplate[i])->winSetTooltipFunc(playerTemplateListBoxTooltip);

		tmpString.format("LanGameOptionsMenu.wnd:ComboBoxTeam%d", i);
		comboBoxTeamID[i] = TheNameKeyGenerator->nameToKey( tmpString );
		comboBoxTeam[i] = TheWindowManager->winGetWindowFromId( parentLanGameOptions, comboBoxTeamID[i] );
		DEBUG_ASSERTCRASH(comboBoxTeam[i], ("Could not find the comboBoxTeam[%d]",i ));
		PopulateTeamComboBox(i, comboBoxTeam, TheLAN->GetMyGame());

		tmpString.clear();
		tmpString.format("LanGameOptionsMenu.wnd:ButtonAccept%d", i);
		buttonAcceptID[i] = TheNameKeyGenerator->nameToKey( tmpString );
		buttonAccept[i] = TheWindowManager->winGetWindowFromId( parentLanGameOptions, buttonAcceptID[i] );
		DEBUG_ASSERTCRASH(buttonAccept[i], ("Could not find the buttonAccept[%d]",i ));
		buttonAccept[i]->winSetTooltipFunc(gameAcceptTooltip);
//
//		tmpString.format("LanGameOptionsMenu.wnd:ButtonStartPosition%d", i);
//		buttonStartPositionID[i] = TheNameKeyGenerator->nameToKey( tmpString );
//		buttonStartPosition[i] = TheWindowManager->winGetWindowFromId( parentLanGameOptions, buttonStartPositionID[i] );
//		DEBUG_ASSERTCRASH(buttonStartPosition[i], ("Could not find the ButtonStartPosition[%d]",i ));

		tmpString.format("LanGameOptionsMenu.wnd:ButtonMapStartPosition%d", i);
		buttonMapStartPositionID[i] = TheNameKeyGenerator->nameToKey( tmpString );
		buttonMapStartPosition[i] = TheWindowManager->winGetWindowFromId( parentLanGameOptions, buttonMapStartPositionID[i] );
		DEBUG_ASSERTCRASH(buttonMapStartPosition[i], ("Could not find the ButtonMapStartPosition[%d]",i ));

		if(i !=0 && buttonAccept[i])
			buttonAccept[i]->winHide(TRUE);
	}
	if( buttonAccept[0] )
		GadgetButtonSetEnabledColor(buttonAccept[0], acceptTrueColor );

}

void DeinitLanGameGadgets()
{
    checkboxResync=nullptr;checkboxUnlimitedAIMoney=nullptr;checkboxSalvageSolo=nullptr;buttonCheckpoint=nullptr;resyncEnabled=false;updatingResyncCheckbox=false;updatingUnlimitedAIMoney=false;updatingSalvageSolo=false;
    superweaponDropdown=nullptr;updatingSuperweaponDropdown=false;
    cameraHeightDropdown=nullptr;updatingCameraHeightDropdown=false;
    updatingSalvageFogCheckbox=false;
	parentLanGameOptions = nullptr;
	buttonChat = nullptr;
	buttonSelectMap = nullptr;
	buttonStart = nullptr;
	buttonBack = nullptr;
	listboxChatWindowLanGame = nullptr;
	textEntryChat = nullptr;
	textEntryMapDisplay = nullptr;
  checkboxLimitSuperweapons = nullptr;
  comboBoxStartingCash = nullptr;
	if (windowMap)
	{
		windowMap->winSetUserData(nullptr);
		windowMap = nullptr;
	}
	for (Int i = 0; i < MAX_SLOTS; i++)
	{
		comboBoxPlayer[i] = nullptr;
		comboBoxColor[i] = nullptr;
		comboBoxPlayerTemplate[i] = nullptr;
		comboBoxTeam[i] = nullptr;
		buttonAccept[i] = nullptr;
//		buttonStartPosition[i] = nullptr;
		buttonMapStartPosition[i] = nullptr;
	}
}

//-------------------------------------------------------------------------------------------------
/** Initialize the Lan Game Options Menu */
//-------------------------------------------------------------------------------------------------
void LanGameOptionsMenuInit( WindowLayout *layout, void *userData )
{
#if defined(_WIN32)
    extern bool privateSalvageScoreStarting();
    if(privateSalvageScoreStarting())return;
#endif
	if (TheLAN->GetMyGame() && TheLAN->GetMyGame()->isGameInProgress())
	{
		// If we init while the game is in progress, we are really returning to the menu
		// after the game.  So, we pop the menu and go back to the lobby.  Whee!
		DEBUG_LOG(("Popping to lobby after a game!"));
		TheShell->popImmediate();
		return;
	}
	s_isIniting = TRUE;
    salvageLobbyStarting=false;applyingSalvageLobby=false;

	LANbuttonPushed = false;
	LANisShuttingDown = false;

	//initialize the gadgets
	EnableSlotListUpdates(FALSE);
	InitLanGameGadgets();
    createResyncControls();
    createSuperweaponDropdown();
    createCameraHeightDropdown();createCheckpointControl();
	EnableSlotListUpdates(TRUE);
	Int start = 0;

	// Make sure the text fields are clear
	GadgetListBoxReset( listboxChatWindowLanGame );
	GadgetTextEntrySetText(textEntryChat, UnicodeString::TheEmptyString);

	//The dialog needs to react differently depending on whether it's the host or not.
	TheMapCache->updateCache();
	if (TheLAN->AmIHost())
	{
		// read in some prefs
		LANGameInfo *game = TheLAN->GetMyGame();
		LANGameSlot *slot = game->getLANSlot(0);
		LANPreferences pref;
		slot->setColor( pref.getPreferredColor() );
		slot->setPlayerTemplate( pref.getPreferredFaction() );
		slot->setNATBehavior(FirewallHelperClass::FIREWALL_TYPE_SIMPLE);
		game->setMap( GetEnvironmentVariableA("GENERALS_SALVAGE_LAN_PREVIEW",nullptr,0) ?
            AsciiString(salvageBattlefields[0].path) : pref.getPreferredMap() );
    game->setStartingCash( pref.getStartingCash() );
    game->setSuperweaponRestriction( pref.getSuperweaponLimit() );
    game->setCameraHeight(getLocalCameraHeight());
		AsciiString lowerMap = game->getMap();
		lowerMap.toLower();
		std::map<AsciiString, MapMetaData>::iterator it = TheMapCache->find(lowerMap);
		if (it != TheMapCache->end())
		{
			TheLAN->GetMyGame()->getSlot(0)->setMapAvailability(true);
			TheLAN->GetMyGame()->setMapCRC( it->second.m_CRC );
			TheLAN->GetMyGame()->setMapSize( it->second.m_filesize );

			TheLAN->GetMyGame()->adjustSlotsForMap(); // BGC- adjust the slots for the selected map.
		}

		//GadgetTextEntrySetText(comboBoxPlayer[0], TheLAN->GetMyName());
		lanUpdateSlotList();
		updateGameOptions();
		start = 1; // leave my combo boxes usable

		// TheSuperHackers @tweak disable the combo box for the host's player name
		comboBoxPlayer[0]->winEnable(FALSE);
	}
	else
	{

		//DEBUG_LOG(("LanGameOptionsMenuInit(): map is %s", TheLAN->GetMyGame()->getMap().str()));
		buttonStart->winSetText(TheGameText->fetch("GUI:Accept"));
		buttonSelectMap->winEnable( FALSE );
    checkboxLimitSuperweapons->winEnable( FALSE ); // Can look but only host can touch
    comboBoxStartingCash->winEnable( FALSE );      // Ditto
		TheLAN->GetMyGame()->setMapCRC( TheLAN->GetMyGame()->getMapCRC() );		// force a recheck
		TheLAN->GetMyGame()->setMapSize( TheLAN->GetMyGame()->getMapSize() ); // of if we have the map
		TheLAN->RequestHasMap();
		lanUpdateSlotList();
		updateGameOptions();
	}
	for (Int i = start; i < MAX_SLOTS; ++i)
	{
		//I'm a client, disable the controls I can't touch.
		if (!TheLAN->AmIHost())
			comboBoxPlayer[i]->winEnable(FALSE);

		comboBoxColor[i]->winEnable(FALSE);
		comboBoxPlayerTemplate[i]->winEnable(FALSE);
		comboBoxTeam[i]->winEnable(FALSE);
//		buttonStartPosition[i]->winEnable(FALSE);
	}

//	for (i = 0; i < MAX_SLOTS; ++i)
//	{
//		if (buttonStartPosition[i])
//			buttonStartPosition[i]->winHide(TRUE); // not picking start spots this way any more
//	}
//
	// Show the Menu
	layout->hide( FALSE );
    lockSalvageLobbyControls();
    if(fixedSalvageLobby())
    {
        GameWindow *title=TheWindowManager->winGetWindowFromId(parentLanGameOptions,TheNameKeyGenerator->nameToKey("LanGameOptionsMenu.wnd:StaticTextTitle"));
        if(title)GadgetStaticTextSetText(title,UnicodeString(L"MISSION BRIEFING"));
        applySalvageMenuTheme(parentLanGameOptions,true);
        GameWindow *panel=TheWindowManager->winGetWindowFromId(parentLanGameOptions,TheNameKeyGenerator->nameToKey("LanGameOptionsMenu.wnd:GadgetParent"));
        applySalvageMenuTheme(panel,true);
    }

	// Set Keyboard to Main Parent
	TheWindowManager->winSetFocus( parentLanGameOptions );

	s_isIniting = FALSE;
    configureSalvageLobby();
    updateGameOptions();

	if (TheLAN->AmIHost())
	{
		TheLAN->RequestGameOptions(GenerateGameOptionsString(),true);
		TheLAN->RequestGameAnnounce();
	}
	lanUpdateSlotList();
	LanPositionStartSpots();
    if(fixedSalvageLobby())
    {
        TheTransitionHandler->reset();
        GameWindow *panel=TheWindowManager->winGetWindowFromId(parentLanGameOptions,TheNameKeyGenerator->nameToKey("LanGameOptionsMenu.wnd:GadgetParent"));
        if(panel)panel->winHide(FALSE);
        lockSalvageLobbyControls();
    }
    else TheTransitionHandler->setGroup("LanGameOptionsFade");

	// animate controls
	//TheShell->registerWithAnimateManager(buttonBack, WIN_ANIMATION_SLIDE_RIGHT, TRUE, 1);

}

//-------------------------------------------------------------------------------------------------
/** Update options on screen */
//-------------------------------------------------------------------------------------------------
void updateGameOptions()
{
	LANGameInfo *theGame = TheLAN->GetMyGame();
	UnicodeString mapDisplayName;
	if (theGame && AreSlotListUpdatesEnabled())
	{
		const GameSlot *localSlot = theGame->getConstSlot(theGame->getLocalSlotNum());
		const MapMetaData *mapData = TheMapCache->findMap( TheLAN->GetMyGame()->getMap() );
		if (mapData && localSlot && localSlot->hasMap())
		{
			mapDisplayName.format(L"%ls", mapData->m_displayName.str());
		}
		else
		{
			AsciiString s = TheLAN->GetMyGame()->getMap();
			if (s.reverseFind('\\'))
			{
				s = s.reverseFind('\\') + 1;
			}
			mapDisplayName.format(L"%hs", s.str());
		}
		UnicodeString old = GadgetStaticTextGetText(textEntryMapDisplay);
		if(old.compare(mapDisplayName) != 0)
			LanPositionStartSpots();
		GadgetStaticTextSetText(textEntryMapDisplay, mapDisplayName);

    if (cameraHeightDropdown)
    {
      updatingCameraHeightDropdown=true;
      Int current=-1;
      GadgetComboBoxGetSelectedPos(cameraHeightDropdown,&current);
      const Int desired=(theGame->getCameraHeight()-500)/50;
      if (current!=desired) GadgetComboBoxSetSelectedPos(cameraHeightDropdown,desired);
      updatingCameraHeightDropdown=false;
    }
    if (superweaponDropdown)
    {
      updatingSuperweaponDropdown=true;
      UnsignedShort restriction=theGame->getSuperweaponRestriction();
      const Int desired=restriction==SUPERWEAPON_RESTRICTION_NONE ? 0 : restriction==1 ? 1 : 2;
      Int current=-1;
      GadgetComboBoxGetSelectedPos(superweaponDropdown,&current);
      if (current!=desired)
        GadgetComboBoxSetSelectedPos(superweaponDropdown,desired);
      updatingSuperweaponDropdown=false;
    }
    else if(!fixedSalvageLobby())
      GadgetCheckBoxSetChecked( checkboxLimitSuperweapons, theGame->getSuperweaponRestriction() != 0 );
    if(checkboxUnlimitedAIMoney)
    {
      updatingUnlimitedAIMoney=true;
      if(GadgetCheckBoxIsChecked(checkboxUnlimitedAIMoney)!=theGame->getUnlimitedAIMoney())
        GadgetCheckBoxSetChecked(checkboxUnlimitedAIMoney,theGame->getUnlimitedAIMoney());
      updatingUnlimitedAIMoney=false;
      checkboxUnlimitedAIMoney->winEnable(TheLAN->AmIHost());
    }
		Int itemCount = GadgetComboBoxGetLength(comboBoxStartingCash);
    Int index = 0;
    for ( ; index < itemCount; index++ )
    {
      Int value  = (Int)GadgetComboBoxGetItemData(comboBoxStartingCash, index);
      if ( value == theGame->getStartingCash().countMoney() )
      {
        GadgetComboBoxSetSelectedPos(comboBoxStartingCash, index, TRUE);
        break;
      }
    }

    DEBUG_ASSERTCRASH( fixedSalvageLobby() || index < itemCount, ("Could not find new starting cash amount %d in list", theGame->getStartingCash().countMoney() ) );
    lockSalvageLobbyControls();
	}
}


//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
void setLANPlayerTooltip(LANPlayer* player)
{
	UnicodeString tooltip;

	if (!player->getLogin().isEmpty() || !player->getHost().isEmpty())
	{
		tooltip.format(TheGameText->fetch("TOOLTIP:LANPlayer"), player->getLogin().str(), player->getHost().str());
	}

#if defined(RTS_DEBUG)
	UnicodeString ip;
	ip.format(L" - %d.%d.%d.%d", PRINTF_IP_AS_4_INTS(player->getIP()));
	tooltip.concat(ip);
#endif

	if (!tooltip.isEmpty())
	{
		TheMouse->setCursorTooltip( tooltip );
	}
}


//-------------------------------------------------------------------------------------------------
/** This is called when a shutdown is complete for this menu */
//-------------------------------------------------------------------------------------------------
static void shutdownComplete( WindowLayout *layout )
{
	DeinitLanGameGadgets();
	textEntryMapDisplay = nullptr;
	LANisShuttingDown = false;

	// hide the layout
	layout->hide( TRUE );

	// our shutdown is complete
	TheShell->shutdownComplete( layout, (LANnextScreen != nullptr) );

	if (LANnextScreen != nullptr)
	{
		TheShell->push(LANnextScreen);
	}

	LANnextScreen = nullptr;

}

//-------------------------------------------------------------------------------------------------
/** Lan Game Options menu shutdown method */
//-------------------------------------------------------------------------------------------------
void LanGameOptionsMenuShutdown( WindowLayout *layout, void *userData )
{
	TheMouse->setCursor(Mouse::ARROW);
	TheMouse->setMouseText(UnicodeString::TheEmptyString,nullptr,nullptr);
	EnableSlotListUpdates(FALSE);
	LANisShuttingDown = true;

	// if we are shutting down for an immediate pop, skip the animations
	Bool popImmediate = *(Bool *)userData;
	if( popImmediate )
	{

		shutdownComplete( layout );
		return;

	}

    if(std::getenv("GENERALS_SALVAGE_LAN_PREVIEW"))TheTransitionHandler->reset();
    else
    {
        TheShell->reverseAnimatewindow();
        TheTransitionHandler->reverse("LanGameOptionsFade");
    }
	if (TheLAN)
		TheLAN->ResetGameStartTimer();

	/*
	// hide menu
	layout->hide( TRUE );

	// Reset the LAN singleton
//	TheLAN->reset();

	// our shutdown is complete
	TheShell->shutdownComplete( layout );
	*/
}

//-------------------------------------------------------------------------------------------------
/** Lan Game Options menu update method */
//-------------------------------------------------------------------------------------------------
void LanGameOptionsMenuUpdate( WindowLayout * layout, void *userData)
{
	if(LANisShuttingDown && TheShell->isAnimFinished() && TheTransitionHandler->isFinished())
		shutdownComplete(layout);
	//TheLAN->update(); // this is handled in the lobby
}

//-------------------------------------------------------------------------------------------------
/** Lan Game Options menu input callback */
//-------------------------------------------------------------------------------------------------
WindowMsgHandledType LanGameOptionsMenuInput( GameWindow *window, UnsignedInt msg,
																			 WindowMsgData mData1, WindowMsgData mData2 )
{
	switch( msg )
	{

		// --------------------------------------------------------------------------------------------
		case GWM_CHAR:
		{
			UnsignedByte key = mData1;
			UnsignedByte state = mData2;
			if (LANbuttonPushed)
				break;

			switch( key )
			{
				// ----------------------------------------------------------------------------------------
				case KEY_ESC:
				{
					//
					// send a simulated selected event to the parent window of the
					// back/exit button
					//
					if( BitIsSet( state, KEY_STATE_UP ) )
					{
						TheWindowManager->winSendSystemMsg( window, GBM_SELECTED,
																							(WindowMsgData)buttonBack, buttonBackID );
					}
					// don't let key fall through anywhere else
					return MSG_HANDLED;
				}
			}
		}
	}
	return MSG_IGNORED;
}


//-------------------------------------------------------------------------------------------------
/** Lan Game Options menu window system callback */
//-------------------------------------------------------------------------------------------------
WindowMsgHandledType LanGameOptionsMenuSystem( GameWindow *window, UnsignedInt msg,
														 WindowMsgData mData1, WindowMsgData mData2 )
{
	UnicodeString txtInput;
	switch( msg )
	{
		//-------------------------------------------------------------------------------------------------
		case GWM_CREATE:
			{
				break;
			}
		//-------------------------------------------------------------------------------------------------
		case GWM_DESTROY:
			{
				if (windowMap)
					windowMap->winSetUserData(nullptr);

				break;
			}
		//-------------------------------------------------------------------------------------------------
		case GWM_INPUT_FOCUS:
			{
				// if we're givin the opportunity to take the keyboard focus we must say we want it
				if( mData1 == TRUE )
					*(Bool *)mData2 = TRUE;

				return MSG_HANDLED;
			}
		//-------------------------------------------------------------------------------------------------
		case GCM_SELECTED:
			{
				if (LANbuttonPushed)
					break;
				GameWindow *control = (GameWindow *)mData1;
				Int controlID = control->winGetWindowId();

				if(controlID == checkboxUnlimitedAIMoneyID)
				{
				    handleUnlimitedAIMoneyClick();
				    return MSG_HANDLED;
				}
				LANGameInfo *myGame = TheLAN->GetMyGame();

        if (controlID == cameraHeightDropdownID && cameraHeightDropdown)
        {
          if (!fixedSalvageLobby() && !updatingCameraHeightDropdown && !s_isIniting && myGame && myGame->amIHost())
          {
            Int choice=-1;
            GadgetComboBoxGetSelectedPos(cameraHeightDropdown,&choice);
            if (choice>=0 && choice<=6 && myGame->getCameraHeight()!=500+choice*50)
            {
              myGame->setCameraHeight(500+choice*50);
              myGame->resetAccepted();
              TheLAN->RequestGameOptions(GenerateGameOptionsString(),true);
              lanUpdateSlotList();
            }
          }
        }
        else if (controlID == superweaponDropdownID && superweaponDropdown)
        {
          if (!fixedSalvageLobby() && !updatingSuperweaponDropdown && !s_isIniting && myGame && myGame->amIHost())
          {
            Int choice=-1;
            GadgetComboBoxGetSelectedPos(superweaponDropdown,&choice);
            if (choice>=0 && choice<=2)
            {
              UnsignedShort limit=choice==0 ? SUPERWEAPON_RESTRICTION_NONE : choice==1 ? 1 : 0;
              if (myGame->getSuperweaponRestriction()!=limit)
              {
                myGame->setSuperweaponRestriction(limit);
                myGame->resetAccepted();
                TheLAN->RequestGameOptions(GenerateGameOptionsString(),true);
                lanUpdateSlotList();
              }
            }
          }
        }
        else if ( controlID == comboBoxStartingCashID )
        {
          handleStartingCashSelection();
        }
        else
        {
				  for (Int i = 0; i < MAX_SLOTS; i++)
				  {
					  if (controlID == comboBoxColorID[i])
					  {
						  handleColorSelection(i);
					  }
					  else if (controlID == comboBoxPlayerTemplateID[i])
					  {
						  handlePlayerTemplateSelection(i);
					  }
					  else if (controlID == comboBoxTeamID[i])
					  {
						  handleTeamSelection(i);
					  }
					  else if( controlID == comboBoxPlayerID[i] && myGame->amIHost() )
					  {
						  // We don't have anything that'll happen if we click on ourselves
						  if(fixedSalvageLobby() || i == myGame->getLocalSlotNum())
						   break;
						  // Get
						  Int pos = -1;
						  GadgetComboBoxGetSelectedPos(comboBoxPlayer[i], &pos);
						  if( pos != SLOT_PLAYER && pos >= 0)
						  {
							  if( myGame->getLANSlot(i)->getState() == SLOT_PLAYER )
							  {
								  UnicodeString name = myGame->getPlayerName(i);
								  myGame->getLANSlot(i)->setState(SlotState(pos));
								  myGame->resetAccepted();
								  TheLAN->OnPlayerLeave(name);
							  }
							  else if( myGame->getLANSlot(i)->getState() != pos )
							  {
								  Bool wasAI = (myGame->getLANSlot(i)->isAI());
								  myGame->getLANSlot(i)->setState(SlotState(pos));
								  Bool isAI = (myGame->getLANSlot(i)->isAI());
								  if (wasAI || isAI)
									  myGame->resetAccepted();
								  if (wasAI ^ isAI)
									  PopulatePlayerTemplateComboBox(i, comboBoxPlayerTemplate, myGame, wasAI);
								  if (!s_isIniting)
								  {
									  TheLAN->RequestGameOptions(GenerateGameOptionsString(), true);
									  lanUpdateSlotList();
								  }
							  }
						  }
              break;
            }
          }
				}
        break;
			}
		//-------------------------------------------------------------------------------------------------
		case GBM_SELECTED:
			{
				if (LANbuttonPushed)
					break;
				GameWindow *control = (GameWindow *)mData1;
				Int controlID = control->winGetWindowId();

                if(controlID==checkboxSalvageSoloID)
                {
                    LANGameInfo *game=TheLAN->GetMyGame();
                    if(!updatingSalvageSolo && !s_isIniting && game && game->amIHost() && !salvageLobbyStarting && !game->isGameInProgress())
                    {
                        const Bool enabled=GadgetCheckBoxIsChecked(checkboxSalvageSolo);
                        if((!enabled || salvageHumanCount(game)==1) && enabled!=game->getSalvageSoloMode())
                        {
                            game->setSalvageSoloMode(enabled);
                            game->resetAccepted();
                            TheLAN->RequestGameOptions(GenerateGameOptionsString(),true);
                            lanUpdateSlotList();
                        }
                    }
                    return MSG_HANDLED;
                }
                if(controlID==checkboxResyncID)
                {
                    toggleResyncControls();
                    return MSG_HANDLED;
                }
				if ( controlID == buttonBackID )
				{
                    applyPrivateLanSessionCode(nullptr);
                    privateLanLobbyCompatibilityReset();
					if( mapSelectLayout )
						{
							mapSelectLayout->destroyWindows();
							deleteInstance(mapSelectLayout);
							mapSelectLayout = nullptr;
						}
					TheLAN->RequestGameLeave();
					//TheShell->pop();

				}
				else if ( controlID == buttonChatID )
				{
					// read the user's input
					txtInput.set(GadgetTextEntryGetText( textEntryChat ));
					// Clear the text entry line
					GadgetTextEntrySetText(textEntryChat, UnicodeString::TheEmptyString);
					// Clean up the text (remove leading/trailing chars, etc)
					txtInput.trim();
					// Echo the user's input to the chat window
					if (!txtInput.isEmpty())
					{
						TheLAN->RequestPlayerChat(txtInput);
					}
				}
				else if(controlID==buttonCheckpointID){selectCheckpointControl();return MSG_HANDLED;}
                else if ( controlID == buttonSelectMapID )
				{
                    if(!TheLAN->AmIHost())return MSG_HANDLED;
					//buttonBack->winEnable( false );

					mapSelectLayout = TheWindowManager->winCreateLayout( "Menus/LanMapSelectMenu.wnd" );
					mapSelectLayout->runInit();
					mapSelectLayout->hide( FALSE );
					mapSelectLayout->bringForward();

				}
				else if ( controlID == buttonStartID )
				{
                    if(!commitResyncControls()) return MSG_HANDLED;
					if (TheLAN->AmIHost())
					{
						StartPressed();
						//TheLAN->RequestGameStart();
					}
					else
					{
						//I'm the Client... send an accept message to the host.
						TheLAN->RequestAccept();

						// Disable the accept button
						EnableAcceptControls(TRUE, TheLAN->GetMyGame(), comboBoxPlayer, comboBoxColor, comboBoxPlayerTemplate,
							comboBoxTeam, buttonAccept, buttonStart, buttonMapStartPosition);

					}
				}
        else if ( controlID == checkboxLimitSuperweaponsID )
        {
          handleLimitSuperweaponsClick();
        }
				else
				{
					for (Int i = 0; i < MAX_SLOTS; i++)
					{
						if (controlID == buttonMapStartPositionID[i])
						{
                            if(fixedSalvageLobby())return MSG_HANDLED;
							LANGameInfo *game = TheLAN->GetMyGame();
							Int playerIdxInPos = -1;
							for (Int j=0; j<MAX_SLOTS; ++j)
							{
								LANGameSlot *slot = game->getLANSlot(j);
								if (slot && slot->getStartPos() == i)
								{
									playerIdxInPos = j;
									break;
								}
							}
							if (playerIdxInPos >= 0)
							{
								LANGameSlot *slot = game->getLANSlot(playerIdxInPos);
								if (playerIdxInPos == game->getLocalSlotNum() || (game->amIHost() && slot && slot->isAI()))
								{
									// it's one of my type.  Try to change it.
									Int nextPlayer = getNextSelectablePlayer(playerIdxInPos+1);
									handleStartPositionSelection(playerIdxInPos, -1);
									if (nextPlayer >= 0)
									{
										handleStartPositionSelection(nextPlayer, i);
									}
								}
							}
							else
							{
								// nobody in the slot - put us in
								Int nextPlayer = getNextSelectablePlayer(0);
								if (nextPlayer < 0)
									nextPlayer = getFirstSelectablePlayer(game);
								handleStartPositionSelection(nextPlayer, i);
							}
						}
					}
				}

				break;
			}
		//-------------------------------------------------------------------------------------------------
		case GBM_SELECTED_RIGHT:
		{
			if (LANbuttonPushed)
				break;

			GameWindow *control = (GameWindow *)mData1;
			Int controlID = control->winGetWindowId();
			for (Int i = 0; i < MAX_SLOTS; i++)
			{
				if (controlID == buttonMapStartPositionID[i])
				{
					LANGameInfo *game = TheLAN->GetMyGame();
					Int playerIdxInPos = -1;
					for (Int j=0; j<MAX_SLOTS; ++j)
					{
						LANGameSlot *slot = game->getLANSlot(j);
						if (slot && slot->getStartPos() == i)
						{
							playerIdxInPos = j;
							break;
						}
					}
					if (playerIdxInPos >= 0)
					{
						LANGameSlot *slot = game->getLANSlot(playerIdxInPos);
						if (playerIdxInPos == game->getLocalSlotNum() || (game->amIHost() && slot && slot->isAI()))
						{
							// it's one of my type.  Remove it.
							handleStartPositionSelection(playerIdxInPos, -1);
						}
					}
				}
			}
			break;
		}
		//-------------------------------------------------------------------------------------------------
		case GEM_EDIT_DONE:
			{
				if (LANbuttonPushed)
					break;
				GameWindow *control = (GameWindow *)mData1;
				Int controlID = control->winGetWindowId();

				// Take the user's input and echo it into the chat window as well as
				// send it to the other clients on the lan
				if ( controlID == textEntryChatID )
				{

					// read the user's input
					txtInput.set(GadgetTextEntryGetText( textEntryChat ));
					// Clear the text entry line
					GadgetTextEntrySetText(textEntryChat, UnicodeString::TheEmptyString);
					// Clean up the text (remove leading/trailing chars, etc)
					txtInput.trim();
					// Echo the user's input to the chat window
					if (!txtInput.isEmpty())
					{
						TheLAN->RequestPlayerChat(txtInput);
					}

				}
				break;
			}
		//-------------------------------------------------------------------------------------------------
		default:
			return MSG_IGNORED;
	}
	return MSG_HANDLED;
}

//-------------------------------------------------------------------------------------------------
/** Utility FUnction used as a bridge from other windows to this one */
//-------------------------------------------------------------------------------------------------
void PostToLanGameOptions( PostToLanGameType post )
{
	if (post >= POST_TO_LAN_GAME_TYPE_COUNT)
		return;
	LanPositionStartSpots();
	switch (post)
	{
			//-------------------------------------------------------------------------------------------------
		case SEND_GAME_OPTS:
		{
			LANGameInfo *game = TheLAN->GetMyGame();
			game->resetAccepted();
			updateGameOptions();
			lanUpdateSlotList();

			//buttonBack->winEnable( true );

			for(Int i = 0; i < MAX_SLOTS; ++i)
			{
				game->getSlot(i)->setStartPos(-1);
			}

			TheLAN->RequestGameOptions(GenerateGameOptionsString(), true);
			break;
		}
		case MAP_BACK:
		{
				//buttonBack->winEnable( true );
		}
		default:
			return;
	}
}

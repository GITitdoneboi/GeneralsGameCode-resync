#pragma once
#include "GameClient/CameraHeight.h"
// Clone native combo visuals; no changes to .wnd or BIG files are necessary.
static void copyCameraComboVisuals(GameWindow *dst, GameWindow *src)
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
static GameWindow *createCameraCombo(GameWindow *owner, GameWindow *parent, GameWindow *src, NameKeyType id, Int x, Int y, Int w, Int h, Bool compact=FALSE)
{
    if (!owner || !parent || !src || w<=0 || h<=0) return nullptr;
    GameWindow *combo=TheWindowManager->winGetWindowFromId(owner,id);
    if (combo) return combo;
    WinInstanceData inst;
    inst.m_style=GWS_COMBO_BOX;
    inst.m_font=src->winGetFont();
    ComboBoxData data={};
    data.maxChars=32;
    data.maxDisplay=4;
    data.entryData=NEW EntryData;
    memset(data.entryData,0,sizeof(EntryData));
    data.entryData->maxTextLen=data.maxChars;
    data.listboxData=NEW ListboxData;
    memset(data.listboxData,0,sizeof(ListboxData));
    data.listboxData->listLength=10;
    data.listboxData->forceSelect=TRUE;
    data.listboxData->columns=1;
    combo=TheWindowManager->gogoGadgetComboBox(parent,WIN_STATUS_ENABLED|WIN_STATUS_ACTIVE|(src->winGetStatus()&WIN_STATUS_IMAGE),
        x,y,w,h,&inst,&data,inst.m_font,FALSE);
    if (!combo) { delete data.entryData; delete data.listboxData; return nullptr; }
    combo->winSetWindowId(id);
    combo->winSetOwner(owner);
    copyCameraComboVisuals(combo,src);
    copyCameraComboVisuals(GadgetComboBoxGetDropDownButton(combo),GadgetComboBoxGetDropDownButton(src));
    copyCameraComboVisuals(GadgetComboBoxGetEditBox(combo),GadgetComboBoxGetEditBox(src));
    copyCameraComboVisuals(GadgetComboBoxGetListBox(combo),GadgetComboBoxGetListBox(src));
    GadgetComboBoxSetFont(combo,src->winGetFont());
    for (Int v=500;v<=800;v+=50)
    {
        UnicodeString label; label.format(compact ? L"View: %d" : L"View height: %d",v);
        GadgetComboBoxAddEntry(combo,label,src->winGetEnabledTextColor());
    }
    return combo;
}

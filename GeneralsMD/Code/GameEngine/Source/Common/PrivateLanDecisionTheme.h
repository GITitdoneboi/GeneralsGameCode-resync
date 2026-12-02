#pragma once

// Original control-panel styling shared by the two native decision dialogs.
// Keep existing Win32 ownership, controls, keyboard input and recovery protocol.
namespace {
enum { DecisionDetailId = 1002, DecisionTitleId = 1003, DecisionLabelId = 1004 };

class PrivateDecisionDialogTheme {
    HBRUSH panel = CreateSolidBrush(RGB(26,32,39));
    HBRUSH detail = CreateSolidBrush(RGB(17,23,29));
    HFONT body = CreateFontW(-16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    HFONT title = CreateFontW(-20,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    HFONT action = CreateFontW(-16,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    static void fill(HDC dc,const RECT &r,COLORREF color) {
        HBRUSH brush=(HBRUSH)GetStockObject(DC_BRUSH);
        const COLORREF old=SetDCBrushColor(dc,color);
        FillRect(dc,&r,brush);
        SetDCBrushColor(dc,old);
    }
    static void outline(HDC dc,const RECT &r,COLORREF color) {
        HBRUSH brush=(HBRUSH)GetStockObject(DC_BRUSH);
        const COLORREF old=SetDCBrushColor(dc,color);
        FrameRect(dc,&r,brush);
        SetDCBrushColor(dc,old);
    }
    HFONT fallback(HFONT font) const {
        return font?font:(HFONT)GetStockObject(DEFAULT_GUI_FONT);
    }
    bool paintButton(const DRAWITEMSTRUCT *item) const {
        if(!item || item->CtlType!=ODT_BUTTON) return false;
        const bool disabled=(item->itemState&ODS_DISABLED)!=0;
        const bool pressed=(item->itemState&ODS_SELECTED)!=0;
        const bool focus=(item->itemState&ODS_FOCUS)!=0;
        COLORREF bg=RGB(53,62,70),edge=RGB(119,135,148);
        if(item->CtlID==IDNO || item->CtlID==IDOK){bg=RGB(43,84,62);edge=RGB(125,207,143);}
        else if(item->CtlID==IDYES){bg=RGB(91,57,39);edge=RGB(228,174,67);}
        if(pressed)bg=RGB(30,42,50);
        if(disabled){bg=RGB(41,47,53);edge=RGB(73,82,90);}
        const RECT r=item->rcItem;
        fill(item->hDC,r,bg);
        outline(item->hDC,r,focus&&!disabled?RGB(235,241,245):edge);
        RECT stripe={r.left+2,r.top+2,r.right-2,r.top+4};
        fill(item->hDC,stripe,edge);
        wchar_t label[128]={};GetWindowTextW(item->hwndItem,label,128);
        RECT text=r;
        const HGDIOBJ oldFont=SelectObject(item->hDC,fallback(action));
        const int oldMode=SetBkMode(item->hDC,TRANSPARENT);
        const COLORREF oldText=SetTextColor(item->hDC,disabled?RGB(126,138,148):RGB(235,241,245));
        DrawTextW(item->hDC,label,-1,&text,DT_SINGLELINE|DT_VCENTER|DT_CENTER|DT_NOPREFIX|DT_END_ELLIPSIS);
        SetTextColor(item->hDC,oldText);SetBkMode(item->hDC,oldMode);
        SelectObject(item->hDC,oldFont);
        if(focus&&!disabled){RECT mark=r;InflateRect(&mark,-4,-5);DrawFocusRect(item->hDC,&mark);}
        return true;
    }
public:
    ~PrivateDecisionDialogTheme(){
        if(panel)DeleteObject(panel);if(detail)DeleteObject(detail);
        if(body)DeleteObject(body);if(title)DeleteObject(title);if(action)DeleteObject(action);
    }
    void attach(HWND dialog){
        SetWindowLongPtrW(dialog,DWLP_USER,(LONG_PTR)this);
        // Use the dark title bar on supported Windows versions, without adding
        // a mandatory DWM import or depending on private/undocumented APIs.
        HMODULE dwm=LoadLibraryExW(L"dwmapi.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(dwm){
            using SetAttribute=HRESULT (WINAPI*)(HWND,DWORD,LPCVOID,DWORD);
            auto setAttribute=reinterpret_cast<SetAttribute>(GetProcAddress(dwm,"DwmSetWindowAttribute"));
            if(setAttribute){
                const BOOL enabled=TRUE;
                const COLORREF caption=RGB(26,32,39),text=RGB(235,241,245),border=RGB(65,73,81);
                // DWMWA_USE_IMMERSIVE_DARK_MODE, DWMWA_BORDER_COLOR,
                // DWMWA_CAPTION_COLOR, DWMWA_TEXT_COLOR (Win11).
                setAttribute(dialog,20,&enabled,sizeof(enabled));
                setAttribute(dialog,34,&border,sizeof(border));
                setAttribute(dialog,35,&caption,sizeof(caption));
                setAttribute(dialog,36,&text,sizeof(text));
            }
            FreeLibrary(dwm);
        }
    }
    void font(HWND control, bool emphasis=false, bool button=false) const {
        SendMessageW(control,WM_SETFONT,(WPARAM)fallback(emphasis?title:button?action:body),TRUE);
    }
    bool message(HWND dialog,UINT msg,WPARAM wp,LPARAM lp,INT_PTR &result) {
        if(msg==WM_DRAWITEM && paintButton(reinterpret_cast<const DRAWITEMSTRUCT*>(lp))){result=TRUE;return true;}
        if(msg==WM_ERASEBKGND){
            RECT r={};GetClientRect(dialog,&r);
            HDC dc=(HDC)wp;
            fill(dc,r,RGB(26,32,39));
            RECT stripe={r.left,r.top,r.right,r.top+4};
            fill(dc,stripe,RGB(72,155,220));
            result=TRUE;return true;
        }
        if(msg==WM_CTLCOLORDLG || msg==WM_CTLCOLORSTATIC || msg==WM_CTLCOLOREDIT || msg==WM_CTLCOLORLISTBOX){
            HDC dc=(HDC)wp;
            const int id=msg==WM_CTLCOLORDLG?0:GetDlgCtrlID((HWND)lp);
            const bool inset=id==DecisionDetailId || msg==WM_CTLCOLOREDIT || msg==WM_CTLCOLORLISTBOX;
            SetBkMode(dc,OPAQUE);
            SetBkColor(dc,inset?RGB(17,23,29):RGB(26,32,39));
            SetTextColor(dc,id==DecisionTitleId || id==DecisionLabelId?RGB(228,174,67):RGB(235,241,245));
            result=(INT_PTR)(inset?detail:panel);
            return result!=0;
        }
        return false;
    }
};
static bool privateDecisionThemeMessage(HWND dialog,UINT msg,WPARAM wp,LPARAM lp,INT_PTR &result) {
    auto *theme=reinterpret_cast<PrivateDecisionDialogTheme*>(GetWindowLongPtrW(dialog,DWLP_USER));
    return theme && theme->message(dialog,msg,wp,lp,result);
}
}

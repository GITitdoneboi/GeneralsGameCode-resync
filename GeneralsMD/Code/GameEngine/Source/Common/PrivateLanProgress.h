#pragma once
#include <cwchar>

// A non-activating owned Win32 progress window. No game input, timer,
// simulation calls or network-message pumping from its paint procedure.
// Updates are synchronous WM_PAINT only and throttled during long loops.
namespace {
enum class RecoveryStage { Capture, Connecting, Authenticate, Select, Transfer, Restore, Replay, Verify, Complete, CollectLogs };
class PrivateRecoveryProgress {
    HWND window = nullptr;
    RecoveryStage stage = RecoveryStage::Capture;
    unsigned done = 0, total = 0;
    bool historical = false;
    bool sending = false;
    DWORD lastPaint = 0;
    HFONT title = nullptr, body = nullptr, detailFont = nullptr;
    static void rect(HDC dc, int x, int y, int w, int h, COLORREF color) {
        RECT r = {x,y,x+w,y+h};
        HBRUSH brush = CreateSolidBrush(color);
        if (brush) { FillRect(dc,&r,brush); DeleteObject(brush); }
    }
    static void text(HDC dc, HFONT font, int x, int y, const wchar_t *s, COLORREF color) {
        if (font) SelectObject(dc,font);
        SetBkMode(dc,TRANSPARENT); SetTextColor(dc,color);
        TextOutW(dc,x,y,s,(int)wcslen(s));
    }
    void paint(HWND hwnd) {
        PAINTSTRUCT ps; HDC dc = BeginPaint(hwnd,&ps);
        if (!dc) return;
        RECT r = {}; GetClientRect(hwnd,&r);
        const int w = r.right;
        rect(dc,0,0,w,r.bottom,RGB(26,32,39));
        rect(dc,0,0,w,4,RGB(72,155,220));
        text(dc,title,22,18,L"Re-syncing multiplayer match",RGB(235,241,245));
        text(dc,body,22,54,historical?L"Agreed historical checkpoint found":L"Private LAN - game simulation paused",RGB(161,182,200));
        const wchar_t *caption = L"Preserving original state";
        switch(stage) {
        case RecoveryStage::Capture: break;
        case RecoveryStage::Connecting: caption=L"Connecting to players"; break;
        case RecoveryStage::Authenticate: caption=L"Authenticating players"; break;
        case RecoveryStage::Select: caption=L"Comparing game states"; break;
        case RecoveryStage::Transfer: caption=sending?L"Sending game state":L"Receiving game state"; break;
        case RecoveryStage::Restore: caption=historical?L"Restoring agreed checkpoint":L"Restoring game state"; break;
        case RecoveryStage::Replay: caption=L"Replaying simulation"; break;
        case RecoveryStage::Verify: caption=L"Final verification"; break;
        case RecoveryStage::Complete: caption=L"Re-sync successful"; break;
        case RecoveryStage::CollectLogs: caption=L"Collecting mismatch diagnostics"; break;
        }
        text(dc,body,22,91,caption,RGB(125,207,143));
        wchar_t details[128] = {}, percent[24] = {};
        const int bw=w-44;
        rect(dc,22,121,bw,12,RGB(65,73,81));
        if(stage==RecoveryStage::Complete) {
            rect(dc,22,121,bw,12,RGB(107,198,126));
            text(dc,body,w-83,91,L"100%",RGB(235,241,245));
            wcscpy(details,L"All required checks passed - resuming match");
        } else if(total) {
            const unsigned bounded=done>total?total:done;
            const unsigned pc=(unsigned)((unsigned long long)bounded*100/total);
            rect(dc,22,121,(int)((unsigned long long)bw*bounded/total),12,RGB(107,198,126));
            swprintf(percent,sizeof(percent)/sizeof(percent[0]),L"%u%%",pc);
            text(dc,body,w-83,91,percent,RGB(235,241,245));
            if(stage==RecoveryStage::Transfer)
                swprintf(details,sizeof(details)/sizeof(details[0]),L"%u of %u bytes transferred",bounded,total);
            else if(stage==RecoveryStage::Replay)
                swprintf(details,sizeof(details)/sizeof(details[0]),L"%u of %u frames replayed",bounded,total);
            else
                swprintf(details,sizeof(details)/sizeof(details[0]),L"%u of %u remote players",bounded,total);
        } else {
            // Explicitly indeterminate; never manufacture an overall percent.
            rect(dc,22,121,4,12,RGB(228,174,67));
            wcscpy(details,L"Working - progress not measurable in this stage");
        }
        text(dc,detailFont,22,143,details,RGB(194,205,214));
        rect(dc,22,170,bw,1,RGB(65,73,81));
        const int s=stage==RecoveryStage::CollectLogs?0:(int)stage;
        const wchar_t *labels[] = { L"Mismatch detected", L"Players authenticated",
            historical?L"Checkpoint restored":L"Game state restored",
            historical?L"Replaying commands":L"Replay not required", L"Final verification" };
        const int thresholds[] = {0,3,6,7,8};
        const int active[] = {-1,2,5,6,7};
        for(int i=0;i<5;++i) {
            const bool complete=s>=thresholds[i], current=!complete && s==active[i];
            const COLORREF color=complete?RGB(125,207,143):current?RGB(228,174,67):RGB(161,182,200);
            text(dc,detailFont,22,183+i*22,complete?L"[OK]":current?L"[ > ]":L"[   ]",color);
            text(dc,detailFont,74,183+i*22,labels[i],color);
        }
        EndPaint(hwnd,&ps);
    }
    static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
        auto *self=reinterpret_cast<PrivateRecoveryProgress*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
        if(msg==WM_NCCREATE) {
            self=static_cast<PrivateRecoveryProgress*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
        }
        if(msg==WM_PAINT && self) { self->paint(hwnd); return 0; }
        if(msg==WM_ERASEBKGND || msg==WM_CLOSE) return 1;
        if(msg==WM_MOUSEACTIVATE) return MA_NOACTIVATEANDEAT;
        return DefWindowProcW(hwnd,msg,wp,lp);
    }
public:
    explicit PrivateRecoveryProgress(HWND owner) {
        if(!owner || !IsWindow(owner)) return;
        HINSTANCE module=GetModuleHandleW(nullptr);
        const wchar_t *cls=L"ZeroHourPrivateRecoveryProgress";
        WNDCLASSW wc={}; wc.lpfnWndProc=proc; wc.hInstance=module; wc.lpszClassName=cls;
        if(!RegisterClassW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) return;
        title=CreateFontW(-24,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        body=CreateFontW(-18,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        detailFont=CreateFontW(-16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        RECT r={}; if(!GetWindowRect(owner,&r)) return;
        const int w=610,h=306;
        window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,cls,L"Re-syncing multiplayer match",
            WS_POPUP,r.left+(r.right-r.left-w)/2,r.top+(r.bottom-r.top-h)/2,w,h,owner,nullptr,module,this);
        if(window) { ShowWindow(window,SW_SHOWNOACTIVATE); UpdateWindow(window); }
    }
    ~PrivateRecoveryProgress() { close(); if(title)DeleteObject(title); if(body)DeleteObject(body); if(detailFont)DeleteObject(detailFont); }
    void close() { if(window){DestroyWindow(window);window=nullptr;} }
    void update(RecoveryStage next,unsigned value=0,unsigned maximum=0,bool send=false) {
        if(!window) return;
        const bool change=next!=stage || maximum!=total || send!=sending || (maximum && value==maximum && value!=done);
        stage=next;done=value;total=maximum;sending=send;
        const DWORD now=GetTickCount();
        if(!change && now-lastPaint<100) return;
        lastPaint=now; InvalidateRect(window,nullptr,FALSE); UpdateWindow(window);
    }
    // A decision dialog must never compete with the non-activating progress popup.
    bool suspendForDecision() {
        if(!window || !IsWindowVisible(window)) return false;
        ShowWindow(window,SW_HIDE);
        return true;
    }
    void resumeAfterDecision() {
        if(window) {
            ShowWindow(window,SW_SHOWNOACTIVATE);
            InvalidateRect(window,nullptr,FALSE);
            UpdateWindow(window);
        }
    }
    void checkpoint() { historical=true; }
};
static PrivateRecoveryProgress *privateProgress=nullptr;
struct PrivateRecoveryProgressScope {
    PrivateRecoveryProgress panel;
    explicit PrivateRecoveryProgressScope(HWND owner):panel(owner) { privateProgress=&panel; }
    ~PrivateRecoveryProgressScope(){privateProgress=nullptr;}
    void close(){panel.close();privateProgress=nullptr;}
};
static void recoveryProgress(RecoveryStage s,unsigned done=0,unsigned total=0,bool send=false) {
    if(operationSalvageOpeningEnabled() && salvageTelemetryEnabled()){
        static int previous=-1;static DWORD last=0;
        const DWORD now=GetTickCount();
        if(previous!=(int)s || now-last>=1000){
            char json[192];snprintf(json,sizeof(json),"{\"stage\":%d,\"done\":%u,\"total\":%u,\"sending\":%s}",
                (int)s,done,total,send?"true":"false");
            salvageTelemetryEmit("recovery",0,json);previous=(int)s;last=now;
        }
    }
    if(privateProgress)privateProgress->update(s,done,total,send);
}
static void recoveryHistoricalProgress(){if(privateProgress)privateProgress->checkpoint();}
}

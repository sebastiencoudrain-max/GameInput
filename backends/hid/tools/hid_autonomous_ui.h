#pragma once
#include "hid_offline_ui.h"
#include <atomic>
#include <thread>
#include <array>
namespace dashboard {
constexpr UINT_PTR Tick=1;
constexpr int RunId=201,OpenId=202,CloseId=203,PathId=204;
constexpr COLORREF Bg=RGB(17,24,39),Panel=RGB(30,41,59),Fg=RGB(241,245,249),Muted=RGB(159,174,192);
constexpr COLORREF Green=RGB(74,222,128),Red=RGB(248,113,113),Blue=RGB(96,165,250);
struct Counts {unsigned done=0,passed=0;};
struct Window {
    HWND h{},run{},open{},close{},path{};
    HFONT normal{},large{},heading{};
    std::array<std::atomic<unsigned>,autonomous::GroupCount> counts{};
    std::atomic<bool> done{false};
    std::thread worker;
    offline::SavedReport saved;
    research_log::Session startup;
    bool firstPaint=false,firstTick=false,visibleAtStart=false;
    void Trace(const wchar_t* event,const std::wstring& details=L""){startup.Record(event,details);}
    bool running=false,started=false,smoke=false,completed=false,closeRequested=false;
    int exitCode=0;
    uint64_t began=0,elapsed=0;
    std::wstring status=L"Preparing autonomous checks...";
    ~Window(){if(worker.joinable())worker.join();for(auto f:{normal,large,heading})if(f)DeleteObject(f);}
    HWND Add(const wchar_t* cls,const wchar_t* label,DWORD style,int id){
        auto w=CreateWindowW(cls,label,WS_CHILD|WS_VISIBLE|style,0,0,1,1,h,
            reinterpret_cast<HMENU>(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);
        if(w)SendMessageW(w,WM_SETFONT,reinterpret_cast<WPARAM>(normal),TRUE);
        return w;
    }
    Counts Read(unsigned i)const{
        const unsigned n=counts[i].load(std::memory_order_relaxed);return {n>>16,n&65535u};
    }
    Counts Total()const{Counts all;for(unsigned i=0;i<autonomous::GroupCount;++i){auto n=Read(i);all.done+=n.done;all.passed+=n.passed;}return all;}
    void Start(){
        if(running)return;
        Trace(L"TEST START");
        if(worker.joinable())worker.join();
        for(auto& c:counts)c.store(0,std::memory_order_relaxed);
        done.store(false,std::memory_order_relaxed);saved={};running=true;started=true;completed=false;closeRequested=false;
        began=GetTickCount64();elapsed=0;exitCode=0;status=L"Running real checks on synthetic input...";
        SetWindowTextW(path,L"Report will be saved next to this executable.");
        EnableWindow(run,FALSE);EnableWindow(open,FALSE);
        try{
            worker=std::thread([this]{
                try{
                    saved=offline::RunAndSave([this](unsigned group,bool passed){
                        if(group<counts.size())counts[group].fetch_add(65536u+(passed?1u:0u),std::memory_order_relaxed);
                    });
                }catch(...){saved.error=ERROR_GEN_FAILURE;}
                done.store(true,std::memory_order_release);
            });
        }catch(...){saved.error=ERROR_NOT_ENOUGH_MEMORY;done.store(true,std::memory_order_release);}
        InvalidateRect(h,nullptr,FALSE);
    }
    void Finish(){
        if(worker.joinable())worker.join();
        running=false;completed=true;elapsed=GetTickCount64()-began;
        const auto n=Total();
        bool consistent=n.done==autonomous::TotalChecks&&n.done-n.passed==saved.failures;
        for(unsigned i=0;i<autonomous::GroupCount;++i)consistent=consistent&&Read(i).done==autonomous::GroupTotal(i);
        const DWORD attr=saved.path.empty()?INVALID_FILE_ATTRIBUTES:GetFileAttributesW(saved.path.c_str());
        const bool validFile=!saved.error&&attr!=INVALID_FILE_ATTRIBUTES&&!(attr&FILE_ATTRIBUTE_DIRECTORY);
        exitCode=!consistent||!validFile?2:saved.failures?1:0;
        if(!consistent)status=L"Incomplete or inconsistent test results.";
        else if(!validFile)status=L"Report write failed (error "+std::to_wstring(saved.error)+L").";
        else if(saved.failures)status=L"Completed with failed checks. Report saved.";
        else status=L"Baseline checks passed. See oracle findings in report.";
        SetWindowTextW(path,validFile?saved.path.c_str():L"No verified report available.");
        EnableWindow(run,TRUE);EnableWindow(open,validFile);
        InvalidateRect(h,nullptr,FALSE);
        Trace(L"TEST COMPLETE",L"checks="+std::to_wstring(n.done)+L" passed="+std::to_wstring(n.passed)+L" write error="+std::to_wstring(saved.error)+L" exit="+std::to_wstring(exitCode));
        if(smoke&&(!firstPaint||!firstTick||!visibleAtStart||!startup.Ready()))exitCode=2;
        if(smoke||closeRequested)DestroyWindow(h);
    }
    void Open(){
        if(running||saved.error||saved.path.empty())return;
        if(reinterpret_cast<INT_PTR>(ShellExecuteW(h,L"open",saved.path.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32){
            status=L"Cannot open the report with the associated editor. Copy its path below.";
            InvalidateRect(h,nullptr,FALSE);
        }
    }
    void Layout(){
        RECT r{};GetClientRect(h,&r);
        const int w=int(r.right),y=int(r.bottom)-48;
        MoveWindow(path,24,y-36,(std::max)(1,w-48),25,TRUE);
        MoveWindow(run,24,y,156,30,TRUE);MoveWindow(open,192,y,156,30,TRUE);MoveWindow(close,w-132,y,108,30,TRUE);
    }
    static void Fill(HDC dc,RECT r,COLORREF c){
        if(r.right<=r.left||r.bottom<=r.top)return;
        HBRUSH b=CreateSolidBrush(c);if(b){FillRect(dc,&r,b);DeleteObject(b);}
    }
    void Text(HDC dc,HFONT font,const std::wstring& s,RECT r,COLORREF color,UINT align=DT_LEFT){
        auto old=SelectObject(dc,font);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);
        DrawTextW(dc,s.c_str(),-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|align);SelectObject(dc,old);
    }
    void Bar(HDC dc,int x,int y,int width,int height,unsigned value,unsigned total,COLORREF color){
        if(width<=0)return;
        Fill(dc,{x,y,x+width,y+height},RGB(51,65,85));
        if(total)Fill(dc,{x,y,x+int(uint64_t(width)*(std::min)(value,total)/total),y+height},color);
    }
    void Draw(HDC dc,RECT r){
        const int w=int(r.right);
        Fill(dc,r,Bg);
        Text(dc,heading,L"Autonomous Test Center",{24,16,w-24,49},Fg);
        Text(dc,normal,L"Research 0.4.5 / Offline simulation / No physical controller required",{24,49,w-24,76},Muted);
        const auto total=Total();const unsigned pct=100*total.done/autonomous::TotalChecks;
        Fill(dc,{24,86,w-24,176},Panel);
        Text(dc,large,std::to_wstring(pct)+L"%",{40,93,158,143},total.done>total.passed?Red:Green);
        Text(dc,normal,std::to_wstring(total.done)+L" / "+std::to_wstring(autonomous::TotalChecks)+L" checks",{160,96,w-40,119},Fg,DT_RIGHT);
        Text(dc,normal,L"Passed: "+std::to_wstring(total.passed)+L"    Failed: "+std::to_wstring(total.done-total.passed),{160,122,w-40,145},Fg,DT_RIGHT);
        Bar(dc,40,151,w-80,10,total.done,autonomous::TotalChecks,total.done>total.passed?Red:Green);
        const int rowHeight=19;
        for(unsigned i=0;i<autonomous::GroupCount;++i){
            const auto v=Read(i);const unsigned max=autonomous::GroupTotal(i);
            const int y=190+int(i)*rowHeight;
            const auto failed=v.done-v.passed;
            const wchar_t* state=failed?L"FAIL":v.done==max?L"PASS":v.done?L"RUN":L"WAIT";
            const COLORREF color=failed?Red:v.done==max?Green:v.done?Blue:Muted;
            Fill(dc,{24,y,w-24,y+rowHeight-3},Panel);
            Text(dc,normal,autonomous::GroupLabel(i),{36,y,w/2,y+rowHeight-3},Fg);
            Bar(dc,w/2,y+5,w/5-12,7,v.done,max,color);
            Text(dc,normal,std::to_wstring(v.done)+L"/"+std::to_wstring(max),{7*w/10-6,y,w-105,y+rowHeight-3},Fg,DT_RIGHT);
            Text(dc,normal,state,{w-98,y,w-36,y+rowHeight-3},color,DT_RIGHT);
        }
        Text(dc,normal,status,{24,468,w-24,494},completed?(exitCode?Red:Green):Muted);
        const auto ms=running?GetTickCount64()-began:elapsed;
        Text(dc,normal,L"Elapsed: "+std::to_wstring(ms)+L" ms (not physical input latency)",{24,494,w-24,518},Muted);
        Text(dc,normal,L"Baseline PASS is not accuracy: adversarial findings are listed in the report.",{24,518,w-24,542},Muted);
    }
    void Paint(){
        if(!firstPaint){firstPaint=true;Trace(L"FIRST PAINT");}
        PAINTSTRUCT ps{};HDC dc=BeginPaint(h,&ps);RECT r{};GetClientRect(h,&r);
        HDC mem=CreateCompatibleDC(dc);HBITMAP bitmap=mem?CreateCompatibleBitmap(dc,(std::max)(1L,r.right),(std::max)(1L,r.bottom)):nullptr;
        if(mem&&bitmap){auto old=SelectObject(mem,bitmap);Draw(mem,r);BitBlt(dc,0,0,r.right,r.bottom,mem,0,0,SRCCOPY);SelectObject(mem,old);}
        else Draw(dc,r);
        if(bitmap)DeleteObject(bitmap);if(mem)DeleteDC(mem);EndPaint(h,&ps);
    }
    static LRESULT CALLBACK Proc(HWND h,UINT m,WPARAM w,LPARAM l){
        if(m==WM_NCCREATE){auto c=reinterpret_cast<CREATESTRUCTW*>(l);SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(c->lpCreateParams));}
        auto a=reinterpret_cast<Window*>(GetWindowLongPtrW(h,GWLP_USERDATA));if(!a)return DefWindowProcW(h,m,w,l);
        switch(m){
        case WM_CREATE:
            a->h=h;
            a->Trace(L"WM_CREATE");
            a->normal=CreateFontW(-15,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,DEFAULT_PITCH,L"Segoe UI");
            a->heading=CreateFontW(-25,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,DEFAULT_PITCH,L"Segoe UI");
            a->large=CreateFontW(-38,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,DEFAULT_PITCH,L"Segoe UI");
            a->run=a->Add(L"BUTTON",L"Run again",BS_PUSHBUTTON|WS_TABSTOP,RunId);
            a->open=a->Add(L"BUTTON",L"Open report",BS_PUSHBUTTON|WS_TABSTOP,OpenId);
            a->close=a->Add(L"BUTTON",L"Close",BS_PUSHBUTTON|WS_TABSTOP,CloseId);
            a->path=a->Add(L"EDIT",L"",WS_BORDER|ES_READONLY|ES_AUTOHSCROLL|WS_TABSTOP,PathId);
            if(!a->run||!a->open||!a->close||!a->path||!a->normal||!a->large||!a->heading){
                a->Trace(L"CONTROL CREATION FAILED",L"run="+std::to_wstring(!!a->run)+L" open="+std::to_wstring(!!a->open)+L" close="+std::to_wstring(!!a->close)+L" path="+std::to_wstring(!!a->path)+L" fonts="+std::to_wstring(!!a->normal)+L"/"+std::to_wstring(!!a->large)+L"/"+std::to_wstring(!!a->heading));return -1;}
            a->Trace(L"CONTROLS READY");
            EnableWindow(a->open,FALSE);a->Layout();
            if(!SetTimer(h,Tick,50,nullptr)){a->Trace(L"TIMER FAILED",std::to_wstring(GetLastError()));return -1;}
            a->Trace(L"TIMER READY");return 0;
        case WM_SIZE:if(a->path)a->Layout();return 0;
        case WM_GETMINMAXINFO:{
            auto p=reinterpret_cast<MINMAXINFO*>(l);p->ptMinTrackSize.x=760;p->ptMinTrackSize.y=680;return 0;}
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:a->Paint();return 0;
        case WM_TIMER:
            if(w==Tick){
                if(!a->firstTick){a->firstTick=true;a->Trace(L"FIRST TIMER");}
                if(!a->started)a->Start();
                if(a->running&&a->done.load(std::memory_order_acquire))a->Finish();
                else if(a->running)InvalidateRect(h,nullptr,FALSE);
            }return 0;
        case WM_COMMAND:
            if(LOWORD(w)==RunId)a->Start();
            if(LOWORD(w)==OpenId)a->Open();
            if(LOWORD(w)==CloseId)SendMessageW(h,WM_CLOSE,0,0);
            return 0;
        case WM_CLOSE:
            if(a->running){a->closeRequested=true;a->status=L"Finishing the current report before closing...";InvalidateRect(h,nullptr,FALSE);}
            else DestroyWindow(h);return 0;
        case WM_DESTROY:KillTimer(h,Tick);a->Trace(L"WINDOW DESTROY",std::to_wstring(a->exitCode));PostQuitMessage(a->exitCode);return 0;
        }
        return DefWindowProcW(h,m,w,l);
    }
};
inline int Run(HINSTANCE instance,int show,bool smoke){
    Window w;w.smoke=smoke;for(auto& c:w.counts)c.store(0);
    w.startup.Open(research_log::ModuleDirectory(),false,L"hid-dashboard-startup-");
    w.Trace(L"DASHBOARD ENTRY",L"requested show="+std::to_wstring(show)+L" smoke="+std::to_wstring(smoke));
    WNDCLASSW c{};c.hInstance=instance;c.lpfnWndProc=Window::Proc;c.lpszClassName=L"HidAutonomousDashboard";c.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassW(&c)){w.Trace(L"REGISTER CLASS FAILED",std::to_wstring(GetLastError()));return 2;}
    w.Trace(L"CLASS READY");
    HWND h=CreateWindowW(c.lpszClassName,L"XInput-HID | Autonomous Test Center 0.4.5",
        WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,920,710,nullptr,nullptr,instance,&w);
    if(!h){w.Trace(L"CREATE WINDOW FAILED",std::to_wstring(GetLastError()));return 2;}
    w.Trace(L"WINDOW CREATED");
    // An explicitly requested interactive dashboard must not inherit SW_HIDE.
    // The first ShowWindow can honor STARTUPINFO instead of our argument.
    ShowWindow(h,smoke?SW_SHOWNOACTIVATE:SW_SHOWNORMAL);
    if(!IsWindowVisible(h)||IsIconic(h))ShowWindow(h,SW_SHOWNORMAL);
    if(!IsWindowVisible(h))SetWindowPos(h,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_SHOWWINDOW);
    w.visibleAtStart=IsWindowVisible(h)!=FALSE&&!IsIconic(h);
    RECT rect{};GetWindowRect(h,&rect);
    w.Trace(L"VISIBILITY",L"visible="+std::to_wstring(w.visibleAtStart)+L" rect="+std::to_wstring(rect.left)+L","+std::to_wstring(rect.top)+L","+std::to_wstring(rect.right)+L","+std::to_wstring(rect.bottom));
    UpdateWindow(h);
    MSG msg{};int n;while((n=GetMessageW(&msg,nullptr,0,0))>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    w.Trace(L"MESSAGE LOOP EXIT",n<0?L"GetMessage failed":std::to_wstring(msg.wParam));
    return n<0?2:int(msg.wParam);
}
}

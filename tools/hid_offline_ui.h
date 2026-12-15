#pragma once
#include "hid_replay.h"
#include <windows.h>
#include <commdlg.h>
#include <fstream>
namespace offline {
inline std::wstring Wide(const std::string& text){
    std::wstring out;out.reserve(text.size());for(unsigned char c:text)out.push_back(wchar_t(c));return out;
}
struct Window {
    HWND h{},combo{},report{};
    bool smoke=false;int exitCode=0;
    void Show(const std::string& text){
        std::string crlf;for(char c:text){if(c=='\n')crlf+='\r';crlf+=c;}
        SetWindowTextW(report,Wide(crlf).c_str());
    }
    void Simulate(){int i=int(SendMessageW(combo,CB_GETCURSEL,0,0));if(i>=0&&i<int(replay::Names().size()))Show(replay::SimulationReport(unsigned(i)));}
    void Open(){
        std::vector<wchar_t> path(32768);
        OPENFILENAMEW of{};of.lStructSize=sizeof(of);of.hwndOwner=h;of.lpstrFile=path.data();of.nMaxFile=DWORD(path.size());
        of.lpstrFilter=L"Session logs (*.log)\0*.log\0All files\0*.*\0";of.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
        if(!GetOpenFileNameW(&of))return;
        std::ifstream in(path.data(),std::ios::binary);
        if(!in){Show("Cannot open selected log.");return;}Show(replay::Report(replay::Parse(in)));
    }
    void Layout(){RECT r{};GetClientRect(h,&r);MoveWindow(combo,12,12,260,200,TRUE);
        MoveWindow(GetDlgItem(h,2),284,12,120,28,TRUE);MoveWindow(GetDlgItem(h,3),416,12,140,28,TRUE);
        MoveWindow(report,12,52,(std::max)(1L,r.right-24),(std::max)(1L,r.bottom-64),TRUE);}
    HWND Add(const wchar_t* cls,const wchar_t* label,DWORD style,int id){
        auto w=CreateWindowW(cls,label,WS_CHILD|WS_VISIBLE|style,0,0,1,1,h,
            reinterpret_cast<HMENU>(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);
        if(w)SendMessageW(w,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);return w;
    }
    static LRESULT CALLBACK Proc(HWND h,UINT m,WPARAM w,LPARAM l){
        if(m==WM_NCCREATE){auto c=reinterpret_cast<CREATESTRUCTW*>(l);SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(c->lpCreateParams));}
        auto a=reinterpret_cast<Window*>(GetWindowLongPtrW(h,GWLP_USERDATA));if(!a)return DefWindowProcW(h,m,w,l);
        switch(m){
        case WM_CREATE:
            a->h=h;a->combo=a->Add(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL,1);
            a->Add(L"BUTTON",L"Run scenario",BS_PUSHBUTTON,2);a->Add(L"BUTTON",L"Open log...",BS_PUSHBUTTON,3);
            a->report=a->Add(L"EDIT",L"",WS_BORDER|WS_VSCROLL|WS_HSCROLL|ES_MULTILINE|ES_READONLY|ES_AUTOHSCROLL,4);
            if(!a->combo||!a->report||!GetDlgItem(h,2)||!GetDlgItem(h,3))return -1;
            SendMessageW(a->report,EM_SETLIMITTEXT,1000000,0);
            for(auto name:replay::Names())SendMessageW(a->combo,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(Wide(name).c_str()));
            SendMessageW(a->combo,CB_SETCURSEL,0,0);a->Layout();a->Simulate();
            if(a->smoke&&!SetTimer(h,1,500,nullptr))return -1;return 0;
        case WM_SIZE:if(a->report)a->Layout();return 0;
        case WM_COMMAND:if(LOWORD(w)==2)a->Simulate();if(LOWORD(w)==3)a->Open();return 0;
        case WM_TIMER:if(a->smoke&&w==1){
            for(unsigned i=0;i<replay::Names().size();++i){SendMessageW(a->combo,CB_SETCURSEL,i,0);a->Simulate();}
            a->exitCode=GetWindowTextLengthW(a->report)>0?0:1;DestroyWindow(h);}return 0;
        case WM_DESTROY:KillTimer(h,1);PostQuitMessage(a->exitCode);return 0;
        }return DefWindowProcW(h,m,w,l);
    }
};
inline int Run(HINSTANCE instance,int show,bool smoke){
    Window w;w.smoke=smoke;WNDCLASSW c{};c.hInstance=instance;c.lpfnWndProc=Window::Proc;c.lpszClassName=L"HidOfflineResearch";
    c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hbrBackground=GetSysColorBrush(COLOR_BTNFACE);
    if(!RegisterClassW(&c))return 1;
    HWND h=CreateWindowW(c.lpszClassName,L"Research 0.4.2 | OFFLINE simulation and log replay",
        WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,920,650,nullptr,nullptr,instance,&w);
    if(!h)return 1;ShowWindow(h,smoke?SW_SHOWNOACTIVATE:show);MSG msg{};int n;
    while((n=GetMessageW(&msg,nullptr,0,0))>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    return n<0?1:int(msg.wParam);
}
}

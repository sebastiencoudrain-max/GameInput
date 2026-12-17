#pragma once
#include "center_theme.h"
#include "config_report.h"
#include <commdlg.h>

namespace config_editor {
struct Dialog {
    center_theme::Palette palette;
    std::wstring path;
    HWND multi{},hotplug{},interval{},logging{},level{},size{},archives{},console{},report{};

    HWND Add(HWND parent,const wchar_t* cls,const wchar_t* title,DWORD style,
             int x,int y,int w,int h,int id=0) {
        HWND child=CreateWindowExW(0,cls,title,WS_CHILD|WS_VISIBLE|center_theme::ButtonStyle(cls,style),x,y,w,h,parent,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        palette.Apply(child);
        return child;
    }
    void Check(HWND h,bool v){SendMessageW(h,BM_SETCHECK,v?BST_CHECKED:BST_UNCHECKED,0);}
    bool Checked(HWND h){return SendMessageW(h,BM_GETCHECK,0,0)==BST_CHECKED;}
    void Fill(const configuration::Settings& s){
        Check(multi,s.multi);Check(hotplug,s.hotplug);Check(logging,s.logging);Check(console,s.console);
        SetWindowTextW(interval,std::to_wstring(s.interval).c_str());
        SetWindowTextW(size,std::to_wstring(s.maxFileSizeMB).c_str());
        SetWindowTextW(archives,std::to_wstring(s.maxFiles).c_str());
        SendMessageW(level,CB_SETCURSEL,static_cast<int>(s.level),0);
    }
    bool Read(configuration::Settings& s){
        auto number=[](HWND h,unsigned lo,unsigned hi,unsigned& out){
            wchar_t v[32]{};
            if(GetWindowTextLengthW(h)>=32)return false;
            GetWindowTextW(h,v,32);
            out=configuration::Bounded(v,hi+1,lo,hi);
            return out<=hi;
        };
        s.multi=Checked(multi);s.hotplug=Checked(hotplug);s.logging=Checked(logging);s.console=Checked(console);
        auto index=SendMessageW(level,CB_GETCURSEL,0,0);
        if(index<0 || index>5)return false;
        s.level=static_cast<configuration::LogLevel>(index);
        return number(interval,25,5000,s.interval)&&number(size,1,100,s.maxFileSizeMB)&&number(archives,0,9,s.maxFiles);
    }
    static LRESULT CALLBACK Proc(HWND h,UINT m,WPARAM w,LPARAM l){
        if(m==WM_NCCREATE){
            auto* create=reinterpret_cast<CREATESTRUCTW*>(l);
            SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(create->lpCreateParams));
        }
        auto* d=reinterpret_cast<Dialog*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(!d)return DefWindowProcW(h,m,w,l);
        switch(m){
        case WM_CREATE:
            if(!d->palette.Ready())return -1;

            d->Add(h,L"STATIC",L"GAME CONFIGURATION  |  Local DLL / INI",SS_LEFT,20,16,540,24);
            d->Add(h,L"EDIT",d->path.c_str(),ES_READONLY|ES_AUTOHSCROLL|WS_BORDER,20,45,540,24);
            d->multi=d->Add(h,L"BUTTON",L"Enable four controllers",BS_AUTOCHECKBOX|WS_TABSTOP,20,82,250,25);
            d->hotplug=d->Add(h,L"BUTTON",L"Autonomous hotplug (requires multi)",BS_AUTOCHECKBOX|WS_TABSTOP,20,112,330,25);
            d->Add(h,L"STATIC",L"Hotplug interval (25-5000 ms)",SS_LEFT,20,148,280,24);
            d->interval=d->Add(h,L"EDIT",L"",WS_BORDER|ES_NUMBER|WS_TABSTOP,340,145,100,24);
            d->logging=d->Add(h,L"BUTTON",L"Enable logging",BS_AUTOCHECKBOX|WS_TABSTOP,20,185,240,25);
            d->console=d->Add(h,L"BUTTON",L"Console output",BS_AUTOCHECKBOX|WS_TABSTOP,20,215,240,25);
            d->Add(h,L"STATIC",L"Log severity",SS_LEFT,20,251,280,24);
            d->level=d->Add(h,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,340,248,180,200);
            for(int i=0;i<6;++i)SendMessageW(d->level,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(LevelName(static_cast<configuration::LogLevel>(i))));
            d->Add(h,L"STATIC",L"Maximum file size (1-100 MiB)",SS_LEFT,20,286,280,24);
            d->size=d->Add(h,L"EDIT",L"",WS_BORDER|ES_NUMBER|WS_TABSTOP,340,283,100,24);
            d->Add(h,L"STATIC",L"Archived files (0-9)",SS_LEFT,20,321,280,24);
            d->archives=d->Add(h,L"EDIT",L"",WS_BORDER|ES_NUMBER|WS_TABSTOP,340,318,100,24);
            d->Add(h,L"STATIC",L"Environment variables override this file. Restart the game to apply changes.",SS_LEFT,20,360,540,40);
            d->Add(h,L"STATIC",L"Resolved settings preview (saved file + current environment)",SS_LEFT,20,404,540,24);
            d->report=d->Add(h,L"EDIT",Report(d->path).c_str(),WS_BORDER|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_VSCROLL,20,430,540,160);
            d->Add(h,L"BUTTON",L"Defaults",BS_PUSHBUTTON|WS_TABSTOP,20,605,110,30,101);
            d->Add(h,L"BUTTON",L"Reload",BS_PUSHBUTTON|WS_TABSTOP,140,605,110,30,102);
            d->Add(h,L"BUTTON",L"Cancel",BS_PUSHBUTTON|WS_TABSTOP,330,605,110,30,IDCANCEL);
            d->Add(h,L"BUTTON",L"Save INI",BS_DEFPUSHBUTTON|WS_TABSTOP,450,605,110,30,IDOK);
            if(!d->multi||!d->hotplug||!d->interval||!d->logging||!d->level||!d->size||!d->archives||!d->console||!d->report)return -1;
            d->Fill(configuration::Load(d->path.c_str(),false));
            return 0;
        case WM_ERASEBKGND:
            d->palette.Erase(h,reinterpret_cast<HDC>(w));return 1;
        case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:case WM_CTLCOLORBTN:
            return d->palette.Color(m,reinterpret_cast<HDC>(w),reinterpret_cast<HWND>(l));
        case WM_DRAWITEM:
            if(center_theme::DrawButton(reinterpret_cast<DRAWITEMSTRUCT*>(l),d->palette.font,LOWORD(w)==104))return TRUE;
            break;
        case WM_COMMAND:
            switch(LOWORD(w)){
            case 101:d->Fill(configuration::Settings{});return 0;
            case 102:d->Fill(configuration::Load(d->path.c_str(),false));SetWindowTextW(d->report,Report(d->path).c_str());return 0;
            case IDCANCEL:DestroyWindow(h);return 0;
            case IDOK:{
                configuration::Settings s;
                if(!d->Read(s)){MessageBoxW(h,L"Check the numeric ranges and severity.",L"Invalid settings",MB_OK|MB_ICONWARNING);return 0;}
                if(!Save(d->path,s)){MessageBoxW(h,L"Unable to save. Check the directory permissions.",L"Save failed",MB_OK|MB_ICONERROR);return 0;}
                DestroyWindow(h);return 0;
            }}
            break;
        case WM_CLOSE:DestroyWindow(h);return 0;
        }
        return DefWindowProcW(h,m,w,l);
    }
};
inline bool Show(HWND owner,const std::wstring& path,bool smoke=false){
    Dialog d;d.path=path;
    WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=Dialog::Proc;
    cls.lpszClassName=L"GameInputLocalConfiguration";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    cls.hbrBackground=nullptr;
    if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
    HWND h=CreateWindowExW(WS_EX_DLGMODALFRAME,cls.lpszClassName,L"GameInput Test Center - Configuration",
        WS_CAPTION|WS_SYSMENU, CW_USEDEFAULT,CW_USEDEFAULT,610,690,owner,nullptr,cls.hInstance,&d);
    if(!h)return false;
    if(smoke){DestroyWindow(h);return true;}
    EnableWindow(owner,FALSE);ShowWindow(h,SW_SHOW);
    MSG msg{};int result=1;
    while(IsWindow(h)&&(result=GetMessageW(&msg,nullptr,0,0))>0){
        if(!IsDialogMessageW(h,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    if(IsWindow(h))DestroyWindow(h);
    EnableWindow(owner,TRUE);SetActiveWindow(owner);
    if(result==0)PostQuitMessage(static_cast<int>(msg.wParam));
    return result>=0;
}
}

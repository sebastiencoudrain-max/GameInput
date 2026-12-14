#pragma once
#include "center_theme.h"
#include "log_view.h"
#include <richedit.h>
namespace log_view {
struct Dialog {
    center_theme::Palette palette;
    std::wstring directory;
    bool rich=false;
    HWND archive{},level{},search{},body{},status{};
    HWND Add(HWND h,const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int height,int id=0){
        auto child=CreateWindowExW(0,cls,text,WS_CHILD|WS_VISIBLE|center_theme::ButtonStyle(cls,style),x,y,w,height,h,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        palette.Apply(child);
        return child;
    }
    static COLORREF ToneColor(Tone tone){
        switch(tone){
        case Tone::Error:return center_theme::Red;
        case Tone::Warning:return center_theme::Amber;
        case Tone::Info:return center_theme::Green;
        case Tone::Detail:return center_theme::Blue;
        default:return center_theme::Foreground;
        }
    }
    void Display(const std::wstring& text){
        if(!rich){SetWindowTextW(body,text.c_str());return;}
        const auto styled=Style(text);
        SendMessageW(body,WM_SETREDRAW,FALSE,0);
        SetWindowTextW(body,styled.text.c_str());
        auto format=[&](long begin,long end,COLORREF color){
            CHARRANGE range{begin,end};
            SendMessageW(body,EM_EXSETSEL,0,reinterpret_cast<LPARAM>(&range));
            CHARFORMAT2W cf{};cf.cbSize=sizeof(cf);cf.dwMask=CFM_COLOR;cf.crTextColor=color;
            SendMessageW(body,EM_SETCHARFORMAT,SCF_SELECTION,reinterpret_cast<LPARAM>(&cf));
        };
        format(0,-1,center_theme::Foreground);
        for(const auto& run:styled.runs)format(run.begin,run.end,ToneColor(run.tone));
        CHARRANGE start{0,0};
        SendMessageW(body,EM_EXSETSEL,0,reinterpret_cast<LPARAM>(&start));
        SendMessageW(body,EM_SCROLLCARET,0,0);
        SendMessageW(body,WM_SETREDRAW,TRUE,0);
        InvalidateRect(body,nullptr,TRUE);
    }
    void Refresh(){
        const auto a=SendMessageW(archive,CB_GETCURSEL,0,0);
        const auto l=SendMessageW(level,CB_GETCURSEL,0,0);
        if(a<0||a>9||l<0||l>7)return;
        const wchar_t* levels[]={L"",L"error",L"warning",L"info",L"debug",L"trace",L"notice",L"fatal"};
        wchar_t query[256]{};
        GetWindowTextW(search,query,256);
        auto snapshot=Read(Path(directory,static_cast<unsigned>(a)));
        if(snapshot.status!=Status::Ok){
            SetWindowTextW(body,L"");
            SetWindowTextW(status,snapshot.status==Status::Missing?L"No log file at this location.":L"Log temporarily unavailable. Try Refresh.");
            return;
        }
        auto text=Filter(snapshot.text,levels[l],query);
        Display(text);
        SetWindowTextW(status,snapshot.truncated?L"Showing filtered tail (last 256 KiB).":L"Showing filtered file snapshot.");
    }
    static LRESULT CALLBACK Proc(HWND h,UINT m,WPARAM w,LPARAM l){
        if(m==WM_NCCREATE){
            auto* cs=reinterpret_cast<CREATESTRUCTW*>(l);
            SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        }
        auto* d=reinterpret_cast<Dialog*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(!d)return DefWindowProcW(h,m,w,l);
        switch(m){
        case WM_CREATE:{
            if(!d->palette.Ready())return -1;
            d->Add(h,L"EDIT",d->directory.c_str(),ES_READONLY|ES_AUTOHSCROLL|WS_BORDER,12,12,830,24);
            d->archive=d->Add(h,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,12,48,180,250,101);
            d->level=d->Add(h,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,202,48,130,220,102);
            d->search=d->Add(h,L"EDIT",L"",WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP,342,48,280,24,103);
            SendMessageW(d->search,EM_SETLIMITTEXT,255,0);
            d->Add(h,L"BUTTON",L"Refresh / Search",BS_PUSHBUTTON|WS_TABSTOP,632,48,145,26,104);
            constexpr DWORD bodyStyle=WS_BORDER|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_VSCROLL|ES_AUTOHSCROLL|WS_HSCROLL;
            if(d->rich)d->body=d->Add(h,L"RICHEDIT50W",L"",bodyStyle,12,84,830,390);
            if(!d->body){d->rich=false;d->body=d->Add(h,L"EDIT",L"",bodyStyle,12,84,830,390);}
            if(d->rich){
                SendMessageW(d->body,EM_SETBKGNDCOLOR,0,center_theme::Surface);
                SendMessageW(d->body,EM_EXLIMITTEXT,0,TailLimit*2);
            }
            d->status=d->Add(h,L"STATIC",L"",SS_LEFT,12,484,710,24);
            d->Add(h,L"BUTTON",L"Close",BS_PUSHBUTTON|WS_TABSTOP,732,480,110,30,IDCANCEL);
            if(!d->archive||!d->level||!d->search||!d->body||!d->status)return -1;
            if(!d->rich)SendMessageW(d->body,EM_SETLIMITTEXT,TailLimit*2,0);
            for(unsigned i=0;i<10;++i){
                auto label=i?L"Archive ."+std::to_wstring(i):std::wstring(L"Current log");
                SendMessageW(d->archive,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));
            }
            for(const auto* name:{L"All levels",L"Error + fatal",L"Warning",L"Info",L"Debug",L"Trace",L"Notice",L"Fatal"})
                SendMessageW(d->level,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(name));
            SendMessageW(d->archive,CB_SETCURSEL,0,0);SendMessageW(d->level,CB_SETCURSEL,0,0);
            d->Refresh();return 0;
        }
        case WM_ERASEBKGND:
            d->palette.Erase(h,reinterpret_cast<HDC>(w));return 1;
        case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:case WM_CTLCOLORBTN:
            return d->palette.Color(m,reinterpret_cast<HDC>(w),reinterpret_cast<HWND>(l));
        case WM_DRAWITEM:
            if(center_theme::DrawButton(reinterpret_cast<DRAWITEMSTRUCT*>(l),d->palette.font,LOWORD(w)==104))return TRUE;
            break;
        case WM_COMMAND:
            if(LOWORD(w)==IDCANCEL){DestroyWindow(h);return 0;}
            if(LOWORD(w)==104||((LOWORD(w)==101||LOWORD(w)==102)&&HIWORD(w)==CBN_SELCHANGE)){d->Refresh();return 0;}
            break;
        case WM_CLOSE:DestroyWindow(h);return 0;
        }
        return DefWindowProcW(h,m,w,l);
    }
};
inline bool Show(HWND owner,const std::wstring& directory,bool smoke=false){
    // System Rich Edit is optional. Wine or older environments can use the plain editor.
    struct Module{HMODULE handle;~Module(){if(handle)FreeLibrary(handle);}} richModule{
        LoadLibraryExW(L"msftedit.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)};
    Dialog d;d.directory=directory;d.rich=richModule.handle!=nullptr;
    WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=Dialog::Proc;
    cls.lpszClassName=L"GameInputLocalLogs";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    cls.hbrBackground=nullptr;
    if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
    HWND h=CreateWindowExW(WS_EX_DLGMODALFRAME,cls.lpszClassName,L"GameInput Test Center - Logs",
        WS_CAPTION|WS_SYSMENU,CW_USEDEFAULT,CW_USEDEFAULT,880,560,owner,nullptr,cls.hInstance,&d);
    if(!h)return false;
    if(smoke){
        d.Display(L"[tid=1] 00:00 [ERROR] test\r\n[tid=1] 00:01 [INFO] test\r\n");
        bool ok=true;
        if(d.rich){
            CHARRANGE range{0,1};
            SendMessageW(d.body,EM_EXSETSEL,0,reinterpret_cast<LPARAM>(&range));
            CHARFORMAT2W cf{};cf.cbSize=sizeof(cf);
            SendMessageW(d.body,EM_GETCHARFORMAT,SCF_SELECTION,reinterpret_cast<LPARAM>(&cf));
            ok=(cf.dwMask&CFM_COLOR)&&cf.crTextColor==center_theme::Red;
        }
        DestroyWindow(h);return ok;
    }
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

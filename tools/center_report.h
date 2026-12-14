#pragma once
#include "center_theme.h"
#include <string>
namespace center_report {
struct Dialog {
    center_theme::Palette palette;
    const std::wstring& report;
    const wchar_t* summary;
    COLORREF color;
    bool save=false;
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
            auto add=[&](const wchar_t* cls,const wchar_t* caption,DWORD style,int x,int y,int width,int height,int id){
                auto child=CreateWindowW(cls,caption,WS_CHILD|WS_VISIBLE|center_theme::ButtonStyle(cls,style),
                    x,y,width,height,h,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
                d->palette.Apply(child);return child;
            };
            auto title=add(L"STATIC",d->summary,SS_LEFT,16,16,820,26,101);
            auto edit=add(L"EDIT",d->report.c_str(),ES_MULTILINE|ES_READONLY|WS_VSCROLL|WS_BORDER|ES_AUTOVSCROLL,
                12,52,830,416,102);
            auto save=add(L"BUTTON",L"Export report",BS_PUSHBUTTON|WS_TABSTOP,582,480,140,30,IDOK);
            auto cancel=add(L"BUTTON",L"Close",BS_PUSHBUTTON|WS_TABSTOP,732,480,110,30,IDCANCEL);
            return title&&edit&&save&&cancel?0:-1;
        }
        case WM_ERASEBKGND:d->palette.Erase(h,reinterpret_cast<HDC>(w));return 1;
        case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:{
            auto dc=reinterpret_cast<HDC>(w);auto child=reinterpret_cast<HWND>(l);
            auto brush=d->palette.Color(m,dc,child);
            if(GetDlgCtrlID(child)==101)SetTextColor(dc,d->color);
            return brush;
        }
        case WM_DRAWITEM:
            if(center_theme::DrawButton(reinterpret_cast<DRAWITEMSTRUCT*>(l),d->palette.font,LOWORD(w)==IDOK))return TRUE;
            break;
        case WM_COMMAND:
            if(LOWORD(w)==IDOK||LOWORD(w)==IDCANCEL){
                d->save=LOWORD(w)==IDOK;DestroyWindow(h);return 0;
            }break;
        case WM_CLOSE:DestroyWindow(h);return 0;
        }
        return DefWindowProcW(h,m,w,l);
    }
};
inline bool Show(HWND owner,const std::wstring& report,const wchar_t* summary,COLORREF color,bool smoke=false){
    Dialog d{{},report,summary,color};
    WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=Dialog::Proc;
    cls.lpszClassName=L"GameInputDiagnosticReport";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
    HWND h=CreateWindowExW(WS_EX_DLGMODALFRAME,cls.lpszClassName,L"GameInput Test Center - Compatibility",
        WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,880,560,owner,nullptr,cls.hInstance,&d);
    if(!h)return false;
    if(smoke){SendMessageW(h,WM_COMMAND,MAKEWPARAM(IDOK,BN_CLICKED),0);return d.save&&!IsWindow(h);}
    EnableWindow(owner,FALSE);ShowWindow(h,SW_SHOW);
    MSG msg{};int result=1;
    while(IsWindow(h)&&(result=GetMessageW(&msg,nullptr,0,0))>0){
        if(!IsDialogMessageW(h,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    if(IsWindow(h))DestroyWindow(h);
    EnableWindow(owner,TRUE);SetActiveWindow(owner);
    if(result==0)PostQuitMessage(static_cast<int>(msg.wParam));
    return result>0&&d.save;
}
}

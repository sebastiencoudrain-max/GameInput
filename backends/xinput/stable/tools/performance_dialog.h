#pragma once
#include "center_theme.h"
#include "performance_view.h"
namespace performance_view {
struct Dashboard {
    center_theme::Palette palette;
    const std::vector<Result>& results;
    const std::wstring& report;
    HWND source{},kind{};
    HWND Add(HWND h,const wchar_t* cls,const wchar_t* title,DWORD style,int x,int y,int w,int height,int id){
        auto child=CreateWindowW(cls,title,WS_CHILD|WS_VISIBLE|center_theme::ButtonStyle(cls,style),
            x,y,w,height,h,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        palette.Apply(child);return child;
    }
    void Paint(HWND h){
        PAINTSTRUCT ps{};HDC dc=BeginPaint(h,&ps);
        auto old=SelectObject(dc,palette.font);
        RECT panel{12,48,842,225};FillRect(dc,&panel,palette.surface);
        SetBkMode(dc,TRANSPARENT);
        auto text=[&](int x,int y,const wchar_t* s,COLORREF color){
            SetTextColor(dc,color);TextOutW(dc,x,y,s,static_cast<int>(wcslen(s)));
        };
        auto index=SendMessageW(source,CB_GETCURSEL,0,0);
        const bool success=SendMessageW(kind,CB_GETCURSEL,0,0)==0;
        if(index<0||static_cast<size_t>(index)>=results.size())
            text(28,66,L"No source selected.",center_theme::Muted);
        else {
            const auto& r=results[static_cast<size_t>(index)];
            auto chart=Percentiles(r,success);
            if(!chart.available)text(28,66,L"No samples in this category.",center_theme::Amber);
            else{
                wchar_t title[128]{};
                swprintf_s(title,L"API time (microseconds) | scale: %.3f us (selected source P99)",chart.scale);
                text(28,60,title,center_theme::Foreground);
                const wchar_t* names[]={L"P50",L"P95",L"P99"};
                const COLORREF colors[]={center_theme::Green,center_theme::Blue,center_theme::Amber};
                for(int i=0;i<3;++i){
                    const int y=93+i*38;
                    text(28,y,names[i],center_theme::Foreground);
                    RECT track{90,y,650,y+22};
                    FillRect(dc,&track,palette.background);
                    RECT bar=track;bar.right=bar.left+BarWidth(chart.values[i],chart.scale,560);
                    HBRUSH brush=CreateSolidBrush(colors[i]);FillRect(dc,&bar,brush);DeleteObject(brush);
                    wchar_t value[64]{};swprintf_s(value,L"%.3f us",chart.values[i]);
                    text(665,y,value,colors[i]);
                }
            }
        }
        SelectObject(dc,old);EndPaint(h,&ps);
    }
    static LRESULT CALLBACK Proc(HWND h,UINT m,WPARAM w,LPARAM l){
        if(m==WM_NCCREATE){
            auto* cs=reinterpret_cast<CREATESTRUCTW*>(l);
            SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        }
        auto* d=reinterpret_cast<Dashboard*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(!d)return DefWindowProcW(h,m,w,l);
        switch(m){
        case WM_CREATE:{
            if(!d->palette.Ready())return -1;
            d->source=d->Add(h,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,12,12,430,240,101);
            d->kind=d->Add(h,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,454,12,220,150,102);
            auto edit=d->Add(h,L"EDIT",d->report.c_str(),WS_BORDER|WS_VSCROLL|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL,12,238,830,230,103);
            auto close=d->Add(h,L"BUTTON",L"Close",BS_PUSHBUTTON|WS_TABSTOP,732,480,110,30,IDCANCEL);
            if(!d->source||!d->kind||!edit||!close)return -1;
            for(const auto& r:d->results)SendMessageW(d->source,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(r.name.c_str()));
            SendMessageW(d->kind,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Successful calls"));
            SendMessageW(d->kind,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Unsuccessful calls"));
            SendMessageW(d->source,CB_SETCURSEL,0,0);SendMessageW(d->kind,CB_SETCURSEL,0,0);
            return 0;
        }
        case WM_ERASEBKGND:d->palette.Erase(h,reinterpret_cast<HDC>(w));return 1;
        case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:
            return d->palette.Color(m,reinterpret_cast<HDC>(w),reinterpret_cast<HWND>(l));
        case WM_DRAWITEM:if(center_theme::DrawButton(reinterpret_cast<DRAWITEMSTRUCT*>(l),d->palette.font))return TRUE;break;
        case WM_PAINT:d->Paint(h);return 0;
        case WM_COMMAND:
            if(LOWORD(w)==IDCANCEL){DestroyWindow(h);return 0;}
            if((LOWORD(w)==101||LOWORD(w)==102)&&HIWORD(w)==CBN_SELCHANGE){
                RECT r{12,48,842,225};InvalidateRect(h,&r,FALSE);return 0;
            }break;
        case WM_CLOSE:DestroyWindow(h);return 0;
        }
        return DefWindowProcW(h,m,w,l);
    }
};
inline bool Show(HWND owner,const std::vector<Result>& results,const std::wstring& report,bool smoke=false){
    Dashboard d{ {},results,report };
    WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=Dashboard::Proc;
    cls.lpszClassName=L"GameInputPerformanceCharts";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
    HWND h=CreateWindowExW(WS_EX_DLGMODALFRAME,cls.lpszClassName,L"GameInput Test Center - Performance",
        WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,880,560,owner,nullptr,cls.hInstance,&d);
    if(!h)return false;
    if(smoke){
        SendMessageW(d.kind,CB_SETCURSEL,1,0);
        SendMessageW(h,WM_COMMAND,MAKEWPARAM(102,CBN_SELCHANGE),reinterpret_cast<LPARAM>(d.kind));
        DestroyWindow(h);return true;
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

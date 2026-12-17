#pragma once
#include <windows.h>
#include <cwchar>
namespace center_theme {
constexpr COLORREF Background=RGB(16,24,36), Surface=RGB(27,39,53),
    Foreground=RGB(221,231,242), Muted=RGB(154,174,191), Green=RGB(87,218,132),
    Amber=RGB(251,187,86), Red=RGB(255,118,118), Blue=RGB(103,173,255);
struct Palette {
    HBRUSH background=CreateSolidBrush(Background);
    HBRUSH surface=CreateSolidBrush(Surface);
    HFONT font=CreateFontW(-16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    ~Palette(){if(background)DeleteObject(background);if(surface)DeleteObject(surface);if(font)DeleteObject(font);}
    Palette()=default;
    Palette(const Palette&)=delete;
    Palette& operator=(const Palette&)=delete;
    bool Ready()const{return background&&surface&&font;}
    LRESULT Color(UINT msg,HDC dc,HWND child)const {
        wchar_t cls[32]{};
        if(child)GetClassNameW(child,cls,32);
        const bool field=msg==WM_CTLCOLOREDIT||msg==WM_CTLCOLORLISTBOX||!_wcsicmp(cls,L"Edit");
        SetTextColor(dc,Foreground);SetBkColor(dc,field?Surface:Background);
        return reinterpret_cast<LRESULT>(field?surface:background);
    }
    void Erase(HWND h,HDC dc)const{
        RECT r{};GetClientRect(h,&r);FillRect(dc,&r,background);
    }
    void Apply(HWND child)const{
        if(child)SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
    }
};
inline DWORD ButtonStyle(const wchar_t* cls,DWORD style){
    if(!_wcsicmp(cls,L"BUTTON")&&(style&BS_TYPEMASK)==BS_PUSHBUTTON)
        return (style&~static_cast<DWORD>(BS_TYPEMASK))|BS_OWNERDRAW;
    return style;
}
inline bool DrawButton(const DRAWITEMSTRUCT* item,HFONT font,bool primary=false){
    if(!item||item->CtlType!=ODT_BUTTON)return false;
    const bool disabled=(item->itemState&ODS_DISABLED)!=0;
    const bool pressed=(item->itemState&ODS_SELECTED)!=0;
    const COLORREF color=disabled?RGB(35,42,50):primary?RGB(24,73,46):pressed?RGB(42,59,76):Surface;
    HBRUSH brush=CreateSolidBrush(color);
    FillRect(item->hDC,&item->rcItem,brush);DeleteObject(brush);
    SetBkMode(item->hDC,TRANSPARENT);
    SetTextColor(item->hDC,disabled?Muted:primary?Green:Foreground);
    auto old=SelectObject(item->hDC,font);
    wchar_t caption[128]{};GetWindowTextW(item->hwndItem,caption,128);
    RECT r=item->rcItem;
    DrawTextW(item->hDC,caption,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    SelectObject(item->hDC,old);
    if(item->itemState&ODS_FOCUS){InflateRect(&r,-3,-3);DrawFocusRect(item->hDC,&r);}
    return true;
}
}

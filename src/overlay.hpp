// Draws the radial menus over the game (Windows part).
//
// Two plain topmost windows, created the first time a menu opens, on a thread
// of their own. They never take the focus nor the mouse. The outside of the
// disc is cut out with a colour key, which needs no compositor. The drawing
// calls of the game are not touched: a game in exclusive full screen may hide
// the menus.
#pragma once
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cwchar>
#include <string>
#include <utility>
#include <vector>

namespace keyb {

struct OverlayMenu {
    bool open=false;int highlight=0;std::vector<std::wstring> labels;
    bool operator==(const OverlayMenu& o) const noexcept {return open==o.open&&highlight==o.highlight&&labels==o.labels;}
};

class Overlay {
    static constexpr COLORREF outside=RGB(1,2,3);
    struct Surface {HWND window=nullptr;HDC dc=nullptr;HBITMAP bitmap=nullptr;HGDIOBJ before=nullptr;std::uint32_t* pixels=nullptr;int size=0;OverlayMenu shown;POINT at{};};
    SRWLOCK lock_=SRWLOCK_INIT;std::array<OverlayMenu,2> wanted_;       // under the lock
    HANDLE changed_=nullptr;HINSTANCE self_;int percent_;
    std::array<Surface,2> surfaces_{};
    volatile LONG shown_=0,failed_=0;

    static std::uint32_t bgr(COLORREF c) noexcept {return (static_cast<std::uint32_t>(GetRValue(c))<<16)|(static_cast<std::uint32_t>(GetGValue(c))<<8)|GetBValue(c);}
    static std::uint32_t mix(std::uint32_t a,std::uint32_t b,double t) noexcept {
        t=std::clamp(t,0.0,1.0);std::uint32_t r=0;
        for(int s=0;s<24;s+=8){const double x=(a>>s)&0xffu,y=(b>>s)&0xffu;r|=static_cast<std::uint32_t>(x+(y-x)*t+0.5)<<s;}
        return r;
    }
    static bool resize(Surface& s,int size){
        if(s.size==size)return true;
        const HDC screen=GetDC(nullptr);const HDC dc=s.dc?s.dc:CreateCompatibleDC(screen);ReleaseDC(nullptr,screen);
        if(!dc)return false;
        s.dc=dc;BITMAPINFO info{};info.bmiHeader.biSize=sizeof info.bmiHeader;info.bmiHeader.biWidth=size;info.bmiHeader.biHeight=-size;
        info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
        void* pixels=nullptr;const HBITMAP b=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
        if(!b)return false;
        const HGDIOBJ old=SelectObject(dc,b);
        if(s.bitmap)DeleteObject(s.bitmap);else s.before=old;
        s.bitmap=b;s.pixels=static_cast<std::uint32_t*>(pixels);s.size=size;return true;
    }
    // Text box of an entry: length along the ray, width across it, and the
    // distance of its centre from the centre of the disc, with the room there.
    struct Box {double x,y,sine,cosine,along,across,ring,limit;};
    static HFONT font(int size) noexcept {
        return CreateFontW(-size,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH|FF_SWISS,L"Tahoma");
    }
    static bool measure(HDC dc,const std::wstring& t,const Box& b,int size,RECT& need){
        const double s=std::fabs(b.sine),c=std::fabs(b.cosine),line=size*1.25;
        const double room=std::min(s>0.01?(b.along-line*c)/s:1e6,c>0.01?(b.across-line*s)/c:1e6);
        const HFONT f=font(size);const HGDIOBJ old=SelectObject(dc,f);need=RECT{0,0,std::max(1L,static_cast<LONG>(room)),0};
        DrawTextW(dc,t.c_str(),-1,&need,DT_CENTER|DT_WORDBREAK|DT_CALCRECT|DT_NOPREFIX);SelectObject(dc,old);DeleteObject(f);
        const double fx=b.ring*s+need.right/2.0,fy=b.ring*c+need.bottom/2.0;      // farthest corner
        return need.right*s+need.bottom*c<=b.along&&need.right*c+need.bottom*s<=b.across&&fx*fx+fy*fy<=b.limit*b.limit;
    }
    static int fit(HDC dc,const std::wstring& t,const Box& b,int size,int least){
        RECT need{};while(size>least&&!measure(dc,t,b,size,need))--size;
        return size;
    }
    static void write(HDC dc,const std::wstring& t,const Box& b,int size){
        RECT need{};measure(dc,t,b,size,need);
        const LONG x=static_cast<LONG>(b.x)-need.right/2-1,y=static_cast<LONG>(b.y)-need.bottom/2;RECT r{x,y,x+need.right+2,y+need.bottom+1};
        const HFONT f=font(size);const HGDIOBJ old=SelectObject(dc,f);
        SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));DrawTextW(dc,t.c_str(),-1,&r,DT_CENTER|DT_WORDBREAK|DT_NOPREFIX);
        SelectObject(dc,old);DeleteObject(f);
    }
    static void draw(Surface& s,const OverlayMenu& m){
        const std::uint32_t back=bgr(RGB(30,34,44)),chosen=bgr(RGB(36,110,214)),line=bgr(RGB(120,130,150)),core=bgr(RGB(20,23,30)),rim=bgr(RGB(8,9,12)),none=bgr(outside);
        const double c=s.size/2.0,outer=c-1,inner=outer*0.38,turn=6.283185307179586;const int n=static_cast<int>(m.labels.size());const double step=turn/n;
        for(int y=0;y<s.size;++y)for(int x=0;x<s.size;++x){
            const double dx=x+0.5-c,dy=y+0.5-c,r=std::sqrt(dx*dx+dy*dy);std::uint32_t& p=s.pixels[y*s.size+x];
            if(r>outer){p=none;continue;}
            std::uint32_t v=core;
            if(r>inner-1){
                double a=std::atan2(dx,-dy)+step/2;if(a<0)a+=turn;
                const int k=static_cast<int>(a/step)%n;const double edge=n>1?std::min(a-k*step,(k+1)*step-a)*r:99;   // pixels to the nearest side
                v=mix(line,k+1==m.highlight?chosen:back,edge-0.5);
                v=mix(line,v,std::fabs(r-inner)-0.5);
                if(r<inner)v=mix(core,v,r-inner+1);
            }
            p=mix(v,rim,r-(outer-3));                        // dark rim: a clean edge without transparency
        }
        const double ring=inner+(outer-inner)*0.56,along=outer-inner-10,across=n>2?2*ring*std::sin(step/2)-8:outer;
        std::vector<Box> boxes;int common=std::max(10,s.size/19);const int least=std::max(9,s.size/42),floor_=std::max(9,s.size/27);
        for(int k=0;k<n;++k){
            const double a=std::sin(k*step),b=std::cos(k*step);boxes.push_back({c+ring*a,c-ring*b,a,b,along,across,ring,outer-5});
            common=std::min(common,fit(s.dc,m.labels[static_cast<std::size_t>(k)],boxes.back(),common,floor_));     // one size for all when possible
        }
        for(int k=0;k<n;++k){const auto& t=m.labels[static_cast<std::size_t>(k)];write(s.dc,t,boxes[static_cast<std::size_t>(k)],fit(s.dc,t,boxes[static_cast<std::size_t>(k)],common,least));}
        if(m.highlight>=1&&m.highlight<=n){
            const Box centre{c,c,1,0,inner*1.75,inner,0,outer};const auto& t=m.labels[static_cast<std::size_t>(m.highlight-1)];
            write(s.dc,t,centre,fit(s.dc,t,centre,std::max(12,s.size/13),least));
        }
        GdiFlush();
    }
    static LRESULT CALLBACK procedure(HWND w,UINT m,WPARAM a,LPARAM b){
        const auto* s=reinterpret_cast<const Surface*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        switch(m){
        case WM_PAINT:{PAINTSTRUCT p;const HDC dc=BeginPaint(w,&p);if(s&&s->dc)BitBlt(dc,0,0,s->size,s->size,s->dc,0,0,SRCCOPY);EndPaint(w,&p);return 0;}
        case WM_ERASEBKGND:return 1;
        case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
        case WM_NCHITTEST:return HTTRANSPARENT;
        default:return DefWindowProcW(w,m,a,b);
        }
    }
    bool create(Surface& s){
        if(s.window)return true;
        s.window=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"keyb-mapping-menu",L"",WS_POPUP,0,0,16,16,nullptr,nullptr,self_,nullptr);
        if(!s.window)return false;
        SetWindowLongPtrW(s.window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(&s));
        return SetLayeredWindowAttributes(s.window,outside,255,LWA_COLORKEY)!=FALSE;
    }
    void show(const std::array<OverlayMenu,2>& wanted){
        const auto wants=[&](std::size_t i){return wanted[i].open&&!wanted[i].labels.empty();};
        RECT client{};POINT origin{};const HWND game=GetForegroundWindow();
        const bool placed=game&&GetClientRect(game,&client)&&ClientToScreen(game,&origin);
        const int w=client.right,h=client.bottom;const bool both=wants(0)&&wants(1);
        int size=std::min(w,h)*percent_/100;if(both)size=std::min(size,w*47/100);
        for(std::size_t i=0;i<2;++i){
            Surface& s=surfaces_[i];
            if(!wants(i)||!placed||size<80){
                if(s.window&&s.shown.open){ShowWindow(s.window,SW_HIDE);s.shown=OverlayMenu{};}
                continue;
            }
            size=std::min(size,1200);
            const int gap=std::max(4,size/12),middle=origin.x+w/2;
            const POINT at{both?(i==0?middle-gap/2-size:middle+gap/2):middle-size/2,origin.y+(h-size)/2};
            const bool moved=at.x!=s.at.x||at.y!=s.at.y||s.size!=size;
            if(!moved&&s.shown==wanted[i])continue;
            if(!create(s)||!resize(s,size)){InterlockedIncrement(&failed_);continue;}
            draw(s,wanted[i]);if(!s.shown.open)InterlockedIncrement(&shown_);
            s.shown=wanted[i];s.at=at;
            SetWindowPos(s.window,HWND_TOPMOST,at.x,at.y,size,size,SWP_NOACTIVATE|SWP_SHOWWINDOW);
            InvalidateRect(s.window,nullptr,FALSE);UpdateWindow(s.window);
        }
    }
    void run(){
        WNDCLASSW c{};c.lpfnWndProc=procedure;c.hInstance=self_;c.lpszClassName=L"keyb-mapping-menu";RegisterClassW(&c);
        for(;;){
            MsgWaitForMultipleObjects(1,&changed_,FALSE,INFINITE,QS_ALLINPUT);
            MSG m;while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
            AcquireSRWLockShared(&lock_);const std::array<OverlayMenu,2> wanted=wanted_;ReleaseSRWLockShared(&lock_);
            show(wanted);
        }
    }
    static DWORD WINAPI thread(void* o){try{static_cast<Overlay*>(o)->run();}catch(...){InterlockedIncrement(&static_cast<Overlay*>(o)->failed_);}return 0;}
public:
    Overlay(HINSTANCE self,int percent):self_(self),percent_(percent){}
    Overlay(const Overlay&)=delete;Overlay& operator=(const Overlay&)=delete;
    // Called by the input thread; the object must outlive the process threads.
    void update(std::array<OverlayMenu,2> menus){
        if(!changed_){
            if(!menus[0].open&&!menus[1].open)return;
            changed_=CreateEventW(nullptr,FALSE,FALSE,nullptr);
            const HANDLE t=changed_?CreateThread(nullptr,0,thread,this,0,nullptr):nullptr;
            if(!t){InterlockedIncrement(&failed_);return;}
            CloseHandle(t);
        }
        AcquireSRWLockExclusive(&lock_);wanted_=std::move(menus);ReleaseSRWLockExclusive(&lock_);
        SetEvent(changed_);
    }
    LONG shown() const noexcept {return shown_;}
    LONG failures() const noexcept {return failed_;}
};

}  // namespace keyb

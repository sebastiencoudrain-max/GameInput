// Draws the radial menus over the game (Windows part).
//
// Two plain topmost windows, created the first time a menu opens, on a thread
// of their own. They never take the focus nor the mouse. The outside of the
// disc is cut out with a colour key, which needs no compositor. The drawing
// calls of the game are not touched: a game in exclusive full screen may hide
// the menus.
#pragma once
#include <windows.h>
#include "wheel.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cwchar>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace keyb {

struct OverlayMenu {
    bool open=false;int highlight=0;std::vector<std::wstring> labels;
    bool operator==(const OverlayMenu& o) const noexcept {return open==o.open&&highlight==o.highlight&&labels==o.labels;}
};

struct OverlayStyle {int percent=50;std::uint32_t colour=0xffb938;bool animated=true;};

class Overlay {
    static constexpr COLORREF outside=RGB((Wheel::outside>>16)&255,(Wheel::outside>>8)&255,Wheel::outside&255);
    struct Surface {
        HWND window=nullptr;HDC dc=nullptr;HBITMAP bitmap=nullptr;std::uint32_t* pixels=nullptr;int size=0;OverlayMenu shown;POINT at{};
        Wheel wheel;bool moving=false;int slow=0;LARGE_INTEGER last{};
    };
    SRWLOCK lock_=SRWLOCK_INIT;std::array<OverlayMenu,2> wanted_;       // under the lock
    HANDLE changed_=nullptr;HINSTANCE self_;OverlayStyle style_;LARGE_INTEGER frequency_{};
    std::array<Surface,2> surfaces_{};
    struct Ready {int size;std::vector<std::wstring> labels;std::vector<TextMask> texts,titles;};
    std::map<int,HFONT> fonts_;std::vector<Ready> ready_;               // only used by the thread of the windows
    volatile LONG shown_=0,failed_=0,frames_=0,slowest_=0;

    static std::uint32_t* picture(HDC dc,int width,int height,HBITMAP& made){      // selects a new 32-bit bitmap in `dc`
        BITMAPINFO info{};info.bmiHeader.biSize=sizeof info.bmiHeader;info.bmiHeader.biWidth=width;info.bmiHeader.biHeight=-height;
        info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
        void* pixels=nullptr;made=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
        if(made)SelectObject(dc,made);
        return static_cast<std::uint32_t*>(pixels);
    }
    static bool resize(Surface& s,int size){
        if(s.size==size)return true;
        if(!s.dc)s.dc=CreateCompatibleDC(nullptr);
        if(!s.dc)return false;
        HBITMAP made=nullptr;std::uint32_t* pixels=picture(s.dc,size,size,made);
        if(!made)return false;
        if(s.bitmap)DeleteObject(s.bitmap);                                        // no longer selected
        s.bitmap=made;s.pixels=pixels;s.size=size;return true;
    }
    // Text box of an entry: length along the ray, width across it, and the
    // distance of its centre from the centre of the disc, with the room there.
    struct Box {double sine,cosine,along,across,ring,limit;};
    HFONT font(int size){                                                   // one of each size, kept
        HFONT& f=fonts_[size];
        if(!f)f=CreateFontW(-size,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH|FF_SWISS,L"Tahoma");
        return f;
    }
    bool measure(HDC dc,const std::wstring& t,const Box& b,int size,RECT& need){
        const double s=std::fabs(b.sine),c=std::fabs(b.cosine),line=size*1.25;
        const double room=std::min(s>0.01?(b.along-line*c)/s:1e6,c>0.01?(b.across-line*s)/c:1e6);
        const HGDIOBJ old=SelectObject(dc,font(size));need=RECT{0,0,std::max(1L,static_cast<LONG>(room)),0};
        DrawTextW(dc,t.c_str(),-1,&need,DT_CENTER|DT_WORDBREAK|DT_CALCRECT|DT_NOPREFIX);SelectObject(dc,old);
        const double fx=b.ring*s+need.right/2.0,fy=b.ring*c+need.bottom/2.0;      // farthest corner
        return need.right*s+need.bottom*c<=b.along&&need.right*c+need.bottom*s<=b.across&&fx*fx+fy*fy<=b.limit*b.limit;
    }
    int fit(HDC dc,const std::wstring& t,const Box& b,int size,int least){
        RECT need{};while(size>least&&!measure(dc,t,b,size,need))--size;
        return size;
    }
    TextMask render(HDC dc,const std::wstring& t,const Box& b,int size){
        TextMask m;RECT need{};measure(dc,t,b,size,need);
        const int w=static_cast<int>(need.right)+4,h=static_cast<int>(need.bottom)+2;
        if(t.empty()||w>4096||h>4096)return m;
        const HDC target=CreateCompatibleDC(dc);HBITMAP made=nullptr;const std::uint32_t* pixels=target?picture(target,w,h,made):nullptr;
        if(pixels){
            const HGDIOBJ old=SelectObject(target,font(size));RECT r{1,1,w-1,h};
            SetBkMode(target,TRANSPARENT);SetTextColor(target,RGB(255,255,255));DrawTextW(target,t.c_str(),-1,&r,DT_CENTER|DT_WORDBREAK|DT_NOPREFIX);GdiFlush();
            m.width=w;m.height=h;m.cover.resize(static_cast<std::size_t>(w)*static_cast<std::size_t>(h));
            for(std::size_t i=0;i<m.cover.size();++i)m.cover[i]=static_cast<std::uint8_t>((pixels[i]>>8)&255u);
            SelectObject(target,old);
        }
        if(target)DeleteDC(target);
        if(made)DeleteObject(made);
        return m;
    }
    // Draws every text of a menu once, at the largest size which fits.
    Ready prepare(Surface& s,const std::vector<std::wstring>& labels){
        const Wheel::Shape shape(s.size);const int n=static_cast<int>(labels.size());const double step=6.283185307179586/n,ring=shape.ring();
        const double along=2*std::min(shape.outer-ring,ring-shape.inner)-s.size/20.0,across=n>2?2*ring*std::sin(step/2)-shape.gap-s.size/80.0:shape.outer;
        std::vector<Box> boxes;int common=std::max(10,s.size/21);const int least=std::max(9,s.size/46),floor_=std::max(9,s.size/30);
        for(int k=0;k<n;++k){
            const double a=std::sin(k*step),b=std::cos(k*step);boxes.push_back({a,b,along,across,ring,shape.outer-s.size/80.0});
            common=std::min(common,fit(s.dc,labels[static_cast<std::size_t>(k)],boxes.back(),common,floor_));     // one size for all when possible
        }
        const Box centre{1,0,shape.hub*1.7,shape.hub*1.2,0,shape.hub*0.88};std::vector<TextMask> texts,titles;
        for(int k=0;k<n;++k){
            const auto& t=labels[static_cast<std::size_t>(k)];const Box& b=boxes[static_cast<std::size_t>(k)];
            texts.push_back(render(s.dc,t,b,fit(s.dc,t,b,common,least)));titles.push_back(render(s.dc,t,centre,fit(s.dc,t,centre,std::max(12,s.size/14),least)));
        }
        return {s.size,labels,std::move(texts),std::move(titles)};
    }
    void load(Surface& s,const std::vector<std::wstring>& labels){           // a menu already seen opens at once
        auto r=std::find_if(ready_.begin(),ready_.end(),[&](const Ready& k){return k.size==s.size&&k.labels==labels;});
        if(r==ready_.end()){if(ready_.size()>=16)ready_.erase(ready_.begin());ready_.push_back(prepare(s,labels));r=ready_.end()-1;}
        s.wheel.colour(style_.colour);s.wheel.reset(s.size,r->texts,r->titles);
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
    void frame(Surface& s,bool place){                                      // moves and draws the wheel, then shows it
        LARGE_INTEGER now{},done{};QueryPerformanceCounter(&now);
        if(style_.animated)s.moving=s.wheel.advance(static_cast<float>(now.QuadPart-s.last.QuadPart)/static_cast<float>(frequency_.QuadPart));
        else{s.wheel.settle();s.moving=false;}
        s.last=now;s.wheel.paint(s.pixels);QueryPerformanceCounter(&done);
        const LONG spent=static_cast<LONG>((done.QuadPart-now.QuadPart)*1000000/frequency_.QuadPart);
        if(spent>slowest_)InterlockedExchange(&slowest_,spent);
        InterlockedIncrement(&frames_);
        s.slow=spent>25000?s.slow+1:0;
        if(s.slow>=3&&s.moving){s.wheel.settle();s.wheel.paint(s.pixels);s.moving=false;s.slow=2;}      // a slow computer goes straight to the end
        if(place)SetWindowPos(s.window,HWND_TOPMOST,s.at.x,s.at.y,s.size,s.size,SWP_NOACTIVATE|SWP_SHOWWINDOW);
        InvalidateRect(s.window,nullptr,FALSE);UpdateWindow(s.window);
    }
    void show(const std::array<OverlayMenu,2>& wanted){
        const auto wants=[&](std::size_t i){return wanted[i].open&&!wanted[i].labels.empty();};
        RECT client{};POINT origin{};const HWND game=GetForegroundWindow();
        const bool placed=game&&GetClientRect(game,&client)&&ClientToScreen(game,&origin);
        const int w=client.right,h=client.bottom;const bool both=wants(0)&&wants(1);
        // The setting is the size of the disc; the window also holds the piece which slides out.
        int size=std::min({std::min(w,h)*style_.percent/90,std::min(w,h),1340});if(both)size=std::min(size,w*48/100);
        std::array<bool,2> draw{},place{};
        for(std::size_t i=0;i<2;++i){
            Surface& s=surfaces_[i];
            if(!wants(i)||!placed||size<80){
                if(s.window&&s.shown.open){ShowWindow(s.window,SW_HIDE);s.shown=OverlayMenu{};}
                s.moving=false;continue;
            }
            const int middle=origin.x+w/2,gap=size/50;
            const POINT at{both?(i==0?middle-gap-size:middle+gap):middle-size/2,origin.y+(h-size)/2};
            const bool moved=at.x!=s.at.x||at.y!=s.at.y||s.size!=size,fresh=!s.shown.open||s.size!=size||s.shown.labels!=wanted[i].labels;
            if(!moved&&!fresh&&s.shown==wanted[i])continue;
            if(!create(s)||!resize(s,size)){InterlockedIncrement(&failed_);continue;}
            if(fresh)load(s,wanted[i].labels);
            if(!s.shown.open)InterlockedIncrement(&shown_);
            s.wheel.aim(wanted[i].highlight);s.shown=wanted[i];s.at=at;draw[i]=true;place[i]=fresh||moved;
            if(fresh)s.moving=false;
        }
        for(std::size_t i=0;i<2;++i)if(draw[i]){                                   // both wheels ready: they open together
            Surface& s=surfaces_[i];
            if(!s.moving){QueryPerformanceCounter(&s.last);s.last.QuadPart-=frequency_.QuadPart/60;}
            frame(s,place[i]);
        }
    }
    void run(){
        WNDCLASSW c{};c.lpfnWndProc=procedure;c.hInstance=self_;c.lpszClassName=L"keyb-mapping-menu";RegisterClassW(&c);
        for(;;){
            const bool moving=surfaces_[0].moving||surfaces_[1].moving;
            const DWORD why=MsgWaitForMultipleObjects(1,&changed_,FALSE,moving?10:INFINITE,QS_ALLINPUT);
            MSG m;while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
            if(why==WAIT_OBJECT_0){AcquireSRWLockShared(&lock_);const std::array<OverlayMenu,2> wanted=wanted_;ReleaseSRWLockShared(&lock_);show(wanted);}
            LARGE_INTEGER now{};QueryPerformanceCounter(&now);
            for(Surface& s:surfaces_)if(s.moving&&(now.QuadPart-s.last.QuadPart)*1000>=frequency_.QuadPart*8)frame(s,false);
        }
    }
    static DWORD WINAPI thread(void* o){try{static_cast<Overlay*>(o)->run();}catch(...){InterlockedIncrement(&static_cast<Overlay*>(o)->failed_);}return 0;}
public:
    Overlay(HINSTANCE self,OverlayStyle style):self_(self),style_(style){QueryPerformanceFrequency(&frequency_);}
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
    LONG frames() const noexcept {return frames_;}
    LONG slowest() const noexcept {return slowest_;}                              // longest drawing, in microseconds
};

}  // namespace keyb

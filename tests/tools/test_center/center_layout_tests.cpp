#include "../../../tools/test_center/center_layout.h"
#include "../../../tools/test_center/center_theme.h"
#include <cassert>
#include <cstdio>
int main(){
    using namespace center_layout;
    assert(Clamp(300,900,720)==180);
    assert(Clamp(-10,900,720)==0);
    assert(Clamp(100,900,1080)==0);
    assert(ScrollTarget(SB_PAGEDOWN,0,900,600,0)==300);
    assert(ScrollTarget(SB_PAGEUP,300,900,600,0)==0);
    assert(ScrollTarget(SB_THUMBTRACK,0,1176,800,400)==376);
    assert(ScrollTarget(SB_BOTTOM,0,900,720,0)==180);
    // Warm up font/GDI caches before comparing process handle counts.
    {center_theme::Palette p;assert(p.Ready());}
    GdiFlush();
    DWORD before=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    for(int i=0;i<200;++i){
        center_theme::Palette p;assert(p.Ready());
        HDC dc=CreateCompatibleDC(nullptr);assert(dc);
        auto old=SelectObject(dc,p.font);
        assert(old&&old!=HGDI_ERROR);
        SelectObject(dc,old);
        assert(DeleteDC(dc));
    }
    GdiFlush();
    DWORD after=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    std::printf("GDI objects before=%lu after=%lu\n",before,after);
    assert(after<=before+4); // tolerate bounded system font-cache initialization
    std::puts("Viewport bounds and repeated palette ownership passed.");
}

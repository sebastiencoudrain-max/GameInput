// GameInput unified 1.8: keyboard and mouse (portable part).
#include "../../unified/keyboard_mouse.hpp"
#include <cstdio>
#include <cstdlib>
#include <thread>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"keyboard mouse FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)

using namespace unified::kbm;

int main(){
    {   // Raw keyboard records: prefixes, left/right modifiers, break flag, ignored records.
        auto k=normalize(0x1e,0,0x41);                         // A down
        CHECK(k.valid&&k.down&&k.scanCode==0x1e&&k.virtualKey==0x41);
        k=normalize(0x1e,flagBreak,0x41);
        CHECK(k.valid&&!k.down);
        CHECK(normalize(0x2a,0,vkShift).virtualKey==vkLeftShift);
        CHECK(normalize(0x36,0,vkShift).virtualKey==vkRightShift);
        CHECK(normalize(0x1d,0,vkControl).virtualKey==vkLeftControl);
        k=normalize(0x1d,flagE0,vkControl);
        CHECK(k.virtualKey==vkRightControl&&k.scanCode==0xe01d);
        CHECK(normalize(0x38,flagE0,vkMenu).virtualKey==vkRightMenu&&normalize(0x38,0,vkMenu).virtualKey==vkLeftMenu);
        CHECK(normalize(0x1d,flagE1,0x13).scanCode==0xe11d);    // Pause
        CHECK(!normalize(0x2a,flagE0,0xff).valid);              // fake shift around an extended key
        CHECK(!normalize(0xff,0,0x41).valid);                   // keyboard overrun
        CHECK(!normalize(0,0,0x41).valid&&!normalize(0x1e,0,0).valid);
        CHECK(normalize(0x48,flagE0,0x26).scanCode==0xe048);    // arrow up
    }
    {   // Key-cap glyph: letters as printed (upper case), dead key flag.
        RawKey raw=normalize(0x1e,0,0x41);
        auto key=keyFrom(raw,'A');
        CHECK(key.codePoint=='A'&&!key.deadKey&&key.virtualKey==0x41&&key.scanCode==0x1e);
        key=keyFrom(raw,0x80000000u|'^');
        CHECK(key.deadKey&&key.codePoint=='^');
        CHECK(keyFrom(raw,0).codePoint==0);
    }
    {   // Held keys: press order, auto-repeat ignored, release, overflow, clear.
        Keyboard kb;State s;
        Key a;a.scanCode=0x1e;Key b;b.scanCode=0x30;
        CHECK(kb.press(a)&&kb.press(b)&&!kb.press(a));
        kb.fill(s);CHECK(s.keyCount==2&&s.keys[0].scanCode==0x1e&&s.keys[1].scanCode==0x30);
        CHECK(kb.release(0x1e)&&!kb.release(0x1e));
        kb.fill(s);CHECK(s.keyCount==1&&s.keys[0].scanCode==0x30&&s.keys[1]==Key{});
        for(std::uint32_t i=0;i<maxKeys+5;++i){Key k;k.scanCode=0x100+i;kb.press(k);}
        CHECK(kb.size()==maxKeys&&kb.overflow==6);
        kb.fill(s);CHECK(s.keyCount==maxKeys);
        kb.clear();kb.fill(s);CHECK(s.keyCount==0);
    }
    {   // Mouse: relative motion, buttons, wheels, absolute records, release.
        Mouse m;State s;
        m.move(5,-3);m.move(-2,1);
        CHECK(m.x==3&&m.y==-2);
        m.buttonFlags(leftDown|rightDown,0);CHECK(m.buttons==(buttonLeft|buttonRight));
        m.buttonFlags(leftUp|b4Down,0);CHECK(m.buttons==(buttonRight|button4));
        m.buttonFlags(b5Down|middleDown,0);m.buttonFlags(b5Up|middleUp|b4Up,0);CHECK(m.buttons==buttonRight);
        m.buttonFlags(wheelFlag,120);m.buttonFlags(wheelFlag,-240);m.buttonFlags(hwheelFlag,120);
        CHECK(m.wheelY==-120&&m.wheelX==120);
        m.absolute(0,0,1920,1080);CHECK(m.x==3&&m.y==-2);        // first absolute record: reference only
        m.absolute(65535,65535,1920,1080);CHECK(m.x==3+1920&&m.y==-2+1080);
        m.absolute(100,100,0,1080);CHECK(m.x==3+1920);            // no screen size: ignored
        m.release();CHECK(m.buttons==0&&m.x==3+1920);
        m.absolute(0,0,1920,1080);CHECK(m.x==3+1920);             // new reference after release
        m.fill(s);CHECK(s.x==m.x&&s.y==m.y&&s.wheelY==-120&&s.wheelX==120&&s.buttons==0);
    }
    {   // Rest state keeps the cumulative counters and drops held inputs.
        State s;s.keyCount=1;s.keys[0].scanCode=0x1e;s.buttons=buttonLeft;s.x=10;s.y=-4;s.wheelY=360;
        const auto r=rest(s);
        CHECK(r.keyCount==0&&r.buttons==0&&r.x==10&&r.y==-4&&r.wheelY==360&&r.keys[0]==Key{});
        CHECK(r!=s&&rest(r)==r);
        State t=s;t.keys[1].scanCode=0x30;CHECK(t==s);            // entries beyond keyCount are not compared
    }
    {   // Fixture script: valid tokens, rejection of the whole script on any error.
        const auto events=parseScript("kd:1e:41;m:5:-3;bd:1;w:120;hw:-120;ku:1e;bu:1;;");
        CHECK(events&&events->size()==7);
        Keyboard kb;Mouse m;Stats st;
        apply(*events,kb,m,st);
        CHECK(kb.size()==0&&m.x==5&&m.y==-3&&m.buttons==0&&m.wheelY==120&&m.wheelX==-120);
        CHECK(st.keyEvents==2&&st.mouseEvents==5);
        apply(*parseScript("kd:e01d:a3;bd:2"),kb,m,st);
        State s;kb.fill(s);m.fill(s);
        CHECK(s.keyCount==1&&s.keys[0].scanCode==0xe01d&&s.keys[0].virtualKey==0xa3&&s.buttons==buttonRight);
        CHECK(parseScript("")&&parseScript("")->empty());
        for(const char* bad:{"kd:1e","kd:zz:41","kd:1e:ff","ku:0","m:1","m:1:x","m:200000:0","bd:80","bd:0","w:40000","x:1","kd:1e:41;oops",
                             "m:1:2:3","w:","kd:10000:41"})
            CHECK(!parseScript(bad));
        CHECK(!parseScript(std::string(5000,';')));
    }
    {   // Values are plain data: concurrent readers of published copies (TSan).
        State shared;shared.keyCount=1;shared.keys[0].scanCode=0x1e;shared.x=7;
        std::thread a([&]{for(int i=0;i<1000;++i){const State copy=shared;CHECK(copy.x==7&&copy.keyCount==1);}});
        std::thread b([&]{for(int i=0;i<1000;++i){const State copy=rest(shared);CHECK(copy.x==7&&copy.keyCount==0);}});
        a.join();b.join();
    }
    std::puts("keyboard mouse PASS (raw key normalization, held keys, mouse motion/buttons/wheels/absolute, rest state, fixture script)");
}

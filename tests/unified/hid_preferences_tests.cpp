// GameInput unified 1.7: [SDL3Devices] driver preferences (portable part).
#include "../../unified/hid_preferences.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"hid preferences FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)

using namespace unified::hid_preferences;

int main(){
    {   // Keys.
        CHECK(key({0x0f0d,0x00ee})=="0f0d:00ee");
        CHECK(key({0x045e,0x02ea})=="045e:02ea");
        Id id;
        CHECK(parseKey("0F0D:00EE",id)&&id.vendor==0x0f0d&&id.product==0x00ee);
        CHECK(parseKey("  045e:02ea ",id)&&id==(Id{0x045e,0x02ea}));
        CHECK(!parseKey("0f0d-00ee",id)&&!parseKey("f0d:00ee",id)&&!parseKey("0f0d:00eg",id)&&!parseKey("",id));
        CHECK(!parseKey("0000:00ee",id)&&!parseKey("0f0d:0000",id));   // no SDL vendor wildcard
    }
    {   // Driver word, case-insensitive, comment after ';' ignored.
        CHECK(parseDriver("hidapi ; HORIPAD mini4")==Driver::hidapi);
        CHECK(parseDriver("DirectInput;HORI")==Driver::directinput);
        CHECK(parseDriver("  directinput  ")==Driver::directinput);
        CHECK(parseDriver("directinput\tcomment")==Driver::directinput);
        CHECK(parseDriver("xinput ; pad")==Driver::invalid);
        CHECK(parseDriver("")==Driver::invalid&&parseDriver("; only a comment")==Driver::invalid);
        CHECK(parseDriver("hidapix")==Driver::invalid);
    }
    {   // What gets registered and how it is written.
        CHECK(registrable("hidapi")&&registrable("directinput"));
        CHECK(!registrable("xinput")&&!registrable("rawinput")&&!registrable("wgi")&&!registrable("virtual")&&!registrable("unknown"));
        CHECK(registrable("virtual",true));
        CHECK(value("hidapi","HORIPAD mini4")=="hidapi ; HORIPAD mini4");
        CHECK(value("directinput","a=b;c\n\"d\"")=="directinput ; a?b?c??d?");
        CHECK(value("hidapi",std::string(100,'x'),4)=="hidapi ; xxxx...");
        CHECK(parseDriver(value("directinput","Pad ; with ; semicolons"))==Driver::directinput);
    }
    {   // Section parsing: comments, invalid lines, duplicates (first wins).
        const auto p=parseSection(
            "; Filled automatically\n"
            "# another comment\n"
            "\n"
            "0f0d:00ee=directinput ; HORIPAD mini4\n"
            "045e:02ea=hidapi ; Xbox One S\n"
            "054C:09CC=HidApi\n"
            "0f0d:00ee=hidapi ; duplicate ignored\n"
            "bad-key=directinput\n"
            "1234:5678=xinput\n"
            "noequals\n"
            "2dc8:3106=directinput\r\n");
        CHECK(p.entries==8);
        CHECK(p.invalid==3);
        CHECK(p.known.size()==4);
        CHECK(p.directinput.size()==2&&p.directinput[0]==(Id{0x0f0d,0x00ee})&&p.directinput[1]==(Id{0x2dc8,0x3106}));
        CHECK(p.knows({0x054c,0x09cc})&&p.knows({0x045e,0x02ea})&&!p.knows({0x1234,0x5678}));
        CHECK(ignoreList(p.directinput)=="0x0f0d/0x00ee,0x2dc8/0x3106");
        CHECK(ignoreList({}).empty());
        const auto empty=parseSection("");
        CHECK(empty.entries==0&&empty.known.empty()&&empty.directinput.empty());
    }
    {   // 1.7.1 Hybrid hint: debounce, one line per episode, session cap.
        HiddenHint h;
        CHECK(!h.update(false,0));
        CHECK(!h.update(true,1000000));                       // starts the episode
        CHECK(!h.update(true,1000000+HiddenHint::delayUs-1));
        CHECK(h.update(true,1000000+HiddenHint::delayUs));    // logged once
        CHECK(!h.update(true,1000000+2*HiddenHint::delayUs));
        CHECK(!h.update(false,9000000));                      // cleared
        CHECK(!h.update(true,10000000));                      // new episode, new debounce
        CHECK(h.update(true,10000000+HiddenHint::delayUs));
        CHECK(h.hints==2);
        CHECK(!h.update(true,20000000)&&!h.update(false,20000001));
        HiddenHint quick;                                     // a short race never logs
        CHECK(!quick.update(true,0)&&!quick.update(true,HiddenHint::delayUs/2)&&!quick.update(false,HiddenHint::delayUs/2+1));
        CHECK(!quick.update(true,HiddenHint::delayUs));
        HiddenHint capped;std::uint64_t t=0;unsigned logged=0;
        for(unsigned i=0;i<20;++i){capped.update(true,t);t+=HiddenHint::delayUs;if(capped.update(true,t))++logged;capped.update(false,++t);}
        CHECK(logged==HiddenHint::maxHints);
    }
    {   // 1.7.2 mixed evidence: no identity inference, no hint on partial scans.
        CHECK(classifyHint(true,true,0,1,1,0,true)==HintKind::hidden);
        CHECK(classifyHint(true,true,2,1,1,2,true)==HintKind::mixed);
        CHECK(classifyHint(true,true,1,1,1,1,true)==HintKind::mixed); // could be the same physical pad
        CHECK(classifyHint(false,true,1,1,1,1,true)==HintKind::none);
        CHECK(classifyHint(true,false,1,1,1,1,true)==HintKind::none);
        CHECK(classifyHint(true,true,0,1,1,1,false)==HintKind::none); // manually admitted route
        CHECK(classifyHint(true,true,0,0,1,0,true)==HintKind::none);
        CHECK(classifyHint(true,true,2,1,0,2,true)==HintKind::none);
        HiddenHint h;
        CHECK(!h.update(HintKind::hidden,0));
        CHECK(!h.update(HintKind::mixed,HiddenHint::delayUs));
        CHECK(!h.update(HintKind::mixed,2*HiddenHint::delayUs-1));
        CHECK(h.update(HintKind::mixed,2*HiddenHint::delayUs));
        CHECK(!h.update(HintKind::mixed,3*HiddenHint::delayUs));
        CHECK(!h.update(HintKind::none,4*HiddenHint::delayUs));
        CHECK(!h.update(HintKind::mixed,0));
        CHECK(h.update(HintKind::mixed,HiddenHint::delayUs)&&h.hints==2);
        HiddenHint capped;unsigned logged=0;std::uint64_t t=0;
        for(unsigned i=0;i<20;++i){
            const auto kind=i%2==0?HintKind::mixed:HintKind::hidden;
            capped.update(kind,t);t+=HiddenHint::delayUs;if(capped.update(kind,t))++logged;++t;
        }
        CHECK(logged==HiddenHint::maxHints);
    }
    std::puts("Unified 1.7 HID preferences PASS (keys, driver word, registration value, section, SDL ignore list)");
    return 0;
}

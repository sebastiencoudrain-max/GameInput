// PROPOSITION 0.2.0 rc.1 — destination prévue : tests/tools/test_center/compat_report_tests.cpp
#include "compat_report.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"compat report FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)
using compat::Report;
int main(){
    Report r;
    CHECK(r.set("schema",1)&&r.set("dll_version","0.2.0-rc.1")&&r.set("evidence","testimony"));
    CHECK(r.set("platform","proton")&&r.set("arch","x64")&&r.set("backend","hybrid")&&r.set("pads",2));
    CHECK(r.setHex4("vid.0",0x045e)&&r.setHex4("pid.0",0x028e));
    CHECK(r.setOutcome("rumble_stop",compat::Outcome::passed)&&r.setOutcome("hotplug",compat::Outcome::not_tested));
    CHECK(r.set("api_gap.v0_create_dispatcher",3));
    // Refus : données personnelles ou brutes, formes invalides, inconnus, doublons.
    CHECK(!r.set("dll_version","C:\\Users\\seb\\game"));
    CHECK(!r.set("path","/home/seb/.steam"));
    CHECK(!r.set("serial","ABC123"));
    CHECK(!r.set("platform","Windows 11 Pro"));
    CHECK(!r.set("platform","batocera"));          // hors liste : à ajouter explicitement si décidé
    CHECK(!r.set("vid.1","45e"));                  // 4 chiffres hex minuscules exigés
    CHECK(!r.set("test.rumble stop","passed"));
    CHECK(!r.set("test.hotplug","ok"));
    CHECK(!r.set("test.","passed"));
    CHECK(!r.set("pads",3));                       // doublon
    CHECK(!r.set("api_gap.v0_create_dispatcher","-1"));
    CHECK(!r.set("api_gap.x","123456789012345678901"));
    CHECK(r.rejected()==12);
    const std::string expected=
        "schema=1\ndll_version=0.2.0-rc.1\nevidence=testimony\narch=x64\nplatform=proton\nbackend=hybrid\npads=2\n"
        "vid.0=045e\npid.0=028e\ntest.hotplug=not_tested\ntest.rumble_stop=passed\napi_gap.v0_create_dispatcher=3\n";
    CHECK(r.render()==expected);
    // Bornes : nombre d'entrées et taille totale.
    Report big;unsigned accepted=0;
    for(unsigned i=0;i<200;++i)if(big.set("xinput_error.c"+std::to_string(i),std::uint64_t(18446744073709551615ull)))++accepted;
    CHECK(accepted<=Report::maxEntries&&big.render().size()<=Report::maxBytes&&big.rejected()==200-accepted);
    std::puts("compat report tests OK");
}

#pragma once
#include "hid_controller_catalog.h"
#include "hid_replay.h"
#include "hid_analog.h"
#include <cmath>
namespace catalog {
constexpr unsigned ChecksPerProfile=5;
inline Profile Family(unsigned i){
    // Authored synthetic control shapes, not device specifications.
    // Two digital mappings (when present), number of representative axes,
    // number inverted, used only for the correlation test.
    static const unsigned axes[]={0,0,0,0,3,3,4,3,1,0,0,0,6,6,6};
    static const unsigned inv[]={0,0,0,0,1,1,2,1,1,0,0,0,2,0,2};
    const bool digital=i!=7; // pedal-only fixture
    return {"synthetic",Families[i],"synthetic",
        uint16_t(digital?4096:0),uint16_t(digital?1+i:0),
        uint16_t(digital&&i!=11?8192:0),uint16_t(digital&&i!=11?32+i:0),axes[i],inv[i]};
}
inline std::array<bool,ChecksPerProfile> Exercise(const Profile& p,unsigned index){
    using namespace replay;
    const bool schema=p.name&&*p.name&&p.guid&&*p.guid&&p.platform&&*p.platform&&
        ((p.x1==0)==(p.h1==0))&&((p.x2==0)==(p.h2==0))&&(!p.x2||p.x1)&&
        (!p.x2||(p.x1!=p.x2&&p.h1!=p.h2))&&p.axes<=6&&p.inverted<=p.axes;
    const bool digital=p.x1!=0;
    Capture c;c.xEdges.fill(0);c.h.resize(1);c.hEdges={0};
    const unsigned slot=index%4;
    if(digital){
        c.x[slot]=Pattern(0,p.x1,p.x2?p.x2:p.x1);
        c.h[0]=Pattern(5+index%75,p.h1,p.h2?p.h2:p.h1);
        c.xEdges[slot]=24;c.hEdges[0]=24;
    }
    const auto normal=Evaluate(c);
    const bool match=normal.valid&&normal.countsAgree&&
        (digital?(normal.pairs.size()==1&&normal.pairs[0].unique&&normal.pairs[0].slot==slot&&
            normal.pairs[0].aggregate.pairs==24&&normal.pairs[0].UniqueButtons()==(p.x2?2u:1u)):
            normal.pairs.empty()&&normal.activity.size()==1&&normal.activity[0]==Activity::Idle);
    auto dup=c;dup.h.push_back(dup.h[0]);dup.hEdges.push_back(dup.hEdges[0]);
    const auto ambiguous=Evaluate(dup);
    const bool duplicate=ambiguous.valid&&ambiguous.countsAgree&&
        (digital?(ambiguous.pairs.size()==2&&!ambiguous.pairs[0].unique&&!ambiguous.pairs[1].unique):ambiguous.pairs.empty());
    c.x[slot].clear();c.xEdges[slot]=0;
    const auto only=Evaluate(c);
    const bool hid=only.valid&&only.countsAgree&&only.pairs.empty()&&only.activity.size()==1&&
        only.activity[0]==(digital?Activity::HidOnly:Activity::Idle);
    bool analogOk=true;
    if(!p.axes){analog::Axis a,b;analogOk=!analog::Compare(a,b).qualifies;}
    else for(unsigned k=0;k<p.axes;++k){
        analog::Axis a,b,stale;
        const double direction=k<p.inverted?-1.0:1.0;
        // Test actual number of listed axes and inversion flags, with
        // synthetic sampled waveforms. SDL index is NOT a HID usage.
        for(unsigned j=0;j<40;++j){
            const auto time=uint64_t(j)*50;const double v=std::sin(double(j)*0.41);
            const int raw=int(v*32767);double normalized=0;
            analogOk=analogOk&&analog::Normalize(raw,-32768,32767,normalized);
            a.Set(normalized,raw,time);b.Set(direction*normalized,raw,time);stale.Set(v,raw,time);
            a.Sample(time,time,false);b.Sample(time,time,true);stale.Sample(time,time+1000,true);
        }
        const auto evidence=analog::Compare(a,b);
        analogOk=analogOk&&evidence.qualifies&&evidence.inverted==(direction<0)&&!analog::Compare(a,stale).qualifies;
    }
    return {{schema,match,duplicate,hid,analogOk}};
}
}

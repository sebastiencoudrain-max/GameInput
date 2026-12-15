#pragma once
#include "hid_audit_catalog.h"
#include "hid_catalog_tests.h"
#include <cstring>
namespace adversarial {
using namespace replay;
constexpr unsigned Runs=100, Cases=20;
struct Probe {const char* name;bool conforms;bool baseline;};
inline unsigned Unique(const Result& r){unsigned n=0;for(const auto& p:r.pairs)if(p.unique)++n;return n;}
inline bool Exact(const Result& r,unsigned slot,unsigned hid){
    return r.valid&&r.pairs.size()==1&&r.pairs[0].unique&&r.pairs[0].slot==slot&&r.pairs[0].hid==hid;
}
inline Capture Single(unsigned lag){
    Capture c;c.xEdges.fill(0);c.xEdges[0]=24;c.hEdges={24};c.h.resize(1);
    c.x[0]=Pattern(0,4096,4096);c.h[0]=Pattern(lag,7,7);return c;
}
inline Capture Parallel(unsigned delay,bool synchronized){
    Capture c;c.xEdges.fill(24);c.hEdges.assign(4,24);c.h.resize(4);
    for(unsigned i=0;i<4;++i){
        unsigned offset=synchronized?0:200*i;
        // Interleaving: all four pads active inside each one-second interval.
        for(unsigned j=0;j<24;++j){
            Add(c.x[i],100+1000*j+offset,j%2?ButtonState{}:ButtonState{4096});
            Add(c.h[3-i],100+1000*j+offset+delay,j%2?ButtonState{}:ButtonState{uint16_t(20+i)});
        }
    }return c;
}
inline bool ParallelExact(const Result& r){
    if(!r.valid||!r.countsAgree||r.pairs.size()!=4)return false;
    for(const auto& p:r.pairs)if(!p.unique||p.slot+p.hid!=3||p.UniqueButtons()!=1)return false;
    return true;
}
inline bool Catalogue(unsigned index,unsigned& digital,unsigned& aliases){
    // Exercise every XInput-representable standard digital binding in this
    // real SDL row, not just two. Identical SDL source tokens become one
    // synthetic channel; axis thresholds and hats are NOT decoded here.
    const auto& row=audit_catalog::Rows[index];const auto& p=catalog::Profiles[index];
    if(std::strcmp(row.guid,p.guid)||std::strcmp(row.platform,p.platform))return false;
    static const uint16_t masks[]={1,2,4,8,16,32,64,128,256,512,4096,8192,16384,32768};
    unsigned multiplicity[15]={};digital=aliases=0;
    for(unsigned i=0;i<14;++i){
        const unsigned g=row.group[i];if(g>14)return false;if(!g)continue;
        ++digital;if(multiplicity[g]++)++aliases;
    }
    Capture c;c.xEdges.fill(0);c.h.resize(1);c.hEdges={0};const unsigned slot=index%4;
    Add(c.x[slot],0,{});Add(c.h[0],0,{});
    unsigned events=0;
    for(unsigned g=1;g<=14;++g){
        if(!multiplicity[g])continue;ButtonState buttons;
        for(unsigned i=0;i<14;++i)if(row.group[i]==g)buttons.push_back(masks[i]);
        for(unsigned k=0;k<6;++k){
            const auto time=uint64_t(200+events*200);
            if(!Add(c.x[slot],time,k%2?ButtonState{}:buttons)||
               !Add(c.h[0],time+index%80,k%2?ButtonState{}:ButtonState{uint16_t(g)}))return false;
            ++events;
        }
    }
    c.xEdges[slot]=int(events);c.hEdges[0]=int(events);
    const auto r=Evaluate(c);
    if(!r.valid||!r.countsAgree)return false;
    if(!digital)return r.pairs.empty();
    if(!Exact(r,slot,0)||r.pairs[0].buttons.size()!=digital)return false;
    unsigned seen=0;
    for(const auto& b:r.pairs[0].buttons){
        unsigned i=0;while(i<14&&masks[i]!=b.x)++i;
        if(i==14||row.group[i]!=b.h||b.unique!=(multiplicity[b.h]==1)||(seen&(1u<<i)))return false;
        seen|=1u<<i;
    }
    return true;
}
inline std::array<Probe,Cases> Exercise(unsigned seed){
    const unsigned lag=seed%80;
    std::array<Probe,Cases> a{};
    auto put=[&](unsigned i,const char* name,bool conforms,bool baseline=true){a[i]={name,conforms,baseline};};
    auto r=Evaluate(Parallel(lag,true));
    put(0,"four distinct pads, identical timing: refuse identity",r.valid&&r.pairs.size()==16&&Unique(r)==0);
    r=Evaluate(Parallel(lag,false));
    put(1,"four interleaved pads, distinct timing: exact association",ParallelExact(r));
    auto c=Single(lag);
    c.h[0].erase(c.h[0].begin()+4,c.h[0].begin()+8);c.hEdges[0]=20;
    put(2,"same device, 2 of 12 pulses lost: recover",Exact(Evaluate(c),0,0));
    c=Single(lag);c.h[0].erase(c.h[0].begin()+4,c.h[0].begin()+10);c.hEdges[0]=18;
    put(3,"same device, 3 of 12 pulses lost: recover",Exact(Evaluate(c),0,0),false);
    put(4,"same device, exactly 100 ms delay: recover",Exact(Evaluate(Single(100)),0,0));
    put(5,"same device, 101 ms delay: recover",Exact(Evaluate(Single(101)),0,0),false);
    c=Single(lag);
    // Ground truth: HID #0 is another physical pad, the true HID #1 is
    // inactive/unavailable. Time correlation cannot distinguish this case.
    c.h.push_back({});c.hEdges.push_back(0);
    put(6,"unrelated synchronized pad while true HID unavailable: refuse",Unique(Evaluate(c))==0,false);
    c=Single(lag);
    for(auto& e:c.x[0])if(!e.second.empty())e.second.push_back(8192);
    r=Evaluate(c);
    put(7,"two buttons always pressed together: no unique button binding",
        Exact(r,0,0)&&r.pairs[0].UniqueButtons()==0);
    // A dense unrelated stream overlaps a delayed stream despite the true
    // offset exceeding the matching window. This demonstrates timing aliasing.
    c=Single(0);
    for(unsigned i=0;i<24;++i){c.x[0][i].first=100+i*2;c.h[0][i].first=201+i*2;}
    put(8,"dense 2 ms edges with true offset 101 ms: avoid alias",Unique(Evaluate(c))==0,false);
    // Quantization, ranges and sign: Sony 8-bit and XInput 16-bit sticks,
    // generic 10/12-bit stress resolutions, and inverted Y. Sampling stays
    // on the existing 50 ms grid; these are not raw HID report tests.
    analog::Axis x,h;
    const unsigned maximum=(1u<<(8+2*(seed%3)))-1;
    bool ranges=true;
    for(unsigned i=0;i<80;++i){
        const uint64_t t=i*50;const double v=std::sin(double(i)*0.41);
        const int xr=int(std::lround(v*32767));
        const int hr=int(std::lround((1-v)*maximum/2.0));
        double xv=0,hv=0;ranges=ranges&&analog::Normalize(xr,-32768,32767,xv)&&analog::Normalize(hr,0,maximum,hv);
        x.Set(xv,xr,t);h.Set(hv,hr,t);x.Sample(t,t,false);h.Sample(t,t,true);
    }
    auto e=analog::Compare(x,h);
    put(9,"8/10/12-bit quantized inverted vs 16-bit stick: match",ranges&&e.qualifies&&e.inverted);
    // XUSB DirectInput combined triggers: both equally pressed cancel.
    analog::Axis left,right,combined;
    for(unsigned i=0;i<80;++i){
        const auto t=uint64_t(i)*50;const double v=std::sin(double(i)*0.41);
        left.Set(v,0,t);right.Set(v,0,t);combined.Set(0,0,t);
        left.Sample(t,t,false);right.Sample(t,t,false);combined.Sample(t,t,true);
    }
    put(10,"equal simultaneous triggers on combined axis: no fabricated match",
        !analog::Compare(left,combined).qualifies&&!analog::Compare(right,combined).qualifies);
    analog::Axis drift,zero,stale,shifted;
    for(unsigned i=0;i<80;++i){
        const uint64_t t=i*50;const double v=std::sin(double(i)*0.41);
        drift.Set(v*0.04+0.02,0,t);zero.Set(0,0,t);stale.Set(v,0,t);
        shifted.Set(v,0,t+1);
        drift.Sample(t,t,true);zero.Sample(t,t,true);stale.Sample(t,t+1000,true);shifted.Sample(t+1,t+1,true);
    }
    put(11,"small stick drift below motion threshold: refuse",!analog::Compare(drift,zero).qualifies);
    put(12,"stale HID axis after report loss: refuse",!analog::Compare(x,stale).qualifies);
    // Independent moving axes can share an identical waveform. Candidate is
    // only a hint, not authorization for physical-device identity.
    put(13,"unrelated identical axis waveform: distinguish from real pair",!analog::Compare(x,left).qualifies,false);
    put(14,"same-axis waveform on grid shifted 1 ms: recover",analog::Compare(x,shifted).qualifies,false);
    c=Single(lag);c.hEdges[0]=0;r=Evaluate(c);
    put(15,"inconsistent aggregate count: refuse unique device association",!r.countsAgree&&Unique(r)==0,false);
    // Extra buttons (e.g. paddles) create independent HID transitions
    // while standard buttons remain mapped. Add one held extra input.
    c=Single(lag);
    for(auto& ev:c.h[0])ev.second.push_back(60);
    c.hEdges[0]=0;r=Evaluate(c);
    put(16,"unmapped held paddle: recover standard channel",Exact(r,0,0)&&r.pairs[0].UniqueButtons()==1);
    // 1 ms press/release pulses missed entirely by a coarser observer:
    // missing signal is not proof of a different controller.
    c=Single(lag);c.h[0].clear();c.hEdges[0]=0;
    put(17,"short pulses absent from observer: no fabricated pair",Unique(Evaluate(c))==0);
    // Hat diagonals and a shared chord. Disjoint up/right series identify
    // both channels; a shared simultaneous diagonal alone cannot.
    c=Single(lag);
    for(auto& ev:c.x[0])if(!ev.second.empty())ev.second={1,8};
    for(auto& ev:c.h[0])if(!ev.second.empty())ev.second={41,42};
    r=Evaluate(c);
    put(18,"diagonal hat only: refuse unique direction binding",Exact(r,0,0)&&r.pairs[0].UniqueButtons()==0);
    // Null-hat and signed range cases from HID logical-domain handling.
    double normalized=0;
    put(19,"hat null / signed 16-bit / invalid range boundaries",
        analog::HatNeutral(8,0,7,true)&&!analog::HatNeutral(7,0,7,true)&&
        !analog::HatNeutral(8,0,7,false)&&analog::SignedValue(0x8000,16,true)==-32768&&
        analog::Normalize(32767,-32768,32767,normalized)&&normalized==1.0&&
        !analog::Normalize(256,0,255,normalized));
    return a;
}
}

#pragma once
#include "hid_replay.h"
#include <array>
namespace timeline {
// Test harness only. Synthetic IDs are ground truth for checking the
// engine; they are not an identity algorithm or actual OS device IDs.
constexpr unsigned Runs=100, Checks=16;
struct Device {bool present=false, xinput=false, bluetooth=false;};
struct Model {
    std::array<Device,6> devices{};
    std::array<int,4> slots{{-1,-1,-1,-1}};
    correlation::AdaptiveGate gate;
    uint64_t now=0,epoch=0;
    bool confirming=false,capturing=false;
    unsigned cancelled=0;
    std::array<int,4> candidate{{-1,-1,-1,-1}};
    unsigned candidateMask=0;
    unsigned Mask()const{
        unsigned mask=0;for(unsigned i=0;i<devices.size();++i)if(devices[i].present)mask|=1u<<i;
        return mask;
    }
    std::array<int,4> Inventory()const{
        std::array<int,4> result{{-1,-1,-1,-1}};unsigned n=0;
        // Abstract policy: Bluetooth before USB, then fixed synthetic ID.
        // Does NOT execute or emulate exact Linux bluetooth_priority code.
        for(int pass=0;pass<2;++pass)for(unsigned i=0;i<devices.size();++i)
            if(devices[i].present&&devices[i].xinput&&devices[i].bluetooth==(pass==0)&&n<4)result[n++]=int(i);
        return result;
    }
    void Change(unsigned id,Device state,uint64_t t){
        now=t;devices.at(id)=state;
        if(capturing){++cancelled;capturing=false;}
        gate.Change(t);confirming=false;slots.fill(-1);
    }
    bool Advance(uint64_t t){
        now=t;if(!gate.Due(t))return false;
        const auto inv=Inventory();const auto mask=Mask();
        if(!confirming||candidate!=inv||candidateMask!=mask){
            candidate=inv;candidateMask=mask;confirming=true;gate.ConfirmLater(t);return false;
        }
        slots=inv;gate.Clear();confirming=false;++epoch;return true;
    }
    bool Settle(){
        if(!gate.pending)return false;
        if(Advance(gate.until))return false;
        if(Advance(gate.until-1))return false;
        return Advance(gate.until);
    }
    bool Begin(){if(gate.pending||!epoch||capturing)return false;capturing=true;return true;}
    bool Accept(uint64_t token)const{return capturing&&!gate.pending&&token==epoch;}
    void End(){capturing=false;}
};
inline replay::Capture Capture(const Model& m,unsigned salt,int active=-1,bool duplicate=false){
    using namespace replay;
    replay::Capture c;c.xEdges.fill(0);
    // Reverse enumeration order deliberately; identity cannot be inferred
    // from the HID index. Each device has a disjoint temporal pattern.
    for(int id=int(m.devices.size())-1;id>=0;--id){
        if(!m.devices[id].present)continue;
        const bool emit=active<0||id==active;
        StateChanges hid;
        const unsigned offset=unsigned(id)*8000;
        if(emit)hid=Pattern(offset+5+salt%75,uint16_t(20+id*2),uint16_t(21+id*2));
        c.h.push_back(hid);c.hEdges.push_back(emit?24:0);
        if(emit)for(unsigned s=0;s<m.slots.size();++s)if(m.slots[s]==id){
            c.x[s]=Pattern(offset,4096,8192);c.xEdges[s]=24;
        }
        if(duplicate&&emit){c.h.push_back(hid);c.hEdges.push_back(24);}
    }
    return c;
}
inline bool Associations(const Model& m,unsigned salt){
    const auto r=replay::Evaluate(Capture(m,salt));
    if(!r.valid||!r.countsAgree)return false;
    unsigned expected=0,actual=0;for(int id:m.slots)if(id>=0)++expected;
    for(const auto& p:r.pairs){
        if(!p.unique||p.slot>=4||m.slots[p.slot]<0||p.UniqueButtons()!=2)return false;
        size_t index=0;
        for(int id=int(m.devices.size())-1;id>m.slots[p.slot];--id)if(m.devices[id].present)++index;
        if(p.hid!=index||p.aggregate.pairs!=24)return false;
        ++actual;
    }
    return actual==expected;
}
inline const char* Label(unsigned n){
    static const char* const names[]={"two USB devices settle","initial two-way correlation","BT arrival cancels capture",
      "capture and old epoch blocked during settling","BT HID-only before XInput exposure","late XInput exposure invalidates epoch",
      "BT-priority reassignment after two snapshots","three-device correlation after reassignment","disconnect invalidates old capture",
      "USB slots restored","reconnect burst resets quiet interval","six HID devices / four XInput slots",
      "overflow device HID-only activity","identical simultaneous HID candidates rejected","missing HID stream cannot correlate",
      "out-of-order and bounded report rejection"};
    return names[n];
}
inline std::array<bool,Checks> Exercise(unsigned seed,std::ostringstream* trace=nullptr){
    using namespace replay;
    Model m;std::array<bool,Checks> ok{};
    const Device usb{true,true,false},bt{true,true,true},hidOnly{true,false,true},absent{};
    uint64_t t=1000+seed%300;
    m.Change(0,usb,t);m.Change(1,usb,t+20);
    ok[0]=m.Settle()&&m.slots==std::array<int,4>{{0,1,-1,-1}};
    ok[1]=Associations(m,seed);
    const bool began=m.Begin();const uint64_t old=m.epoch;
    m.Change(2,hidOnly,m.now+100+seed%80);
    ok[2]=began&&m.cancelled==1&&!m.capturing;
    ok[3]=!m.Begin()&&!m.Accept(old)&&!m.Advance(m.gate.until-1);
    const bool hidSettled=m.Settle();
    auto r=Evaluate(Capture(m,seed,2));
    ok[4]=hidSettled&&r.valid&&r.countsAgree&&r.pairs.empty()&&r.activity.size()==3&&r.activity[0]==Activity::HidOnly;
    const bool beforePromotion=m.Begin();const auto previous=m.epoch;
    m.Change(2,bt,m.now+100);
    ok[5]=beforePromotion&&m.cancelled==2&&!m.Accept(previous)&&!m.Begin();
    ok[6]=m.Settle()&&m.epoch>previous&&m.slots==std::array<int,4>{{2,0,1,-1}};
    ok[7]=Associations(m,seed);
    const bool beforeRemoval=m.Begin();const auto prior=m.epoch;
    m.Change(2,absent,m.now+50);
    ok[8]=beforeRemoval&&m.cancelled==3&&!m.Accept(prior)&&!m.Begin();
    ok[9]=m.Settle()&&m.slots==std::array<int,4>{{0,1,-1,-1}}&&Associations(m,seed);
    m.Change(2,bt,m.now+10);
    const auto oldDue=m.gate.until;
    m.Change(2,absent,m.now+10);m.Change(2,bt,m.now+10);
    const bool delayed=m.gate.until>oldDue&&!m.Advance(oldDue);
    const bool firstSnapshot=!m.Advance(m.gate.until)&&m.confirming;
    // A further topology event arrives between the two inventory snapshots.
    m.Change(3,usb,m.now+20);
    ok[10]=delayed&&firstSnapshot&&!m.confirming&&!m.Begin()&&m.Settle();
    m.Change(4,usb,m.now+20);m.Change(5,bt,m.now+20);
    ok[11]=m.Settle()&&m.Mask()==63&&m.slots==std::array<int,4>{{2,5,0,1}}&&Associations(m,seed);
    r=Evaluate(Capture(m,seed,4));
    ok[12]=r.valid&&r.countsAgree&&r.pairs.empty()&&r.activity.size()==6&&r.activity[1]==Activity::HidOnly;
    r=Evaluate(Capture(m,seed,2,true));
    unsigned candidates=0;bool unique=false;
    for(const auto& p:r.pairs){if(p.slot==0)++candidates;unique=unique||p.unique;}
    ok[13]=r.valid&&r.countsAgree&&candidates==2&&!unique;
    auto lost=Capture(m,seed,2); // all HID reports lost, XInput still active
    for(auto& h:lost.h)h.clear();for(auto& n:lost.hEdges)n=0;
    r=Evaluate(lost);ok[14]=r.valid&&r.countsAgree&&r.pairs.empty();
    StateChanges out;
    bool bounded=Add(out,100,{1})&&!Add(out,99,{});
    for(unsigned i=1;i<MaxEdges;++i)bounded=bounded&&Add(out,100+i,i%2?ButtonState{}:ButtonState{1});
    ok[15]=bounded&&!Add(out,100+MaxEdges,{})&&out.size()==MaxEdges;
    if(trace)*trace<<" final epoch="<<m.epoch<<" cancelled="<<m.cancelled<<" final slots="<<m.slots[0]<<","<<m.slots[1]<<","<<m.slots[2]<<","<<m.slots[3];
    return ok;
}
}

#include "../tools/hid_correlation.h"
#include "../tools/hid_detailed_correlation.h"
#include "../tools/hid_analog.h"
#include <cassert>
#include <cstdio>
using namespace correlation;
Trace Sequence(uint64_t shift=0){
    Trace t;for(unsigned i=0;i<10;++i)assert(Append(t,1000+i*350+shift,i%2==0));return t;
}
int main(){
    const auto a=Sequence(),b=Sequence(35),c=Sequence(250);
    assert(!Compare({},{}).qualifies);
    assert(Compare(a,b).qualifies&&Compare(a,b).coverage==100);
    assert(!Compare(a,c).qualifies);
    auto partial=b;partial.erase(partial.begin());
    assert(Compare(a,partial).qualifies&&Compare(a,partial).coverage==90);
    auto shortTrace=b;shortTrace.resize(4);
    assert(!Compare(a,shortTrace).qualifies);
    auto inverse=b;for(auto& x:inverse)x.pressed=!x.pressed;
    assert(!Compare(a,inverse).qualifies);
    assert(Select(a,{b,c}).index==0);
    assert(Select(a,{b,b}).index==-1&&Select(a,{b,b}).candidates==2);
    assert(Select(a,{c}).index==-1);
    Trace bounded;for(size_t i=0;i<MaxEdges;++i)assert(Append(bounded,i,true));
    assert(!Append(bounded,MaxEdges,true)&&bounded.size()==MaxEdges);
    assert(SameModel({0x45e,0x28e},{0x45e,0x28e}));
    assert(!SameModel({0,0},{0,0}));
    assert(!SameModel({0x45e,0x28e},{0x45e,0xb13}));
    auto pairs=AllPairs({a,c,{},{}},{b,Sequence(250)});
    assert(pairs.size()==2&&pairs[0].unique&&pairs[1].unique);
    pairs=AllPairs({a,a},{b});
    assert(pairs.size()==2&&!pairs[0].unique&&!pairs[1].unique);
    pairs=AllPairs({a},{b,b});
    assert(pairs.size()==2&&!pairs[0].unique&&!pairs[1].unique);
    assert(AllPairs({{},{}},{{},{}}).empty());
    // Unrelated continuously held button produces no edges and cannot veto another slot.
    pairs=AllPairs({{},a},{b,{}});
    assert(pairs.size()==1&&pairs[0].slot==1&&pairs[0].unique);
    assert(SameRevision({0x45e,0x28e,0x114},{0x45e,0x28e,0x114}));
    assert(!SameRevision({0x45e,0x28e,0x114},{0x45e,0x28e,0x1130}));
    assert(!SameRevision({0x45e,0x28e,0},{0x45e,0x28e,0}));
    assert(ObservedSyntheticPattern(L"0001FFFFFFFF028E045E"));
    assert(!ObservedSyntheticPattern(L"ABC123"));
    assert(!ObservedSyntheticPattern(L"0001ffffffff028e045g"));
    QuietGate gate; assert(!gate.Due(10000));
    gate.Change(100);assert(!gate.Due(849));gate.Change(500);
    assert(!gate.Due(1249)&&gate.Due(1250));gate.Clear();assert(!gate.Due(2000));
    // Learn an arbitrary usage from transitions, including a held unrelated button.
    StateChanges sx{{900,{16}}},sh{{900,{9}}};
    for(unsigned i=0;i<10;++i){
        sx.push_back({1000+i*350,i%2==0?ButtonState{16,4096}:ButtonState{16}});
        sh.push_back({1020+i*350,i%2==0?ButtonState{7,9}:ButtonState{9}});
    }
    Channels cx,ch;assert(BuildChannels(sx,cx)&&BuildChannels(sh,ch));
    auto bp=ButtonPairs(cx,ch);
    assert(bp.size()==1&&bp[0].unique&&bp[0].x==4096&&bp[0].h==7);
    auto dp=DetailedPairs({{}},{{}},{cx},{ch});
    assert(dp.size()==1&&dp[0].unique&&dp[0].UniqueButtons()==1&&!dp[0].aggregate.qualifies);
    dp=DetailedPairs({{},{}},{{}},{cx,cx},{ch});
    assert(dp.size()==2&&!dp[0].unique&&!dp[1].unique);
    Channels chord=ch;chord.push_back({8,ch[0].edges});
    bp=ButtonPairs(cx,chord);assert(bp.size()==2&&!bp[0].unique&&!bp[1].unique);
    dp=DetailedPairs({{}},{{}},{cx},{chord});assert(dp.size()==1&&!dp[0].unique);
    assert(HidActivity({},0,10,false)==Activity::HidOnly);
    assert(HidActivity({},0,10,true)==Activity::Unmatched);
    assert(HidActivity({},0,0,false)==Activity::Idle);
    AdaptiveGate ag;ag.Change(100);assert(!ag.Due(849)&&ag.Due(850));
    ag.Change(200);assert(ag.Delay()==1000&&!ag.Due(1199)&&ag.Due(1200));
    for(unsigned i=0;i<20;++i)ag.Change(300);
    assert(ag.Delay()==3000);ag.ConfirmLater(3300);assert(!ag.Due(3799)&&ag.Due(3800));ag.Clear();
    assert(!ag.pending&&ag.Delay()==750);
    std::vector<Observation> history;for(unsigned i=0;i<40;++i)Remember(history,{i,0,L"path",L"",90,1});
    assert(history.size()==32&&history.front().epoch==8&&history.back().epoch==39);
    // Regression shapes from the physical 0.2.0 session (synthetic timing,
    // not replay of identifying device paths or real hardware).
    for(unsigned n:{16u,28u}){
        Trace x,h;for(unsigned i=0;i<n;++i)Append(x,1000+i*350,i%2==0);
        h=x;h.erase(h.begin());
        auto r=DetailedPairs({x,{}},{h,{}},{{},{}},{{},{}});
        assert(r.size()==1&&!r[0].unique&&r[0].temporalUnique&&r[0].confidence==Confidence::Possible&&r[0].aggregate.pairs==n-1);
        assert(r[0].aggregate.coverage==(n==16?93u:96u));
    }
    Trace hidOnly;for(unsigned i=0;i<38;++i)Append(hidOnly,1000+i*250,i%2==0);
    assert(DetailedPairs({{},{},{},{}},{hidOnly},{{},{},{},{}},{{}}).empty());
    assert(HidActivity({},0,hidOnly.size(),false)==Activity::HidOnly);
    assert(analog::SignedValue(0xff,8,true)==-1);
    assert(analog::SignedValue(0x8000,16,true)==-32768);
    assert(analog::SignedValue(0xffffffff,32,false)==4294967295LL);
    double norm=0;assert(analog::Normalize(0,0,255,norm)&&norm==-1);
    assert(analog::Normalize(255,0,255,norm)&&norm==1);
    assert(!analog::Normalize(256,0,255,norm)&&!analog::Normalize(0,1,1,norm));
    assert(analog::LogicalMaximum(0,-1,32)==4294967295LL);
    assert(analog::LogicalMaximum(-32768,32767,16)==32767);
    assert(analog::HatNeutral(0,1,8,true));
    assert(!analog::HatNeutral(1,1,8,true));
    assert(!analog::HatNeutral(0,1,8,false));
    analog::Axis gradual;gradual.Set(0,0,0);assert(!gradual.DetectMotion());
    gradual.Set(0.06,0,20);assert(!gradual.DetectMotion());
    gradual.Set(0.13,0,40);assert(gradual.DetectMotion());
    gradual.valid=false;assert(!gradual.DetectMotion());
    gradual.Set(-1,0,60);assert(!gradual.DetectMotion());
    analog::Axis ax,ay,az,idle;
    for(unsigned i=0;i<80;++i){
        const double v=std::sin(double(i)*0.33);
        ax.Set(v,0,i*50);ay.Set(-v,0,i*50);az.Set(v,0,i*50);idle.Set(0,0,i*50);
        ax.Sample(i*50,i*50,false);ay.Sample(i*50,i*50,true);
        az.Sample(i*50,i*50+1000,true);idle.Sample(i*50,i*50,false);
    }
    auto ae=analog::Compare(ax,ay);assert(ae.qualifies&&ae.inverted);
    assert(!analog::Compare(ax,idle).qualifies&&!analog::Compare(ax,az).qualifies);
    std::array<analog::Axis,6> xa{};xa[0]=ax;
    auto ac=analog::Candidates(xa,{ay});assert(ac.size()==1&&ac[0].unique);
    ac=analog::Candidates(xa,{ay,ay});assert(ac.size()==2&&!ac[0].unique&&!ac[1].unique);
    Trace fast,late;for(unsigned i=0;i<24;++i){Append(fast,100+i*2,i%2==0);Append(late,201+i*2,i%2==0);}
    assert(!Compare(fast,late).qualifies&&Compare(fast,late).timingAmbiguous);
    assert(!Compare(fast,fast).qualifies&&Compare(fast,fast).timingAmbiguous);
    std::puts("Analog signed decoding, normalization, stale samples, inversion and ambiguity passed.");
    std::puts("Physical report regression shapes: 15/16, 27/28, 38 HID-only passed.");
    std::puts("Individual buttons, chord ambiguity, HID-only activity, adaptive settle and bounded history passed.");
    std::puts("All-slot mutual uniqueness, held idle source, revision and topology debounce passed.");
    std::puts("Correlation: timing, polarity, missing baseline, ambiguity, idle, bounds and model hints passed.");
}

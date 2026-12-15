#include "../tools/hid_replay.h"
#include <cassert>
#include <iostream>
int main(){
    using namespace replay;
    auto n=Evaluate(Simulate(0).captures[0]);assert(n.valid&&n.countsAgree&&n.pairs.size()==1&&n.pairs[0].unique&&n.pairs[0].aggregate.coverage==100&&n.pairs[0].UniqueButtons()==2);
    auto h=Evaluate(Simulate(1).captures[0]);assert(h.pairs.empty()&&h.activity[0]==Activity::HidOnly);
    auto d=Evaluate(Simulate(2).captures[0]);assert(d.pairs.size()==2&&!d.pairs[0].unique&&!d.pairs[1].unique);
    auto s=Simulate(3);assert(s.cancelled==1&&s.captures.size()==2&&Evaluate(s.captures[1]).pairs[0].slot==1);
    auto gone=Simulate(4);assert(gone.empty==1&&gone.cancelled==1&&gone.captures.size()==1);
    auto held=Evaluate(Simulate(5).captures[0]);
    assert(held.pairs.size()==1&&held.pairs[0].unique&&held.pairs[0].UniqueButtons()==2&&!held.pairs[0].aggregate.qualifies);
    std::ostringstream fixture;fixture<<"========== 0 | CAPTURE RESULT ==========\n";
    auto c=Simulate(0).captures[0];
    fixture<<"XInput 0: connected | edges 24\n";
    for(auto& e:c.x[0])fixture<<"  X event +"<<e.first<<"ms mask=0x"<<std::hex<<(e.second.empty()?0:e.second[0])<<std::dec<<"\n";
    for(int i=1;i<4;++i)fixture<<"XInput "<<i<<": not available | edges 0\n";
    fixture<<"HID #1 controller | VID/PID 045e:028e\n  Button decoder: supported | edges 24\n";
    for(auto& e:c.h[0]){fixture<<"  HID event +"<<e.first<<"ms usages:";if(!e.second.empty())fixture<<" "<<e.second[0];fixture<<"\n";}
    fixture<<"Session log is saved beside this executable.\n";
    fixture<<"========== 1 | SESSION CLOSED ==========\n  HID event +500ms usages: 1\n"
           <<"========== 2 | PARTIAL CAPTURE RESULT ==========\n"
           <<"========== 3 | CAPTURE CANCELLED ==========\n"
           <<"========== 4 | SETTLED INVENTORY ==========\nINVENTORY COUNTS: XInput 0 / HID 0 (not necessarily one-to-one)\n";
    std::istringstream in(fixture.str());s=Parse(in);
    assert(s.captures.size()==1&&s.partial==1&&s.cancelled==1&&s.empty==1);
    n=Evaluate(s.captures[0]);assert(n.countsAgree&&n.pairs.size()==1&&n.pairs[0].aggregate.pairs==24);
    std::istringstream bad("========== 0 | CAPTURE RESULT ==========\n  X event +0ms mask=0x1000\n");
    assert(!Evaluate(Parse(bad).captures[0]).valid);
    c.xEdges[0]=2;auto invalid=Evaluate(c);assert(!invalid.countsAgree);
    assert(!invalid.pairs.empty()&&!invalid.pairs[0].unique&&invalid.pairs[0].confidence==Confidence::Invalid);
    // Relative button transition times from the 0.4.0 physical capture;
    // no timestamps, device paths, identifiers or other session data.
    const unsigned xt[]={53,189,508,689,1129,1288,2688,2833,3189,3354,3689,3889,4389,4549,4889,5089,5409,5628,6089,6269,6569,6768,7029,7283};
    const unsigned ht[]={0,180,503,673,1116,1283,2670,2833,3180,3354,3673,3883,4380,4547,4883,5079,5399,5610,6073,6267,6563,6756,7020,7273};
    c=Capture{};c.xEdges.fill(0);c.xEdges[0]=24;c.h.resize(1);c.hEdges={24};
    for(unsigned i=0;i<24;++i){
        Add(c.x[0],xt[i],i%2?ButtonState{}:ButtonState{uint16_t(i<12?4096:8192)});
        Add(c.h[0],ht[i],i%2?ButtonState{}:ButtonState{uint16_t(i<12?1:2)});
    }
    n=Evaluate(c);assert(n.countsAgree&&n.pairs.size()==1&&n.pairs[0].aggregate.pairs==24&&n.pairs[0].UniqueButtons()==2);
    assert(n.pairs[0].buttons[0].evidence.pairs==11&&n.pairs[0].buttons[1].evidence.pairs==12);
    std::istringstream truncated("========== 0 | CAPTURE RESULT ==========\nXInput 0: connected | edges 0\n");
    assert(!Evaluate(Parse(truncated).captures[0]).valid);
    std::cout<<"Anonymized 0.4.0 physical button timing regression: 24/24 aggregate and 11/12 per-button evidence passed.\n";
    std::istringstream huge(std::string(MaxBytes+1,'x'));assert(Parse(huge).invalid);
    std::cout<<"Offline synthetic scenarios, replay parser, bounds, partial exclusion and count validation passed.\n";
}

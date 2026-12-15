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
    assert(Evaluate(Simulate(5).captures[0]).pairs[0].unique);
    std::ostringstream fixture;fixture<<"========== 0 | CAPTURE RESULT ==========\n";
    auto c=Simulate(0).captures[0];
    fixture<<"XInput 0: connected | edges 24\n";
    for(auto& e:c.x[0])fixture<<"  X event +"<<e.first<<"ms mask=0x"<<std::hex<<(e.second.empty()?0:e.second[0])<<std::dec<<"\n";
    for(int i=1;i<4;++i)fixture<<"XInput "<<i<<": not available | edges 0\n";
    fixture<<"HID #1 controller | VID/PID 045e:028e\n  Button decoder: supported | edges 24\n";
    for(auto& e:c.h[0]){fixture<<"  HID event +"<<e.first<<"ms usages:";if(!e.second.empty())fixture<<" "<<e.second[0];fixture<<"\n";}
    fixture<<"========== 1 | SESSION CLOSED ==========\n  HID event +500ms usages: 1\n"
           <<"========== 2 | PARTIAL CAPTURE RESULT ==========\n"
           <<"========== 3 | CAPTURE CANCELLED ==========\n"
           <<"========== 4 | SETTLED INVENTORY ==========\nINVENTORY COUNTS: XInput 0 / HID 0 (not necessarily one-to-one)\n";
    std::istringstream in(fixture.str());s=Parse(in);
    assert(s.captures.size()==1&&s.partial==1&&s.cancelled==1&&s.empty==1);
    n=Evaluate(s.captures[0]);assert(n.countsAgree&&n.pairs.size()==1&&n.pairs[0].aggregate.pairs==24);
    std::istringstream bad("========== 0 | CAPTURE RESULT ==========\n  X event +0ms mask=0x1000\n");
    assert(!Evaluate(Parse(bad).captures[0]).valid);
    c.xEdges[0]=2;assert(!Evaluate(c).countsAgree);
    std::istringstream huge(std::string(MaxBytes+1,'x'));assert(Parse(huge).invalid);
    std::cout<<"Offline synthetic scenarios, replay parser, bounds, partial exclusion and count validation passed.\n";
}

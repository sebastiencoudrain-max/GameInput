#include "../../unified/xinput_diagnostics.hpp"
#include <cstdlib>
#include <iostream>

using unified::XInputDiagnostics;
void check(bool value,const char* why){if(!value){std::cerr<<"FAIL "<<why<<"\n";std::exit(1);}}
int main(){
    XInputDiagnostics d(0,1167);
    d.record(0,0,10);d.record(0,31,20);d.record(0,31,50);d.record(0,1167,60);
    d.record(0,31,80);d.record(0,31,90);d.record(0,31,100);
    const auto& s=d.slots()[0];const auto& error=s.entries[2];
    check(error.code==31&&error.count==5&&error.firstUs==20&&error.lastUs==100&&error.longestRun==3&&error.longestSpanUs==30,"counter, run and observed span");
    check(s.entries[0].count==1&&s.entries[1].count==1&&d.newAnomaly(),"normal codes reserved, anomaly pending");
    d.reported();d.record(0,31,110);check(!d.newAnomaly(),"known code not new");
    d.missing(0);d.record(0,31,120);check(s.missing==1&&s.run==1&&d.newAnomaly(),"missing function separate, interrupts run");
    for(unsigned i=100;i<120;++i)d.record(0,i,130+i);
    check(s.overflow==13&&s.entries[0].count==1&&s.entries[1].count==1,"bounded overflow preserves normal counts");
    d.record(1,31,500);d.record(4,31,500);
    check(d.slots()[1].entries[2].count==1&&s.entries[2].count==7,"isolated logical slots");
    std::cout<<"bounded XInput diagnostic counters PASS\n";
}

#include "../../../tools/test_center/topology_view.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace topology_view;
    Journal j;
    assert(j.Get(0).shown==State::Unknown);
    assert(j.Observe(0,State::Absent,10) && j.Count()==0);
    assert(j.Observe(0,State::Present,20) && j.Count()==1);
    assert(!j.Observe(0,State::Present,21) && j.Count()==1);
    assert(j.Newest(0).kind==Kind::Connected);
    assert(j.Observe(0,State::Error,30) && j.Get(0).confirmed==State::Present);
    assert(j.Newest(0).kind==Kind::Error);
    assert(j.Observe(0,State::Present,40) && j.Newest(0).kind==Kind::Recovered);
    assert(j.Get(0).reconnects==0);
    assert(j.Observe(0,State::Absent,50) && j.Newest(0).kind==Kind::Disconnected);
    assert(j.Observe(0,State::Present,60) && j.Newest(0).kind==Kind::Reconnected);
    assert(j.Get(0).reconnects==1 && j.Get(0).connections==2);
    // XInput0 and GameInput #1 are independent; never implicitly correlated.
    assert(j.Observe(4,State::Present,61) && j.Get(4).reconnects==0);
    assert(j.Get(0).reconnects==1);
    assert(!j.Observe(20,State::Present,62));
    for(unsigned n=0;n<1000;++n)
    {
        j.Observe(4,State::Absent,100+2*n);
        j.Observe(4,State::Present,101+2*n);
    }
    assert(j.Count()==Journal::Capacity && j.Get(4).reconnects==1000);
    assert(j.Newest(0).time==2099 && j.Newest(0).kind==Kind::Reconnected);
    assert(j.Newest(63).time==2036 && j.Newest(63).kind==Kind::Disconnected);
    const auto total=j.Total();
    const auto rev=j.Revision();
    j.ClearEvents();
    assert(j.Count()==0 && j.Total()==total && j.Revision()>rev);
    assert(j.Get(4).shown==State::Present && j.Get(4).reconnects==1000);
    std::puts("Test Center journal: independent inventories, reconnects, error recovery, ring wrap and clear passed.");
}

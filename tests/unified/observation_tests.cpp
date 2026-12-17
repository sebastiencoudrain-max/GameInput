#include "../../unified/observation.hpp"
#include "../../backends/sdl3/sdl3_poc/history.hpp"
#include <cstdlib>
#include <cstdio>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"observation FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)
int main(){
    using unified::Observation;
    Observation a,b;
    gi_sdl::History<int> history;
    CHECK(!a.permitsTemporal(0));
    CHECK(history.append({1,1,1,1,1000,{}},1));
    CHECK(history.append({2,2,1,2,1001,{}},2));
    a.confirm(1000);b.confirm(1001);
    a.invalidate();b.invalidate();
    a.confirm(1000000); // unchanged state, genuinely observed this poll
    CHECK(a.permitsTemporal(1000001)&&history.atOrBefore(1000001,1)->snapshot.timestamp==1000);
    CHECK(!b.permitsTemporal(1000001)); // another fresh pad must not refresh B
    CHECK(b.permitsTemporal(1001)&&history.atOrBefore(1001,2)->value==2);
    a.invalidate();
    CHECK(a.permitsTemporal(1000000)&&!a.permitsTemporal(1000001));
    CHECK(history.atOrBefore(1000001,1)); // journal alone is insufficient
    Observation replacement;replacement.confirm(2000000);
    CHECK(replacement.permitsTemporal(2000010)&&!a.permitsTemporal(2000010));
    a.confirm(3000000);a.invalidate();a.confirm(2999999);a.invalidate();
    CHECK(a.permitsTemporal(3000000)&&!a.permitsTemporal(3000001));
    using unified::ObservationNotice;
    Observation gap;gap.confirm(10);CHECK(gap.diagnose(10).notice==ObservationNotice::none);
    gap.invalidate();CHECK(gap.diagnose(20).notice==ObservationNotice::none);
    CHECK(gap.diagnose(2000019).notice==ObservationNotice::none);
    const auto warning=gap.diagnose(2000020);
    CHECK(warning.notice==ObservationNotice::unavailable&&warning.durationUs==2000000);
    CHECK(gap.diagnose(5000000).notice==ObservationNotice::none);
    CHECK(!gap.permitsTemporal(5000000));
    gap.confirm(5000010);const auto recovery=gap.diagnose(5000010);
    CHECK(recovery.notice==ObservationNotice::recovered&&recovery.durationUs==4999990);
    CHECK(gap.diagnose(5000010).notice==ObservationNotice::none&&gap.permitsTemporal(5000010));
    gap.invalidate();CHECK(gap.diagnose(5000100).notice==ObservationNotice::none);
    gap.confirm(5000110);CHECK(gap.diagnose(5000110).notice==ObservationNotice::none);
    gap.invalidate();gap.diagnose(6000000);
    CHECK(gap.diagnose(8000000).notice==ObservationNotice::unavailable);
    std::puts("Temporal observation policy: unchanged sample, partial frame, retired generation and historical access PASS");
}

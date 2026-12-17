#include "../../../tools/guided_probe_v1/probe_v1_logic.h"
#include <cstdio>
static int failures = 0;
#define CHECK(c) do{ if(!(c)){ std::fprintf(stderr,"FAIL %s:%d %s\n",__FILE__,__LINE__,#c); ++failures; } }while(0)
using namespace guided_v1;
int main()
{
    CHECK(interfaceStep(true) == Verdict::Pass && interfaceStep(false) == Verdict::Fail);
    // No controller: never a failure, even if the operation "failed".
    CHECK(deviceStep(false, false) == Verdict::Skip && deviceStep(false, true) == Verdict::Skip);
    CHECK(deviceStep(true, true) == Verdict::Pass && deviceStep(true, false) == Verdict::Fail);
    // A broken factory is distinguished from a missing device.
    CHECK(interfaceStep(false) != deviceStep(false, false));
    CHECK(factoryOrdinal(true, true, true) == Verdict::Pass);
    CHECK(factoryOrdinal(true, true, false) == Verdict::Fail);
    CHECK(factoryOrdinal(true, false, false) == Verdict::Fail);
    CHECK(factoryOrdinal(false, true, false) == Verdict::Fail);
    CHECK(dependency(true, Verdict::Pass) == Verdict::Pass && dependency(false, Verdict::Pass) == Verdict::Skip);
    Tally t;
    CHECK(exitCode(t, false, false) == 0);
    t.add(Verdict::Skip); t.add(Verdict::Info); CHECK(exitCode(t, false, false) == 0);
    t.add(Verdict::Fail); CHECK(exitCode(t, false, false) == 3);
    CHECK(exitCode(t, true, false) == 1 && exitCode(t, true, true) == 2);
    CHECK(std::string(skipReason(false, true)) == "no_device");
    CHECK(std::string(skipReason(true, false)) == "dependency");
    CHECK(std::string(skipReason(false, false)) == "dependency");
    CHECK(std::string(skipReason(true, true)).empty());
    std::puts(failures ? "FAILED" : "probe_v1_logic_tests: PASS");
    return failures ? 1 : 0;
}

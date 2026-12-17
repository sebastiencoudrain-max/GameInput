#include "../../../tools/guided_probe_v1/probe_v1_logic.h"
#include "../../../tools/guided_probe_v1/arrival_book.h"
#include <atomic>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>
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
    // Arrival classification.
    auto cls = [](Expect e, bool reg, bool tok, bool arr, bool rd) { return classifyArrival(e, reg, tok, arr, rd); };
    CHECK(cls(Expect::Unknown, true, true, false, false).verdict == Verdict::Skip);
    CHECK(std::string(cls(Expect::Unknown, true, true, false, false).reason) == "no_device_unconfirmed");
    CHECK(cls(Expect::Present, true, true, false, false).verdict == Verdict::Fail);
    CHECK(cls(Expect::Absent, true, true, false, false).verdict == Verdict::Pass);
    CHECK(cls(Expect::Absent, true, true, true, false).verdict == Verdict::Fail);
    CHECK(cls(Expect::Unknown, true, true, true, false).verdict == Verdict::Pass);
    CHECK(cls(Expect::Unknown, true, true, false, true).verdict == Verdict::Fail);   // façade inconsistent
    CHECK(std::string(cls(Expect::Absent, true, true, false, true).reason) == "reading_without_arrival");
    CHECK(cls(Expect::Unknown, false, true, true, false).verdict == Verdict::Fail);  // register failed
    CHECK(cls(Expect::Unknown, true, false, true, false).verdict == Verdict::Fail);  // null token
    // Exit codes.
    { Tally z; CHECK(exitCode(z, false, false, true, false) == 4 && exitCode(z, false, false, false, true) == 5);
      CHECK(exitCode(z, false, true, true, true) == 2 && exitCode(z, true, false, true, true) == 1); }

    // ArrivalBook with a fake COM-like device: reference counting and concurrency.
    struct Fake { std::atomic<int> refs{0}; std::atomic<int> adds{0}; void AddRef() { ++refs; ++adds; } void Release() { --refs; } };
    {
        ArrivalBook<Fake> book; Fake a, b;
        CHECK(book.snapshot().count == 0 && book.snapshot().device == nullptr);
        book.onArrival(&a, 1, 0, 7, false);                 // disconnected: no reference
        CHECK(a.refs == 0 && book.snapshot().device == nullptr && book.snapshot().count == 1);
        book.onArrival(&a, 1, 0, 7, true);                  // first connected: retained
        CHECK(a.refs == 1 && book.snapshot().device == &a);
        book.onArrival(&b, 1, 0, 8, true);                  // second: not retained
        CHECK(b.refs == 0 && book.snapshot().device == &a && book.snapshot().count == 3 && book.snapshot().thread == 8);
        book.onArrival(nullptr, 1, 0, 9, true);             // null ignored
        CHECK(book.snapshot().count == 3);
        book.releaseRetained(); CHECK(a.refs == 0 && book.snapshot().device == nullptr);
        book.releaseRetained(); CHECK(a.refs == 0);          // idempotent, no double release
    }
    {
        // Late asynchronous arrival after the first snapshot was empty: the retained
        // reference must still be released by the book, never leaked.
        ArrivalBook<Fake> book; Fake a;
        CHECK(book.snapshot().device == nullptr);
        std::thread late([&] { book.onArrival(&a, 1, 0, 1, true); });
        late.join();
        CHECK(a.refs == 1 && book.snapshot().device == &a);
        book.releaseRetained(); CHECK(a.refs == 0);
    }
    {
        // Many concurrent connected arrivals of different devices: exactly one retained.
        ArrivalBook<Fake> book; std::vector<Fake> devs(16); std::vector<std::thread> ts;
        for (auto& d : devs) ts.emplace_back([&] { for (int i = 0; i < 200; ++i) book.onArrival(&d, 1, 0, 1, true); });
        for (auto& t : ts) t.join();
        int held = 0; for (auto& d : devs) held += d.refs;
        CHECK(held == 1 && book.snapshot().count == 16u * 200u && book.snapshot().device != nullptr);
        book.releaseRetained();
        held = 0; for (auto& d : devs) held += d.refs;
        CHECK(held == 0);
    }
    std::puts(failures ? "FAILED" : "probe_v1_logic_tests: PASS");
    return failures ? 1 : 0;
}

#include "../../tools/test_center/unified_log_report.hpp"
#include <sstream>
#include <cstdlib>
#include <cstdio>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"log report FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)
int main(){
    std::string source="10 [tid=2] runtime_info schema=1 arch=x64 wine=1 build=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa worker_poll_ms=8\r\n"
        "11 [tid=2] GameInput unified 1.0.0 requested=hybrid priority=xinput,sdl3 fallback=0\r\n"
        "12 [tid=2] backend selected=hybrid attempts=1\r\n"
        "13 [tid=2] rumble requested=pulse effective=pulse pulse_ms=250\r\n"
        "14 [tid=2] heartbeat devices=3 final=0\r\n"
        "15 [tid=2] api_gap name=device_battery_state count=3 final=0\r\n"
        "16 [tid=2] api_gap name=device_battery_state count=19 final=1\r\n"
        "17 [tid=2] api_gap name=private_user_token count=4 final=1\r\n"
        "18 [tid=2] correlation rejections ambiguous_edges=2 evidence_only=1 final=1\r\n"
        "19 [tid=2] session_poll samples=40 poll_max_us=300 final=1\r\n"
        "20 [tid=2] adjacent direction=next quiet_current_end=9 final=1\r\n"
        "21 [tid=2] session_output queued=10 drained=8 final=1\r\n"
        "22 [tid=2] heartbeat devices=2 final=1\r\n"
        "22 [tid=2] dispatcher created api=v0 ordinal=1 queued_work=0 callbacks=owner_thread\r\n"
        "22 [tid=2] focus policy=0x00000001 requests=1 mode=honor seen_foreground=1 background=0 background_transitions=2 background_ms=1250 final=1\r\n"
        "22 [tid=2] dispatcher created_v0=1 created_v1=0 create_failures=0 dispatch_calls=480 wait_handles=1 wait_failures=0 queued_work=0 callbacks=owner_thread final=1\r\n"
        "23 [tid=2] arbitrary path=C:/Users/Secret serial=SECRET\r\n";
    source+=std::string(5000,'x')+"\n24 [tid=2] api_gap name=device_battery_state count=999";
    std::istringstream input(source);compat::LogSummary parsed;CHECK(compat::readLog(input,parsed));
    const auto report=parsed.render("testimony","batocera");
    CHECK(report.find("dll_version=1.0.0\n")!=std::string::npos&&report.find("distribution=batocera\n")!=std::string::npos);
    CHECK(report.find("platform=wine\n")!=std::string::npos&&report.find("pads=2\n")!=std::string::npos&&report.find("final_report=1\n")!=std::string::npos);
    CHECK(report.find("api_gap.device_battery_state=19\n")!=std::string::npos&&report.find("adjacent.next_quiet_current_end=9\n")!=std::string::npos);
    CHECK(report.find("focus.requests=1\n")!=std::string::npos&&report.find("focus.background_transitions=2\n")!=std::string::npos&&report.find("focus.background_ms=1250\n")!=std::string::npos);
    CHECK(report.find("dispatcher.created_v0=1\n")!=std::string::npos&&report.find("dispatcher.dispatch_calls=480\n")!=std::string::npos&&report.find("dispatcher.wait_handles=1\n")!=std::string::npos);
    CHECK(report.find("poll.poll_max_us=300\n")!=std::string::npos&&report.find("output.drained=8\n")!=std::string::npos);
    CHECK(report.find("private_user")==std::string::npos&&report.find("SECRET")==std::string::npos&&report.find("[tid=")==std::string::npos&&report.find("999")==std::string::npos);
    CHECK(parsed.render("bad","batocera").empty());
    std::istringstream invalid("no log\n");compat::LogSummary bad;CHECK(!compat::readLog(invalid,bad));
    std::puts("Unified log public summary: strict selection, malformed/truncated records, bounds PASS");
}

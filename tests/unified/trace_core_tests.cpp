// Exercise the real trace core with an injected memory sink.
// Exerce le cœur réel du journal (trace_core.hpp) avec un puits mémoire.
#include "../../unified/trace_core.hpp"
#include "../../unified/trace_reports.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"trace core FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)

struct MemorySink {
    std::string data;           // protégé par le verrou de TraceCore (write n'est appelé que sous lui)
    bool fail=false,partial=false;
    unsigned calls=0;
    bool write(const char* p,std::size_t n,std::size_t* written) noexcept {
        ++calls;
        if(partial){*written=n/2;data.append(p,*written);return false;}
        if(fail){*written=0;return false;}
        data.append(p,n);*written=n;return true;
    }
    std::uint64_t now() noexcept {return 42;}
    unsigned long thread() noexcept {return 7;}
};
using Trace=unified::TraceCore<MemorySink>;

static std::vector<std::string> lines(const std::string& s){
    std::vector<std::string> out;std::size_t start=0;
    for(std::size_t i;(i=s.find("\r\n",start))!=std::string::npos;start=i+2)out.push_back(s.substr(start,i-start));
    CHECK(start==s.size()); // aucune ligne tronquée
    return out;
}

int main(){
    {   // Format exact, identique à 0.1.0.
        MemorySink sink;Trace trace(sink);
        trace.line("heartbeat devices=%u reads=%llu final=%u",2u,18446744073709551615ull,1u);
        CHECK(sink.data=="42 [tid=7] heartbeat devices=2 reads=18446744073709551615 final=1\r\n");
        CHECK(trace.bytes()==sink.data.size());
    }
    {   // Exact production report serializers, all widths and final flags.
        MemorySink sink;Trace trace(sink);
        const auto emit=[&](const char* fmt,auto... args){trace.line(fmt,args...);};
        using namespace unified;
        traceAdjacentReport(emit,"next",{1,2,3,4,5,6,UINT64_MAX},true);
        traceApiReport(emit,{1,2,3,4,5,6,7,8},false);
        traceHistoryWindowReport(emit,512,1,UINT64_MAX,true);
        traceHistoryDeviceReport(emit,{2,3,4,5,6,7,true,false},true);
        traceHeartbeatReport(emit,{1,512,UINT64_MAX,2,3,4,5,6,7,8},false);
        const auto all=lines(sink.data);
        CHECK(all.size()==5);
        CHECK(all[0]=="42 [tid=7] adjacent direction=next retained_found=1 retained_end=2 quiet_current_end=3 current_other_filter=4 current_previous=5 current_unavailable=6 unknown_reference=18446744073709551615 final=1");
        CHECK(all[1]=="42 [tid=7] api_reads core_current=1 core_current_global=2 core_next=3 core_previous=4 core_temporal=5 v1_current=6 v1_next=7 v1_previous=8 final=0");
        CHECK(all[2]=="42 [tid=7] history_window size=512 capacity=512 oldest_order=1 newest_order=18446744073709551615 final=1");
        CHECK(all[3]=="42 [tid=7] history_device id=2 epoch=3 sequence=4 latest_order=5 age_ms=6 retained=7 latest_in_ring=1 readable=0 final=1");
        CHECK(all[4]=="42 [tid=7] heartbeat devices=1 history=512 reads=18446744073709551615 errors=2 no_reading=3 legacy_errors=5 old_reference=4 missing_device=5 stale_frame=6 other=7 partial_frames=8 final=0");
    }
    {   // Ligne trop longue : rejetée et comptée, jamais tronquée.
        MemorySink sink;Trace trace(sink);
        const std::string big(Trace::messageCapacity,'x');
        trace.line("%s",big.c_str());
        CHECK(sink.data.empty()&&trace.droppedLong()==1);
    }
    {   // Plafond injecté : dernier octet sous la limite, marqueur unique, plus rien ensuite.
        MemorySink sink;Trace trace(sink,1024);
        for(int i=0;i<200;++i)trace.line("line=%03d padding=%s",i,"................................");
        CHECK(trace.capped());
        CHECK(sink.data.size()<=1024);
        const auto all=lines(sink.data);
        CHECK(all.back().find("trace_limit_reached bytes=")!=std::string::npos);
        CHECK(all.back().find("limit=1024")!=std::string::npos);
        unsigned markers=0;for(const auto& l:all)if(l.find("trace_limit_reached")!=std::string::npos)++markers;
        CHECK(markers==1);
        const auto before=sink.calls;trace.line("after cap");CHECK(sink.calls==before);
    }
    {   // Échec du puits : compteur, une seule tentative de marqueur, pas de boucle.
        MemorySink sink;Trace trace(sink);
        sink.fail=true;
        trace.line("a");trace.line("b");trace.line("c");
        CHECK(trace.writeFailures()==4); // a + marqueur + b + c
        CHECK(sink.calls==4);
        sink.fail=false;trace.line("d");
        CHECK(sink.data=="42 [tid=7] d\r\n"); // reprise sans second marqueur
    }
    {   // Partial transfer accounts for bytes and terminates the trace safely.
        MemorySink sink;Trace trace(sink,1024);
        sink.partial=true;trace.line("partial");
        CHECK(trace.writeFailures()==1&&trace.bytes()==sink.data.size()&&sink.data.size()>0);
        const auto before=sink.calls; sink.partial=false;trace.line("after incomplete record");
        CHECK(sink.calls==before&&trace.bytes()<=1024);
    }
    {   // Concurrence : aucune ligne entrelacée (TSan dans la CI).
        MemorySink sink;Trace trace(sink);
        std::vector<std::thread> threads;
        for(unsigned t=0;t<8;++t)threads.emplace_back([&,t]{for(unsigned i=0;i<5000;++i)trace.line("thread=%u i=%u",t,i);});
        for(auto& th:threads)th.join();
        const auto all=lines(sink.data);
        CHECK(all.size()==40000);
        for(const auto& l:all)CHECK(l.rfind("42 [tid=7] thread=",0)==0);
        CHECK(trace.bytes()==sink.data.size());
    }
    std::puts("trace core tests OK");
}

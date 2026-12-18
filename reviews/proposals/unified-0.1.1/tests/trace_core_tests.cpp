// PROPOSITION 0.1.1 — destination prévue : tests/unified/trace_core_tests.cpp
// Exerce le cœur réel du journal (trace_core.hpp) avec un puits mémoire.
#include "trace_core.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"trace core FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)

struct MemorySink {
    std::string data;           // protégé par le verrou de TraceCore (write n'est appelé que sous lui)
    bool fail=false;
    unsigned calls=0;
    bool write(const char* p,std::size_t n,std::size_t* written) noexcept {
        ++calls;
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

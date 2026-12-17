#include "../../../backends/xinput/integration/game_logger.h"
#include <cassert>
#include <cstdio>
#include <thread>
#include <set>
#include <stdexcept>
struct TestSink : AixLog::Sink {
    std::set<std::string> seen;
    bool valid=true;
    TestSink():Sink(AixLog::Severity::info){}
    void log(const AixLog::Metadata& m,const std::string& message) override{
        if(m.severity!=AixLog::Severity::info || !m.function || m.function.name!="test" ||
           !m.timestamp || !seen.insert(message).second)valid=false;
    }
};
struct BrokenSink : AixLog::Sink {
    BrokenSink():Sink(AixLog::Severity::info){}
    void log(const AixLog::Metadata&,const std::string&) override{throw std::runtime_error("test sink");}
};
int main(){
    auto* original=std::clog.rdbuf();
    auto sink=std::make_shared<TestSink>();
    game_logging::Logger logger(AixLog::Severity::info,{std::make_shared<BrokenSink>(),sink});
    bool formatted=false;
    logger.Write(AixLog::Severity::debug,"test","test",1,[&](std::ostream& out){formatted=true;out<<"ignored";});
    assert(!formatted);
    for(unsigned batch=0;batch<32;++batch){
        std::thread threads[8];
        for(unsigned t=0;t<8;++t)threads[t]=std::thread([&,t]{
            for(unsigned i=0;i<32;++i)logger.Write(AixLog::Severity::info,"test","test",1,[&](std::ostream& out){
                out<<batch<<":"<<t<<":"<<i;
            });
        });
        for(auto& thread:threads)thread.join();
    }
    assert(sink->valid&&sink->seen.size()==8192);
    assert(std::clog.rdbuf()==original);
    std::puts("8192 concurrent records, 256 thread lifetimes, severity and sink failure isolation passed.");
}

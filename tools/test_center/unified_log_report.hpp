#pragma once
// Offline, allowlisted summarizer for one unified runtime journal. Never copies
// raw lines, paths, timestamps, thread IDs, device IDs or input values.
#include "compat_report.hpp"
#include "../../unified/api_gaps.hpp"
#include <array>
#include <istream>
#include <limits>
#include <string_view>
namespace compat {
inline bool begins(std::string_view s,std::string_view prefix) noexcept {return s.substr(0,prefix.size())==prefix;}
inline bool digits(std::string_view s) noexcept {return !s.empty()&&std::all_of(s.begin(),s.end(),[](char c){return c>='0'&&c<='9';});}
inline std::string_view payload(std::string_view line) noexcept {
    const auto start=line.find(" [tid=");if(start==std::string_view::npos||!digits(line.substr(0,start)))return {};
    const auto end=line.find("] ",start+6);if(end==std::string_view::npos||!digits(line.substr(start+6,end-start-6)))return {};
    return line.substr(end+2);
}
inline std::string_view field(std::string_view message,std::string_view key) noexcept {
    while(!message.empty()){
        const auto end=message.find(' ');const auto word=message.substr(0,end);
        if(word.size()>key.size()&&word.substr(0,key.size())==key&&word[key.size()]=='=')return word.substr(key.size()+1);
        if(end==std::string_view::npos)break;
        message.remove_prefix(end+1);
    }return {};
}
class LogSummary {
    std::map<std::string,std::string> latest_;
    bool recognized_=false;
    void accept(const std::string& key,std::string_view value){
        if(value.empty()||value.size()>64)return;
        Report check;
        if(check.set(key,std::string(value)))latest_[key]=std::string(value);
    }
    template<std::size_t N> void counters(std::string_view m,const char* prefix,const char* const (&keys)[N]){
        for(const auto* key:keys)accept(std::string(prefix)+key,field(m,key));
    }
public:
    void line(std::string_view raw){
        if(!raw.empty()&&raw.back()=='\r')raw.remove_suffix(1);
        auto m=payload(raw);
        if(begins(m,"GameInput unified ")){
            auto v=m.substr(18);v=v.substr(0,v.find(' '));accept("dll_version",v);
            recognized_=latest_.count("dll_version")!=0;
        }else if(begins(m,"runtime_info ")){
            accept("arch",field(m,"arch"));accept("build",field(m,"build"));
            const auto wine=field(m,"wine");if(wine=="1")accept("platform","wine");else if(wine=="0")accept("platform","windows");
        }else if(begins(m,"backend selected=")){accept("backend",field(m,"selected"));}
        else if(begins(m,"rumble requested=")){accept("rumble_mode",field(m,"effective"));}
        else if(begins(m,"heartbeat ")){accept("pads",field(m,"devices"));const auto f=field(m,"final");if(f=="0"||f=="1")accept("final_report",f);}
        else if(begins(m,"api_gap ")){
            const auto name=field(m,"name");
            for(unsigned i=0;i<unified::ApiGapCounters::size;++i)if(name==unified::apiGapName(static_cast<unified::ApiGap>(i))){
                accept("api_gap."+std::string(name),field(m,"count"));break;}
        }else if(begins(m,"correlation rejections ")){
            const char* const keys[]={"unmatched_edges","ambiguous_edges","competing_pairs","revoked_pairs","expired_pairs","fail_closed_scans","overflow_resets"};counters(m,"correlation.",keys);
        }else if(begins(m,"session_poll ")){
            const char* const keys[]={"samples","complete","partial","failed","poll_avg_us","poll_max_us","interval_avg_us","interval_max_us","interval_ge_50ms","clock_regressions"};counters(m,"poll.",keys);
        }else if(begins(m,"session_output ")){
            const char* const keys[]={"queued","coalesced","denied","drained","expired","rejected","errors"};counters(m,"output.",keys);
        }else if(begins(m,"focus policy=")){
            const char* const keys[]={"requests","seen_foreground","background","background_transitions","background_ms"};counters(m,"focus.",keys);
        }else if(begins(m,"dispatcher created_v0=")){
            const char* const keys[]={"created_v0","created_v1","create_failures","dispatch_calls","wait_handles","wait_failures"};counters(m,"dispatcher.",keys);
        }else if(begins(m,"trace_health ")){
            const char* const keys[]={"bytes","dropped_long","write_failures"};counters(m,"trace.",keys);
        }else if(begins(m,"adjacent ")){
            const auto dir=field(m,"direction");
            if(dir=="next"||dir=="previous"){
                const char* const keys[]={"retained_found","retained_end","quiet_current_end","current_other_filter","current_previous","current_unavailable","unknown_reference"};
                const auto prefix="adjacent."+std::string(dir)+"_";counters(m,prefix.c_str(),keys);
            }
        }
    }
    bool recognized()const noexcept{return recognized_;}
    std::string render(std::string_view evidence,std::string_view distribution)const{
        Report report;if(!recognized_||!report.set("schema",1)||!report.set("evidence",std::string(evidence))||
            !report.set("distribution",std::string(distribution)))return {};
        for(const auto& item:latest_)if(!report.set(item.first,item.second))return {}; // never silently truncate a report
        return report.render();
    }
};
// Bounded in memory even on malformed lines. Files over the production maximum
// are refused by the CLI. This routine refuses read failures, ignores overlong
// records and does not interpret incomplete final records.
inline bool readLog(std::istream& stream,LogSummary& summary){
    std::array<char,4096> line{};
    constexpr std::uint64_t maxBytes=1024ull*1024ull*1024ull;
    std::uint64_t total=0;
    while(stream.good()){
        stream.getline(line.data(),static_cast<std::streamsize>(line.size()));
        const auto n=stream.gcount();if(n<0)return false;
        total+=static_cast<std::uint64_t>(n);if(total>maxBytes||stream.bad())return false;
        if(stream.eof())break; // last record lacks newline, not reliable
        if(stream.fail()){
            stream.clear();stream.ignore(static_cast<std::streamsize>(maxBytes-total),'\n');
            total+=static_cast<std::uint64_t>(stream.gcount());if(total>=maxBytes||stream.bad())return false;
            continue;
        }
        if(n>0)summary.line(std::string_view(line.data(),static_cast<std::size_t>(n-1)));
    }
    return !stream.bad()&&summary.recognized();
}
}

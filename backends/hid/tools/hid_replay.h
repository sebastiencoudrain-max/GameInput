#pragma once
#include "hid_detailed_correlation.h"
#include <sstream>
#include <istream>
#include <limits>
namespace replay {
using namespace correlation;
constexpr size_t MaxDevices=128,MaxCaptures=128,MaxBytes=8*1024*1024;
struct Capture {
    std::array<StateChanges,4> x;
    std::vector<StateChanges> h;
    std::array<int,4> xEdges{{-1,-1,-1,-1}};
    std::vector<int> hEdges;
    bool invalid=false,hasFooter=false;
};
struct Session {
    std::vector<Capture> captures;
    unsigned settled=0,empty=0,cancelled=0,partial=0,omitted=0;
    bool invalid=false;
};
inline bool Number(const std::string& s,unsigned base,uint64_t& v){
    if(s.empty())return false;
    v=0;
    for(char c:s){
        unsigned n=c>='0'&&c<='9'?unsigned(c-'0'):c>='a'&&c<='f'?unsigned(c-'a'+10):c>='A'&&c<='F'?unsigned(c-'A'+10):99;
        if(n>=base||v>((std::numeric_limits<uint64_t>::max)()-n)/base)return false;
        v=v*base+n;
    }return true;
}
inline bool AtNumber(const std::string& s,size_t p,uint64_t& v){
    if(p>=s.size())return false;
    auto e=s.find_first_not_of("0123456789",p);
    return Number(s.substr(p,e==std::string::npos?e:e-p),10,v);
}
inline bool Add(StateChanges& out,uint64_t ms,ButtonState b){
    if(out.size()>=MaxEdges||b.size()>MaxChannels||(!out.empty()&&ms<out.back().first))return false;
    std::sort(b.begin(),b.end());
    if(std::adjacent_find(b.begin(),b.end())!=b.end())return false;
    out.push_back({ms,std::move(b)});return true;
}
inline bool ReadEvent(const std::string& line,bool isX,StateChanges& states){
    const auto plus=line.find('+'),end=line.find("ms",plus);
    uint64_t ms=0;
    if(plus==std::string::npos||end==std::string::npos||!Number(line.substr(plus+1,end-plus-1),10,ms)||ms>60000)return false;
    ButtonState b;
    if(isX){
        const auto mask=line.find("mask=0x",end);
        uint64_t v=0;if(mask==std::string::npos||!Number(line.substr(mask+7),16,v)||v>65535)return false;
        b=MaskState(static_cast<uint16_t>(v));
    }else{
        const auto p=line.find("usages:",end);
        if(p==std::string::npos)return false;
        std::istringstream ss(line.substr(p+7));std::string tok;
        while(ss>>tok){uint64_t u=0;if(!Number(tok,10,u)||!u||u>65535||b.size()>=MaxChannels)return false;b.push_back(static_cast<uint16_t>(u));}
    }
    return Add(states,ms,std::move(b));
}
inline Session Parse(std::istream& in){
    Session s;Capture c;bool reading=false,settled=false;int slot=-1,device=-1;
    auto finish=[&](){
        if(!reading)return;
        if(!c.hasFooter)c.invalid=true;
        if(s.captures.size()>=MaxCaptures)++s.omitted;
        else s.captures.push_back(std::move(c));
        c=Capture{};reading=false;
    };
    std::string data;char buffer[4096];
    while(in){in.read(buffer,sizeof(buffer));const auto n=in.gcount();if(n<=0)break;
        if(data.size()+size_t(n)>MaxBytes){s.invalid=true;return s;}data.append(buffer,size_t(n));}
    if(in.bad()){s.invalid=true;return s;}
    if(data.compare(0,3,"\xef\xbb\xbf")==0)data.erase(0,3);
    std::istringstream rows(data);std::string line;
    while(std::getline(rows,line)){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(line.size()>65536){s.invalid=true;return s;}
        if(line.find("========== ")==0){
            finish();slot=device=-1;
            settled=line.find(" | SETTLED INVENTORY ==========")!=std::string::npos;
            if(settled)++s.settled;
            if(line.find(" | CAPTURE CANCELLED ==========")!=std::string::npos)++s.cancelled;
            if(line.find(" | PARTIAL CAPTURE RESULT ==========")!=std::string::npos)++s.partial;
            reading=line.find(" | CAPTURE RESULT ==========")!=std::string::npos;
            continue;
        }
        if(settled&&line=="INVENTORY COUNTS: XInput 0 / HID 0 (not necessarily one-to-one)")++s.empty;
        if(!reading)continue;
        if(line.find("Session log is saved beside this executable.")==0)c.hasFooter=true;
        if(line.find("Research 0.1.")==0)c.invalid=true; // no changed-state evidence in 0.1.x
        if(line.find("Research ")==0&&line.find("partial yes")!=std::string::npos)c.invalid=true;
        if(line.find("XInput ")==0&&line.size()>8&&line[8]==':'){
            uint64_t n=0;if(!Number(line.substr(7,1),10,n)||n>3){c.invalid=true;continue;}
            slot=int(n);device=-1;
            auto p=line.rfind(" | edges ");uint64_t e=0;
            if(p!=std::string::npos&&AtNumber(line,p+9,e)&&e<=MaxEdges)c.xEdges[n]=int(e);
            continue;
        }
        if(line.find("HID #")==0&&line.find(" | VID/PID ")!=std::string::npos){
            uint64_t n=0;slot=-1;device=-1;
            if(!AtNumber(line,5,n)||n<1||n>MaxDevices){c.invalid=true;continue;}
            if(c.h.size()<n){c.h.resize(size_t(n));c.hEdges.resize(size_t(n),-1);}
            device=int(n-1);continue;
        }
        if(line.find("  Button decoder:")==0&&device>=0){
            const auto p=line.rfind(" | edges ");uint64_t e=0;
            if(p!=std::string::npos&&AtNumber(line,p+9,e)&&e<=MaxEdges)c.hEdges[device]=int(e);
        }
        if(line.find("  X event +")==0){
            if(slot<0||!ReadEvent(line,true,c.x[slot]))c.invalid=true;
        }
        if(line.find("  HID event +")==0){
            if(device<0||!ReadEvent(line,false,c.h[device]))c.invalid=true;
        }
    }
    finish();return s;
}
inline Trace Aggregate(const StateChanges& s,int expected,bool& exact){
    Trace out;
    for(size_t i=1;i<s.size();++i)
        if(s[i-1].second.empty()!=s[i].second.empty())Append(out,s[i].first,!s[i].second.empty());
    // First aggregate edge may be inferred only if recorded count agrees.
    if(!s.empty()&&expected==int(out.size())+1)out.insert(out.begin(),{s.front().first,!s.front().second.empty()});
    exact=expected>=0&&int(out.size())==expected;
    return out;
}
struct Result {
    std::vector<DetailedPair> pairs;
    std::vector<Activity> activity;
    bool countsAgree=true,valid=true;
};
inline Result Evaluate(const Capture& c){
    Result r;if(c.invalid||c.h.size()>MaxDevices||c.h.size()!=c.hEdges.size()){r.valid=false;return r;}
    std::vector<Trace> xs,hs;std::vector<Channels> xc,hc;bool xActivity=false;
    auto make=[&](const StateChanges& s,int edges,std::vector<Trace>& t,std::vector<Channels>& ch){
        bool exact=false;auto a=Aggregate(s,edges,exact);r.countsAgree=r.countsAgree&&exact;
        t.push_back(exact?std::move(a):Trace{});
        Channels channels;if(!BuildChannels(s,channels))r.valid=false;ch.push_back(std::move(channels));
    };
    for(size_t i=0;i<4;++i){make(c.x[i],c.xEdges[i],xs,xc);xActivity=xActivity||!c.x[i].empty();}
    for(size_t j=0;j<c.h.size();++j)make(c.h[j],c.hEdges[j],hs,hc);
    if(!r.valid)return r;
    r.pairs=DetailedPairs(xs,hs,xc,hc);
    if(!r.countsAgree)Invalidate(r.pairs);
    for(size_t j=0;j<c.h.size();++j)r.activity.push_back(HidActivity(r.pairs,j,c.h[j].size(),xActivity));
    return r;
}
inline const char* ActivityName(Activity a){
    switch(a){case Activity::Correlated:return "probable temporal correlation";case Activity::Ambiguous:return "ambiguous";
    case Activity::Possible:return "possible (silent HID competitor)";case Activity::Invalid:return "invalid evidence";
    case Activity::HidOnly:return "HID-only button activity";case Activity::Unmatched:return "unmatched";default:return "idle/no observed button change";}
}
inline std::string Report(const Session& s){
    std::ostringstream o;
    o<<"Research 0.4.5 | OFFLINE REPLAY (button events only; no physical API calls)\n"
      <<"Completed result blocks: "<<s.captures.size()<<" | partial skipped: "<<s.partial
      <<" | cancelled skipped: "<<s.cancelled<<" | settled inventories: "<<s.settled<<" | empty: "<<s.empty
      <<" | omitted: "<<s.omitted<<"\n";
    if(s.invalid){o<<"ERROR: input exceeds limits or cannot be read.\n";return o.str();}
    unsigned n=0;
    for(const auto& c:s.captures){
        auto r=Evaluate(c);o<<"\nCapture "<<++n<<": ";
        if(!r.valid){o<<"invalid, incomplete or unsupported evidence; skipped\n";continue;}
        o<<(r.countsAgree?"recorded aggregate counts agree":"aggregate count mismatch/missing; all candidate confidence invalidated")<<"\n";
        for(const auto& p:r.pairs)o<<"  "<<ConfidenceName(p.confidence)<<" XInput "<<p.slot<<" -> HID #"<<p.hid+1
            <<" | aggregate "<<p.aggregate.pairs<<" pairs "<<p.aggregate.coverage<<"% | unique buttons "<<p.UniqueButtons()<<"\n";
        for(size_t i=0;i<r.activity.size();++i)o<<"  HID #"<<i+1<<": "<<ActivityName(r.activity[i])<<"\n";
        if(r.pairs.empty())o<<"  No qualifying button match.\n";
    }
    o<<"\nFirst aggregate edge may be inferred from recorded count; per-button first state remains baseline.\n"
      <<"No physical identity is confirmed by timing. No analog replay, persistent identity, device recovery or actual Wine enumeration is implied.\n";
    return o.str();
}
inline StateChanges Pattern(unsigned shift,uint16_t a,uint16_t b){
    StateChanges s;for(unsigned i=0;i<24;++i)Add(s,100+shift+i*300,i%2?ButtonState{}:ButtonState{i<12?a:b});return s;
}
inline const std::array<const char*,6>& Names(){
    static const std::array<const char*,6> n{{"normal","hid-only","duplicates","reassignment","disappearance","held-button"}};return n;
}
inline Session Simulate(unsigned scenario){
    Session s;Capture c;c.xEdges.fill(0);c.h.resize(1);c.hEdges={24};c.h[0]=Pattern(20,1,2);
    c.x[0]=Pattern(0,4096,8192);c.xEdges[0]=24;s.settled=1;
    switch(scenario){
    case 1:c.x[0].clear();c.xEdges[0]=0;break;
    case 2:c.h.push_back(c.h[0]);c.hEdges.push_back(24);break;
    case 3:s.captures.push_back(c);++s.cancelled;++s.settled;
        c.x[1]=c.x[0];c.xEdges[1]=24;c.x[0].clear();c.xEdges[0]=0;break;
    case 4:s.captures.push_back(c);++s.cancelled;++s.settled;++s.empty;return s;
    case 5: // active pair has an unrelated continuously held button on each side
        for(auto& e:c.x[0])e.second.insert(e.second.begin(),16);
        for(auto& e:c.h[0])e.second.push_back(9);
        c.xEdges[0]=0;c.hEdges[0]=0;break;
    default:break;
    }
    s.captures.push_back(std::move(c));return s;
}
inline std::string SimulationReport(unsigned n){
    return std::string("SYNTHETIC SCENARIO: ")+Names().at(n)+"\n"+Report(Simulate(n));
}
}

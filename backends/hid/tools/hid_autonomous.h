#pragma once
#include "hid_replay.h"
#include "hid_analog.h"
#include "hid_catalog_tests.h"
#include "hid_timeline_tests.h"
#include "hid_adversarial.h"
#include "hid_confidence_tests.h"
#include <chrono>
#include <iomanip>
#include <cmath>
#include <numeric>
#include <functional>
namespace autonomous {
constexpr unsigned Seed=0x4252026u, Repeats=100;
constexpr unsigned GroupCount=14, TotalChecks=609+catalog::ChecksPerProfile*(catalog::Count+catalog::FamilyCount)+timeline::Runs*timeline::Checks+audit_catalog::Count+adversarial::Runs*adversarial::Cases+confidence_tests::Runs*confidence_tests::Checks;
using Progress=std::function<void(unsigned,bool)>;
inline unsigned GroupTotal(unsigned i){return i==0?6:i==7?3:i==8?catalog::Count*catalog::ChecksPerProfile:i==9?catalog::FamilyCount*catalog::ChecksPerProfile:i==10?timeline::Runs*timeline::Checks:i==11?audit_catalog::Count:i==12?adversarial::Runs*adversarial::Cases:i==13?confidence_tests::Runs*confidence_tests::Checks:Repeats;}
inline const wchar_t* GroupLabel(unsigned i){
    static const wchar_t* names[]={L"Standard scenarios",L"Transmission jitter",L"Ambiguous associations",L"HID-only activity",L"XInput reassignment",L"Analog correlation",L"Topology settling",L"Replay regression",L"SDL mapping catalogue",L"Specialist device families",L"Hotplug / topology timeline",L"All standard SDL bindings",L"Adversarial baseline audit",L"Confidence / sensitivity guards"};
    return i<GroupCount?names[i]:L"Unknown";
}
struct Suite {
    unsigned passed=0,failed=0;
    std::ostringstream body;
    std::vector<double> timings;
    void Check(const char* name,bool ok){
        if(ok)++passed;else ++failed;
        body<<(ok?"PASS ":"FAIL ")<<name<<"\n";
    }
    void Group(const char* name,unsigned good,unsigned total){
        passed+=good;failed+=total-good;
        body<<(good==total?"PASS ":"FAIL ")<<name<<" "<<good<<"/"<<total<<"\n";
    }
};
struct Report {std::string text;unsigned failures=0;};
inline unsigned Next(unsigned& seed){seed=seed*1664525u+1013904223u;return seed;}
inline Report Run(const Progress& progress={}){
    using namespace replay;
    using Clock=std::chrono::steady_clock;
    const auto start=Clock::now();
    Suite s;
    auto notify=[&](unsigned group,bool ok){if(progress)progress(group,ok);};
    s.body<<"Research 0.4.5 | AUTONOMOUS DEVELOPMENT REPORT\n"
      <<"Origin: synthetic scenarios and anonymized historical button timing; NOT physical input\n"
      <<"Architecture: "<<sizeof(void*)*8<<" bit | seed: "<<Seed<<" | repetitions per group: "<<Repeats<<"\n";
#ifdef _WIN32
    s.body<<"Build target: Windows (may run under Wine)\n";
#elif defined(__linux__)
    s.body<<"Build target: Linux native\n";
#else
    s.body<<"Build target: other\n";
#endif
    for(unsigned i=0;i<Names().size();++i){
        auto session=Simulate(i);bool ok=!session.captures.empty();
        auto r=Evaluate(session.captures.back());
        ok=ok&&r.valid&&r.countsAgree;
        unsigned unique=0;for(auto& p:r.pairs)if(p.unique)++unique;
        switch(i){
        case 0:ok=ok&&unique==1&&r.pairs[0].aggregate.coverage==100&&r.pairs[0].UniqueButtons()==2;break;
        case 1:ok=ok&&r.pairs.empty()&&r.activity.size()==1&&r.activity[0]==Activity::HidOnly;break;
        case 2:ok=ok&&r.pairs.size()==2&&unique==0;break;
        case 3:ok=ok&&session.captures.size()==2&&session.cancelled==1&&unique==1&&r.pairs[0].slot==1;break;
        case 4:ok=ok&&session.empty==1&&session.cancelled==1;break;
        case 5:ok=ok&&unique==1&&!r.pairs[0].aggregate.qualifies&&r.pairs[0].UniqueButtons()==2;break;
        }
        s.Check(Names()[i],ok);notify(0,ok);s.body<<SimulationReport(i)<<"\n";
    }
    unsigned rng=Seed,goodJitter=0,goodDup=0,goodHid=0,goodSwap=0,goodAnalog=0,goodGate=0;
    for(unsigned n=0;n<Repeats;++n){
        Capture c=Simulate(0).captures[0];
        // Non-overlapping 300ms transitions, delay 0..79ms, deterministic.
        for(size_t i=0;i<c.h[0].size();++i)c.h[0][i].first=c.x[0][i].first+Next(rng)%80;
        auto t=Clock::now();auto r=Evaluate(c);
        s.timings.push_back(std::chrono::duration<double,std::micro>(Clock::now()-t).count());
        const bool jitterOk=r.valid&&r.countsAgree&&r.pairs.size()==1&&r.pairs[0].unique&&r.pairs[0].aggregate.pairs==24;
        if(jitterOk)++goodJitter;notify(1,jitterOk);
        auto dup=c;dup.h.push_back(dup.h[0]);dup.hEdges.push_back(24);
        r=Evaluate(dup);const bool dupOk=r.valid&&r.pairs.size()==2&&!r.pairs[0].unique&&!r.pairs[1].unique;
        if(dupOk)++goodDup;notify(2,dupOk);
        auto only=c;only.x[0].clear();only.xEdges[0]=0;
        r=Evaluate(only);const bool hidOk=r.valid&&r.pairs.empty()&&r.activity.size()==1&&r.activity[0]==Activity::HidOnly;
        if(hidOk)++goodHid;notify(3,hidOk);
        unsigned slot=1+Next(rng)%3;c.x[slot]=std::move(c.x[0]);c.x[0].clear();c.xEdges[slot]=24;c.xEdges[0]=0;
        r=Evaluate(c);const bool swapOk=r.valid&&r.pairs.size()==1&&r.pairs[0].unique&&r.pairs[0].slot==slot;
        if(swapOk)++goodSwap;notify(4,swapOk);
        analog::Axis a,b,idle,stale;
        const double direction=n%2?-1:1;
        for(unsigned i=0;i<80;++i){
            const auto time=uint64_t(i)*50;
            const double v=std::sin(double(i)*0.33);
            a.Set(v,0,time);b.Set(direction*v,0,time);idle.Set(0,0,time);stale.Set(v,0,time);
            a.Sample(time,time,false);b.Sample(time,time,true);idle.Sample(time,time,false);stale.Sample(time,time+1000,true);
        }
        auto e=analog::Compare(a,b);
        const bool analogOk=e.qualifies&&e.inverted==(direction<0)&&!analog::Compare(a,idle).qualifies&&!analog::Compare(a,stale).qualifies;
        if(analogOk)++goodAnalog;notify(5,analogOk);
        AdaptiveGate g;uint64_t now=1000;
        const unsigned burst=1+Next(rng)%20;
        for(unsigned i=0;i<burst;++i){now+=20;g.Change(now);}
        auto end=now+g.Delay();
        bool ok=g.pending&&!g.Due(end-1)&&g.Due(end)&&g.Delay()<=3000;
        g.ConfirmLater(end);ok=ok&&!g.Due(end+499)&&g.Due(end+500);
        g.Clear();const bool gateOk=ok&&!g.pending;if(gateOk)++goodGate;notify(6,gateOk);
    }
    s.Group("jitter 0..79 ms",goodJitter,Repeats);
    s.Group("duplicate candidate rejection",goodDup,Repeats);
    s.Group("HID-only classification",goodHid,Repeats);
    s.Group("slot reassignment snapshots",goodSwap,Repeats);
    s.Group("analog inversion, idle and stale rejection",goodAnalog,Repeats);
    s.Group("adaptive quiet gate bursts",goodGate,Repeats);
    // Historical timing only; no identifying metadata.
    const unsigned xt[]={53,189,508,689,1129,1288,2688,2833,3189,3354,3689,3889,4389,4549,4889,5089,5409,5628,6089,6269,6569,6768,7029,7283};
    const unsigned ht[]={0,180,503,673,1116,1283,2670,2833,3180,3354,3673,3883,4380,4547,4883,5079,5399,5610,6073,6267,6563,6756,7020,7273};
    Capture physical;physical.xEdges.fill(0);physical.xEdges[0]=24;physical.h.resize(1);physical.hEdges={24};
    for(unsigned i=0;i<24;++i){
        Add(physical.x[0],xt[i],i%2?ButtonState{}:ButtonState{uint16_t(i<12?4096:8192)});
        Add(physical.h[0],ht[i],i%2?ButtonState{}:ButtonState{uint16_t(i<12?1:2)});
    }
    auto r=Evaluate(physical);
    const bool historicalOk=r.valid&&r.countsAgree&&r.pairs.size()==1&&r.pairs[0].unique&&r.pairs[0].aggregate.pairs==24&&r.pairs[0].UniqueButtons()==2;
    s.Check("historical 0.4.0 24/24 aggregate and 2 unique buttons",historicalOk);notify(7,historicalOk);
    Session hist;hist.captures.push_back(physical);s.body<<replay::Report(hist);
    std::istringstream bad("========== 0 | CAPTURE RESULT ==========\nXInput 0: connected | edges 0\n");
    auto parsed=Parse(bad);
    const bool truncatedOk=parsed.captures.size()==1&&!Evaluate(parsed.captures[0]).valid;
    s.Check("truncated replay rejected",truncatedOk);notify(7,truncatedOk);
    physical.xEdges[0]=2;const bool countOk=!Evaluate(physical).countsAgree;
    s.Check("inconsistent aggregate count rejected",countOk);notify(7,countOk);
    s.body<<"\nCATALOGUE SIMULATION: "<<catalog::Count<<" SDL mapping rows, "<<catalog::FamilyCount
          <<" specialist synthetic families, "<<catalog::ChecksPerProfile<<" checks each.\n"
          <<"Checks: schema, digital/idle, duplicate rejection, HID-only/idle, analog/absence. NOT real hardware or HID bindings.\n";
    auto profile=[&](const catalog::Profile& p,unsigned index,unsigned group){
        auto result=catalog::Exercise(p,index);unsigned good=0;
        for(bool ok:result){if(ok)++good;notify(group,ok);}
        s.passed+=good;s.failed+=unsigned(result.size())-good;
        s.body<<(good==result.size()?"PASS ":"FAIL ")<<p.name<<" | "<<p.platform<<" | "<<p.guid
              <<" | "<<good<<"/"<<result.size()<<" | digital="<<(p.x1?(p.x2?2:1):0)<<" axes="<<p.axes<<" inverted="<<p.inverted;
        if(good!=result.size()){s.body<<" | failed checks:";for(unsigned i=0;i<result.size();++i)if(!result[i])s.body<<" "<<i+1;}
        s.body<<"\n";
    };
    for(unsigned i=0;i<catalog::Count;++i)profile(catalog::Profiles[i],i,8);
    for(unsigned i=0;i<catalog::FamilyCount;++i)profile(catalog::Family(i),i,9);
    s.body<<"\nCHRONOLOGICAL TOPOLOGY SIMULATION: "<<timeline::Runs<<" runs x "<<timeline::Checks<<" checks\n"
          <<"Abstract Bluetooth-first policy, synthetic events and IDs; not execution of the real service.\n";
    std::array<unsigned,timeline::Checks> totals{};
    for(unsigned n=0;n<timeline::Runs;++n){
        const unsigned seed=Next(rng);std::ostringstream trace;
        const auto checks=timeline::Exercise(seed,&trace);
        unsigned good=0;
        for(unsigned i=0;i<checks.size();++i){
            if(checks[i]){++totals[i];++good;++s.passed;}else ++s.failed;
            notify(10,checks[i]);
        }
        s.body<<(good==checks.size()?"PASS ":"FAIL ")<<"timeline "<<n<<" seed="<<seed<<" "<<good<<"/"<<checks.size()<<trace.str()<<"\n";
        for(unsigned i=0;i<checks.size();++i)if(!checks[i])s.body<<"  FAILED "<<timeline::Label(i)<<"\n";
    }
    for(unsigned i=0;i<totals.size();++i)s.body<<"Timeline "<<timeline::Label(i)<<": "<<totals[i]<<"/"<<timeline::Runs<<"\n";
    static_assert(audit_catalog::Count==catalog::Count,"SDL row count mismatch");
    s.body<<"\nFULL STANDARD DIGITAL SDL AUDIT: "<<audit_catalog::Count<<" rows\n"
          <<"Source bindings: "<<audit_catalog::DigitalBindings<<" standard digital ("<<audit_catalog::ButtonSources
          <<" button, "<<audit_catalog::HatSources<<" hat, "<<audit_catalog::AxisSources<<" axis tokens), "
          <<audit_catalog::AxisBindings<<" axis and "<<audit_catalog::ExtraBindings<<" extra bindings inventoried; "
          <<audit_catalog::Aliases<<" identical digital source aliases.\n"
          <<"Only standard digital bindings exercised here; axes/extras counted, not full SDL or HID decoding.\n";
    unsigned digital=0,aliases=0;
    for(unsigned i=0;i<audit_catalog::Count;++i){
        unsigned d=0,a=0;const bool ok=adversarial::Catalogue(i,d,a);
        digital+=d;aliases+=a;notify(11,ok);
        if(ok)++s.passed;else ++s.failed;
        s.body<<(ok?"PASS ":"FAIL ")<<"full digital "<<catalog::Profiles[i].name<<" | "<<catalog::Profiles[i].platform
              <<" | "<<catalog::Profiles[i].guid<<" | bindings="<<d<<" aliases="<<a<<"\n";
    }
    s.body<<"Exercised digital bindings="<<digital<<" aliases="<<aliases<<"\n";
    s.body<<"\nADVERSARIAL ORACLE: "<<adversarial::Runs<<" runs x "<<adversarial::Cases<<" cases\n"
          <<"PASS in the global summary means regression/baseline agreement, NOT oracle correctness. Findings are counted separately.\n";
    std::array<unsigned,adversarial::Cases> conform{},findings{},changes{};
    unsigned unexpected=0,allFindings=0;
    for(unsigned n=0;n<adversarial::Runs;++n){
        const unsigned seed=Next(rng);const auto cases=adversarial::Exercise(seed);
        for(unsigned i=0;i<cases.size();++i){
            const auto& p=cases[i];const bool same=p.conforms==p.baseline;
            if(p.conforms)++conform[i];else{++findings[i];++allFindings;}
            if(same)++s.passed;else{++s.failed;++changes[i];++unexpected;}
            notify(12,same);
            if(!same||(!p.conforms&&n==0))s.body<<(!same?"BASELINE CHANGE ":"FINDING ")<<p.name
                <<" | seed="<<seed<<" case="<<i<<" oracle="<<(p.conforms?"conforms":"violated")<<"\n";
        }
    }
    const auto labels=adversarial::Exercise(0);
    for(unsigned i=0;i<labels.size();++i)s.body<<"Oracle "<<labels[i].name<<" | conform="<<conform[i]
        <<" findings="<<findings[i]<<" baseline changes="<<changes[i]<<"\n";
    s.body<<"ORACLE SUMMARY: cases="<<adversarial::Runs*adversarial::Cases<<" conform="
          <<adversarial::Runs*adversarial::Cases-allFindings<<" findings="<<allFindings
          <<" unexpected baseline changes="<<unexpected<<"\n";
    s.body<<"\nCONFIDENCE POLICY: "<<confidence_tests::Runs<<" runs x "<<confidence_tests::Checks<<" checks\n"
          <<"Possible and probable are diagnostic only. Strong/confirmed require a future independent identity source.\n";
    std::array<unsigned,confidence_tests::Checks> confidenceGood{};
    for(unsigned n=0;n<confidence_tests::Runs;++n){
        const unsigned seed=Next(rng);const auto checks=confidence_tests::Exercise(seed);
        for(unsigned i=0;i<checks.size();++i){
            if(checks[i]){++s.passed;++confidenceGood[i];}else{++s.failed;s.body<<"FAIL confidence "<<confidence_tests::Label(i)<<" seed="<<seed<<"\n";}
            notify(13,checks[i]);
        }
    }
    for(unsigned i=0;i<confidenceGood.size();++i)
        s.body<<"Confidence "<<confidence_tests::Label(i)<<": "<<confidenceGood[i]<<"/"<<confidence_tests::Runs<<"\n";
    s.body<<"SENSITIVITY TRADEOFF: legitimate silent-competitor and dense-stream cases are deliberately not probable.\n";
    std::sort(s.timings.begin(),s.timings.end());
    double sum=std::accumulate(s.timings.begin(),s.timings.end(),0.0);
    s.body<<std::fixed<<std::setprecision(3)<<"\nSynthetic Evaluate timing (microseconds, not input latency): mean="
          <<sum/s.timings.size()<<" median="<<s.timings[s.timings.size()/2]<<" p95="<<s.timings[(s.timings.size()*95+99)/100-1]
          <<" max="<<s.timings.back()<<"\n";
    s.body<<"Elapsed ms="<<std::chrono::duration<double,std::milli>(Clock::now()-start).count()<<"\n"
          <<"SUMMARY: passed="<<s.passed<<" failed="<<s.failed<<"\n"
          <<"LIMITATIONS: no virtual hardware, physical enumeration, real driver/service execution or real input latency.\n";
    return {s.body.str(),s.failed};
}
}

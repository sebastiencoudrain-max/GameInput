#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include <limits>
#include <string>
namespace analog {
constexpr unsigned MaxAxes=32, MaxSamples=320;
constexpr uint64_t GridMs=50, FreshMs=250;
constexpr double Motion=0.12;
inline int64_t SignedValue(uint32_t raw,unsigned bits,bool sign){
    if(!bits||bits>32)return 0;
    const uint64_t full=uint64_t(1)<<bits;
    const uint64_t v=uint64_t(raw)&(full-1);
    return sign&&(v&(full>>1))?int64_t(v)-int64_t(full):int64_t(v);
}
inline bool Normalize(int64_t raw,int64_t lo,int64_t hi,double& value){
    if(lo>=hi||raw<lo||raw>hi)return false;
    value=2.0*(double(raw)-double(lo))/(double(hi)-double(lo))-1.0;return true;
}
// HID logical limits are LONG fields even when unsigned. Recover the
// unsigned maximum only when the minimum is nonnegative.
inline int64_t LogicalMaximum(int32_t lo,int32_t hi,unsigned bits){
    if(lo>=0&&hi<0&&bits==32)return int64_t(static_cast<uint32_t>(hi));
    return hi;
}
inline bool HatNeutral(int64_t value,int64_t lo,int64_t hi,bool nullable){
    return nullable&&(value<lo||value>hi);
}
struct Range {
    bool seen=false;double low=0,high=0,first=0,last=0;
    unsigned samples=0;
    void Add(double v){
        if(!seen){seen=true;first=low=high=v;}else{low=(std::min)(low,v);high=(std::max)(high,v);}
        last=v;++samples;
    }
    bool Active()const{return seen&&high-low>=Motion;}
};
struct Point {uint64_t ms=0;double v=0;bool valid=false;};
using Trace=std::vector<Point>;
struct Axis {
    bool valid=false;double value=0;int64_t raw=0;uint64_t seenAt=0;
    bool anchorValid=false;double anchor=0;
    Range range;Trace trace;
    void Set(double v,int64_t r,uint64_t now){valid=true;value=v;raw=r;seenAt=now;}
    bool DetectMotion(){
        if(!valid){anchorValid=false;return false;}
        if(!anchorValid){anchorValid=true;anchor=value;return false;}
        if(std::abs(value-anchor)<Motion)return false;
        anchor=value;return true;
    }
    void ResetCapture(){range={};trace.clear();}
    void Sample(uint64_t ms,uint64_t now,bool fresh){
        const bool ok=valid&&(!fresh||(now>=seenAt&&now-seenAt<=FreshMs));
        if(trace.size()>=MaxSamples)return;
        trace.push_back({ms,value,ok});if(ok)range.Add(value);
    }
};
struct Evidence {unsigned samples=0,motion=0;double correlation=0,error=1;bool qualifies=false,inverted=false;};
// Same-grid adjacent differences; only pairs with motion on at least one side.
// Reject idle, insufficient travel, constant offsets and weak coverage.
// Axis matches are diagnostic hints, never authorization for device identity.
inline Evidence Compare(const Axis& a,const Axis& b){
    Evidence e;
    if(!a.range.Active()||!b.range.Active())return e;
    double dot=0,aa=0,bb=0;unsigned both=0;
    const size_t n=(std::min)(a.trace.size(),b.trace.size());
    for(size_t i=1;i<n;++i){
        const auto& p=a.trace[i-1];const auto& q=a.trace[i];
        const auto& r=b.trace[i-1];const auto& s=b.trace[i];
        if(!p.valid||!q.valid||!r.valid||!s.valid||p.ms!=r.ms||q.ms!=s.ms||
            q.ms<=p.ms||q.ms-p.ms>150)continue;
        ++e.samples;
        const double x=q.v-p.v,y=s.v-r.v;
        if(std::abs(x)<0.035&&std::abs(y)<0.035)continue;
        ++e.motion;
        if(std::abs(x)>=0.035&&std::abs(y)>=0.035)++both;
        dot+=x*y;aa+=x*x;bb+=y*y;
    }
    if(aa<=0||bb<=0||!e.motion)return e;
    e.correlation=dot/std::sqrt(aa*bb);e.inverted=e.correlation<0;
    e.error=1.0-double(both)/e.motion;
    e.qualifies=e.samples>=12&&e.motion>=8&&both>=6&&e.error<=0.35&&std::abs(e.correlation)>=0.85;
    return e;
}
struct Candidate {unsigned x=0,h=0;Evidence evidence{};bool unique=false;};
inline std::vector<Candidate> Candidates(const std::array<Axis,6>& x,const std::vector<Axis>& h){
    std::vector<Candidate> out;std::array<unsigned,6> rows{};std::vector<unsigned> cols(h.size());
    for(unsigned i=0;i<x.size();++i)for(unsigned j=0;j<h.size();++j){
        auto e=Compare(x[i],h[j]);if(e.qualifies){out.push_back({i,j,e,false});++rows[i];++cols[j];}
    }
    for(auto& c:out)c.unique=rows[c.x]==1&&cols[c.h]==1;
    return out;
}
inline const wchar_t* Name(unsigned i){
    static const wchar_t* names[]={L"LX",L"LY",L"RX",L"RY",L"LT",L"RT"};
    return i<6?names[i]:L"?";
}
}

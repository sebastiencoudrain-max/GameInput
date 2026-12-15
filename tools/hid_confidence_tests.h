#pragma once
#include "hid_adversarial.h"
namespace confidence_tests {
constexpr unsigned Runs=100,Checks=10;
inline const char* Label(unsigned n){
    static const char* names[]={
      "ordinary observed pair remains probable","silent legitimate second device downgrades, candidate retained",
      "second observed independent pad restores probable","identical active pads remain ambiguous",
      "missing true device entirely is indistinguishable; never confirmed",
      "dense legitimate press stream abstains (known sensitivity cost)",
      "contradictory counter invalidates pair and button evidence",
      "missing counter invalidates association","malformed first state rejected",
      "all-idle streams provide no association"};
    return names[n];
}
inline std::array<bool,Checks> Exercise(unsigned seed){
    using namespace replay;
    using namespace adversarial;
    std::array<bool,Checks> ok{};
    auto c=Single(seed%80);auto r=Evaluate(c);
    ok[0]=Exact(r,0,0)&&r.pairs[0].confidence==Confidence::Probable&&r.pairs[0].temporalUnique;
    c.h.push_back({});c.hEdges.push_back(0);r=Evaluate(c);
    ok[1]=r.valid&&r.pairs.size()==1&&!r.pairs[0].unique&&r.pairs[0].temporalUnique&&
          r.pairs[0].confidence==Confidence::Possible&&r.activity[0]==Activity::Possible;
    c.h[1]=Pattern(8000,20,21);c.hEdges[1]=24;c.x[1]=Pattern(8000,4096,8192);c.xEdges[1]=24;
    r=Evaluate(c);ok[2]=r.pairs.size()==2&&Unique(r)==2;
    c=Single(seed%80);c.h.push_back(c.h[0]);c.hEdges.push_back(24);r=Evaluate(c);
    ok[3]=r.pairs.size()==2&&Unique(r)==0&&r.pairs[0].confidence==Confidence::Ambiguous&&r.pairs[1].confidence==Confidence::Ambiguous;
    // Identical observations can describe a true match OR an unrelated pad
    // with an entirely absent true HID device. Neither can prove identity.
    r=Evaluate(Single(seed%80));ok[4]=r.pairs.size()==1&&r.pairs[0].confidence==Confidence::Probable;
    c=Single(0);for(unsigned i=0;i<24;++i){c.x[0][i].first=100+i*2;c.h[0][i].first=101+i*2;}
    r=Evaluate(c);ok[5]=r.valid&&r.countsAgree&&Unique(r)==0;
    c=Single(seed%80);c.hEdges[0]=0;r=Evaluate(c);
    ok[6]=!r.countsAgree&&!r.pairs.empty()&&r.pairs[0].confidence==Confidence::Invalid&&!r.pairs[0].unique&&
           r.pairs[0].UniqueButtons()==0&&r.activity[0]==Activity::Invalid;
    c=Single(seed%80);c.hEdges[0]=-1;r=Evaluate(c);
    ok[7]=!r.countsAgree&&Unique(r)==0&&!r.pairs.empty()&&r.pairs[0].confidence==Confidence::Invalid;
    c=Single(seed%80);c.h[0][0].second={7,7};r=Evaluate(c);ok[8]=!r.valid;
    c=Capture{};c.xEdges.fill(0);c.h.resize(2);c.hEdges={0,0};r=Evaluate(c);
    ok[9]=r.valid&&r.countsAgree&&r.pairs.empty()&&r.activity[0]==Activity::Idle&&r.activity[1]==Activity::Idle;
    return ok;
}
}

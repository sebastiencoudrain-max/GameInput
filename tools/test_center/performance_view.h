#pragma once
#include "latency_metrics.h"
#include <string>
#include <sstream>
#include <iomanip>

namespace performance_view {
struct Result {
    std::wstring name;
    latency::Measurements samples;
    double seconds=0;
    bool complete=false;
};
template<class Op> Result Run(const std::wstring& name,unsigned count,Op op) {
    Result r;r.name=name;
    LARGE_INTEGER frequency{},start{},end{};
    if(!QueryPerformanceFrequency(&frequency)||frequency.QuadPart<=0||
       !QueryPerformanceCounter(&start))return r;
    r.complete=latency::Measure(count,op,[]{return false;},r.samples);
    if(!QueryPerformanceCounter(&end)||end.QuadPart<=start.QuadPart)r.complete=false;
    else r.seconds=double(end.QuadPart-start.QuadPart)/frequency.QuadPart;
    return r;
}
struct Chart {
    bool available=false;
    double values[3]{};
    double scale=0;
};
inline Chart Percentiles(const Result& r,bool successful=true) {
    Chart chart;
    const auto& samples=successful?r.samples.success:r.samples.unsuccessful;
    if(!r.complete||samples.empty())return chart;
    const auto d=latency::Summarize(samples);
    chart.available=true;
    chart.values[0]=d.p50;chart.values[1]=d.p95;chart.values[2]=d.p99;
    chart.scale=d.p99;
    return chart;
}
inline int BarWidth(double value,double scale,int width) {
    if(!(value>0)||!(scale>0)||width<=0)return 0;
    if(value>=scale)return width;
    return static_cast<int>(value/scale*width+0.5);
}
inline std::wstring Format(const Result& r) {
    std::wostringstream out;
    out<<r.name<<L"\r\n";
    if(!r.complete){out<<L"Measurement failed or unavailable.\r\n";return out.str();}
    out<<std::fixed<<std::setprecision(3);
    const auto n=r.samples.success.size()+r.samples.unsuccessful.size();
    out<<L"Measured calls: "<<n<<L" | Successful: "<<r.samples.success.size()
       <<L" | Unsuccessful: "<<r.samples.unsuccessful.size()<<L"\r\n";
    if(r.seconds>0)out<<L"Batch calls/s (includes warmup and overhead): "<<n/r.seconds<<L"\r\n";
    auto row=[&](const wchar_t* name,const std::vector<double>& v){
        out<<name<<L": ";
        if(v.empty()){out<<L"No samples\r\n";return;}
        const auto d=latency::Summarize(v);
        out<<L"mean "<<d.mean<<L" | P50 "<<d.p50<<L" | P95 "<<d.p95
           <<L" | P99 "<<d.p99<<L" | max "<<d.maximum<<L" us\r\n";
    };
    row(L"Successful",r.samples.success);row(L"Unsuccessful",r.samples.unsuccessful);
    return out.str();
}
inline std::wstring Report(const std::vector<Result>& results) {
    std::wstring text=L"API PERFORMANCE | READ-ONLY\r\n"
        L"Sequential local measurements, not physical input lag or game FPS.\r\n"
        L"XInput and GameInput paths differ; logical slots are not assumed to match.\r\n"
        L"Batch rate is not hardware polling frequency.\r\n\r\n";
    for(const auto& r:results)text+=Format(r)+L"\r\n";
    return text;
}
}

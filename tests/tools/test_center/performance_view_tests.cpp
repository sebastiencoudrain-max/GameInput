#include "../../../tools/test_center/performance_view.h"
#include <cassert>
#include <cstdio>
int main(){
    performance_view::Result r;
    r.name=L"Synthetic";r.complete=true;r.seconds=2;
    r.samples.success={1,2,3,4,5};
    r.samples.unsuccessful={10,20};
    auto text=performance_view::Format(r);
    assert(text.find(L"Successful: 5")!=std::wstring::npos);
    assert(text.find(L"Unsuccessful: 2")!=std::wstring::npos);
    assert(text.find(L"P50 3.000")!=std::wstring::npos);
    assert(text.find(L"P99 5.000")!=std::wstring::npos);
    assert(text.find(L"3.500")!=std::wstring::npos);
    const auto chart=performance_view::Percentiles(r);
    assert(chart.available && chart.values[0]==3 && chart.values[1]==5 && chart.values[2]==5 && chart.scale==5);
    assert(performance_view::BarWidth(3,5,100)==60);
    assert(performance_view::BarWidth(10,5,100)==100);
    assert(performance_view::BarWidth(1,0,100)==0);
    const auto failed=performance_view::Percentiles(r,false);
    assert(failed.available && failed.values[0]==10 && failed.values[2]==20);
    r.samples.success.clear();
    assert(!performance_view::Percentiles(r).available);
    assert(performance_view::Format(r).find(L"Successful: No samples")!=std::wstring::npos);
    r.complete=false;
    assert(!performance_view::Percentiles(r,false).available);
    assert(performance_view::Format(r).find(L"failed")!=std::wstring::npos);
    auto measured=performance_view::Run(L"Mock",100,[]{return true;});
    assert(measured.complete && measured.samples.success.size()==100);
    assert(measured.samples.unsuccessful.empty());
    assert(performance_view::Report({measured}).find(L"not physical input lag")!=std::wstring::npos);
    std::puts("Performance view: counts, percentiles, missing samples and timing passed.");
}

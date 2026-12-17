#include "../../unified/selection.hpp"
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace unified;
namespace {
unsigned checks=0;
void check(bool value,const char* why){++checks;if(!value){std::cerr<<"FAIL "<<why<<"\n";std::exit(1);}}
}
int main() {
    static_assert(parseMode(L"XInput")==Mode::xinput);
    static_assert(parseMode(L" sDL3 ")==Mode::sdl3);
    static_assert(parseMode(L"Auto")==Mode::automatic);
    static_assert(parseMode(L"")==Mode::invalid);
    static_assert(parseMode(L"hybrid")==Mode::hybrid);
    static_assert(parsePriority(L" xInput , SDL3 ").first==Mode::xinput);
    static_assert(parsePriority(L"SDL3,XInput").first==Mode::sdl3);
    static_assert(!parsePriority(L"XInput,XInput").valid());
    static_assert(!parsePriority(L"XInput").valid());
    static_assert(!parsePriority(L"Auto,XInput").valid());
    static_assert(!parsePriority(L"SDL3,XInput,SDL3").valid());
    static_assert(parseFallback(L"TRUE").value());
    static_assert(!parseFallback(L" false ").value());
    static_assert(parseFallback(L"1").value());
    static_assert(!parseFallback(L"0").value());
    static_assert(!parseFallback(L"maybe").has_value());
    static_assert(boolOr(L" TRUE ",false)&&!boolOr(L"false",true));
    static_assert(!boolOr(L"maybe",false)&&boolOr(L"",true));
    static_assert(parsePulseMs(L" 1000 ")==1000&&parsePulseMs(L"1")==1);
    static_assert(parsePulseMs(L"0")==250&&parsePulseMs(L"1001")==250);
    static_assert(parsePulseMs(L"-10")==250&&parsePulseMs(L"foo")==250);
    for(const auto requested:{Mode::invalid,Mode::xinput,Mode::sdl3,Mode::automatic})
        for(const auto priority:{Priority{},Priority{Mode::xinput,Mode::sdl3},Priority{Mode::sdl3,Mode::xinput}})
            for(bool fallback:{false,true})
                for(bool xOk:{false,true})
                    for(bool sOk:{false,true}){
                        std::vector<Mode> calls;
                        auto p=makePlan(requested,priority,fallback);
                        const auto result=choose<int>(p,-9,[&](Mode candidate){
                            calls.push_back(candidate);
                            return candidate==Mode::xinput?(xOk?0:-1):(sOk?0:-2);
                        },[](int status){return status==0;});
                        check(result.attempts==calls.size(),"attempt count");
                        if(requested==Mode::invalid||(requested==Mode::automatic&&!priority.valid())){
                            check(calls.empty()&&result.status==-9&&result.selected==Mode::invalid,"invalid plan never probes");
                            continue;
                        }
                        auto first=exclusive(requested)?requested:priority.first;
                        auto firstOk=first==Mode::xinput?xOk:sOk;
                        check(!calls.empty()&&calls[0]==first,"first priority or forced mode");
                        if(firstOk){
                            check(calls.size()==1&&result.selected==first&&result.status==0,"success stops selection even with zero devices");
                        }else if(requested!=Mode::automatic||!fallback){
                            check(calls.size()==1&&result.selected==Mode::invalid,"manual or disabled fallback");
                        }else{
                            auto secondOk=priority.second==Mode::xinput?xOk:sOk;
                            check(calls.size()==2&&calls[1]==priority.second,"second attempted once");
                            check(result.selected==(secondOk?priority.second:Mode::invalid)&&
                                result.status==(secondOk?0:priority.second==Mode::xinput?-1:-2),"second result / last error");
                        }
                    }
    std::cout<<checks<<" startup selection policy checks PASS\n";
}


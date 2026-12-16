#pragma once
#include "selection.hpp"
#include <algorithm>
#include <cstdint>
#include <limits>
#include <vector>

namespace unified {
// Manual assertion of a session-local partition, not physical identity.
struct HybridConfig {
    Mode primary=Mode::xinput;
    bool manual=false;
    std::vector<std::uint32_t> excludePrimary,includeSecondary;
};
inline bool parseIds(std::wstring_view value,std::vector<std::uint32_t>& out){
    std::vector<std::uint32_t> result;
    value=trim(value);
    if(value.empty()||same(value,L"none")){out.clear();return true;}
    while(!value.empty()){
        const auto comma=value.find(L',');
        const auto part=trim(value.substr(0,comma));
        if(part.empty())return false;
        std::uint32_t id=0;
        for(auto c:part){
            if(c<L'0'||c>L'9')return false;
            const auto digit=static_cast<std::uint32_t>(c-L'0');
            if(id>(std::numeric_limits<std::uint32_t>::max()-digit)/10u)return false;
            id=id*10u+digit;
        }
        if(!id||result.size()>=16||std::find(result.begin(),result.end(),id)!=result.end())return false;
        result.push_back(id);
        if(comma==std::wstring_view::npos)break;
        value.remove_prefix(comma+1);
        if(trim(value).empty())return false;
    }
    out=std::move(result);return true;
}
inline bool validHybrid(const HybridConfig& c)noexcept{
    if(!exclusive(c.primary))return false;
    if(!c.manual)return c.excludePrimary.empty()&&c.includeSecondary.empty();
    // A partition is explicit. Never activate a secondary for an empty
    // declaration or infer pairs by equal IDs/metadata.
    return !c.includeSecondary.empty()&&c.excludePrimary.size()<=c.includeSecondary.size();
}
inline bool hasId(const std::vector<std::uint32_t>& ids,std::uint32_t id)noexcept{
    return std::find(ids.begin(),ids.end(),id)!=ids.end();
}
}

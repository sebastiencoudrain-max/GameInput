#pragma once
// GameInput 1.0: bounded public compatibility report.
// Destination prévue : tools/test_center/compat_report.h (ou unified/ si la
// DLL doit un jour produire elle-même un résumé).
//
// Rapport de compatibilité public, anonymisé et BORNÉ, destiné à la matrice
// communautaire. Principe : liste blanche. Seules des clés connues, avec des
// valeurs de forme contrôlée, peuvent entrer ; tout le reste est refusé et
// compté. Impossible d'y mettre un chemin, un nom d'utilisateur, un numéro de
// série, un nom de machine ou une ligne brute de journal.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <string_view>
#include <charconv>

namespace compat {
enum class Outcome { passed, failed, partial, not_tested };
// Niveau de preuve, à ne jamais confondre (cf. AGENTS.md).
enum class Evidence { fixture, testimony, reproduction };
inline const char* name(Outcome o) noexcept {
    return o==Outcome::passed?"passed":o==Outcome::failed?"failed":o==Outcome::partial?"partial":"not_tested";
}
inline const char* name(Evidence e) noexcept {
    return e==Evidence::fixture?"fixture":e==Evidence::testimony?"testimony":"reproduction";
}

class Report {
public:
    // maxKeySuffix covers the longest generated key, e.g. api_gap.v0_find_device_from_platform_handle (35).
    static constexpr std::size_t maxBytes=4096,maxEntries=96,maxKeySuffix=40;
private:
    enum class Kind { token, count, hex4, hex40, version, outcome };
    struct Rule { const char* key; Kind kind; bool prefix; };
    // Ordre = ordre de rendu. Les clés à préfixe acceptent un suffixe court
    // de forme [a-z0-9_]{1,40} (ex. test.rumble_stop, api_gap.v0_find_device_from_platform_handle).
    static constexpr Rule rules[]={
        {"schema",Kind::count,false},{"dll_version",Kind::version,false},{"build",Kind::hex40,false},{"evidence",Kind::token,false},
        {"arch",Kind::token,false},{"platform",Kind::token,false},{"distribution",Kind::token,false},{"backend",Kind::token,false},
        {"rumble_mode",Kind::token,false},{"pads",Kind::count,false},{"final_report",Kind::count,false},
        {"vid",Kind::hex4,true},{"pid",Kind::hex4,true},          // vid.0, pid.0 : modèle, pas l'exemplaire
        {"test.",Kind::outcome,true},{"api_gap.",Kind::count,true},
        {"adjacent.",Kind::count,true},{"xinput_error.",Kind::count,true},
        {"correlation.",Kind::count,true},{"poll.",Kind::count,true},{"output.",Kind::count,true},{"trace.",Kind::count,true},
        {"dispatcher.",Kind::count,true},{"focus.",Kind::count,true},     // 1.1 : un jeu a-t-il demandé/utilisé un dispatcher ?
    };
    static constexpr const char* platforms[]={"windows","wine","proton","unknown"};
    static constexpr const char* distributions[]={"batocera","steamos","bazzite","cachyos","nobara","chimeraos","mint","other","unknown"};
    static constexpr const char* archs[]={"x86","x64"};
    static constexpr const char* backends[]={"xinput","sdl3","hybrid","none"};
    static constexpr const char* rumbleModes[]={"pulse","held"};
    static constexpr const char* evidences[]={"fixture","testimony","reproduction"};
    std::map<std::string,std::string> values_;
    std::size_t rejected_=0;

    static bool lowerToken(std::string_view v,bool allowDot) noexcept {
        if(v.empty()||v.size()>maxKeySuffix)return false;
        return std::all_of(v.begin(),v.end(),[&](char c){
            return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-'||(allowDot&&c=='.');});
    }
    template<std::size_t N> static bool oneOf(const std::string& v,const char* const (&list)[N]) noexcept {
        return std::any_of(list,list+N,[&](const char* x){return v==x;});
    }
    static const Rule* find(const std::string& key,std::size_t* rank) noexcept {
        for(std::size_t i=0;i<sizeof(rules)/sizeof(rules[0]);++i){
            const std::string_view k=rules[i].key;
            if(!rules[i].prefix&&key==k){*rank=i;return &rules[i];}
            if(rules[i].prefix){
                const auto pos=k.size();
                const bool dotted=k.back()=='.';
                const auto prefix=pos+(dotted?0u:1u);
                if(key.size()>prefix&&std::string_view(key).substr(0,pos)==k&&(dotted||key[pos]=='.')&&lowerToken(std::string_view(key).substr(prefix),false)){*rank=i;return &rules[i];}
            }
        }
        return nullptr;
    }
    bool valid(const std::string& key,const Rule& rule,const std::string& v) const noexcept {
        switch(rule.kind){
        case Kind::count: {std::uint64_t number=0;const auto r=std::from_chars(v.data(),v.data()+v.size(),number);
            return !v.empty()&&v.size()<=20&&r.ec==std::errc{}&&r.ptr==v.data()+v.size();}
        case Kind::version: {
            // Strict numeric release identity, not a free text token.
            std::string_view text=v;
            const auto part=[&](std::uint64_t max){auto n=text.find_first_not_of("0123456789");if(n==0)return false;
                auto digits=text.substr(0,n); std::uint64_t number=0;const auto parsed=std::from_chars(digits.data(),digits.data()+digits.size(),number);
                if(parsed.ec!=std::errc{}||parsed.ptr!=digits.data()+digits.size()||number>max||(digits.size()>1&&digits.front()=='0'))return false;
                text.remove_prefix(digits.size());return true;};
            if(!part(65535)||text.empty()||text.front()!='.')return false;
            text.remove_prefix(1);
            if(!part(65535)||text.empty()||text.front()!='.')return false;
            text.remove_prefix(1);
            if(!part(65535))return false;
            if(text.empty())return true;
            if(text.substr(0,4)!="-rc.")return false;
            text.remove_prefix(4);return !text.empty()&&text.front()!='0'&&part(65534)&&text.empty();}
        case Kind::hex40:return v.size()==40&&std::all_of(v.begin(),v.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});
        case Kind::hex4: return v.size()==4&&std::all_of(v.begin(),v.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});
        case Kind::outcome: return v=="passed"||v=="failed"||v=="partial"||v=="not_tested";
        case Kind::token:
            if(key=="platform")return oneOf(v,platforms);
            if(key=="arch")return oneOf(v,archs);
            if(key=="distribution")return oneOf(v,distributions);
            if(key=="backend")return oneOf(v,backends);
            if(key=="rumble_mode")return oneOf(v,rumbleModes);
            if(key=="evidence")return oneOf(v,evidences);
            return false;
        }
        return false;
    }
    std::size_t renderedSize() const {
        std::size_t n=0;for(const auto& kv:values_)n+=kv.first.size()+kv.second.size()+2;return n;
    }
public:
    // Refuse sans exception : clé inconnue, valeur hors forme, doublon,
    // dépassement de taille ou de nombre d'entrées.
    bool set(const std::string& key,const std::string& value) {
        std::size_t rank=0;
        const Rule* rule=find(key,&rank);
        if(!rule||!valid(key,*rule,value)||values_.count(key)||values_.size()>=maxEntries||
            renderedSize()+key.size()+value.size()+2>maxBytes){++rejected_;return false;}
        values_.emplace(key,value);return true;
    }
    bool set(const std::string& key,std::uint64_t value) {return set(key,std::to_string(value));}
    bool setHex4(const std::string& key,std::uint16_t value) {
        char text[5]{};std::snprintf(text,sizeof(text),"%04x",static_cast<unsigned>(value));return set(key,std::string(text));
    }
    bool setOutcome(const std::string& test,Outcome o) {return set("test."+test,std::string(name(o)));}
    std::size_t rejected() const noexcept {return rejected_;}
    // Rendu déterministe : ordre des règles, puis ordre lexical ; "clé=valeur\n".
    std::string render() const {
        std::string out;
        for(std::size_t i=0;i<sizeof(rules)/sizeof(rules[0]);++i)
            for(const auto& kv:values_){
                std::size_t rank=0;
                if(find(kv.first,&rank)&&rank==i){out+=kv.first;out+='=';out+=kv.second;out+='\n';}
            }
        return out;
    }
};
}

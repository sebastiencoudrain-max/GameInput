#pragma once
// PROPOSITION 0.2.0 étape rc.1 (revue uniquement, non intégrée).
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
    static constexpr std::size_t maxBytes=4096,maxEntries=96,maxToken=32;
private:
    enum class Kind { token, count, hex4, outcome };
    struct Rule { const char* key; Kind kind; bool prefix; };
    // Ordre = ordre de rendu. Les clés à préfixe acceptent un suffixe court
    // de forme [a-z0-9_]{1,32} (ex. test.rumble_stop, api_gap.v0_create_dispatcher).
    static constexpr Rule rules[]={
        {"schema",Kind::count,false},{"dll_version",Kind::token,false},{"evidence",Kind::token,false},
        {"arch",Kind::token,false},{"platform",Kind::token,false},{"backend",Kind::token,false},
        {"rumble_mode",Kind::token,false},{"pads",Kind::count,false},
        {"vid",Kind::hex4,true},{"pid",Kind::hex4,true},          // vid.0, pid.0 : modèle, pas l'exemplaire
        {"test.",Kind::outcome,true},{"api_gap.",Kind::count,true},
        {"adjacent.",Kind::count,true},{"xinput_error.",Kind::count,true},
        {"correlation.",Kind::count,true},
    };
    static constexpr const char* platforms[]={"windows","wine","proton","unknown"};
    static constexpr const char* archs[]={"x86","x64"};
    static constexpr const char* backends[]={"xinput","sdl3","hybrid","none"};
    static constexpr const char* rumbleModes[]={"pulse","held"};
    static constexpr const char* evidences[]={"fixture","testimony","reproduction"};
    std::map<std::string,std::string> values_;
    std::size_t rejected_=0;

    static bool lowerToken(const std::string& v,bool allowDot) noexcept {
        if(v.empty()||v.size()>maxToken)return false;
        return std::all_of(v.begin(),v.end(),[&](char c){
            return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-'||(allowDot&&c=='.');});
    }
    template<std::size_t N> static bool oneOf(const std::string& v,const char* const (&list)[N]) noexcept {
        return std::any_of(list,list+N,[&](const char* x){return v==x;});
    }
    static const Rule* find(const std::string& key,std::size_t* rank) noexcept {
        for(std::size_t i=0;i<sizeof(rules)/sizeof(rules[0]);++i){
            const std::string k=rules[i].key;
            if(!rules[i].prefix&&key==k){*rank=i;return &rules[i];}
            if(rules[i].prefix){
                const std::string base=k.back()=='.'?k:k+".";
                if(key.size()>base.size()&&key.compare(0,base.size(),base)==0&&lowerToken(key.substr(base.size()),false)){*rank=i;return &rules[i];}
            }
        }
        return nullptr;
    }
    bool valid(const std::string& key,const Rule& rule,const std::string& v) const noexcept {
        switch(rule.kind){
        case Kind::count: return !v.empty()&&v.size()<=20&&std::all_of(v.begin(),v.end(),[](char c){return c>='0'&&c<='9';});
        case Kind::hex4: return v.size()==4&&std::all_of(v.begin(),v.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});
        case Kind::outcome: return v=="passed"||v=="failed"||v=="partial"||v=="not_tested";
        case Kind::token:
            if(key=="platform")return oneOf(v,platforms);
            if(key=="arch")return oneOf(v,archs);
            if(key=="backend")return oneOf(v,backends);
            if(key=="rumble_mode")return oneOf(v,rumbleModes);
            if(key=="evidence")return oneOf(v,evidences);
            return lowerToken(v,true); // dll_version : 0.2.0-rc.1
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

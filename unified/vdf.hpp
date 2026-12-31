// Steam Input VDF (Valve KeyValues text) parser, portable and dependency free.
//
// Planned input of the opt-in per-game mapper (not wired into the DLL yet).
// Design goals: lossless for editing (order, duplicate keys, unknown fields,
// comments and conditionals are kept), strict limits (no unbounded input), no
// file inclusion (#include / #base are ordinary keys and are never followed),
// and no value ever reaches a log. Strings are stored raw (escapes are not
// decoded) so serialize() reproduces them exactly; use unescape() to read them.
#pragma once
#include <cstddef>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace unified::vdf {

struct Limits {
    std::size_t maxBytes=4u<<20;        // whole document
    std::size_t maxDepth=64;            // nested blocks
    std::size_t maxNodes=200000;        // keys, values and blocks together
    std::size_t maxStringBytes=1u<<16;  // one key or one value
};

enum class Error {none,tooLarge,nulByte,unterminatedString,stringTooLong,unexpectedBrace,
                  missingValue,missingClose,extraClose,tooDeep,tooManyNodes,badCondition};

struct ParseError {
    Error code=Error::none;
    std::size_t line=0,column=0;  // 1-based
};

inline const char* describe(Error e) noexcept {
    switch(e){
    case Error::none:return "ok";
    case Error::tooLarge:return "document larger than the limit";
    case Error::nulByte:return "NUL byte in document";
    case Error::unterminatedString:return "unterminated quoted string";
    case Error::stringTooLong:return "string longer than the limit";
    case Error::unexpectedBrace:return "unexpected '{'";
    case Error::missingValue:return "key without value";
    case Error::missingClose:return "block not closed";
    case Error::extraClose:return "unexpected '}'";
    case Error::tooDeep:return "blocks nested deeper than the limit";
    case Error::tooManyNodes:return "more nodes than the limit";
    case Error::badCondition:return "malformed [condition]";
    }
    return "unknown";
}

struct Node {
    std::string key;                       // raw text (quotes removed, escapes kept)
    std::string value;                     // raw text, meaningful only when !block
    std::string condition;                 // "[$WIN32]" style suffix with brackets, or empty
    bool block=false;
    std::vector<std::string> comments;     // "//" lines before the node (text after the slashes)
    std::vector<Node> children;
    std::vector<std::string> tailComments; // comments before the closing brace
    std::size_t line=0;                    // 1-based line of the key
};

struct Document {
    std::vector<Node> roots;               // Valve files may hold several top-level pairs
    std::vector<std::string> tailComments;
};

namespace detail {
inline char lower(char c) noexcept {return (c>='A'&&c<='Z')?static_cast<char>(c-'A'+'a'):c;}
inline bool sameKey(std::string_view a,std::string_view b) noexcept {
    if(a.size()!=b.size())return false;
    for(std::size_t i=0;i<a.size();++i)if(lower(a[i])!=lower(b[i]))return false;
    return true;
}

class Parser {
public:
    Parser(std::string_view text,const Limits& limits):s_(text),l_(limits){}
    bool run(Document& doc,ParseError& err){
        if(s_.size()>l_.maxBytes){return fail(err,Error::tooLarge);}
        if(s_.find('\0')!=std::string_view::npos){return fail(err,Error::nulByte);}
        if(s_.size()>=3&&s_.substr(0,3)=="\xEF\xBB\xBF")p_=3;
        return list(doc.roots,doc.tailComments,0,false,err);
    }
private:
    std::string_view s_;Limits l_;std::size_t p_=0,line_=1,lineStart_=0,nodes_=0;

    bool fail(ParseError& e,Error code){e.code=code;e.line=line_;e.column=p_>=lineStart_?p_-lineStart_+1:1;return false;}
    bool eof()const noexcept{return p_>=s_.size();}
    char cur()const noexcept{return s_[p_];}
    void newline(){++line_;lineStart_=p_;}   // called after consuming '\n'
    // Skip blanks; collect "//" comments into out.
    void skip(std::vector<std::string>& out){
        for(;;){
            while(!eof()){
                const char c=cur();
                if(c=='\n'){++p_;newline();}
                else if(c==' '||c=='\t'||c=='\r')++p_;
                else break;
            }
            if(p_+1<s_.size()&&s_[p_]=='/'&&s_[p_+1]=='/'){
                p_+=2;const std::size_t b=p_;
                while(!eof()&&cur()!='\n')++p_;
                std::size_t e=p_;if(e>b&&s_[e-1]=='\r')--e;
                out.emplace_back(s_.substr(b,e-b));
                continue;
            }
            return;
        }
    }
    bool token(std::string& out,ParseError& err){
        out.clear();
        if(cur()=='"'){
            ++p_;
            for(;;){
                if(eof())return fail(err,Error::unterminatedString);
                const char c=cur();
                if(c=='"'){++p_;return true;}
                if(c=='\\'&&p_+1<s_.size()){out.push_back(c);++p_;out.push_back(cur());if(cur()=='\n'){++p_;newline();}else ++p_;}
                else{out.push_back(c);++p_;if(c=='\n')newline();}
                if(out.size()>l_.maxStringBytes)return fail(err,Error::stringTooLong);
            }
        }
        while(!eof()){
            const char c=cur();
            if(c==' '||c=='\t'||c=='\r'||c=='\n'||c=='{'||c=='}'||c=='"')break;
            out.push_back(c);if(c=='\\')out.push_back(c);   // keep the raw form a valid quoted string
            ++p_;
            if(out.size()>l_.maxStringBytes)return fail(err,Error::stringTooLong);
        }
        return true;
    }
    bool condition(std::string& out,ParseError& err){
        if(eof()||cur()!='[')return true;
        const std::size_t b=p_;
        while(!eof()&&cur()!=']'&&cur()!='\n')++p_;
        if(eof()||cur()!=']')return fail(err,Error::badCondition);
        ++p_;out.assign(s_.substr(b,p_-b));return true;
    }
    bool count(ParseError& err){return ++nodes_<=l_.maxNodes?true:fail(err,Error::tooManyNodes);}

    bool list(std::vector<Node>& out,std::vector<std::string>& tail,std::size_t depth,bool closeExpected,ParseError& err){
        std::vector<std::string> pending;
        for(;;){
            skip(pending);
            if(eof()){
                if(closeExpected)return fail(err,Error::missingClose);
                tail=std::move(pending);return true;
            }
            if(cur()=='}'){
                if(!closeExpected)return fail(err,Error::extraClose);
                ++p_;tail=std::move(pending);return true;
            }
            if(cur()=='{')return fail(err,Error::unexpectedBrace);
            if(!count(err))return false;
            Node n;n.line=line_;n.comments=std::move(pending);pending.clear();
            if(!token(n.key,err))return false;
            skip(n.comments);
            if(!condition(n.condition,err))return false;
            skip(n.comments);
            if(eof()||cur()=='}')return fail(err,Error::missingValue);
            if(cur()=='{'){
                if(depth+1>l_.maxDepth)return fail(err,Error::tooDeep);
                ++p_;n.block=true;
                if(!list(n.children,n.tailComments,depth+1,true,err))return false;
            }else{
                if(!count(err))return false;
                if(!token(n.value,err))return false;
                std::vector<std::string> ignore;
                const std::size_t save=p_,saveLine=line_,saveStart=lineStart_;
                skip(ignore);
                if(!eof()&&cur()=='['&&n.condition.empty()){if(!condition(n.condition,err))return false;}
                else{p_=save;line_=saveLine;lineStart_=saveStart;}
            }
            out.push_back(std::move(n));
        }
    }
};

inline void comment(std::string& out,const std::vector<std::string>& c,std::size_t indent){
    for(const auto& text:c){out.append(indent,'\t');out+="//";out+=text;out+='\n';}
}
inline void write(std::string& out,const std::vector<Node>& nodes,std::size_t indent){
    for(const auto& n:nodes){
        comment(out,n.comments,indent);
        out.append(indent,'\t');out+='"';out+=n.key;out+='"';
        if(!n.condition.empty()&&n.block){out+=' ';out+=n.condition;}
        if(n.block){
            out+='\n';out.append(indent,'\t');out+="{\n";
            write(out,n.children,indent+1);
            comment(out,n.tailComments,indent+1);
            out.append(indent,'\t');out+="}\n";
        }else{
            out+="\t\t\"";out+=n.value;out+='"';
            if(!n.condition.empty()){out+=' ';out+=n.condition;}
            out+='\n';
        }
    }
}
}  // namespace detail

inline bool parse(std::string_view text,Document& doc,ParseError& err,const Limits& limits=Limits{}){
    doc=Document{};err=ParseError{};
    detail::Parser p(text,limits);
    if(p.run(doc,err))return true;
    doc=Document{};return false;
}

inline std::string serialize(const Document& doc){
    std::string out;
    detail::write(out,doc.roots,0);
    detail::comment(out,doc.tailComments,0);
    return out;
}

// Decode \n \t \\ \" ; any other backslash sequence is kept as written.
inline std::string unescape(std::string_view raw){
    std::string out;out.reserve(raw.size());
    for(std::size_t i=0;i<raw.size();++i){
        if(raw[i]=='\\'&&i+1<raw.size()){
            const char c=raw[i+1];
            if(c=='n'){out+='\n';++i;continue;}
            if(c=='t'){out+='\t';++i;continue;}
            if(c=='\\'||c=='"'){out+=c;++i;continue;}
        }
        out+=raw[i];
    }
    return out;
}

// Keys compare case-insensitively (ASCII), as in Valve's KeyValues.
inline const Node* find(const std::vector<Node>& nodes,std::string_view key) noexcept {
    for(const auto& n:nodes)if(detail::sameKey(n.key,key))return &n;
    return nullptr;
}
inline std::vector<const Node*> findAll(const std::vector<Node>& nodes,std::string_view key){
    std::vector<const Node*> r;
    for(const auto& n:nodes)if(detail::sameKey(n.key,key))r.push_back(&n);
    return r;
}
// "a/b/c": first match at each level, blocks only for intermediate parts.
inline const Node* findPath(const std::vector<Node>& nodes,std::string_view path) noexcept {
    const std::vector<Node>* level=&nodes;const Node* found=nullptr;
    while(!path.empty()){
        const std::size_t cut=path.find('/');
        const std::string_view part=path.substr(0,cut);
        found=find(*level,part);
        if(!found)return nullptr;
        if(cut==std::string_view::npos)return found;
        if(!found->block)return nullptr;
        level=&found->children;path.remove_prefix(cut+1);
    }
    return found;
}

}  // namespace unified::vdf

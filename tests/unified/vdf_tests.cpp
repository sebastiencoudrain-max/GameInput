// GameInput unified 1.9 (planned): Steam Input VDF parser (portable part).
// Fixtures are synthetic: no real user profile is stored in this repository.
#include "../../unified/vdf.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"vdf FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)

using namespace unified::vdf;
namespace {
Document ok(const std::string& text,const Limits& l=Limits{}){Document d;ParseError e;CHECK(parse(text,d,e,l));CHECK(e.code==Error::none);return d;}
ParseError bad(const std::string& text,const Limits& l=Limits{}){Document d;ParseError e;CHECK(!parse(text,d,e,l));CHECK(e.code!=Error::none&&e.line>=1&&e.column>=1);CHECK(d.roots.empty());return e;}

const char* canonical=
"\"controller_mappings\"\n{\n\t\"version\"\t\t\"3\"\n\t\"title\"\t\t\"Synthetic\"\n"
"\t\"group\"\n\t{\n\t\t\"id\"\t\t\"0\"\n\t\t\"mode\"\t\t\"dpad\"\n"
"\t\t\"inputs\"\n\t\t{\n\t\t\t\"dpad_north\"\n\t\t\t{\n\t\t\t\t\"activators\"\n\t\t\t\t{\n\t\t\t\t\t\"Full_Press\"\n\t\t\t\t\t{\n\t\t\t\t\t\t\"bindings\"\n\t\t\t\t\t\t{\n\t\t\t\t\t\t\t\"binding\"\t\t\"key_press W, , \"\n\t\t\t\t\t\t}\n\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n"
"\t\"group\"\n\t{\n\t\t\"id\"\t\t\"1\"\n\t}\n}\n";
}

int main(){
    {   // Canonical text round-trips byte for byte.
        const Document d=ok(canonical);
        CHECK(serialize(d)==canonical);
        CHECK(d.roots.size()==1&&d.roots[0].block);
    }
    {   // Order, duplicates, queries, case-insensitive keys, paths.
        const Document d=ok(canonical);
        const Node& root=d.roots[0];
        CHECK(findAll(root.children,"group").size()==2);
        CHECK(findAll(root.children,"GROUP")[1]->children[0].value=="1");
        CHECK(root.children[0].key=="version"&&root.children[1].key=="title");
        const Node* binding=findPath(root.children,"group/inputs/dpad_north/activators/full_press/bindings/binding");
        CHECK(binding&&!binding->block&&binding->value=="key_press W, , ");
        CHECK(findPath(root.children,"group/mode/x")==nullptr);   // value is not a block
        CHECK(findPath(root.children,"nope")==nullptr);
        CHECK(findPath(root.children,"")==nullptr);
    }
    {   // Comments, unknown fields, conditionals, tail comments, several roots.
        const std::string text="// head\n\"a\"\t\t\"1\" [$WIN32]\n// before b\n\"b\" [$X360]\n{\n\t\"unknown_future_field\"\t\t\"keep\"\n\t// last\n}\n// end\n\"c\"\t\t\"2\"\n";
        const Document d=ok(text);
        CHECK(d.roots.size()==3);
        CHECK(d.roots[0].comments.size()==1&&d.roots[0].comments[0]==" head"&&d.roots[0].condition=="[$WIN32]");
        CHECK(d.roots[1].comments[0]==" before b"&&d.roots[1].condition=="[$X360]"&&d.roots[1].tailComments[0]==" last");
        CHECK(d.roots[2].comments[0]==" end"&&d.roots[2].value=="2");
        CHECK(serialize(d)==text);
        CHECK(d.roots[1].children[0].key=="unknown_future_field");
    }
    {   // Idempotence after the first normalisation; CRLF, BOM, unquoted tokens.
        const Document d=ok("\xEF\xBB\xBF" "root\r\n{\r\n key   value\r\n \"k2\" \"v 2\"\r\n}\r\n");
        const std::string once=serialize(d);
        CHECK(once=="\"root\"\n{\n\t\"key\"\t\t\"value\"\n\t\"k2\"\t\t\"v 2\"\n}\n");
        CHECK(serialize(ok(once))==once);
        CHECK(d.roots[0].children[1].line==4);
    }
    {   // Escapes are kept raw and decoded on request; a quoted string may span lines.
        const Document d=ok("\"k\"\t\t\"a\\\"b\\\\c\\n\\q\"\n\"m\"\t\t\"one\ntwo\"\n\"z\"\t\t\"1\"\n");
        CHECK(d.roots[0].value=="a\\\"b\\\\c\\n\\q");
        CHECK(unescape(d.roots[0].value)=="a\"b\\c\n\\q");
        CHECK(d.roots[1].value=="one\ntwo"&&d.roots[2].line==4);
        CHECK(serialize(d)=="\"k\"\t\t\"a\\\"b\\\\c\\n\\q\"\n\"m\"\t\t\"one\ntwo\"\n\"z\"\t\t\"1\"\n");
        CHECK(unescape("tail\\")=="tail\\");
    }
    {   // A backslash in an unquoted token is stored escaped so the output stays parseable.
        const Document d=ok("k \\ \\x\\ v\n");
        CHECK(d.roots.size()==2&&unescape(d.roots[0].value)=="\\"&&unescape(d.roots[1].key)=="\\x\\"&&d.roots[1].value=="v");
        CHECK(serialize(ok(serialize(d)))==serialize(d));
    }
    {   // #include / #base are plain keys: never followed.
        const Document d=ok("\"#include\"\t\t\"/etc/passwd\"\n\"#base\"\t\t\"other.vdf\"\n");
        CHECK(d.roots.size()==2&&d.roots[0].key=="#include"&&d.roots[1].value=="other.vdf");
    }
    {   // Errors report line and column and leave no partial document.
        CHECK(bad("\"a\"").code==Error::missingValue);
        CHECK(bad("\"a\"\n{").code==Error::missingClose);
        CHECK(bad("\"a\"\n{\n}\n}").code==Error::extraClose);
        CHECK(bad("{\n}").code==Error::unexpectedBrace);
        CHECK(bad("\"a\"\t\"unterminated").code==Error::unterminatedString);
        CHECK(bad("\"a\"\t\"b\" [$X").code==Error::badCondition);
        CHECK(bad(std::string("\"a\"\t\"b\0c\"",9)).code==Error::nulByte);
        const ParseError e=bad("\"a\"\t\"1\"\n\"b\"\n}\n");
        CHECK(e.code==Error::missingValue&&e.line==3);
        CHECK(bad("\"a\"\n{\n\"b\"\n}\n").code==Error::missingValue);
        for(Error code:{Error::none,Error::tooLarge,Error::nulByte,Error::unterminatedString,Error::stringTooLong,Error::unexpectedBrace,Error::missingValue,Error::missingClose,Error::extraClose,Error::tooDeep,Error::tooManyNodes,Error::badCondition})
            CHECK(describe(code)[0]!='\0');
    }
    {   // Limits.
        Limits l;l.maxBytes=16;CHECK(bad("\"abcdefgh\"\t\t\"abcdefgh\"\n",l).code==Error::tooLarge);
        l=Limits{};l.maxDepth=3;
        CHECK(bad("a{b{c{d{e x}}}}",l).code==Error::tooDeep);
        ok("a{b{c x}}",l);
        l=Limits{};l.maxNodes=5;CHECK(bad("a 1 b 2 c 3",l).code==Error::tooManyNodes);
        l=Limits{};l.maxStringBytes=4;CHECK(bad("\"abcdef\" x",l).code==Error::stringTooLong);
        CHECK(bad("abcdef x",l).code==Error::stringTooLong);
        std::string deep;for(int i=0;i<10000;++i)deep+="\"k\"{";   // default depth limit stops the recursion
        CHECK(bad(deep).code==Error::tooDeep);
    }
    {   // Deterministic mutation run: never crash, always consistent.
        std::uint64_t x=0x9E3779B97F4A7C15ull;
        auto next=[&]{x^=x<<13;x^=x>>7;x^=x<<17;return x;};
        const std::string base=canonical;
        const char alphabet[]="\"{}[]\\/\n\t \r$a1#";
        unsigned parsed=0,rejected=0;
        for(unsigned i=0;i<20000;++i){
            std::string t=base;
            const unsigned edits=1+static_cast<unsigned>(next()%4);
            for(unsigned k=0;k<edits;++k){
                const std::size_t at=static_cast<std::size_t>(next()%(t.size()+1));
                switch(next()%3){
                case 0:if(at<t.size())t.erase(at,1+static_cast<std::size_t>(next()%3));break;
                case 1:t.insert(at,1,alphabet[next()%(sizeof(alphabet)-1)]);break;
                default:if(at<t.size())t[at]=alphabet[next()%(sizeof(alphabet)-1)];break;
                }
            }
            Document d;ParseError e;
            if(parse(t,d,e)){
                ++parsed;
                const std::string s=serialize(d);
                Document d2;ParseError e2;CHECK(parse(s,d2,e2));
                CHECK(serialize(d2)==s);
            }else{++rejected;CHECK(e.code!=Error::none&&e.line>=1);}
        }
        CHECK(parsed>0&&rejected>0);
    }
    std::puts("vdf tests OK");
}

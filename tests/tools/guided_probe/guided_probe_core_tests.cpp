#include "../../../tools/guided_probe/guided_probe_core.h"
#include <cstdio>
#include <cstdlib>
static int failures = 0;
#define CHECK(c) do{ if(!(c)){ std::fprintf(stderr,"FAIL %s:%d %s\n",__FILE__,__LINE__,#c); ++failures; } }while(0)
using namespace guided;
int main()
{
    CHECK(sha256Hex("",0)=="e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(sha256Hex("abc",3)=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    const char* two="abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    CHECK(sha256Hex(two,56)=="248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    std::string million(1000000,'a');
    CHECK(sha256Hex(million.data(),million.size())=="cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    // incremental == one shot, across block boundaries
    Sha256 s; for (int i=0;i<200;++i) s.update("xyz",3);
    std::string big; for (int i=0;i<200;++i) big+="xyz";
    CHECK(s.hex()==sha256Hex(big.data(),big.size()));
    JsonLine j; j.str("a","q\"\\\n\t\x01").num("n",-5).unum("u",18446744073709551615ull).hex("h",0xAB).flag("f",true).real("r",1.5);
    CHECK(j.finish()=="{\"a\":\"q\\\"\\\\\\n\\t\\u0001\",\"n\":-5,\"u\":18446744073709551615,\"h\":\"0xAB\",\"f\":true,\"r\":1.500}");
    { JsonLine a, b, e; a.str("x","1"); b.num("y",2); a.merge(b).merge(e);
      CHECK(a.finish()=="{\"x\":\"1\",\"y\":2}");
      JsonLine c; c.merge(b); CHECK(c.finish()=="{\"y\":2}");
      JsonLine d; CHECK(d.finish()=="{}"); }
    CHECK(parseAnswer(" Oui\r\n")==Verdict::Pass);
    CHECK(parseAnswer("N")==Verdict::Fail);
    CHECK(parseAnswer("s")==Verdict::Skip);
    CHECK(parseAnswer("zzz")==Verdict::Info);
    CHECK(buttonList(0x0004|0x0200)=="A+DPadRight");
    CHECK(buttonList(0)=="none");
    Tally t; t.add(Verdict::Pass); t.add(Verdict::Fail); t.add(Verdict::Skip); t.add(Verdict::Info);
    CHECK(t.pass==1&&t.fail==1&&t.skip==1&&t.info==1);
    std::puts(failures?"FAILED":"guided_probe_core_tests: PASS");
    return failures?1:0;
}

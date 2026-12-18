// GameInput unified 1.6: [SDL3] MappingsFile helpers (portable part).
#include "../../unified/sdl_mappings.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"sdl mappings FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)

using namespace unified::sdl_mappings;

int main(){
    {   // Summary mirrors what SDL_AddGamepadMappingsFromIO keeps on Windows.
        const std::string text=
            "\xEF\xBB\xBF# Game Controller DB\r\n"
            "\r\n"
            "030000000f0d000000ee000000000000,HORIPAD mini4,a:b1,b:b2,platform:Windows,\r\n"
            "030000005E040000EA02000000007801,Xbox One S,a:b0,platform:windows,\n"
            "  03000000111100002222000000000000,Indented,a:b0,platform:Windows,\n"
            "03000000333300004444000000000000,Prefix platform,a:b0,platform:Win,\n"
            "030000000f0d000000ee000000000000,HORIPAD mini4,a:b1,b:b2,platform:Linux,\n"
            "050000005e040000e002000000000000,Xbox BT,a:b0,platform:Mac OS X,\n"
            "xinput,XInput Controller,a:b0,b:b1,platform:Windows,\n"
            "03000000aaaa0000bbbb000000000000,No platform,a:b0,\n"
            "garbage\n"
            "03000000cccc0000dddd000000000000,Unterminated,a:b0,platform:Windows\n"
            "\t# indented comment\n"
            "03000000eeee0000ffff000000000000,Last line,a:b0,platform:Windows,";
        const auto s=summarize(text);
        CHECK(s.bom);
        CHECK(s.lines==13&&s.comments==2);
        CHECK(s.windows==5);              // HORI, Xbox One S (case-insensitive), "Win" prefix (as SDL), xinput legacy, last line
        CHECK(s.otherPlatform==2&&s.noPlatform==1&&s.malformed==3);   // indented GUID, garbage, unterminated platform
        CHECK(s.guids.size()==4);         // "xinput" is not a hex GUID
        CHECK(s.guids[0]=="030000000f0d000000ee000000000000");
        CHECK(s.guids[1]=="030000005e040000ea02000000007801");   // lowercased
        CHECK(s.guids[2]=="03000000333300004444000000000000");
        CHECK(s.guids[3]=="03000000eeee0000ffff000000000000");
        CHECK(payload(text).size()==text.size()-3&&payload(text).front()=='#');
        CHECK(payload("abc")=="abc");
    }
    {   // UTF-16 detection.
        CHECK(utf16("\xFF\xFE#\0")&&utf16("\xFE\xFF\0#")&&!utf16("\xEF\xBB\xBF#")&&!utf16("#")&&!utf16(""));
    }
    {   // Empty and degenerate inputs.
        const auto empty=summarize("");
        CHECK(empty.lines==0&&empty.windows==0&&!empty.bom&&empty.guids.empty());
        const auto blank=summarize("\n\r\n   \n");
        CHECK(blank.lines==0);
        const auto bomOnly=summarize("\xEF\xBB\xBF");
        CHECK(bomOnly.bom&&bomOnly.lines==0);
    }
    {   // Source detection follows SDL: CRC always ignored, version on a second pass.
        const std::vector<std::string> guids{"03000000341200007a12000000000000","05000000aaaa0000bbbb000001006800"};
        CHECK(fromFile(guids,"03000000341200007a12000000000000"));
        CHECK(fromFile(guids,"0300ABCD341200007a12000000000000"));   // device CRC ignored
        CHECK(fromFile(guids,"03000000341200007a12000005000000"));   // device version ignored (2nd pass)
        CHECK(fromFile(guids,"05001111aaaa0000bbbb000001006800"));
        CHECK(!fromFile(guids,"03000000341200007a13000000000000"));  // other product
        CHECK(!fromFile(guids,"05000000aaaa0000bbbb000001006900"));  // other driver byte
        CHECK(!fromFile(guids,"short"));
        CHECK(!fromFile({},"03000000341200007a12000000000000"));
        // A file GUID written with a CRC only matches that CRC (SDL crc: field).
        const std::vector<std::string> withCrc{"0300beef341200007a12000000000000"};
        CHECK(fromFile(withCrc,"0300BEEF341200007a12000000000000"));
        CHECK(!fromFile(withCrc,"0300abcd341200007a12000000000000"));
        // Name-based GUIDs (no vendor/product): no version-cleared pass.
        CHECK(usesVersion("03000000341200007a12000000000000")&&!usesVersion("03000000000048616e64206d61646500"));
        CHECK(!fromFile({"03000000000048616e64000061646500"},"03000000000048616e64206d61646500"));
        CHECK(normalized("0300ABCD341200007a12000005000000",false)=="03000000341200007a12000005000000");
        CHECK(normalized("0300ABCD341200007a12000005000000",true)=="03000000341200007a12000000000000");
    }
    {   // Bus and SDL driver from the GUID (layout of SDL_CreateJoystickGUID).
        CHECK(std::string(busName("030000005e040000ea02000000007801"))=="usb");
        CHECK(std::string(busName("050000005e040000e002000000006800"))=="bluetooth");
        CHECK(std::string(busName("ff00000034120000127a000000007600"))=="virtual");
        CHECK(std::string(busName("00000000000000000000000000000000"))=="unknown");
        CHECK(std::string(busName("06000000000000000000000000000000"))=="other");
        CHECK(std::string(busName("nope"))=="unknown");
        CHECK(std::string(driverName("030000005e0400008e02000000007801"))=="xinput");
        CHECK(std::string(driverName("050000005e040000e002000000006800"))=="hidapi");
        CHECK(std::string(driverName("030000005e040000ea02000000007200"))=="rawinput");
        CHECK(std::string(driverName("030000000f0d0000ee00000000000000"))=="directinput");
        CHECK(std::string(driverName("ff00000034120000127a000000007600"))=="virtual");
        CHECK(std::string(driverName("030000005e040000ea02000000007700"))=="wgi");
        CHECK(std::string(driverName("030000005e040000ea02000000006700"))=="gameinput");
        CHECK(std::string(driverName("030000005e040000ea02000000005a00"))=="other");
        CHECK(std::string(driverName("03000000000048616e64206d61646500"))=="unknown");  // name-based GUID
    }
    {   // Path resolution next to the DLL, absolute paths kept.
        CHECK(resolve(L"C:\\game\\",L"")==L"");
        CHECK(resolve(L"C:\\game\\",L"  \"  ")==L"");
        CHECK(resolve(L"C:\\game\\",L"gamecontrollerdb.txt")==L"C:\\game\\gamecontrollerdb.txt");
        CHECK(resolve(L"C:\\game\\",L" \"maps\\pads.txt\" ")==L"C:\\game\\maps\\pads.txt");
        CHECK(resolve(L"C:\\game\\",L"Z:\\userdata\\db.txt")==L"Z:\\userdata\\db.txt");
        CHECK(resolve(L"C:\\game\\",L"\\\\server\\share\\db.txt")==L"\\\\server\\share\\db.txt");
        CHECK(resolve(L"C:\\game\\",L"/userdata/db.txt")==L"/userdata/db.txt");
        CHECK(basename(L"Z:\\userdata\\db.txt")==L"db.txt");
        CHECK(basename(L"/a/b/c.txt")==L"c.txt");
        CHECK(basename(L"plain.txt")==L"plain.txt");
    }
    {   // Quoted log strings stay on one line and bounded.
        CHECK(logSafe("HORIPAD \"mini\"\n4")=="HORIPAD ?mini??4");
        CHECK(logSafe(std::string(200,'a'),8)=="aaaaaaaa...");
        CHECK(logSafe("")=="");
    }
    std::puts("Unified 1.6 SDL mappings PASS (summary, source, bus/driver, path, log safety)");
    return 0;
}

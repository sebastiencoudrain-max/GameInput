// keyB-mapping: Steam Input profile mapper loaded in place of a system DLL.
// Copyright (C) 2026 the keyB-mapping contributors. GPL-3.0-or-later.
//
// One file for every game: copy it next to the game executable under the name
// of a DLL that the game loads (version, winmm, winhttp, dinput8, xinput1_1 to
// xinput1_4, xinput9_1_0). It relays every call to the system DLL of that
// name. A worker thread reads the pad through the system XInput, applies the
// .vdf profile found next to this file and sends keyboard and mouse input,
// only while the game is in front. Under an xinput name the game also gets a
// virtual pad, or no pad at all when the profile only uses keys and mouse, so
// that nothing acts twice.
//
// The journal holds states, counts and line numbers: no key, label or title.
#include "mapper.hpp"
#include <windows.h>
#include "relay_table.inc"
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <memory>
#include <string>
#include <vector>

#ifndef KEYB_VERSION
#define KEYB_VERSION "dev"
#endif
#ifdef __x86_64__
#define KEYB_SYMBOL(name) __asm__(name)
#else
#define KEYB_SYMBOL(name) __asm__("_" name)
#endif

namespace {
using namespace keyb;
constexpr const char* version=KEYB_VERSION;
struct RawPad {WORD buttons;BYTE lt,rt;SHORT lx,ly,rx,ry;};
struct RawState {DWORD packet;RawPad pad;};
using GetState=DWORD (WINAPI*)(DWORD,RawState*);
using GetCapabilities=DWORD (WINAPI*)(DWORD,DWORD,void*);
using GetKeystroke=DWORD (WINAPI*)(DWORD,DWORD,void*);
GetState realState=nullptr,realStateEx=nullptr;GetCapabilities realCapabilities=nullptr;GetKeystroke realKeystroke=nullptr;

// Shared by every copy of this file in one process (a game may load several
// of the names above): the first copy maps, the others relay and read this.
enum Mode_:LONG {undecided=0,passThrough=1,virtualPad=2,hidden=3};
struct Shared {volatile LONG mode,slot,sequence;DWORD packet;RawPad pad;};
Shared* shared=nullptr;
bool isXInput=false;
void barrier() noexcept {__sync_synchronize();}
RawState snapshot(){
    RawState s{};
    for(;;){
        const LONG a=shared->sequence;barrier();s.packet=shared->packet;s.pad=shared->pad;barrier();
        if(!(a&1)&&a==shared->sequence)return s;
        Sleep(0);
    }
}
void publish(const RawPad& p){
    if(!std::memcmp(&p,&shared->pad,sizeof p))return;
    InterlockedIncrement(&shared->sequence);shared->pad=p;++shared->packet;InterlockedIncrement(&shared->sequence);
}
// What the game may see at an index: the real pad, the virtual one or none.
LONG viewOf(DWORD index){
    if(!shared||shared->mode==passThrough)return passThrough;
    if(shared->mode==undecided||shared->slot<0)return hidden;
    return static_cast<LONG>(index)==shared->slot?static_cast<LONG>(shared->mode):static_cast<LONG>(passThrough);
}
DWORD stateFor(GetState real,DWORD index,RawState* out){
    const LONG v=viewOf(index);
    if(v==passThrough)return real?real(index,out):ERROR_DEVICE_NOT_CONNECTED;
    if(v==hidden||!out)return ERROR_DEVICE_NOT_CONNECTED;
    *out=snapshot();return ERROR_SUCCESS;
}

HANDLE journal=INVALID_HANDLE_VALUE;
std::wstring* directory=nullptr;

void note(const char* format,...){
    if(journal==INVALID_HANDLE_VALUE)return;
    char b[700];va_list a;va_start(a,format);int n=std::vsnprintf(b,sizeof b-2,format,a);va_end(a);
    if(n<0)return;
    if(n>static_cast<int>(sizeof b)-3)n=static_cast<int>(sizeof b)-3;
    b[n++]='\n';DWORD w=0;WriteFile(journal,b,static_cast<DWORD>(n),&w,nullptr);
}
std::string utf8(const std::wstring& w){
    const int n=WideCharToMultiByte(CP_UTF8,0,w.data(),static_cast<int>(w.size()),nullptr,0,nullptr,nullptr);
    std::string s(static_cast<std::size_t>(n>0?n:0),'\0');
    if(n>0)WideCharToMultiByte(CP_UTF8,0,w.data(),static_cast<int>(w.size()),s.data(),n,nullptr,nullptr);
    return s;
}

class Win32Output final:public Output {
public:
    unsigned long keys=0,buttons=0,wheels=0,moves=0,refused=0;
    void key(const KeyCode& k,bool down) override {
        // Virtual key and scan code together: with a scan code alone, Wine 9
        // delivered a virtual key of 0.
        INPUT i{};i.type=INPUT_KEYBOARD;i.ki.wVk=k.vk;
        const UINT scan=MapVirtualKeyW(k.vk,MAPVK_VK_TO_VSC);
        i.ki.wScan=static_cast<WORD>(scan?scan:k.scan);
        i.ki.dwFlags=(down?0u:KEYEVENTF_KEYUP)|(k.extended?KEYEVENTF_EXTENDEDKEY:0u);
        emit(i);++keys;
    }
    void button(MouseButton b,bool down) override {
        static constexpr DWORD on[]={MOUSEEVENTF_LEFTDOWN,MOUSEEVENTF_RIGHTDOWN,MOUSEEVENTF_MIDDLEDOWN,MOUSEEVENTF_XDOWN,MOUSEEVENTF_XDOWN};
        static constexpr DWORD off[]={MOUSEEVENTF_LEFTUP,MOUSEEVENTF_RIGHTUP,MOUSEEVENTF_MIDDLEUP,MOUSEEVENTF_XUP,MOUSEEVENTF_XUP};
        const auto n=static_cast<std::size_t>(b);
        mouse((down?on:off)[n],0,0,b==MouseButton::back?XBUTTON1:b==MouseButton::forward?XBUTTON2:0);++buttons;
    }
    void wheel(int h,int v) override {
        if(v)mouse(MOUSEEVENTF_WHEEL,0,0,static_cast<DWORD>(v*WHEEL_DELTA));
        if(h)mouse(MOUSEEVENTF_HWHEEL,0,0,static_cast<DWORD>(h*WHEEL_DELTA));
        ++wheels;
    }
    void move(int x,int y) override {
        while(x||y){       // small steps stay under the pointer acceleration threshold
            const int a=x>5?5:x<-5?-5:x,b=y>5?5:y<-5?-5:y;
            mouse(MOUSEEVENTF_MOVE,a,b,0);x-=a;y-=b;++moves;
        }
    }
    void pad(const VirtualPad& v) override {
        if(!shared)return;
        static constexpr WORD bits[]={0x1000,0x2000,0x4000,0x8000,0x10,0x20,0x100,0x200,0x40,0x80,0x1,0x2,0x4,0x8,0,0};
        RawPad p{};for(std::size_t i=0;i<padButtonCount;++i)if(v.buttons[i])p.buttons=static_cast<WORD>(p.buttons|bits[i]);
        const auto axis=[](double a){return static_cast<SHORT>(a<0?a*32768.0:a*32767.0);};
        p.lt=static_cast<BYTE>(v.lt*255.0+0.5);p.rt=static_cast<BYTE>(v.rt*255.0+0.5);
        p.lx=axis(v.lx);p.ly=axis(v.ly);p.rx=axis(v.rx);p.ry=axis(v.ry);publish(p);
    }
private:
    void emit(INPUT& i){if(SendInput(1,&i,sizeof i)!=1)++refused;}
    void mouse(DWORD flags,LONG x,LONG y,DWORD data){INPUT i{};i.type=INPUT_MOUSE;i.mi.dwFlags=flags;i.mi.dx=x;i.mi.dy=y;i.mi.mouseData=data;emit(i);}
};

bool read(const std::wstring& path,std::string& out){
    const HANDLE f=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    LARGE_INTEGER size{};bool ok=GetFileSizeEx(f,&size)&&size.QuadPart>0&&size.QuadPart<=static_cast<LONGLONG>(Limits{}.maxBytes);
    if(ok){DWORD got=0;out.resize(static_cast<std::size_t>(size.QuadPart));ok=ReadFile(f,out.data(),static_cast<DWORD>(out.size()),&got,nullptr)&&got==out.size();}
    CloseHandle(f);return ok;
}
struct Candidate {std::wstring name;std::shared_ptr<const Profile> profile;std::size_t usable=0;bool pad=false;std::string missing;};
Candidate load(const std::wstring& name,const ActionMap& actions,bool padOutput){
    Candidate c;c.name=name;const std::string shown=utf8(name);std::string text;
    if(!read(*directory+name,text)){note("profile %s unreadable or larger than 4 MiB",shown.c_str());return c;}
    Document document;ParseError error;
    if(!parse(text,document,error)){note("profile %s refused: %s, line %zu column %zu",shown.c_str(),describe(error.code),error.line,error.column);return c;}
    std::vector<Diagnostic> diagnostics;c.profile=compile(document,diagnostics);
    std::size_t blocking=0;for(const auto& d:diagnostics)blocking+=d.severity!=Severity::info;
    if(!c.profile){note("profile %s refused: %s, line %zu",shown.c_str(),describe(diagnostics.back().issue),diagnostics.back().line);return c;}
    struct Silent final:Output {void key(const KeyCode&,bool)override{}void button(MouseButton,bool)override{}void wheel(int,int)override{}void move(int,int)override{}} silent;
    MapperOptions options;options.padOutput=padOutput;const Mapper probe(c.profile,silent,options,actions);std::size_t gaps[gapCount]{};
    for(const auto& g:probe.unsupported())++gaps[static_cast<std::size_t>(g.gap)];
    c.usable=probe.performable();c.pad=probe.usesPad();c.missing=actionTemplate(document,*c.profile,actions);
    const auto& s=c.profile->summary();
    note("profile %s sets=%zu bindings=%zu usable=%zu native=%zu remarks=%zu",shown.c_str(),c.profile->sets().size(),s.bindings,c.usable,s.nativeAction,blocking);
    for(std::size_t i=0;i<gapCount;++i)if(gaps[i])note("  not performed: %s x%zu",describe(static_cast<Gap>(i)),gaps[i]);
    return c;
}
// keyb-mapping.ini Profile=, then keyb-mapping.vdf, then the .vdf next to the
// DLL that offers the most usable bindings (name order when equal).
Candidate choose(const std::wstring& ini,const ActionMap& actions,bool padOutput){
    wchar_t wanted[MAX_PATH]{};GetPrivateProfileStringW(L"KeyBMapping",L"Profile",L"",wanted,MAX_PATH,ini.c_str());
    if(wanted[0]){
        if(std::wcspbrk(wanted,L"\\/:")){note("Profile= must be a plain file name");return {};}
        return load(wanted,actions,padOutput);
    }
    if(GetFileAttributesW((*directory+L"keyb-mapping.vdf").c_str())!=INVALID_FILE_ATTRIBUTES)return load(L"keyb-mapping.vdf",actions,padOutput);
    std::vector<std::wstring> names;WIN32_FIND_DATAW d{};
    const HANDLE h=FindFirstFileW((*directory+L"*.vdf").c_str(),&d);
    if(h!=INVALID_HANDLE_VALUE){
        do if(!(d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&names.size()<32)names.emplace_back(d.cFileName);while(FindNextFileW(h,&d));
        FindClose(h);
    }
    std::sort(names.begin(),names.end());
    Candidate best;
    for(const auto& n:names){Candidate c=load(n,actions,padOutput);if(c.usable>best.usable)best=std::move(c);}
    if(names.empty())note("no .vdf file next to the DLL");
    return best;
}
bool foreground(){
    const HWND w=GetForegroundWindow();DWORD p=0;
    if(!w)return false;
    GetWindowThreadProcessId(w,&p);return p==GetCurrentProcessId();
}
PadState convert(const RawPad& r){
    PadState p;const auto on=[&](WORD bit){return (r.buttons&bit)!=0;};
    p.up=on(0x1);p.down=on(0x2);p.left=on(0x4);p.right=on(0x8);p.start=on(0x10);p.back=on(0x20);p.ls=on(0x40);p.rs=on(0x80);
    p.lb=on(0x100);p.rb=on(0x200);p.a=on(0x1000);p.b=on(0x2000);p.x=on(0x4000);p.y=on(0x8000);
    const auto axis=[](SHORT v){return v<0?v/32768.0:v/32767.0;};
    p.lt=r.lt/255.0;p.rt=r.rt/255.0;p.lx=axis(r.lx);p.ly=axis(r.ly);p.rx=axis(r.rx);p.ry=axis(r.ry);
    return p;
}
void work(){
    const std::wstring ini=*directory+L"keyb-mapping.ini";
    ActionMap actions;std::string text;
    if(read(*directory+L"native-actions.ini",text)){
        const auto refused=parseActions(text,actions);
        note("native-actions.ini digital=%zu analog=%zu refused=%zu",actions.digital.size(),actions.analog.size(),refused.size());
        for(std::size_t i=0;i<refused.size()&&i<10;++i)note("  line %zu refused",refused[i]);
    }
    // The virtual pad needs a copy of this file that the game uses as XInput.
    bool padOutput=isXInput;
    for(const wchar_t* n:{L"xinput1_4.dll",L"xinput1_3.dll",L"xinput1_2.dll",L"xinput1_1.dll",L"xinput9_1_0.dll"})
        if(GetFileAttributesW((*directory+n).c_str())!=INVALID_FILE_ATTRIBUTES){
            // Before any system XInput: the game then finds this copy by name.
            const HMODULE x=LoadLibraryW((*directory+n).c_str());
            padOutput=padOutput||(x&&GetProcAddress(x,"keybMapping"));
        }
    const Candidate chosen=choose(ini,actions,padOutput);
    if(!chosen.missing.empty()){
        const HANDLE f=CreateFileW((*directory+L"native-actions.template.ini").c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(f!=INVALID_HANDLE_VALUE){DWORD w=0;WriteFile(f,chosen.missing.data(),static_cast<DWORD>(chosen.missing.size()),&w,nullptr);CloseHandle(f);note("native-actions.template.ini written: complete it to use the missing actions");}
    }
    if(!chosen.profile||!chosen.usable){note("mapper idle: no usable profile");shared->mode=passThrough;return;}
    MapperOptions options;options.padOutput=padOutput&&chosen.pad;
    const auto setting=[&](const wchar_t* key,int fallback,int low,int high){const int v=static_cast<int>(GetPrivateProfileIntW(L"KeyBMapping",key,fallback,ini.c_str()));return v<low||v>high?fallback:v;};
    options.mouseSpeed=setting(L"CursorSpeed",1100,50,10000);options.deadZone=setting(L"DeadZonePercent",24,0,90)/100.0;
    GetState get=realState;             // under an xinput name, the system DLL is already loaded
    wchar_t system[MAX_PATH]{};GetSystemDirectoryW(system,MAX_PATH-32);
    for(const wchar_t* n:{L"\\xinput1_4.dll",L"\\xinput1_3.dll",L"\\xinput9_1_0.dll"})if(!get)
        if(const HMODULE x=LoadLibraryW((std::wstring(system)+n).c_str()))get=reinterpret_cast<GetState>(reinterpret_cast<void*>(GetProcAddress(x,"XInputGetState")));
    const bool hide=setting(L"HidePad",1,0,1)!=0;
    const LONG mode=options.padOutput?virtualPad:hide?hidden:passThrough;
    note("mapper active profile=%s xinput=%d layout=%08lx cursor=%.0f deadzone=%.2f game_pad=%s",utf8(chosen.name).c_str(),get!=nullptr,
        static_cast<unsigned long>(reinterpret_cast<ULONG_PTR>(GetKeyboardLayout(0))),options.mouseSpeed,options.deadZone,
        !padOutput?"real":mode==virtualPad?"virtual":mode==hidden?"hidden":"real");
    shared->mode=get?mode:passThrough;
    if(!get)return;
    Win32Output output;Mapper mapper(chosen.profile,output,options,std::move(actions));
    LARGE_INTEGER frequency{},last{},now{};QueryPerformanceFrequency(&frequency);QueryPerformanceCounter(&last);
    int slot=-1,front=-1,scan=0;double beat=0;std::size_t set=mapper.actionSet();
    for(;;){
        Sleep(8);QueryPerformanceCounter(&now);
        const double dt=static_cast<double>(now.QuadPart-last.QuadPart)/static_cast<double>(frequency.QuadPart);last=now;
        beat+=dt;
        if(beat>=10){beat=0;note("alive pad=%d foreground=%d set=%zu keys=%lu buttons=%lu wheel=%lu moves=%lu refused=%lu",slot,front,set,output.keys,output.buttons,output.wheels,output.moves,output.refused);}
        const int f=foreground();if(f!=front){front=f;note("foreground=%d",f);}
        RawState raw{};
        if(slot>=0&&get(static_cast<DWORD>(slot),&raw)!=ERROR_SUCCESS){note("pad %d gone",slot);slot=-1;shared->slot=-1;scan=0;mapper.releaseAll();}
        if(slot<0){
            if(++scan<60)continue;       // twice a second
            scan=0;for(DWORD i=0;i<4&&slot<0;++i)if(get(i,&raw)==ERROR_SUCCESS)slot=static_cast<int>(i);
            if(slot<0)continue;
            shared->slot=slot;note("pad %d found",slot);
        }
        if(!f){mapper.releaseAll();continue;}
        mapper.tick(convert(raw.pad),dt);
        if(mapper.actionSet()!=set){set=mapper.actionSet();note("action set %zu",set);}
    }
}
DWORD WINAPI thread(void*){
    try{work();}catch(...){note("mapper stopped: out of memory or internal error");shared->mode=passThrough;}
    return 0;
}
LONG_PTR WINAPI missing(){SetLastError(ERROR_CALL_NOT_IMPLEMENTED);return 0;}
}

extern "C" {
__declspec(dllexport) extern const int keybMapping;
const int keybMapping=1;                 // marks a copy of this file
DWORD WINAPI hookState(DWORD index,RawState* out) KEYB_SYMBOL("h_XInputGetState");
DWORD WINAPI hookStateEx(DWORD index,RawState* out) KEYB_SYMBOL("h_XInputGetStateEx");
DWORD WINAPI hookCapabilities(DWORD index,DWORD flags,void* out) KEYB_SYMBOL("h_XInputGetCapabilities");
DWORD WINAPI hookKeystroke(DWORD index,DWORD reserved,void* out) KEYB_SYMBOL("h_XInputGetKeystroke");
DWORD WINAPI hookState(DWORD index,RawState* out){return stateFor(realState,index,out);}
DWORD WINAPI hookStateEx(DWORD index,RawState* out){return stateFor(realStateEx?realStateEx:realState,index,out);}
DWORD WINAPI hookCapabilities(DWORD index,DWORD flags,void* out){return viewOf(index)==hidden||!realCapabilities?ERROR_DEVICE_NOT_CONNECTED:realCapabilities(index,flags,out);}
DWORD WINAPI hookKeystroke(DWORD index,DWORD reserved,void* out){
    if((shared&&shared->mode!=passThrough)||!realKeystroke)return ERROR_EMPTY;   // would describe the real pad
    return realKeystroke(index,reserved,out);
}

BOOL WINAPI DllMain(HINSTANCE self,DWORD why,LPVOID){
    if(why!=DLL_PROCESS_ATTACH)return TRUE;
    DisableThreadLibraryCalls(self);
    wchar_t path[MAX_PATH]{},exe[MAX_PATH]{},real[MAX_PATH]{};
    GetModuleFileNameW(self,path,MAX_PATH);GetModuleFileNameW(nullptr,exe,MAX_PATH);
    std::wstring dir=path;const std::size_t cut=dir.rfind(L'\\');std::wstring name=dir.substr(cut+1);dir.resize(cut+1);
    for(wchar_t& c:name)if(c>=L'A'&&c<=L'Z')c=static_cast<wchar_t>(c-L'A'+L'a');
    GetSystemDirectoryW(real,MAX_PATH);
    const HMODULE m=LoadLibraryW((std::wstring(real)+L"\\"+name).c_str());
    if(m==self)return FALSE;                  // would relay to itself
    int relayed=0;
    for(int i=0;i<relayCount;++i){
        void* p=m?reinterpret_cast<void*>(GetProcAddress(m,relayNames[i].name)):nullptr;
        if(!p&&m&&relayNames[i].ordinal>=100&&name.rfind(L"xinput",0)==0)p=reinterpret_cast<void*>(GetProcAddress(m,reinterpret_cast<LPCSTR>(static_cast<ULONG_PTR>(relayNames[i].ordinal))));
        relayed+=p!=nullptr;keyb_relay[i]=p?p:reinterpret_cast<void*>(missing);
        if(!p)continue;
        if(!std::strcmp(relayNames[i].name,"XInputGetState"))realState=reinterpret_cast<GetState>(p);
        else if(!std::strcmp(relayNames[i].name,"XInputGetStateEx"))realStateEx=reinterpret_cast<GetState>(p);
        else if(!std::strcmp(relayNames[i].name,"XInputGetCapabilities"))realCapabilities=reinterpret_cast<GetCapabilities>(p);
        else if(!std::strcmp(relayNames[i].name,"XInputGetKeystroke"))realKeystroke=reinterpret_cast<GetKeystroke>(p);
    }
    isXInput=name.rfind(L"xinput",0)==0;
    const wchar_t* slash=std::wcsrchr(exe,L'\\');const std::wstring base=slash?slash+1:exe;
    if(base.find(L"CrashHandler")!=std::wstring::npos)return TRUE;   // relay only
    const HANDLE map=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Shared),(L"Local\\keyb-mapping-"+std::to_wstring(GetCurrentProcessId())).c_str());
    const bool first=map&&GetLastError()!=ERROR_ALREADY_EXISTS;
    shared=map?static_cast<Shared*>(MapViewOfFile(map,FILE_MAP_ALL_ACCESS,0,0,sizeof(Shared))):nullptr;
    if(!shared||!first)return TRUE;           // another copy maps, this one relays
    shared->slot=-1;directory=new std::wstring(dir);   // kept for the worker thread
    journal=CreateFileW((dir+L"keyb-mapping-"+std::to_wstring(GetCurrentProcessId())+L".log").c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    note("keyB-mapping %s %d-bit exe=%s loaded_as=%s relay=%d",version,static_cast<int>(sizeof(void*)*8),utf8(base).c_str(),utf8(name).c_str(),relayed);
    if(const HANDLE t=CreateThread(nullptr,0,thread,nullptr,0,nullptr))CloseHandle(t);else shared->mode=passThrough;
    return TRUE;
}
}

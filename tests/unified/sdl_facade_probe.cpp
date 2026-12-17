// Reuse the pinned independent archived SDK probe with unified diagnostic export names.
#define NOMINMAX
// The two literal GetProcAddress names are adapted in the forwarding function.
#include <windows.h>
#include <cstring>
static FARPROC WINAPI unifiedProbeGetProcAddress(HMODULE mod,LPCSTR name){
    if(std::strcmp(name,"GameInputSDL3Shutdown")==0)name="GameInputUnifiedShutdown";
    if(std::strcmp(name,"GameInputSDL3Pump")==0)name="GameInputUnifiedPump";
    return ::GetProcAddress(mod,name);
}
#define GetProcAddress unifiedProbeGetProcAddress
#include "../../backends/sdl3/sdl3_poc/dll_probe_autonomous.cpp"
#undef GetProcAddress

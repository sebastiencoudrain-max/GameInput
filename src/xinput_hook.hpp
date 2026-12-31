// Redirects XInput functions inside the current process, without touching
// any file and without rewriting code. Two tables of each system XInput DLL
// and of the modules already loaded are changed in memory:
//  - its export table, read by GetProcAddress and by modules loaded later;
//  - the import tables of modules that were bound before this call.
// The original pointers are taken first, so the real pad stays readable.
#pragma once
#include <windows.h>
#include <tlhelp32.h>
#include <algorithm>
#include <cstring>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace keyb {
struct Redirection {const char* name;WORD ordinal;void* replacement;void** original;};   // name null: by ordinal

namespace hook {
inline bool store(void* at,const void* value,SIZE_T n) noexcept {
    DWORD old=0;
    if(!VirtualProtect(at,n,PAGE_READWRITE,&old))return false;
    std::memcpy(at,value,n);VirtualProtect(at,n,old,&old);return true;
}
inline const IMAGE_DATA_DIRECTORY* directoryOf(BYTE* base,int which) noexcept {
    const auto* dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE)return nullptr;
    const auto* nt=reinterpret_cast<const IMAGE_NT_HEADERS*>(base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR_MAGIC)return nullptr;
    const IMAGE_DATA_DIRECTORY& d=nt->OptionalHeader.DataDirectory[which];
    return d.VirtualAddress&&d.Size?&d:nullptr;
}
// Export tables hold 32-bit offsets from the module, so an x64 replacement
// needs a small jump placed within 2 GiB above it.
inline BYTE* pageAbove(BYTE* base) noexcept {
    SYSTEM_INFO info{};GetSystemInfo(&info);
    const auto* nt=reinterpret_cast<const IMAGE_NT_HEADERS*>(base+reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const ULONGLONG start=reinterpret_cast<ULONG_PTR>(base),step=0x100000;
    const ULONGLONG end=std::min<ULONGLONG>(start+0x7ff00000ull,reinterpret_cast<ULONG_PTR>(info.lpMaximumApplicationAddress));
    for(ULONGLONG a=(start+nt->OptionalHeader.SizeOfImage+step)&~(step-1);a<end;a+=step)
        if(void* p=VirtualAlloc(reinterpret_cast<void*>(static_cast<ULONG_PTR>(a)),4096,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE))return static_cast<BYTE*>(p);
    return nullptr;
}
inline void jump(BYTE* at,void* to) noexcept {
#ifdef __x86_64__
    const BYTE head[]={0x48,0xb8},tail[]={0xff,0xe0};        // mov rax,to / jmp rax
#else
    const BYTE head[]={0xb8},tail[]={0xff,0xe0};             // mov eax,to / jmp eax
#endif
    std::memcpy(at,head,sizeof head);std::memcpy(at+sizeof head,&to,sizeof to);std::memcpy(at+sizeof head+sizeof to,tail,sizeof tail);
}
}  // namespace hook

// Returns the number of table entries changed, 0 when there is no XInput.
inline int redirectXInput(HMODULE self,std::initializer_list<Redirection> list){
    wchar_t system[MAX_PATH]{};GetSystemDirectoryW(system,MAX_PATH-32);
    int changed=0;std::vector<std::pair<void*,void*>> pairs;       // original, replacement
    for(const wchar_t* n:{L"\\xinput1_4.dll",L"\\xinput1_3.dll",L"\\xinput9_1_0.dll",L"\\xinput1_2.dll",L"\\xinput1_1.dll"}){
        const HMODULE m=LoadLibraryW((std::wstring(system)+n).c_str());
        if(!m)continue;
        BYTE* base=reinterpret_cast<BYTE*>(m);
        const IMAGE_DATA_DIRECTORY* d=hook::directoryOf(base,IMAGE_DIRECTORY_ENTRY_EXPORT);
        BYTE* page=d?hook::pageAbove(base):nullptr;
        if(!page)continue;
        const auto* e=reinterpret_cast<const IMAGE_EXPORT_DIRECTORY*>(base+d->VirtualAddress);
        auto* table=reinterpret_cast<DWORD*>(base+e->AddressOfFunctions);
        std::vector<std::pair<DWORD,DWORD>> edits;BYTE* at=page;
        for(const Redirection& r:list){
            void* f=reinterpret_cast<void*>(GetProcAddress(m,r.name?r.name:reinterpret_cast<LPCSTR>(static_cast<ULONG_PTR>(r.ordinal))));
            if(!f)continue;
            if(!*r.original)*r.original=f;
            pairs.emplace_back(f,r.replacement);hook::jump(at,r.replacement);
            for(DWORD i=0;i<e->NumberOfFunctions;++i)if(base+table[i]==f)edits.emplace_back(i,static_cast<DWORD>(at-base));
            at+=16;
        }
        DWORD old=0;
        if(!VirtualProtect(page,4096,PAGE_EXECUTE_READ,&old))continue;
        for(const auto& x:edits)changed+=hook::store(&table[x.first],&x.second,sizeof(DWORD));
    }
    const HANDLE modules=pairs.empty()?INVALID_HANDLE_VALUE:CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,GetCurrentProcessId());
    if(modules==INVALID_HANDLE_VALUE)return changed;
    MODULEENTRY32W entry{};entry.dwSize=sizeof entry;
    for(BOOL ok=Module32FirstW(modules,&entry);ok;ok=Module32NextW(modules,&entry)){
        BYTE* base=entry.modBaseAddr;
        const IMAGE_DATA_DIRECTORY* d=entry.hModule==self?nullptr:hook::directoryOf(base,IMAGE_DIRECTORY_ENTRY_IMPORT);
        if(!d)continue;
        for(auto* i=reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base+d->VirtualAddress);i->Name&&i->FirstThunk;++i){
            if(_strnicmp(reinterpret_cast<const char*>(base+i->Name),"xinput",6)!=0)continue;
            for(auto* t=reinterpret_cast<void**>(base+i->FirstThunk);*t;++t)
                for(const auto& p:pairs)if(*t==p.first){changed+=hook::store(t,&p.second,sizeof(void*));break;}
        }
    }
    CloseHandle(modules);return changed;
}
}  // namespace keyb

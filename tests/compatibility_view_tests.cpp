#include "../tools/compatibility_view.h"
#include <cassert>
#include <cstdio>
using namespace compatibility_view;
template<class T> void Put(std::vector<unsigned char>& b,size_t at,const T& value){
    assert(at+sizeof(value)<=b.size());std::memcpy(b.data()+at,&value,sizeof(value));
}
std::vector<unsigned char> Fixture(bool x64){
    std::vector<unsigned char> b(4096);
    IMAGE_DOS_HEADER dos{};dos.e_magic=IMAGE_DOS_SIGNATURE;dos.e_lfanew=128;Put(b,0,dos);
    DWORD signature=IMAGE_NT_SIGNATURE;Put(b,128,signature);
    IMAGE_FILE_HEADER file{};file.Machine=x64?IMAGE_FILE_MACHINE_AMD64:IMAGE_FILE_MACHINE_I386;
    file.Characteristics=IMAGE_FILE_DLL;file.NumberOfSections=1;
    file.SizeOfOptionalHeader=x64?sizeof(IMAGE_OPTIONAL_HEADER64):sizeof(IMAGE_OPTIONAL_HEADER32);
    Put(b,132,file);const size_t optional=132+sizeof(file);
    if(x64){IMAGE_OPTIONAL_HEADER64 h{};h.Magic=IMAGE_NT_OPTIONAL_HDR64_MAGIC;h.SizeOfHeaders=512;h.NumberOfRvaAndSizes=16;h.DataDirectory[0]={0x1000,128};Put(b,optional,h);}
    else {IMAGE_OPTIONAL_HEADER32 h{};h.Magic=IMAGE_NT_OPTIONAL_HDR32_MAGIC;h.SizeOfHeaders=512;h.NumberOfRvaAndSizes=16;h.DataDirectory[0]={0x1000,128};Put(b,optional,h);}
    IMAGE_SECTION_HEADER s{};s.VirtualAddress=0x1000;s.SizeOfRawData=1024;s.PointerToRawData=512;
    Put(b,optional+file.SizeOfOptionalHeader,s);
    IMAGE_EXPORT_DIRECTORY e{};e.NumberOfNames=1;e.NumberOfFunctions=1;
    e.AddressOfNames=0x1040;e.AddressOfNameOrdinals=0x1044;e.AddressOfFunctions=0x1048;Put(b,512,e);
    DWORD name=0x1050,target=0x1100;WORD ordinal=0;
    Put(b,576,name);Put(b,580,ordinal);Put(b,584,target);
    const char text[]="GameInputCreate";std::memcpy(b.data()+592,text,sizeof(text));
    return b;
}
int main(){
    auto a=Fixture(false),b=Fixture(true);
    auto x=Inspect(a),y=Inspect(b);
    assert(x.valid&&x.dll&&x.create&&x.exportReadable&&x.machine==IMAGE_FILE_MACHINE_I386);
    assert(y.valid&&y.create&&y.machine==IMAGE_FILE_MACHINE_AMD64);
    y.dll=false;assert(Report(x,&y).find(L"MISMATCH")!=std::wstring::npos);
    a[592]='X';assert(Inspect(a).exportReadable&&!Inspect(a).create);
    a.resize(600);assert(!Inspect(a).exportReadable);
    assert(!Inspect({}).valid);
    b[0]=0;assert(!Inspect(b).valid);
    std::puts("PE diagnostics: x86/x64, export, architecture mismatch and malformed data passed.");
}

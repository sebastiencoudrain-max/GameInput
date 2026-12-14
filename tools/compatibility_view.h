#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <cstring>
#include <sstream>
namespace compatibility_view {
struct Image {
    bool valid=false,dll=false,exportReadable=false,create=false;
    WORD machine=0;
    bool importsReadable=false;
    std::vector<std::string> imports;
};
template<class Reader> inline Image InspectReader(unsigned long long length,Reader read) {
    Image r;
    IMAGE_DOS_HEADER dos{};
    if(!read(0,&dos,sizeof(dos))||dos.e_magic!=IMAGE_DOS_SIGNATURE||dos.e_lfanew<0)return r;
    unsigned long long pe=static_cast<unsigned long long>(dos.e_lfanew);
    DWORD signature=0;IMAGE_FILE_HEADER file{};
    if(!read(pe,&signature,4)||signature!=IMAGE_NT_SIGNATURE||!read(pe+4,&file,sizeof(file)))return r;
    unsigned long long optional=pe+4+sizeof(file);
    if(optional>length||file.SizeOfOptionalHeader>length-optional)return r;
    WORD magic=0; if(!read(optional,&magic,2))return r;
    IMAGE_DATA_DIRECTORY exports{},imports{};DWORD headers=0;
    if(magic==IMAGE_NT_OPTIONAL_HDR32_MAGIC){
        IMAGE_OPTIONAL_HEADER32 h{};
        if(file.SizeOfOptionalHeader<sizeof(h)||!read(optional,&h,sizeof(h))||file.Machine!=IMAGE_FILE_MACHINE_I386)return r;
        headers=h.SizeOfHeaders;if(h.NumberOfRvaAndSizes)exports=h.DataDirectory[0];if(h.NumberOfRvaAndSizes>1)imports=h.DataDirectory[1];
    }else if(magic==IMAGE_NT_OPTIONAL_HDR64_MAGIC){
        IMAGE_OPTIONAL_HEADER64 h{};
        if(file.SizeOfOptionalHeader<sizeof(h)||!read(optional,&h,sizeof(h)))return r;
        if(file.Machine!=IMAGE_FILE_MACHINE_AMD64&&file.Machine!=IMAGE_FILE_MACHINE_ARM64)return r;
        headers=h.SizeOfHeaders;if(h.NumberOfRvaAndSizes)exports=h.DataDirectory[0];if(h.NumberOfRvaAndSizes>1)imports=h.DataDirectory[1];
    }else return r;
    const unsigned long long sections=optional+file.SizeOfOptionalHeader;
    if(file.NumberOfSections>96||sections>length||
       file.NumberOfSections>(length-sections)/sizeof(IMAGE_SECTION_HEADER))return r;
    std::vector<IMAGE_SECTION_HEADER> cached;
    for(unsigned i=0;i<file.NumberOfSections;++i){
        IMAGE_SECTION_HEADER section{};
        if(!read(sections+i*sizeof(section),&section,sizeof(section)))return r;
        if(section.SizeOfRawData && (section.PointerToRawData>length ||
            section.SizeOfRawData>length-section.PointerToRawData))return r;
        cached.push_back(section);
    }
    r.valid=true;r.machine=file.Machine;r.dll=(file.Characteristics&IMAGE_FILE_DLL)!=0;
    auto map=[&](DWORD address,size_t bytes,unsigned long long& pos){
        if(address<headers){pos=address;return bytes<=headers-address&&pos<=length&&bytes<=length-pos;}
        for(const auto& s:cached){
            if(address<s.VirtualAddress)continue;
            const DWORD delta=address-s.VirtualAddress;
            if(delta>=s.SizeOfRawData||bytes>s.SizeOfRawData-delta)continue;
            const unsigned long long p=static_cast<unsigned long long>(s.PointerToRawData)+delta;
            if(p>length||bytes>length-p)return false;
            pos=p;return true;
        }
        return false;
    };
    // Direct import descriptors only; no dependency resolution or execution.
    auto scanImports=[&](){
        if(!imports.VirtualAddress&&!imports.Size)return true;
        if(!imports.VirtualAddress||imports.Size<sizeof(IMAGE_IMPORT_DESCRIPTOR))return false;
        for(unsigned i=0;i<1024&&i<imports.Size/sizeof(IMAGE_IMPORT_DESCRIPTOR);++i){
            const auto delta=i*sizeof(IMAGE_IMPORT_DESCRIPTOR);
            if(delta>MAXDWORD-imports.VirtualAddress)return false;
            unsigned long long p=0;IMAGE_IMPORT_DESCRIPTOR d{};
            if(!map(imports.VirtualAddress+static_cast<DWORD>(delta),sizeof(d),p)||!read(p,&d,sizeof(d)))return false;
            if(!d.Name&&!d.FirstThunk&&!d.OriginalFirstThunk&&!d.TimeDateStamp&&!d.ForwarderChain)return true;
            if(!d.Name)return false;
            std::string name;bool terminated=false;
            for(unsigned j=0;j<260;++j){
                char ch=0;
                if(j>MAXDWORD-d.Name||!map(d.Name+j,1,p)||!read(p,&ch,1))return false;
                if(!ch){terminated=true;break;}
                if(static_cast<unsigned char>(ch)<32||static_cast<unsigned char>(ch)>126)return false;
                name+=ch;
            }
            if(!terminated||name.empty())return false;
            r.imports.push_back(name);
        }
        return false;
    };
    r.importsReadable=scanImports();
    if(!exports.VirtualAddress&&!exports.Size){r.exportReadable=true;return r;}
    unsigned long long p=0;IMAGE_EXPORT_DIRECTORY table{};
    if(exports.Size<sizeof(table)||!map(exports.VirtualAddress,sizeof(table),p)||!read(p,&table,sizeof(table)))return r;
    if(table.NumberOfNames>65536||table.NumberOfFunctions>65536)return r;
    if(!table.NumberOfNames){r.exportReadable=true;return r;}
    unsigned long long names=0,ordinals=0,functions=0;
    if(!table.NumberOfFunctions||!map(table.AddressOfNames,table.NumberOfNames*4ULL,names)||
       !map(table.AddressOfNameOrdinals,table.NumberOfNames*2ULL,ordinals)||
       !map(table.AddressOfFunctions,table.NumberOfFunctions*4ULL,functions))return r;
    for(DWORD i=0;i<table.NumberOfNames;++i){
        DWORD address=0;WORD ordinal=0;
        if(!read(names+i*4,&address,4)||!read(ordinals+i*2,&ordinal,2)||ordinal>=table.NumberOfFunctions)return r;
        const char expected[]="GameInputCreate";bool match=true;
        for(unsigned j=0;j<sizeof(expected);++j){
            if(address>MAXDWORD-j||!map(address+j,1,p))return r;
            unsigned char actual=0;
            if(!read(p,&actual,1))return r;
            if(actual!=static_cast<unsigned char>(expected[j])){match=false;break;}
        }
        if(match){
            DWORD target=0;
            if(!read(functions+ordinal*4,&target,4)||!target)return r;
            // Forwarded exports are not the project's direct implementation.
            if(target>=exports.VirtualAddress&&target-exports.VirtualAddress<exports.Size)return r;
            if(!map(target,1,p))return r;
            r.create=true;
        }
    }
    r.exportReadable=true;return r;
}
inline Image Inspect(const std::vector<unsigned char>& b) {
    return InspectReader(b.size(),[&](unsigned long long p,void* out,size_t n){
        if(p>b.size()||n>b.size()-p)return false;
        std::memcpy(out,b.data()+static_cast<size_t>(p),n);return true;
    });
}
inline Image Read(const std::wstring& path) {
    HANDLE h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,
        nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return {};
    struct Close{HANDLE h;~Close(){CloseHandle(h);}} close{h};
    LARGE_INTEGER size{};
    if(!GetFileSizeEx(h,&size)||size.QuadPart<=0)return {};
    const auto length=static_cast<unsigned long long>(size.QuadPart);
    // Random-access bounded reads: even large EXEs need no whole-file allocation.
    return InspectReader(length,[&](unsigned long long p,void* out,size_t n){
        if(p>length||n>length-p||n>MAXDWORD)return false;
        LARGE_INTEGER offset{};offset.QuadPart=static_cast<LONGLONG>(p);
        DWORD got=0;
        return SetFilePointerEx(h,offset,nullptr,FILE_BEGIN)&&
            ReadFile(h,out,static_cast<DWORD>(n),&got,nullptr)&&got==n;
    });
}
inline const wchar_t* Architecture(WORD m){
    switch(m){case IMAGE_FILE_MACHINE_I386:return L"x86";case IMAGE_FILE_MACHINE_AMD64:return L"x64";case IMAGE_FILE_MACHINE_ARM64:return L"ARM64";default:return L"unknown";}
}
inline std::wstring Report(const Image& dll,const Image* game){
    std::wostringstream s;
    s<<L"STATIC PE COMPATIBILITY CHECK (no DLL execution)\r\n";
    if(!dll.valid)s<<L"DLL: unreadable, unsupported, invalid PE.\r\n";
    else {
        s<<L"DLL architecture: "<<Architecture(dll.machine)<<L"\r\nDLL flag: "<<(dll.dll?L"yes":L"NO")<<L"\r\n";
        s<<L"GameInputCreate: "<<(!dll.exportReadable?L"unverified":dll.create?L"present (direct)":L"NOT FOUND")<<L"\r\n";
    }
    if(dll.valid){
        s<<L"Direct imports: ";
        if(!dll.importsReadable)s<<L"unverified";
        else if(dll.imports.empty())s<<L"none";
        else for(const auto& name:dll.imports)s<<std::wstring(name.begin(),name.end())<<L" ";
        s<<L"\r\n";
    }
    if(game){
        if(!game->valid)s<<L"Game executable: unreadable, unsupported, invalid PE.\r\n";
        else {
            s<<L"Game architecture: "<<Architecture(game->machine)<<L"\r\n";
            if(game->dll)s<<L"Selected game file is a DLL, not an EXE.\r\n";
            else if(dll.valid)s<<L"Architecture comparison: "<<(dll.machine==game->machine?L"match":L"MISMATCH")<<L"\r\n";
        }
    }else s<<L"No game executable selected.\r\n";
    s<<L"Static check only: does not certify game, Wine, dependencies or ABI compatibility.";
    return s.str();
}
}

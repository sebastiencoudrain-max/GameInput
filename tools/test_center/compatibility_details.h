#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <winver.h>
#include <string>
#include <vector>
#include <sstream>
#include <cwctype>
#pragma comment(lib,"bcrypt.lib")
#pragma comment(lib,"version.lib")
namespace compatibility_view {
inline std::wstring Version(const std::wstring& path){
    DWORD ignored=0,n=GetFileVersionInfoSizeW(path.c_str(),&ignored);
    if(!n||n>4*1024*1024)return L"unavailable";
    std::vector<unsigned char> data(n);
    if(!GetFileVersionInfoW(path.c_str(),0,n,data.data()))return L"unavailable";
    VS_FIXEDFILEINFO* info=nullptr;UINT length=0;
    if(!VerQueryValueW(data.data(),L"\\",reinterpret_cast<void**>(&info),&length)||
       length<sizeof(*info)||!info||info->dwSignature!=0xfeef04bd)return L"unavailable";
    std::wostringstream out;
    out<<HIWORD(info->dwFileVersionMS)<<L"."<<LOWORD(info->dwFileVersionMS)<<L"."
       <<HIWORD(info->dwFileVersionLS)<<L"."<<LOWORD(info->dwFileVersionLS);
    if(info->dwFileFlags&info->dwFileFlagsMask&VS_FF_PRERELEASE)out<<L" (pre-release)";
    return out.str();
}
inline std::wstring Sha256(const std::wstring& path){
    HANDLE file=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return {};
    struct Resources {
        HANDLE file;BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;
        ~Resources(){if(hash)BCryptDestroyHash(hash);if(alg)BCryptCloseAlgorithmProvider(alg,0);CloseHandle(file);}
    } r{file};
    if(BCryptOpenAlgorithmProvider(&r.alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return {};
    DWORD size=0,got=0;
    if(BCryptGetProperty(r.alg,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&size),sizeof(size),&got,0)<0||
       got!=sizeof(size)||!size||size>1024*1024)return {};
    // Declare object storage before hash creation; destroy the hash explicitly
    // before storage is freed, including early-return paths.
    std::vector<unsigned char> object(size),buffer(64*1024);
    struct HashLifetime { BCRYPT_HASH_HANDLE& h;~HashLifetime(){if(h){BCryptDestroyHash(h);h=nullptr;}} } lifetime{r.hash};
    if(BCryptCreateHash(r.alg,&r.hash,object.data(),size,nullptr,0,0)<0)return {};
    for(;;){
        DWORD n=0;if(!ReadFile(file,buffer.data(),static_cast<DWORD>(buffer.size()),&n,nullptr))return {};
        if(!n)break;
        if(BCryptHashData(r.hash,buffer.data(),n,0)<0)return {};
    }
    unsigned char digest[32]{};
    if(BCryptFinishHash(r.hash,digest,sizeof(digest),0)<0)return {};
    const wchar_t* hex=L"0123456789abcdef";std::wstring result;
    for(auto byte:digest){result+=hex[byte>>4];result+=hex[byte&15];}
    return result;
}
// Compare only an unambiguous entry for the packaged DLL, never an archive hash.
enum class ChecksumStatus { Match, Mismatch, Missing, Invalid, Unavailable };
inline ChecksumStatus CompareManifest(const std::wstring& manifest,const std::wstring& actual) {
    auto hex=[](const std::wstring& s){
        if(s.size()!=64)return false;
        for(auto c:s)if(!((c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'f')||(c>=L'A'&&c<=L'F')))return false;
        return true;
    };
    if(!hex(actual))return ChecksumStatus::Unavailable;
    std::wistringstream lines(manifest);
    std::wstring line,expected;
    while(std::getline(lines,line)){
        if(!line.empty()&&line.back()==L'\r')line.pop_back();
        if(line.empty())continue;
        auto split=line.find_first_of(L" \t");
        if(split==std::wstring::npos)continue;
        auto start=line.find_first_not_of(L" \t",split);
        if(start==std::wstring::npos)continue;
        auto name=line.substr(start);
        if(!name.empty()&&name[0]==L'*')name.erase(0,1);
        if(name!=L"gameinput.dll"&&name!=L"./gameinput.dll")continue;
        auto digest=line.substr(0,split);
        if(!hex(digest)||!expected.empty())return ChecksumStatus::Invalid;
        expected=digest;
    }
    if(expected.empty())return ChecksumStatus::Missing;
    return _wcsicmp(expected.c_str(),actual.c_str())==0?ChecksumStatus::Match:ChecksumStatus::Mismatch;
}
inline ChecksumStatus VerifyManifest(const std::wstring& path,const std::wstring& actual) {
    HANDLE h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_FILE_NOT_FOUND?ChecksumStatus::Missing:ChecksumStatus::Unavailable;
    struct Close{HANDLE h;~Close(){CloseHandle(h);}} close{h};
    LARGE_INTEGER size{};
    if(!GetFileSizeEx(h,&size)||size.QuadPart<0||size.QuadPart>65536)return ChecksumStatus::Invalid;
    std::string bytes(static_cast<size_t>(size.QuadPart),'\0');DWORD n=0;
    if(!bytes.empty()&&(!ReadFile(h,&bytes[0],static_cast<DWORD>(bytes.size()),&n,nullptr)||n!=bytes.size()))return ChecksumStatus::Unavailable;
    if(bytes.size()>=3&&bytes.compare(0,3,"\xef\xbb\xbf")==0)bytes.erase(0,3);
    return CompareManifest(std::wstring(bytes.begin(),bytes.end()),actual);
}
inline const wchar_t* ChecksumText(ChecksumStatus s){
    switch(s){
    case ChecksumStatus::Match:return L"MATCH";
    case ChecksumStatus::Mismatch:return L"MISMATCH";
    case ChecksumStatus::Missing:return L"no gameinput.dll entry or no manifest";
    case ChecksumStatus::Invalid:return L"invalid or ambiguous manifest";
    default:return L"unavailable";
    }
}
inline std::wstring Details(const std::wstring& path){
    auto hash=Sha256(path);
    std::wstring result=L"\r\nDLL file version: "+Version(path)+L"\r\nSHA-256: "+(hash.empty()?L"unavailable":hash);
    auto pos=path.find_last_of(L"\\/");
    if(pos!=std::wstring::npos)result+=std::wstring(L"\r\nAdjacent SHA256.txt: ")+ChecksumText(VerifyManifest(path.substr(0,pos+1)+L"SHA256.txt",hash));
    result+=L"\r\nA match verifies bytes against this local manifest, not authenticity. Use the exact trusted release manifest.";
    wchar_t overrides[1024]{};
    DWORD n=GetEnvironmentVariableW(L"WINEDLLOVERRIDES",overrides,1024);
    result+=L"\r\nWINEDLLOVERRIDES (current diagnostic process): ";
    result+=(n&&n<1024)?overrides:L"not set or too long";
    result+=L"\r\nUnder Wine/Proton, check the game launch environment for gameinput=n,b; preserve other overrides.";
    return result;
}
}

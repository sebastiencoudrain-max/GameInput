#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <cwctype>
#include <algorithm>
namespace log_view {
constexpr DWORD TailLimit=256*1024;
enum class Status { Ok, Missing, Unavailable };
struct Snapshot { Status status=Status::Unavailable; bool truncated=false; std::wstring text; };
inline std::wstring Path(const std::wstring& directory,unsigned archive) {
    if(directory.empty()||archive>9)return {};
    return directory+L"gameinput.log"+(archive?L"."+std::to_wstring(archive):L"");
}
inline Snapshot Read(const std::wstring& path) {
    Snapshot r;
    if(path.empty())return r;
    // Allow the writer to append and rotate while this short read is open.
    HANDLE h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE){
        if(GetLastError()==ERROR_FILE_NOT_FOUND||GetLastError()==ERROR_PATH_NOT_FOUND)r.status=Status::Missing;
        return r;
    }
    struct Close { HANDLE h; ~Close(){CloseHandle(h);} } close{h};
    LARGE_INTEGER size{},offset{};
    if(!GetFileSizeEx(h,&size)||size.QuadPart<0)return r;
    r.truncated=size.QuadPart>TailLimit;
    offset.QuadPart=r.truncated?size.QuadPart-TailLimit:0;
    if(!SetFilePointerEx(h,offset,nullptr,FILE_BEGIN))return r;
    std::string bytes(static_cast<size_t>(size.QuadPart-offset.QuadPart),'\0');
    DWORD n=0;
    if(!bytes.empty()&&!ReadFile(h,&bytes[0],static_cast<DWORD>(bytes.size()),&n,nullptr))return r;
    bytes.resize(n);
    if(r.truncated){
        auto first=bytes.find('\n');
        bytes=first==std::string::npos?std::string{}:bytes.substr(first+1);
    }
    if(!bytes.empty()){
        UINT cp=CP_UTF8;
        int count=MultiByteToWideChar(cp,MB_ERR_INVALID_CHARS,bytes.data(),static_cast<int>(bytes.size()),nullptr,0);
        if(!count){cp=CP_ACP;count=MultiByteToWideChar(cp,0,bytes.data(),static_cast<int>(bytes.size()),nullptr,0);}
        if(!count)return r;
        r.text.resize(count);
        if(!MultiByteToWideChar(cp,0,bytes.data(),static_cast<int>(bytes.size()),&r.text[0],count))return r;
        for(auto& ch:r.text)if(!ch)ch=L' ';
    }
    r.status=Status::Ok;
    return r;
}
inline std::wstring Lower(std::wstring text) {
    for(auto& c:text)c=static_cast<wchar_t>(std::towlower(c));
    return text;
}
// Match the severity field, not arbitrary text in the message.
inline std::wstring Severity(const std::wstring& line) {
    auto pos=line.find(L" [");
    if(pos==std::wstring::npos)return {};
    auto end=line.find(L']',pos+2);
    return end==std::wstring::npos?L"":Lower(line.substr(pos+2,end-pos-2));
}
enum class Tone { Normal, Error, Warning, Info, Detail };
inline Tone LineTone(const std::wstring& line) {
    const auto severity=Severity(line);
    if(severity==L"error"||severity==L"fatal")return Tone::Error;
    if(severity==L"warning")return Tone::Warning;
    if(severity==L"info"||severity==L"notice")return Tone::Info;
    if(severity==L"debug"||severity==L"trace")return Tone::Detail;
    return Tone::Normal;
}
struct ColorRun { long begin=0,end=0; Tone tone=Tone::Normal; };
struct StyledText { std::wstring text; std::vector<ColorRun> runs; };
// Rich Edit uses one character position per paragraph break (CR).
// Keep the full bounded snapshot, but limit formatting operations.
inline StyledText Style(const std::wstring& input) {
    StyledText result;
    size_t start=0;
    while(start<input.size()){
        auto end=input.find(L'\n',start);
        if(end==std::wstring::npos)end=input.size();
        auto line=input.substr(start,end-start);
        if(!line.empty()&&line.back()==L'\r')line.pop_back();
        // Embedded CR characters must not change the character offsets.
        for(auto& c:line)if(c==L'\r')c=L' ';
        const long begin=static_cast<long>(result.text.size());
        result.text+=line;
        const long finish=static_cast<long>(result.text.size());
        if(end<input.size())result.text+=L'\r';
        const auto tone=LineTone(line);
        if(tone!=Tone::Normal&&finish>begin&&result.runs.size()<4096){
            if(!result.runs.empty()&&result.runs.back().tone==tone&&result.runs.back().end+1==begin)
                result.runs.back().end=finish;
            else result.runs.push_back({begin,finish,tone});
        }
        start=end+1;
    }
    return result;
}
inline std::wstring Filter(const std::wstring& text,const std::wstring& severity,const std::wstring& query) {
    const auto level=Lower(severity),needle=Lower(query);
    std::wstring result;
    size_t start=0;
    while(start<text.size()){
        auto end=text.find(L'\n',start);
        if(end==std::wstring::npos)end=text.size();
        auto line=text.substr(start,end-start);
        if(!line.empty()&&line.back()==L'\r')line.pop_back();
        auto actual=Severity(line);
        if((level.empty()||actual==level||(level==L"error"&&actual==L"fatal"))&&
           (needle.empty()||Lower(line).find(needle)!=std::wstring::npos)){
            result+=line;result+=L"\r\n";
        }
        start=end+1;
    }
    return result;
}
}

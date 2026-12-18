#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <cwctype>
#include <cwchar>
#include <algorithm>
namespace log_view {
constexpr DWORD TailLimit=256*1024;
enum class Status { Ok, Missing, Unavailable };
struct Snapshot { Status status=Status::Unavailable; bool truncated=false; std::wstring text; };
inline std::wstring Path(const std::wstring& directory,unsigned archive) {
    if(directory.empty()||archive>9)return {};
    return directory+L"gameinput.log"+(archive?L"."+std::to_wstring(archive):L"");
}
// Unified logs are immutable session names. List newest first and never
// rename/delete them; keep the old archive entries for specialized DLLs.
inline bool UnifiedName(const std::wstring& name){
    const std::wstring prefix=L"gameinput-unified-",suffix=L".log";
    if(name.size()<=prefix.size()+suffix.size()||name.compare(0,prefix.size(),prefix)||
       name.compare(name.size()-suffix.size(),suffix.size(),suffix))return false;
    const auto middle=name.substr(prefix.size(),name.size()-prefix.size()-suffix.size());
    const auto dash=middle.find(L'-');
    if(dash==std::wstring::npos||dash==0||dash+1==middle.size()||dash>10||middle.size()-dash-1>20)return false;
    for(size_t i=0;i<middle.size();++i)if(i!=dash&&(middle[i]<L'0'||middle[i]>L'9'))return false;
    return true;
}
struct LogFile {std::wstring label,path;};
inline std::vector<LogFile> Files(const std::wstring& directory){
    std::vector<LogFile> files;if(directory.empty())return files;
    struct Item{std::wstring name;FILETIME time;};
    std::vector<Item> latest;
    const auto newer=[](const Item& a,const Item& b){const auto cmp=CompareFileTime(&a.time,&b.time);return cmp?cmp>0:a.name>b.name;};
    WIN32_FIND_DATAW data{};HANDLE search=FindFirstFileW((directory+L"gameinput-unified-*.log").c_str(),&data);
    if(search!=INVALID_HANDLE_VALUE){
        struct End{HANDLE handle;~End(){FindClose(handle);}} end{search};
        do {if(!(data.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&UnifiedName(data.cFileName)){
                latest.push_back({data.cFileName,data.ftLastWriteTime});
                std::sort(latest.begin(),latest.end(),newer);if(latest.size()>64)latest.pop_back();
            }}while(FindNextFileW(search,&data));
    }
    for(const auto& item:latest)files.push_back({item.name,directory+item.name});
    for(unsigned i=0;i<10;++i)files.push_back({i?L"Legacy archive ."+std::to_wstring(i):std::wstring(L"Legacy current log"),Path(directory,i)});
    return files;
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
    // A trace may end mid-record on disk failure or concurrent append.
    const auto slash=path.find_last_of(L"\\/");
    if(UnifiedName(slash==std::wstring::npos?path:path.substr(slash+1))&&!bytes.empty()&&bytes.back()!='\n'){
        const auto last=bytes.find_last_of('\n');
        bytes.resize(last==std::string::npos?0:last+1);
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
    if(end==std::wstring::npos)return {};
    const auto severity=Lower(line.substr(pos+2,end-pos-2));
    if(severity.compare(0,4,L"tid=")!=0)return severity;
    // Unified trace: classify exact structured event prefixes, not arbitrary
    // substrings. Unknown/new fields are still displayed with All levels.
    if(end+2>=line.size())return {};
    const auto body=line.substr(end+2);
    auto starts=[&](const wchar_t* name){return body.compare(0,std::wcslen(name),name)==0;};
    if(starts(L"backend failed=")||starts(L"backend selection failed")||starts(L"trace_write_failed")||starts(L"invalid Backend/Hybrid"))return L"error";
    if(starts(L"trace_limit_reached")||starts(L"observation unavailable")||starts(L"rumble rejected")||starts(L"hybrid stop barrier pending"))return L"warning";
    if(starts(L"GameInput unified ")||starts(L"backend selected=")||starts(L"runtime_info ")||starts(L"connect ")||starts(L"disconnect "))return L"info";
    if(starts(L"session_")||starts(L"api_gap ")||starts(L"heartbeat ")||starts(L"correlation rejections ")||starts(L"trace_health "))return L"debug";
    return {};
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

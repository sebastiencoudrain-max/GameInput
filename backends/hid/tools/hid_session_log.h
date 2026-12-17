#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include <cstdint>

namespace research_log {
inline std::wstring ModuleDirectory(){
    std::vector<wchar_t> b(32768);
    const DWORD n=GetModuleFileNameW(nullptr,b.data(),static_cast<DWORD>(b.size()));
    if(!n||n>=b.size())return {};
    std::wstring p(b.data(),n);
    const auto i=p.find_last_of(L"\\/");
    return i==std::wstring::npos?std::wstring{}:p.substr(0,i+1);
}
inline std::wstring Stamp(bool file=false){
    SYSTEMTIME t{};GetLocalTime(&t);
    std::wostringstream o;o<<std::setfill(L'0')<<std::setw(4)<<t.wYear
        <<L"-"<<std::setw(2)<<t.wMonth<<L"-"<<std::setw(2)<<t.wDay
        <<(file?L"_":L" ")<<std::setw(2)<<t.wHour<<(file?L"-":L":")
        <<std::setw(2)<<t.wMinute<<(file?L"-":L":")<<std::setw(2)<<t.wSecond
        <<L"."<<std::setw(3)<<t.wMilliseconds;
    return o.str();
}
class Session {
    HANDLE handle=INVALID_HANDLE_VALUE;
    std::wstring path;
    DWORD error=ERROR_SUCCESS;
    uint64_t written=0;
    static constexpr uint64_t Limit=8*1024*1024;
    bool Write(const std::string& data){
        if(handle==INVALID_HANDLE_VALUE)return false;
        if(data.size()>Limit-written){error=ERROR_FILE_TOO_LARGE;return false;}
        DWORD count=0;
        if(!WriteFile(handle,data.data(),static_cast<DWORD>(data.size()),&count,nullptr)||count!=data.size()){
            error=GetLastError();if(!error)error=ERROR_WRITE_FAULT;
            return false;
        }
        written+=count;
        if(!FlushFileBuffers(handle)){error=GetLastError();return false;}
        return true;
    }
public:
    Session()=default;
    Session(const Session&)=delete;
    Session& operator=(const Session&)=delete;
    ~Session(){Close();}
    bool Open(const std::wstring& directory,bool smoke=false,const wchar_t* prefix=nullptr){
        Close();error=ERROR_SUCCESS;written=0;path.clear();
        if(directory.empty()){error=ERROR_PATH_NOT_FOUND;return false;}
        for(unsigned attempt=0;attempt<32;++attempt){
            path=directory+(prefix?prefix:(smoke?L"hid-correlation-smoke-":L"hid-correlation-"))+Stamp(true)
                +L"-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(attempt)+L".log";
            handle=CreateFileW(path.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,
                FILE_ATTRIBUTE_NORMAL,nullptr);
            if(handle!=INVALID_HANDLE_VALUE){error=ERROR_SUCCESS;return Write("\xef\xbb\xbf");}
            error=GetLastError();
            if(error!=ERROR_FILE_EXISTS&&error!=ERROR_ALREADY_EXISTS)break;
        }
        return false;
    }
    bool Record(const std::wstring& event,const std::wstring& body){
        if(!Ready())return false;
        const auto text=L"\r\n========== "+Stamp()+L" | "+event+L" ==========\r\n"+body+L"\r\n";
        if(text.size()>Limit){error=ERROR_FILE_TOO_LARGE;return false;}
        const int chars=static_cast<int>(text.size());
        const int bytes=WideCharToMultiByte(CP_UTF8,0,text.data(),chars,nullptr,0,nullptr,nullptr);
        if(bytes<=0){error=GetLastError();return false;}
        std::string utf8(static_cast<size_t>(bytes),'\0');
        if(WideCharToMultiByte(CP_UTF8,0,text.data(),chars,&utf8[0],bytes,nullptr,nullptr)!=bytes){
            error=GetLastError();return false;
        }
        return Write(utf8);
    }
    bool Ready()const{return handle!=INVALID_HANDLE_VALUE&&error==ERROR_SUCCESS;}
    DWORD Error()const{return error;}
    const std::wstring& Path()const{return path;}
    void Close(){if(handle!=INVALID_HANDLE_VALUE){CloseHandle(handle);handle=INVALID_HANDLE_VALUE;}}
};
}

#pragma once
#include "aixlog.hpp"
#include <windows.h>
#include <mutex>
#include <sstream>
#include <string>

namespace game_logging {
// A single writer per DLL instance. Open only for each complete record,
// allowing ordinary DLL unload and avoiding a persistent file handle.
// Concurrent game processes sharing the same directory are not supported.
class RotatingSink : public AixLog::SinkFormat {
    std::wstring path_;
    unsigned long long limit_;
    unsigned archives_;
    std::mutex mutex_;
    std::wstring Archive(unsigned index) const {
        return path_+L"."+std::to_wstring(index);
    }
    bool Rotate() {
        if(!archives_) return DeleteFileW(path_.c_str()) ||
            GetLastError()==ERROR_FILE_NOT_FOUND;
        // Never delete the active file until its rename succeeds.
        for(unsigned i=archives_;i>1;--i) {
            auto from=Archive(i-1),to=Archive(i);
            if(!MoveFileExW(from.c_str(),to.c_str(),MOVEFILE_REPLACE_EXISTING)) {
                if(GetLastError()!=ERROR_FILE_NOT_FOUND) return false;
            }
        }
        auto first=Archive(1);
        return MoveFileExW(path_.c_str(),first.c_str(),MOVEFILE_REPLACE_EXISTING)!=FALSE;
    }
public:
    RotatingSink(AixLog::Severity level,std::wstring path,
                 unsigned long long limit,unsigned archives)
        : SinkFormat(level,"%Y-%m-%d %H:%M:%S.#ms [#severity] (#tag_func)"),
          path_(std::move(path)),limit_(limit),archives_(archives) {}
    // Exposed internally for deterministic rotation tests.
    bool Append(const std::string& record) {
        std::lock_guard<std::mutex> lock(mutex_);
        if(path_.empty() || record.empty() || record.size()>limit_ || record.size()>MAXDWORD)
            return false;
        WIN32_FILE_ATTRIBUTE_DATA info{};
        if(GetFileAttributesExW(path_.c_str(),GetFileExInfoStandard,&info)) {
            if(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return false;
            const auto size=(static_cast<unsigned long long>(info.nFileSizeHigh)<<32)|info.nFileSizeLow;
            if(size>limit_-record.size() && !Rotate()) return false;
        } else if(GetLastError()!=ERROR_FILE_NOT_FOUND) return false;
        HANDLE file=CreateFileW(path_.c_str(),FILE_APPEND_DATA,FILE_SHARE_READ,
            nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file==INVALID_HANDLE_VALUE) return false;
        DWORD written=0;
        const bool ok=WriteFile(file,record.data(),static_cast<DWORD>(record.size()),&written,nullptr)
            && written==record.size();
        CloseHandle(file);
        return ok;
    }
    void log(const AixLog::Metadata& metadata,const std::string& message) override {
        try {
            std::ostringstream line;
            line << "[tid=" << GetCurrentThreadId() << "] ";
            do_log(line,metadata,message);
            Append(line.str());
        } catch (...) {} // logging must not affect game API results
    }
};
}

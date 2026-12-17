#include "../../../backends/xinput/integration/rotating_log.h"
#include <cassert>
#include <cstdio>
static unsigned Size(const std::wstring& path) {
    WIN32_FILE_ATTRIBUTE_DATA a{};
    return GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&a)?a.nFileSizeLow:0;
}
int main() {
    wchar_t dir[MAX_PATH]{}, temp[MAX_PATH]{};
    assert(GetTempPathW(MAX_PATH,dir)>0);
    assert(GetTempFileNameW(dir,L"gil",0,temp));
    assert(DeleteFileW(temp));
    std::wstring path=std::wstring(temp)+L"-\u00e9.log";
    game_logging::RotatingSink sink(AixLog::Severity::info,path,16,2);
    for(unsigned i=0;i<8;++i) assert(sink.Append("12345678"));
    assert(Size(path)==16 && Size(path+L".1")==16 && Size(path+L".2")==16);
    assert(!sink.Append(std::string(17,'x')));
    assert(Size(path)==16);
    assert(DeleteFileW(path.c_str()));
    assert(DeleteFileW((path+L".1").c_str()));
    assert(DeleteFileW((path+L".2").c_str()));
    game_logging::RotatingSink noArchives(AixLog::Severity::info,path,8,0);
    assert(noArchives.Append("12345678"));
    assert(noArchives.Append("abc"));
    assert(Size(path)==3 && !Size(path+L".1"));
    assert(DeleteFileW(path.c_str()));
    std::puts("Unicode path, bounded log rotation and no-archive mode passed.");
}

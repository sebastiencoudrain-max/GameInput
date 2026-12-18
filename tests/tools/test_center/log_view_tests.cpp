#include "../../../tools/test_center/log_view.h"
#include <cassert>
#include <cstdio>
int main(){
    const std::wstring lines=L"[tid=42] 2026-12-14 12:00:00.000 [INFO] (test) hello ERROR\r\n[tid=42] 2026-12-14 12:00:01.000 [ERROR] (test) Failure\r\n[tid=43] 2026-12-14 12:00:02.000 [FATAL] (test) failure\r\n";
    auto styled=log_view::Style(lines);
    assert(styled.text.find(L'\n')==std::wstring::npos);
    assert(styled.runs.size()==2); // adjacent error/fatal share a run
    assert(styled.runs[0].tone==log_view::Tone::Info&&styled.runs[0].begin==0);
    assert(styled.runs[1].tone==log_view::Tone::Error);
    assert(styled.text.substr(styled.runs[1].begin,styled.runs[1].end-styled.runs[1].begin).find(L"[FATAL]")!=std::wstring::npos);
    assert(log_view::LineTone(L"date [WARNING] text")==log_view::Tone::Warning);
    assert(log_view::LineTone(L"date [TRACE] text")==log_view::Tone::Detail);
    assert(log_view::LineTone(L"unstructured error")==log_view::Tone::Normal);
    auto errors=log_view::Filter(lines,L"error",L"FAILURE");
    assert(errors.find(L"[INFO]")==std::wstring::npos);
    assert(errors.find(L"[ERROR]")!=std::wstring::npos);
    assert(errors.find(L"[FATAL]")!=std::wstring::npos);
    assert(log_view::Filter(lines,L"debug",L"").empty());
    assert(log_view::Filter(lines,L"",L"hello").find(L"[INFO]")!=std::wstring::npos);
    assert(log_view::Path(L"C:\\game\\",2)==L"C:\\game\\gameinput.log.2");
    assert(log_view::Path(L"C:\\game\\",10).empty());
    assert(log_view::UnifiedName(L"gameinput-unified-123-1234567.log"));
    assert(!log_view::UnifiedName(L"gameinput-unified-123-user.log"));
    assert(!log_view::UnifiedName(L"gameinput-unified-123-123.log.bak"));
    assert(log_view::LineTone(L"123 [tid=2] api_gap name=v0_create_dispatcher count=2")==log_view::Tone::Detail);
    assert(log_view::LineTone(L"124 [tid=2] trace_limit_reached bytes=10")==log_view::Tone::Warning);
    assert(log_view::LineTone(L"125 [tid=2] backend failed=xinput hr=80004005")==log_view::Tone::Error);
    wchar_t dir[MAX_PATH]{}, temp[MAX_PATH]{};
    assert(GetTempPathW(MAX_PATH,dir)>0);
    assert(GetTempFileNameW(dir,L"giv",0,temp));
    HANDLE h=CreateFileW(temp,GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,
        nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    assert(h!=INVALID_HANDLE_VALUE);
    std::string bytes(log_view::TailLimit+10,'x');
    bytes+="\n[info] tail marker\n";
    DWORD written=0;
    assert(WriteFile(h,bytes.data(),static_cast<DWORD>(bytes.size()),&written,nullptr));
    assert(written==bytes.size());
    auto snapshot=log_view::Read(temp);
    assert(snapshot.status==log_view::Status::Ok && snapshot.truncated);
    assert(snapshot.text==L"[info] tail marker\n");
    CloseHandle(h);
    assert(DeleteFileW(temp));
    assert(log_view::Read(temp).status==log_view::Status::Missing);
    std::puts("Log viewer: field filtering, search, archive bounds and bounded file tail passed.");
}

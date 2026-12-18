#include "unified_log_report.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
// Standalone/offline command-line tool. Intentionally no network or writes.
static int run(const std::filesystem::path& path,const std::string& evidence,const std::string& distribution){
    std::error_code ec;const auto size=std::filesystem::file_size(path,ec);
    if(ec||size>1024ull*1024ull*1024ull){std::cerr<<"Cannot read journal or journal exceeds 1 GiB.\n";return 1;}
    std::ifstream stream(path,std::ios::binary);compat::LogSummary summary;
    if(!stream||!compat::readLog(stream,summary)){std::cerr<<"No recognized complete unified log records.\n";return 1;}
    const auto report=summary.render(evidence,distribution);
    if(report.empty()){std::cerr<<"Invalid report options or report exceeds its bounds.\n";return 1;}
    std::cout<<report;return std::cout?0:1;
}
#ifdef _WIN32
static std::string ascii(const wchar_t* text){std::string result;for(;*text;++text){if(*text<32||*text>126)return {};result.push_back(static_cast<char>(*text));}return result;}
int wmain(int argc,wchar_t** argv){
    if(argc==3||argc==4)return run(argv[1],ascii(argv[2]),argc==4?ascii(argv[3]):"unknown");
#else
int main(int argc,char** argv){
    if(argc==3||argc==4)return run(argv[1],argv[2],argc==4?argv[3]:"unknown");
#endif
    std::cerr<<"Usage: unified-log-report <log> <fixture|testimony|reproduction> [distribution]\n";return 2;
}

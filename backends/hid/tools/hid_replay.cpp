#include "hid_autonomous.h"
#include <fstream>
#include <iostream>
#include <cstring>
int main(int argc,char** argv){
    if(argc==2&&!std::strcmp(argv[1],"--autotest")){auto r=autonomous::Run();std::cout<<r.text;return r.failures?1:0;}
    if(argc==3&&!std::strcmp(argv[1],"--simulate")){
        for(unsigned i=0;i<replay::Names().size();++i)if(!std::strcmp(argv[2],replay::Names()[i])){
            std::cout<<replay::SimulationReport(i);return 0;
        }
    }
    if(argc==3&&!std::strcmp(argv[1],"--replay")){
        std::ifstream in(argv[2],std::ios::binary);if(!in){std::cerr<<"Cannot open log\n";return 2;}
        auto s=replay::Parse(in);std::cout<<replay::Report(s);return s.invalid?2:0;
    }
    std::cout<<"hid_replay --autotest\n"
             <<"hid_replay --simulate normal|hid-only|duplicates|reassignment|disappearance|held-button\n"
             <<"hid_replay --replay session.log\n";return argc==1?0:2;
}

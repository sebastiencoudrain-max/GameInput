#include "../../unified/xinput_win32.hpp"
#include "../../backends/xinput/integration/gamepad_conversion.h"
#include <cstdlib>
#include <iostream>

using namespace unified;
namespace {
XINPUT_STATE sample{};
XINPUT_VIBRATION last{};
DWORD readCode=ERROR_SUCCESS,writeCode=ERROR_SUCCESS,target=99;
DWORD WINAPI get(DWORD slot,XINPUT_STATE* out) {
    target=slot;*out=sample;return readCode;
}
DWORD WINAPI set(DWORD slot,XINPUT_VIBRATION* value) {
    target=slot;last=*value;return writeCode;
}
void check(bool value,const char* why){if(!value){std::cerr<<"FAIL "<<why<<"\n";std::exit(1);}}
}
int main(){
    Win32XInputTransport port(get,set);
    XInputSample raw{};
    sample.Gamepad.sThumbLX=-32768;sample.Gamepad.sThumbLY=32767;
    sample.Gamepad.sThumbRX=32767;sample.Gamepad.sThumbRY=-32768;
    sample.Gamepad.bLeftTrigger=99;sample.Gamepad.bRightTrigger=255;
    for(unsigned mask=0;mask<=65535;++mask){
        sample.Gamepad.wButtons=static_cast<WORD>(mask);
        check(port.read(3,raw)==SampleStatus::connected&&target==3,"native transport");
        const auto mapped=convert(raw);
        GameInputGamepadState reference{};
        ConvertXInputToGameInput(sample,&reference);
        check(mapped.buttons==static_cast<std::uint32_t>(reference.buttons)&&
            mapped.leftThumbstickX==reference.leftThumbstickX&&
            mapped.leftThumbstickY==reference.leftThumbstickY&&
            mapped.rightThumbstickX==reference.rightThumbstickX&&
            mapped.rightThumbstickY==reference.rightThumbstickY&&
            mapped.leftTrigger==reference.leftTrigger&&mapped.rightTrigger==reference.rightTrigger,
            "legacy GameInput value parity");
    }
    readCode=ERROR_DEVICE_NOT_CONNECTED;check(port.read(0,raw)==SampleStatus::disconnected,"absent");
    readCode=ERROR_GEN_FAILURE;check(port.read(0,raw)==SampleStatus::unavailable,"transient");
    check(port.read(4,raw)==SampleStatus::unavailable,"invalid slot");
    const auto& d=port.diagnostics().slots()[0];
    check(d.entries[1].code==ERROR_DEVICE_NOT_CONNECTED&&d.entries[1].count==1&&
        d.entries[2].code==ERROR_GEN_FAILURE&&d.entries[2].count==1,"native result codes counted unchanged");
    check(port.outputAvailable()&&port.set(2,100,200)&&target==2&&last.wLeftMotorSpeed==100&&
        last.wRightMotorSpeed==200,"native output order");
    writeCode=ERROR_GEN_FAILURE;check(!port.set(2,0,0),"native output error");
    Win32XInputTransport missing(nullptr,nullptr);
    check(missing.read(0,raw)==SampleStatus::unavailable&&!missing.outputAvailable()&&
        !missing.set(0,0,0),"missing function pointers");
    check(missing.diagnostics().slots()[0].missing==1,"missing function recorded separately");
    Win32XInputTransport disabled(get,set,false);
    check(disabled.read(0,raw)==SampleStatus::unavailable&&!disabled.diagnostics().slots()[0].entries[2].count,"diagnostic opt-out");
    std::cout<<"65536 legacy GameInput value parity cases and Win32 adapter checks passed\n";
}

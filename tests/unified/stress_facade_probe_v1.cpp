#define NOMINMAX
#include <windows.h>
#include <v1/GameInput.h>
#include "stress_facade_common.hpp"
namespace gi1=GameInput::v1;
void StressV1(IUnknown* base,StressShared& shared){
    gi1::IGameInput* input=nullptr;
    if(FAILED(base->QueryInterface(__uuidof(gi1::IGameInput),reinterpret_cast<void**>(&input)))||!input){shared.failed=true;return;}
    if(!checkDispatcher<gi1::IGameInput,gi1::IGameInputDispatcher>(input)){shared.failed=true;input->Release();return;}
    gi1::IGameInputDevice* byString=nullptr;
    if(input->FindDeviceFromPlatformString(L"unified-stress",&byString)!=E_NOTIMPL||byString){shared.failed=true;if(byString)byString->Release();input->Release();return;}
    stressReader<gi1::IGameInput,gi1::IGameInputReading,gi1::GameInputGamepadState>(input,gi1::GameInputKindGamepad,shared,shared.v1Reads,
        [](gi1::IGameInputReading* r,StressShared& s){if(r->GetKeyCount()!=0)s.failed=true;});
    input->Release();
}

#define NOMINMAX
#include <windows.h>
#include <v1/GameInput.h>
#include "stress_facade_common.hpp"
namespace gi1=GameInput::v1;
void StressV1(IUnknown* base,StressShared& shared){
    gi1::IGameInput* input=nullptr;
    if(FAILED(base->QueryInterface(__uuidof(gi1::IGameInput),reinterpret_cast<void**>(&input)))||!input){shared.failed=true;return;}
    if(!checkDispatcher<gi1::IGameInput,gi1::IGameInputDispatcher>(input)){shared.failed=true;input->Release();return;}
    // Deterministic api_gap evidence; the name must fit the public report's 32-character key suffix.
    gi1::GameInputCallbackToken layoutToken=1;
    if(input->RegisterKeyboardLayoutCallback(nullptr,nullptr,nullptr,&layoutToken)!=E_NOTIMPL||layoutToken!=0){shared.failed=true;input->Release();return;}
    stressReader<gi1::IGameInput,gi1::IGameInputReading,gi1::GameInputGamepadState>(input,gi1::GameInputKindGamepad,shared,shared.v1Reads,
        [](gi1::IGameInputReading* r,StressShared& s){if(r->GetKeyCount()!=0)s.failed=true;});
    input->Release();
}

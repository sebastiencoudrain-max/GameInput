#define NOMINMAX
#include <windows.h>
#include <v1/GameInput.h>
#include "stress_facade_common.hpp"
namespace gi1=GameInput::v1;
void StressV1(IUnknown* base,StressShared& shared){
    gi1::IGameInput* input=nullptr;
    if(FAILED(base->QueryInterface(__uuidof(gi1::IGameInput),reinterpret_cast<void**>(&input)))||!input){shared.failed=true;return;}
    gi1::IGameInputDispatcher* dispatcher=nullptr;
    if(input->CreateDispatcher(&dispatcher)!=E_NOTIMPL||dispatcher){shared.failed=true;if(dispatcher)dispatcher->Release();input->Release();return;}
    stressReader<gi1::IGameInput,gi1::IGameInputReading,gi1::GameInputGamepadState>(input,gi1::GameInputKindGamepad,shared,shared.v1Reads,
        [](gi1::IGameInputReading* r,StressShared& s){if(r->GetKeyCount()!=0)s.failed=true;});
    input->Release();
}

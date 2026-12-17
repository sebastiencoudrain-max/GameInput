// Separate SDK v1 translation unit: test the actual COM adapter.
#define NOMINMAX
#include <windows.h>
#include <v1/GameInput.h>
namespace gi1=GameInput::v1;
template<class T> struct Ref {
    T* p=nullptr;
    ~Ref(){if(p)p->Release();}
    bool query(IUnknown* value){return value&&SUCCEEDED(value->QueryInterface(__uuidof(T),reinterpret_cast<void**>(&p)))&&p;}
};
bool VerifyHistoryV1(IUnknown* base,IUnknown* reference,IUnknown* a,IUnknown* b,HRESULT expected,HRESULT tooOld){
    Ref<gi1::IGameInput> input;
    Ref<gi1::IGameInputReading> reading;
    Ref<gi1::IGameInputDevice> quiet,active;
    if(!input.query(base)||!reading.query(reference)||!quiet.query(a)||!active.query(b))return false;
    Ref<gi1::IGameInputReading> current;
    if(input.p->GetCurrentReading(gi1::GameInputKindGamepad,quiet.p,&current.p)!=S_OK||current.p!=reading.p)return false;
    Ref<gi1::IGameInputReading> out;
    if(input.p->GetNextReading(reading.p,gi1::GameInputKindGamepad,quiet.p,&out.p)!=expected||out.p)return false;
    // Cross-device/global cannot be assumed to have no more entries.
    // Use the canonical error value from the v0 SDK translation unit.
    const auto other=input.p->GetNextReading(reading.p,gi1::GameInputKindGamepad,active.p,&out.p);
    if(other!=tooOld||out.p)return false;
    const auto global=input.p->GetNextReading(reading.p,gi1::GameInputKindGamepad,nullptr,&out.p);
    if(global!=other||out.p)return false;
    return input.p->GetPreviousReading(reading.p,gi1::GameInputKindGamepad,quiet.p,&out.p)==other&&!out.p;
}

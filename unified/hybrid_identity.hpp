#pragma once
#include "backend.hpp"
#include "selection.hpp"
namespace unified {
struct NativeKey {
    Mode provider=Mode::invalid;
    gameinput_backend::Connection connection{};
};
inline bool operator==(const NativeKey& a,const NativeKey& b)noexcept{
    return a.provider==b.provider&&a.connection==b.connection;
}
inline bool operator!=(const NativeKey& a,const NativeKey& b)noexcept{return !(a==b);}
struct HybridCandidate {
    NativeKey key;
    gameinput_backend::ControllerValue value;
};
}

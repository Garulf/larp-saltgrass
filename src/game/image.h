// Functions of the game at fixed places. Each is used only when its first bytes are as on the build this is made for.
#pragma once
#include <cstring>

#include "sdk/inc/main.h"

namespace image {

struct Place {
    uintptr_t at;
    uint8_t starts[8];
};

inline uint8_t* base(size_t* size = nullptr) {
    size_t whole = 0;
    auto* image = static_cast<uint8_t*>(getGameImage(&whole));
    if (size) *size = whole;
    return image;
}

inline bool holds(const Place& place) {
    size_t size = 0;
    const uint8_t* image = base(&size);
    return image && size > place.at + sizeof(place.starts) && !std::memcmp(image + place.at, place.starts, sizeof(place.starts));
}

template <typename Function, typename... Values>
auto call(const Place& place, Values... values) {
    return reinterpret_cast<Function>(base() + place.at)(values...);
}

// What scripts hold while they call into the game.
class ScriptLock {
public:
    static bool known() { return holds(kTake) && holds(kGive); }
    ScriptLock() { call<void (*)(void*)>(kTake, base() + kLock); }
    ~ScriptLock() { call<void (*)(void*)>(kGive, base() + kLock); }
    ScriptLock(const ScriptLock&) = delete;
    ScriptLock& operator=(const ScriptLock&) = delete;

private:
    static constexpr uintptr_t kLock = 0xaad44e0;
    static constexpr Place kTake{0x4b40, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53}};
    static constexpr Place kGive{0x4d9dab0, {0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75, 0x2A}};
};

}  // namespace image

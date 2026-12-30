// The game's 32-bit hash of a name.
#pragma once
#include <cstdint>

#include "sdk/inc/types.h"

constexpr Hash joaat(const char* text) {
    uint32_t h = 0;
    for (; *text; text++) h += static_cast<unsigned char>(*text >= 'A' && *text <= 'Z' ? *text + 32 : *text), h += h << 10, h ^= h >> 6;
    h += h << 3, h ^= h >> 11;
    return static_cast<Hash>(h + (h << 15));
}

// Which model a vehicle is.
#pragma once
#include <cstdint>

#include "sdk/inc/main.h"
#include "sdk/inc/nativecaller.h"

namespace model {

inline constexpr uint64_t kHauler = 0xA2D98D0BFF75BABBull, kPacker = 0xD9DFB2A33DCC6CD0ull, kPhantom3 = 0xEFA16C1FC306C197ull,
                          kPhantom = 0xE8F1EC9B7E4BD09Aull, kSemiTrailer = 0xFE29572E616C25ADull;

// The SDK's GET_ENTITY_MODEL gives only the lower half of the key.
inline uint64_t of(Entity one) { return vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, one); }

inline bool isTractor(uint64_t key) { return key == kHauler || key == kPacker || key == kPhantom3 || key == kPhantom; }

}  // namespace model

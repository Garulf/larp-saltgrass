#include "name64.h"

#include "check.h"

TEST("a name's key is the game's") {
    CHECK(names::name64("hauler") == 0xA2D98D0BFF75BABBull && names::name64("Trailers") == 0xFE29572E616C25ADull);
}

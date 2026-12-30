// Traffic cones on both sides of the bay, so that the driver sees where to back in.
#pragma once
#include <vector>

#include "name64.h"
#include "rules/pad.h"
#include "sdk/inc/main.h"
#include "sdk/inc/natives.h"

class Cones {
public:
    // Once for a bay. The first pair stands wider, as the way in.
    void put(const saltgrass::Pad& pad) {
        if (pad_ == &pad) return;
        clear(), pad_ = &pad;
        for (const auto& [ahead, beside] : {Pair{9, 3.2f}, Pair{3, 2.4f}, Pair{-3, 2.4f}, Pair{-8, 2.4f}})
            for (const float side : {beside, -beside}) {
                const saltgrass::Point at = saltgrass::pads::along(pad.bay.at, pad.bay.heading, ahead, side);
                Object cone;
                if (!spawnObject(names::name64("prop_am_roadcone_01a"), {at.x, at.y, pad.height + 0.3f}, &cone)) continue;
                ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY(cone, TRUE);
                cones_.push_back(cone);
            }
    }

    // The game may take them away once nobody is near.
    void clear() {
        for (Entity cone : cones_)
            if (ENTITY::DOES_ENTITY_EXIST(cone)) ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&cone));
        cones_.clear(), pad_ = nullptr;
    }

private:
    struct Pair {
        float ahead, beside;
    };
    const saltgrass::Pad* pad_ = nullptr;
    std::vector<Entity> cones_;
};

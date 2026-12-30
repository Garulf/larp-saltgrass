// The yards know that the driver is coming: nobody calls it trespassing, guards stand down, and the gates open.
#pragma once
#include <algorithm>
#include <array>
#include <vector>

#include "game/model.h"
#include "game/prompt.h"
#include "name64.h"
#include "sdk/inc/main.h"
#include "sdk/inc/natives.h"

class Access {
public:
    // Call in each frame: ISWELCOME while the driver is near a yard that lets them in.
    void keep(bool isWelcome, Ped player, double now) {
        if (!isWelcome) return leave();
        PLAYER::SUPPRESS_CRIME_THIS_FRAME(player, joaat("crime_trespassing"), 0, 0, -1);
        if (now < next_) return;
        next_ = now + kStep;
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(player, TRUE);
        standDown(at, player), openGates(at);
    }

private:
    static constexpr double kStep = 1;
    static constexpr float kGuards = 70, kGates = 45;
    static constexpr int kMostPeople = 64, kMostThings = 4000;

    struct Guard {
        Ped ped;
        int state;
    };

    void leave() {
        for (const Guard& guard : guards_)
            if (ENTITY::DOES_ENTITY_EXIST(guard.ped)) PED::VI_SET_GUARD_PED_STATE(guard.ped, guard.state, 0);
        for (const Any gate : gates_)
            if (CAM::VI_IS_DOOR_ID_VALID(gate)) _UNNAMED::VI_CLEAR_DOOR_SLOT_FLAGS(gate, FALSE), _UNNAMED::VI_CLOSE_DOOR(gate, FALSE, 2);
        guards_.clear(), gates_.clear();
    }

    void standDown(const Vector3& at, Ped player) {
        Entity people[kMostPeople];
        const int count = std::min(worldGetNear(VH_WORLD_PEDS, &at, kGuards, people, kMostPeople), kMostPeople);
        for (int i = 0; i < count; i++) {
            const int state = people[i] == player ? 0 : PED::VI_GET_GUARD_PED_STATE(people[i]);
            if (state == 0) continue;
            PED::VI_SET_GUARD_PED_STATE(people[i], 0, 0);
            const auto isIt = [&](const Guard& guard) { return guard.ped == people[i]; };
            if (std::none_of(guards_.begin(), guards_.end(), isIt)) guards_.push_back({people[i], state});
        }
    }

    void openGates(const Vector3& at) {
        constexpr int kHeldOpen = 1 | 1 << 24;  // as the game's scripts hold a door
        things_.resize(kMostThings);
        const int count = std::min(worldGetNear(VH_WORLD_OBJECTS, &at, kGates, things_.data(), kMostThings), kMostThings);
        for (int i = 0; i < count; i++) {
            if (!isGate(model::of(things_[static_cast<size_t>(i)]))) continue;
            const Any id = _UNNAMED::VI_GET_DOOR_ID_FROM_ENTITY(things_[static_cast<size_t>(i)]);
            if (!id || !CAM::VI_IS_DOOR_ID_VALID(id) || std::find(gates_.begin(), gates_.end(), id) != gates_.end()) continue;
            CAM::VI_SET_DOOR_SLOT_FLAGS(id, FALSE, kHeldOpen, 0, 0);
            _UNNAMED::VI_SET_DOOR_OPEN_RATIO(id, 1.0f, FALSE, 2);
            gates_.push_back(id);
        }
    }

    // The gates and barriers a truck fits through, as the map has them around the yards.
    static bool isGate(uint64_t key) {
        static const std::array kKeys = {
            names::name64("prop_am_barrier_mechanical_03a"), names::name64("prop_am_barrier_mechanical_04a"), names::name64("prop_am_gate_compound_02b_l"),
            names::name64("prop_am_gate_compound_02b_r"),    names::name64("prop_am_gate_security_06a"),      names::name64("prop_am_gate_yard_03b_l"),
            names::name64("prop_am_gate_yard_03b_r"),        names::name64("prop_am_gate_fence_wire_02a"),    names::name64("prop_am_gate_fence_wire_03a_l"),
            names::name64("prop_am_gate_fence_wire_03a_r"),  names::name64("prop_am_gate_fencechainlink_02a"), names::name64("prop_am_gate_fencechainlink_06a"),
            names::name64("prop_am_gate_fencechainlink_06b"), names::name64("prop_am_gate_fencechainlink_10a"),
        };
        return std::find(kKeys.begin(), kKeys.end(), key) != kKeys.end();
    }

    std::vector<Guard> guards_;
    std::vector<Any> gates_;
    std::vector<Entity> things_;
    double next_ = 0;
};

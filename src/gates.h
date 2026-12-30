// The gates and barriers a truck fits through, as the map has them around the yards.
#pragma once
#include <array>

namespace saltgrass {

inline constexpr std::array kGateNames = {
    "prop_am_barrier_mechanical_03a", "prop_am_barrier_mechanical_04a", "prop_am_gate_compound_02b_l",     "prop_am_gate_compound_02b_r",     "prop_am_gate_security_06a",
    "prop_am_gate_yard_03b_l",        "prop_am_gate_yard_03b_r",        "prop_am_gate_fence_wire_02a",     "prop_am_gate_fence_wire_03a_l",   "prop_am_gate_fence_wire_03a_r",
    "prop_am_gate_fencechainlink_02a", "prop_am_gate_fencechainlink_06a", "prop_am_gate_fencechainlink_06b", "prop_am_gate_fencechainlink_10a",
};

}  // namespace saltgrass

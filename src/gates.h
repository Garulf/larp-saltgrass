// The gates and barriers a truck fits through, where the map has them around the yards.
#pragma once
#include <array>
#include <cstddef>

namespace saltgrass {

inline constexpr std::array kGateNames = {
    "prop_am_barrier_mechanical_03a",
    "prop_am_barrier_mechanical_04a",
    "prop_am_gate_compound_02b_l",
    "prop_am_gate_security_06a",
    "prop_am_gate_fence_wire_02a",
    "prop_am_gate_fence_wire_03a_l",
    "prop_am_gate_fence_wire_03a_r",
    "prop_am_gate_fencechainlink_06a",
    "prop_am_gate_fencechainlink_06b",
    "prop_am_gate_fencewire_01a",
    "mint_rt_ent_5m1_security_gate_01a",
    "mint_rt_ent_5m1_security_gate_01a_r",
};

struct GateSpot {
    size_t name;  // in kGateNames
    float x, y, z;
};
inline constexpr GateSpot kGates[] = {
    {10, 934.1f, 2175.2f, 1.6f},
    {11, 933.5f, 2177.4f, 1.6f},
    {3, 1002.0f, 2178.2f, 2.1f},
    {10, 937.9f, 2163.6f, 1.6f},
    {11, 938.1f, 2162.9f, 1.6f},
    {2, 1004.5f, 2204.3f, 1.7f},
    {2, 1056.0f, 2213.0f, 1.7f},
    {2, 955.3f, 2200.1f, 1.6f},
    {2, 957.1f, 2209.0f, 1.6f},
    {2, 1057.2f, 2204.0f, 1.7f},
    {3, 941.3f, 2191.6f, 1.8f},
    {3, 985.0f, 2215.2f, 1.6f},
    {9, -1214.1f, 1319.7f, 4.0f},
    {6, -1228.3f, 1196.4f, 4.2f},
    {4, -1169.7f, 1234.3f, 4.4f},
    {4, -1166.0f, 1231.3f, 4.3f},
    {4, -1173.3f, 1237.3f, 4.4f},
    {9, -1287.8f, 1317.3f, 3.6f},
    {9, -1176.2f, 1305.2f, 4.5f},
    {9, -1297.0f, 1282.4f, 3.2f},
    {9, -1156.6f, 1335.2f, 4.3f},
    {9, -1291.5f, 1324.5f, 3.6f},
    {9, -1168.1f, 1305.1f, 4.5f},
    {9, -1156.4f, 1327.1f, 4.3f},
    {9, -1304.6f, 1279.5f, 3.3f},
    {7, -1226.9f, 1276.3f, 4.3f},
    {7, -1226.8f, 1282.3f, 4.3f},
    {9, -1229.5f, 1177.8f, 3.9f},
    {9, -1157.8f, 1275.5f, 4.5f},
    {6, -1228.1f, 1198.4f, 4.1f},
    {6, -1228.4f, 1194.4f, 4.2f},
    {7, -1226.9f, 1279.3f, 4.3f},
    {9, -1195.5f, 1223.8f, 4.2f},
    {4, -1228.3f, 1196.4f, 4.1f},
    {4, -5388.0f, 6895.2f, 15.4f},
    {8, -5361.8f, 6906.0f, 15.4f},
    {0, -4761.7f, 1802.4f, 9.0f},
    {0, -4762.6f, 1825.8f, 9.7f},
    {0, -4762.3f, 1835.6f, 9.6f},
    {0, -4760.7f, 1778.9f, 8.4f},
    {0, -4761.2f, 1769.2f, 8.3f},
    {1, -4756.5f, 1914.0f, 10.6f},
    {5, -4667.7f, 1914.1f, 10.6f},
    {4, -4666.1f, 1914.1f, 10.6f},
    {9, -2193.2f, -5636.5f, 3.4f},
    {5, -2171.9f, -5605.5f, 3.7f},
    {9, -2188.9f, -5552.9f, 3.7f},
    {5, -2184.8f, -5611.3f, 3.6f},
    {5, -2158.9f, -5599.6f, 3.7f},
    {4, -2172.1f, -5604.4f, 3.7f},
    {8, -2289.3f, -5642.1f, 3.3f},
    {8, -2304.9f, -5649.7f, 3.1f},
    {8, -2256.1f, -5627.6f, 3.6f},
    {8, -2245.0f, -5622.8f, 3.6f},
    {8, -2275.0f, -5636.0f, 3.4f},
};

}  // namespace saltgrass

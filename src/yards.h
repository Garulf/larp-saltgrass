// The yards of the company. Each has one bay, found and tried with a trailer by the survey in probe/.
#pragma once
#include "rules/pad.h"

namespace saltgrass {

struct Site {
    const char* name;
    Pad pad;
};
inline constexpr Site kSites[] = {
    {"Barnacle Lane", {{{-1235, 1287}, 165}, 4.07f, true, 0}},
    {"Pelican Flats", {{{951, 2184}, 225}, 1.55f, true, 0}},
    {"Timber Fork", {{{-5423, 6881}, 165}, 15.61f, true, 0}},
    {"Palmetto Stacks", {{{-4748, 1865}, 315}, 10.59f, true, 0}},
    {"Coral Spur", {{{-2227, -5603}, 345}, 3.90f, true, 0}},
};

}  // namespace saltgrass

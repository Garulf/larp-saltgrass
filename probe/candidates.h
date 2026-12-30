// Bays that looked right on the film of the survey, by its numbers. The yards test shows each with a truck and drives out of it.
#pragma once
#include "rules/pad.h"

struct Candidate {
    const char* name;
    saltgrass::Pad pad;
};
inline constexpr Candidate kCandidates[] = {
    {"place 1 bay 0", {{{-5423, 6881}, 165}, 15.61f, true, 0}},
    {"place 1 bay 1", {{{-5402, 6896}, 315}, 15.32f, true, 0}},
    {"place 2 bay 2", {{{-230, 4295}, 90}, 3.53f, true, 0}},
    {"place 6 bay 1", {{{-4748, 1865}, 315}, 10.59f, true, 0}},
    {"place 8 bay 0", {{{-545, 1362}, 60}, 2.01f, true, 0}},
    {"place 9 bay 0", {{{-1235, 1287}, 165}, 4.07f, true, 0}},
    {"place 10, first survey", {{{951, 2184}, 225}, 1.55f, true, 0}},
    {"place 11 bay 0", {{{-974, 887}, 30}, 3.51f, true, 0}},
    {"place 25 bay 0", {{{-2227, -5603}, 345}, 3.90f, true, 0}},
    {"place 25 bay 2", {{{-2185, -5675}, 315}, 4.12f, true, 0}},
};

// The words that the phone shows about loads, hauls and pay.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "rules/haul.h"
#include "rules/share.h"

namespace saltgrass {

struct Line {
    std::string text, value, note;  // the value stands at the right edge, the note below in smaller letters
};

struct Panel {
    std::string title;
    std::vector<Line> lines;
};

inline std::string dollars(int64_t cents) {
    const int64_t size = std::llabs(cents);
    std::string whole = std::to_string(size / 100);
    for (int at = static_cast<int>(whole.size()) - 3; at > 0; at -= 3) whole.insert(static_cast<size_t>(at), ",");
    const std::string rest = std::to_string(100 + size % 100).substr(1);
    return (cents < 0 ? "-$" : "$") + whole + "." + rest;
}

inline std::string miles(float metres) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.1f mi", static_cast<double>(metres) / 1609.344);
    return text;
}

inline std::string clock(double seconds) {
    const int size = static_cast<int>(std::abs(seconds));
    const std::string text = std::to_string(size / 60) + ":" + std::to_string(100 + size % 60).substr(1);
    return seconds < 0 ? text + " late" : text;
}

inline const std::string& nameOf(const std::vector<Yard>& yards, int yard) { return yards[static_cast<size_t>(yard)].name; }

inline std::vector<Line> boardLines(const std::vector<Contract>& board, const std::vector<Yard>& yards) {
    std::vector<Line> lines;
    for (const Contract& c : board) lines.push_back({cargoOf(c).name, dollars(c.payCents), nameOf(yards, c.from) + " to " + nameOf(yards, c.to) + ", " + miles(c.metres)});
    return lines;
}

inline std::string tons(const Contract& contract) {
    constexpr float kShortTonsPerTonne = 1.1023f;
    return std::to_string(std::lround(tonnesOf(contract) * kShortTonsPerTonne)) + " tons";
}

inline std::string lowered(std::string words) { return words[0] = static_cast<char>(words[0] | 0x20), words; }

// The amounts of a load, or what can go behind it.
inline Panel amountPanel(const Counter& counter, int reputation) {
    const std::string cargo = cargoOf(counter.picked()).name;
    const bool isMix = counter.step() == Counter::Step::Behind;
    Panel panel{isMix ? "Behind the " + lowered(cargo) : cargo, {}};
    for (const Contract& c : counter.choices({}, reputation))
        panel.lines.push_back({isMix ? behindOf(c)->name : c.quarters == 4 ? "Full load" : c.quarters == 3 ? "Three quarters" : "Half a load", dollars(c.payCents), tons(c)});
    if (counter.offersMix(reputation)) panel.lines.push_back({"Half of two loads", {}, "Pick what goes behind"});
    return panel;
}

inline std::string nextStep(const Haul& haul, const std::vector<Yard>& yards) {
    const std::string& to = nameOf(yards, haul.contract().to);
    if (haul.isHunted()) return "Lose the police before you go to " + to + ".";
    switch (haul.stage()) {
        case Stage::Board: return "Pick a load.";
        case Stage::ToYard: return "Hook up at " + nameOf(yards, haul.contract().from) + ".";
        case Stage::Hooked: return "Drive to " + to + ".";
        case Stage::Loose: return "The trailer came off. Back up to it.";
        case Stage::AtBay: return "Back in between the cones at " + to + ".";
        case Stage::Paid: return "Delivered. You earned " + dollars(haul.slip().total()) + ".";
        case Stage::Failed: return "The haul is off. No pay for this one.";
    }
    return {};
}

inline std::string suspicion(const Haul& haul) {
    return haul.isHunted() ? "After you" : haul.suspicion() >= 50 ? "Suspicious" : haul.suspicion() > 0 ? "Looking" : "Calm";
}

inline Panel slipPanel(const Haul& haul) {
    const PaySlip& slip = haul.slip();
    Panel panel{"Pay slip", {{freightOf(haul.contract()), dollars(slip.base), miles(haul.metresHauled())}}};
    const auto line = [&](const char* what, int cents) {
        if (cents) panel.lines.push_back({what, (cents > 0 ? "+" : "") + dollars(cents), {}});
    };
    line("Damaged cargo", slip.condition);
    line("Late", slip.lateness);
    line("Driving tired", slip.tiredness);
    line("Danger money", slip.danger);
    line("Parking", slip.parking);
    panel.lines.push_back({"Total", dollars(slip.total()), {}});
    panel.lines.push_back({"Reputation", (slip.reputation >= 0 ? "+" : "") + std::to_string(slip.reputation), {}});
    return panel;
}

}  // namespace saltgrass

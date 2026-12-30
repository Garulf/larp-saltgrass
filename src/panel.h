// The words of the panel in the cab.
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
    int chosen = -1;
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

enum class Marks { Shown, Left };  // whether a load says that it is long or illegal: the phone has no room for that

inline Panel boardPanel(const std::vector<Contract>& board, const std::vector<Yard>& yards, int chosen, Marks marks = Marks::Shown) {
    Panel panel{"Saltgrass Freight", {}, board.empty() ? -1 : chosen};
    for (const Contract& c : board)
        panel.lines.push_back({cargoOf(c).name, dollars(c.payCents), nameOf(yards, c.from) + " to " + nameOf(yards, c.to) + ", " + miles(c.metres) + (marks == Marks::Left ? "" : cargoOf(c).illegal ? ", illegal" : isLong(c) ? ", long haul" : "")});
    if (board.empty()) panel.lines.push_back({"No loads around here. Try another yard.", {}, {}});
    return panel;
}

inline std::string tons(const Contract& contract) {
    constexpr float kShortTonsPerTonne = 1.1023f;
    return std::to_string(std::lround(tonnesOf(contract) * kShortTonsPerTonne)) + " tons";
}

inline std::string lowered(std::string words) { return words[0] = static_cast<char>(words[0] | 0x20), words; }

inline Panel counterPanel(const Counter& counter, const std::vector<Contract>& board, const std::vector<Yard>& yards, int reputation, int chosen, Marks marks = Marks::Shown) {
    if (counter.step() == Counter::Step::Board) return boardPanel(board, yards, chosen, marks);
    const std::string cargo = cargoOf(counter.picked()).name;
    const bool isMix = counter.step() == Counter::Step::Behind;
    Panel panel{isMix ? "Behind the " + lowered(cargo) : cargo, {}, chosen};
    for (const Contract& c : counter.choices(board, reputation))
        panel.lines.push_back({isMix ? behindOf(c)->name : c.quarters == 4 ? "Full load" : c.quarters == 3 ? "Three quarters" : "Half a load", dollars(c.payCents), tons(c)});
    if (counter.offersMix(reputation)) panel.lines.push_back({"Half, and more behind", {}, "A second load on the back half"});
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
        case Stage::AtBay: return "Back into the marked bay at " + to + ", or skip it.";
        case Stage::Paid: return "Delivered. You earned " + dollars(haul.slip().total()) + ".";
        case Stage::Failed: return "The haul is off. No pay for this one.";
    }
    return {};
}

inline std::string suspicion(const Haul& haul) {
    return haul.isHunted() ? "After you" : haul.suspicion() >= 50 ? "Suspicious" : haul.suspicion() > 0 ? "Looking" : "Calm";
}

inline Panel haulPanel(const Haul& haul, const World& world, const std::vector<Yard>& yards) {
    Panel panel{freightOf(haul.contract()), {{nextStep(haul, yards), {}, {}}}};
    if (!haul.running()) return panel;
    panel.lines.push_back({"Cargo", std::to_string(haul.condition()) + "%", {}});
    panel.lines.push_back({"Time", clock(haul.secondsLeft(world)), {}});
    if (cargoOf(haul.contract()).illegal) panel.lines.push_back({"Police", suspicion(haul), {}});
    if (haul.rest() == Rest::State::Tired) panel.lines.push_back({"You're getting tired", {}, "Sleep soon to keep full pay."});
    if (haul.rest() == Rest::State::WornOut) panel.lines.push_back({"You're worn out", {}, "Sleep before the next load."});
    return panel;
}

inline Panel haulMenuPanel(int chosen) { return {"Saltgrass Freight", {{"Keep hauling", {}, {}}, {"Drop this haul", "No pay", {}}}, chosen}; }

inline Panel slipPanel(const Haul& haul) {
    const PaySlip& slip = haul.slip();
    Panel panel{"Pay slip", {{freightOf(haul.contract()), dollars(slip.base), miles(haul.metresHauled())}}};
    const auto line = [&](const char* what, int cents) {
        if (cents) panel.lines.push_back({what, (cents > 0 ? "+" : "") + dollars(cents), {}});
    };
    line("Damaged cargo", slip.condition);
    line("Late", slip.lateness);
    line("Driving tired", slip.tiredness);
    line(slip.robbery < 0 ? "Robbed" : "Danger money", slip.robbery);
    line("Parking", slip.parking);
    panel.lines.push_back({"Total", dollars(slip.total()), {}});
    panel.lines.push_back({"Reputation", (slip.reputation >= 0 ? "+" : "") + std::to_string(slip.reputation), {}});
    return panel;
}

}  // namespace saltgrass

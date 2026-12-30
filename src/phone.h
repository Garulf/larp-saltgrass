// What the job's page on the phone shows, and what a press on one of its rows means.
#pragma once
#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "desk.h"
#include "panel.h"
#include "rules/record.h"

namespace saltgrass {

struct PhoneView {
    std::string title, hint;
    std::vector<Line> facts, rows;
};

class Phone {
public:
    static constexpr size_t kRows = 4;

    void opened() { asksToDrop_ = false, counter_.reset(); }
    // Call it in each frame: loads are taken and dropped in the cab too.
    void follow(const Haul& haul) {
        if (haul.running()) slipSeen_ = false, counter_.reset();
        else asksToDrop_ = false;
    }

    PhoneView view(const Haul& haul, const World& world, const std::vector<Contract>& board, const std::vector<Yard>& yards, const Record& record) const {
        if (haul.running() && asksToDrop_) return {"Drop this haul?", "You get no pay for it, and your reputation stays as it is.", {}, {{"Keep hauling", {}, {}}, {"Drop it", {}, "No pay"}}};
        if (haul.running()) return hauling(haul, world, yards);
        if (haul.stage() == Stage::Paid && !slipSeen_) return paid(haul, yards);
        if (counter_.step() != Counter::Step::Board) return loading(board, yards, record);
        PhoneView view{"Saltgrass Freight", invitation(board), {}, boardPanel(board, yards, 0, Marks::Left).lines};
        view.rows.resize(std::min(board.size(), kRows));
        view.facts = {{"Reputation", std::to_string(record.reputation), {}}, {"Hauls", std::to_string(record.hauls), {}}, {"Hauled", miles(record.metres), {}}, {"Earned", dollars(record.earnedCents), {}}};
        return view;
    }

    std::optional<Order> press(int row, const Haul& haul, const std::vector<Contract>& board, int reputation) {
        if (haul.running() && !asksToDrop_) return asksToDrop_ = true, std::nullopt;
        if (haul.running()) {
            asksToDrop_ = false;
            return row == 1 ? std::optional(Order{Order::Kind::Drop, {}}) : std::nullopt;
        }
        if (haul.stage() == Stage::Paid && !slipSeen_) return slipSeen_ = true, std::nullopt;
        const std::optional<Contract> contract = counter_.press(row, board, reputation);
        return contract ? std::optional(Order{Order::Kind::Accept, *contract}) : std::nullopt;
    }

private:
    static std::string invitation(const std::vector<Contract>& board) {
        if (board.empty()) return "No loads around here. Try another yard.";
        const auto shady = std::find_if(board.begin(), board.end(), [](const Contract& c) { return cargoOf(c).illegal; });
        if (shady == board.end()) return "Pick a load. The trailer waits in the yard.";
        return std::string("Pick a load. ") + cargoOf(*shady).name + ": off the books, so mind the police.";
    }

    PhoneView loading(const std::vector<Contract>& board, const std::vector<Yard>& yards, const Record& record) const {
        const Panel panel = counterPanel(counter_, board, yards, record.reputation, 0, Marks::Left);
        const Contract& job = counter_.picked();
        const bool isMix = counter_.step() == Counter::Step::Behind;
        return {panel.title, isMix ? "Half of each. Two customers pay better than one." : "How much do you take? Less weight burns less fuel.",
                {{"From", nameOf(yards, job.from), {}}, {"To", nameOf(yards, job.to), {}}, {"Way", miles(job.metres), {}}}, panel.lines};
    }

    static PhoneView hauling(const Haul& haul, const World& world, const std::vector<Yard>& yards) {
        const Contract& job = haul.contract();
        PhoneView view{freightOf(job), nextStep(haul, yards), {}, {{"Drop this haul", {}, "Asks once more"}}};
        view.facts = {{"From", nameOf(yards, job.from), {}}, {"To", nameOf(yards, job.to), {}}, {"Pay", dollars(job.payCents), {}},
                      {"Cargo", std::to_string(haul.condition()) + "%", {}}, {"Time", clock(haul.secondsLeft(world)), {}}};
        if (cargoOf(job).illegal) view.facts.push_back({"Police", suspicion(haul), {}});
        if (haul.rest() != Rest::State::Fresh) view.facts.push_back({"You", haul.rest() == Rest::State::Tired ? "Getting tired" : "Worn out", {}});
        return view;
    }

    static PhoneView paid(const Haul& haul, const std::vector<Yard>& yards) {
        const Panel slip = slipPanel(haul);
        return {slip.title, "Delivered to " + nameOf(yards, haul.contract().to) + ".", slip.lines, {{"Find another load", {}, {}}}};
    }

    bool asksToDrop_ = false, slipSeen_ = false;
    Counter counter_;
};

}  // namespace saltgrass

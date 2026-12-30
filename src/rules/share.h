// How much of a load the driver takes, and what goes on the deck behind it.
#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include "contract.h"

namespace saltgrass {

inline constexpr int kAmounts[] = {4, 3, 2};  // quarters of a load

inline bool canShare(const Contract& contract) { return cargoOf(contract).brief != nullptr; }

// The way there costs the same with half a load, so half a load pays more than half.
inline Contract withAmount(Contract full, int quarters) {
    constexpr double kForTheWay = 0.3;
    full.payCents = static_cast<int>(std::lround(full.payCents * (kForTheWay + (1 - kForTheWay) * quarters / 4)));
    full.quarters = quarters;
    return full;
}

// Half of each, for two customers.
inline Contract withBehind(Contract full, int cargo) {
    constexpr double kTwoCustomers = 1.1;
    full.payCents = static_cast<int>(std::lround((full.payCents + basePay(full.metres, kCargo[cargo])) / 2.0 * kTwoCustomers));
    full.behind = cargo;
    return full;
}

inline std::vector<Contract> mixesOf(const Contract& full, int reputation) {
    std::vector<Contract> mixes;
    for (int cargo = 0; cargo < static_cast<int>(std::size(kCargo)); cargo++)
        if (cargo != full.cargo && kCargo[cargo].brief && kCargo[cargo].rank <= rankOf(reputation) && mixes.size() < kBoardSize) mixes.push_back(withBehind(full, cargo));
    return mixes;
}

// Where a load is picked, on the phone and in the cab: first the load, then how much of it, then what goes behind it.
class Counter {
public:
    enum class Step { Board, Amount, Behind };

    void reset() { step_ = Step::Board; }
    Step step() const { return step_; }
    const Contract& picked() const { return picked_; }

    // The contracts to choose from now. After the amounts comes one more row when something can go behind.
    std::vector<Contract> choices(const std::vector<Contract>& board, int reputation) const {
        if (step_ == Step::Board) return board;
        if (step_ == Step::Behind) return mixesOf(picked_, reputation);
        std::vector<Contract> amounts;
        for (const int quarters : kAmounts) amounts.push_back(withAmount(picked_, quarters));
        return amounts;
    }
    bool offersMix(int reputation) const { return step_ == Step::Amount && !mixesOf(picked_, reputation).empty(); }
    int rows(const std::vector<Contract>& board, int reputation) const { return static_cast<int>(choices(board, reputation).size()) + offersMix(reputation); }

    // The contract, once nothing more is to be asked.
    std::optional<Contract> press(int row, const std::vector<Contract>& board, int reputation) {
        const std::vector<Contract> all = choices(board, reputation);
        const auto count = static_cast<int>(all.size());
        if (row == count && offersMix(reputation)) return step_ = Step::Behind, std::nullopt;
        if (row < 0 || row >= count) return std::nullopt;
        const Contract& chosen = all[static_cast<size_t>(row)];
        if (step_ == Step::Board && canShare(chosen)) return picked_ = chosen, step_ = Step::Amount, std::nullopt;
        reset();
        return chosen;
    }

private:
    Step step_ = Step::Board;
    Contract picked_;
};

}  // namespace saltgrass

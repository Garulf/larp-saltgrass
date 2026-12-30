#pragma once
#include <algorithm>
#include <cmath>
#include <optional>

#include "contract.h"
#include "rest.h"

namespace saltgrass {

enum class Ambush { None, UnderAttack, HeldOff };

struct HaulResult {
    int condition = 100;  // percent
    double seconds = 0;
    Rest::State rest = Rest::State::Fresh;
    std::optional<int> parking;  // nothing when it was skipped
    Ambush ambush = Ambush::None;
};

// All in cents. What was lost is zero or less.
struct PaySlip {
    int base = 0, condition = 0, lateness = 0, tiredness = 0, danger = 0, parking = 0;
    int reputation = 0;
    int total() const { return std::max(0, base + condition + lateness + tiredness + danger + parking); }
};

inline PaySlip settle(const Contract& contract, const HaulResult& result) {
    constexpr double kMostForLate = 0.5, kTired = 0.05, kWornOut = 0.15, kBestParking = 0.15, kDanger = 0.1;
    const auto share = [&](double part) { return static_cast<int>(std::lround(contract.payCents * part)); };
    const double late = std::max(0.0, result.seconds / contract.seconds - 1);

    PaySlip slip;
    slip.base = contract.payCents;
    slip.condition = -share((100 - result.condition) / 100.0);
    slip.lateness = -share(std::min(late, kMostForLate));
    slip.tiredness = -share(result.rest == Rest::State::WornOut ? kWornOut : result.rest == Rest::State::Tired ? kTired : 0);
    slip.danger = result.ambush == Ambush::HeldOff ? share(kDanger) : 0;
    slip.parking = share(kBestParking * result.parking.value_or(0) / 100);
    slip.reputation = (result.condition - 60) / 4 + (late > 0 ? -5 : 5) + result.parking.value_or(0) / 20 + (result.ambush == Ambush::HeldOff ? 5 : 0);
    return slip;
}

}  // namespace saltgrass

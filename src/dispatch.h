// What the dispatcher says over the radio.
#pragma once
#include <string>
#include <vector>

#include "panel.h"

namespace saltgrass {

inline std::string assignment(const Contract& contract, const std::vector<Yard>& yards) {
    std::string cargo = freightOf(contract);
    cargo[0] = static_cast<char>(cargo[0] | 0x20);
    const char* amount = contract.quarters == 2 ? "Half a load of " : contract.quarters == 3 ? "Three quarters of a load of " : "A load of ";
    return std::string("Dispatch: ") + amount + cargo + " is waiting at " + nameOf(yards, contract.from) + ", going to " + nameOf(yards, contract.to) + ".";
}

inline std::string dispatch(Event event, const Haul& haul, const std::vector<Yard>& yards) {
    const std::string cargo = freightOf(haul.contract()), to = nameOf(yards, haul.contract().to);
    switch (event) {
        case Event::TrailerHooked: return "Dispatch: You're hooked up. " + cargo + " for " + to + ". Easy on the brakes.";
        case Event::TrailerLoose: return "Dispatch: Your trailer's off. Back up to it, I'll hold the slot.";
        case Event::TrailerLost: return "Dispatch: We lost that trailer. The haul is off.";
        case Event::TruckLost: return "Dispatch: Your truck's done. The haul is off.";
        case Event::ReachedBay: return "Dispatch: They see you at " + to + ". Back it into the bay, or have the yard crew do it.";
        case Event::GettingTired: return "Dispatch: You sound tired. Get some sleep when you can.";
        case Event::WornOut: return "Dispatch: You've been up far too long. That comes off your pay.";
        case Event::Delivered: return "Dispatch: " + to + " signed for it. Good work.";
        case Event::Rumbled: return "Dispatch: They ran your plates. Lose them, and don't lead them to " + to + ".";
        case Event::PoliceLost: return "Dispatch: You're clear. " + to + " will open up for you.";
        case Event::Seized: return "Dispatch: The police have the load. We never talked.";
        case Event::Ambushed: return "Dispatch: That car's been on you for a while. Don't stop for them.";
        case Event::RobbersGone: return "Dispatch: They've given up. That's worth something extra.";
        case Event::Robbed: return "Dispatch: They took what they could carry. Bring the rest to " + to + ".";
        case Event::GaveUp: return "Dispatch: All right, I'll find someone else for it.";
    }
    return {};
}

}  // namespace saltgrass

// What the dispatcher writes to the driver's phone.
#pragma once
#include <string>
#include <vector>

#include "panel.h"

namespace saltgrass {

inline std::string assignment(const Contract& contract, const std::vector<Yard>& yards) {
    const char* amount = contract.quarters == 2 ? "Half a load of " : contract.quarters == 3 ? "Three quarters of a load of " : "A load of ";
    return amount + lowered(freightOf(contract)) + " is waiting at " + nameOf(yards, contract.from) + ", going to " + nameOf(yards, contract.to) + ".";
}

inline std::string wayIsBlocked(const std::string& yard) { return "Something's in the way at " + yard + ". Move it, and we'll bring the rig out."; }

inline std::string dispatch(Event event, const Haul& haul, const std::vector<Yard>& yards) {
    const std::string to = nameOf(yards, haul.contract().to);
    switch (event) {
        case Event::TrailerHooked: return "You're hooked up. Easy on the brakes.";
        case Event::TrailerLoose: return "Your trailer's off. Back up to it, I'll hold the slot.";
        case Event::TrailerLost: return "We lost that trailer. The haul is off.";
        case Event::TruckLost: return "Your truck's gone. The haul is off.";
        case Event::TruckStopped: return "Your truck's had it. Hook up another one, or drop the haul.";
        case Event::ReachedBay: return "They see you at " + to + ". Back in between the cones.";
        case Event::GettingTired: return "You must be tired by now. Get some sleep when you can.";
        case Event::WornOut: return "You've been up far too long. That comes off your pay.";
        case Event::RunningLate: return "You're past your time. That comes off your pay.";
        case Event::Delivered: return to + " signed for it. Good work.";
        case Event::Noticed: return "A police car's watching you. Get out of its sight.";
        case Event::Rumbled: return "They ran your plates. Lose them before you go to the yard.";
        case Event::PoliceLost: return "You're clear. " + to + " will open up for you.";
        case Event::Seized: return "The police have the load. We never talked.";
        case Event::Ambushed: return "Someone's after your truck. Don't stop for them.";
        case Event::RobbersGone: return "They've given up. That's worth something extra.";
        case Event::Robbed: return "They got the truck and the load. Get yourself patched up.";
        case Event::Stolen: return "They got away with the truck and the load. The haul is off.";
        case Event::GaveUp: return "All right, I'll find someone else for it.";
    }
    return {};
}

}  // namespace saltgrass

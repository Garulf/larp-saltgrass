// What a press on the phone asks for.
#pragma once
#include "rules/contract.h"

namespace saltgrass {

struct Order {
    enum class Kind { Accept, Drop, LeaveItToTheCrew } kind = Kind::Accept;
    Contract contract;
    bool operator==(const Order&) const = default;
};

}  // namespace saltgrass

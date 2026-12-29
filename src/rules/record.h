#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <sstream>
#include <string>

#include "pay.h"

namespace saltgrass {

struct Record {
    int reputation = 0, hauls = 0;
    int64_t earnedCents = 0;
    float metres = 0;
    bool operator==(const Record&) const = default;

    void add(const PaySlip& slip, float hauled) {
        reputation = std::max(0, reputation + slip.reputation);
        hauls++;
        earnedCents += slip.total();
        metres += hauled;
    }

    std::string text() const {
        std::ostringstream out;
        out.precision(9);
        out << "saltgrass 1\n" << reputation << ' ' << hauls << ' ' << earnedCents << ' ' << metres << "\nend\n";
        return out.str();
    }

    static std::optional<Record> parse(const std::string& text) {
        std::istringstream in(text);
        std::string name, end;
        int version = 0;
        Record r;
        if (!(in >> name >> version >> r.reputation >> r.hauls >> r.earnedCents >> r.metres >> end)) return std::nullopt;
        const bool sound = name == "saltgrass" && version == 1 && end == "end" && r.reputation >= 0 && r.hauls >= 0 && r.earnedCents >= 0 && std::isfinite(r.metres) && r.metres >= 0;
        return sound ? std::optional(r) : std::nullopt;
    }
};

}  // namespace saltgrass

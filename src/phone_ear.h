// What our tile and our page tell us on their channel: which tile has the focus, and which row was pressed.
#pragma once
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <utility>

namespace saltgrass {

struct PhoneMessage {
    uint32_t event = 0, parameter = 0;
};

// The hashes come from the game side, so that the rules need none of its headers.
struct PhoneWords {
    uint32_t focused, selected, app, opened, back;
    uint32_t rows[4];
};

class PhoneEar {
public:
    explicit PhoneEar(const PhoneWords& words) : words_(words) {}

    bool tileFocused() const { return tileFocused_; }
    bool isOpen() const { return isOpen_; }
    bool takeOpened() { return std::exchange(wasOpened_, false); }
    std::optional<int> takeRow() { return std::exchange(row_, std::nullopt); }

    void hear(PhoneMessage m, double now) {
        const bool isPress = m.event == words_.selected;
        if (!isPress && m.event != words_.focused) return;
        const int row = rowOf(m.parameter);
        if (row >= 0) {
            isOpen_ = true, tileFocused_ = false;
            if (isPress && !(row == lastRow_ && now - lastAt_ < kSamePress)) row_ = lastRow_ = row, lastAt_ = now;
        } else if (isPress) {
            tileFocused_ = false;
            if (m.parameter == words_.opened) isOpen_ = wasOpened_ = true;
            if (m.parameter == words_.back) isOpen_ = false;
        } else {
            tileFocused_ = m.parameter == words_.app, isOpen_ = false;  // a tile of the home screen, or the card above them
        }
    }

private:
    static constexpr double kSamePress = 0.12;

    int rowOf(uint32_t parameter) const {
        for (size_t i = 0; i < std::size(words_.rows); i++)
            if (parameter == words_.rows[i]) return static_cast<int>(i);
        return -1;
    }

    PhoneWords words_;
    bool tileFocused_ = false, isOpen_ = false, wasOpened_ = false;
    std::optional<int> row_;
    int lastRow_ = -1;
    double lastAt_ = -1;
};

}  // namespace saltgrass

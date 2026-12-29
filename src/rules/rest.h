#pragma once

namespace saltgrass {

class Rest {
public:
    enum class State { Fresh, Tired, WornOut };

    void advance(int gameMinutes) {
        constexpr int kSleep = 60;  // a longer step is a night's sleep or a loaded save
        if (gameMinutes > kSleep) awake_ = 0;
        else if (gameMinutes > 0) awake_ += gameMinutes;
    }
    State state() const { return awake_ >= 11 * 60 ? State::WornOut : awake_ >= 9 * 60 ? State::Tired : State::Fresh; }

private:
    int awake_ = 0;
};

}  // namespace saltgrass

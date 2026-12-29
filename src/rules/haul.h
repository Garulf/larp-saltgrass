#pragma once
#include <optional>
#include <utility>
#include <vector>

#include "condition.h"
#include "contract.h"
#include "fuel.h"
#include "parking.h"
#include "pay.h"
#include "rest.h"

namespace saltgrass {

struct World {
    double seconds = 0;
    int gameMinutes = 0;
    Point trailer;
    float trailerHeading = 0, trailerDamage = 0, speed = 0;
    bool hooked = false, trailerExists = true, truckWorks = true;
};

enum class Stage { Board, ToYard, Hooked, Loose, AtBay, Paid, Failed };
enum class Event { TrailerHooked, TrailerLoose, TrailerLost, TruckLost, ReachedBay, GettingTired, WornOut, Delivered, GaveUp };

class Haul {
public:
    bool accept(const Contract& contract, const Bay& bay, const World& world) {
        if (running()) return false;
        std::vector<Event> untold = std::move(events_);
        *this = Haul();
        events_ = std::move(untold);
        contract_ = contract, bay_ = bay, last_ = world, startedAt_ = world.seconds;
        condition_ = Condition(cargoOf(contract).fragility);
        stage_ = Stage::ToYard;
        return true;
    }
    void giveUp() { if (running()) become(Stage::Failed, Event::GaveUp); }
    void skipParking(const World& world) { if (stage_ == Stage::AtBay) deliver(world, std::nullopt); }

    void tick(const World& world) {
        if (running()) advance(world);
        last_ = world;
    }

    bool running() const { return stage_ != Stage::Board && stage_ != Stage::Paid && stage_ != Stage::Failed; }
    Stage stage() const { return stage_; }
    const Contract& contract() const { return contract_; }
    const PaySlip& slip() const { return slip_; }
    int condition() const { return condition_.percent(); }
    Rest::State rest() const { return rest_.state(); }
    float metresHauled() const { return metres_; }
    double secondsLeft(const World& world) const { return contract_.seconds - (world.seconds - startedAt_); }

    // Fuel used since the last call.
    float takeLitres() { return std::exchange(litres_, 0.0f); }
    std::vector<Event> takeEvents() { return std::exchange(events_, {}); }

private:
    static constexpr double kLongestStep = 1;  // a longer one is a pause or a loading screen
    static constexpr float kFastest = 80;      // m/s; more than that is a teleport
    static constexpr float kArrive = 60, kLeave = 90;
    static constexpr double kStandFor = 2;

    void advance(const World& world) {
        if (!world.truckWorks) return become(Stage::Failed, Event::TruckLost);
        if (!world.trailerExists) return become(Stage::Failed, Event::TrailerLost);
        growTired(world);
        if (stage_ == Stage::ToYard && !world.hooked) return;
        if (stage_ == Stage::ToYard) become(Stage::Hooked, Event::TrailerHooked);
        else travel(world);
        condition_.trailerDamage(world.trailerDamage);
        if (stage_ != Stage::AtBay) watchHook(world);
        watchBay(world);
    }

    void growTired(const World& world) {
        const Rest::State before = rest_.state();
        rest_.advance(world.gameMinutes - last_.gameMinutes);
        if (rest_.state() == before) return;
        if (rest_.state() == Rest::State::Tired) events_.push_back(Event::GettingTired);
        if (rest_.state() == Rest::State::WornOut) events_.push_back(Event::WornOut);
    }

    void travel(const World& world) {
        const double passed = world.seconds - last_.seconds;
        if (!world.hooked || !last_.hooked || passed <= 0 || passed > kLongestStep) return;
        const float step = distance(world.trailer, last_.trailer);
        if (step > kFastest * static_cast<float>(passed)) return;
        metres_ += step;
        litres_ += litresBurned(step, cargoOf(contract_).tonnes, world.speed);
        condition_.brake((last_.speed - world.speed) / static_cast<float>(passed), passed);
    }

    void watchHook(const World& world) {
        if (stage_ == Stage::Hooked && !world.hooked) become(Stage::Loose, Event::TrailerLoose);
        else if (stage_ == Stage::Loose && world.hooked) become(Stage::Hooked, Event::TrailerHooked);
    }

    void watchBay(const World& world) {
        const float away = distance(world.trailer, bay_.at);
        if (stage_ == Stage::Hooked && away < kArrive) become(Stage::AtBay, Event::ReachedBay);
        if (stage_ != Stage::AtBay) return;
        if (away > kLeave) {
            stage_ = Stage::Hooked;
            return;
        }
        const std::optional<int> score = judge(bay_, world.trailer, world.trailerHeading, world.speed);
        if (!score) standingSince_.reset();
        else if (!standingSince_) standingSince_ = world.seconds;
        else if (world.seconds - *standingSince_ >= kStandFor) deliver(world, score);
    }

    void deliver(const World& world, std::optional<int> parking) {
        slip_ = settle(contract_, {condition(), world.seconds - startedAt_, rest(), parking});
        become(Stage::Paid, Event::Delivered);
    }

    void become(Stage stage, Event event) { stage_ = stage, events_.push_back(event); }

    Stage stage_ = Stage::Board;
    Contract contract_;
    Bay bay_;
    World last_;
    double startedAt_ = 0;
    std::optional<double> standingSince_;
    Condition condition_{0};
    Rest rest_;
    PaySlip slip_;
    float metres_ = 0, litres_ = 0;
    std::vector<Event> events_;
};

}  // namespace saltgrass

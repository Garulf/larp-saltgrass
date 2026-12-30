// Puts the game's own sets of props on a trailer. A set comes whole, so what is too much of it is taken away once it lies there.
#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "game/model.h"
#include "rules/load.h"
#include "sdk/inc/main.h"
#include "sdk/inc/natives.h"

class Freight {
public:
    void order(Vehicle trailer, const saltgrass::Filling& filling) {
        release();
        trailer_ = trailer, filling_ = filling, step_ = Step::First;
    }

    // Call in each frame. A load can take seconds to come from the disk, and a moment more until all of its pieces are there.
    void tend(double now) {
        switch (step_) {
            case Step::First:
                if (!put(filling_.frontLast ? filling_.behind : filling_.front)) return;
                putAt_ = now, step_ = filling_.behind || filling_.cut > kUncut ? Step::CutFirst : Step::Done;
                return;
            case Step::CutFirst:
                if (!lies(now)) return;
                cut(!filling_.frontLast);
                if (filling_.behind) hold(!filling_.frontLast);
                step_ = filling_.behind ? Step::Second : Step::Done;
                return;
            case Step::Second:
                if (!put(filling_.frontLast ? filling_.front : filling_.behind)) return;  // takes the place of the first set, but not of the pieces that are held
                putAt_ = now, step_ = Step::CutSecond;
                return;
            case Step::CutSecond:
                if (!lies(now)) return;
                cut(filling_.frontLast);
                step_ = Step::Done;
                return;
            case Step::Done: return;
        }
    }
    bool isDone() const { return step_ == Step::Done; }

    // The game may take the pieces away when it likes.
    void release() {
        for (const Piece& piece : held_)
            if (Entity thing = piece.thing; ENTITY::DOES_ENTITY_EXIST(thing)) ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&thing));
        held_.clear(), step_ = Step::Done;
    }

    // Where the pieces lie along the trailer, for the probe.
    std::string told() const {
        std::string words;
        for (const Piece& piece : held_) words += " held:" + std::to_string(std::lround(piece.at.y * 10));
        for (const Piece& piece : pieces()) words += " " + std::to_string(std::lround(piece.at.y * 10));
        return words;
    }
    void clear() {
        for (const Piece& piece : held_)
            if (Entity thing = piece.thing; ENTITY::DOES_ENTITY_EXIST(thing)) ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&thing));
        held_.clear(), step_ = Step::Done;
    }

private:
    enum class Step { First, CutFirst, Second, CutSecond, Done };
    static constexpr float kUncut = -50;
    struct Piece {
        Entity thing;
        Vector3 at;  // on the trailer
    };

    bool put(Hash set) const {
        PROPSET::_REQUEST_PROP_SET_2(set);
        if (!PROPSET::_HAS_PROP_SET_LOADED_2(set)) return false;
        PROPSET::_ADD_PROP_SET_FOR_VEHICLE(trailer_, set);
        return true;
    }

    // Some sets never tell that they are complete, so the wait has an end.
    bool lies(double now) const {
        constexpr double kAtLeast = 1.5, kAtMost = 10;
        const double waited = now - putAt_;
        return waited > kAtMost || (waited > kAtLeast && _UNNAMED::VI_ARE_VEHICLE_PROP_SETS_LOADED(trailer_));
    }

    // Of every set on the trailer. One that was replaced can still be listed, without anything in it.
    std::vector<Piece> pieces() const {
        std::vector<Piece> found;
        for (int i = 0; i < static_cast<int>(POPULATION::VI_GET_NUM_VEHICLE_PROP_SETS(trailer_)); i++)
            if (const Entity set = PROPSET::_GET_VEHICLE_PROP_SET(trailer_, i); set.valid()) addPieces(set, found);
        return found;
    }

    void addPieces(Entity set, std::vector<Piece>& found) const {
        const int items = ITEMSET::CREATE_ITEMSET(TRUE);
        PROPSET::_GET_ENTITIES_FROM_PROP_SET(set, items, 0, FALSE, FALSE);
        const int count = ITEMSET::GET_ITEMSET_SIZE(items);
        for (int i = 0; i < count; i++) {
            const int item = ITEMSET::GET_INDEXED_ITEM_IN_ITEMSET(i, items);
            const Entity thing = item ? MISC::_GET_OBJECT_FROM_INDEXED_ITEM(item) : Entity{};
            if (!thing.valid() || !ENTITY::DOES_ENTITY_EXIST(thing) || isHeld(thing)) continue;
            found.push_back({thing, ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(trailer_, ENTITY::GET_ENTITY_COORDS(thing, TRUE))});
        }
        ITEMSET::DESTROY_ITEMSET(items);
    }

    bool isHeld(Entity thing) const {
        return std::any_of(held_.begin(), held_.end(), [&](const Piece& piece) { return piece.thing == thing; });
    }

    // Leaves only the pieces before the line, or only those behind it.
    void cut(bool keepsFront) {
        for (const Piece& piece : pieces()) {
            if (isBefore(piece) == keepsFront) continue;
            Entity thing = piece.thing;
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(thing, TRUE, TRUE), ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&thing));
        }
    }

    bool isBefore(const Piece& piece) const { return piece.at.y >= filling_.cut; }

    // Fastens what is left to the trailer itself, so that it stays when its set goes. The straps go with the set, and so may what they are tied to.
    void hold(bool front) {
        constexpr uint64_t kStrapEnd = 0x9F5D9B9259072D06;
        const float ahead = ENTITY::GET_ENTITY_HEADING(trailer_);
        for (const Piece& piece : pieces()) {
            if (isBefore(piece) != front || model::of(piece.thing) == kStrapEnd) continue;
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(piece.thing, TRUE, TRUE);
            const float turn = ENTITY::GET_ENTITY_HEADING(piece.thing) - ahead;
            ENTITY::DETACH_ENTITY(piece.thing, FALSE, FALSE);
            ENTITY::ATTACH_ENTITY_TO_ENTITY(piece.thing, trailer_, 0, piece.at, {0, 0, turn}, FALSE, FALSE, TRUE, FALSE, 2);
            held_.push_back(piece);
        }
    }

    Vehicle trailer_;
    saltgrass::Filling filling_;
    Step step_ = Step::Done;
    double putAt_ = 0;
    std::vector<Piece> held_;
};

// The job's page on the phone: hears its presses and puts words where its layout looks for them, the phone's data store.
#pragma once
#include <windows.h>

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "build/pages.h"
#include "game/joaat.h"
#include "phone.h"
#include "phone_ear.h"
#include "phone_edit.h"
#include "sdk/inc/main.h"
#include "sdk/inc/natives.h"

class PhonePage {
public:
    static constexpr uint32_t kAppId = uint32_t(joaat("larpsaltgrass"));

    bool isOpen() const { return ear_.isOpen(); }
    bool takeOpened() { return ear_.takeOpened(); }

    // The channel is ours alone, so the messages can be taken off it.
    void hear(double now) {
        constexpr Hash kChannel = joaat(phone_edit::kChannel);
        for (int i = 0; i < 32 && UIEVENTS::EVENTS_UI_IS_PENDING(kChannel); i++) {
            uint64_t message[8] = {};
            if (UIEVENTS::EVENTS_UI_PEEK_MESSAGE(kChannel, reinterpret_cast<Any>(message))) ear_.hear({static_cast<uint32_t>(message[0]), static_cast<uint32_t>(message[1])}, now);
            UIEVENTS::EVENTS_UI_POP_MESSAGE(kChannel);
        }
    }

    // The row that was pressed. A page that has just changed under the thumb takes no press.
    std::optional<int> takeRow(double now) {
        const std::optional<int> row = ear_.takeRow();
        return now - changedAt_ < kGuard ? std::nullopt : row;
    }

    // Everything is written again: a loaded save can start with an empty data store.
    void forget() {
        switchNow_ = {}, wordsNow_ = {}, focusNow_ = -1, tileNow_ = std::nullopt;
    }

    // In each frame, open or not: the layout looks for its words as it opens.
    void show(const saltgrass::PhoneView& view, double now) {
        if (!root_) begin();
        if (tileNow_ != ear_.tileFocused()) tileNow_ = ear_.tileFocused(), DATABINDING::_DATABINDING_WRITE_DATA_BOOL(tile_, *tileNow_ ? TRUE : FALSE);
        if (view.title != title_ || view.rows.size() != rows_) title_ = view.title, rows_ = view.rows.size(), changedAt_ = now, justOpened_ = false;
        if (ear_.isOpen() && !wasOpen_) changedAt_ = now, justOpened_ = true;
        wasOpen_ = ear_.isOpen();
        say(pages::Text::Title, view.title), say(pages::Text::Hint, view.hint);
        for (size_t i = 0; i < pages::kFacts; i++) {
            const bool isShown = i < view.facts.size();
            turn(after(pages::Switch::Fact0Shown, i), isShown);
            if (isShown) say(after(pages::Text::Fact0, 2 * i), view.facts[i].text), say(after(pages::Text::Fact0, 2 * i + 1), view.facts[i].value);
        }
        for (size_t i = 0; i < pages::kRows; i++) {
            const bool isShown = i < view.rows.size();
            if (isShown || now - changedAt_ > kLeaves) turn(after(pages::Switch::Row0Shown, i), isShown);
            const saltgrass::Line row = isShown ? view.rows[i] : saltgrass::Line{};
            say(after(pages::Text::Row0, 3 * i), row.text), say(after(pages::Text::Row0, 3 * i + 1), row.value), say(after(pages::Text::Row0, 3 * i + 2), row.note);
        }
        // Only a change of the index moves the focus, so it goes to 1 and back: at once, as a row that goes would take the focus with it,
        // and again when the new rows are there.
        // Between two pages of one row it stays where it is: a row that isn't there would take it.
        const double since = now - changedAt_;
        const bool flips = since < kFlips || (since >= kSettles && since < kSettles + kFlips);
        const bool hasSecondRow = switchNow_[static_cast<size_t>(after(pages::Switch::Row0Shown, 1))] == true;
        const int focus = flips && (justOpened_ || hasSecondRow) ? 1 : 0;
        if (focus != focusNow_) DATABINDING::_DATABINDING_WRITE_DATA_INT(focus_, focus), focusNow_ = focus;
    }

private:
    static constexpr double kGuard = 0.4, kFlips = 0.1, kLeaves = 0.2, kSettles = 0.3;
    static_assert(pages::kRows == saltgrass::Phone::kRows && pages::kRows == std::size(saltgrass::PhoneWords{}.rows));

    static saltgrass::PhoneWords words() {
        saltgrass::PhoneWords all{uint32_t(joaat("item_focused")), uint32_t(joaat("item_selected")), kAppId, uint32_t(joaat("larpsaltgrass_opened")), uint32_t(joaat("larpsaltgrass_back")), {}};
        for (size_t i = 0; i < std::size(all.rows); i++) all.rows[i] = uint32_t(joaat(("larpsaltgrass_row_" + std::to_string(i)).c_str()));
        return all;
    }

    void begin() {
        root_ = static_cast<int>(DATABINDING::_DATABINDING_ADD_DATA_CONTAINER_FROM_PATH_BY_HASH(0, joaat("larpsaltgrass")));
        for (size_t i = 0; i < pages::kTextCount; i++) texts_[i] = number(std::string("t_") + pages::kTextNames[i]);
        for (size_t i = 0; i < pages::kSwitchCount; i++) switches_[i] = static_cast<int>(DATABINDING::_DATABINDING_ADD_DATA_BOOL_BY_HASH(root_, joaat(pages::kSwitchNames[i]), FALSE));
        focus_ = number("focus");
        tile_ = static_cast<int>(DATABINDING::_DATABINDING_ADD_DATA_BOOL_BY_HASH(root_, joaat("tile_focused"), FALSE));
    }
    int number(const std::string& name) const { return static_cast<int>(DATABINDING::_DATABINDING_ADD_DATA_INT_BY_HASH(root_, joaat(name.c_str()), 0)); }

    template <typename Name>
    static Name after(Name first, size_t steps) { return static_cast<Name>(static_cast<size_t>(first) + steps); }

    void turn(pages::Switch which, bool on) {
        std::optional<bool>& now = switchNow_[static_cast<size_t>(which)];
        if (now != on) DATABINDING::_DATABINDING_WRITE_DATA_BOOL(switches_[static_cast<size_t>(which)], on ? TRUE : FALSE), now = on;
    }

    // A text on the screen changes only when its label does, so each has two and takes turns.
    void say(pages::Text which, const std::string& words) {
        const size_t slot = static_cast<size_t>(which);
        if (wordsNow_[slot] == words) return;
        const int turn = 1 - turnNow_[slot];
        const std::string label = std::string("larpsaltgrass_") + pages::kTextNames[slot] + "_" + std::to_string(turn);
        if (!textLabelSet(joaat(label.c_str()), words.empty() ? " " : words.c_str())) return;
        DATABINDING::_DATABINDING_WRITE_DATA_INT(texts_[slot], turn);
        turnNow_[slot] = turn, wordsNow_[slot] = words;
    }

    saltgrass::PhoneEar ear_{words()};
    bool wasOpen_ = false, justOpened_ = false;
    std::optional<bool> tileNow_;
    double changedAt_ = -1;
    std::string title_;
    size_t rows_ = 0;
    int root_ = 0, tile_ = 0, focus_ = 0, focusNow_ = 0;
    std::array<int, pages::kTextCount> texts_{}, turnNow_{};
    std::array<std::optional<std::string>, pages::kTextCount> wordsNow_;
    std::array<int, pages::kSwitchCount> switches_{};
    std::array<std::optional<bool>, pages::kSwitchCount> switchNow_;
};

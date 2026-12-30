// The job's page on the phone: hears its presses and puts words where its layout looks for them, the phone's data store.
#pragma once
#include <windows.h>

#include <array>
#include <cstring>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "build/pages.h"
#include "game/prompt.h"
#include "phone.h"
#include "sdk/inc/main.h"
#include "sdk/inc/natives.h"

class PhonePage {
public:
    // It only copies the phone's messages: taking one would keep it from the game.
    static bool listen() { return nativeWatch(0x0D8086C86FDC8EFCull, &onPeek); }  // EVENTS_UI_PEEK_MESSAGE

    bool isOpen() const { return isOpen_; }
    bool takeOpened() { return std::exchange(wasOpened_, false); }

    void hear(double now) {
        std::vector<Message> messages;
        AcquireSRWLockExclusive(&lock_);
        messages.swap(heard_);
        ReleaseSRWLockExclusive(&lock_);
        for (const Message& m : messages) hear(m, now);
    }

    // The row that was pressed. A page that has just changed under the thumb takes no press.
    std::optional<int> takeRow(double now) {
        const std::optional<int> row = std::exchange(row_, std::nullopt);
        return now - changedAt_ < kGuard ? std::nullopt : row;
    }

    // Everything is written again: a loaded save can start with an empty data store.
    void forget() {
        switchNow_ = {}, wordsNow_ = {}, focusNow_ = -1;
    }

    // In each frame, open or not: the layout looks for its words as it opens.
    void show(const saltgrass::PhoneView& view, double now) {
        if (!root_) begin();
        if (view.title != title_ || view.rows.size() != rows_) title_ = view.title, rows_ = view.rows.size(), changedAt_ = now;
        say(pages::Text::Title, view.title), say(pages::Text::Hint, view.hint);
        for (size_t i = 0; i < pages::kFacts; i++) {
            const bool isShown = i < view.facts.size();
            turn(after(pages::Switch::Fact0Shown, i), isShown);
            if (isShown) say(after(pages::Text::Fact0, 2 * i), view.facts[i].text), say(after(pages::Text::Fact0, 2 * i + 1), view.facts[i].value);
        }
        for (size_t i = 0; i < pages::kRows; i++) {
            const bool isShown = i < view.rows.size();
            turn(after(pages::Switch::Row0Shown, i), isShown);
            if (!isShown) continue;
            const saltgrass::Line& row = view.rows[i];
            say(after(pages::Text::Row0, 3 * i), row.text), say(after(pages::Text::Row0, 3 * i + 1), row.value), say(after(pages::Text::Row0, 3 * i + 2), row.note);
        }
        // Only a change of the index moves the focus, so it goes to 1 and back after each new page.
        const int focus = now - changedAt_ >= kSettles && now - changedAt_ < kSettles + 0.1 ? 1 : 0;
        if (focus != focusNow_) DATABINDING::_DATABINDING_WRITE_DATA_INT(focus_, focus), focusNow_ = focus;
    }

private:
    struct Message {
        uint32_t event, parameter;
    };
    static constexpr double kGuard = 0.4, kSettles = 0.3, kSamePress = 0.12;
    static_assert(pages::kRows == saltgrass::Phone::kRows);

    static void onPeek(uint64_t, const uint64_t* args, int argc, const uint64_t* ret) {
        if (argc < 2 || !ret || !(ret[0] & 0xFF) || static_cast<uint32_t>(args[0]) != uint32_t(joaat("cellphone")) || !args[1]) return;
        uint64_t cells[2];
        std::memcpy(cells, reinterpret_cast<const void*>(args[1]), sizeof(cells));
        AcquireSRWLockExclusive(&lock_);
        if (heard_.size() < 64) heard_.push_back({static_cast<uint32_t>(cells[0]), static_cast<uint32_t>(cells[1])});
        ReleaseSRWLockExclusive(&lock_);
    }

    void hear(Message m, double now) {
        constexpr uint32_t kFocused = uint32_t(joaat("item_focused")), kSelected = uint32_t(joaat("item_selected"));
        constexpr uint32_t kOpenedFromHotbox = uint32_t(joaat("larphotbox_button_job"));
        if (m.event != kFocused && m.event != kSelected) return;
        const bool isPress = m.event == kSelected;
        const int row = rowOf(m.parameter);
        if (row < 0) {
            const bool opens = isPress && m.parameter == kOpenedFromHotbox;
            if (opens && !isOpen_) wasOpened_ = true, changedAt_ = now;
            isOpen_ = opens;  // Back, the home screen or another app
            return;
        }
        isOpen_ = true;
        if (!isPress || (m.parameter == last_ && now - lastAt_ < kSamePress)) return;  // more than one script looks at the same message
        last_ = m.parameter, lastAt_ = now, row_ = row;
    }

    static int rowOf(uint32_t parameter) {
        for (size_t i = 0; i < pages::kRows; i++)
            if (parameter == uint32_t(joaat(("larpsaltgrass_row_" + std::to_string(i)).c_str()))) return static_cast<int>(i);
        return -1;
    }

    void begin() {
        root_ = static_cast<int>(DATABINDING::_DATABINDING_ADD_DATA_CONTAINER_FROM_PATH_BY_HASH(0, joaat("larpsaltgrass")));
        for (size_t i = 0; i < pages::kTextCount; i++) texts_[i] = number(std::string("t_") + pages::kTextNames[i]);
        for (size_t i = 0; i < pages::kSwitchCount; i++) switches_[i] = static_cast<int>(DATABINDING::_DATABINDING_ADD_DATA_BOOL_BY_HASH(root_, joaat(pages::kSwitchNames[i]), FALSE));
        focus_ = number("focus");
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

    static inline SRWLOCK lock_ = SRWLOCK_INIT;
    static inline std::vector<Message> heard_;

    bool isOpen_ = false, wasOpened_ = false;
    std::optional<int> row_;
    uint32_t last_ = 0;
    double lastAt_ = -1, changedAt_ = -1;
    std::string title_;
    size_t rows_ = 0;
    int root_ = 0, focus_ = 0, focusNow_ = 0;
    std::array<int, pages::kTextCount> texts_{}, turnNow_{};
    std::array<std::optional<std::string>, pages::kTextCount> wordsNow_;
    std::array<int, pages::kSwitchCount> switches_{};
    std::array<std::optional<bool>, pages::kSwitchCount> switchNow_;
};

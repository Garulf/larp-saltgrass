// A line of ours among the game's prompts at the bottom right, with a button.
#pragma once
#include "sdk/inc/main.h"
#include "sdk/inc/natives.h"

constexpr Hash joaat(const char* text) {
    uint32_t h = 0;
    for (; *text; text++) h += static_cast<unsigned char>(*text >= 'A' && *text <= 'Z' ? *text + 32 : *text), h += h << 10, h ^= h >> 6;
    h += h << 3, h ^= h >> 11;
    return static_cast<Hash>(h + (h << 15));
}

class Prompt {
public:
    enum class Shown { OnFoot = 1, InVehicle = 2 };

    Prompt(const char* name, const char* words, Shown shown) : label_(joaat(name)), when_(shown) { textLabelSet(label_, words); }
    ~Prompt() { hide(); }
    Prompt(const Prompt&) = delete;
    Prompt& operator=(const Prompt&) = delete;

    // Shows the line while WANTED. TRUE in the moment the player presses its button.
    bool offer(bool wanted) {
        if (!wanted) return hide(), false;
        if (!shown()) show();
        return HUD::_UI_PROMPT_IS_JUST_PRESSED(handle_) != FALSE;
    }

    void hide() {
        if (shown()) HUD::_UI_PROMPT_DELETE(handle_);
        handle_ = 0;
    }

private:
    static constexpr Hash kButton = joaat("INPUT_CONTEXT_X");

    bool shown() const { return handle_ && HUD::_UI_PROMPT_IS_VALID(handle_); }
    void show() {
        constexpr int kPriority = 3;
        handle_ = HUD::_UI_PROMPT_REGISTER_BEGIN();
        HUD::_UI_PROMPT_SET_CONTROL_ACTION(handle_, kButton);
        _UNNAMED::_0x62CFE87AB90C8339(handle_, static_cast<int>(label_));  // its text
        HUD::_UI_PROMPT_SET_PRIORITY(handle_, kPriority);
        HUD::_UI_PROMPT_SET_TRANSPORT_MODE(handle_, static_cast<int>(when_));
        HUD::_UI_PROMPT_SET_STANDARD_MODE(handle_, 0);
        HUD::_UI_PROMPT_REGISTER_END(handle_);
    }

    Hash label_;
    Shown when_;
    int handle_ = 0;
};

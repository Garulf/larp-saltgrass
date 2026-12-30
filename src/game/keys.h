// The keys and pad buttons that work the panel. The game doesn't get them while it is open.
#pragma once
#include <windows.h>

#include <array>
#include <optional>

#include "desk.h"
#include "sdk/inc/main.h"

class Keys {
public:
    // The press that began in this frame. Call it in every frame, so that a key held from before isn't one.
    std::optional<saltgrass::Press> take(bool open) {
        std::optional<saltgrass::Press> pressed;
        for (Key& key : keys_) {
            const bool down = keyIsDown(key.code) != FALSE;
            if (down && !key.down) pressed = key.press;
            key.down = down;
        }
        if (open) blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV);
        return open ? pressed : std::nullopt;
    }

private:
    struct Key {
        int code;
        saltgrass::Press press;
        bool down = false;
    };
    std::array<Key, 8> keys_{{{VK_UP, saltgrass::Press::Up}, {VK_DOWN, saltgrass::Press::Down}, {VK_RETURN, saltgrass::Press::Choose},
                              {VK_BACK, saltgrass::Press::Back}, {VK_GAMEPAD_DPAD_UP, saltgrass::Press::Up}, {VK_GAMEPAD_DPAD_DOWN, saltgrass::Press::Down},
                              {VK_GAMEPAD_A, saltgrass::Press::Choose}, {VK_GAMEPAD_B, saltgrass::Press::Back}}};
};

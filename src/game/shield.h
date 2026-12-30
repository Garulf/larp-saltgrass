// Keeps the police off a driver who did nothing.
#pragma once
#include "sdk/inc/main.h"
#include "sdk/inc/natives.h"

class Shield {
public:
    // Call in each frame. What another script has blocked is left alone.
    void hold(bool isInnocent, Ped player) {
        if (isInnocent == isUp_ || (isInnocent && _UNNAMED::VI_IS_WANTED_LEVEL_BLOCKED(player))) return;
        MISC::VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT(player, isInnocent);
        isUp_ = isInnocent;
    }

private:
    bool isUp_ = false;
};

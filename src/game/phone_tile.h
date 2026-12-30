// The job's own tile on the phone's home screen.
#pragma once
#include <optional>
#include <string>

#include "build/pages.h"
#include "game/layout_hook.h"
#include "game/phone_page.h"
#include "name64.h"
#include "sdk/inc/main.h"

class PhoneTile {
public:
    // Call from the script. A tile that opens nothing would be worse than none, so there is none without the hook.
    explicit PhoneTile(bool isHooked) {
        if (!isHooked && !layout_hook::launcherIsOurs()) problem_ = "another mod keeps the phone's layouts to itself";
        else if (!phoneAppAdd(PhonePage::kAppId, names::name64(icon()))) problem_ = "this ViceHook can't add a phone app, or the home screen is full";
    }

    // One line for the log, once it is known how it went.
    std::optional<std::string> news() {
        if (isTold_) return std::nullopt;
        for (const layout_hook::Edit* edit : {&layout_hook::launcher, &layout_hook::home, &layout_hook::tile})
            if (const char* why = edit->problem) problem_ = why;
        const bool isWhole = layout_hook::launcher.done && layout_hook::home.done && layout_hook::tile.done;
        if (!problem_ && !isWhole) return std::nullopt;
        isTold_ = true;
        if (!problem_) return "The app is on the phone.";
        phoneAppRemove(PhonePage::kAppId);
        return std::string("No app on the phone: ") + problem_ + ". Loads are still to be had in the cab and at the yards.";
    }

private:
    // The game ships an icon for a map app that its phone doesn't have. Ours takes its place as it is read.
    static const char* icon() {
        constexpr const char* kIcon = "app_icon_map";
        constexpr uint64_t kOffset = 0xd433c00;
        constexpr uint32_t kStoredSize = 10441;
        return textureSwapAdd("ttdb_ui.ttpf", kOffset, kStoredSize, sizeof(pages::kIcon), pages::kIcon) > 0 ? kIcon : "app_icon_default";
    }

    const char* problem_ = nullptr;
    bool isTold_ = false;
};

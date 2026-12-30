// Lets the driver know that the phone has a message: it buzzes, shakes the pad, and its tile gets the red dot.
#pragma once
#include <windows.h>

#include <filesystem>
#include <fstream>

#include "buzz.h"
#include "game/phone_page.h"
#include "sdk/inc/main.h"
#include "sdk/inc/natives.h"

class Ringer {
public:
    Ringer() : path_(std::filesystem::temp_directory_path() / L"saltgrass-buzz.wav") {
        const std::string sound = saltgrass::buzz();
        std::ofstream(path_, std::ios::binary).write(sound.data(), static_cast<std::streamsize>(sound.size()));
    }

    void ring(Ped player) const {
        constexpr float kHeardFor = 30, kVolume = 0.5f;  // from the game's camera, which hangs well behind a truck
        audioPlayAt(path_.c_str(), ENTITY::GET_ENTITY_COORDS(player, TRUE), kHeardFor, kVolume, FALSE);
        PAD::SET_CONTROL_SHAKE(0, 300, 90);
        mark(true);
    }
    void read() const { mark(false); }

private:
    static void mark(bool on) {
        using Badge = BOOL (*)(uint32_t, BOOL);  // not in every ViceHook
        static const auto badge = reinterpret_cast<Badge>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ViceHook.dll"), "phoneAppBadge")));
        if (badge) badge(PhonePage::kAppId, on);
    }

    std::filesystem::path path_;
};

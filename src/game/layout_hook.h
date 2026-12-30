// Hands the game our layouts at the moment it reads its own. The launcher, the home screen and the app's flow are read once per
// game start, in any order, the app's screen each time the app opens. Works only on the build whose code is as expected.
#pragma once
#include <windows.h>

#include <atomic>
#include <vector>

#include "build/pages.h"
#include "chain.h"
#include "phone_edit.h"
#include "sdk/inc/main.h"
#include "stream_name.h"

namespace layout_hook {

inline constexpr uintptr_t kOpen = 0x48c90;
inline constexpr uint8_t kOpenStarts[] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0x30, 0x01, 0x00, 0x00};
using Open = void* (*)(void* manager, const char* name, const char* mode, bool flag);

// What became of an edit: the game may not have read the file yet.
struct Edit {
    std::atomic<bool> done{false};
    std::atomic<const char*> problem{nullptr};
    bool isSettled() const { return done || problem; }
};

inline Open next = nullptr;
inline Edit launcher, home, tile;

// The launcher is not read again after a reload of the plugins, so the process remembers that it is ours.
inline constexpr wchar_t kOurs[] = L"LARPSALTGRASS_IN_LAUNCHER";
inline bool launcherIsOurs() { return GetEnvironmentVariableW(kOurs, nullptr, 0) > 0; }

// What the game still reads must stay where it is, so the last few buffers are kept.
class Buffers {
public:
    const std::vector<uint8_t>& keep(std::vector<uint8_t> bytes) {
        AcquireSRWLockExclusive(&lock_);
        std::vector<uint8_t>& place = kept_[next_++ % kCount];
        place.swap(bytes);
        ReleaseSRWLockExclusive(&lock_);
        return place;
    }

private:
    static constexpr size_t kCount = 32;
    SRWLOCK lock_ = SRWLOCK_INIT;
    std::vector<uint8_t> kept_[kCount];
    size_t next_ = 0;
};
inline Buffers buffers;

inline bool edited(const MemoryName& file, const char* (*edit)(layout::Tokens&), Edit& state, MemoryName& out) {
    layout::Tokens tokens;
    const char* problem = layout::read(file.bytes, file.size, tokens) ? edit(tokens) : "it can't be read";
    if (problem) return state.problem = problem, false;
    const std::vector<uint8_t>& bytes = buffers.keep(layout::write(tokens));
    out = {bytes.data(), bytes.size(), file.rest};
    return state.done = true;
}

inline bool replacement(const MemoryName& file, MemoryName& out) {
    switch (phone_edit::recognise(file.bytes, file.size)) {
        case phone_edit::File::Launcher: return edited(file, &phone_edit::editLauncher, launcher, out) && SetEnvironmentVariableW(kOurs, L"1");
        // With a launcher that isn't ours, the tile's link would lead nowhere.
        case phone_edit::File::Home: return !launcher.problem && edited(file, &phone_edit::editHome, home, out);
        case phone_edit::File::Tile: return edited(file, &phone_edit::editTile, tile, out);
        case phone_edit::File::Flow: return out = {pages::kFlow, sizeof(pages::kFlow), file.rest}, true;
        case phone_edit::File::Screen: return out = {pages::kScreen, sizeof(pages::kScreen), file.rest}, true;
        case phone_edit::File::Other: break;
    }
    return false;
}

inline void* open(void* manager, const char* name, const char* mode, bool flag) {
    MemoryName file, ours;
    if (MemoryName::parse(name, file) && replacement(file, ours)) return next(manager, ours.text().c_str(), mode, flag);
    return next(manager, name, mode, flag);
}

inline bool isPlugin(uintptr_t at) {
    size_t size = 0;
    const auto start = reinterpret_cast<uintptr_t>(getGameImage(&size));
    HMODULE module = nullptr;
    return !(at >= start && at < start + size) &&
           GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(at), &module);
}

// Hotbox takes the same function, and ViceHook gives a function to one plugin only. Then ours goes before Hotbox's own, which gets
// every call that we pass on.
inline bool install(HMODULE module) {
    size_t size = 0;
    auto* image = static_cast<uint8_t*>(getGameImage(&size));
    if (!image || size < kOpen + sizeof(kOpenStarts)) return false;
    const auto read = [](uintptr_t at, void* out, size_t bytes) { return memRead(reinterpret_cast<const void*>(at), out, bytes) != FALSE; };
    const auto function = reinterpret_cast<uintptr_t>(image + kOpen);
    const auto ours = reinterpret_cast<void*>(&open);
    const auto original = reinterpret_cast<void**>(&next);
    if (!chain::isHooked(function, kOpenStarts, read)) return hookInstall(module, image + kOpen, ours, original, kOpenStarts, sizeof(kOpenStarts)) > 0;
    const uintptr_t other = chain::hookerOf(function, read, &isPlugin);
    return other && hookInstall(module, reinterpret_cast<void*>(other), ours, original, nullptr, 0) > 0;
}

}  // namespace layout_hook

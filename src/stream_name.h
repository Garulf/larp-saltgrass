#pragma once
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

// The game reads a layout by opening a name such as "memory:$00000001D3A0,1234,0:homescreen_main.zmt": a place in
// memory, its size, a flag and the file's name. Opening another place in its stead is how ours get in.
struct MemoryName {
    const uint8_t* bytes = nullptr;
    size_t size = 0;
    std::string rest;  // the flag and the file's name

    static constexpr char kStart[] = "memory:$";
    static bool looksRight(const char* name) { return name && !std::strncmp(name, kStart, sizeof(kStart) - 1); }

    static bool parse(const char* name, MemoryName& out) {
        if (!looksRight(name)) return false;
        const char* at = name + sizeof(kStart) - 1;
        char* end = nullptr;
        const uint64_t address = std::strtoull(at, &end, 16);
        if (end == at || *end != ',' || !address) return false;
        at = end + 1;
        const long long size = std::strtoll(at, &end, 10);
        if (end == at || *end != ',' || size <= 0) return false;
        out.bytes = reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(address));
        out.size = static_cast<size_t>(size);
        out.rest = end + 1;
        return true;
    }

    std::string text() const {
        char start[64];
        std::snprintf(start, sizeof(start), "%s%016" PRIX64 ",%zu,", kStart, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(bytes)), size);
        return start + rest;
    }
};

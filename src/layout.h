// Reading and writing the game's layouts (RBF0), from ViceHook's src/phonelayout.h:
// https://github.com/0x000NULL/vicehook, MIT License, Copyright (c) 2026 Ethan Aldrich (see LICENSES/vicehook.txt).
#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace layout {

enum : uint8_t { kStruct = 0, kInt = 1, kTrue = 2, kFalse = 3, kFloat = 4, kVec3 = 5, kString = 6, kClose = 16, kData, kVersion };
struct Token {
    uint8_t type;
    std::string name, value;
};
using Tokens = std::vector<Token>;
using Bytes = std::vector<uint8_t>;

inline bool read(const uint8_t* in, size_t size, Tokens& out) {
    if (size < 4 || std::memcmp(in, "RBF0", 4)) return false;
    size_t at = 4;
    std::vector<std::string> names;
    const auto take = [&](size_t n, std::string& s) {
        if (n > size - at) return false;
        s.assign(reinterpret_cast<const char*>(in) + at, n), at += n;
        return true;
    };
    const auto u16 = [&](uint32_t& v) {
        if (size - at < 2) return false;
        v = static_cast<uint32_t>(in[at] | in[at + 1] << 8), at += 2;
        return true;
    };
    int depth = 0;
    while (at < size) {
        uint32_t tag, low, high;
        Token t{};
        if (!u16(tag)) return false;
        if (tag == 0xFFFF) {
            t.type = kClose;
            if (--depth < 0) return false;
        } else if (tag == 0xFFFB) {
            t.type = kVersion;
            if (!take(2, t.value)) return false;
        } else if (tag == 0xFFFD) {
            t.type = kData;
            if (!u16(low) || !u16(high) || !take(low | high << 16, t.value)) return false;
        } else {
            t.type = static_cast<uint8_t>(tag >> 12);
            const uint32_t index = tag & 0xFFF;
            if (t.type > kString || index > names.size()) return false;
            if (index == names.size()) {
                std::string name;
                if (!u16(low) || !take(low, name)) return false;
                names.push_back(name);
            }
            t.name = names[index];
            size_t length = t.type == kStruct ? 6 : t.type == kInt || t.type == kFloat ? 8 : t.type == kVec3 ? 24 : 0;
            if (t.type == kString) {
                if (!u16(low)) return false;
                length = low;
            }
            if (!take(length, t.value)) return false;
            depth += t.type == kStruct;
        }
        out.push_back(std::move(t));
    }
    return depth == 0;
}

inline Bytes write(const Tokens& in) {
    Bytes out{'R', 'B', 'F', '0'};
    std::map<std::string, uint32_t> names;
    const auto u16 = [&](size_t v) { out.push_back(static_cast<uint8_t>(v)), out.push_back(static_cast<uint8_t>(v >> 8)); };
    const auto text = [&](const std::string& s) { out.insert(out.end(), s.begin(), s.end()); };
    for (const Token& t : in) {
        if (t.type == kClose) {
            u16(0xFFFF);
        } else if (t.type == kVersion) {
            u16(0xFFFB);
        } else if (t.type == kData) {
            u16(0xFFFD), u16(t.value.size() & 0xFFFF), u16(t.value.size() >> 16);
        } else {
            const auto [it, first] = names.emplace(t.name, static_cast<uint32_t>(names.size()));
            u16(it->second | static_cast<uint32_t>(t.type) << 12);
            if (first) u16(t.name.size()), text(t.name);
            if (t.type == kString) u16(t.value.size());
        }
        text(t.value);
    }
    return out;
}

inline Token open(const char* name, int attributes = 0) { return {kStruct, name, {0, 0, 0, 0, static_cast<char>(attributes), 0}}; }
inline Token close() { return {kClose, {}, {}}; }
inline Token attribute(const char* name, const char* v) { return {kString, name, v}; }
inline Token data(const char* text) { return {kData, {}, std::string(text, std::strlen(text) + 1)}; }
inline void add(Tokens& to, std::initializer_list<Token> v) { to.insert(to.end(), v); }
inline void word(Tokens& to, const char* name, const char* text) { add(to, {open(name), data(text), close()}); }

// The token after the element (or the attribute) at AT.
inline size_t past(const Tokens& t, size_t at) {
    int depth = 0;
    do depth += t[at].type == kStruct ? 1 : t[at].type == kClose ? -1 : 0;
    while (++at < t.size() && depth > 0);
    return at;
}

// The child NAME of the element at AT, or 0.
inline size_t child(const Tokens& t, size_t at, const char* name) {
    const size_t end = past(t, at) - 1;
    for (size_t i = at + 1; i < end; i = past(t, i))
        if (t[i].type == kStruct && t[i].name == name) return i;
    return 0;
}

inline std::string wordAt(const Tokens& t, size_t element) {
    return element && t[element + 1].type == kData ? std::string(t[element + 1].value.c_str()) : std::string();
}

inline bool isElement(const Token& t, const char* name) { return t.type == kStruct && t.name == name; }

inline Tokens copy(const Tokens& t, size_t at) {
    return {t.begin() + static_cast<std::ptrdiff_t>(at), t.begin() + static_cast<std::ptrdiff_t>(past(t, at))};
}
inline void insert(Tokens& t, size_t at, const Tokens& piece) {
    t.insert(t.begin() + static_cast<std::ptrdiff_t>(at), piece.begin(), piece.end());
}

// How often TEXT occurs as an element's whole text or an attribute; the changed ones get WITH.
inline int replaceWords(Tokens& t, const std::string& text, const char* with) {
    int found = 0;
    for (Token& token : t) {
        if (token.type == kData && token.value.c_str() == text) token.value = data(with).value, found++;
        else if (token.type == kString && token.value == text) token.value = with, found++;
    }
    return found;
}

}  // namespace layout

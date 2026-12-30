// The panel, and the outline of the bay on the ground.
#pragma once
#include <algorithm>
#include <cmath>
#include <string>

#include "panel.h"
#include "rules/pad.h"
#include "sdk/inc/main.h"

namespace drawing {

inline constexpr uint32_t kPaper = 0x10201CE6, kAccent = 0x9CCB6BFF, kInk = 0xF2F0E6FF, kFaint = 0xB9C2B4FF, kDark = 0x10201CFF;
inline constexpr float kTitle = 0.030f, kText = 0.022f, kNote = 0.017f;

// Text in a letter of the game's own, in the plain one until the game's is ready.
inline void text(const std::string& words, float x, float y, float width, float size, uint32_t colour, bool toRight = false) {
    constexpr const char* kFont = "futura_book";
    if (words.empty()) return;
    VhTextStyle style = {};
    style.size = sizeof(style), style.textSize = size, style.rgba = colour;
    style.align = toRight ? 2 : 0, style.fit = VH_TEXT_SHRINK;
    const int made = textStyleCreate(&style);
    int texture = 0, across = 0, down = 0;
    float em = 0, spread = 0;
    const bool isReady = gameAtlasSdf(kFont, &texture, &across, &down, &em, &spread) == 1;
    const float room = size * 1.5f;
    if (isReady) drawGameText(kFont, words.c_str(), x, y, width, room, made);
    else drawTextStyled(words.c_str(), x, y, width, room, made);
}

// HINT is a last line in a smaller size.
inline void panel(const saltgrass::Panel& panel, const char* hint = nullptr) {
    constexpr float kWidth = 0.27f, kPadding = 0.012f, kTop = 0.06f, kRight = 0.985f, kBar = 0.004f, kHead = 0.056f, kRow = 0.036f, kNoteRow = 0.024f, kValue = 0.09f;
    const float x = kRight - kWidth, inside = kWidth - 2 * kPadding;
    float height = kHead + kPadding + (hint ? kRow : 0);
    for (const saltgrass::Line& line : panel.lines) height += kRow + (line.note.empty() ? 0 : kNoteRow);
    drawRect(x, kTop, kWidth, height, kPaper);
    drawRect(x, kTop, kWidth, kBar, kAccent);
    text(panel.title, x + kPadding, kTop + 0.013f, inside, kTitle, kAccent);
    float y = kTop + kHead;
    for (size_t i = 0; i < panel.lines.size(); i++) {
        const saltgrass::Line& line = panel.lines[i];
        const float row = kRow + (line.note.empty() ? 0 : kNoteRow);
        const bool isChosen = static_cast<int>(i) == panel.chosen;
        if (isChosen) drawRect(x, y - 0.004f, kWidth, row, kAccent);
        text(line.text, x + kPadding, y, inside - (line.value.empty() ? 0 : kValue), kText, isChosen ? kDark : kInk);
        text(line.value, x + kPadding + inside - kValue, y, kValue, kText, isChosen ? kDark : kInk, true);
        text(line.note, x + kPadding, y + 0.029f, inside, kNote, isChosen ? kDark : kFaint);
        y += row;
    }
    if (hint) text(hint, x + kPadding, y + 0.006f, inside, kNote, kFaint);
}

// In short pieces, so that an end behind the camera doesn't take the whole line away.
inline void groundLine(saltgrass::Point a, saltgrass::Point b, float height, uint32_t colour) {
    constexpr int kPieces = 10;
    constexpr float kWidth = 0.003f;
    float lastX = 0, lastY = 0;
    bool wasSeen = false;
    for (int i = 0; i <= kPieces; i++) {
        const float t = static_cast<float>(i) / kPieces;
        const Vector3 at = {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, height + 0.05f};
        float x = 0, y = 0;
        const bool seen = worldToScreen(&at, &x, &y) != FALSE;
        if (seen && wasSeen) drawLine(lastX, lastY, x, y, kWidth, colour);
        lastX = x, lastY = y, wasSeen = seen;
    }
}

inline void bay(const saltgrass::Bay& bay, float height, bool isGood) {
    constexpr float kHalfLength = 7.5f, kHalfWidth = 1.8f;
    constexpr uint32_t kOpen = 0xFFD464FF, kGood = 0x49D07AFF;
    const uint32_t colour = isGood ? kGood : kOpen;
    const auto corner = [&](float ahead, float left) { return saltgrass::pads::along(bay.at, bay.heading, ahead, left); };
    groundLine(corner(-kHalfLength, kHalfWidth), corner(kHalfLength, kHalfWidth), height, colour);
    groundLine(corner(-kHalfLength, -kHalfWidth), corner(kHalfLength, -kHalfWidth), height, colour);
    groundLine(corner(-kHalfLength, kHalfWidth), corner(-kHalfLength, -kHalfWidth), height, colour);
}

}  // namespace drawing

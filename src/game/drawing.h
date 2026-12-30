// The panel, and the outline of the bay on the ground.
#pragma once
#include <algorithm>
#include <cmath>
#include <string>

#include "panel.h"
#include "rules/pad.h"
#include "sdk/inc/main.h"

namespace drawing {

inline constexpr uint32_t kPaper = 0x10201CD8, kAccent = 0x9CCB6BFF, kInk = 0xF2F0E6FF, kFaint = 0xB9C2B4FF, kChosen = 0x9CCB6B38;

// HINT is a last line in a smaller size.
inline void panel(const saltgrass::Panel& panel, const char* hint = nullptr) {
    constexpr float kTitle = 0.026f, kText = 0.019f, kRow = 0.034f, kPadding = 0.012f, kTop = 0.06f, kRight = 0.985f, kBar = 0.004f;
    float width = getTextWidth(panel.title.c_str(), kTitle);
    for (const std::string& line : panel.lines) width = std::max(width, getTextWidth(line.c_str(), kText));
    if (hint) width = std::max(width, getTextWidth(hint, kText));
    width = std::min(width + 2 * kPadding, 0.6f);
    const float x = kRight - width, rows = static_cast<float>(panel.lines.size() + (hint ? 1 : 0));
    drawRect(x, kTop, width, 0.05f + rows * kRow + kPadding, kPaper);
    drawRect(x, kTop, width, kBar, kAccent);
    drawText(panel.title.c_str(), x + kPadding, kTop + 0.014f, kTitle, kAccent, 0);
    float y = kTop + 0.052f;
    for (size_t i = 0; i < panel.lines.size(); i++, y += kRow) {
        if (static_cast<int>(i) == panel.chosen) drawRect(x, y - 0.005f, width, kRow, kChosen);
        drawText(panel.lines[i].c_str(), x + kPadding, y, kText, kInk, 0);
    }
    if (hint) drawText(hint, x + kPadding, y, kText, kFaint, 0);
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

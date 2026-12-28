#include "main.h"

#include "lines.h"
#include "words.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace words {

namespace {
// The first turn. Only what is really heard: the rest of the page is in the bubbles (stand.cpp).
struct Line { float from, to; const char *english, *japanese; };
constexpr Line kNamed = {1.00f, 3.50f, "My ability is called... Mandom.", "能力名は『マンダム』"};

// Each strength is a picture of its own, so only a few of them.
void write(const char* text, float seen, bool japanese) {
    static std::map<int, int> styles[2];
    auto& made = styles[japanese];
    const int step = std::clamp(static_cast<int>(seen * 6 + 0.5f), 0, 6);
    if (!step) return;
    auto it = made.find(step);
    if (it == made.end()) {
        const int font = createFont(japanese ? "Yu Gothic UI" : "Segoe UI", 600, !japanese);
        const uint32_t a = static_cast<uint32_t>(step * 255 / 6);
        VhTextStyle s{};
        s.size = sizeof(s), s.font = font >= 0 ? font : 5, s.textSize = 0.030f;
        s.rgba = 0xFFFFFF00 | a, s.rgbaBottom = 0xF2ECFF00 | a;
        s.outline = 0.0028f, s.outlineRgba = 0x0A0A2000 | a;
        s.shadowX = s.shadowY = 0.0015f, s.shadowRgba = a / 2;
        s.align = 1;
        it = made.emplace(step, textStyleCreate(&s)).first;
    }
    if (it->second >= 0) drawTextStyled(text, 0.5f, 0.915f, 0, 0, it->second);
}

float ramp(float t, float from, float to) { t = std::clamp((t - from) / (to - from), 0.0f, 1.0f); return t * t * (3 - 2 * t); }
float seen(const Line& l, float t, float left) { return ramp(t, l.from, l.from + 0.15f) * (1 - ramp(t, l.to - 0.2f, l.to)) * left; }
}  // namespace

void show(const mandom::Look& look, Tongue tongue) {
    if (!look.on || !look.page || tongue == Tongue::None) return;
    const bool japanese = tongue == Tongue::Japanese;
    write(japanese ? kNamed.japanese : kNamed.english, seen(kNamed, look.since, look.left), japanese);
}

void say(int line, float t, float length, Tongue tongue) {
    if (line < 0 || tongue == Tongue::None) return;
    const bool japanese = tongue == Tongue::Japanese;
    const lines::Line& l = lines::get(line);
    // a short one still has to be read
    write(japanese ? l.japanese : l.english, seen({0, std::max(length + 0.35f, 1.3f), nullptr, nullptr}, t, 1), japanese);
}

}  // namespace words

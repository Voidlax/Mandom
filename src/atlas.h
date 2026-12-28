// Written by assets/make/pack.py: where each letter is in the atlas, in pixels.
#pragma once

namespace atlas {

struct Rect { float x, y, w, h; };
constexpr float kWide = 2048, kHigh = 1536;
constexpr Rect kDo{0, 0, 277, 420};
constexpr Rect kGu{285, 0, 222, 600};
constexpr Rect kOo{515, 0, 246, 280};
constexpr Rect kO1{769, 0, 358, 520};
constexpr Rect kO2{1135, 0, 150, 380};
constexpr Rect kGo1{1293, 0, 237, 440};
constexpr Rect kGo2{1538, 0, 383, 330};
constexpr Rect kGo3{0, 608, 288, 330};
constexpr Rect kGo4{296, 608, 310, 330};
constexpr Rect kName{614, 608, 1149, 230};
constexpr Rect kSixtyGreen{1771, 608, 146, 150};
constexpr Rect kSixtyRed{0, 946, 146, 150};
constexpr Rect kFiveGreen{154, 946, 86, 140};
constexpr Rect kFiveRed{248, 946, 86, 140};
constexpr Rect kOnly{342, 946, 393, 354};
constexpr Rect kNoMore{743, 946, 323, 307};
constexpr Rect kTurnBack{1074, 946, 334, 479};
constexpr Rect kAbility{1416, 946, 211, 363};

}  // namespace atlas

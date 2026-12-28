// The files that travel inside the plugin (assets/assets.rc). Without them, as in the tests, everything comes back empty.
#pragma once
#include <cstdint>
#include <vector>

namespace assets {

constexpr int kSounds = 101;  // and one more for each audio::Voice
constexpr int kAtlas = 120, kMesh = 121;

std::vector<uint8_t> raw(int id);
std::vector<uint8_t> unpacked(int id);  // for the ones pack.py squeezed

}  // namespace assets

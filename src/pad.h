// The controller as the game itself reads it: a DualSense over Bluetooth never shows up in getPadState.
#pragma once
#include <cstdint>
#include <string>

namespace pad {

// Buttons are XINPUT_GAMEPAD_* bits, and these two.
constexpr uint32_t kLt = 0x10000, kRt = 0x20000, kDpad = 0x000F;
// "L1 + R1", "lb+rb", "Square": what is meant, 0 for "none", ~0 for what no pad has. At most two at once.
uint32_t buttons(const std::string& text);

struct State { uint32_t down = 0; float rx = 0, ry = 0; };  // ry: up is above 0
State read(uint32_t of);  // of these buttons, and of the d-pad with one of them down; none on keyboard and mouse
void quiet(uint32_t what);  // this frame: they do nothing in the game
void quietAll();        // nor does anything but the camera and the pause menu
void rumble(int ms, int strength);  // up to 256

}  // namespace pad

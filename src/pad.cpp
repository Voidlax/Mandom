#include "main.h"
#include "natives.h"

#include "pad.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iterator>
#include <initializer_list>

namespace pad {

namespace {
// The SCRIPT_ and FRONTEND_ ones can still be read while the ones of the game itself are switched off.
struct Button { uint32_t bit; const char* names[4]; Hash reads[3]; };
constexpr Button kButtons[] = {
    {0x0100, {"l1", "lb"}, {0xE624C062, 0xE885EF16, 0xCBD5B26E}},
    {0x0200, {"r1", "rb"}, {0x91E9231C, 0x17BEC168, 0x110AD1D2}},
    {kLt, {"l2", "lt"}, {0x2B314A1E, 0x51104035}},
    {kRt, {"r2", "rt"}, {0x26E9CD17, 0x6FED71BC}},
    {0x0040, {"l3", "ls"}, {0xAADDC975, 0x43CDA5B0}},
    {0x0080, {"r3", "rs"}, {0xD04E9FE2, 0x7DA48D2A}},
    {0x1000, {"cross", "a"}, {0x37933367, 0x5734A944}},
    {0x2000, {"circle", "b"}, {0x22A3B800, 0x5B48F938}},
    {0x4000, {"square", "x"}, {0xA4DB0458, 0x39336A4F}},
    {0x8000, {"triangle", "y"}, {0x771D6E13, 0xD7DE6B1E}},
    {0x0001, {"up"}, {0x0DC15ADD, 0x6319DB71, 0x911CB09E}},
    {0x0002, {"down"}, {0xB1DA5574, 0x05CA7C52, 0x4403F97F}},
    {0x0004, {"left"}, {0x1AF81D9E, 0xA65EBAB4, 0xAD7FCC5B}},
    {0x0008, {"right"}, {0x82A9B758, 0xDEB34313, 0x65F9EC5B}}};
constexpr uint32_t kShoulderBits = 0x0300;
constexpr Hash kRightX[] = {0xA6B769E9, 0x3D23549A, 0xA987235F}, kRightY[] = {0x27A5EBC0, 0xEB4130DF, 0xD2047988};
constexpr Hash kShoulders[] = {0xAC4BD4F1, 0x9469BE68, 0xDE794E3E, 0xCBD5B26E, 0x110AD1D2};
constexpr Hash kWeapons[] = {0xB238FE0B, 0x080B8809, 0x6070D032, 0xCE303F91, 0xD0842EDF, 0xF78D7337, 0xFD0F0C2C, 0xCC1075A7,
                             0xC70843F0, 0x8601EC91, 0xDD1F39CD, 0xD14898A0, 0x2A6D2983, 0x197ACAA2, 0x4CC0E2FE, 0x889A626F};
constexpr Hash kRest[] = {
    0x1F8EEF84, 0x5418D8AB,                                      // walking
    0x07CE1E61, 0xF84FA74F, 0xB2F377E8, 0xE30CD707, 0xCEE12B50,  // shooting, aiming, melee, reload, special
    0xF8982F00, 0xF63A17F9, 0x26A18F47, 0x09A92B8B,              // lock on
    0xD9D0E1C0, 0x8FFC75D6, 0x06052D11, 0xCEFD9220,              // jump, sprint, dive, getting in
    0x972F8D1E, 0x4CF871D0, 0x0F39B3D4, 0xE8342FF2, 0x580C4473,  // character wheel, phone, radar, hud
    0x7DCA9C75, 0xB73BCA77, 0xF19BE385, 0xF6BB7378, 0x424BD2D2,  // talk, context
    0x22E0F7E7, 0x9785CE13, 0x9959A6F0};                         // radio, look behind

template <size_t N>
bool down(const Hash (&any)[N]) {
    for (const Hash h : any)
        if (h && (PAD::IS_CONTROL_PRESSED(0, h) || PAD::GET_CONTROL_UNBOUND_NORMAL(0, h) > 0.5f)) return true;
    return false;
}

template <size_t N>
float axis(const Hash (&any)[N]) {
    float most = 0;
    for (const Hash h : any)
        for (const float v : {PAD::GET_CONTROL_NORMAL(0, h), PAD::GET_CONTROL_UNBOUND_NORMAL(0, h)})
            if (std::isfinite(v) && std::fabs(v) <= 1.01f && std::fabs(v) > std::fabs(most)) most = v;
    return most;
}

template <size_t N>
void off(const Hash (&all)[N], BOOL related) {
    for (const Hash h : all) PAD::DISABLE_CONTROL_ACTION(0, h, related);
}
}  // namespace

uint32_t buttons(const std::string& text) {
    std::string t;
    for (const char c : text) if (!isspace(static_cast<unsigned char>(c))) t += static_cast<char>(tolower(static_cast<unsigned char>(c)));
    if (t == "none" || t == "off") return 0;
    uint32_t all = 0;
    int many = 0;
    for (size_t at = 0; at <= t.size(); many++) {
        const size_t end = std::min(t.find('+', at), t.size());
        const std::string name = t.substr(at, end - at);
        uint32_t bit = 0;
        for (const Button& b : kButtons)
            for (const char* n : b.names) if (n && name == n) bit = b.bit;
        if (!bit || (all & bit) || many == 2) return ~0u;
        all |= bit, at = end + 1;
    }
    return all;
}

State read(uint32_t of) {
    State s;
    if (PAD::IS_USING_KEYBOARD_AND_MOUSE(0)) return s;
    for (const Button& b : kButtons) if ((of & b.bit) && down(b.reads)) s.down |= b.bit;
    if (s.down) for (const Button& b : kButtons) if ((b.bit & kDpad & ~of) && down(b.reads)) s.down |= b.bit;
    s.rx = axis(kRightX), s.ry = -axis(kRightY);
    return s;
}

void quiet(uint32_t what) {
    if (!(what & ~kShoulderBits)) return off(kShoulders, TRUE);
    off(kWeapons, TRUE);
    for (size_t i = 2; i < std::size(kRest); i++) PAD::DISABLE_CONTROL_ACTION(0, kRest[i], FALSE);  // he can still walk
}

void quietAll() {
    off(kShoulders, TRUE);
    off(kWeapons, TRUE);
    off(kRest, FALSE);
}

void rumble(int ms, int strength) {
    if (!PAD::IS_USING_KEYBOARD_AND_MOUSE(0)) PAD::SET_CONTROL_SHAKE(0, ms, strength);
}

}  // namespace pad

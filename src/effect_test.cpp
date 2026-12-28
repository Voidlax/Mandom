// The effect's settings file: what a player writes in it, and what is wrong in it.
#include "main.h"

#include "effect.h"

#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main() {
    using effect::Kind;
    effect::Settings s = effect::parse("");
    CHECK(s.kind == Kind::Sandevistan && s.mandom && s.tap && s.seconds == 6 && s.wait == 6 && s.copies == 0 && s.world == 0xD9483F && s.pad == 0x0300 && s.key == VK_NEXT && s.item);
    {   // the file it writes changes nothing, and every line of it means something
        const effect::Settings f = effect::parse(effect::fresh());
        CHECK(f.wrong.empty() && f.kind == s.kind && f.mandom && f.tap && f.seconds == s.seconds && f.freeze == s.freeze && f.speed == s.speed && f.wait == s.wait && f.sound == s.sound);
        CHECK(f.words && f.dial && f.rumble && f.voice && f.stand && f.gesture && f.memory && f.shot && f.item && f.captions == 0 && f.pad == s.pad && f.key == s.key && f.press == s.press && f.worldStrength == s.worldStrength);
    }
    s = effect::parse("pad = Square\nkey = k\npress = 1");
    CHECK(s.pad == 0x4000 && s.key == 'K' && s.press == 1);
    s = effect::parse("pad = l3+R3 # both sticks\nkey = F7\n");
    CHECK(s.pad == 0x00C0 && s.key == VK_F7);
    s = effect::parse("pad = LT + a\nkey = Page Up\n");
    CHECK(s.pad == 0x11000 && s.key == VK_PRIOR);
    s = effect::parse("pad = none\nkey = none");
    CHECK(s.pad == 0 && s.key == 0 && s.wrong.empty());
    s = effect::parse("pad = L1 + banana\nkey = F25");
    CHECK(s.pad == 0x0300 && s.key == VK_NEXT && s.wrong.find("banana") != std::string::npos && s.wrong.find("F25") != std::string::npos);
    CHECK(effect::parse("pad = L1 + LB").pad == 0x0300 && !effect::parse("pad = L1 + R1 + L2").wrong.empty() && !effect::parse("pad =").wrong.empty());
    s = effect::parse("effect = none # nothing\r\ncopies=12\nbackground_strength = 40\nbackground = FF00AA\n");
    CHECK(s.kind == Kind::None && s.copies == 12 && s.world == 0xFF00AA && s.worldStrength > 0.39f && s.worldStrength < 0.41f);
    s = effect::parse("style = edgerunners\ncopies = 900\nbackground = green\n#copy_end = 000000\nduration = x\nspacing = nan\n");
    CHECK(!s.mandom && !s.tap && s.copies == effect::kMostCopies && s.world == 0x00FF60 && s.to == 0x40FF80 && s.life > 1.5f && s.spacing > 0.4f);
    CHECK(effect::parse("effect = basic").kind == Kind::Basic && effect::parse("style = rgb").rainbow);
    s = effect::parse("effect = basic\nstyle = red\nbackground_strength = 50\ncopies = 4\nspacing = 0.8\nduration = 2.5\ncopy_start = 112233\ncopy_middle = 445566\ncopy_end = 778899\n");
    CHECK(s.kind == Kind::Basic && s.world == 0xFF2020 && s.worldStrength > 0.49f && s.worldStrength < 0.51f && s.copies == 4 && s.spacing > 0.79f && s.life > 2.49f && s.from == 0x112233 && s.middle == 0x445566 && s.to == 0x778899);
    s = effect::parse("mode = hold\nseconds = 40\nfreeze = -1\nspeed = 2 # fast\nsound = 20\nwords = off\nvoice = off\nstand = off\ngesture = off\nmemory = off\nshot = off\nwatch = off\nrumble = off\ncopies = 3\n");
    CHECK(s.mandom && !s.tap && s.seconds == 15 && s.freeze == 0 && s.speed == 2 && s.sound > 0.19f && s.sound < 0.21f && !s.words && !s.dial && !s.rumble && !s.voice && !s.stand && !s.gesture && !s.memory && !s.shot && s.copies == 3);
    s = effect::parse("style = edgerunners\nmode = tap\nseconds = nan\n");
    CHECK(!s.mandom && s.tap && s.seconds == 6);
    puts("effect: ok");
    return 0;
}

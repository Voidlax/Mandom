// Ringo's watch: a piece of clothing of its own in Jason's wardrobe, under Watches, his from the start. With it on the
// right wrist the power is there, without it nothing happens. No file of the game and no save is changed for it: the item
// is made anew each time the game starts, and whether it was on is kept beside the plugin (Mandom-watch.txt).
#pragma once
#include "main.h"

#include <cstdint>

namespace watch {

constexpr uint32_t kItem = 0xC1A5B1F5u;      // joaat of mandom_ringos_watch, the item and what is worn alike
constexpr uint32_t kCategory = 0x7FE84E9Eu;  // every wristwatch
constexpr uint32_t kSlot = 0x01ADD2EEu;

void install(HMODULE module);
void tick(Ped player, double t);  // every frame nothing goes back in: a step of the making, then whether it is worn
bool worn();
int change();                     // 1 the player put it on, -1 took it off, since the last call
const char* trouble();            // why there is no watch, null when all is well
bool menu(Ped player, double t);  // the wardrobe is open: the player is hidden and a double stands there. Every frame
void hand(Ped player, double clock, bool sweeps);  // the hand on the wrist at CLOCK: it ticks, or sweeps while time goes back

}  // namespace watch

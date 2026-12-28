// Bones: what a ped or a vehicle looks like now, and holding it in a recorded pose whatever its animation says.
#pragma once
#include "timeline.h"

#include <string>

namespace poses {

bool taken();  // another mod has hooked the poses already
bool install(HMODULE module);  // false: not this game build, or something else hooked it
std::shared_ptr<const Pose> read(const Entity& e);  // null: no skeleton. Script thread.
// From the next frame on E shows POSE, WEIGHT 1 fully and 0 not at all. Script thread.
void hold(const Entity& e, std::shared_ptr<const Pose> pose, float weight);
// Writes POSE directly into E's skeleton buffer right now (used for frozen vehicles whose skeletons bypass kPass).
void applyDirect(const Entity& e, const std::shared_ptr<const Pose>& pose);
// POSE with the left hand gone to the watch on the right wrist, HOW 1 all the way and 0 not at all. The same one back when
// E does not stand upright, or its arms are not where they are known to be.
// Where the wristwatch is in POSE, on the right arm, from the middle of the ped. False when that arm is not in it.
bool watchAt(const Pose& pose, Vector3* at);
// The game's number for a bone's name, capitals only, as GET_PED_BONE_INDEX takes it.
constexpr int tagOf(const char* name) {
    uint32_t h = 0;
    for (; *name; name++) {
        h = (h << 4) + static_cast<uint8_t>(*name);
        const uint32_t top = h & 0xF0000000u;
        h = (h ^ (top >> 24)) & ~top;
    }
    return static_cast<int>(h % 0xFE8F + 0x170);
}
// Which bones the arms are on the player as dressed now, for watchAt and wind.
constexpr int kArmTags[8] = {tagOf("SKEL_PELVIS"), tagOf("SKEL_SPINE5"), tagOf("SKEL_L_UPPERARM"), tagOf("SKEL_L_FOREARM"), tagOf("SKEL_L_HAND"),
                             tagOf("SKEL_R_UPPERARM"), tagOf("SKEL_R_FOREARM"), tagOf("SKEL_R_HAND")};
void armsAre(const int (&bones)[8]);
// Where the bones IDS are in POSE, from the middle of the ped. False when one of them is not in it.
bool bonesAt(const Pose& pose, const uint16_t* ids, int count, Vector3* at);
std::shared_ptr<const Pose> wind(const Entity& e, const std::shared_ptr<const Pose>& pose, float how);
// The hand of the watch E wears, TURN radians round from the top of the dial that sits on the bone CASEBONE. HANDBONE -1: none.
void hand(const Entity& e, int caseBone, int handBone, float turn);
// The arms of who has that hand trade what they do. ARMS, the left one and the right one: upper arm, forearm, hand, first finger
// and last. Null: as they are.
void swap(const int (*arms)[5]);
void show();     // what was held since the last show() takes effect, the rest lets go
// The game's time runs at SPEED while bodies are moved at full speed: cloth gets the full time, or it would trail behind them.
void clothTime(float speed);
struct Stats { int passes, applied, remapped, otherLayout, wheeled, followed, framed, copied; };
// Script thread, before hold(): how far what E shows is from what it was held in, over the frames since the last drift().
void watch(const Entity& e);
std::string drift();
Stats stats();   // since the last call: skeletons posed, held (incl. LOD-remapped), remapped across LOD, unmatched, wheels held, rows that followed the body, frames and copies of them written for clothes

}  // namespace poses

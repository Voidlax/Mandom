// What a rewind looks like: "sandevistan" (a trail of coloured copies of the player in a tinted world), "basic" (the
// blue tape look) or "none". The style "mandom" is the sandevistan's with the watch: a crimson world, people in ink, the dial.
// Read from Mandom.ini beside the plugin, again when it is saved. Nothing here touches the rewind itself.
#pragma once
#include "mandom.h"
#include "timeline.h"

#include <string>

namespace effect {

enum class Kind { None, Basic, Sandevistan };
struct Settings {
    Kind kind = Kind::Sandevistan;
    uint32_t world = 0x00FF60, from = 0x2090FF, middle = 0x20E0E0, to = 0x40FF80;  // RRGGBB; the copies' from the nearest to the farthest
    float worldStrength = 0.75f, spacing = 0.45f, life = 1.6f;  // 0 to 1, metres, seconds
    int copies = 8;
    bool rainbow = false;
    // Of the rewind itself, and of the watch.
    bool mandom = false, tap = false;  // tap: one press goes back SECONDS and stops there, else as long as it is held
    float seconds = 6, freeze = 0.6f, speed = 1.5f;
    float sound = 0.7f;
    bool words = true, dial = true, rumble = true, voice = true, stand = true, gesture = true;
    bool memory = true, shot = true, item = true;  // people and police remember what was undone; a bullet on the watch turns it; only with Ringo's watch on
    int captions = 0;  // 0 english, 1 japanese, 2 none
    float wait = 6;  // seconds between two turns
    uint32_t pad = 0x0300;  // buttons, see pad.h. 0: none
    float press = 0.4f;     // seconds they are held for
    unsigned long key = 0x22;  // VK_NEXT
    std::string wrong;  // what in the file made no sense
};
constexpr int kMostCopies = 16;
constexpr float kNear = 0.05f;  // the game's near plane: its depth is this over the metres ahead (measured in game)
Settings parse(const std::string& text);
const char* fresh();  // the file as it is first written

void install(HMODULE module);
void uninstall();
void makeCopies();  // a script of its own: makes the copies, never returns
void reload();  // the settings file, when it was saved since
void begin();  // a rewind starts
void end();    // and ends: the trail fades by itself
Kind kind();
const Settings& settings();
void wearing(bool on);  // the real watch is on his wrist: none is drawn there
void watch(const mandom::Look& look);  // before frame()
bool drawn();  // it has been on the screen in the last moments
bool owns(const Entity& e);  // one of the copies: never recorded
// The rewind shows the world through a camera of its own, set to this in this frame: the game may still tell of another one.
void seeFrom(const Vector3& pos, const Vector3& rot, float fov);
// Every frame, before poses::show(). THEN and CAR: the player and what they sat in as shown by the rewind, null when none.
void frame(Ped player, const State* then, const State* car, double dt);

}  // namespace effect

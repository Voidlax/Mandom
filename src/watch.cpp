// The item comes from VISE's wardrobe natives (docs/native-wardrobe-store.md there, natives by Clairikus). The way to the
// game's catalogue of clothes, and how it is laid out, come from Modmee (GPL-3.0, local_garment.inc).
#include "watch.h"
#include "clothes.h"
#include "natives.h"
#include "poses.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <string>
#include <utility>

namespace watch {
namespace {

constexpr uint32_t kBuild = 1794606036, kJason = 0x072B3FF4u;
constexpr char kName[] = "Ringo's Watch";
constexpr uint32_t kLike = 0x3CA00518u;  // the watch it is listed next to and copied from
constexpr uint32_t kMold = 0x33C771B3u;  // what all of the men's watches are made after
constexpr uint32_t kPalette = 0xFCEF23E3u;  // painted, not dyed
constexpr uint64_t kModel = 0xA208F62F94F1C6D8ull;  // watchsports_mr1_003_regular_ws00_full, that no one wears: ours is in its place
constexpr uint64_t kLooks[3] = {0xA59B9C63A63CD54Cull, 0xDBDDF636A9BA6776ull, 0xF712D0AD84DE392Aull};  // picture, normals, material

constexpr size_t kManager = 0x0AB566B0, kCatalogue = 0x0AB566C0, kLock = 0x098D4618;
constexpr size_t kTakeLock = 0x4B40, kGiveLock = 0x04D9DAB0, kInsert = 0x03E4A090;
constexpr size_t kRecord = 0x58, kState = 0xB8, kGroup = 0xD0;
constexpr size_t kTags = 0xA8, kTagCount = 0xB0, kTag = 0x18;  // of a way to wear it
constexpr uint32_t kInstead = 0xD4A5BD74u;                     // the tag that says what it takes the place of
constexpr uint32_t kWatches[2] = {0x566E5867u, 0x40AD47BCu};   // those on the left, those on the right

constexpr uint32_t joaat(const char* s) {
    uint32_t h = 0;
    for (; *s; s++) h += static_cast<uint8_t>(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s), h += h << 10, h ^= h >> 6;
    h += h << 3, h ^= h >> 11;
    return h + (h << 15);
}
static_assert(joaat("mandom_ringos_watch") == kItem);
constexpr uint32_t kMade = joaat("mandom_right_wrist");  // the same mold, but it puts them on the right
constexpr uint32_t kCase = joaat("Watch_Case"), kHand = joaat("Watch_Buckle");  // no buckle on ours: its bone turns the hand

constexpr double kAgain = 0.5, kLookAgain = 5.0, kSettled = 2.0, kPatience = 8.0, kSure = 0.5;
constexpr int kMostTries = 180;

uintptr_t g_game = 0;
std::wstring g_file;
const char* g_trouble = nullptr;
bool g_worn = false;
int g_change = 0;

enum Step { Kit, Item, Name, Own, List, Grant, Wear, Done };
constexpr const char* kSteps[] = {"clothes", "item", "name", "own look", "menu", "wardrobe"};

template <class T> T get(uintptr_t at) { return *reinterpret_cast<T*>(at); }

uintptr_t find(uint32_t kit) {
    const uintptr_t all = get<uintptr_t>(g_game + kCatalogue);
    if (!all || get<uint8_t>(all + 0x28) != 1) return 0;
    const uint32_t count = get<uint32_t>(all + 0x0C), groups = get<uint32_t>(all + 0x18);
    const uintptr_t records = get<uintptr_t>(all + 0x10), first = get<uintptr_t>(all + 0x20);
    for (uint32_t i = 0; i < groups; i++) {
        const uintptr_t group = first + size_t(((kit >> 7) + i) & (groups - 1)) * kGroup;
        bool room = false;
        for (int k = 0; k < 16; k++) {
            const uint8_t mark = get<uint8_t>(group + k);
            const uintptr_t slot = group + 16 + k * 12;
            if (mark >= 0x80) room = true;
            else if (mark == (kit & 0x7F) && get<uint32_t>(slot) == kit && get<uint32_t>(slot + 4) < count) return records + size_t(get<uint32_t>(slot + 4)) * kRecord;
        }
        if (room) return 0;
    }
    return 0;
}

void insert(const void* record) { reinterpret_cast<void (*)(uint8_t, const void*)>(g_game + kInsert)(0, record); }

template <class T> void set(uint8_t* at, T v) { memcpy(at, &v, sizeof(v)); }

// A copy of what was made after `up`, that is made after `up` too, with one way to wear it: the one on the right wrist. It goes
// by the name the left one has, "base": the wardrobe shows nothing at all without that one, and offers any other as a second.
// (With both of them the game puts it on the left as soon as it likes.)
bool copy(uint32_t name, uintptr_t from, uint32_t up, bool ours) {
    if (find(name)) return true;
    const uintptr_t states = get<uintptr_t>(find(kMold) + 0x10);
    alignas(16) uint8_t record[kRecord], state[kState];
    memcpy(record, reinterpret_cast<void*>(from), kRecord);
    memcpy(state, reinterpret_cast<void*>(states + kState), kState);
    set(state, get<uint32_t>(states));
    // Left and right go together for the game: a watch on each. This one is for either.
    alignas(16) uint8_t tags[16 * kTag];
    uint16_t many;
    memcpy(&many, state + kTagCount, 2);
    const uintptr_t old = get<uintptr_t>(reinterpret_cast<uintptr_t>(state) + kTags);
    if (old && many && many <= 16) {
        memcpy(tags, reinterpret_cast<void*>(old), many * kTag);
        for (int i = 0; i < many; i++) {
            uint8_t* tag = tags + i * kTag;
            if (get<uint32_t>(reinterpret_cast<uintptr_t>(tag)) == kInstead) set(tag + 8, 2u), set(tag + 0x0C, 2u), set(tag + 0x10, &kWatches[0]);
        }
        set(state + kTags, &tags[0]);
    }
    if (ours) {
        set(state + 8, kModel);
        memcpy(state + 0x10, kLooks, sizeof(kLooks));
        set(record + 0x1C, kPalette), memset(record + 0x20, 0, 3);
        uint16_t maps;
        memcpy(&maps, state + 0x38, 2);
        set(state + 0x38, std::min<uint16_t>(maps, 2));
    }
    set(record, name), set(record + 4, up), set(record + 8, 1u), set(record + 0x0C, 1u);
    set(record + 0x10, reinterpret_cast<uintptr_t>(state));
    insert(record);
    // It holds on to those it was made after.
    for (int i = 0; i < 4 && up; i++) {
        const uintptr_t at = find(up);
        if (!at) break;
        insert(reinterpret_cast<void*>(at));
        const uintptr_t now = find(up);
        up = now ? get<uint32_t>(now + 4) : 0;
    }
    return find(name) != 0;
}

// 1 it is in, 0 not yet, -1 it can't be.
int addKit() {
    __try {
        if (find(kItem)) return 1;
        const uintptr_t like = find(kLike), mold = find(kMold);
        if (!like || !mold) return 0;
        if (get<uint32_t>(mold + 8) < 2) return -1;
        if (!copy(kMade, mold, get<uint32_t>(mold + 4), false)) return -1;
        return copy(kItem, find(kLike), kMade, true) ? 1 : -1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

int kit() {
    if (!g_game) return -1;
    const auto lock = reinterpret_cast<void*>(g_game + kLock);
    reinterpret_cast<void (*)(void*)>(g_game + kTakeLock)(lock);
    const int in = addKit();
    reinterpret_cast<void (*)(void*)>(g_game + kGiveLock)(lock);
    return in;
}

int itemAdd() { return vh::invoke<int>(0x5649534549494144ull, uint64_t(kItem), uint64_t(kLike)); }
int itemName() { return vh::invoke<int>(0x56495345494E414Dull, uint64_t(kItem), kName); }
int itemOwnKit() { return vh::invoke<int>(0x56495345494B4954ull, uint64_t(kItem)); }
int itemList() { return vh::invoke<int>(0x564953455341444Cull, uint64_t(kItem), uint64_t(kLike)); }
int itemGrant() { return vh::invoke<int>(0x5649534557475254ull, uint64_t(kItem), uint64_t(kSlot), uint64_t(1)); }
bool itemThere() { return vh::invoke<int>(0x5649534557524448ull, uint64_t(0), uint64_t(kItem)) != 0; }

int kept() {  // -1: never written
    std::ifstream in(g_file);
    int v = -1;
    return in >> v ? v : -1;
}
void keep(bool on) {
    if (kept() != (on ? 1 : 0)) std::ofstream(g_file) << (on ? 1 : 0) << "\n";
}

bool jason(Ped player) { return static_cast<uint32_t>(PERSCHAR::VI_GET_PERSCHAR_CHARACTER_HASH(PERSCHAR::_GET_PERSCHAR_INDEX_FROM_PED_INDEX(player))) == kJason; }

struct {
    int step = Kit, tries = 0, dressed = 0;
    double next = 0, since = 0, look = 0, still = 0, asked = 0;
    bool was = false;
    std::vector<clothes::Piece> pieces;
} g;

// The wardrobe dresses a double of him and films that. Its camera for watches only knows the left wrist.
struct {
    double hidden = -1, look = 0;
    Ped ped{};
} g_double;
constexpr double kHidden = 0.15, kLookForHim = 0.1;
constexpr float kNear = 3.0f, kClose = 0.85f;  // metres: him, and the camera
constexpr int kArms[2][5] = {
    {poses::tagOf("SKEL_L_UPPERARM"), poses::tagOf("SKEL_L_FOREARM"), poses::tagOf("SKEL_L_HAND"), poses::tagOf("SKEL_L_FINGER10"), poses::tagOf("SKEL_L_FINGER40")},
    {poses::tagOf("SKEL_R_UPPERARM"), poses::tagOf("SKEL_R_FOREARM"), poses::tagOf("SKEL_R_HAND"), poses::tagOf("SKEL_R_FINGER10"), poses::tagOf("SKEL_R_FINGER40")}};

float apart(const Vector3& a, const Vector3& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }

uint32_t watchOf(Ped ped) {  // 0: none
    uint32_t other = 0;
    for (const clothes::Piece& p : clothes::pieces(ped)) {
        if (p.item == kItem) return kItem;
        if (p.category == kCategory) other = p.item;
    }
    return other;
}

Ped findDouble(Ped player) {
    static Ped all[512];
    const Vector3 here = ENTITY::GET_ENTITY_COORDS(player, TRUE);
    const int count = std::min(worldGetAll(VH_WORLD_PEDS, all, 512), 512);
    for (int i = 0; i < count; i++)
        if (all[i] != player && apart(ENTITY::GET_ENTITY_COORDS(all[i], TRUE), here) < kNear && watchOf(all[i]) == kItem) return all[i];
    return Ped{};
}

void onTo(int step, double t) { g.step = step, g.tries = 0, g.next = t; }

// Puts it on as it was before the game was closed. True once that is over.
bool dress(Ped player, double t, const std::vector<clothes::Piece>& now) {
    const bool on = std::any_of(now.begin(), now.end(), [](const clothes::Piece& p) { return p.item == kItem; });
    if (g.asked > 0) {
        if (!on && t - g.asked < kPatience) return false;
        g.asked = 0, g.pieces = {};
        if (on || g.dressed >= 3) logLine(on ? "Mandom: the watch is on again, as it was" : "Mandom: the watch would not go on again");
        return on;
    }
    if (on || kept() != 1 || g.dressed >= 3) return true;
    if (now != g.pieces) g.pieces = now, g.still = t;
    if (now.empty() || t - g.still < kSettled) return false;
    const clothes::Owned* ours = nullptr;
    const std::vector<clothes::Owned> all = clothes::wardrobe(player);
    for (const clothes::Owned& o : all) {
        if (o.item == kItem) ours = &o;
        else if (o.worn && o.slot == kSlot) return true;  // another save, with another watch on
    }
    g.dressed++, g.still = t;
    if (ours && clothes::wear(player, *ours)) g.asked = t;
    return false;
}

}  // namespace

void install(HMODULE module) {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(module, path, MAX_PATH);
    g_file = path;
    g_file = g_file.substr(0, g_file.find_last_of(L"\\/") + 1) + L"Mandom-watch.txt";
    size_t size = 0;
    if (getGameVersion() != kBuild) return;
    const uintptr_t game = reinterpret_cast<uintptr_t>(getGameImage(&size));
    if (!game || size < kCatalogue + 8) return;
    const struct { size_t at; const char* bytes; size_t n; } first[] = {
        {kTakeLock, "\x41\x57\x41\x56\x56\x57\x55\x53\x48\x83\xEC\x28\x8B\x69\x1C\x48", 16},
        {kGiveLock, "\x48\x8B\x01\xFF\x49\x10\x75\x2A", 8},
        {kInsert, "\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x83\xEC\x68", 16}};
    for (const auto& f : first) if (memcmp(reinterpret_cast<void*>(game + f.at), f.bytes, f.n) != 0) return;
    g_game = game;
}

void tick(Ped player, double t) {
    if (g_trouble) return;
    if (g.step < Wear) {
        if (t < g.next) return;
        g.next = t + kAgain;
        const bool his = jason(player);
        if (g.step == Grant && !his) return;  // the wardrobe is the one of who is played
        int got = 0;
        switch (g.step) {
            case Kit: got = kit(); break;
            case Item: got = itemAdd() == 1; break;
            case Name: got = itemName() > 0; break;
            case Own: got = itemOwnKit() == 1; break;
            case List: got = itemList() > 0; break;
            case Grant: got = itemThere() || itemGrant() >= 0; break;
        }
        if (got > 0) {
            if (g.step == Grant) logLine("Mandom: Ringo's Watch is in the wardrobe"), g.dressed = 0, g.asked = 0, g.still = t;
            onTo(g.step + 1, t);
        } else if (got < 0 || ++g.tries >= kMostTries) {
            g_trouble = g_game ? "Mandom: Ringo's Watch could not be made. It needs VISE 1.1.0" : "Mandom: made for another version of the game, it stays off";
            logLine((std::string(g_trouble) + " (" + kSteps[g.step] + ")").c_str());
        }
        return;
    }
    if (!jason(player)) {
        g_worn = g.was = false;
        g.asked = 0;
        return;
    }
    const std::vector<clothes::Piece> now = clothes::pieces(player);
    if (g.step == Wear) {
        if (!dress(player, t, now)) return;
        onTo(Done, t);
        g.look = t + kLookAgain;
        const std::vector<clothes::Piece> after = clothes::pieces(player);
        g_worn = g.was = std::any_of(after.begin(), after.end(), [](const clothes::Piece& p) { return p.item == kItem; });
        keep(g_worn);
        return;
    }
    if (t >= g.look) {
        g.look = t + kLookAgain;
        if (kit() <= 0) return onTo(Kit, t);
        if (!itemThere()) return onTo(Grant, t);  // another save was loaded
    }
    if (now.empty()) return;
    const bool on = std::any_of(now.begin(), now.end(), [](const clothes::Piece& p) { return p.item == kItem; });
    if (on == g_worn) { g.since = t; return; }
    if (t - g.since < kSure) return;  // it is gone for a moment whenever the game dresses him
    g_worn = on, g_change = on ? 1 : -1;
    keep(on);
}

bool worn() { return g_worn; }
int change() { return std::exchange(g_change, 0); }
const char* trouble() { return g_trouble; }

bool menu(Ped player, double t) {
    if (ENTITY::IS_ENTITY_VISIBLE(player) || !ENTITY::_IS_ENTITY_FROZEN(player)) {
        g_double.hidden = -1, g_double.ped = Ped{};
        return false;
    }
    if (g_double.hidden < 0) g_double.hidden = t, g_double.look = t + kHidden;
    if (g_double.ped.valid()) {
        // With none on it is still him: he is being dressed, or it was just taken off.
        const uint32_t on = ENTITY::DOES_ENTITY_EXIST(g_double.ped) ? watchOf(g_double.ped) : 1;
        if (on && on != kItem) g_double.ped = Ped{};
    }
    if (!g_double.ped.valid() && t >= g_double.look) g_double.look = t + kLookForHim, g_double.ped = findDouble(player);
    return t - g_double.hidden >= kHidden;
}

void hand(Ped player, double clock, bool sweeps) {
    const bool shown = g_double.ped.valid() && ENTITY::DOES_ENTITY_EXIST(g_double.ped);
    const Ped who = shown ? g_double.ped : player;
    if (shown) {
        int bones[2][5];
        for (int i = 0; i < 10; i++) bones[i / 5][i % 5] = PED::GET_PED_BONE_INDEX(who, kArms[i / 5][i % 5]);
        const bool close = apart(CAM::GET_FINAL_RENDERED_CAM_COORD(), ENTITY::GET_ENTITY_COORDS(who, TRUE)) < kClose;
        poses::swap(close ? bones : nullptr);
    } else {
        poses::swap(nullptr);
    }
    if (!g_worn && !shown) return poses::hand(player, -1, -1, 0);
    const double second = std::floor(clock), into = std::min((clock - second) / 0.09, 1.0);
    const double at = sweeps ? clock : second - 1 + into * into * (3 - 2 * into);
    const int on = ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(who, static_cast<int>(kCase)), turns = ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME(who, static_cast<int>(kHand));
    poses::hand(who, on, turns, static_cast<float>(std::fmod(at, 60.0) * 6.283185307 / 60));
}

}  // namespace watch

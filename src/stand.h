// Mandom itself, on the player's right shoulder with its tubes in him, the watch on his wrist, and what is drawn over
// the picture as on the pages: the figures of the dial, the sounds, what Ringo says. The first half only works out where
// everything goes and knows nothing of the game; the second draws it, on the thread that presents.
#pragma once
#include "mandom.h"

#include <windows.h>
#include <d3d12.h>

namespace stand {

struct Capsule { float a[3], ra, b[3], rb; };  // metres from the eye, right, up and ahead; ra 0: none
// The player's: 0 hips to chest, 1 chest to neck, 4 across the shoulders, 5 6 7 one arm down to the hand, 8 9 10 the other, 11 and 13 the thighs.
struct Rig {
    const Capsule* caps = nullptr;
    float ahead[3] = {0, 0, 1}, up[3] = {0, 1, 0}, right[3] = {1, 0, 0};  // the way the player looks, as the eye sees it
    float focal = 1;
    bool stand = true, wrist = true;
};
struct Dial { float x = 0, y = 0.5f, radius = 0, solid = 0, tilt = 0; };  // from the middle of the top edge, heights of the screen
struct Moves { double sway = 0, pulse = 0, clock = 0; };  // goes on from frame to frame

constexpr int kTubes = 12, kMostSprites = 24;
struct Tube { float at[4][4], bow[4]; };  // four points of its curve; [0][3] thick, [1][3] sway, [2][3] its own time, [3][3] hanging
struct Sprite { float at[4], from[4], look[4]; };  // middle and size in heights of the screen, place in the atlas, seen and turned and how white
struct Told {
    float eye[4];     // focal, width over height, near plane, height in pixels
    float crop[4];    // the part of the screen that is drawn, 0 to 1
    float look[4];    // how solid, going back, the last tick, the clock
    float size[4];    // of the drawing in pixels, the pulse, how fast
    float body[4][4], watch[4][4];  // right, ahead, up, place; body[3][3] and watch[3][3]: how big, 0 none
    float light[4];
    Tube tubes[kTubes];
    Sprite sprites[kMostSprites];
    int count, any, spare[2];
};

void place(const Rig& rig, const mandom::Look& look, double dt, Moves& moves, Told& told);
void letters(const mandom::Look& look, const Dial& dial, bool words, Told& told);

bool make(ID3D12Device* device, DXGI_FORMAT format);  // takes a moment: not on a thread that is waited for
void draw(ID3D12GraphicsCommandList* list, D3D12_CPU_DESCRIPTOR_HANDLE target, ID3D12Resource* depth, int width, int height, float nearest, const Told& told, int slot);
void drop();
constexpr int kSlots = 8;  // as many pictures as can be on their way

}  // namespace stand

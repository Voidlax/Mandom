// The way to the game's picture where the loader has none (VISE's presentRegister and hookInstall say no to it).
#pragma once
#include <windows.h>

struct IDXGISwapChain;

namespace wayin {

// Looks at one Present of the game's: SEEN gets its swap chain, on the thread that presents. False: not of interest, look at the next.
using Seen = bool (*)(IDXGISwapChain* chain);
bool find();  // where Present is. Takes some 100 ms, needs d3d12.dll loaded; not on the script thread
bool peek(Seen seen);  // the next Present. Any thread, once found
void stop();  // no more looks

bool hook(void* target, void* detour, void** original);  // off until enable()
bool enable();  // all of them in one go
void unhook();  // all of them

}  // namespace wayin

#include "wayin.h"

#include "../third/minhook/include/MinHook.h"

#include <d3d12.h>
#include <dxgi1_4.h>

#include <atomic>
#include <mutex>

namespace wayin {
namespace {

using PresentFn = HRESULT (STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
using Present1Fn = HRESULT (STDMETHODCALLTYPE*)(IDXGISwapChain1*, UINT, UINT, const DXGI_PRESENT_PARAMETERS*);
constexpr int kPresent = 8, kPresent1 = 22;  // places in the swap chain's table of functions, one table for all of them

std::mutex g_lock;  // the table, g_targets
void** g_table = nullptr;
std::atomic<void*> g_present{nullptr}, g_present1{nullptr};  // what was there before ours
std::atomic<Seen> g_seen{nullptr};
void* g_targets[8];
int g_hooks = 0;
bool g_ready = false;

bool put(void** slot, void* was, void* now) {
    DWORD old;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old)) return false;
    const bool ok = InterlockedCompareExchangePointer(slot, now, was) == was;
    VirtualProtect(slot, sizeof(void*), old, &old);
    return ok;
}

HRESULT STDMETHODCALLTYPE onPresent(IDXGISwapChain* chain, UINT sync, UINT flags);
HRESULT STDMETHODCALLTYPE onPresent1(IDXGISwapChain1* chain, UINT sync, UINT flags, const DXGI_PRESENT_PARAMETERS* params);

// Only ours are taken out: somebody who came after us keeps their place, and calls us, and we pass it on.
void restore() {
    std::lock_guard<std::mutex> lock(g_lock);
    if (!g_table) return;
    put(g_table + kPresent, reinterpret_cast<void*>(&onPresent), g_present);
    put(g_table + kPresent1, reinterpret_cast<void*>(&onPresent1), g_present1);
}

void look(IDXGISwapChain* chain) {
    const Seen seen = g_seen.exchange(nullptr);
    if (!seen) return;
    if (seen(chain)) restore();
    else g_seen = seen;
}

HRESULT STDMETHODCALLTYPE onPresent(IDXGISwapChain* chain, UINT sync, UINT flags) {
    if (!(flags & DXGI_PRESENT_TEST)) look(chain);
    return reinterpret_cast<PresentFn>(g_present.load())(chain, sync, flags);
}
HRESULT STDMETHODCALLTYPE onPresent1(IDXGISwapChain1* chain, UINT sync, UINT flags, const DXGI_PRESENT_PARAMETERS* params) {
    if (!(flags & DXGI_PRESENT_TEST)) look(chain);
    return reinterpret_cast<Present1Fn>(g_present1.load())(chain, sync, flags, params);
}

template <class T> void drop(T*& p) { if (p) p->Release(); p = nullptr; }

}  // namespace

// A swap chain of our own, on a window nobody sees, has the same table as the game's.
bool find() {
    if (g_table) return true;
    const HMODULE d3d = GetModuleHandleW(L"d3d12.dll"), dxgi = GetModuleHandleW(L"dxgi.dll");
    if (!d3d || !dxgi) return false;
    const auto makeDevice = reinterpret_cast<PFN_D3D12_CREATE_DEVICE>(GetProcAddress(d3d, "D3D12CreateDevice"));
    using FactoryFn = HRESULT (WINAPI*)(UINT, REFIID, void**);
    const auto makeFactory = reinterpret_cast<FactoryFn>(GetProcAddress(dxgi, "CreateDXGIFactory2"));
    if (!makeDevice || !makeFactory) return false;
    const HWND window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, nullptr, nullptr);
    if (!window) return false;
    ID3D12Device* device = nullptr;
    ID3D12CommandQueue* queue = nullptr;
    IDXGIFactory2* factory = nullptr;
    IDXGISwapChain1* chain = nullptr;
    const D3D12_COMMAND_QUEUE_DESC q{D3D12_COMMAND_LIST_TYPE_DIRECT};
    DXGI_SWAP_CHAIN_DESC1 d{};
    d.Width = d.Height = 16;
    d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    d.BufferCount = 2;
    d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    if (SUCCEEDED(makeDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device))) && SUCCEEDED(device->CreateCommandQueue(&q, IID_PPV_ARGS(&queue))) &&
        SUCCEEDED(makeFactory(0, IID_PPV_ARGS(&factory))) && SUCCEEDED(factory->CreateSwapChainForHwnd(queue, window, &d, nullptr, nullptr, &chain))) {
        std::lock_guard<std::mutex> lock(g_lock);
        g_table = *reinterpret_cast<void***>(chain);
    }
    drop(chain), drop(factory), drop(queue), drop(device);
    DestroyWindow(window);
    return g_table != nullptr;
}

bool peek(Seen seen) {
    std::lock_guard<std::mutex> lock(g_lock);
    if (!g_table) return false;
    g_seen = seen;
    const auto take = [](int at, void* ours, std::atomic<void*>& theirs) {
        void* was = g_table[at];
        if (was == ours) return true;
        // Theirs may lead back to ours, if they came between: then the way on from ours stays as it was.
        // was: theirs = was;  -> goes round for ever
        if (!theirs) theirs = was;
        return was == theirs && put(g_table + at, was, ours);
    };
    const bool a = take(kPresent, reinterpret_cast<void*>(&onPresent), g_present);
    const bool b = take(kPresent1, reinterpret_cast<void*>(&onPresent1), g_present1);
    return a || b;
}

void stop() {
    g_seen = nullptr;
    restore();
}

bool hook(void* target, void* detour, void** original) {
    std::lock_guard<std::mutex> lock(g_lock);
    if (g_hooks == 8) return false;
    if (!g_ready) {
        const MH_STATUS s = MH_Initialize();
        if (s != MH_OK && s != MH_ERROR_ALREADY_INITIALIZED) return false;
        g_ready = true;
    }
    if (MH_CreateHook(target, detour, original) != MH_OK) return false;
    g_targets[g_hooks++] = target;
    return true;
}

bool enable() {
    std::lock_guard<std::mutex> lock(g_lock);
    for (int i = 0; i < g_hooks; i++) MH_QueueEnableHook(g_targets[i]);
    return g_hooks && MH_ApplyQueued() == MH_OK;
}

// The way on stays in memory: a thread may still be in one of ours.
void unhook() {
    std::lock_guard<std::mutex> lock(g_lock);
    for (int i = 0; i < g_hooks; i++) MH_QueueDisableHook(g_targets[i]);
    if (g_hooks) MH_ApplyQueued();
    g_hooks = 0;
}

}  // namespace wayin

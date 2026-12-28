// The whole way to the screen, on the real card: a small game draws, copies its picture out as VODKA does and presents,
// under a loader that hooks nothing for us. The dial must be on the picture, and only while something turns.
#include "main.h"

#include "effect.h"
#include "world.h"

#include <d3d12.h>
#include <delayimp.h>
#include <dxgi1_6.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

#ifdef AGILITY  // the game brings its own D3D12Core.dll: put it in D3D12\ next to the test
extern "C" __declspec(dllexport) const UINT D3D12SDKVersion = AGILITY;
extern "C" __declspec(dllexport) const char* D3D12SDKPath = ".\\D3D12\\";
#endif

#define CHECK(x) ((x) ? void() : (printf("FAILED line %d: %s\n", __LINE__, #x), fflush(stdout), _exit(1)))
#define OK(x) CHECK(SUCCEEDED(x))

// ---- The loader ----

static std::string g_log;
static uint64_t g_cells[16];
static void say(const char* line) { g_log += line, g_log += '\n', puts(line); }
static uint64_t nothing() { return 0; }
static uint64_t* cells() { memset(g_cells, 0, sizeof(g_cells)); return g_cells; }
static FARPROC WINAPI load(unsigned what, PDelayLoadInfo info) {
    if (what == dliNotePreLoadLibrary) return reinterpret_cast<FARPROC>(GetModuleHandleW(nullptr));
    if (what != dliNotePreGetProcAddress) return nullptr;
    const std::string name = info->dlp.fImportByName ? info->dlp.szProcName : "";
    if (name == "logLine") return reinterpret_cast<FARPROC>(&say);
    if (name == "nativeCall") return reinterpret_cast<FARPROC>(&cells);
    return reinterpret_cast<FARPROC>(&nothing);
}
extern "C" const PfnDliHook __pfnDliNotifyHook2 = load;

// ---- The game ----

constexpr int kWide = 1280, kHigh = 720;
static ID3D12Device10* g_device;
static ID3D12CommandQueue* g_queue;
static IDXGISwapChain3* g_chain;
static ID3D12Resource *g_picture, *g_depth, *g_back;
static ID3D12DescriptorHeap *g_targets, *g_depths;
static ID3D12CommandAllocator* g_room;
static ID3D12GraphicsCommandList7* g_list;
static ID3D12Fence* g_fence;
static UINT64 g_sent;

static void turn(ID3D12Resource* r, D3D12_BARRIER_LAYOUT from, D3D12_BARRIER_LAYOUT to, D3D12_BARRIER_ACCESS had, D3D12_BARRIER_ACCESS has) {
    D3D12_TEXTURE_BARRIER b{had == D3D12_BARRIER_ACCESS_NO_ACCESS ? D3D12_BARRIER_SYNC_NONE : D3D12_BARRIER_SYNC_ALL, D3D12_BARRIER_SYNC_ALL, had, has, from, to, r, {0xFFFFFFFFu, 0, 0, 0, 0, 0}, D3D12_TEXTURE_BARRIER_FLAG_NONE};
    D3D12_BARRIER_GROUP g{D3D12_BARRIER_TYPE_TEXTURE, 1};
    g.pTextureBarriers = &b;
    g_list->Barrier(1, &g);
}
static void open() { OK(g_room->Reset()); OK(g_list->Reset(g_room, nullptr)); }
static void send() {
    OK(g_list->Close());
    ID3D12CommandList* lists[] = {g_list};
    g_queue->ExecuteCommandLists(1, lists);
    OK(g_queue->Signal(g_fence, ++g_sent));
    for (int i = 0; g_fence->GetCompletedValue() < g_sent; i++) CHECK(i < 5000), Sleep(1);
    OK(g_device->GetDeviceRemovedReason());
}
static void picture() {
    open();
    turn(g_picture, D3D12_BARRIER_LAYOUT_COMMON, D3D12_BARRIER_LAYOUT_RENDER_TARGET, D3D12_BARRIER_ACCESS_COMMON, D3D12_BARRIER_ACCESS_RENDER_TARGET);
    turn(g_depth, D3D12_BARRIER_LAYOUT_GENERIC_READ, D3D12_BARRIER_LAYOUT_DEPTH_STENCIL_WRITE, D3D12_BARRIER_ACCESS_COMMON, D3D12_BARRIER_ACCESS_DEPTH_STENCIL_WRITE);
    const float grey[4] = {0.5f, 0.5f, 0.5f, 1};
    g_list->ClearRenderTargetView(g_targets->GetCPUDescriptorHandleForHeapStart(), grey, 0, nullptr);
    g_list->ClearDepthStencilView(g_depths->GetCPUDescriptorHandleForHeapStart(), D3D12_CLEAR_FLAG_DEPTH | D3D12_CLEAR_FLAG_STENCIL, 0.001f, 0, 0, nullptr);
    turn(g_depth, D3D12_BARRIER_LAYOUT_DEPTH_STENCIL_WRITE, D3D12_BARRIER_LAYOUT_GENERIC_READ, D3D12_BARRIER_ACCESS_DEPTH_STENCIL_WRITE, D3D12_BARRIER_ACCESS_COMMON);
    turn(g_picture, D3D12_BARRIER_LAYOUT_RENDER_TARGET, D3D12_BARRIER_LAYOUT_COMMON, D3D12_BARRIER_ACCESS_RENDER_TARGET, D3D12_BARRIER_ACCESS_COMMON);
    send();
    ID3D12Resource* back = nullptr;
    OK(g_chain->GetBuffer(g_chain->GetCurrentBackBufferIndex(), IID_PPV_ARGS(&back)));
    open();
    const auto state = [&](D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to) {
        D3D12_RESOURCE_BARRIER b{};
        b.Transition = {back, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, from, to};
        g_list->ResourceBarrier(1, &b);
    };
    state(D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_DEST);
    turn(g_picture, D3D12_BARRIER_LAYOUT_COMMON, D3D12_BARRIER_LAYOUT_COPY_SOURCE, D3D12_BARRIER_ACCESS_COMMON, D3D12_BARRIER_ACCESS_COPY_SOURCE);
    g_list->CopyResource(back, g_picture);
    turn(g_picture, D3D12_BARRIER_LAYOUT_COPY_SOURCE, D3D12_BARRIER_LAYOUT_COMMON, D3D12_BARRIER_ACCESS_COPY_SOURCE, D3D12_BARRIER_ACCESS_COMMON);
    state(D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PRESENT);
    send();
    back->Release();
    OK(g_chain->Present(0, 0));
}
// How many of its points are no longer grey. FILE: keep it as a picture too.
static int changed(const char* file = nullptr) {
    open();
    turn(g_picture, D3D12_BARRIER_LAYOUT_COMMON, D3D12_BARRIER_LAYOUT_COPY_SOURCE, D3D12_BARRIER_ACCESS_COMMON, D3D12_BARRIER_ACCESS_COPY_SOURCE);
    D3D12_TEXTURE_COPY_LOCATION to{g_back, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT}, from{g_picture, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
    to.PlacedFootprint.Footprint = {DXGI_FORMAT_R8G8B8A8_UNORM, kWide, kHigh, 1, kWide * 4};
    g_list->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
    turn(g_picture, D3D12_BARRIER_LAYOUT_COPY_SOURCE, D3D12_BARRIER_LAYOUT_COMMON, D3D12_BARRIER_ACCESS_COPY_SOURCE, D3D12_BARRIER_ACCESS_COMMON);
    send();
    uint8_t* p = nullptr;
    OK(g_back->Map(0, nullptr, reinterpret_cast<void**>(&p)));
    int n = 0;
    for (int i = 0; i < kWide * kHigh; i++) n += abs(p[i * 4] - 128) > 3 || abs(p[i * 4 + 1] - 128) > 3 || abs(p[i * 4 + 2] - 128) > 3;
    if (file) {
        std::ofstream out(file, std::ios::binary);
        out << "P6\n" << kWide << ' ' << kHigh << "\n255\n";
        for (int i = 0; i < kWide * kHigh; i++) out.write(reinterpret_cast<char*>(p + i * 4), 3);
    }
    g_back->Unmap(0, nullptr);
    return n;
}

// VISE's overlay sits in the table already, and must be left there.
using PresentFn = HRESULT (STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
static PresentFn g_theirs;
static int g_overlays;
static HRESULT STDMETHODCALLTYPE overlay(IDXGISwapChain* chain, UINT sync, UINT flags) { g_overlays++; return g_theirs(chain, sync, flags); }

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    OK(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&g_device)));
    const D3D12_COMMAND_QUEUE_DESC q{D3D12_COMMAND_LIST_TYPE_DIRECT};
    OK(g_device->CreateCommandQueue(&q, IID_PPV_ARGS(&g_queue)));
    OK(g_device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&g_fence)));
    OK(g_device->CreateCommandAllocator(q.Type, IID_PPV_ARGS(&g_room)));
    OK(g_device->CreateCommandList(0, q.Type, g_room, nullptr, IID_PPV_ARGS(&g_list)));
    OK(g_list->Close());
    const HWND window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, kWide, kHigh, nullptr, nullptr, nullptr, nullptr);
    CHECK(window);
    IDXGIFactory2* factory = nullptr;
    IDXGISwapChain1* chain = nullptr;
    OK(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)));
    DXGI_SWAP_CHAIN_DESC1 d{kWide, kHigh, DXGI_FORMAT_R8G8B8A8_UNORM, FALSE, {1, 0}, DXGI_USAGE_RENDER_TARGET_OUTPUT, 3, DXGI_SCALING_STRETCH, DXGI_SWAP_EFFECT_FLIP_DISCARD};
    OK(factory->CreateSwapChainForHwnd(g_queue, window, &d, nullptr, nullptr, &chain));
    OK(chain->QueryInterface(IID_PPV_ARGS(&g_chain)));

    const D3D12_HEAP_PROPERTIES card{D3D12_HEAP_TYPE_DEFAULT}, down{D3D12_HEAP_TYPE_READBACK};
    D3D12_RESOURCE_DESC1 t{D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0, kWide, kHigh, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, {1, 0}, D3D12_TEXTURE_LAYOUT_UNKNOWN, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET};
    OK(g_device->CreateCommittedResource3(&card, D3D12_HEAP_FLAG_NONE, &t, D3D12_BARRIER_LAYOUT_COMMON, nullptr, nullptr, 0, nullptr, IID_PPV_ARGS(&g_picture)));
    t.Format = DXGI_FORMAT_R32G8X24_TYPELESS, t.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
    OK(g_device->CreateCommittedResource3(&card, D3D12_HEAP_FLAG_NONE, &t, D3D12_BARRIER_LAYOUT_GENERIC_READ, nullptr, nullptr, 0, nullptr, IID_PPV_ARGS(&g_depth)));
    const D3D12_RESOURCE_DESC b{D3D12_RESOURCE_DIMENSION_BUFFER, 0, kWide * kHigh * 4, 1, 1, 1, DXGI_FORMAT_UNKNOWN, {1, 0}, D3D12_TEXTURE_LAYOUT_ROW_MAJOR, D3D12_RESOURCE_FLAG_NONE};
    OK(g_device->CreateCommittedResource(&down, D3D12_HEAP_FLAG_NONE, &b, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&g_back)));
    const D3D12_DESCRIPTOR_HEAP_DESC h{D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 1}, h2{D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 1};
    OK(g_device->CreateDescriptorHeap(&h, IID_PPV_ARGS(&g_targets)));
    OK(g_device->CreateDescriptorHeap(&h2, IID_PPV_ARGS(&g_depths)));
    g_device->CreateRenderTargetView(g_picture, nullptr, g_targets->GetCPUDescriptorHandleForHeapStart());
    const D3D12_DEPTH_STENCIL_VIEW_DESC v{DXGI_FORMAT_D32_FLOAT_S8X24_UINT, D3D12_DSV_DIMENSION_TEXTURE2D};
    g_device->CreateDepthStencilView(g_depth, &v, g_depths->GetCPUDescriptorHandleForHeapStart());

    void** table = *reinterpret_cast<void***>(g_chain);
    DWORD old;
    CHECK(VirtualProtect(table + 8, sizeof(void*), PAGE_READWRITE, &old));
    g_theirs = reinterpret_cast<PresentFn>(table[8]), table[8] = reinterpret_cast<void*>(&overlay);
    void* present1 = table[22];

    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    std::ofstream(std::string(exe).substr(0, std::string(exe).find_last_of('\\') + 1) + "Mandom.ini") << "style = mandom\n";
    picture();
    CHECK(changed() == 0);
    effect::install(GetModuleHandleW(nullptr));
    for (int i = 0; i < 1500 && g_log.find("hooks of its own") == std::string::npos; i++) picture(), Sleep(10);
    CHECK(g_log.find("hooks of its own") != std::string::npos);
    CHECK(table[8] == reinterpret_cast<void*>(&overlay) && table[22] == present1);
    picture();
    CHECK(changed() == 0 && !effect::drawn());

    mandom::Look look;
    look.on = true, look.solid = 1, look.hand = 4, look.from = 6, look.since = 1, look.lines = 0.5f, look.gone = 1, look.back = 1;
    State then{};
    for (int turn = 0; turn < 2; turn++) {  // a second rewind looks at the size again
        effect::begin();
        for (int i = 0; i < 60; i++) {
            effect::watch(look);
            effect::seeFrom({0, -4, 0}, {0, 0, 0}, 50);
            effect::frame(Ped{}, &then, nullptr, 0.03);
            picture();
        }
        const int n = changed(argc > 1 ? argv[1] : nullptr);
        printf("%d points of the picture are ours\n", n);
        CHECK(n > 5000 && effect::drawn());
        CHECK(table[8] == reinterpret_cast<void*>(&overlay) && table[22] == present1);
        effect::end();
        look.on = false;
        for (int i = 0; i < 120; i++) effect::watch(look), effect::frame(Ped{}, nullptr, nullptr, 0.03);
        picture();
        CHECK(changed() == 0);
        look.on = true;
    }
    CHECK(g_overlays > 100);
    effect::uninstall();
    for (int i = 0; i < 5; i++) picture();
    CHECK(changed() == 0 && table[8] == reinterpret_cast<void*>(&overlay));
    puts("frame: ok");
    fflush(stdout);
    _exit(0);  // not the card's own way out
}

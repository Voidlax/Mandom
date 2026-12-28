#include "effect.cpp"
#include <d3d12sdklayers.h>
#include <dxgi1_6.h>
#include <fstream>
#include <map>
#include <sstream>
#include <chrono>
static std::map<int, Vector3> B; struct Cam { std::string n; float v[7]; }; static std::vector<Cam> cams; static Cam cam;
static uint64_t id_, res[16]; static std::vector<uint64_t> args;
extern "C" {
void nativeInit(uint64_t i) { id_ = i; args.clear(); }
void nativePush64(uint64_t v) { args.push_back(v); }
uint64_t* nativeCall() {
    memset(res, 0, sizeof res);
    const auto vec = [&](Vector3 v) { memcpy(res, &v, sizeof v); }; const auto fl = [&](float f) { memcpy(res, &f, 4); };
    switch (id_) {
    case 0x13D4BE90ACAD1FDAull: vec(Vector3{cam.v[0], cam.v[1], cam.v[2]}); break;
    case 0x7A22D9359FD97A42ull: vec(Vector3{cam.v[3], cam.v[4], cam.v[5]}); break;
    case 0xE1AF7095FB508868ull: fl(cam.v[6]); break;
    case 0x5C1AA3DF0CD60C71ull: fl(0.05f); break;
    case 0xCB97E35A7D305AF1ull: vec(B[(int)args.back()]); break;
    default: break; }
    return res; }
BOOL nativeExists(uint64_t) { return 1; }
void logLine(const char* s) { puts(s); }
}
#define CK(x) do { HRESULT h_ = (x); if (FAILED(h_)) { printf("bad %08lx line %d\n", h_, __LINE__); exit(1); } } while (0)
static std::vector<uint8_t> rd(const std::string& f) { std::ifstream i(f, std::ios::binary); return {std::istreambuf_iterator<char>(i), {}}; }
int main(int argc, char** argv) {
    using namespace effect;
    const std::string dir = argv[1], pose = argv[2], only = argv[3]; const int turns = atoi(argv[4]); // then the times
    { std::ifstream f(dir + "/s_" + pose + ".txt"); std::string l; while (std::getline(f, l)) { std::istringstream s(l); std::string k; s >> k; if (k == "b") { int i; Vector3 v{}; s >> i >> v.x >> v.y >> v.z; B[i] = v; } else { Cam c; s >> c.n; for (float& x : c.v) s >> x; if (c.n == only) cam = c; } } }
    const bool debug = getenv("DBG") != nullptr;
    if (debug) { ID3D12Debug* d; if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&d)))) d->EnableDebugLayer(); else puts("no debug layer"); }
    IDXGIFactory6* fac; CK(CreateDXGIFactory2(0, IID_PPV_ARGS(&fac))); IDXGIAdapter* ad; CK(fac->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&ad)));
    ID3D12Device* dev; CK(D3D12CreateDevice(ad, D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&dev)));
    ID3D12InfoQueue* iq = nullptr; if (debug) dev->QueryInterface(IID_PPV_ARGS(&iq));
    ID3D12CommandQueue* q; D3D12_COMMAND_QUEUE_DESC qd{}; CK(dev->CreateCommandQueue(&qd, IID_PPV_ARGS(&q)));
    ID3D12CommandAllocator* al; CK(dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&al)));
    ID3D12GraphicsCommandList* cl; CK(dev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, al, nullptr, IID_PPV_ARGS(&cl)));
    ID3D12Fence* fe; CK(dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fe))); UINT64 fv = 0;
    const auto go = [&] { CK(cl->Close()); ID3D12CommandList* l[] = {cl}; q->ExecuteCommandLists(1, l); q->Signal(fe, ++fv); while (fe->GetCompletedValue() < fv) Sleep(0); CK(al->Reset()); CK(cl->Reset(al, nullptr)); };
    const auto res2 = [&](DXGI_FORMAT f, UINT w, UINT h, D3D12_RESOURCE_FLAGS fl, D3D12_RESOURCE_STATES st) { D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT}; D3D12_RESOURCE_DESC d{D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0, w, h, 1, 1, f, {1, 0}, D3D12_TEXTURE_LAYOUT_UNKNOWN, fl}; ID3D12Resource* r; CK(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, st, nullptr, IID_PPV_ARGS(&r))); return r; };
    const auto buf = [&](D3D12_HEAP_TYPE t, UINT64 n) { D3D12_HEAP_PROPERTIES hp{t}; D3D12_RESOURCE_DESC d{D3D12_RESOURCE_DIMENSION_BUFFER, 0, n, 1, 1, 1, DXGI_FORMAT_UNKNOWN, {1, 0}, D3D12_TEXTURE_LAYOUT_ROW_MAJOR}; ID3D12Resource* r; CK(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, t == D3D12_HEAP_TYPE_UPLOAD ? D3D12_RESOURCE_STATE_GENERIC_READ : D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&r))); return r; };
    const UINT W = 1920, H = 1080, w = 960, h = 540; const DXGI_FORMAT F = DXGI_FORMAT_R8G8B8A8_UNORM;
    ID3D12Resource *clean = res2(F, W, H, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST), *pic = res2(F, W, H, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, D3D12_RESOURCE_STATE_COMMON), *dep = res2(DXGI_FORMAT_R32G8X24_TYPELESS, w, h, D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL, D3D12_RESOURCE_STATE_COPY_DEST);
    ID3D12Resource *up = buf(D3D12_HEAP_TYPE_UPLOAD, 32 << 20), *down = buf(D3D12_HEAP_TYPE_READBACK, W * 4 * H); uint8_t* m; CK(up->Map(0, nullptr, (void**)&m));
    const std::string base = dir + "/s_" + pose + "_" + only; const auto rgba = rd(base + ".rgba"), d32 = rd(base + ".d"), st = rd(base + ".s");
    const auto lay = [&](UINT64 at, const std::vector<uint8_t>& s, UINT row, UINT pitch, UINT rows, ID3D12Resource* to, UINT sub, DXGI_FORMAT f, UINT ww) { for (UINT y = 0; y < rows; y++) memcpy(m + at + y * pitch, s.data() + y * row, row); D3D12_TEXTURE_COPY_LOCATION a{to, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}, b{up, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT}; a.SubresourceIndex = sub; b.PlacedFootprint = {at, {f, ww, rows, 1, pitch}}; cl->CopyTextureRegion(&a, 0, 0, 0, &b, nullptr); };
    lay(0, rgba, W * 4, W * 4, H, clean, 0, F, W); lay(16 << 20, d32, w * 4, w * 4, h, dep, 0, DXGI_FORMAT_R32_TYPELESS, w); lay(24 << 20, st, w, 1024, h, dep, 1, DXGI_FORMAT_R8_TYPELESS, w);
    const auto turn = [&](ID3D12Resource* r, D3D12_RESOURCE_STATES a, D3D12_RESOURCE_STATES b) { D3D12_RESOURCE_BARRIER x{}; x.Transition = {r, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, a, b}; cl->ResourceBarrier(1, &x); };
    turn(clean, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COPY_SOURCE); turn(dep, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE); go();
    g_set = parse("style = mandom"); g_out = {dev, q, (int)W, (int)H, F}; t_queue = q; g_depth = dep;
    const auto t0 = std::chrono::steady_clock::now(); { dev->AddRef(); g_pipes.device = dev, g_pipes.format = F; makePipes(); } printf("pipes %.0f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    mandom::Turn t; for (int i = 1; i < turns; i++) { t.begin(100, 0, {6, .6, 1.5, 2.9}); t.drop(); }
    t.begin(100, 0, {6, .6, 1.5, 2.9});
    ID3D12QueryHeap* qh; D3D12_QUERY_HEAP_DESC qhd{D3D12_QUERY_HEAP_TYPE_TIMESTAMP, 2}; CK(dev->CreateQueryHeap(&qhd, IID_PPV_ARGS(&qh))); ID3D12Resource* qr = buf(D3D12_HEAP_TYPE_READBACK, 16); UINT64 hz; q->GetTimestampFrequency(&hz);
    std::vector<double> want; for (int i = 5; i < argc; i++) want.push_back(atof(argv[i]));
    size_t k = 0; double now = 0, most = 0, sum = 0; int n = 0; State then{}; then.pos = {0, 0, 1};
    const double dt = 1 / 30.0; bool on = true;
    while (k < want.size() && now < 14) {
        now += dt; if (on) on = t.step(dt); else t.rest(dt);
        const mandom::Look look = t.look(); effect::watch(look); frame(Ped{1, 1}, look.on ? &then : nullptr, nullptr, dt);
        turn(pic, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_DEST); cl->CopyResource(pic, clean); turn(pic, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COMMON); go();
        cl->EndQuery(qh, D3D12_QUERY_TYPE_TIMESTAMP, 0); go(); paint(pic); cl->EndQuery(qh, D3D12_QUERY_TYPE_TIMESTAMP, 1); cl->ResolveQueryData(qh, D3D12_QUERY_TYPE_TIMESTAMP, 0, 2, qr, 0); go();
        UINT64* ts; CK(qr->Map(0, nullptr, (void**)&ts)); const double ms = double(ts[1] - ts[0]) / hz * 1000; qr->Unmap(0, nullptr); if (++n > 12) most = std::max(most, ms), sum += ms;
        if (now + 1e-6 >= want[k]) {
            D3D12_TEXTURE_COPY_LOCATION a{down, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT}, b{pic, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX}; a.PlacedFootprint = {0, {F, W, H, 1, W * 4}}; turn(pic, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_SOURCE); cl->CopyTextureRegion(&a, 0, 0, 0, &b, nullptr); turn(pic, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_COMMON); go();
            void* p; CK(down->Map(0, nullptr, &p)); char f[300]; snprintf(f, sizeof f, "%s/o_%s_%s_%d_%04d.raw", dir.c_str(), pose.c_str(), only.c_str(), turns, (int)(want[k] * 100 + .5)); std::ofstream(f, std::ios::binary).write((char*)p, W * 4 * H); down->Unmap(0, nullptr);
            printf("%.2f hand %.2f back %.2f arms %.2f ms %.2f sprites %d\n", now, look.hand, look.back, look.arms, ms, g_stand.count); k++;
        }
    }
    printf("gpu avg %.2f max %.2f ms over %d\n", sum / std::max(n - 12, 1), most, n - 12);
    if (iq) { std::map<std::string, int> seen; for (UINT64 i = 0; i < iq->GetNumStoredMessages(); i++) { SIZE_T s = 0; iq->GetMessage(i, nullptr, &s); std::vector<char> b(s); auto* g = (D3D12_MESSAGE*)b.data(); iq->GetMessage(i, g, &s); if (g->Severity <= D3D12_MESSAGE_SEVERITY_WARNING) seen[g->pDescription]++; } for (auto& [s, c] : seen) printf("[%d] %.300s\n", c, s.c_str()); if (seen.empty()) puts("debug layer: clean"); }
    fflush(stdout); ExitProcess(0);
}
